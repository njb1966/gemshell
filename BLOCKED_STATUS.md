# GemShell — Blocked Status (2026-04-25)

## Goal
Make GemShell work for retro enthusiasts on authentic vintage hardware.
Minimum viable target: **486DX2/66**.

---

## What Works

- Local `.gmi` and `.gop` file browsing: WORKING
- TLS infrastructure (mbedTLS 2.28): COMPILES AND LINKS
- Gemini fetch pipeline (fetch.c / tls.c / net.c): IMPLEMENTED
- `MBEDTLS_SSL_RENEGOTIATION` fix: APPLIED (fixed fatal alert -0x7780 on gemcities.com)
- ECC speed tuning in gemshell_config.h: APPLIED
  - `MBEDTLS_HAVE_ASM` (Watcom MULADDC_CORE inline asm)
  - `MBEDTLS_ECP_WINDOW_SIZE 4`
  - `MBEDTLS_ECP_FIXED_POINT_OPTIM 1`
  - `MBEDTLS_ECP_DP_CURVE25519_ENABLED`
- Build: `wmake target=32` → `gemshel3.exe` (CauseWay 32-bit DOS)

---

## Current Blocker

**gemcities.com (and likely all Gemini network requests) cause a hard freeze in DOSBox-X.**

- Symptom: PC speaker "break sound" (beep), then DOSBox-X total freeze at "Connecting..."
- Tested with: `cycles=fixed 8000`, `cputype=486_slow`, `core=normal`, NE2000 slirp backend
- Both blocking I/O and FIONBIO non-blocking I/O approaches cause the same crash
- The freeze appears to be a CauseWay DPMI extender protection fault triggered somewhere
  inside the Watt-32 + mbedTLS call stack

### Attempts Made
1. **FIONBIO non-blocking sockets** + `delay(1)` yield loop in net_recv/net_send
   - Result: same crash
2. **Reverted to simple blocking recv/send** (current state of net.c)
   - Result: same crash

### Prime Suspects (uninvestigated)
- `sock_init()` or Watt-32 internals corrupting the DPMI flat-model stack/selector
- CauseWay stack overflow during TLS handshake (ECC math is deeply recursive)
- mbedTLS calling `malloc()` / CauseWay heap running out of memory mid-handshake
- Watt-32 interrupt handler (IRQ 3/5 for NE2000) conflicting with CauseWay DPMI
- ECC computation exhausting stack before it even touches the network layer

---

## Current State of Key Files

### src/net.c
Simple blocking I/O. No FIONBIO. Watt-32 timeouts set via:
```
dns_timeout       = 8
sock_delay        = 8
sock_data_timeout = 8
```

### lib/mbedtls/include/mbedtls/gemshell_config.h
All ECC optimizations applied. MBEDTLS_SSL_RENEGOTIATION enabled.
See file for full contents.

---

## Recommended Next Diagnostic Steps

1. **Add a stack size directive** to the CauseWay linker command:
   ```
   option stack=65536
   ```
   Default CauseWay stack may be too small for deep TLS + ECC call chains.

2. **Add debug printf breadcrumbs** in tls.c / fetch.c to pinpoint exactly where the crash occurs:
   - After `net_init()`
   - After `net_connect()`
   - After `tls_connect()` starts
   - After `mbedtls_ssl_handshake()` first call
   - etc.

3. **Test with a non-TLS TCP connection** (e.g., raw Gopher on port 70) to determine if
   the crash is Watt-32-specific or TLS/mbedTLS-specific.

4. **Check CauseWay memory** — print `_memavl()` or similar before and during handshake
   to rule out heap exhaustion.

5. **Try DOSBox-X with higher cycles** (`cycles=fixed 100000`) — unlikely to fix a
   protection fault but rules out a pure timing issue.

---

## Build Instructions (when resuming)

```bash
# From /home/nick/projects/gemini/gemshell
export WATCOM=/home/nick/dos/tools/WATCOM
export PATH=$WATCOM/binl64:$PATH
export INCLUDE=$WATCOM/h
export LIB=$WATCOM/lib286/dos

# Full rebuild of mbedTLS (only needed if gemshell_config.h changed):
cd lib/mbedtls
rm -f *.obj mbedtls.lib
wmake -f watcom_flat.mak
cd ../..

# Build gemshell:
rm -f gemshel3.exe
wmake target=32
```

---

## DOSBox-X Config (user's setup)
- `cycles=fixed 8000`, `cputype=486_slow`, `core=normal`
- NE2000 with slirp backend
- CauseWay DPMI extender (bundled in gemshel3.exe)
