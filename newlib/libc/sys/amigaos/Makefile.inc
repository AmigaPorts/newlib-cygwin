libc_a_SOURCES += \
	%D%/getpid.c %D%/lseek.c %D%/unlink.c %D%/dummy.c %D%/open.c \
	%D%/__adddf3.c %D%/__addsf3.c %D%/__divdf3.c %D%/__divsf3.c \
	%D%/__fixdfsi.c %D%/__fixsfsi.c %D%/__fixunsdfsi.c %D%/__fixunssfsi.c \
	%D%/__floatsidf.c %D%/__floatsisf.c %D%/__floatunsidf.c %D%/__floatunsisf.c \
	%D%/__muldf3.c %D%/__mulsf3.c %D%/__negdf2.c %D%/__negsf2.c \
	%D%/__subdf3.c %D%/__subsf3.c \
	%D%/isinf.c %D%/isnan.c \
	%D%/cxxglue.c %D%/__dosbase.c %D%/__mathieeedoubbas.c \
	%D%/abort.c %D%/basename.c %D%/dirname.c %D%/__nocommandline.c %D%/uname.c \
	%D%/clock.c %D%/statvfs.c %D%/__stdiowin.c \
	%D%/__seterrno.c %D%/stat.c %D%/fstat.c %D%/mkdir.c %D%/chmod.c %D%/chdir.c \
	%D%/gettimeofday.c %D%/sleep.c %D%/utime.c %D%/dirent.c %D%/kill.c %D%/sysconf.c %D%/link.c \
	%D%/lock.c %D%/__gmtoffset.c %D%/clock_gettime.c %D%/fnmatch.c \
	%D%/getrlimit.c %D%/popen.c %D%/posix_spawn.c %D%/posix_spawnattr.c %D%/access.c \
	%D%/inet_aton.c %D%/getentropy.c

## pipe.c overrides functions of open.c, lseek.c and fstat.c.  It comes after
## them in libc.a, so that the linker takes it only for pipe().
libc_a_SOURCES += %D%/pipe.c

## lock.c replaces misc/lock.c's empty locks by name, as below.

## The amiga allocator replaces dlmalloc.  libc.a keeps only the last
## object of each name, so these replace stdlib's objects of the same
## names: the dlmalloc parts with no amiga counterpart become empty.
libc_a_SOURCES += \
	%D%/mallocr.cpp %D%/callocr.c %D%/reallocr.c \
	%D%/cfreer.c %D%/freer.c %D%/malignr.c %D%/mallinfor.c %D%/malloptr.c \
	%D%/mallstatsr.c %D%/msizer.c %D%/pvallocr.c %D%/vallocr.c

## environ starts with the process's local variables, and system() works: these
## replace stdlib's objects of the same names, as above.
libc_a_SOURCES += %D%/environ.c %D%/system.c

## The string and memory functions are always optimized for speed.
libc_a_CFLAGS_libc_string = -O2
libc_a_CFLAGS_libc_machine_m68k = -O2

## So are these, which programs often call in loops.  In the multilibs that are
## optimized for size, -fno-inline-small-functions keeps them smaller.
amigaos_hot_cflags = $(if $(filter -Os,$(NEWLIB_CFLAGS)),-O2 -fno-inline-small-functions)
libc_a_CFLAGS_libc_search = $(amigaos_hot_cflags)
libc_a_CFLAGS_libc_stdio_fputc.c = $(amigaos_hot_cflags)
libc_a_CFLAGS_libc_stdio_putc.c = $(amigaos_hot_cflags)
libc_a_CFLAGS_libc_stdlib_mprec.c = $(amigaos_hot_cflags)
libc_a_CFLAGS_libc_stdlib_rand.c = $(amigaos_hot_cflags)
libc_a_CFLAGS_libc_stdlib_strtod.c = $(amigaos_hot_cflags)
libc_a_CFLAGS_libc_stdlib_strtol.c = $(amigaos_hot_cflags)
libc_a_CFLAGS_libc_stdlib_strtoll.c = $(amigaos_hot_cflags)
libc_a_CFLAGS_libc_stdlib_strtoul.c = $(amigaos_hot_cflags)
libc_a_CFLAGS_libc_stdlib_strtoull.c = $(amigaos_hot_cflags)
libc_a_CPPFLAGS_libc_sys_amigaos_mallocr.cpp = $(amigaos_hot_cflags)

## The startup file is installed as newlib-crt0.o, not crt0.o: on this
## target crt0.o, bcrt0.o and friends are ixemul's, and a crt0.o in the
## multilib directories shadowed ixemul's flat ixemul/lib/crt0.o in gcc's
## startfile search.  configure.host turns the generic crt0.o off.
toollib_DATA += newlib-crt0.o
newlib-crt0.o: %D%/crt0.o
	$(AM_V_at)rm -f $@
	$(AM_V_GEN)ln $< $@ >/dev/null 2>/dev/null || cp $< $@
%D%/crt0.o: stmp-targ-include
CLEANFILES += newlib-crt0.o
if HAVE_MULTISUBDIR
noinst_DATA += $(BUILD_MULTISUBDIR)/newlib-crt0.o
$(BUILD_MULTISUBDIR)/newlib-crt0.o: %D%/crt0.o $(BUILD_MULTISUBDIR)
	$(AM_V_at)rm -f $@
	$(AM_V_GEN)ln $< $@ >/dev/null 2>/dev/null || cp $< $@
endif

## newlib-rcrt0.o is the startup file of pure programs (-resident and
## -resident32).
toollib_DATA += newlib-rcrt0.o
newlib-rcrt0.o: %D%/rcrt0.o
	$(AM_V_at)rm -f $@
	$(AM_V_GEN)ln $< $@ >/dev/null 2>/dev/null || cp $< $@
%D%/rcrt0.o: stmp-targ-include %D%/crt0.c
CLEANFILES += newlib-rcrt0.o
if HAVE_MULTISUBDIR
noinst_DATA += $(BUILD_MULTISUBDIR)/newlib-rcrt0.o
$(BUILD_MULTISUBDIR)/newlib-rcrt0.o: %D%/rcrt0.o $(BUILD_MULTISUBDIR)
	$(AM_V_at)rm -f $@
	$(AM_V_GEN)ln $< $@ >/dev/null 2>/dev/null || cp $< $@
endif

## threads.c is not in libc.a: gcc's -pthread links it as an object file,
## before libc, so that its locks are in the program instead of lock.c's.
toollib_DATA += newlib-threads.o
newlib-threads.o: %D%/threads.o
	$(AM_V_at)rm -f $@
	$(AM_V_GEN)ln $< $@ >/dev/null 2>/dev/null || cp $< $@
%D%/threads.o: stmp-targ-include
CLEANFILES += newlib-threads.o
if HAVE_MULTISUBDIR
noinst_DATA += $(BUILD_MULTISUBDIR)/newlib-threads.o
$(BUILD_MULTISUBDIR)/newlib-threads.o: %D%/threads.o $(BUILD_MULTISUBDIR)
	$(AM_V_at)rm -f $@
	$(AM_V_GEN)ln $< $@ >/dev/null 2>/dev/null || cp $< $@
endif

## Earlier installs put the startup file in toollibdir as crt0.o, where it
## would keep shadowing ixemul's; remove it.
INSTALL_DATA_LOCAL += install-amigaos-remove-crt0
install-amigaos-remove-crt0:
	rm -f $(DESTDIR)$(toollibdir)/crt0.o
