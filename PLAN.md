title
GemShell — PLAN.md for Claude Code
content
# PLAN.md — GemShell: A Gemini/Gopher Browser for DOS

## Overview

GemShell is a full-screen Gemini and Gopher protocol browser for MS-DOS and FreeDOS. It targets 16-bit real mode (8088+) as the primary build and 32-bit protected mode (386+) as a secondary build, both from the same source tree using OpenWatcom 2.0.

The UI is modeled after Norton Commander — direct video RAM writes, full-screen layout, highlight-bar navigation, and an always-visible hotkey legend. It is NOT a scrolling terminal application. It should feel like a dedicated application that owns the entire screen.

A previous attempt at this project failed because it used cat-style scrolling output with no screen management, no document model, and no structured rendering. This plan corrects that by building the UI and rendering layers FIRST, then adding networking.

---

## Hard Constraints

These are non-negotiable and must inform every design decision:

- **Compiler:** OpenWatcom 2.0 only. Use `wcc` for 16-bit, `wcc386` for 32-bit.
- **Language:** C only. No C++. No exceptions. No RTTI. Strict C89/C90 compatible.
- **16-bit primary target:** Compact memory model (`wcc -mc`). Far pointers for data, near pointers for code. 640K conventional memory ceiling.
- **32-bit secondary target:** Flat memory model (`wcc386 -mf`). DOS/4GW extender. Built from same source.
- **No external dependencies in the core browser.** No curses, no conio beyond what OpenWatcom provides, no third-party UI libraries.
- **No dynamic memory allocation in the hot render path.** All buffers are allocated at startup or on page load. Rendering and scrolling must not allocate.
- **All screen output via direct VRAM writes** to segment B800h (color text mode). No printf, no stdout, no BIOS TTY calls for the main display.
- **Keyboard input via INT 16h** (BIOS keyboard services). Must support polling (non-blocking check) for cooperative multitasking with the network stack.

---

## Project Structure

```
gemshell/
├── PLAN.md # This file
├── README.md # User-facing documentation
├── makefile # OpenWatcom wmake, dual-target
├── src/
│ ├── gemshell.c # main(), startup, event loop, shutdown
│ ├── compat.h # 16/32-bit abstraction macros
│ ├── screen.h # Screen module interface
│ ├── screen.c # Direct VRAM writes, cursor, colors
│ ├── kbd.h # Keyboard module interface
│ ├── kbd.c # INT 16h keyboard input, poll + wait
│ ├── doc.h # Document model structures
│ ├── doc.c # Document allocation, reset, management
│ ├── gemtext.h # Gemtext parser interface
│ ├── gemtext.c # Gemtext parser (raw buffer → doc model)
│ ├── gopher.h # Gopher parser interface
│ ├── gopher.c # Gopher menu parser (raw buffer → doc model)
│ ├── viewport.h # Viewport/renderer interface
│ ├── viewport.c # Scrolling, word wrap, link highlight, painting
│ ├── nav.h # Navigation interface
│ ├── nav.c # URL parsing, history stack, back/forward
│ ├── net.h # Network abstraction interface
│ ├── net.c # TCP wrapper (mTCP for 16-bit, Watt-32 for 32-bit)
│ ├── proto.h # Protocol handler interface
│ ├── proto.c # Gemini + Gopher request/response logic
│ ├── ems.h # EMS memory interface
│ ├── ems.c # EMS detection, alloc, map, free
│ ├── xms.h # XMS memory interface
│ ├── xms.c # XMS detection, alloc, copy, free
│ ├── cache.h # Page cache interface
│ ├── cache.c # Unified cache (EMS → XMS → none)
│ ├── ui.h # UI dialogs interface
│ ├── ui.c # Modal dialogs: URL bar, bookmarks, help, search
│ ├── config.h # Configuration interface
│ ├── config.c # INI file reader/writer
│ ├── bookmark.h # Bookmark interface
│ ├── bookmark.c # Bookmark load/save/manage
│ └── util.h / util.c # String helpers, safe copy, number formatting
├── proxy/
│ └── gemprox.py # TLS-stripping proxy for 16-bit builds (~100 lines)
├── test/
│ ├── test.gmi # Sample gemtext page for testing
│ ├── test2.gmi # Longer gemtext page (stress test wrapping/scrolling)
│ ├── test.gophermap # Sample gophermap for testing
│ └── dostest.bat # Batch file to run test scenarios in DOS
└── docs/
├── COLORS.md # Color scheme reference
├── KEYS.md # Keyboard shortcut reference
└── PROXY.md # Proxy setup instructions
```

---

## compat.h — Platform Abstraction Layer

This header MUST be included first in every .c file. It provides macros that abstract the differences between 16-bit and 32-bit builds.

```c
/* compat.h — 16/32-bit abstraction for OpenWatcom */
#ifndef COMPAT_H
#define COMPAT_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(__386__)
/* 32-bit flat model — DOS/4GW protected mode */
#define FAR
#define HUGE
#define FMALLOC(s) malloc(s)
#define FFREE(p) free(p)
#define FMEMCPY(d,s,n) memcpy((d),(s),(n))
#define FMEMSET(d,c,n) memset((d),(c),(n))
#define FMEMCMP(a,b,n) memcmp((a),(b),(n))
#define FSTRCPY(d,s) strcpy((d),(s))
#define FSTRNCPY(d,s,n) strncpy((d),(s),(n))
#define FSTRLEN(s) strlen(s)
#define FSTRCHR(s,c) strchr((s),(c))

#define VRAM_BASE ((uint16_t *)0xB8000)

#define MAX_PAGE_SIZE (256UL * 1024UL)
#define MAX_DOC_LINES 8000
#define MAX_LINKS 1000
#define CACHE_USE_HEAP 1

#else
/* 16-bit compact model — real mode */
#include <malloc.h>

#define FAR far
#define HUGE huge
#define FMALLOC(s) _fmalloc(s)
#define FFREE(p) _ffree(p)
#define FMEMCPY(d,s,n) _fmemcpy((d),(s),(n))
#define FMEMSET(d,c,n) _fmemset((d),(c),(n))
#define FMEMCMP(a,b,n) _fmemcmp((a),(b),(n))
#define FSTRCPY(d,s) _fstrcpy((d),(s))
#define FSTRNCPY(d,s,n) _fstrncpy((d),(s),(n))
#define FSTRLEN(s) _fstrlen(s)
#define FSTRCHR(s,c) _fstrchr((s),(c))

#define VRAM_BASE ((uint16_t FAR *)0xB8000000L)

#define MAX_PAGE_SIZE (64UL * 1024UL)
#define MAX_DOC_LINES 2000
#define MAX_LINKS 255
#define CACHE_USE_HEAP 0

#endif

/* Shared types used across modules */
typedef uint8_t attr_t;

#endif /* COMPAT_H */
```

