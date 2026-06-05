# lib/mbedtls/watcom_flat.mak
#
# Build mbedTLS 2.28 for OpenWatcom wcc386 flat model (DOS/4GW, 386+)
# Run from lib/mbedtls/:  wmake -f watcom_flat.mak
# Output: mbedtls.lib
#
# Requires WATCOM env var set (e.g. /opt/watcom).

CC     = wcc386
AR     = wlib
CFLAGS = -mf -bt=dos -os -zq -w3 -I./include -DNDEBUG

OBJDIR  = obj_watcom
LIB     = mbedtls.lib
LIB_RSP = $(OBJDIR)/wlib.rsp

OBJS = &
    $(OBJDIR)/aes.obj          &
    $(OBJDIR)/asn1parse.obj    &
    $(OBJDIR)/asn1write.obj    &
    $(OBJDIR)/base64.obj       &
    $(OBJDIR)/bignum.obj       &
    $(OBJDIR)/cipher.obj       &
    $(OBJDIR)/cipher_wrap.obj  &
    $(OBJDIR)/constant_time.obj &
    $(OBJDIR)/ctr_drbg.obj     &
    $(OBJDIR)/ecdh.obj         &
    $(OBJDIR)/ecdsa.obj        &
    $(OBJDIR)/ecp.obj          &
    $(OBJDIR)/ecp_curves.obj   &
    $(OBJDIR)/entropy.obj      &
    $(OBJDIR)/entropy_poll.obj &
    $(OBJDIR)/error.obj        &
    $(OBJDIR)/gcm.obj          &
    $(OBJDIR)/hmac_drbg.obj    &
    $(OBJDIR)/md.obj           &
    $(OBJDIR)/oid.obj          &
    $(OBJDIR)/pem.obj          &
    $(OBJDIR)/pk.obj           &
    $(OBJDIR)/pk_wrap.obj      &
    $(OBJDIR)/pkparse.obj      &
    $(OBJDIR)/platform.obj     &
    $(OBJDIR)/platform_util.obj &
    $(OBJDIR)/rsa.obj          &
    $(OBJDIR)/rsa_internal.obj &
    $(OBJDIR)/sha256.obj       &
    $(OBJDIR)/sha512.obj       &
    $(OBJDIR)/ssl_ciphersuites.obj &
    $(OBJDIR)/ssl_cli.obj      &
    $(OBJDIR)/ssl_msg.obj      &
    $(OBJDIR)/ssl_tls.obj      &
    $(OBJDIR)/x509.obj         &
    $(OBJDIR)/x509_crt.obj

# ------------------------------------------------------------------ #
# Run before any target: create obj dir and install our config.h     #
# ------------------------------------------------------------------ #
.BEFORE
    mkdir -p $(OBJDIR)
    cp include/mbedtls/gemshell_config.h include/mbedtls/config.h

# ------------------------------------------------------------------ #
# Default target                                                      #
# ------------------------------------------------------------------ #
all: .SYMBOLIC $(LIB)
    @echo Done: $(LIB)

# ------------------------------------------------------------------ #
# Inference rule: library/*.c -> obj_watcom/*.obj                     #
# .c: library tells wmake to search library/ for .c source files.    #
# ------------------------------------------------------------------ #
.c: library

.c{obj_watcom}.obj: .AUTODEPEND
    $(CC) $(CFLAGS) $[@ -fo=$^@

# ------------------------------------------------------------------ #
# Library targets                                                     #
# ------------------------------------------------------------------ #
$(LIB_RSP): $(OBJS)
    %create $^@
    @for %f in ($(OBJS)) do @%append $^@ +- %f

$(LIB): $(LIB_RSP)
    @if exist $^@ del $^@
    $(AR) -q -b $^@ @$(LIB_RSP)
    @echo Library ready: $^@

clean: .SYMBOLIC
    @if exist $(LIB) del $(LIB)
    @if exist $(OBJDIR)/*.obj del $(OBJDIR)/*.obj
    @if exist $(LIB_RSP) del $(LIB_RSP)
    @echo Clean done
