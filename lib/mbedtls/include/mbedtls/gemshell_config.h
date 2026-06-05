/**
 * gemshell_config.h -- mbedTLS 2.28 minimal config for DOS/OpenWatcom flat model.
 *
 * TLS 1.2 client only.  No server, no TLS 1.3, no threading, no file I/O.
 * Network I/O handled by Watt-32 (MBEDTLS_NET_C not included).
 * Certificate validation: TOFU (caller accepts any server cert; no CA bundle).
 */

#ifndef MBEDTLS_CONFIG_H
#define MBEDTLS_CONFIG_H

/* ------------------------------------------------------------------ */
/*  Platform                                                           */
/* ------------------------------------------------------------------ */

/* DOS has time() via Watcom C library */
#define MBEDTLS_HAVE_TIME

/* Enable assembly -- bn_mul.h already has an MSVC/Watcom MULADDC_CORE block
   that uses lodsd/mul ebx/stosd (486 instructions).  This replaces the C
   split-multiply fallback and roughly doubles bignum multiplication speed. */
#define MBEDTLS_HAVE_ASM

/* No AES-NI on real DOS hardware */
/* #define MBEDTLS_AESNI_C */

/* Provide our own entropy source (time + tick counter) */
#define MBEDTLS_ENTROPY_HARDWARE_ALT

/* DOS is not Unix/Windows -- disable platform entropy poll */
#define MBEDTLS_NO_PLATFORM_ENTROPY

/* Keep error strings for debugging; comment out to save ~5 KB */
#define MBEDTLS_ERROR_C

/* ------------------------------------------------------------------ */
/*  Protocol                                                           */
/* ------------------------------------------------------------------ */

#define MBEDTLS_SSL_PROTO_TLS1_2

/* Gemini requires TLS, so we always act as a client */
#define MBEDTLS_SSL_CLI_C

/* Key exchange modes used by real Gemini capsules */
#define MBEDTLS_KEY_EXCHANGE_ECDHE_RSA_ENABLED
#define MBEDTLS_KEY_EXCHANGE_ECDHE_ECDSA_ENABLED

/* Fallback for older servers */
#define MBEDTLS_KEY_EXCHANGE_RSA_ENABLED

/* PKCS#1 v1.5 required by RSA key exchanges and RSA_C */
#define MBEDTLS_PKCS1_V15

/* ------------------------------------------------------------------ */
/*  ECC curves                                                         */
/* ------------------------------------------------------------------ */

#define MBEDTLS_ECP_DP_SECP256R1_ENABLED
#define MBEDTLS_ECP_DP_SECP384R1_ENABLED
#define MBEDTLS_ECP_DP_SECP521R1_ENABLED

/* X25519: Montgomery-form curve, preferred by many modern servers.
   Slightly fewer field operations than P-256; benefits from HAVE_ASM too. */
#define MBEDTLS_ECP_DP_CURVE25519_ENABLED

/* NIST fast reduction -- notable speed improvement */
#define MBEDTLS_ECP_NIST_OPTIM

/* Balance RAM vs speed: window=4 and fixed-point precomputation give ~4x
   speedup over the minimum settings, at ~32 KB extra RAM for P-256 tables. */
#define MBEDTLS_ECP_WINDOW_SIZE       4
#define MBEDTLS_ECP_FIXED_POINT_OPTIM 1

/* ------------------------------------------------------------------ */
/*  AES ROM tables -- save ~8 KB RAM                                   */
/* ------------------------------------------------------------------ */

#define MBEDTLS_AES_ROM_TABLES

/* ------------------------------------------------------------------ */
/*  Bignum                                                             */
/* ------------------------------------------------------------------ */

/* 4096-bit RSA keys are common on Gemini; 512 bytes */
#define MBEDTLS_MPI_MAX_SIZE    512

/* ------------------------------------------------------------------ */
/*  Cipher suites (explicit list; no weak suites)                      */
/* ------------------------------------------------------------------ */

