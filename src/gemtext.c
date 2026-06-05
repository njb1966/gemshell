/* gemtext.c -- gemtext parser */
#include "compat.h"
#include "doc.h"
#include "gemtext.h"
#include <string.h>

/* Count wrapped screen rows for text of given length at viewport width.
   Uses actual text content for space detection. */
static uint8_t calc_wrap_lines(const char FAR *text, uint16_t len,
                                uint8_t viewport_cols)
{
    uint16_t pos;
    uint16_t remaining;
    uint8_t  lines;
    uint16_t w;
    uint16_t scan;
    uint16_t min_scan;

    if (len == 0 || viewport_cols == 0) return 1;

    w     = (uint16_t)viewport_cols;
    lines = 0;
    pos   = 0;

    while (pos < len) {
        remaining = len - pos;
        if (remaining <= w) {
            lines++;
            break;
        }
        scan     = pos + w;
        min_scan = pos + w - w / 3;
        if (min_scan <= pos) min_scan = pos + 1;

        while (scan > min_scan) {
            if (text[scan] == ' ') {
                pos = scan + 1;
                goto found_break;
            }
            scan--;
        }
        pos += w;  /* hard break */
        found_break:
        lines++;
    }

    return (lines == 0) ? 1 : lines;
}

static const char FAR *skip_spaces_far(const char FAR *p)
{
    while (*p == ' ' || *p == '\t') p++;
    return p;
}

static uint16_t token_len_far(const char FAR *p)
{
    uint16_t n = 0;
    while (p[n] != '\0' && p[n] != ' ' && p[n] != '\t') n++;
    return n;
}

static uint16_t rtrim_far(char FAR *p, uint16_t len)
{
    while (len > 0 && (p[len-1] == ' ' || p[len-1] == '\t' ||
                        p[len-1] == '\r')) {
        p[len-1] = '\0';
        len--;
    }
    return len;
}

