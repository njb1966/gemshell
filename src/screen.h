/* screen.h -- direct VRAM screen output interface */
#ifndef SCREEN_H
#define SCREEN_H

#include "compat.h"

/* Color attribute bytes: background<<4 | foreground */
#define ATTR_TITLEBAR      0x3F  /* white on cyan */
#define ATTR_URL           0x1E  /* yellow on blue */
#define ATTR_TEXT          0x17  /* light gray on blue */
#define ATTR_H1            0x1F  /* white on blue */
#define ATTR_H2            0x1B  /* light cyan on blue */
#define ATTR_H3            0x13  /* cyan on blue */
#define ATTR_LINK          0x1E  /* yellow on blue */
#define ATTR_LINK_NUM      0x18  /* dark gray on blue */
#define ATTR_LINK_SEL      0x3F  /* white on cyan */
#define ATTR_LIST          0x1A  /* light green on blue */
#define ATTR_QUOTE         0x12  /* green on blue */
#define ATTR_PRE           0x17  /* light gray on blue */
#define ATTR_SEPARATOR     0x18  /* dark gray on blue */
#define ATTR_STATUSBAR     0x30  /* black on cyan */
#define ATTR_HOTKEY_LABEL  0x30  /* black on cyan */
#define ATTR_HOTKEY_KEY    0x3E  /* yellow on cyan */
#define ATTR_DIALOG_BG     0x5F  /* white on magenta */
#define ATTR_DIALOG_INPUT  0x0F  /* white on black */
#define ATTR_ERROR         0x4E  /* yellow on red */

extern uint8_t scr_rows;
extern uint8_t scr_cols;

void scr_init(void);
void scr_shutdown(void);
void scr_set_50line(int enable);

void scr_putch(uint8_t row, uint8_t col, char ch, attr_t attr);
void scr_putstr(uint8_t row, uint8_t col, const char *s, attr_t attr);
void scr_putstr_far(uint8_t row, uint8_t col, const char FAR *s, uint16_t len, attr_t attr);
void scr_fill(uint8_t row, uint8_t col, uint8_t width, char ch, attr_t attr);
void scr_fillrow(uint8_t row, char ch, attr_t attr);
void scr_setattr(uint8_t row, uint8_t col, uint8_t width, attr_t attr);

void scr_cursor_hide(void);
void scr_cursor_show(void);
void scr_cursor_move(uint8_t row, uint8_t col);

#endif /* SCREEN_H */
