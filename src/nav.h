/* nav.h -- navigation state, history stack, URL parsing */
#ifndef NAV_H
#define NAV_H

#include "compat.h"

#ifdef __386__
#define MAX_HISTORY  64
#define NAV_URL_SIZE 512
#else
#define MAX_HISTORY  16
#define NAV_URL_SIZE 256
#endif

struct history_entry {
    char     url[NAV_URL_SIZE];
    uint16_t scroll_pos;
    uint8_t  selected_link;
    uint8_t  cache_slot;    /* 0xFF = not cached */
};

struct nav_state {
    struct history_entry stack[MAX_HISTORY];
    uint8_t top;    /* index of current page in stack */
    uint8_t count;  /* total valid entries */
};

struct parsed_url {
    char     scheme[10];        /* "gemini", "gopher", or "" for local */
    char     host[128];
    uint16_t port;
    char     path[NAV_URL_SIZE];
    uint8_t  gopher_type;       /* for gopher: item type char, default '1' */
};

void nav_init(struct nav_state *nav);

/* Push a new page onto the history stack.
   Discards any forward history. Scrolls oldest off if full. */
void nav_push(struct nav_state *nav, const char *url,
              uint16_t scroll_pos, uint8_t selected_link);

/* Update scroll/link state for the currently viewed page. */
void nav_update_current(struct nav_state *nav,
                        uint16_t scroll_pos, uint8_t selected_link);

/* Go back one page. Fills dest and returns 1, or returns 0 if at start. */
int nav_back(struct nav_state *nav, struct history_entry *dest);

/* Go forward one page. Fills dest and returns 1, or returns 0 if at end. */
int nav_forward(struct nav_state *nav, struct history_entry *dest);

int nav_can_go_back(struct nav_state *nav);
int nav_can_go_forward(struct nav_state *nav);

/* Parse a URL into components. Returns 0 on success, -1 on failure. */
int url_parse(const char *url, struct parsed_url *out);

/* Resolve a potentially relative URL against a base URL.
   Writes result into result[0..size-1]. Returns 0 on success. */
int url_resolve(const char *base, const char *relative,
                char *result, uint16_t size);

/* Returns 1 if the URL refers to a local file (no remote scheme). */
int url_is_local(const char *url);

#endif /* NAV_H */
