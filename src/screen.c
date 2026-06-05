/* screen.c -- direct VRAM screen output */
#include "compat.h"
#include "screen.h"

uint8_t scr_rows = 25;
uint8_t scr_cols = 80;

static uint16_t FAR *s_saved_screen = NULL;
static uint8_t s_saved_rows;   /* row count at scr_init time */
static uint8_t s_saved_cursor_row;
static uint8_t s_saved_cursor_col;
static int s_is_vga = 0;

/* -----------------------------------------------------------------------
   BIOS wrappers via #pragma aux (16-bit only)
   In 32-bit flat mode these would need different implementations.
   ----------------------------------------------------------------------- */

#ifndef __386__

uint8_t bios_read_rows(void);
#pragma aux bios_read_rows = \
    "push es"               \
    "mov  ax, 0x0040"       \
    "mov  es, ax"           \
    "mov  al, es:[0x0084]"  \
    "inc  al"               \
    "pop  es"               \
    value [al]              \
    modify [ax];

uint16_t bios_detect_vga(void);
#pragma aux bios_detect_vga = \
    "mov  ax, 0x1A00"      \
    "int  0x10"            \
    "cmp  al, 0x1A"        \
    "jne  not_vga"         \
    "cmp  bl, 7"           \
    "je   is_vga"          \
    "cmp  bl, 8"           \
    "je   is_vga"          \
    "not_vga:"             \
    "xor  ax, ax"          \
    "jmp  done_vga"        \
    "is_vga:"              \
    "mov  ax, 1"           \
    "done_vga:"            \
    value [ax]             \
    modify [ax bx];

void bios_cursor_hide(void);
#pragma aux bios_cursor_hide = \
    "mov  ah, 0x01"        \
    "mov  ch, 0x20"        \
    "mov  cl, 0x00"        \
    "int  0x10"            \
    modify [ax cx];

void bios_cursor_show(void);
#pragma aux bios_cursor_show = \
    "mov  ah, 0x01"        \
    "mov  ch, 0x06"        \
    "mov  cl, 0x07"        \
    "int  0x10"            \
    modify [ax cx];

uint16_t bios_cursor_get(void);
#pragma aux bios_cursor_get = \
    "mov  ah, 0x03"        \
    "xor  bh, bh"          \
    "int  0x10"            \
    value [dx]             \
    modify [ax bx cx dx];

void bios_cursor_set(uint16_t dxval);
#pragma aux bios_cursor_set parm [dx] = \
    "mov  ah, 0x02"        \
    "xor  bh, bh"          \
    "int  0x10"            \
    modify [ax bx dx];

void bios_set_50line(void);
#pragma aux bios_set_50line = \
    "mov  ax, 0x1112"      \
    "xor  bl, bl"          \
    "int  0x10"            \
    "mov  ah, 0x01"        \
    "mov  ch, 0x06"        \
    "mov  cl, 0x07"        \
    "int  0x10"            \
    modify [ax bx cx];

void bios_set_25line(void);
#pragma aux bios_set_25line = \
    "mov  ax, 0x1111"      \
    "xor  bl, bl"          \
    "int  0x10"            \
    "mov  ah, 0x01"        \
    "mov  ch, 0x06"        \
    "mov  cl, 0x07"        \
    "int  0x10"            \
    modify [ax bx cx];

#else  /* 32-bit stubs -- implement properly in Phase 7 */

static uint8_t bios_read_rows(void) { return 25; }
static uint16_t bios_detect_vga(void) { return 0; }
static void bios_cursor_hide(void) {}
static void bios_cursor_show(void) {}
static uint16_t bios_cursor_get(void) { return 0; }
static void bios_cursor_set(uint16_t dxval) { (void)dxval; }
static void bios_set_50line(void) {}
static void bios_set_25line(void) {}

#endif /* __386__ */

/* -----------------------------------------------------------------------
   Screen API
   ----------------------------------------------------------------------- */

