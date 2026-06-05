/* viewport.c -- document rendering and scrolling */
#include "compat.h"
#include "doc.h"
#include "screen.h"
#include "viewport.h"
#include <stdio.h>

/* CP437 characters */
#define CH_ARROW     '\x10'   /* right-pointing triangle */
#define CH_BULLET    '\xf9'   /* small bullet */
#define CH_VBAR      '\xb3'   /* vertical bar box-drawing */
#define CH_HBAR      '\xc4'   /* horizontal bar box-drawing */

/* -----------------------------------------------------------------------
   Internal helpers
   ----------------------------------------------------------------------- */

static attr_t attr_for_type(uint8_t type)
{
    switch (type) {
        case LT_H1:          return ATTR_H1;
        case LT_H2:          return ATTR_H2;
        case LT_H3:          return ATTR_H3;
        case LT_LINK:        return ATTR_LINK;
        case LT_LINK_DIR:    return ATTR_LINK;
        case LT_LINK_SEARCH: return ATTR_LINK;
        case LT_LINK_BINARY: return ATTR_LINK;
        case LT_LIST:        return ATTR_LIST;
        case LT_QUOTE:       return ATTR_QUOTE;
        case LT_PRE:         return ATTR_PRE;
        case LT_INFO:        return ATTR_TEXT;
        case LT_ERROR:       return ATTR_ERROR;
        case LT_SEPARATOR:   return ATTR_SEPARATOR;
        default:             return ATTR_TEXT;
    }
}

/* Binary search: find index of doc line containing display_row.
   Returns -1 if past end of document.
   LT_PRE_TOGGLE lines have wrap_lines=0, so (display_row + 0) <= target
   always pushes lo past them — no special case needed. */
static int find_line_for_row(struct document *doc, uint16_t display_row)
{
    int lo, hi, mid;
    struct line_entry FAR *lines;
    struct line_entry FAR *e;

    if (doc->line_count == 0) return -1;
    lines = doc->lines;
    lo = 0;
    hi = (int)doc->line_count - 1;

    while (lo <= hi) {
        mid = (lo + hi) / 2;
        e = &lines[mid];

        if (e->display_row > display_row) {
            hi = mid - 1;
        } else if ((uint16_t)(e->display_row + e->wrap_lines) <= display_row) {
            lo = mid + 1;
        } else {
            return mid;
        }
    }
    return -1;
}

/* Given far text of len chars and effective width w, return the text
   offset where the nth wrapped line starts (n is 0-based). */
static uint16_t wrap_start(const char FAR *text, uint16_t len,
                            uint8_t w, uint8_t n)
{
    uint16_t pos;
    uint8_t  wrap;
    uint16_t scan;
    uint16_t min_scan;

    if (n == 0 || w == 0) return 0;
    pos = 0;

    for (wrap = 0; wrap < n && pos < len; wrap++) {
        if (len - pos <= (uint16_t)w) break;
        scan     = pos + w;
        min_scan = pos + w - w / 3;
        if (min_scan <= pos) min_scan = pos + 1;
        while (scan > min_scan) {
            if (text[scan] == ' ') { pos = scan + 1; goto next; }
            scan--;
        }
        pos += w;
        next:;
    }
    return pos;
}

/* Build "[N]> " link prefix into buf, return length. */
static uint8_t link_prefix(char *buf, uint8_t n)
{
    uint8_t pos;
    buf[0] = '[';
    pos = 1;
    if (n >= 100) {
        buf[pos++] = (char)('0' + n / 100);
        buf[pos++] = (char)('0' + (n / 10) % 10);
        buf[pos++] = (char)('0' + n % 10);
    } else if (n >= 10) {
        buf[pos++] = (char)('0' + n / 10);
        buf[pos++] = (char)('0' + n % 10);
    } else {
        buf[pos++] = (char)('0' + n);
    }
    buf[pos++] = ']';
    buf[pos++] = CH_ARROW;
    buf[pos++] = ' ';
    buf[pos]   = '\0';
    return pos;
}

