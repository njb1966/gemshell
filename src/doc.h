/* doc.h -- document model */
#ifndef DOC_H
#define DOC_H

#include "compat.h"

enum line_type {
    LT_TEXT,
    LT_LINK,
    LT_LINK_DIR,
    LT_LINK_SEARCH,
    LT_LINK_BINARY,
    LT_H1,
    LT_H2,
    LT_H3,
    LT_LIST,
    LT_QUOTE,
    LT_PRE_TOGGLE,
    LT_PRE,
    LT_INFO,
    LT_ERROR,
    LT_SEPARATOR
};

struct line_entry {
    char FAR    *text;
    char FAR    *url;
    uint16_t     text_len;
    uint16_t     url_len;
    uint16_t     display_row;
    uint8_t      wrap_lines;
    uint8_t      type;
    uint8_t      link_index;
};

struct document {
    char FAR            *raw_buffer;
    uint32_t             raw_size;

    struct line_entry FAR *lines;
    uint16_t             line_count;
    uint16_t             line_capacity;

    uint16_t             total_display_rows;
    uint8_t              link_count;

    uint8_t              protocol;
    char                 url[512];
    char                 title[80];
};

int  doc_init(struct document *doc);
void doc_reset(struct document *doc);
void doc_free(struct document *doc);
int  doc_load_file(struct document *doc, const char *filename);

#endif /* DOC_H */
