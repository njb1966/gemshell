# GemShell Makefile -- OpenWatcom wmake
# Usage:
#   wmake           -- build 16-bit GEMSHELL.EXE
#   wmake target=32 -- build 32-bit GEMSHEL3.EXE
#   wmake clean     -- remove build artifacts
#
# NOTE: both targets share src/*.obj -- run "wmake clean" before switching
# between 16-bit and 32-bit builds or the linker will complain.

SRCDIR = src

WATT32  = lib/watt32
MBED    = lib/mbedtls

!ifdef target
! if "$(target)" == "32"
CC       = wcc386
CFLAGS   = -mf -os -zq -w4 -DTARGET32 &
           -i=$(SRCDIR) &
           -i=$(WATT32)/inc &
           -i=$(MBED)/include
LDSYSTEM = causeway
OUTNAME  = gemshel3
LIBPATH1 = $(%WATCOM)/lib386/dos
LIBPATH2 = $(%WATCOM)/lib386
EXTRALIBS = library $(WATT32)/lib/wattcpwf.lib library $(MBED)/mbedtls.lib
! endif
!else
CC       = wcc
CFLAGS   = -mc -os -zq -w4 -i=$(SRCDIR)
LDSYSTEM = dos
OUTNAME  = gemshell
LIBPATH1 = $(%WATCOM)/lib286/dos
LIBPATH2 = $(%WATCOM)/lib286
EXTRALIBS =
!endif

OBJS_COMMON = &
$(SRCDIR)/gemshell.obj &
$(SRCDIR)/screen.obj &
$(SRCDIR)/kbd.obj &
$(SRCDIR)/doc.obj &
$(SRCDIR)/gemtext.obj &
$(SRCDIR)/gopher.obj &
$(SRCDIR)/viewport.obj &
$(SRCDIR)/nav.obj &
$(SRCDIR)/ui.obj

!ifdef target
! if "$(target)" == "32"
OBJS = $(OBJS_COMMON) &
$(SRCDIR)/net.obj &
$(SRCDIR)/tls.obj &
$(SRCDIR)/fetch.obj &
$(SRCDIR)/entropy_dos.obj
! endif
!else
OBJS = $(OBJS_COMMON)
!endif

$(OUTNAME).exe : $(OBJS)
	wlink system $(LDSYSTEM) libpath $(LIBPATH1) libpath $(LIBPATH2) $(EXTRALIBS) name $(OUTNAME) file { $(OBJS) }

.c : $(SRCDIR)

.c.obj :
	$(CC) $(CFLAGS) -fo=$@ $[@

clean : .symbolic
	rm -f $(SRCDIR)/*.obj gemshell.exe gemshel3.exe
