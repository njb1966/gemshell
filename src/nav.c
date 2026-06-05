/* nav.c -- navigation state, history stack, URL parsing */
#include "compat.h"
#include "nav.h"
#include <string.h>

void nav_init(struct nav_state *nav)
{
    FMEMSET(nav, 0, sizeof(struct nav_state));
}

void nav_push(struct nav_state *nav, const char *url,
              uint16_t scroll_pos, uint8_t selected_link)
{
    struct history_entry FAR *e;
    uint8_t i;

    /* Discard any forward history */
    if (nav->count > 0)
        nav->count = (uint8_t)(nav->top + 1);

    /* Oldest entry scrolls off when full */
    if (nav->count == MAX_HISTORY) {
        for (i = 0; i < MAX_HISTORY - 1; i++)
            nav->stack[i] = nav->stack[i + 1];
        nav->count--;
        if (nav->top > 0) nav->top--;
    }

    e = &nav->stack[nav->count];
    FSTRNCPY(e->url, url, NAV_URL_SIZE - 1);
    e->url[NAV_URL_SIZE - 1] = '\0';
    e->scroll_pos    = scroll_pos;
    e->selected_link = selected_link;
    e->cache_slot    = 0xFF;

    nav->top = nav->count;
    nav->count++;
}

void nav_update_current(struct nav_state *nav,
                        uint16_t scroll_pos, uint8_t selected_link)
{
    if (nav->count == 0) return;
    nav->stack[nav->top].scroll_pos    = scroll_pos;
    nav->stack[nav->top].selected_link = selected_link;
}

int nav_back(struct nav_state *nav, struct history_entry *dest)
{
    if (nav->count == 0 || nav->top == 0) return 0;
    nav->top--;
    *dest = nav->stack[nav->top];
    return 1;
}

int nav_forward(struct nav_state *nav, struct history_entry *dest)
{
    if (nav->count == 0 || nav->top >= (uint8_t)(nav->count - 1)) return 0;
    nav->top++;
    *dest = nav->stack[nav->top];
    return 1;
}

int nav_can_go_back(struct nav_state *nav)
{
    return (nav->count > 0 && nav->top > 0) ? 1 : 0;
}

