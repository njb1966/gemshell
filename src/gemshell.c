/* gemshell.c -- main: local viewer + Gemini network browser */
#include "compat.h"
#include "screen.h"
#include "kbd.h"
#include "doc.h"
#include "gemtext.h"
#include "gopher.h"
#include "viewport.h"
#include "nav.h"
#include "ui.h"
#include <stdio.h>
#include <string.h>
#ifdef TARGET32
#include "tls.h"
#include "fetch.h"
#endif

/* Direct INT 21h/4Ch terminate — bypasses the C runtime entirely so
   Watt-32's interrupt hooks never fire and DOSBox stays alive. */
static void dos_terminate(void);
#pragma aux dos_terminate = \
    "mov ah, 0x4C"          \
    "xor al, al"            \
    "int 0x21"              \
    modify [eax];

static int has_extension(const char *filename, const char *ext)
{
    int flen, elen, i;
    flen = (int)strlen(filename);
    elen = (int)strlen(ext);
    if (flen < elen) return 0;
    for (i = 0; i < elen; i++) {
        char fc, ec;
        fc = filename[flen - elen + i];
        ec = ext[i];
        if (fc >= 'A' && fc <= 'Z') fc += 32;
        if (ec >= 'A' && ec <= 'Z') ec += 32;
        if (fc != ec) return 0;
    }
    return 1;
}

#ifdef TARGET32
/* Read Gemini response body from an open fetch context into doc->raw_buffer */
static int load_from_net(struct document *doc, fetch_ctx_t *fc, const char *url)
{
    char    *ptr   = doc->raw_buffer;
    uint32_t total = 0;
    int      got;
    int      chunk;

    while (total < MAX_PAGE_SIZE) {
        chunk = 512;
        if ((uint32_t)chunk > MAX_PAGE_SIZE - total)
            chunk = (int)(MAX_PAGE_SIZE - total);
        got = fetch_read(fc, (unsigned char *)ptr, chunk);
        if (got == 0) break;
        if (got < 0) return -1;
        ptr   += got;
        total += (uint32_t)got;
    }

    doc->raw_size = total;
    strncpy(doc->url, url, sizeof(doc->url) - 1);
    doc->url[sizeof(doc->url) - 1] = '\0';
    return 0;
}

/* Open a Gemini URL, handle redirects (max depth 5), load + display doc.
   Returns 0 on success, -1 on error. */
static int load_gemini(struct document *doc, struct viewport_state *vp,
                       struct nav_state FAR *nav,
                       const char *url, int depth)
{
    fetch_ctx_t *fc;
    const char  *meta;
    char         redir[NAV_URL_SIZE];
    char         msg[84];
    int          status;
    int          ret;
    int          mlen;

    if (depth > 5) {
        ui_status_msg("Error: too many redirects.", ATTR_ERROR);
        return -1;
    }

    ui_status_msg("Connecting...", ATTR_TEXT);
    ret = fetch_gemini(url, NULL, NULL, &fc);
    /* Full repaint to overwrite any Watt-32 startup text that leaked onto the screen */
    vp_paint(vp);
    if (ret == FETCH_ERR_CERT) {
        ui_status_msg("Error: cert mismatch (TOFU).", ATTR_ERROR);
        return -1;
    }
    if (ret == FETCH_ERR_TLS) {
        {
            char emsg[48];
            int  tls_err = tls_last_error();
            if (tls_err != 0)
                sprintf(emsg, "Error: TLS -0x%04X", (unsigned)(-tls_err));
            else
                sprintf(emsg, "Error: TLS init failed.");
            ui_status_msg(emsg, ATTR_ERROR);
        }
        return -1;
    }
    if (ret != FETCH_OK) {
        ui_status_msg("Error: connection failed.", ATTR_ERROR);
        return -1;
    }

    status = fetch_status(fc);

    if (status / 10 == 2) {                      /* SUCCESS */
        doc_reset(doc);
        ret = load_from_net(doc, fc, url);
        fetch_close(fc);
        if (ret != 0) {
            ui_status_msg("Error: failed to read body.", ATTR_ERROR);
            return -1;
        }
        doc->protocol = 0;
        gemtext_parse(doc, (uint8_t)(scr_cols - 2));
        nav_push(nav, url, 0, 1);
        vp_init(vp, doc);
        vp_paint(vp);
        return 0;
    }

    if (status / 10 == 3) {                      /* REDIRECT */
        meta = fetch_meta(fc);
        url_resolve(url, meta, redir, NAV_URL_SIZE);
        fetch_close(fc);
        return load_gemini(doc, vp, nav, redir, depth + 1);
    }

    /* All other statuses: show error in status bar */
    meta = fetch_meta(fc);
    mlen = (int)strlen(meta);
    if (mlen > 79) mlen = 79;
    msg[0] = (char)('0' + status / 10);
    msg[1] = (char)('0' + status % 10);
    msg[2] = ' ';
    memcpy(msg + 3, meta, (size_t)mlen);
    msg[3 + mlen] = '\0';
    fetch_close(fc);
    ui_status_msg(msg, ATTR_ERROR);
    return -1;
}
#endif /* TARGET32 */

