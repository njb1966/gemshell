/* ui.h -- input bar and status message helpers */
#ifndef UI_H
#define UI_H

#include "compat.h"

/* Prompt for a URL/path in the status bar row.
   Writes result into buf[0..size-1].
   Returns 1 if user pressed Enter (buf filled), 0 if Esc or empty. */
int ui_url_input(char *buf, uint16_t size);

/* Show a one-line message in the status bar using the given attribute. */
void ui_status_msg(const char *msg, attr_t attr);

#endif /* UI_H */