int nav_can_go_forward(struct nav_state *nav)
{
    return (nav->count > 0 && nav->top < (uint8_t)(nav->count - 1)) ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/*  URL utilities                                                       */
/* ------------------------------------------------------------------ */

/* Copy at most n-1 chars from src to dest; always NUL-terminate. */
static void safe_ncopy(char *dest, const char *src, uint16_t n)
{
    uint16_t i;
    if (n == 0) return;
    i = 0;
    while (i < (uint16_t)(n - 1) && src[i]) { dest[i] = src[i]; i++; }
    dest[i] = '\0';
}

int url_is_local(const char *url)
{
    const char *p;

    if (!url || *url == '\0') return 1;

    /* Walk alpha chars at start to find ':' */
    p = url;
    while ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z')) p++;

    if (*p != ':') return 1; /* no colon at all — local */

    /* Single alpha before ':' is a DOS drive letter (C:\...) */
    if (p - url == 1) return 1;

    /* Multi-char scheme prefix (gemini:// or gopher://) — remote */
    return 0;
}

int url_parse(const char *url, struct parsed_url *out)
{
    const char *p;
    const char *scheme_end;
    const char *host_start;
    const char *host_end;
    const char *path_start;
    uint16_t    host_len;
    uint16_t    slen;
    uint16_t    i;
    uint16_t    port_val;

    out->scheme[0]   = '\0';
    out->host[0]     = '\0';
    out->port        = 0;
    out->path[0]     = '\0';
    out->gopher_type = '1';

    if (!url || *url == '\0') return -1;

    /* Locate "://" to find the scheme boundary */
    p          = url;
    scheme_end = NULL;
    while (*p) {
        if (p[0] == ':' && p[1] == '/' && p[2] == '/') {
            scheme_end = p;
            break;
        }
        p++;
    }

    if (!scheme_end) {
        /* No scheme — treat whole string as a local path */
        safe_ncopy(out->path, url, NAV_URL_SIZE);
        return 0;
    }

    /* Extract and lower-case scheme */
    slen = (uint16_t)(scheme_end - url);
    if (slen >= (uint16_t)sizeof(out->scheme)) return -1;
    for (i = 0; i < slen; i++) {
        char c = url[i];
        if (c >= 'A' && c <= 'Z') c += 32;
        out->scheme[i] = c;
    }
    out->scheme[slen] = '\0';

    /* Host starts after "://" */
    host_start = scheme_end + 3;
    host_end   = host_start;
    while (*host_end && *host_end != ':' && *host_end != '/') host_end++;

    host_len = (uint16_t)(host_end - host_start);
    if (host_len >= (uint16_t)sizeof(out->host))
        host_len = (uint16_t)(sizeof(out->host) - 1);
    for (i = 0; i < host_len; i++) out->host[i] = host_start[i];
    out->host[host_len] = '\0';

    /* Default port by scheme */
    if (out->scheme[0] == 'g' && out->scheme[1] == 'e')
        out->port = 1965;   /* gemini */
    else
        out->port = 70;     /* gopher (and anything else) */

    /* Explicit port after ':' */
    if (*host_end == ':') {
        p        = host_end + 1;
        port_val = 0;
        while (*p >= '0' && *p <= '9') {
            port_val = (uint16_t)(port_val * 10 + (uint16_t)(*p - '0'));
            p++;
        }
        if (port_val > 0) out->port = port_val;
        path_start = p;
    } else {
        path_start = host_end;
    }

    safe_ncopy(out->path, path_start, NAV_URL_SIZE);

    /* Gopher: first char of path after '/' is the item type */
    if (out->scheme[0] == 'g' && out->scheme[1] == 'o') {
        if (out->path[0] == '/' && out->path[1] != '\0')
            out->gopher_type = (uint8_t)out->path[1];
        else
            out->gopher_type = '1';
    }

    return 0;
}

int url_resolve(const char *base, const char *relative,
                char *result, uint16_t size)
{
    const char *p;
    const char *last_slash;
    uint16_t    base_dir_len;
    uint16_t    base_len;
    uint16_t    i;

    if (!relative || *relative == '\0') {
        safe_ncopy(result, base ? base : "", size);
        return 0;
    }

    /* Already absolute if it contains "://" */
    p = relative;
    while (*p) {
        if (p[0] == ':' && p[1] == '/' && p[2] == '/') {
            safe_ncopy(result, relative, size);
            return 0;
        }
        p++;
    }

    /* DOS drive-absolute (e.g. C:\path or C:/path) */
    if (((relative[0] >= 'a' && relative[0] <= 'z') ||
         (relative[0] >= 'A' && relative[0] <= 'Z')) &&
        relative[1] == ':') {
        safe_ncopy(result, relative, size);
        return 0;
    }

    /* Root-relative: starts with '/' or '\' */
    if (relative[0] == '/' || relative[0] == '\\') {
        /* Find scheme+host in base, then append relative */
        const char *scheme_end = NULL;
        p = base ? base : "";
        while (*p) {
            if (p[0] == ':' && p[1] == '/' && p[2] == '/') {
                scheme_end = p;
                break;
            }
            p++;
        }
        if (scheme_end) {
            const char *after_auth;
            const char *auth_end;

            after_auth = scheme_end + 3;
            auth_end   = after_auth;
            while (*auth_end && *auth_end != '/') auth_end++;

            i = 0;
            p = base;
            while (p < auth_end && i < (uint16_t)(size - 1))
                result[i++] = *p++;
            p = relative;
            while (*p && i < (uint16_t)(size - 1))
                result[i++] = *p++;
            result[i] = '\0';
            return 0;
        }
        /* base has no scheme — use relative as-is */
        safe_ncopy(result, relative, size);
        return 0;
    }

    /* Relative: strip last path component from base, append relative */
    base_len   = (uint16_t)(base ? strlen(base) : 0);
    last_slash = NULL;
    for (i = 0; i < base_len; i++) {
        if (base[i] == '/' || base[i] == '\\') last_slash = base + i;
    }

    base_dir_len = last_slash ? (uint16_t)(last_slash - base + 1) : 0;
    if (base_dir_len >= size) base_dir_len = (uint16_t)(size - 1);

    for (i = 0; i < base_dir_len; i++) result[i] = base[i];
    p = relative;
    while (*p && i < (uint16_t)(size - 1)) result[i++] = *p++;
    result[i] = '\0';
    return 0;
}
