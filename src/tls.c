#ifdef TARGET32

#include <stdlib.h>
#include <string.h>

#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/ssl.h"
#include "mbedtls/sha256.h"
#include "mbedtls/x509_crt.h"

#include "net.h"
#include "tls.h"

/* ------------------------------------------------------------------ */
/*  Internal types                                                     */
/* ------------------------------------------------------------------ */

struct tls_ctx_s {
    mbedtls_ssl_context ssl;
    int                 sock;
};

/* ------------------------------------------------------------------ */
/*  Module globals (shared across connections)                         */
/* ------------------------------------------------------------------ */

static mbedtls_entropy_context   gs_entropy;
static mbedtls_ctr_drbg_context  gs_drbg;
static mbedtls_ssl_config        gs_conf;
static int                       gs_ready    = 0;
static int                       gs_last_err = 0;

/* ------------------------------------------------------------------ */
/*  Init / free                                                        */
/* ------------------------------------------------------------------ */

int tls_init(void)
{
    static const unsigned char pers[] = "gemshell";
    int ret;

    if (gs_ready) return TLS_OK;

    mbedtls_entropy_init(&gs_entropy);
    mbedtls_ctr_drbg_init(&gs_drbg);
    mbedtls_ssl_config_init(&gs_conf);

    ret = mbedtls_ctr_drbg_seed(&gs_drbg, mbedtls_entropy_func, &gs_entropy,
                                 pers, sizeof(pers) - 1);
    if (ret != 0) goto fail;

    ret = mbedtls_ssl_config_defaults(&gs_conf,
                                      MBEDTLS_SSL_IS_CLIENT,
                                      MBEDTLS_SSL_TRANSPORT_STREAM,
                                      MBEDTLS_SSL_PRESET_DEFAULT);
    if (ret != 0) goto fail;

    /* TOFU: accept any certificate; we verify the fingerprint ourselves */
    mbedtls_ssl_conf_authmode(&gs_conf, MBEDTLS_SSL_VERIFY_NONE);

    mbedtls_ssl_conf_rng(&gs_conf, mbedtls_ctr_drbg_random, &gs_drbg);

    gs_ready = 1;
    return TLS_OK;

fail:
    mbedtls_ssl_config_free(&gs_conf);
    mbedtls_ctr_drbg_free(&gs_drbg);
    mbedtls_entropy_free(&gs_entropy);
    return TLS_ERR;
}

void tls_free(void)
{
    if (!gs_ready) return;
    mbedtls_ssl_config_free(&gs_conf);
    mbedtls_ctr_drbg_free(&gs_drbg);
    mbedtls_entropy_free(&gs_entropy);
    gs_ready = 0;
}

/* ------------------------------------------------------------------ */
/*  Connect                                                            */
/* ------------------------------------------------------------------ */

int tls_connect(int sock, const char *hostname,
                const unsigned char *known_fp,
                unsigned char       *fp_out,
                tls_ctx_t          **out)
{
    tls_ctx_t              *ctx;
    const mbedtls_x509_crt *cert;
    unsigned char           fp[TLS_FP_LEN];
    int                     ret;

    if (!gs_ready) return TLS_ERR;

    ctx = (tls_ctx_t *)malloc(sizeof(tls_ctx_t));
    if (!ctx) return TLS_ERR;
    ctx->sock = sock;

    mbedtls_ssl_init(&ctx->ssl);

    ret = mbedtls_ssl_setup(&ctx->ssl, &gs_conf);
    if (ret != 0) goto fail;

    ret = mbedtls_ssl_set_hostname(&ctx->ssl, hostname);
    if (ret != 0) goto fail;

    mbedtls_ssl_set_bio(&ctx->ssl, &ctx->sock, net_send, net_recv, NULL);

    /* TLS handshake */
    do {
        ret = mbedtls_ssl_handshake(&ctx->ssl);
    } while (ret == MBEDTLS_ERR_SSL_WANT_READ ||
             ret == MBEDTLS_ERR_SSL_WANT_WRITE);

    if (ret != 0) { gs_last_err = ret; goto fail; }

    /* TOFU fingerprint */
    cert = mbedtls_ssl_get_peer_cert(&ctx->ssl);
    if (cert) {
        mbedtls_sha256_ret(cert->raw.p, cert->raw.len, fp, 0);

        if (known_fp && memcmp(fp, known_fp, TLS_FP_LEN) != 0) {
            mbedtls_ssl_close_notify(&ctx->ssl);
            mbedtls_ssl_free(&ctx->ssl);
            free(ctx);
            return TLS_ERR_CERT;
        }
        if (fp_out) memcpy(fp_out, fp, TLS_FP_LEN);
    }

    *out = ctx;
    return TLS_OK;

fail:
    mbedtls_ssl_free(&ctx->ssl);
    free(ctx);
    return TLS_ERR;
}

/* ------------------------------------------------------------------ */
/*  I/O                                                                */
/* ------------------------------------------------------------------ */

int tls_write(tls_ctx_t *ctx, const unsigned char *buf, int len)
{
    int ret;
    do {
        ret = mbedtls_ssl_write(&ctx->ssl, buf, (size_t)len);
    } while (ret == MBEDTLS_ERR_SSL_WANT_WRITE);
    return (ret < 0) ? TLS_ERR : ret;
}

int tls_read(tls_ctx_t *ctx, unsigned char *buf, int len)
{
    int ret;
    do {
        ret = mbedtls_ssl_read(&ctx->ssl, buf, (size_t)len);
    } while (ret == MBEDTLS_ERR_SSL_WANT_READ);
    if (ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY || ret == 0)
        return 0;
    return (ret < 0) ? TLS_ERR : ret;
}

/* ------------------------------------------------------------------ */
/*  Close                                                              */
/* ------------------------------------------------------------------ */

void tls_close(tls_ctx_t *ctx)
{
    if (!ctx) return;
    mbedtls_ssl_close_notify(&ctx->ssl);
    mbedtls_ssl_free(&ctx->ssl);
    free(ctx);
}

int tls_last_error(void)
{
    return gs_last_err;
}

#endif /* TARGET32 */
