libc_a_SOURCES += %D%/files.c %D%/memory.c %D%/lock.c %D%/system.c libc/sys/amigaos/dirent.c

## GCC selects newlib/crt0i.o, lcrt0i.o or scrt0i.o before the C library.
## The executable entry must be the first code in .text.
morphosstartupdir = $(tooldir)/lib/newlib
if HAVE_MULTISUBDIR
morphosstartup_DATA = lcrt0i.o scrt0i.o
else
morphosstartup_DATA = crt0i.o
endif
crt0i.o lcrt0i.o scrt0i.o: %D%/crt0.c stmp-targ-include
	$(AM_V_CC)$(COMPILE) -I$(builddir)/targ-include -I$(srcdir)/libc/include -fno-toplevel-reorder -fno-function-sections $(MORPHOS_START_FLAGS) -c $< -o $@
lcrt0i.o: MORPHOS_START_FLAGS = -DMORPHOS_BASEREL
scrt0i.o: MORPHOS_START_FLAGS = -DMORPHOS_BASEREL -DMORPHOS_RESIDENT -mresident32
CLEANFILES += crt0i.o lcrt0i.o scrt0i.o
