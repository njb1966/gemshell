/* kbd.c -- keyboard input via INT 16h */
#include "compat.h"
#include "kbd.h"

/* uint16_t is always 16-bit; [ax] is correct in both 16 and 32-bit modes */
#pragma aux bios_kbd_read = \
    "xor  ah, ah"      \
    "int  0x16"        \
    value [ax]         \
    modify [ax];

/* int widens to 32-bit in flat model, so bios_kbd_ready needs [eax] there */
#ifndef __386__
#pragma aux bios_kbd_ready = \
    "mov  ah, 0x01"    \
    "int  0x16"        \
    "jz   no_key"      \
    "mov  ax, 1"       \
    "jmp  done"        \
    "no_key:"          \
    "xor  ax, ax"      \
    "done:"            \
    value [ax]         \
    modify [ax];
#else
#pragma aux bios_kbd_ready = \
    "mov  ah, 0x01"    \
    "int  0x16"        \
    "jz   no_key"      \
    "mov  eax, 1"      \
    "jmp  done"        \
    "no_key:"          \
    "xor  eax, eax"    \
    "done:"            \
    value [eax]        \
    modify [eax];
#endif

static int bios_kbd_ready(void);
static uint16_t bios_kbd_read(void);

int kbd_ready(void)
{
    return bios_kbd_ready();
}

uint16_t kbd_wait(void)
{
    uint16_t ax;

    ax = bios_kbd_read();
    if ((ax & 0xFF) == 0) {
        /* extended key: return 0x0100 | scan_code */
        return 0x0100 | (ax >> 8);
    }
    return ax & 0xFF;
}

uint16_t kbd_poll(void)
{
    if (kbd_ready()) {
        return kbd_wait();
    }
    return KEY_NONE;
}
