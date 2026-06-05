#ifndef TLS_H
#define TLS_H

#ifdef TARGET32

#define TLS_OK          0
#define TLS_ERR        -1
#define TLS_ERR_CERT   -2   /* cert fingerprint mismatch (TOFU violation) */

/* SHA-256 fingerprint size in bytes */
#define TLS_FP_LEN     32

/*
 * Opaque TLS session handle.  Freed by tls_close().
 */
typedef struct tls_ctx_s tls_ctx_t;

/*
 * Initialize mbedTLS global state (entropy + CTR-DRBG).
 * Call once at startup before any tls_connect().
 */
int  tls_init(void);
void tls_free(void);

/*
 * Open a TLS 1.2 connection over an already-open socket fd.
 *
 * TOFU: compute SHA-256 of server's raw DER cert and write it to fp_out
 * (must point to TLS_FP_LEN bytes, or NULL to skip).  If known_fp is
 * non-NULL, compare against it; return TLS_ERR_CERT on mismatch.
 *
 * On success sets *out to a new tls_ctx_t and returns TLS_OK.
 * Returns TLS_ERR or TLS_ERR_CERT on failure; *out is not modified.
 */
int tls_connect(int sock, const char *hostname,
                const unsigned char *known_fp,
                unsigned char       *fp_out,
                tls_ctx_t          **out);

/*
 * Send/receive through TLS session.
 * Return bytes transferred (>= 0) or TLS_ERR on error.
 */
int tls_write(tls_ctx_t *ctx, const unsigned char *buf, int len);
int tls_read (tls_ctx_t *ctx, unsigned char *buf, int len);

/*
 * Gracefully shut down and free the TLS context.
 * Does NOT close the underlying socket.
 */
void tls_close(tls_ctx_t *ctx);

/* Return the raw mbedTLS error code from the last failed handshake (negative). */
int  tls_last_error(void);

#endif /* TARGET32 */
#endif /* TLS_H */
