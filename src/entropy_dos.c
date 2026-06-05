/*
 * src/entropy_dos.c
 *
 * Custom hardware entropy for mbedTLS on DOS/4GW flat model.
 * Satisfies MBEDTLS_ENTROPY_HARDWARE_ALT (gemshell_config.h).
 *
 * Sources: time(), clock(), stack address noise.
 * Adequate for TOFU/Gemini browsing; not for crypto key generation.
 */

#ifdef TARGET32

#include "mbedtls/entropy_poll.h"

#include <time.h>
#include <string.h>

int mbedtls_hardware_poll(void *data,
                          unsigned char *output,
                          size_t len,
                          size_t *olen)
{
    unsigned char  buf[16];
    unsigned long  t;
    unsigned long  clk;
    unsigned long  stacknoise;
    size_t         n;

    (void)data;

    t          = (unsigned long)time(NULL);
    clk        = (unsigned long)clock();
    stacknoise = (unsigned long)(size_t)&buf;

    memcpy(buf,      &t,          4);
    memcpy(buf + 4,  &clk,        4);
    memcpy(buf + 8,  &stacknoise, 4);
    memcpy(buf + 12, &t,          4);

    n = (len < 16) ? len : 16;
    memcpy(output, buf, n);
    *olen = n;
    return 0;
}

#endif /* TARGET32 */
