/* viewport.h -- document viewport and renderer interface */
#ifndef VIEWPORT_H
#define VIEWPORT_H

#include "compat.h"
#include "doc.h"

struct viewport_state {
    struct document    *doc;
    uint16_t            scroll_row;
    uint8_t             viewport_top;
    uint8_t             viewport_height;
    uint8_t             viewport_cols;
    uint8_t             selected_link;
};

void     vp_init(struct viewport_state *vp, struct document *doc);
void     vp_paint(struct viewport_state *vp);
void     vp_paint_chrome(struct viewport_state *vp);

void     vp_scroll_up(struct viewport_state *vp, uint16_t lines);
void     vp_scroll_down(struct viewport_state *vp, uint16_t lines);
void     vp_scroll_page_up(struct viewport_state *vp);
void     vp_scroll_page_down(struct viewport_state *vp);
void     vp_scroll_home(struct viewport_state *vp);
void     vp_scroll_end(struct viewport_state *vp);

void     vp_select_next_link(struct viewport_state *vp);
void     vp_select_prev_link(struct viewport_state *vp);
void     vp_select_link_by_number(struct viewport_state *vp, uint8_t num);

uint8_t  vp_get_selected_link(struct viewport_state *vp);
const char FAR *vp_get_link_url(struct viewport_state *vp, uint8_t link_index);

#endif /* VIEWPORT_H */
