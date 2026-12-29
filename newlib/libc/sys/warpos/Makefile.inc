## WarpOS system calls and startup support from DvdBoon/Newlib_WarpOS.
## Newlib provides errno.  Every object must be relocatable for PPC hunks.
toollib_LIBRARIES += libglosswos.a
libglosswos_a_CFLAGS = $(AM_CFLAGS) -mrelocatable
$(libglosswos_a_OBJECTS): stmp-targ-include
libglosswos_a_SOURCES = \
	%D%/__gmtoffset.c %D%/__nocommandline.c %D%/__stdiowin.c %D%/accept.c \
	%D%/access.c %D%/bind.c %D%/bsdsocket.c %D%/chdir.c %D%/chmod.c %D%/chown.c \
	%D%/close.c %D%/closesocket.c %D%/connect.c %D%/creat.c %D%/dir.c \
	%D%/dirname.c %D%/dup.c %D%/dup2.c %D%/execl.c %D%/execle.c %D%/execlp.c \
	%D%/execve.c %D%/execvp.c %D%/fcntl.c %D%/fnmatch.c %D%/fstat.c \
	%D%/fsync.c %D%/ftruncate.c %D%/getcwd.c %D%/getdtablesize.c %D%/getentropy.c \
	%D%/gethostbyaddr.c %D%/gethostbyname.c %D%/gethostid.c %D%/gethostname.c \
	%D%/getid.c %D%/getlogin.c %D%/getnetbyaddr.c %D%/getnetbyname.c \
	%D%/getpass.c %D%/getpeername.c %D%/getpid.c %D%/getppid.c \
	%D%/getprotobyname.c %D%/getprotobynumber.c %D%/getpwent.c %D%/getpwnam.c \
	%D%/getservbyname.c %D%/getservbyport.c %D%/getsockname.c %D%/getsockopt.c \
	%D%/gettod.c %D%/inet_addr.c %D%/inet_lnaof.c %D%/inet_makeaddr.c \
	%D%/inet_netof.c %D%/inet_network.c %D%/inet_ntoa.c %D%/ioctl.c %D%/isatty.c \
	%D%/kill.c %D%/kprintf.c %D%/link.c %D%/listen.c %D%/lockwos.c %D%/lseek.c \
	%D%/malloc.c %D%/mallocglue.c %D%/mkdir.c %D%/nanosleep.c %D%/open.c \
	%D%/pathconf.c %D%/pclose.c %D%/popen.c %D%/progname.c %D%/prot.c %D%/read.c \
	%D%/readlink.c %D%/realloc.c %D%/realpath.c %D%/recv.c %D%/recvfrom.c \
	%D%/recvmsg.c %D%/rename.c %D%/samefile.c %D%/scandir.c %D%/select.c \
	%D%/send.c %D%/sendmsg.c %D%/sendto.c %D%/setsockopt.c %D%/shutdown.c \
	%D%/sigprocmask.c \
	%D%/sleep.c %D%/socket.c %D%/socket2fd.c %D%/socketselect.c %D%/sockstat.c \
	%D%/stat.c %D%/symlink.c %D%/times.c %D%/truncate.c %D%/unlink.c \
	%D%/usleep.c %D%/utime.c %D%/wait.c %D%/write.c %D%/amigapath.h \
	%D%/bsdsocket.h %D%/fdflags.h %D%/prot.h %D%/sockstat.h %D%/warning.h

## These replace string's objects of the same names in libc.a.
libc_a_SOURCES += %D%/memcpy.c %D%/memmove.c %D%/wordcopy.h