/* Render one wrapped sub-line to screen row. */
static void render_wrap_line(uint8_t srow,
                              const char *pfx, attr_t pfx_attr, uint8_t pfx_len,
                              const char FAR *text, uint16_t text_len,
                              uint8_t woff, uint8_t eff_w,
                              attr_t txt_attr, attr_t fill_attr)
{
    uint16_t start;
    uint16_t slice;
    uint16_t remaining;
    uint16_t scan;
    uint16_t min_scan;
    uint8_t  col;

    col = 0;

    if (woff == 0) {
        scr_putstr(srow, col, pfx, pfx_attr);
    } else {
        scr_fill(srow, col, pfx_len, ' ', fill_attr);
    }
    col += pfx_len;

    start     = wrap_start(text, text_len, eff_w, woff);
    remaining = text_len - start;

    if (remaining <= (uint16_t)eff_w) {
        slice = remaining;
    } else {
        scan     = start + eff_w;
        min_scan = start + eff_w - eff_w / 3;
        if (min_scan <= start) min_scan = start + 1;
        slice = eff_w;
        while (scan > min_scan) {
            if (text[scan] == ' ') { slice = scan - start; break; }
            scan--;
        }
    }

    scr_putstr_far(srow, col, text + start, slice, txt_attr);
    col += (uint8_t)(slice <= 255 ? slice : 255);

    if (col < scr_cols)
        scr_fill(srow, col, (uint8_t)(scr_cols - col), ' ', fill_attr);
}

/* -----------------------------------------------------------------------
   Viewport API
   ----------------------------------------------------------------------- */

void vp_init(struct viewport_state *vp, struct document *doc)
{
    vp->doc             = doc;
    vp->scroll_row      = 0;
    vp->viewport_top    = 1;
    vp->viewport_height = (uint8_t)(scr_rows - 4);
    vp->viewport_cols   = (uint8_t)(scr_cols - 2);
    vp->selected_link   = (doc->link_count > 0) ? 1 : 0;
}

void vp_paint_chrome(struct viewport_state *vp)
{
    struct document *doc;
    uint8_t sep_row, status_row, hot_row;
    char    sbuf[81];
    uint16_t pct;
    uint8_t  c;

    doc        = vp->doc;
    sep_row    = (uint8_t)(vp->viewport_top + vp->viewport_height);
    status_row = (uint8_t)(sep_row + 1);
    hot_row    = (uint8_t)(scr_rows - 1);

    /* Title bar */
    scr_fillrow(0, ' ', ATTR_TITLEBAR);
    scr_putstr(0, 1, "GemShell", ATTR_TITLEBAR);
    if (doc->url[0] != '\0')
        scr_putstr(0, 11, doc->url, ATTR_TITLEBAR);

    /* Separator */
    scr_fillrow(sep_row, CH_HBAR, ATTR_SEPARATOR);

    /* Status bar */
    scr_fillrow(status_row, ' ', ATTR_STATUSBAR);

    if (doc->total_display_rows <= vp->viewport_height) {
        pct = 100;
    } else {
        pct = (uint16_t)((uint32_t)(vp->scroll_row + vp->viewport_height)
              * 100 / doc->total_display_rows);
        if (pct > 100) pct = 100;
    }

    sprintf(sbuf, " Lnk %u/%u  Rows %u-%u/%u  %u%%",
        (unsigned)vp->selected_link,
        (unsigned)doc->link_count,
        (unsigned)(vp->scroll_row + 1),
        (unsigned)(vp->scroll_row + vp->viewport_height),
        (unsigned)doc->total_display_rows,
        (unsigned)pct);
    sbuf[80] = '\0';
    scr_putstr(status_row, 0, sbuf, ATTR_STATUSBAR);

    /* Hotkey bar */
    scr_fillrow(hot_row, ' ', ATTR_HOTKEY_LABEL);
    c = 0;
    scr_putstr(hot_row, c, "F1",    ATTR_HOTKEY_KEY);   c += 2;
    scr_putstr(hot_row, c, " Help ",ATTR_HOTKEY_LABEL); c += 6;
    scr_putstr(hot_row, c, "F2",    ATTR_HOTKEY_KEY);   c += 2;
    scr_putstr(hot_row, c, " Open ",ATTR_HOTKEY_LABEL); c += 6;
    scr_putstr(hot_row, c, "F5",    ATTR_HOTKEY_KEY);   c += 2;
    scr_putstr(hot_row, c, " Marks",ATTR_HOTKEY_LABEL); c += 6;
    scr_putstr(hot_row, c, " Tab",  ATTR_HOTKEY_KEY);   c += 4;
    scr_putstr(hot_row, c, " Next ",ATTR_HOTKEY_LABEL); c += 6;
    scr_putstr(hot_row, c, "F9",    ATTR_HOTKEY_KEY);   c += 2;
    scr_putstr(hot_row, c, " 50ln ",ATTR_HOTKEY_LABEL); c += 6;
    scr_putstr(hot_row, c, "ESC",   ATTR_HOTKEY_KEY);   c += 3;
    scr_putstr(hot_row, c, " Quit", ATTR_HOTKEY_LABEL);
}