**Rules for using compat.h:**
- Every pointer to data that may reside in a far segment (16-bit) must be declared with `FAR`: `char FAR *buffer;`
- Every heap allocation must use `FMALLOC()` / `FFREE()`.
- Every memory operation on far data must use `FMEMCPY()`, `FMEMSET()`, etc.
- Never use `printf()`, `puts()`, or `stdout` for display. Only for debug builds if needed.

---

## Makefile

Dual-target makefile for OpenWatcom wmake:

```makefile
# GemShell Makefile — OpenWatcom wmake
# Usage:
# wmake — build 16-bit GEMSHELL.EXE
# wmake target=32 — build 32-bit GEMSHEL3.EXE
# wmake clean — remove build artifacts

SRCDIR = src

!ifdef target
! if "$(target)" == "32"
CC = wcc386
CFLAGS = -mf -os -zq -w4 -DTARGET32
LDSYSTEM = dos4g
OUTNAME = gemshel3
! endif
!else
CC = wcc
CFLAGS = -mc -os -zq -w4
LDSYSTEM = dos
OUTNAME = gemshell
!endif

OBJS = &
$(SRCDIR)\gemshell.obj &
$(SRCDIR)\screen.obj &
$(SRCDIR)\kbd.obj &
$(SRCDIR)\doc.obj &
$(SRCDIR)\gemtext.obj &
$(SRCDIR)\gopher.obj &
$(SRCDIR)\viewport.obj &
$(SRCDIR)\nav.obj &
$(SRCDIR)\net.obj &
$(SRCDIR)\proto.obj &
$(SRCDIR)\ems.obj &
$(SRCDIR)\xms.obj &
$(SRCDIR)\cache.obj &
$(SRCDIR)\ui.obj &
$(SRCDIR)\config.obj &
$(SRCDIR)\bookmark.obj &
$(SRCDIR)\util.obj

$(OUTNAME).exe: $(OBJS)
wlink system $(LDSYSTEM) name $(OUTNAME) file { $(OBJS) }

.c: $(SRCDIR)

.c.obj:
$(CC) $(CFLAGS) -fo=$@ $<

clean: .symbolic
del $(SRCDIR)\*.obj
del gemshell.exe
del gemshel3.exe
```

---

## Color Scheme

All colors are defined as attribute bytes (background << 4 | foreground). Define these as constants in screen.h:

```
ATTR_TITLEBAR = white on cyan (0x3F)
ATTR_URL = yellow on blue (0x1E)
ATTR_TEXT = light gray on blue (0x17)
ATTR_H1 = white on blue (0x1F)
ATTR_H2 = light cyan on blue (0x1B)
ATTR_H3 = cyan on blue (0x13)
ATTR_LINK = yellow on blue (0x1E)
ATTR_LINK_NUM = dark gray on blue (0x18) — the [1] prefix
ATTR_LINK_SEL = white on cyan (0x3F) — selected link highlight bar
ATTR_LIST = light green on blue (0x1A)
ATTR_QUOTE = green on blue (0x12)
ATTR_PRE = light gray on blue (0x17)
ATTR_SEPARATOR = dark gray on blue (0x18)
ATTR_STATUSBAR = black on cyan (0x30)
ATTR_HOTKEY_LABEL = black on cyan (0x30)
ATTR_HOTKEY_KEY = yellow on cyan (0x3E) — the "F1" part
ATTR_DIALOG_BG = white on magenta (0x5F) — modal dialog background
ATTR_DIALOG_INPUT = white on black (0x0F) — text input field
ATTR_ERROR = yellow on red (0x4E) — error messages
```

---

## Screen Layout

### 80×25 mode (default):
```
Row 0: Title bar — app name + current URL, full width, ATTR_TITLEBAR
Rows 1-21: Document viewport — 21 lines of rendered content
Row 22: Separator line — thin horizontal rule, ATTR_SEPARATOR
Row 23: Status bar — link N/M │ lines N-M/total │ size │ protocol
Row 24: Hotkey bar — F1 Help F2 Open F5 Marks Tab Next Alt-X Quit
```

### 80×50 mode (VGA, toggled via F9):
```
Row 0: Title bar
Rows 1-46: Document viewport — 46 lines of content
Row 47: Separator
Row 48: Status bar
Row 49: Hotkey bar
```

The viewport row count is always `scr_rows - 4`.

---

## Keyboard Map

```
NAVIGATION:
Up Arrow — scroll up one line
Down Arrow — scroll down one line
Page Up — scroll up one screenful
Page Down — scroll down one screenful
Home — jump to top of document
End — jump to bottom of document
Tab — select next link (scroll to keep visible)
Shift+Tab — select previous link
Enter — follow selected link
Backspace — go back in history
Right Arrow — go forward in history (if available)

COMMANDS:
F1 — show help screen (modal overlay)
F2 or 'g' — open URL input bar (replaces status line)
F5 — open bookmarks (modal list)
F6 — add current page to bookmarks
F7 or '/' — search text within current page
F9 — toggle 80×25 / 80×50 mode (VGA only)
F10 or Alt-X — quit

LINK SHORTCUTS:
0-9 — if typed quickly, jump to link by number
(buffer digits for 250ms, then resolve)
```