/* Load a local file URL, parse it, push onto history, repaint.
   Returns 0 on success, -1 on error (error shown in status bar). */
static int load_url(struct document *doc, struct viewport_state *vp,
                    struct nav_state FAR *nav, const char *url)
{
    if (!url_is_local(url)) {
#ifdef TARGET32
        if (strncmp(url, "gemini://", 9) == 0)
            return load_gemini(doc, vp, nav, url, 0);
#endif
        vp_paint_chrome(vp);
        ui_status_msg("Remote URLs not yet supported.", ATTR_ERROR);
        return -1;
    }

    doc_reset(doc);

    if (doc_load_file(doc, url) != 0) {
        vp_paint_chrome(vp);
        ui_status_msg("Error: cannot open file.", ATTR_ERROR);
        return -1;
    }

    if (has_extension(url, ".gmi") || has_extension(url, ".gemini")) {
        doc->protocol = 0;
        gemtext_parse(doc, (uint8_t)(scr_cols - 2));
    } else if (has_extension(url, ".gop") || has_extension(url, ".gophermap")) {
        doc->protocol = 1;
        gopher_parse(doc, (uint8_t)(scr_cols - 2));
    } else {
        vp_paint_chrome(vp);
        ui_status_msg("Error: unknown file type (use .gmi or .gop).", ATTR_ERROR);
        return -1;
    }

    nav_push(nav, url, 0, 1);
    vp_init(vp, doc);
    vp_paint(vp);
    return 0;
}

/* Reload a document from a history entry and restore its scroll state. */
static void reload_from_entry(struct document *doc, struct viewport_state *vp,
                               const struct history_entry *he)
{
#ifdef TARGET32
    if (strncmp(he->url, "gemini://", 9) == 0) {
        fetch_ctx_t *fc;
        int          ret;

        ret = fetch_gemini(he->url, NULL, NULL, &fc);
        if (ret != FETCH_OK) {
            ui_status_msg("Error: connection failed.", ATTR_ERROR);
            return;
        }
        if (fetch_status(fc) / 10 != 2) {
            fetch_close(fc);
            ui_status_msg("Error: server returned error.", ATTR_ERROR);
            return;
        }
        doc_reset(doc);
        ret = load_from_net(doc, fc, he->url);
        fetch_close(fc);
        if (ret != 0) {
            ui_status_msg("Error: failed to read body.", ATTR_ERROR);
            return;
        }
        doc->protocol = 0;
        gemtext_parse(doc, (uint8_t)(scr_cols - 2));
        vp_init(vp, doc);
        if (he->selected_link > 0 && he->selected_link <= doc->link_count)
            vp->selected_link = he->selected_link;
        if (he->scroll_pos > 0)
            vp->scroll_row = he->scroll_pos;
        vp_paint(vp);
        return;
    }
#endif

    doc_reset(doc);

    if (doc_load_file(doc, he->url) != 0) {
        ui_status_msg("Error: cannot reload file.", ATTR_ERROR);
        return;
    }

    if (has_extension(he->url, ".gmi") || has_extension(he->url, ".gemini")) {
        doc->protocol = 0;
        gemtext_parse(doc, (uint8_t)(scr_cols - 2));
    } else {
        doc->protocol = 1;
        gopher_parse(doc, (uint8_t)(scr_cols - 2));
    }

    vp_init(vp, doc);
    if (he->selected_link > 0 && he->selected_link <= doc->link_count)
        vp->selected_link = he->selected_link;
    if (he->scroll_pos > 0)
        vp->scroll_row = he->scroll_pos;
    vp_paint(vp);
}

