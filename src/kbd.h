/* kbd.h -- keyboard input via INT 16h */
#ifndef KBD_H
#define KBD_H

#include <stdint.h>

/* Extended key codes: 0x0100 | scan_code */
#define KEY_NONE        0x0000
#define KEY_ENTER       0x000D
#define KEY_ESC         0x001B
#define KEY_BACKSPACE   0x0008
#define KEY_TAB         0x0009

/* Extended keys (scan codes ORed with 0x0100) */
#define KEY_UP          0x0148
#define KEY_DOWN        0x0150
#define KEY_LEFT        0x014B
#define KEY_RIGHT       0x014D
#define KEY_PGUP        0x0149
#define KEY_PGDN        0x0151
#define KEY_HOME        0x0147
#define KEY_END         0x014F
#define KEY_DEL         0x0153
#define KEY_INS         0x0152

#define KEY_F1          0x013B
#define KEY_F2          0x013C
#define KEY_F3          0x013D
#define KEY_F4          0x013E
#define KEY_F5          0x013F
#define KEY_F6          0x0140
#define KEY_F7          0x0141
#define KEY_F8          0x0142
#define KEY_F9          0x0143
#define KEY_F10         0x0144

#define KEY_ALT_X       0x012D  /* Alt-X scan code 0x2D */
#define KEY_SHIFT_TAB   0x010F  /* Shift+Tab scan code 0x0F */

int kbd_ready(void);
uint16_t kbd_poll(void);
uint16_t kbd_wait(void);

#endif /* KBD_H */