---

## Data Structures

### Document Model (doc.h)

```c
enum line_type {
LT_TEXT, /* plain text paragraph (word-wraps) */
LT_LINK, /* gemtext link / gopher type 0 (text file) */
LT_LINK_DIR, /* gopher type 1 (directory/menu) */
LT_LINK_SEARCH, /* gopher type 7 (search) */
LT_LINK_BINARY, /* gopher type 9/5/g/I (binary, image, etc.) */
LT_H1, /* gemtext heading level 1 */
LT_H2, /* gemtext heading level 2 */
LT_H3, /* gemtext heading level 3 */
LT_LIST, /* gemtext list item */
LT_QUOTE, /* gemtext blockquote */
LT_PRE_TOGGLE, /* gemtext preformat toggle (not rendered) */
LT_PRE, /* preformatted text (no word wrap) */
LT_INFO, /* gopher type 'i' (informational text) */
LT_ERROR, /* gopher type '3' (error) */
LT_SEPARATOR /* blank line or visual separator */
};

/* One per logical line of the source document */
struct line_entry {
char FAR *text; /* pointer into raw_buffer (display text) */
char FAR *url; /* pointer into raw_buffer (link URL), NULL if not a link */
uint16_t text_len; /* length of display text */
uint16_t url_len; /* length of URL */
uint16_t display_row; /* first screen row this line maps to after word wrap */
uint8_t wrap_lines; /* how many screen rows this line occupies */
uint8_t type; /* enum line_type */
uint8_t link_index; /* 0 = not a link, 1-255 = link number */
};

/* The full parsed document */
struct document {
char FAR *raw_buffer; /* raw page data as received */
uint32_t raw_size; /* bytes in raw_buffer */

struct line_entry FAR *lines; /* array of parsed lines */
uint16_t line_count; /* number of lines */
uint16_t line_capacity; /* allocated capacity */

uint16_t total_display_rows; /* total screen rows after wrapping */
uint8_t link_count; /* total number of links (max 255 in 16-bit) */

uint8_t protocol; /* 0=gemini, 1=gopher */
char url[512]; /* URL of this document */
char title[80]; /* extracted from first H1, or URL */
};
```

**Memory rules for document:**
- `raw_buffer` is allocated once per page load via `FMALLOC(MAX_PAGE_SIZE)`.
- `lines` is allocated once at startup via `FMALLOC(MAX_DOC_LINES * sizeof(struct line_entry))`.
- On new page load, `raw_buffer` is filled, then parsed. `lines` array is reset and repopulated.
- `text` and `url` pointers in `line_entry` point INTO `raw_buffer`. No separate string allocations.
- During parsing, `\n` bytes in `raw_buffer` are overwritten with `\0` to null-terminate lines in-place.

### History Stack (nav.h)

```c
#define MAX_HISTORY 64

struct history_entry {
char url[512];
uint16_t scroll_pos; /* display row of viewport top */
uint8_t selected_link; /* which link was highlighted */
uint8_t cache_slot; /* 0xFF = not cached */
};

struct nav_state {
struct history_entry stack[MAX_HISTORY];
uint8_t top; /* current position in stack */
uint8_t count; /* total entries */
};
```

---

## Module Specifications

### Phase 1: Offline Gemtext Viewer

Build these modules first. The goal is a working gemtext file viewer with NC-style UI before any networking exists.

#### Module: screen (screen.h / screen.c)

**Purpose:** All screen output. Owns video RAM. No other module writes to the screen.

**Functions:**
```c
void scr_init(void);
/* Detect current video mode. Read rows from BIOS data area (0040:0084).
Save entire screen contents to a far heap buffer for restoration.
Save cursor position. Hide cursor. Set scr_rows and scr_cols globals. */

void scr_shutdown(void);
/* Restore saved screen contents. Restore cursor position. Show cursor. */

void scr_set_50line(int enable);
/* If VGA detected: toggle 80x50 (enable=1) or 80x25 (enable=0).
Update scr_rows. Recalculate viewport size.
If not VGA, do nothing. */

void scr_putch(uint8_t row, uint8_t col, char ch, attr_t attr);
/* Write single character + attribute at position.
Direct write to VRAM_BASE[row * scr_cols + col]. */

void scr_putstr(uint8_t row, uint8_t col, const char *s, attr_t attr);
/* Write null-terminated string starting at position.
Stop at null terminator or screen edge (col >= scr_cols).
Does NOT wrap to next row. */

void scr_putstr_far(uint8_t row, uint8_t col, const char FAR *s, uint16_t len, attr_t attr);
/* Write len characters from far pointer. For rendering doc lines.
Stop at len or screen edge. */

void scr_fill(uint8_t row, uint8_t col, uint8_t width, char ch, attr_t attr);
/* Fill width cells starting at (row, col) with character + attribute. */

void scr_fillrow(uint8_t row, char ch, attr_t attr);
/* Fill entire row. Equivalent to scr_fill(row, 0, scr_cols, ch, attr). */

void scr_setattr(uint8_t row, uint8_t col, uint8_t width, attr_t attr);
/* Change attribute of width cells without changing characters.
Used for link highlight bar. */

void scr_cursor_hide(void);
void scr_cursor_show(void);
void scr_cursor_move(uint8_t row, uint8_t col);
```

**Globals:**
```c
extern uint8_t scr_rows; /* 25 or 50 */
extern uint8_t scr_cols; /* always 80 */
```

**Implementation notes:**
- VRAM at B800:0000 (16-bit far pointer) or 0xB8000 (32-bit flat).
- Each cell is 2 bytes: low byte = character, high byte = attribute.
- Use `_fmemcpy` for bulk VRAM operations in 16-bit.
- VGA detection: INT 10h AX=1A00h — if BL returns 7 or 8, VGA is present.
- 50-line mode: INT 10h AX=1112h (load 8x8 font), then INT 10h AH=01h to set cursor shape.

