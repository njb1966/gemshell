/* compat.h -- 16/32-bit abstraction for OpenWatcom */
#ifndef COMPAT_H
#define COMPAT_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(__386__)
/* 32-bit flat model -- DOS/4GW protected mode */
#define FAR
#define HUGE
#define FMALLOC(s)      malloc(s)
#define FFREE(p)        free(p)
#define FMEMCPY(d,s,n)  memcpy((d),(s),(n))
#define FMEMSET(d,c,n)  memset((d),(c),(n))
#define FMEMCMP(a,b,n)  memcmp((a),(b),(n))
#define FSTRCPY(d,s)    strcpy((d),(s))
#define FSTRNCPY(d,s,n) strncpy((d),(s),(n))
#define FSTRLEN(s)      strlen(s)
#define FSTRCHR(s,c)    strchr((s),(c))

#define VRAM_BASE ((uint16_t *)0xB8000)

#define MAX_PAGE_SIZE   (256UL * 1024UL)
#define MAX_DOC_LINES   8000
#define MAX_LINKS       1000
#define CACHE_USE_HEAP  1

#else
/* 16-bit compact model -- real mode */
#include <malloc.h>

#define FAR             far
#define HUGE            huge
#define FMALLOC(s)      _fmalloc(s)
#define FFREE(p)        _ffree(p)
#define FMEMCPY(d,s,n)  _fmemcpy((d),(s),(n))
#define FMEMSET(d,c,n)  _fmemset((d),(c),(n))
#define FMEMCMP(a,b,n)  _fmemcmp((a),(b),(n))
#define FSTRCPY(d,s)    _fstrcpy((d),(s))
#define FSTRNCPY(d,s,n) _fstrncpy((d),(s),(n))
#define FSTRLEN(s)      _fstrlen(s)
#define FSTRCHR(s,c)    _fstrchr((s),(c))

#define VRAM_BASE ((uint16_t FAR *)0xB8000000L)

/* _fmalloc block = header + data must fit in one 64K segment.
   Use 32K-2 so that (MAX_PAGE_SIZE+1)+header stays well below 64K. */
#define MAX_PAGE_SIZE   0x7FFEu
#define MAX_DOC_LINES   2000
#define MAX_LINKS       255
#define CACHE_USE_HEAP  0

#endif

typedef uint8_t attr_t;

#endif /* COMPAT_H */