#define MBEDTLS_SSL_CIPHERSUITES                              \
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256,         \
    MBEDTLS_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,           \
    MBEDTLS_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384,         \
    MBEDTLS_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384,           \
    MBEDTLS_TLS_RSA_WITH_AES_128_GCM_SHA256,                 \
    MBEDTLS_TLS_RSA_WITH_AES_256_GCM_SHA384

/* ------------------------------------------------------------------ */
/*  TLS record buffer                                                  */
/* ------------------------------------------------------------------ */

/* Default 16 KB is fine for flat model; keep it */
/* #define MBEDTLS_SSL_MAX_CONTENT_LEN 8192 */

/* ------------------------------------------------------------------ */
/*  Entropy limits                                                     */
/* ------------------------------------------------------------------ */

/* We provide one hardware source (custom) + the platform source */
#define MBEDTLS_ENTROPY_MAX_SOURCES 2

/* Use SHA-256 internally (avoids SHA-512 dependency in entropy code) */
#define MBEDTLS_ENTROPY_FORCE_SHA256

/* ------------------------------------------------------------------ */
/*  Modules required by the above choices                              */
/* ------------------------------------------------------------------ */

#define MBEDTLS_AES_C
#define MBEDTLS_ASN1_PARSE_C
#define MBEDTLS_ASN1_WRITE_C
#define MBEDTLS_BASE64_C
#define MBEDTLS_BIGNUM_C
#define MBEDTLS_CIPHER_C
#define MBEDTLS_CTR_DRBG_C
#define MBEDTLS_ECDH_C
#define MBEDTLS_ECDSA_C
#define MBEDTLS_ECP_C
#define MBEDTLS_ENTROPY_C
#define MBEDTLS_GCM_C
#define MBEDTLS_HMAC_DRBG_C
#define MBEDTLS_MD_C
#define MBEDTLS_OID_C
#define MBEDTLS_PEM_PARSE_C
#define MBEDTLS_PK_C
#define MBEDTLS_PK_PARSE_C
#define MBEDTLS_PLATFORM_C
#define MBEDTLS_RSA_C
#define MBEDTLS_SHA256_C
#define MBEDTLS_SHA512_C
#define MBEDTLS_SSL_TLS_C
#define MBEDTLS_X509_CRT_PARSE_C
#define MBEDTLS_X509_USE_C

/* ------------------------------------------------------------------ */
/*  TLS extensions required by modern servers                         */
/* ------------------------------------------------------------------ */

/* RFC 7627 -- Extended Master Secret; required by many strict servers */
#define MBEDTLS_SSL_EXTENDED_MASTER_SECRET

/* RFC 7366 -- Encrypt-then-MAC; harmless for GCM cipher suites */
#define MBEDTLS_SSL_ENCRYPT_THEN_MAC

/* RFC 5746 -- Renegotiation Info extension (some servers require the extension
   itself, not just the SCSV fallback, e.g. rustls-based Gemini servers) */
#define MBEDTLS_SSL_RENEGOTIATION

/* ------------------------------------------------------------------ */
/*  Disabled (not needed for a pure TLS client)                        */
/* ------------------------------------------------------------------ */

/* #define MBEDTLS_NET_C          -- using Watt-32 directly */
/* #define MBEDTLS_SSL_SRV_C      -- no server needed */
/* #define MBEDTLS_SSL_CACHE_C */
/* #define MBEDTLS_SSL_TICKET_C */
/* #define MBEDTLS_SSL_COOKIE_C */
/* #define MBEDTLS_X509_CRL_PARSE_C */
/* #define MBEDTLS_THREADING_C    -- single-threaded DOS */
/* #define MBEDTLS_TIMING_C       -- not needed */
/* #define MBEDTLS_DEBUG_C        -- enable for troubleshooting */

#include "mbedtls/check_config.h"

#endif /* MBEDTLS_CONFIG_H */
