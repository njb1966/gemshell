/* gemtext.h -- gemtext parser interface */
#ifndef GEMTEXT_H
#define GEMTEXT_H

#include "doc.h"

int gemtext_parse(struct document *doc, uint8_t viewport_cols);

#endif /* GEMTEXT_H */
