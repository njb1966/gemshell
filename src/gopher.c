/* gopher.c -- gophermap parser */
#include "compat.h"
#include "doc.h"
#include "gopher.h"

/* Identical word-wrap logic to gemtext.c */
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
        pos += w;
        found_break:
        lines++;
    }

    return (lines == 0) ? 1 : lines;
}

int gopher_parse(struct document *doc, uint8_t viewport_cols)
{
    char FAR       *buf;
    uint32_t        size;
    uint32_t        i;
    char FAR       *line_start;
    uint16_t        line_len;
    uint16_t        cur_display_row;
    struct line_entry FAR *entry;
    uint8_t         link_num;
    int             title_found;

    /* URL construction zone: space after raw document data */
    char FAR       *url_ptr;
    char FAR       *url_end;

    /* Field pointers and lengths (display, selector, host, port) */
    char FAR       *field[4];
    uint16_t        flen[4];

    buf             = doc->raw_buffer;
    size            = doc->raw_size;
    cur_display_row = 0;
    link_num        = 0;
    title_found     = 0;
    doc->line_count = 0;

    if (size == 0) return 0;

    if (size < MAX_PAGE_SIZE)
        buf[size] = '\0';
    else
        buf[size - 1] = '\0';

    /* URL zone starts immediately after the raw data */
    url_ptr = buf + (uint16_t)(size + 1);
    url_end = buf + MAX_PAGE_SIZE;  /* one past last writable byte */

    line_start = buf;
    i = 0;

    while (i <= size && doc->line_count < doc->line_capacity) {
        if (i < size && buf[i] != '\n') {
            i++;
            continue;
        }

        if (i < size) buf[i] = '\0';

        line_len = (uint16_t)(buf + i - line_start);
        if (line_len > 0 && line_start[line_len - 1] == '\r') {
            line_start[line_len - 1] = '\0';
            line_len--;
        }

        /* Skip empty lines and the end-of-gophermap marker */
        if (line_len == 0) goto next_line;
        if (line_len == 1 && line_start[0] == '.') goto next_line;

        {
            char     type_ch;
            uint8_t  line_type;
            int      is_link;
            char FAR *p;
            uint16_t  rem;
            int       fi;

            type_ch = line_start[0];

            /* Tokenize the four tab-separated fields after the type char */
            p   = line_start + 1;
            rem = (line_len > 0) ? line_len - 1 : 0;

            for (fi = 0; fi < 4; fi++) {
                field[fi] = line_start + 1;  /* safe default: empty at start */
                flen[fi]  = 0;
            }
            for (fi = 0; fi < 4 && rem > 0; fi++) {
                uint16_t len = 0;
                field[fi] = p;
                while (len < rem && p[len] != '\t') len++;
                flen[fi] = len;
                if (len < rem && p[len] == '\t') {
                    p[len] = '\0';  /* replace tab with null */
                    rem -= len + 1;
                    p   += len + 1;
                } else {
                    /* last field */
                    fi++;
                    break;
                }
            }

            /* Classify by type character */
            is_link = 0;
            switch (type_ch) {
                case 'i': line_type = LT_INFO;        break;
                case '0': line_type = LT_LINK;        is_link = 1; break;
                case '1': line_type = LT_LINK_DIR;    is_link = 1; break;
                case '7': line_type = LT_LINK_SEARCH; is_link = 1; break;
                case '3': line_type = LT_ERROR;       break;
                case '9': /* fall through */
                case '5': /* fall through */
                case 'g': /* fall through */
                case 'I': /* fall through */
                case 'p': line_type = LT_LINK_BINARY; is_link = 1; break;
                default:  line_type = LT_INFO;        break;
            }

            entry             = &doc->lines[doc->line_count];
            entry->text       = field[0];
            entry->text_len   = flen[0];
            entry->url        = NULL;
            entry->url_len    = 0;
            entry->link_index = 0;
            entry->type       = line_type;

            /* Build gopher:// URL for link types */
            if (is_link && flen[2] > 0) {
                char FAR *url_start = url_ptr;
                int       url_ok    = 1;
                uint16_t  fi2;

#define UPUT(c)    do { if (url_ok && url_ptr < url_end) *url_ptr++ = (char)(c); \
                        else url_ok = 0; } while (0)
#define USTR(s)    do { const char *_s = (s); \
                        while (*_s) { UPUT(*_s); _s++; } } while (0)
#define UFAR(p,n)  do { for (fi2 = 0; fi2 < (n); fi2++) UPUT((p)[fi2]); } while (0)

                USTR("gopher://");
                UFAR(field[2], flen[2]);        /* host */
                UPUT(':');
                if (flen[3] > 0) {
                    UFAR(field[3], flen[3]);    /* port */
                } else {
                    USTR("70");
                }
                UPUT('/');
                UPUT(type_ch);
                UFAR(field[1], flen[1]);        /* selector */
                UPUT('\0');

#undef UPUT
#undef USTR
#undef UFAR

                if (url_ok) {
                    entry->url     = url_start;
                    entry->url_len = (uint16_t)(url_ptr - url_start) - 1;
                    if (link_num < 255) link_num++;
                    entry->link_index = link_num;
                } else {
                    /* Roll back on overflow; lose the link */
                    url_ptr = url_start;
                    is_link = 0;
                }
            }

            /* Word-wrap / display row assignment */
            if (is_link && entry->link_index > 0) {
                entry->wrap_lines = 1;
            } else {
                entry->wrap_lines = calc_wrap_lines(
                    entry->text, entry->text_len,
                    (uint8_t)(viewport_cols > 2 ? viewport_cols - 2 : 1));
            }

            entry->display_row  = cur_display_row;
            cur_display_row    += entry->wrap_lines;

            /* Use first non-empty info line as document title */
            if (!title_found && line_type == LT_INFO && flen[0] > 0) {
                uint16_t tlen = flen[0];
                if (tlen >= (uint16_t)sizeof(doc->title))
                    tlen = (uint16_t)sizeof(doc->title) - 1;
                FSTRNCPY(doc->title, field[0], tlen);
                doc->title[tlen] = '\0';
                title_found = 1;
            }

            doc->line_count++;
        }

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
