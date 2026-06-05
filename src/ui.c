/* ui.c -- input bar and status message helpers */
#include "compat.h"
#include "screen.h"
#include "kbd.h"
#include "ui.h"

void ui_status_msg(const char *msg, attr_t attr)
{
    uint8_t status_row;
    status_row = (uint8_t)(scr_rows - 2);
    scr_fillrow(status_row, ' ', attr);
    scr_putstr(status_row, 1, msg, attr);
}

int ui_url_input(char *buf, uint16_t size)
{
    static const char prompt[] = "Open: ";
    uint8_t  status_row;
    uint8_t  plen;
    uint8_t  max_input_cols;
    uint16_t len;
    uint16_t key;

    status_row     = (uint8_t)(scr_rows - 2);
    plen           = (uint8_t)(sizeof(prompt) - 1);
    max_input_cols = (uint8_t)(scr_cols > plen ? scr_cols - plen - 1 : 0);

    scr_fillrow(status_row, ' ', ATTR_DIALOG_INPUT);
    scr_putstr(status_row, 0, prompt, ATTR_DIALOG_INPUT);

    len    = 0;
    buf[0] = '\0';

    scr_cursor_show();
    scr_cursor_move(status_row, plen);

    for (;;) {
        key = kbd_wait();

        if (key == KEY_ENTER) {
            buf[len] = '\0';
            scr_cursor_hide();
            return (len > 0) ? 1 : 0;
        }

        if (key == KEY_ESC) {
            scr_cursor_hide();
            return 0;
        }

        if (key == KEY_BACKSPACE) {
            if (len > 0) {
                len--;
                scr_putch(status_row, (uint8_t)(plen + len), ' ', ATTR_DIALOG_INPUT);
                scr_cursor_move(status_row, (uint8_t)(plen + len));
            }
            continue;
        }

        if (key >= 0x20 && key <= 0x7E) {
            if (len < size - 1 && len < max_input_cols) {
                buf[len] = (char)key;
                scr_putch(status_row, (uint8_t)(plen + len), (char)key, ATTR_DIALOG_INPUT);
                len++;
                scr_cursor_move(status_row, (uint8_t)(plen + len));
            }
        }
    }
}
