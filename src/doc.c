/* doc.c -- document model management */
#include "compat.h"
#include "doc.h"
#include <stdio.h>
#include <string.h>

int doc_init(struct document *doc)
{
    /* Allocate MAX_PAGE_SIZE+1 bytes: content + null terminator.
       In 16-bit mode MAX_PAGE_SIZE=0xFFFE, so +1=0xFFFF fits in size_t. */
    doc->raw_buffer = (char FAR *)FMALLOC(MAX_PAGE_SIZE + 1);
    if (doc->raw_buffer == NULL) return -1;

    doc->lines = (struct line_entry FAR *)FMALLOC(
        (uint32_t)MAX_DOC_LINES * sizeof(struct line_entry));
    if (doc->lines == NULL) {
        FFREE(doc->raw_buffer);
        doc->raw_buffer = NULL;
        return -1;
    }

    doc->line_capacity = (uint16_t)MAX_DOC_LINES;
    doc_reset(doc);
    return 0;
}

void doc_reset(struct document *doc)
{
    doc->line_count         = 0;
    doc->link_count         = 0;
    doc->total_display_rows = 0;
    doc->raw_size           = 0;
    doc->protocol           = 0;
    doc->url[0]             = '\0';
    doc->title[0]           = '\0';
}

void doc_free(struct document *doc)
{
    if (doc->raw_buffer != NULL) {
        FFREE(doc->raw_buffer);
        doc->raw_buffer = NULL;
    }
    if (doc->lines != NULL) {
        FFREE(doc->lines);
        doc->lines = NULL;
    }
}

int doc_load_file(struct document *doc, const char *filename)
{
    FILE *f;
    char FAR *ptr;
    uint32_t total;
    uint32_t chunk;
    size_t   got;

    f = fopen(filename, "rb");
    if (f == NULL) return -1;

    ptr   = doc->raw_buffer;
    total = 0;

    while (total < MAX_PAGE_SIZE) {
        chunk = MAX_PAGE_SIZE - total;
        if (chunk > 512) chunk = 512;

        got = fread(ptr, 1, (size_t)chunk, f);
        if (got == 0) break;
        ptr   += got;
        total += (uint32_t)got;
    }

    fclose(f);
    doc->raw_size = total;

    strncpy(doc->url, filename, sizeof(doc->url) - 1);
    doc->url[sizeof(doc->url) - 1] = '\0';

    return 0;
}
