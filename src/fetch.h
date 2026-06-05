#ifndef FETCH_H
#define FETCH_H

#ifdef TARGET32

#define FETCH_OK        0
#define FETCH_ERR      -1   /* network/DNS/TCP failure */
#define FETCH_ERR_CERT -2   /* TLS cert fingerprint mismatch */
#define FETCH_ERR_TLS  -3   /* TLS init or handshake failure */

#define GEMINI_PORT      1965
#define GEMINI_URL_MAX   1024   /* Gemini spec: max request line */
#define GEMINI_META_MAX  1024   /* Gemini spec: max META field */

/*
 * Opaque fetch session.  Holds the open TLS connection and parsed
 * response header.  Freed by fetch_close().
 */
typedef struct fetch_ctx_s fetch_ctx_t;

/*
 * Open a Gemini connection, send the request URL, read the response
 * header.  On success sets *out to a new fetch_ctx_t and returns
 * FETCH_OK.  On TLS cert mismatch returns FETCH_ERR_CERT.
 *
 * known_fp: 32-byte SHA-256 fingerprint from a prior visit, or NULL.
 * fp_out:   32-byte buffer to receive the server's fingerprint, or NULL.
 */
int fetch_gemini(const char *url,
                 const unsigned char *known_fp,
                 unsigned char       *fp_out,
                 fetch_ctx_t        **out);

/* Read body bytes (only valid after FETCH_OK with status 2x).
   Returns bytes read, 0 on EOF, FETCH_ERR on error. */
int fetch_read(fetch_ctx_t *ctx, unsigned char *buf, int len);

/* Accessors for the parsed response header. */
int         fetch_status(fetch_ctx_t *ctx);
const char *fetch_meta  (fetch_ctx_t *ctx);

/* Gracefully close and free.  Safe to call with ctx == NULL. */
void fetch_close(fetch_ctx_t *ctx);

#endif /* TARGET32 */
#endif /* FETCH_H */
