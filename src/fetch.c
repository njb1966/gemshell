#ifdef TARGET32

#include <stdlib.h>
#include <string.h>

#include "net.h"
#include "tls.h"
#include "fetch.h"

/* ------------------------------------------------------------------ */
/*  Internal types                                                     */
/* ------------------------------------------------------------------ */

struct fetch_ctx_s {
    int        sock;
    tls_ctx_t *tls;
    int        status;
    char       meta[GEMINI_META_MAX + 1];
};

/* ------------------------------------------------------------------ */
/*  Helpers                                                            */
/* ------------------------------------------------------------------ */

/*
 * Parse gemini://host[:port][/path] — extract host and port only.
 * The full URL is sent verbatim as the Gemini request.
 * Returns 0 on success, -1 on error.
 */
static int parse_gemini_host(const char *url,
                              char *host, int host_sz,
                              unsigned short *port)
{
    const char   *p;
    const char   *end;
    const char   *colon;
    const char   *q;
    int           hostlen;

    if (strncmp(url, "gemini://", 9) != 0) return -1;
    p = url + 9;

    /* host[:port] ends at first '/' or end of string */
    end = strchr(p, '/');
    if (!end) end = p + strlen(p);

    /* look for ':' in the host:port section */
    colon = NULL;
    for (q = p; q < end; q++) {
        if (*q == ':') { colon = q; break; }
    }

    if (colon) {
        hostlen = (int)(colon - p);
        *port   = (unsigned short)atoi(colon + 1);
        if (*port == 0) *port = GEMINI_PORT;
    } else {
        hostlen = (int)(end - p);
        *port   = GEMINI_PORT;
    }

    if (hostlen <= 0 || hostlen >= host_sz) return -1;
    memcpy(host, p, (size_t)hostlen);
    host[hostlen] = '\0';
    return 0;
}

/*
 * Read one CRLF-terminated line from TLS into buf (CRLF not stored).
 * Returns line length >= 0, or -1 on error / line too long.
 */
static int read_header_line(tls_ctx_t *tls, char *buf, int max)
{
    int           n   = 0;
    int           ret;
    unsigned char c;

    while (n < max - 1) {
        ret = tls_read(tls, &c, 1);
        if (ret == 0) break;
        if (ret < 0)  return -1;

        if (c == '\r') {
            ret = tls_read(tls, &c, 1);
            if (ret <= 0 || c != '\n') return -1;
            buf[n] = '\0';
            return n;
        }
        buf[n++] = (char)c;
    }
    return -1;
}

/* ------------------------------------------------------------------ */
/*  Public API                                                         */
/* ------------------------------------------------------------------ */

int fetch_gemini(const char *url,
                 const unsigned char *known_fp,
                 unsigned char       *fp_out,
                 fetch_ctx_t        **out)
{
    /* "XX META\r\n": 2 + 1 + GEMINI_META_MAX + 2 + NUL */
    char           header[GEMINI_META_MAX + 8];
    char           host[256];
    unsigned short port;
    int            sock;
    tls_ctx_t     *tls;
    fetch_ctx_t   *ctx;
    int            urllen;
    int            hlen;
    int            ret;
    int            mlen;

    if (parse_gemini_host(url, host, (int)sizeof(host), &port) != 0)
        return FETCH_ERR;

    urllen = (int)strlen(url);
    if (urllen > GEMINI_URL_MAX) return FETCH_ERR;

    if (net_init()  != 0) return FETCH_ERR;
    if (tls_init()  != 0) return FETCH_ERR_TLS;

    sock = net_connect(host, port);
    if (sock < 0) return FETCH_ERR;

    ret = tls_connect(sock, host, known_fp, fp_out, &tls);
    if (ret == TLS_ERR_CERT) { net_close(sock); return FETCH_ERR_CERT; }
    if (ret != TLS_OK)       { net_close(sock); return FETCH_ERR_TLS;  }

    /* Request: full URL + CRLF (no NUL over the wire) */
    {
        unsigned char req[GEMINI_URL_MAX + 2];
        memcpy(req, url, (size_t)urllen);
        req[urllen]     = '\r';
        req[urllen + 1] = '\n';
        ret = tls_write(tls, req, urllen + 2);
    }
    if (ret < 0) { tls_close(tls); net_close(sock); return FETCH_ERR; }

    /* Response header */
    hlen = read_header_line(tls, header, (int)sizeof(header));
    if (hlen < 2) { tls_close(tls); net_close(sock); return FETCH_ERR; }

    /* Parse "XX META" */
    if (header[0] < '0' || header[0] > '9' ||
        header[1] < '0' || header[1] > '9') {
        tls_close(tls); net_close(sock); return FETCH_ERR;
    }

    ctx = (fetch_ctx_t *)malloc(sizeof(fetch_ctx_t));
    if (!ctx) { tls_close(tls); net_close(sock); return FETCH_ERR; }

    ctx->sock   = sock;
    ctx->tls    = tls;
    ctx->status = (header[0] - '0') * 10 + (header[1] - '0');

    if (hlen > 3) {
        mlen = hlen - 3;   /* skip "XX " */
        if (mlen > GEMINI_META_MAX) mlen = GEMINI_META_MAX;
        memcpy(ctx->meta, header + 3, (size_t)mlen);
        ctx->meta[mlen] = '\0';
    } else {
        ctx->meta[0] = '\0';
    }

    *out = ctx;
    return FETCH_OK;
}

int fetch_read(fetch_ctx_t *ctx, unsigned char *buf, int len)
{
    int ret = tls_read(ctx->tls, buf, len);
    return (ret < 0) ? FETCH_ERR : ret;
}

int fetch_status(fetch_ctx_t *ctx)
{
    return ctx->status;
}

const char *fetch_meta(fetch_ctx_t *ctx)
{
    return ctx->meta;
}

void fetch_close(fetch_ctx_t *ctx)
{
    if (!ctx) return;
    tls_close(ctx->tls);
    net_close(ctx->sock);
    free(ctx);
}

#endif /* TARGET32 */
