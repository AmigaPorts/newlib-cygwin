/* pipe() for m68k-amigaos: a buffer in memory that the two descriptors
   share.  There is no fork() to hand them to another process, and PIPE:
   would not do: its Read() waits until the whole request is filled.

   - read() returns what the pipe holds, waits while it is empty and both
     ends are open, and returns 0 once one is closed.  ^C ends the wait, as
     raise(SIGINT).
   - write() never waits: the buffer grows, without limit, as a program
     without threads could not empty it.  Once the read end is closed, it
     fails with EPIPE, after raise(SIGPIPE).
   - Threads may share a pipe: a semaphore guards it.

   A pipe's descriptor holds its address in open.c's __fh[], tagged.  The
   functions below override the weak ones that take a descriptor, in open.c,
   lseek.c and fstat.c, so only a program that calls pipe() has code for
   pipes.  */

/* As in crt0.c: size matters more here.  */
#pragma GCC optimize ("Os")

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <dos/dos.h>
#include <exec/semaphores.h>
#include <proto/dos.h>
#include <proto/exec.h>

/* The bits that tag a pipe in __fh[], and its write end.  The address is
   shifted like a BPTR, and a real one has neither bit.  */
#define PIPE 0x80000000
#define WRITE_END 0x40000000

extern BPTR *__fh;
extern int __maxfh;

extern BPTR __dos_check_fno(unsigned file);
extern int __dos_read(int file, void *buf, size_t len);
extern int __dos_write(int file, const void *buf, size_t len);
extern int __dos_close(int file);
extern int __dos_isatty(int file);
extern int __dos_fstat(int file, struct stat *st);
extern off_t __dos_lseek(int file, off_t offset, int dir);

struct pipe {
	struct SignalSemaphore lock;
	char *buf;
	size_t start, end, size;
	struct waiter *waiters;
	int users;		/* the open ends and the calls in progress */
	char reader, writer;	/* whether that end is open */
};

/* A read() that waits.  */
struct waiter {
	struct waiter *next;
	struct Task *task;
	ULONG signal;
};

static struct pipe *pipe_of(unsigned long fh) {
	return (struct pipe *)((fh & ~(PIPE | WRITE_END)) << 2);
}

static int is_pipe(int file) {
	return (unsigned)file < (unsigned)__maxfh && (__fh[file] & PIPE);
}

/* Locks the pipe whose write end, or else read end, descriptor file is.  */
static struct pipe *get_pipe(int file, unsigned long write) {
	struct pipe *p = NULL;
	unsigned long fh;

	Forbid();
	if ((unsigned)file < (unsigned)__maxfh
	    && ((fh = __fh[file]) & (PIPE | WRITE_END)) == (PIPE | write)) {
		p = pipe_of(fh);
		p->users++;
	}
	Permit();
	if (p == NULL) {
		errno = EBADF;
		return NULL;
	}
	ObtainSemaphore(&p->lock);
	return p;
}

/* The last user frees the pipe: a read() may still wait in one thread when
   another closes both ends.  */
static void drop_pipe(struct pipe *p) {
	int users;

	Forbid();
	users = --p->users;
	Permit();
	if (users == 0) {
		free(p->buf);
		free(p);
	}
}

/* Whether a read() of the pipe, which is locked, has to wait.  */
static int must_wait(struct pipe *p) {
	return p->start == p->end && p->reader && p->writer;
}

/* Waits, in a read() of the pipe, which is locked.  Returns 0, or -1 with
   errno set.  */
static int wait_for_data(struct pipe *p) {
	BYTE bit = AllocSignal(-1);
	struct waiter w, **prev;
	ULONG got;

	if (bit < 0) {
		errno = EAGAIN;
		return -1;
	}
	w.task = FindTask(NULL);
	w.signal = 1UL << bit;
	w.next = p->waiters;
	p->waiters = &w;
	do {
		ReleaseSemaphore(&p->lock);
		got = Wait(w.signal | SIGBREAKF_CTRL_C);
		ObtainSemaphore(&p->lock);
	} while (!(got & SIGBREAKF_CTRL_C) && must_wait(p));
	for (prev = &p->waiters; *prev != &w; prev = &(*prev)->next)
		;
	*prev = w.next;
	FreeSignal(bit);
	if (got & SIGBREAKF_CTRL_C) {
		errno = EINTR;
		return -1;
	}
	return 0;
}

/* Wakes every read() that waits for the pipe, which is locked.  */
static void wake_readers(struct pipe *p) {
	struct waiter *w;

	for (w = p->waiters; w; w = w->next)
		Signal(w->task, w->signal);
}