void vp_paint(struct viewport_state *vp)
{
    uint8_t  sr;
    uint16_t dr;
    int      li;
    struct line_entry FAR *entry;
    attr_t   base_attr;
    attr_t   fill_attr;
    char     pbuf[8];
    uint8_t  plen;
    uint8_t  woff;
    uint8_t  eff_w;

    for (sr = 0; sr < vp->viewport_height; sr++) {
        uint8_t srow;
        srow = (uint8_t)(vp->viewport_top + sr);
        dr   = vp->scroll_row + sr;

        li = find_line_for_row(vp->doc, dr);
        if (li < 0) {
            scr_fillrow(srow, ' ', ATTR_TEXT);
            continue;
        }

        entry     = &vp->doc->lines[li];
        woff      = (uint8_t)(dr - entry->display_row);
        base_attr = attr_for_type(entry->type);
        fill_attr = base_attr;

        if (entry->link_index > 0 &&
            entry->link_index == vp->selected_link) {
            base_attr = ATTR_LINK_SEL;
            fill_attr = ATTR_LINK_SEL;
        }

        switch (entry->type) {
            case LT_SEPARATOR:
            case LT_PRE_TOGGLE:
                scr_fillrow(srow, ' ', fill_attr);
                break;

            case LT_LINK:
            case LT_LINK_DIR:
            case LT_LINK_SEARCH:
            case LT_LINK_BINARY:
                plen  = link_prefix(pbuf, entry->link_index);
                eff_w = (uint8_t)(vp->viewport_cols - plen);
                render_wrap_line(srow, pbuf,
                    (entry->link_index == vp->selected_link)
                        ? ATTR_LINK_SEL : ATTR_LINK_NUM,
                    plen,
                    entry->text, entry->text_len,
                    woff, eff_w, base_attr, fill_attr);
                break;

            case LT_H1:
            case LT_H2:
            case LT_H3: {
                uint8_t used;
                uint16_t tlen;
                tlen = entry->text_len;
                if (tlen > (uint16_t)(scr_cols - 2)) tlen = scr_cols - 2;
                scr_fill(srow, 0, 1, ' ', base_attr);
                scr_putstr_far(srow, 1, entry->text, tlen, base_attr);
                used = (uint8_t)(1 + tlen);
                if (used < scr_cols)
                    scr_fill(srow, used, (uint8_t)(scr_cols - used), ' ', base_attr);
                break;
            }

            case LT_LIST:
                pbuf[0] = ' '; pbuf[1] = CH_BULLET; pbuf[2] = ' '; pbuf[3] = '\0';
                eff_w = (uint8_t)(vp->viewport_cols - 3);
                render_wrap_line(srow, pbuf, base_attr, 3,
                    entry->text, entry->text_len,
                    woff, eff_w, base_attr, fill_attr);
                break;

            case LT_QUOTE:
                pbuf[0] = ' '; pbuf[1] = CH_VBAR; pbuf[2] = ' '; pbuf[3] = '\0';
                eff_w = (uint8_t)(vp->viewport_cols - 3);
                render_wrap_line(srow, pbuf, base_attr, 3,
                    entry->text, entry->text_len,
                    woff, eff_w, base_attr, fill_attr);
                break;

            case LT_PRE: {
                uint16_t tlen;
                tlen = entry->text_len;
                if (tlen > (uint16_t)(scr_cols - 1)) tlen = scr_cols - 1;
                scr_fill(srow, 0, 1, ' ', base_attr);
                scr_putstr_far(srow, 1, entry->text, tlen, base_attr);
                {
                    uint8_t used;
                    used = (uint8_t)(1 + tlen);
                    if (used < scr_cols)
                        scr_fill(srow, used, (uint8_t)(scr_cols - used), ' ', base_attr);
                }
                break;
            }

            default:
                /* LT_TEXT, LT_INFO, LT_ERROR: 2-space margin */
                pbuf[0] = ' '; pbuf[1] = ' '; pbuf[2] = '\0';
                eff_w = (uint8_t)(vp->viewport_cols - 2);
                render_wrap_line(srow, pbuf, base_attr, 2,
                    entry->text, entry->text_len,
                    woff, eff_w, base_attr, fill_attr);
                break;
        }
    }

    vp_paint_chrome(vp);
}