int main(int argc, char *argv[])
{
    struct document        doc;
    struct viewport_state  vp;
    struct nav_state FAR  *nav;
    struct history_entry   he;
    char                   url_buf[NAV_URL_SIZE];
    char                   resolved[NAV_URL_SIZE];
    uint16_t               key;
    int                    running;

    if (argc < 2) {
        printf("Usage: gemshell <file.gmi|file.gop>\n");
        return 1;
    }

    if (doc_init(&doc) != 0) {
        printf("Error: not enough memory.\n");
        return 1;
    }

    nav = (struct nav_state FAR *)FMALLOC(sizeof(struct nav_state));
    if (!nav) {
        doc_free(&doc);
        printf("Error: not enough memory for history.\n");
        return 1;
    }
    nav_init(nav);

    if (doc_load_file(&doc, argv[1]) != 0) {
        printf("Error: cannot open %s\n", argv[1]);
        doc_free(&doc);
        FFREE(nav);
        return 1;
    }

    if (has_extension(argv[1], ".gmi") ||
        has_extension(argv[1], ".gemini")) {
        doc.protocol = 0;
    } else if (has_extension(argv[1], ".gop") ||
               has_extension(argv[1], ".gophermap")) {
        doc.protocol = 1;
    } else {
        printf("Error: unknown file type (use .gmi or .gop)\n");
        doc_free(&doc);
        FFREE(nav);
        return 1;
    }

    scr_init();

    if (doc.protocol == 0) {
        gemtext_parse(&doc, (uint8_t)(scr_cols - 2));
    } else {
        gopher_parse(&doc, (uint8_t)(scr_cols - 2));
    }

    vp_init(&vp, &doc);
    nav_push(nav, doc.url, 0, vp.selected_link);
    vp_paint(&vp);

    running = 1;
    while (running) {
        key = kbd_wait();

        switch (key) {
            case KEY_UP:
                vp_scroll_up(&vp, 1);
                break;
            case KEY_DOWN:
                vp_scroll_down(&vp, 1);
                break;
            case KEY_PGUP:
                vp_scroll_page_up(&vp);
                break;
            case KEY_PGDN:
                vp_scroll_page_down(&vp);
                break;
            case KEY_HOME:
                vp_scroll_home(&vp);
                break;
            case KEY_END:
                vp_scroll_end(&vp);
                break;
            case KEY_TAB:
                vp_select_next_link(&vp);
                break;
            case KEY_SHIFT_TAB:
                vp_select_prev_link(&vp);
                break;
            case KEY_F2:
                {
                    if (ui_url_input(url_buf, NAV_URL_SIZE)) {
                        url_resolve(doc.url, url_buf, resolved, NAV_URL_SIZE);
                        nav_update_current(nav, vp.scroll_row, vp.selected_link);
                        load_url(&doc, &vp, nav, resolved);
                    } else {
                        vp_paint_chrome(&vp);
                    }
                }
                break;
            case KEY_ENTER:
                {
                    const char FAR *link_url;
                    uint16_t        ulen;
                    uint16_t        ui;
                    link_url = vp_get_link_url(&vp, vp.selected_link);
                    if (link_url) {
                        ulen = (uint16_t)FSTRLEN(link_url);
                        if (ulen >= NAV_URL_SIZE) ulen = NAV_URL_SIZE - 1;
                        for (ui = 0; ui < ulen; ui++) url_buf[ui] = link_url[ui];
                        url_buf[ulen] = '\0';
                        url_resolve(doc.url, url_buf, resolved, NAV_URL_SIZE);
                        nav_update_current(nav, vp.scroll_row, vp.selected_link);
                        load_url(&doc, &vp, nav, resolved);
                    }
                }
                break;
            case KEY_BACKSPACE:
                nav_update_current(nav, vp.scroll_row, vp.selected_link);
                if (nav_back(nav, &he)) {
                    reload_from_entry(&doc, &vp, &he);
                }
                break;
            case KEY_RIGHT:
                nav_update_current(nav, vp.scroll_row, vp.selected_link);
                if (nav_forward(nav, &he)) {
                    reload_from_entry(&doc, &vp, &he);
                }
                break;
            case KEY_F9:
                {
                    static int mode50 = 0;
                    mode50 = !mode50;
                    scr_set_50line(mode50);
                    vp.viewport_height = (uint8_t)(scr_rows - 4);
                    vp_paint(&vp);
                }
                break;
            case KEY_ALT_X:
            case KEY_ESC:
                running = 0;
                break;
            default:
                if (key >= '1' && key <= '9') {
                    vp_select_link_by_number(&vp, (uint8_t)(key - '0'));
                }
                break;
        }
    }

    scr_shutdown();
    doc_free(&doc);
    FFREE(nav);
    dos_terminate();
    return 0; /* never reached; silences compiler warning */
}