int gemtext_parse(struct document *doc, uint8_t viewport_cols)
{
    char FAR       *buf;
    uint32_t        size;
    uint32_t        i;
    char FAR       *line_start;
    uint16_t        line_len;
    int             in_pre;
    uint16_t        cur_display_row;
    struct line_entry FAR *entry;
    uint8_t         link_num;
    int             title_found;

    buf          = doc->raw_buffer;
    size         = doc->raw_size;
    in_pre       = 0;
    cur_display_row = 0;
    link_num     = 0;
    title_found  = 0;
    doc->line_count = 0;

    if (size == 0) return 0;

    /* Null-terminate buffer safely */
    if (size < MAX_PAGE_SIZE)
        buf[size] = '\0';
    else
        buf[size - 1] = '\0';

    line_start = buf;
    i = 0;

    while (i <= size && doc->line_count < doc->line_capacity) {
        if (i < size && buf[i] != '\n') {
            i++;
            continue;
        }

        if (i < size) buf[i] = '\0';

        /* Compute line length and strip \r */
        line_len = (uint16_t)(buf + i - line_start);
        if (line_len > 0 && line_start[line_len - 1] == '\r') {
            line_start[line_len - 1] = '\0';
            line_len--;
        }

        entry             = &doc->lines[doc->line_count];
        entry->text       = line_start;
        entry->url        = NULL;
        entry->text_len   = 0;
        entry->url_len    = 0;
        entry->display_row = cur_display_row;
        entry->wrap_lines  = 1;
        entry->link_index  = 0;

        if (in_pre) {
            if (line_len >= 3 &&
                line_start[0] == '`' &&
                line_start[1] == '`' &&
                line_start[2] == '`') {
                in_pre = 0;
                entry->type      = LT_PRE_TOGGLE;
                entry->wrap_lines = 0;
                doc->line_count++;
                goto next_line;
            }
            entry->type     = LT_PRE;
            entry->text_len = (line_len <= viewport_cols) ? line_len
                                                           : viewport_cols;
            entry->wrap_lines = 1;

        } else if (line_len == 0) {
            entry->type      = LT_SEPARATOR;
            entry->wrap_lines = 1;

        } else if (line_len >= 3 &&
                   line_start[0] == '`' &&
                   line_start[1] == '`' &&
                   line_start[2] == '`') {
            in_pre = 1;
            entry->type      = LT_PRE_TOGGLE;
            entry->wrap_lines = 0;

        } else if (line_len >= 2 &&
                   line_start[0] == '=' &&
                   line_start[1] == '>') {
            const char FAR *p;
            uint16_t url_len;
            const char FAR *disp;
            uint16_t disp_len;

            p       = skip_spaces_far(line_start + 2);
            url_len = token_len_far(p);

            entry->url     = (char FAR *)p;
            entry->url_len = url_len;

            disp     = skip_spaces_far(p + url_len);
            disp_len = (uint16_t)FSTRLEN(disp);
            disp_len = rtrim_far((char FAR *)disp, disp_len);

            /* Null-terminate URL now that disp pointer is already saved */
            ((char FAR *)p)[url_len] = '\0';

            if (disp_len == 0) {
                entry->text     = entry->url;
                entry->text_len = url_len;
            } else {
                entry->text     = (char FAR *)disp;
                entry->text_len = disp_len;
            }

            entry->type      = LT_LINK;
            entry->wrap_lines = 1;
            if (link_num < 255) link_num++;
            entry->link_index = link_num;

        } else if (line_len >= 4 &&
                   line_start[0] == '#' &&
                   line_start[1] == '#' &&
                   line_start[2] == '#' &&
                   line_start[3] == ' ') {
            entry->type      = LT_H3;
            entry->text      = line_start + 4;
            entry->text_len  = line_len - 4;
            entry->wrap_lines = 1;

        } else if (line_len >= 3 &&
                   line_start[0] == '#' &&
                   line_start[1] == '#' &&
                   line_start[2] == ' ') {
            entry->type      = LT_H2;
            entry->text      = line_start + 3;
            entry->text_len  = line_len - 3;
            entry->wrap_lines = 1;

        } else if (line_len >= 2 &&
                   line_start[0] == '#' &&
                   line_start[1] == ' ') {
            entry->type      = LT_H1;
            entry->text      = line_start + 2;
            entry->text_len  = line_len - 2;
            entry->wrap_lines = 1;

            if (!title_found && entry->text_len > 0) {
                uint16_t tlen;
                tlen = entry->text_len;
                if (tlen >= (uint16_t)sizeof(doc->title))
                    tlen = (uint16_t)sizeof(doc->title) - 1;
                FSTRNCPY(doc->title, entry->text, tlen);
                doc->title[tlen] = '\0';
                title_found = 1;
            }

        } else if (line_len >= 2 &&
                   line_start[0] == '*' &&
                   line_start[1] == ' ') {
            entry->type      = LT_LIST;
            entry->text      = line_start + 2;
            entry->text_len  = line_len - 2;
            /* 3-char prefix " * ", so effective width is cols - 3 */
            entry->wrap_lines = calc_wrap_lines(
                entry->text, entry->text_len,
                (uint8_t)(viewport_cols > 3 ? viewport_cols - 3 : 1));

        } else if (line_len >= 2 &&
                   line_start[0] == '>' &&
                   line_start[1] == ' ') {
            entry->type      = LT_QUOTE;
            entry->text      = line_start + 2;
            entry->text_len  = line_len - 2;
            /* 3-char prefix " | " */
            entry->wrap_lines = calc_wrap_lines(
                entry->text, entry->text_len,
                (uint8_t)(viewport_cols > 3 ? viewport_cols - 3 : 1));

        } else {
            entry->type      = LT_TEXT;
            entry->text      = line_start;
            entry->text_len  = line_len;
            /* 2-char prefix "  " */
            entry->wrap_lines = calc_wrap_lines(
                entry->text, entry->text_len,
                (uint8_t)(viewport_cols > 2 ? viewport_cols - 2 : 1));
        }

        /* PRE_TOGGLE occupies no display rows */
        if (entry->type == LT_PRE_TOGGLE) {
            entry->display_row = cur_display_row;
        } else {
            entry->display_row = cur_display_row;
            cur_display_row   += entry->wrap_lines;
        }

        doc->line_count++;

        next_line:
        i++;
        line_start = buf + i;
    }

    doc->total_display_rows = cur_display_row;
    doc->link_count         = link_num;

    if (!title_found) {
        strncpy(doc->title, doc->url, sizeof(doc->title) - 1);
        doc->title[sizeof(doc->title) - 1] = '\0';
    }

    return 0;
}