#### Module: kbd (kbd.h / kbd.c)

**Purpose:** All keyboard input. Provides blocking and non-blocking reads. Returns unified key codes.

**Key code scheme:**
- ASCII characters (0x01-0x7F) return as themselves.
- Extended keys (arrows, F-keys, etc.) return as 0x0100 | scan_code.
- KEY_NONE (0x0000) returned by poll when no key available.

**Functions:**
```c
int kbd_ready(void); /* Non-blocking: 1 if key waiting, 0 if not */
uint16_t kbd_poll(void); /* Non-blocking: return key or KEY_NONE */
uint16_t kbd_wait(void); /* Blocking: wait for and return key */
```

**Implementation:**
- `kbd_ready()`: INT 16h AH=01h, check ZF.
- `kbd_wait()`: INT 16h AH=00h. If AL==0, return 0x0100|AH. Else return AL.
- `kbd_poll()`: call `kbd_ready()`, if true call `kbd_wait()`, else return KEY_NONE.

**Key constants to define in kbd.h:**
```
KEY_NONE, KEY_ENTER, KEY_ESC, KEY_BACKSPACE, KEY_TAB,
KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT,
KEY_PGUP, KEY_PGDN, KEY_HOME, KEY_END, KEY_DEL,
KEY_F1 through KEY_F10,
KEY_ALT_X, KEY_SHIFT_TAB
```

#### Module: doc (doc.h / doc.c)

**Purpose:** Document model management. Allocate/free the document structure. Reset for new page loads.

**Functions:**
```c
int doc_init(struct document *doc);
/* Allocate raw_buffer (MAX_PAGE_SIZE) and lines array (MAX_DOC_LINES).
Return 0 on success, -1 on allocation failure. */

void doc_reset(struct document *doc);
/* Clear line_count, link_count, total_display_rows.
Zero out url and title. Do NOT free buffers.
Called before parsing a new page into the same doc. */

void doc_free(struct document *doc);
/* Free raw_buffer and lines array. Called at shutdown. */

int doc_load_file(struct document *doc, const char *filename);
/* Read a local file into doc->raw_buffer. Set doc->raw_size.
Return 0 on success, -1 on error. For Phase 1 testing. */
```

#### Module: gemtext (gemtext.h / gemtext.c)

**Purpose:** Parse raw gemtext in `doc->raw_buffer` into `doc->lines[]`.

**Function:**
```c
int gemtext_parse(struct document *doc, uint8_t viewport_cols);
/* Parse doc->raw_buffer (doc->raw_size bytes) into doc->lines[].
viewport_cols is usable width for word-wrap calculation (typically 78).

Processing rules:
1. Split raw_buffer into lines by replacing \n with \0.
2. For each line, determine type by prefix:
"=>" → LT_LINK (extract URL and display text)
"# " → LT_H1
"## " → LT_H2
"### "→ LT_H3
"* " → LT_LIST
"> " → LT_QUOTE
"```" → LT_PRE_TOGGLE (toggle preformat mode)
(in preformat mode) → LT_PRE
(blank line) → LT_SEPARATOR
(anything else) → LT_TEXT
3. For each line, calculate word-wrap:
- LT_PRE: no wrap, wrap_lines = 1, truncate at viewport_cols
- LT_TEXT, LT_QUOTE, LT_LIST: word-wrap at viewport_cols
- LT_LINK: no wrap, truncate, wrap_lines = 1
- LT_H1/H2/H3: no wrap, truncate, wrap_lines = 1
4. Assign sequential display_row values based on cumulative wrap_lines.
5. Assign link_index (1-based) to link lines.
6. Set doc->line_count, doc->link_count, doc->total_display_rows.
7. Extract title from first H1 line (if any) into doc->title.

Return 0 on success, -1 on error. */
```

**Link parsing detail (`=>` lines):**
```
Format: "=> URL [optional display text]"
- Skip "=> " prefix (and any additional whitespace).
- URL ends at first whitespace or end of line.
- Display text is everything after the URL, trimmed.
- If no display text, use URL as display text.
- Store URL pointer in line_entry.url.
- Store display text pointer in line_entry.text.
```

**Word wrap algorithm:**
```
Given text of length L and viewport width W:
Start at position 0.
While position < L:
If remaining text <= W: one more line, done.
Else: scan backward from position+W to find last space.
If space found within last W/3 characters: break there.
Else: hard break at position+W (word too long).
Increment wrap_lines.
Store wrap_lines in line_entry.
```

#### Module: gopher (gopher.h / gopher.c)

**Purpose:** Parse raw gophermap in `doc->raw_buffer` into `doc->lines[]`.

**Function:**
```c
int gopher_parse(struct document *doc, uint8_t viewport_cols);
/* Parse gophermap format. Each line is:
TYPE<display_text>\t<selector>\t<host>\t<port>\r\n

Type mapping:
'i' → LT_INFO (display_text only, no link)
'0' → LT_LINK (text file link)
'1' → LT_LINK_DIR (directory/menu link)
'7' → LT_LINK_SEARCH (search link)
'3' → LT_ERROR (error message)
'9','5','g','I','p' → LT_LINK_BINARY (binary/image)
'.' on a line by itself → end of document
anything else → LT_INFO (treat as informational)

For link types, construct a full gopher URL:
gopher://<host>:<port>/<type><selector>
Store in line_entry.url.

Display text gets the tab-separated first field.

Return 0 on success, -1 on error. */
```

#### Module: viewport (viewport.h / viewport.c)

**Purpose:** Render the document model to the screen viewport. Handle scrolling, word-wrap rendering, and link selection highlighting.

This is the most complex module. It bridges the document model and the screen.

**State:**
```c
struct viewport_state {
struct document *doc; /* currently displayed document */
uint16_t scroll_row; /* first display row visible at top of viewport */
uint8_t viewport_top; /* first screen row of viewport (typically 1) */
uint8_t viewport_height; /* number of screen rows (scr_rows - 4) */
uint8_t viewport_cols; /* usable text width (scr_cols - 2, for margins) */
uint8_t selected_link; /* currently highlighted link (1-based, 0=none) */
};
```

**Functions:**
```c
void vp_init(struct viewport_state *vp, struct document *doc);
/* Set initial state: scroll_row=0, selected_link=1 (or 0 if no links).
Calculate viewport_top, viewport_height, viewport_cols from scr_rows/scr_cols. */