void scr_init(void)
{
    uint16_t cursor;
    uint32_t screen_bytes;

    scr_rows = bios_read_rows();
    if (scr_rows < 25) scr_rows = 25;
    scr_cols = 80;
    s_saved_rows = scr_rows;

    s_is_vga = (bios_detect_vga() != 0);

    screen_bytes = (uint32_t)scr_rows * scr_cols * 2;
    s_saved_screen = (uint16_t FAR *)FMALLOC(screen_bytes);
    if (s_saved_screen != NULL) {
        FMEMCPY(s_saved_screen, VRAM_BASE, screen_bytes);
    }

    cursor = bios_cursor_get();
    s_saved_cursor_row = (uint8_t)(cursor >> 8);
    s_saved_cursor_col = (uint8_t)(cursor & 0xFF);

    bios_cursor_hide();
}

void scr_shutdown(void)
{
    uint32_t screen_bytes;
    uint16_t pos;

    if (s_saved_screen != NULL) {
        screen_bytes = (uint32_t)s_saved_rows * scr_cols * 2;
        FMEMCPY(VRAM_BASE, s_saved_screen, screen_bytes);
        FFREE(s_saved_screen);
        s_saved_screen = NULL;
    }

    pos = ((uint16_t)s_saved_cursor_row << 8) | s_saved_cursor_col;
    bios_cursor_set(pos);
    bios_cursor_show();
}

void scr_set_50line(int enable)
{
    if (!s_is_vga) return;
    if (enable) {
        bios_set_50line();
        scr_rows = 50;
    } else {
        bios_set_25line();
        scr_rows = 25;
    }
}

void scr_putch(uint8_t row, uint8_t col, char ch, attr_t attr)
{
    uint16_t FAR *vram;
    vram = VRAM_BASE + (uint16_t)row * scr_cols + col;
    *vram = ((uint16_t)attr << 8) | (uint8_t)ch;
}

void scr_putstr(uint8_t row, uint8_t col, const char *s, attr_t attr)
{
    uint16_t FAR *vram;

    vram = VRAM_BASE + (uint16_t)row * scr_cols + col;
    while (*s && col < scr_cols) {
        *vram++ = ((uint16_t)attr << 8) | (uint8_t)*s++;
        col++;
    }
}

void scr_putstr_far(uint8_t row, uint8_t col, const char FAR *s,
                    uint16_t len, attr_t attr)
{
    uint16_t FAR *vram;
    uint16_t i;

    vram = VRAM_BASE + (uint16_t)row * scr_cols + col;
    for (i = 0; i < len && col < scr_cols; i++, col++) {
        *vram++ = ((uint16_t)attr << 8) | (uint8_t)s[i];
    }
}

void scr_fill(uint8_t row, uint8_t col, uint8_t width, char ch, attr_t attr)
{
    uint16_t FAR *vram;
    uint16_t cell;
    uint8_t i;

    vram = VRAM_BASE + (uint16_t)row * scr_cols + col;
    cell = ((uint16_t)attr << 8) | (uint8_t)ch;
    for (i = 0; i < width && (uint8_t)(col + i) < scr_cols; i++) {
        *vram++ = cell;
    }
}

void scr_fillrow(uint8_t row, char ch, attr_t attr)
{
    scr_fill(row, 0, scr_cols, ch, attr);
}

void scr_setattr(uint8_t row, uint8_t col, uint8_t width, attr_t attr)
{
    uint16_t FAR *vram;
    uint8_t i;

    vram = VRAM_BASE + (uint16_t)row * scr_cols + col;
    for (i = 0; i < width && (uint8_t)(col + i) < scr_cols; i++, vram++) {
        *vram = (*vram & 0x00FF) | ((uint16_t)attr << 8);
    }
}

void scr_cursor_hide(void)  { bios_cursor_hide(); }
void scr_cursor_show(void)  { bios_cursor_show(); }

void scr_cursor_move(uint8_t row, uint8_t col)
{
    bios_cursor_set(((uint16_t)row << 8) | col);
}
