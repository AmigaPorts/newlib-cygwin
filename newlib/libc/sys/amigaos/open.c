#include <errno.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <clib/dos_protos.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <exec/execbase.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <inline/dos.h>
#include <stabs.h>

#pragma GCC optimize ("no-toplevel-reorder")

BPTR * __fh;
int __maxfh;
/* Per descriptor, whether it was opened with O_APPEND: AmigaDOS has no
   such mode, so _write() seeks to the end first.  */
unsigned char *__fhappend;

extern void __seterrno(void);

/* Whether name exists, for the open() flags AmigaDOS has no mode for.  A
   file another handle holds exclusively cannot be locked, but exists.  */
static int __exists(const char *name) {
	BPTR lock = Lock(name, SHARED_LOCK);

	if (lock) {
		UnLock(lock);
		return 1;
	}
	return IoErr() == ERROR_OBJECT_IN_USE;
}

/* Puts r in the table and returns its number, or -1.  Finding a free number
   and taking it is one step, or two tasks that open a file together get the
   same number.  Memory is not allocated under Forbid(): that can wait.  */
static int __take_fh(BPTR r, int flags) {
	for (;;) {
		Forbid();
		BPTR *table = __fh;
		int max = __maxfh, fh = 3;
		while (fh < max && table[fh])
			++fh;
		if (fh < max) {
			table[fh] = r;
			__fhappend[fh] = (flags & O_APPEND) != 0;
			Permit();
			return fh;
		}
		int old = max;
		Permit();

		int n = old + old + 8;
		BPTR *fhs = (BPTR *)calloc(n, sizeof(BPTR));
		unsigned char *append = (unsigned char *)calloc(n, 1);
		if (!fhs || !append) {
			free(fhs);
			free(append);
			errno = ENOMEM;
			return -1;
		}

		Forbid();
		if (__maxfh == old) {
			/* The old tables stay: another task may be reading in them.  */
			memcpy(fhs, __fh, old * sizeof(BPTR));
			memcpy(append, __fhappend, old);
			__fh = fhs;
			__fhappend = append;
			__maxfh = n;
			fhs = 0;
			append = 0;
		}
		Permit();
		/* Another task made the table larger first.  */
		free(fhs);
		free(append);
	}
}

asm("_open: .globl _open");
int _open(const char *name, int flags, ...) {
	int mode;

	/* O_EXCL, and O_TRUNC without O_CREAT, test for the file first: not
	   atomic, as AmigaDOS offers nothing that is.  */
	if ((flags & (O_CREAT | O_EXCL)) == (O_CREAT | O_EXCL) && __exists(name)) {
		errno = EEXIST;
		return -1;
	}
	if ((flags & (O_CREAT | O_TRUNC)) == O_TRUNC && !__exists(name)) {
		__seterrno();
		return -1;
	}

	if (flags & O_TRUNC)
		mode = MODE_NEWFILE;
	else if (flags & O_CREAT)
		mode = MODE_READWRITE;
	else
		mode = MODE_OLDFILE;

	BPTR r = Open(name, mode);
	/* Some handlers do not create a missing file for MODE_READWRITE
	   (libnix has the same fallback).  */
	if (!r && mode == MODE_READWRITE && IoErr() == ERROR_OBJECT_NOT_FOUND)
		r = Open(name, MODE_NEWFILE);
	if (!r) {
		__seterrno();
		return -1;
	}

	int fh = __take_fh(r, flags);
	if (fh < 0)
		Close(r);
	return fh;
}

/* Defines name as the function __dos_name here, but weakly: pipe.c has one that
   knows pipes too, for a program that calls pipe().  */
#define DOS_ALIAS(name) __attribute__((weak, alias("__dos_" #name)))

/* Closes a file handle.  posix_spawn.c replaces it, to leave a handle that a
   child still uses to the child.  */
__attribute__((weak)) LONG __closefh(BPTR fh asm("d1")) {
	return Close(fh);
}

int _close(int file) DOS_ALIAS(close);
int close(int file) DOS_ALIAS(close);
int __dos_close(int file) {
	int r = -1;
	/* 0-2 are the shell's Input() and Output(), or the Workbench window
	   __exit_fh() closes: not ours to Close().  Keep them, too: clearing
	   __fh[0] would make __check_fno() open the window again.  */
	if (file < 3)
		return 0;
	if (file < __maxfh) {
		r = __closefh(__fh[file]) == 0;
		/* open() in another task can replace the table.  */
		Forbid();
		__fh[file] = 0;
		__fhappend[file] = 0;
		Permit();
	}
	return r;
}

static BPTR wbstdout;

/* The DOS handle for descriptor file, or 0 for an invalid or closed one;
   opens the stdio handles on first use.  Shared with lseek.c.  */
BPTR __check_fno(unsigned file) DOS_ALIAS(check_fno);
BPTR __dos_check_fno(unsigned file) {

	if (file >= __maxfh)
		return 0;

	if (file < 3 && __fh[0] == 0) {
		__fh[0] = Input();

		if (__fh[0] == 0) {
			__fh[0] = __fh[1] = __fh[2] = wbstdout = Open("*", MODE_OLDFILE);
		} else {
			/* set if stderr is redirected, as by posix_spawn() */
			BPTR err = ((struct Process *)SysBase->ThisTask)->pr_CES;

			__fh[1] = Output();
			__fh[2] = err ? err : __fh[1];
		}
	}

	return __fh[file];
}

int _write(int file, char *ptr, int len) DOS_ALIAS(write);
int write(int file, char *ptr, int len) DOS_ALIAS(write);
int __dos_write(int file, char *ptr, int len) {
	if (__dos_check_fno(file)) {
		/* A stream cannot seek; it writes at its end anyway.  */
		if (__fhappend[file])
			Seek(__fh[file], 0, OFFSET_END);
		return Write(__fh[file], ptr, len);
	}
	return -1;
}

int _read(int file, char *ptr, int len) DOS_ALIAS(read);
int read(int file, char *ptr, int len) DOS_ALIAS(read);
int __dos_read(int file, char *ptr, int len) {
	if (__dos_check_fno(file))
		return Read(__fh[file], ptr, len);
	return -1;
}


void __init_fh() {
	__fh = (BPTR *)calloc(4, sizeof(BPTR));
	__fhappend = (unsigned char *)calloc(4, 1);
	if (!__fh || !__fhappend)
		exit(ENOMEM);

	__maxfh = 4;
}

void __exit_fh() {
	if (wbstdout)
		Close(wbstdout);
}

int _isatty(int file) DOS_ALIAS(isatty);
int isatty(int file) DOS_ALIAS(isatty);
int __dos_isatty(int file) {
	BPTR handle = __dos_check_fno(file);

	if (!handle) {
		errno = EBADF;
		return 0;
	}
	if (IsInteractive(handle))
		return 1;
	/* A valid descriptor can name a file or a redirected stream.  */
	errno = ENOTTY;
	return 0;
}

ADD2INIT(__init_fh, -50);
ADD2EXIT(__exit_fh, -50);