/* -----------------------------------------------------------------------
   Scrolling
   ----------------------------------------------------------------------- */

static void clamp_scroll(struct viewport_state *vp)
{
    uint16_t max_scroll;

    if (vp->doc->total_display_rows <= vp->viewport_height) {
        vp->scroll_row = 0;
        return;
    }
    max_scroll = vp->doc->total_display_rows - vp->viewport_height;
    if (vp->scroll_row > max_scroll)
        vp->scroll_row = max_scroll;
}

void vp_scroll_up(struct viewport_state *vp, uint16_t lines)
{
    if (vp->scroll_row >= lines) vp->scroll_row -= lines;
    else                         vp->scroll_row  = 0;
    vp_paint(vp);
}

void vp_scroll_down(struct viewport_state *vp, uint16_t lines)
{
    vp->scroll_row += lines;
    clamp_scroll(vp);
    vp_paint(vp);
}

void vp_scroll_page_up(struct viewport_state *vp)
{
    if (vp->scroll_row >= vp->viewport_height)
        vp->scroll_row -= vp->viewport_height;
    else
        vp->scroll_row = 0;
    vp_paint(vp);
}

void vp_scroll_page_down(struct viewport_state *vp)
{
    vp->scroll_row += vp->viewport_height;
    clamp_scroll(vp);
    vp_paint(vp);
}

void vp_scroll_home(struct viewport_state *vp)
{
    vp->scroll_row = 0;
    vp_paint(vp);
}

void vp_scroll_end(struct viewport_state *vp)
{
    if (vp->doc->total_display_rows > vp->viewport_height)
        vp->scroll_row = vp->doc->total_display_rows - vp->viewport_height;
    else
        vp->scroll_row = 0;
    vp_paint(vp);
}

/* -----------------------------------------------------------------------
   Link selection
   ----------------------------------------------------------------------- */

static uint16_t link_disp_row(struct viewport_state *vp, uint8_t link_index)
{
    uint16_t i;
    struct line_entry FAR *lines;

    lines = vp->doc->lines;
    for (i = 0; i < vp->doc->line_count; i++) {
        if (lines[i].link_index == link_index) return lines[i].display_row;
    }
    return 0;
}

static void scroll_to_show(struct viewport_state *vp, uint16_t target_row)
{
    uint16_t vis_end;
    uint16_t center;

    vis_end = vp->scroll_row + vp->viewport_height;
    if (target_row >= vp->scroll_row && target_row < vis_end) return;

    center = (target_row >= (uint16_t)(vp->viewport_height / 2))
             ? target_row - vp->viewport_height / 2 : 0;
    vp->scroll_row = center;
    clamp_scroll(vp);
}

void vp_select_next_link(struct viewport_state *vp)
{
    if (vp->doc->link_count == 0) return;
    vp->selected_link = (vp->selected_link < vp->doc->link_count)
                        ? vp->selected_link + 1 : 1;
    scroll_to_show(vp, link_disp_row(vp, vp->selected_link));
    vp_paint(vp);
}

void vp_select_prev_link(struct viewport_state *vp)
{
    if (vp->doc->link_count == 0) return;
    vp->selected_link = (vp->selected_link > 1)
                        ? vp->selected_link - 1 : vp->doc->link_count;
    scroll_to_show(vp, link_disp_row(vp, vp->selected_link));
    vp_paint(vp);
}

void vp_select_link_by_number(struct viewport_state *vp, uint8_t num)
{
    if (num == 0 || num > vp->doc->link_count) return;
    vp->selected_link = num;
    scroll_to_show(vp, link_disp_row(vp, vp->selected_link));
    vp_paint(vp);
}

uint8_t vp_get_selected_link(struct viewport_state *vp)
{
    return vp->selected_link;
}

const char FAR *vp_get_link_url(struct viewport_state *vp, uint8_t link_index)
{
    uint16_t i;
    struct line_entry FAR *lines;

    lines = vp->doc->lines;
    for (i = 0; i < vp->doc->line_count; i++) {
        if (lines[i].link_index == link_index) return lines[i].url;
    }
    return NULL;
}