void vp_paint(struct viewport_state *vp);
/* Full repaint of the viewport area.
For each screen row from viewport_top to viewport_top + viewport_height - 1:
1. Determine which doc line (and which wrap-line within it) maps to
this display row (scroll_row + screen_offset).
2. Render that portion of the line with appropriate attribute for its type.
3. If the line is a link AND its link_index == selected_link, use ATTR_LINK_SEL
for the entire row (the highlight bar).
4. For link lines, prepend "[N]" where N is the link_index.
5. Pad remainder of row with spaces in the row's attribute (clean look).
After painting all rows, call vp_paint_chrome() to update status/hotkey bars. */

void vp_paint_chrome(struct viewport_state *vp);
/* Paint the non-viewport parts of the screen:
- Row 0: title bar with doc->title and doc->url
- Separator row
- Status bar: "Link N/M │ Lines X-Y/Z │ size │ protocol"
- Hotkey bar: "F1 Help F2 Open F5 Marks Tab Next Alt-X Quit" */

void vp_scroll_up(struct viewport_state *vp, uint16_t lines);
void vp_scroll_down(struct viewport_state *vp, uint16_t lines);
void vp_scroll_page_up(struct viewport_state *vp);
void vp_scroll_page_down(struct viewport_state *vp);
void vp_scroll_home(struct viewport_state *vp);
void vp_scroll_end(struct viewport_state *vp);
/* Adjust scroll_row, clamp to valid range, repaint. */

void vp_select_next_link(struct viewport_state *vp);
void vp_select_prev_link(struct viewport_state *vp);
/* Move selected_link forward/backward. If the newly selected link is
outside the visible viewport, scroll to make it visible (centered
if possible, or at least on-screen). Repaint. */

void vp_select_link_by_number(struct viewport_state *vp, uint8_t num);
/* Jump to link by number (1-based). Scroll to make visible. Repaint. */

uint8_t vp_get_selected_link(struct viewport_state *vp);
/* Return currently selected link_index (1-based) or 0. */

const char FAR *vp_get_link_url(struct viewport_state *vp, uint8_t link_index);
/* Return URL of the given link, or NULL. */
```

**Viewport rendering algorithm (vp_paint detail):**

```
For each screen_row in [0 .. viewport_height-1]:
target_display_row = scroll_row + screen_row

Find the doc line whose display_row range includes target_display_row:
Binary search or linear scan through doc->lines[].
line_index = found line
wrap_offset = target_display_row - lines[line_index].display_row
(this tells us which wrapped sub-line to render)

If no line found (past end of document):
Fill screen row with spaces, ATTR_TEXT. Continue.

entry = &doc->lines[line_index]
attr = attribute_for_type(entry->type)

If entry->link_index > 0 AND entry->link_index == selected_link:
attr = ATTR_LINK_SEL (full-row highlight bar)

If wrap_offset == 0 (first sub-line of this logical line):
Render any prefix:
LT_LINK: "[N]► " where N = link_index, then display text
LT_H1: " " then text (maybe centered or bold-simulated)
LT_H2: " " then text
LT_LIST: " • " then text
LT_QUOTE: " │ " then text (using box-drawing char if available, else "|")
LT_PRE: " " then text (1-space indent, no wrap)
LT_INFO: " " then text
others: " " then text (2-space left margin for readability)
Then render text starting from beginning, up to viewport_cols.
Else (continuation line from word wrap):
Render text from the wrap break point, with appropriate indent to match first line.

Pad rest of row with spaces in attr.
```

**Left margin and indentation:**
Use a 2-character left margin for body text. Link lines get `[N]► ` prefix which naturally indents. This gives visual breathing room and prevents the NC-blue-wall look.

#### Module: gemshell (gemshell.c) — Phase 1 Main

```c
/* Phase 1 main — offline gemtext/gopher viewer */
int main(int argc, char *argv[]) {
struct document doc;
struct viewport_state vp;
uint16_t key;
int running;

if (argc < 2) {
/* Print usage to DOS console (before scr_init) */
printf("Usage: gemshell <file.gmi|file.gophermap>\n");
return 1;
}

/* Initialize document model */
if (doc_init(&doc) != 0) {
printf("Error: not enough memory.\n");
return 1;
}

/* Load file from disk */
if (doc_load_file(&doc, argv[1]) != 0) {
printf("Error: cannot open %s\n", argv[1]);
doc_free(&doc);
return 1;
}

/* Determine protocol from file extension and parse */
if (has_extension(argv[1], ".gmi") || has_extension(argv[1], ".gemini")) {
doc.protocol = 0;
gemtext_parse(&doc, 76); /* 80 - 2 margin - 2 safety */
} else {
doc.protocol = 1;
gopher_parse(&doc, 76);
}

/* Initialize screen */
scr_init();

/* Initialize viewport */
vp_init(&vp, &doc);

/* Initial full paint */
vp_paint(&vp);

/* Main event loop */
running = 1;
while (running) {
key = kbd_wait();

switch (key) {
case KEY_UP: vp_scroll_up(&vp, 1); break;
case KEY_DOWN: vp_scroll_down(&vp, 1); break;
case KEY_PGUP: vp_scroll_page_up(&vp); break;
case KEY_PGDN: vp_scroll_page_down(&vp); break;
case KEY_HOME: vp_scroll_home(&vp); break;
case KEY_END: vp_scroll_end(&vp); break;
case KEY_TAB: vp_select_next_link(&vp); break;
case KEY_SHIFT_TAB: vp_select_prev_link(&vp); break;
case KEY_F10:
case KEY_ALT_X:
case KEY_ESC: running = 0; break;
/* Phase 1: Enter on a link just shows the URL on the status bar */
case KEY_ENTER:
/* TODO: in Phase 2+, follow the link */
break;
default:
/* Check for digit keys (link jump) */
if (key >= '1' && key <= '9') {
vp_select_link_by_number(&vp, (uint8_t)(key - '0'));
}
break;
}
}

/* Shutdown */
scr_shutdown();
doc_free(&doc);
return 0;
}
```

---

### Phase 2: Gopher Parser

Implement `gopher.c` to the spec above. The viewport already handles all gopher line types through the shared `enum line_type`. Test with local gophermap files.

---

### Phase 3: Navigation and URL Handling

#### Module: nav (nav.h / nav.c)

**Functions:**
```c
void nav_init(struct nav_state *nav);