int pipe(int fd[2]) {
	/* malloc() memory is 4-byte aligned, so the shift loses nothing.  */
	struct pipe *p = calloc(1, sizeof *p);
	unsigned long fh;
	int i;

	if (p == NULL) {
		errno = ENOMEM;
		return -1;
	}
	/* Two descriptors from open(), whose NIL: handles make way for the
	   pipe's ends: open.c's allocator stays as it is.  */
	fd[0] = open("NIL:", O_RDONLY);
	fd[1] = fd[0] < 0 ? -1 : open("NIL:", O_RDONLY);
	if (fd[1] < 0) {
		if (fd[0] >= 0)
			close(fd[0]);
		free(p);
		return -1;
	}
	InitSemaphore(&p->lock);
	p->users = 2;
	p->reader = p->writer = 1;
	fh = (unsigned long)p >> 2 | PIPE;
	for (i = 0; i < 2; i++) {
		Close(__fh[fd[i]]);
		/* open() in another task can replace the table.  */
		Forbid();
		__fh[fd[i]] = fh | (i ? WRITE_END : 0);
		Permit();
	}
	return 0;
}

BPTR __check_fno(unsigned file) {
	return is_pipe(file) ? 0 : __dos_check_fno(file);
}

_READ_WRITE_RETURN_TYPE _read(int file, void *ptr, size_t len) __attribute__((alias("read")));
_READ_WRITE_RETURN_TYPE read(int file, void *ptr, size_t len) {
	struct pipe *p;
	size_t n;

	if (!is_pipe(file))
		return __dos_read(file, ptr, len);
	p = get_pipe(file, 0);
	if (p == NULL)
		return -1;
	if (len != 0 && must_wait(p) && wait_for_data(p) < 0) {
		ReleaseSemaphore(&p->lock);
		drop_pipe(p);
		if (errno == EINTR) {
			raise(SIGINT);
			errno = EINTR;
		}
		return -1;
	}
	n = p->end - p->start;
	if (n > len)
		n = len;
	memcpy(ptr, p->buf + p->start, n);
	p->start += n;
	if (p->start == p->end)
		p->start = p->end = 0;
	ReleaseSemaphore(&p->lock);
	drop_pipe(p);
	return n;
}

_READ_WRITE_RETURN_TYPE _write(int file, const void *ptr, size_t len) __attribute__((alias("write")));
_READ_WRITE_RETURN_TYPE write(int file, const void *ptr, size_t len) {
	struct pipe *p;
	int ret = -1;

	if (!is_pipe(file))
		return __dos_write(file, ptr, len);
	p = get_pipe(file, WRITE_END);
	if (p == NULL)
		return -1;
	if (len != 0 && !p->reader) {
		errno = EPIPE;
		goto out;
	}
	if (len > p->size - p->end) {
		/* Move what is left to the front, and grow the buffer if that is
		   not enough.  */
		size_t used = p->end - p->start;

		memmove(p->buf, p->buf + p->start, used);
		p->start = 0;
		p->end = used;
		if (len > p->size - used) {
			size_t size = (used + len + 1023) & ~1023;
			char *buf = NULL;

			/* The sum wraps around for a len such as -1.  */
			if (size >= len) {
				/* At least twice as large, so that many small
				   writes don't copy it many times.  */
				if (size < 2 * p->size)
					size = 2 * p->size;
				buf = realloc(p->buf, size);
			}
			if (buf == NULL) {
				errno = ENOMEM;
				goto out;
			}
			p->buf = buf;
			p->size = size;
		}
	}
	memcpy(p->buf + p->end, ptr, len);
	p->end += len;
	ret = len;
	wake_readers(p);
out:
	ReleaseSemaphore(&p->lock);
	drop_pipe(p);
	if (ret < 0 && errno == EPIPE) {
		raise(SIGPIPE);
		errno = EPIPE;
	}
	return ret;
}

off_t _lseek(int file, off_t offset, int dir) __attribute__((alias("lseek")));
off_t lseek(int file, off_t offset, int dir) {
	if (!is_pipe(file))
		return __dos_lseek(file, offset, dir);
	errno = ESPIPE;
	return -1;
}

int _isatty(int file) __attribute__((alias("isatty")));
int isatty(int file) {
	if (!is_pipe(file))
		return __dos_isatty(file);
	errno = ENOTTY;
	return 0;
}

int _fstat(int file, struct stat *st) __attribute__((alias("fstat")));
int fstat(int file, struct stat *st) {
	if (!is_pipe(file))
		return __dos_fstat(file, st);
	memset(st, 0, sizeof *st);
	st->st_mode = S_IFIFO | 0600;
	st->st_nlink = 1;
	st->st_blksize = 512;
	return 0;
}

int _close(int file) __attribute__((alias("close")));
int close(int file) {
	struct pipe *p;
	unsigned long fh;

	if (!is_pipe(file))
		return __dos_close(file);
	fh = __fh[file];
	p = pipe_of(fh);
	/* No new user from here on.  */
	Forbid();
	__fh[file] = 0;
	Permit();
	ObtainSemaphore(&p->lock);
	if (fh & WRITE_END)
		p->writer = 0;
	else
		p->reader = 0;
	wake_readers(p);
	ReleaseSemaphore(&p->lock);
	drop_pipe(p);
	return 0;
}
