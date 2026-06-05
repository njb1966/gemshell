/* gopher.h -- gophermap parser interface */
#ifndef GOPHER_H
#define GOPHER_H

#include "compat.h"
#include "doc.h"

int gopher_parse(struct document *doc, uint8_t viewport_cols);

#endif /* GOPHER_H */