int nav_push(struct nav_state *nav, const char *url, uint16_t scroll_pos, uint8_t selected_link);
/* Push current page onto history before navigating away.
If stack is full, discard oldest entry (shift down). */

int nav_back(struct nav_state *nav, struct history_entry *dest);
/* Pop and return the previous entry. Return 0 on success, -1 if at bottom. */

int nav_forward(struct nav_state *nav, struct history_entry *dest);
/* Return the forward entry (if we went back). Return 0 or -1. */

int nav_can_go_back(struct nav_state *nav);
int nav_can_go_forward(struct nav_state *nav);
```

#### URL Parsing (part of nav.c or util.c):
```c
struct parsed_url {
char scheme[10]; /* "gemini" or "gopher" */
char host[256];
uint16_t port; /* default: 1965 for gemini, 70 for gopher */
char path[512];
uint8_t gopher_type; /* for gopher: the type character, default '1' */
};

int url_parse(const char *url, struct parsed_url *out);
/* Parse gemini:// or gopher:// URL.
Handle: missing port (use default), missing path (use "/"),
relative paths (resolve against current page URL). */

int url_resolve(const char *base_url, const char *relative, char *result, uint16_t result_size);
/* Resolve a potentially relative URL against the current page URL.
Handle: absolute URLs (return as-is), root-relative (/path),
relative (path), parent (../path). */
```

---

### Phase 4: Networking via Proxy (Gemini)

#### Proxy: gemprox.py

A minimal TLS-stripping proxy. Runs on any machine with Python 3 and network access.

```
Client (DOS/mTCP) ──plaintext TCP──► gemprox ──TLS──► Gemini server
port 1965 port 1965

Protocol from client's perspective:
CONNECT to proxy_host:1965
SEND: "gemini://target.host/path\r\n"
RECV: "20 text/gemini\r\n" + body (plaintext)
CLOSE

gemprox reads the requested URL, extracts the target host,
opens a TLS connection to the target, forwards the request,
and streams the response back in plaintext.
```

The proxy also handles:
- Extracting the server certificate fingerprint and optionally prepending it as a custom header (for TOFU on the client).
- Connection timeout (10 seconds).
- Error responses if the target is unreachable.

Implement as a simple single-threaded, single-connection server. The DOS client only makes one request at a time.

#### Module: net (net.h / net.c)

**Purpose:** TCP connection abstraction over mTCP (16-bit) or Watt-32 (32-bit).

```c
int net_init(void);
/* Initialize TCP stack. For mTCP: call MTCP init functions,
read MTCPCFG environment variable. Return 0 or -1. */

void net_shutdown(void);
/* Clean up TCP stack. */

void net_tick(void);
/* Call the TCP stack's processing function. MUST be called
regularly in the event loop when a connection is active.
For mTCP: PACKET_PROCESS_SINGLE or equivalent. */

int net_connect(const char *host, uint16_t port);
/* Open TCP connection. Blocking with timeout (10 sec).
Return connection handle (>= 0) or -1 on error. */

int net_send(int conn, const char *data, uint16_t len);
/* Send data. Return bytes sent or -1. */

int net_recv(int conn, char FAR *buf, uint16_t max_len);
/* Receive available data (non-blocking). Return bytes read,
0 if no data available yet, -1 on error/disconnect. */

void net_close(int conn);
/* Close connection. */
```

**mTCP integration notes:**
- mTCP requires a packet driver loaded (e.g., `ne2000.com` or appropriate driver).
- mTCP configuration via `MTCPCFG` environment variable pointing to a config file.
- mTCP uses a callback/polling model. `net_tick()` drives packet processing.
- The main event loop becomes: poll keyboard, call net_tick(), check for received data.

#### Module: proto (proto.h / proto.c)

**Purpose:** Gemini and Gopher protocol request/response handling.

```c
/* Gemini response status categories */
#define GEMINI_INPUT 1 /* 10-19: server requests input */
#define GEMINI_SUCCESS 2 /* 20-29: success, body follows */
#define GEMINI_REDIRECT 3 /* 30-39: redirect to new URL */
#define GEMINI_TEMPFAIL 4 /* 40-49: temporary failure */
#define GEMINI_PERMFAIL 5 /* 50-59: permanent failure */
#define GEMINI_CERTREQ 6 /* 60-69: client certificate required */

struct proto_response {
uint8_t status_category; /* 1-6 for Gemini, 0 for Gopher (no status) */
uint8_t status_code; /* full 2-digit status (Gemini) */
char meta[1024]; /* meta line (Gemini: mimetype or message) */
int body_received; /* 1 if body data is in doc->raw_buffer */
};

int proto_gemini_fetch(const char *url, struct document *doc,
struct proto_response *resp, const char *proxy_host,
uint16_t proxy_port);
/* Fetch a Gemini URL.
1. Parse URL to extract host (for direct) or use proxy.
2. Connect via net_connect().
3. Send "gemini://host/path\r\n".
4. Read response header (first line up to \r\n).
5. Parse status code and meta.
6. If status 20-29 and meta starts with "text/": read body into doc->raw_buffer.
7. If status 30-31: extract redirect URL from meta. Do NOT follow automatically
(return to caller, let nav module handle, with redirect limit of 5).
8. If status 10-11: return status so UI can prompt for input.
9. Other statuses: set meta as error message.
10. Close connection.
Return 0 on success, -1 on network error. */

int proto_gopher_fetch(const char *url, struct document *doc,
struct proto_response *resp);
/* Fetch a Gopher URL.
1. Parse URL to extract host, port, type, selector.
2. Connect via net_connect() directly (no proxy needed).
3. Send "<selector>\r\n".
4. Read response into doc->raw_buffer until connection closes.
5. Gopher has no status codes — assume success if data received.
6. Close connection.
Return 0 on success, -1 on error. */
```

---

### Phase 5: Polish — UI Dialogs

#### Module: ui (ui.h / ui.c)

All dialogs are **modal overlays** painted on top of the viewport. They save the screen region they occlude and restore it on close.

```c
int ui_url_input(char *buf, uint16_t buf_size);
/* Display URL input bar over the status line area.
Show "URL: " prompt with text input field.
Handle typing, backspace, escape (cancel), enter (confirm).
Return 1 if user entered a URL (in buf), 0 if cancelled. */

int ui_bookmark_select(char *url_buf, uint16_t buf_size);
/* Display bookmark list as a modal centered box.
Show bookmarks with highlight-bar selection (like the main viewport).
Up/down to select, Enter to choose, Esc to cancel.
Return 1 if bookmark selected (URL in url_buf), 0 if cancelled. */

void ui_help(void);
/* Display help screen as full-viewport overlay.
Show keyboard shortcuts and usage info.
Any key dismisses. */

int ui_input_prompt(const char *prompt, char *buf, uint16_t buf_size);
/* For Gemini status 10 (input requested).
Display prompt text and input field.
Return 1 if input provided, 0 if cancelled. */

void ui_error(const char *message);
/* Display error message in a small centered box.
ATTR_ERROR colors. Any key dismisses. */

int ui_confirm(const char *message);
/* Yes/No confirmation dialog. Return 1 for yes, 0 for no. */

void ui_status_msg(const char *message);
/* Briefly display a message on the status bar.
For transient notifications like "Bookmark saved" or "Connecting..." */
```

#### Module: bookmark (bookmark.h / bookmark.c)

```c
/* Bookmarks stored as a simple text file: BOOKMARKS.GEM
Format is just gemtext — each bookmark is a link line:
=> gemini://example.com/ Example Site
This means the bookmark file can itself be rendered by the browser. */

int bm_load(const char *filename);
int bm_save(const char *filename);
int bm_add(const char *url, const char *title);
int bm_remove(uint8_t index);
int bm_count(void);
const char *bm_get_url(uint8_t index);
const char *bm_get_title(uint8_t index);
```

#### Module: config (config.h / config.c)

```c
/* Configuration stored as GEMSHELL.INI:
[network]
proxy_host=192.168.1.100
proxy_port=1965
timeout=10

[display]
mode=25
color_scheme=default

[bookmarks]
file=BOOKMARKS.GEM
*/

int cfg_load(const char *filename);
const char *cfg_get(const char *section, const char *key);
int cfg_get_int(const char *section, const char *key, int default_val);
```

---

### Phase 6: EMS/XMS Page Caching

#### Module: ems (ems.h / ems.c)

```c
int ems_available(void);
uint16_t ems_free_pages(void);
void FAR *ems_frame_ptr(void);
int ems_alloc(uint16_t pages, uint16_t *handle);
int ems_free(uint16_t handle);
int ems_map(uint16_t handle, uint16_t logical_page, uint8_t slot);
```

Uses INT 67h. Detection via checking for "EMMXXXX0" device driver name at the INT 67h vector.

#### Module: xms (xms.h / xms.c)

```c
int xms_available(void);
uint16_t xms_free_kb(void);
int xms_alloc(uint16_t kb, uint16_t *handle);
int xms_free(uint16_t handle);
int xms_copy_to(uint16_t handle, uint32_t offset, const void FAR *src, uint32_t bytes);
int xms_copy_from(uint16_t handle, uint32_t offset, void FAR *dest, uint32_t bytes);
```

Uses INT 2Fh AX=4300h for detection, then XMS driver entry point for operations.

#### Module: cache (cache.h / cache.c)

```c
/* Unified page cache — uses best available memory */
void cache_init(void);
/* Detect EMS, then XMS. Set up available cache slots.
On 32-bit build: use flat heap instead. */

int cache_store_page(const struct document *doc, uint8_t *slot_id);
/* Copy doc->raw_buffer + metadata into a cache slot.
Return 0 on success, -1 if no cache available. */

int cache_retrieve_page(uint8_t slot_id, struct document *doc);
/* Restore raw_buffer + metadata from cache into doc.
Return 0 on success, -1 if slot invalid/empty. */

void cache_discard(uint8_t slot_id);
void cache_discard_all(void);
```

---

### Phase 7: 32-Bit Build + Native TLS

- Add `wcc386` build target to makefile.
- `compat.h` already handles the abstraction.
- Integrate Watt-32 as TCP stack for 32-bit build.
- Optionally integrate BearSSL for native TLS (no proxy needed).
- EMS/XMS modules compile as no-ops in 32-bit (cache uses flat heap).

---

### Phase 8: Testing Matrix

Test on all of the following:

```
DOSBox — quick iteration, good for UI testing
DOSBox-X — better hardware emulation, EMS/XMS support
86Box — accurate hardware emulation, test real NIC drivers
FreeDOS VM — VirtualBox or QEMU, real FreeDOS install, packet driver + mTCP
Real hardware — if available: 286, 386, 486 machines with NE2000 or 3Com NIC
```

Test scenarios:
- Local .gmi file rendering (various sizes, edge cases)
- Local .gophermap rendering
- Word wrap with long lines, no-space lines, empty lines
- Pages with 0 links, 1 link, 255 links
- Page larger than MAX_PAGE_SIZE (truncation)
- EMS caching: navigate 10+ pages, back-button through all
- Proxy connection: fetch real Gemini pages
- Direct Gopher: fetch real Gopher menus
- Error handling: unreachable host, invalid URL, malformed response
- 80x50 mode toggle mid-session
- Bookmark add/remove/select

---

## Implementation Order Summary

This is the strict build order. Each phase produces a testable artifact.

```
Phase 1 — TESTABLE: loads .gmi file from disk, renders with NC-style UI
1. compat.h
2. util.h / util.c
3. screen.h / screen.c
4. kbd.h / kbd.c
5. doc.h / doc.c
6. gemtext.h / gemtext.c
7. viewport.h / viewport.c
8. gemshell.c (Phase 1 main — offline viewer)
9. makefile (16-bit target)
10. test/test.gmi (sample file)

Phase 2 — TESTABLE: also loads .gophermap files
11. gopher.h / gopher.c
12. test/test.gophermap

Phase 3 — TESTABLE: URL bar, history, navigation between local files
13. nav.h / nav.c (URL parsing, history stack)
14. ui.h / ui.c (URL input bar only, minimal)
15. Update gemshell.c event loop for navigation

Phase 4 — TESTABLE: fetches live Gemini pages via proxy, live Gopher direct
16. net.h / net.c (mTCP wrapper)
17. proto.h / proto.c (Gemini + Gopher protocol)
18. proxy/gemprox.py
19. Update gemshell.c for network fetch
20. config.h / config.c (proxy settings)

Phase 5 — TESTABLE: bookmarks, help, search, full UI
21. bookmark.h / bookmark.c
22. ui.c (all dialogs: bookmarks, help, input prompt, error, search)
23. config.c (full INI support)

Phase 6 — TESTABLE: back-button uses cached pages
24. ems.h / ems.c
25. xms.h / xms.c
26. cache.h / cache.c
27. Integrate cache into nav module

Phase 7 — TESTABLE: 32-bit binary with optional native TLS
28. makefile 32-bit target
29. net.c Watt-32 backend (ifdef)
30. Optional BearSSL integration

Phase 8 — Testing and hardening
31. Test matrix execution
32. Edge case fixes
33. README.md and user documentation
```

---

## Code Style Rules

- C89/C90 compatible. No C99 features (no `//` comments, no mixed declarations and code, no variable-length arrays).
- All comments use `/* */` style.
- 4-space indentation. No tabs.
- Functions should be short (< 60 lines preferred). Extract helpers.
- All functions that can fail return int (0 = success, -1 = failure) unless they have a natural return value.
- No global mutable state except: `scr_rows`, `scr_cols`, and the main `document`/`viewport_state`/`nav_state` instances in gemshell.c.
- All string operations must be bounds-checked. Use `strncpy`/`FSTRNCPY` and explicit length tracking. Never `strcpy` into a fixed buffer without checking.
- Far pointer arithmetic: never assume segment continuity. Don't increment a far pointer past 64K boundary in 16-bit builds. The `raw_buffer` should be allocated as a single chunk ≤ 64K in 16-bit mode.
- When in doubt about 16-bit safety, add a comment explaining the constraint.

---

## Test Files

### test/test.gmi
```
# Welcome to GemShell Test Page

This is a test page for the GemShell browser. It exercises all gemtext line types and various edge cases.

## Navigation Links

=> gemini://geminiprotocol.net/ Gemini Protocol Official Site
=> gemini://cosmic.voyage/ Cosmic Voyage — collaborative fiction
=> gemini://rawtext.club/ rawtext.club

## Text Formatting

This is a plain text paragraph that should word-wrap at the viewport width. It contains enough text to verify that wrapping works correctly across multiple lines and that the margin is consistent.

### Subheading Level 3

* First list item
* Second list item with more text that might need wrapping if the line is long enough to exceed the viewport width
* Third list item

> This is a blockquote. It should appear in a distinct color with a left border marker.
> Second line of the blockquote continues here.

## Preformatted Block

` `` test
____ ____ _ _ _
/ ___| ___ _ __ ___ / ___|| |__ ___| | |
| | _ / _ \ '_ ` _ \\___ \| '_ \ / _ \ | |
| |_| | __/ | | | | |___) | | | | __/ | |
\____|\___|_| |_| |_|____/|_| |_|\___|_|_|
` ``

## More Links

=> gemini://example.com/long/path/to/a/resource A link with a long path
=> gopher://gopher.floodgap.com/ Floodgap Gopher (cross-protocol)
=> /relative/path A relative link

## Edge Cases

A line that has no blank lines around it.
Another line immediately after.



Three blank lines above this one.

=> gemini://example.com/ Link with no display text after URL

The end.
```

NOTE: The triple-backtick lines above have a space inserted to prevent markdown parsing issues. In the actual test.gmi file, they should be proper triple backticks with no space: three backtick characters in a row.

### test/test.gophermap
```
iWelcome to the Test Gophermap fake (NULL) 0
i fake (NULL) 0
1Floodgap Home / gopher.floodgap.com 70
0About This Server /about.txt gopher.floodgap.com 70
i fake (NULL) 0
iThis is an informational line that provides context. fake (NULL) 0
7Search Veronica-2 /v2/vs gopher.floodgap.com 70
i fake (NULL) 0
9Binary File /files/archive.zip gopher.floodgap.com 70
IImage File /images/photo.gif gopher.floodgap.com 70
3Error: this resource has moved /old/path gopher.floodgap.com 70
i fake (NULL) 0
iEnd of gophermap. fake (NULL) 0
.
```
