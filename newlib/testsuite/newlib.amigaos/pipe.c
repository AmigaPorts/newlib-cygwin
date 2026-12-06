/* pipe(): short reads, EOF, EPIPE, the wrong end, what the other functions
   make of a pipe, and a read() in one thread that waits for a write() or a
   close() in another.  A newlib built without locks, for a toolchain without
   threads, has no threads to test.

   amigaos.exp links this with newlib-threads.o, as reent-thread.c.  */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/lock.h>
#include <sys/stat.h>

static int failures, sigpipes;

static void check(int ok, const char *what)
{
  if (!ok)
    {
      printf("FAIL: %s (errno %d)\n", what, errno);
      failures++;
    }
}

static void on_sigpipe(int sig)
{
  sigpipes++;
}

static void test_one_thread(void)
{
  static char out[5000], in[5000];
  struct stat st;
  int fd[2], got = 0, n, i;
  FILE *f;

  for (i = 0; i < (int) sizeof out; i++)
    out[i] = 'a' + i % 26;
  check(pipe(fd) == 0, "pipe()");
  check(read(fd[0], in, 0) == 0, "read() of 0 bytes from an empty pipe");
  check(write(fd[1], out, 12) == 12 && read(fd[0], in, sizeof in) == 12
	&& memcmp(in, out, 12) == 0, "read() returns what the pipe holds");
  for (i = 0; i < 50; i++)
    check(write(fd[1], out + i * 100, 100) == 100, "write()");
  while (got < (int) sizeof in && (n = read(fd[0], in + got, 700)) > 0)
    got += n;
  check(got == sizeof in && memcmp(in, out, sizeof in) == 0,
	"what 50 writes have grown the pipe to");
  check(write(fd[1], out, (size_t) -1) == -1 && errno == ENOMEM,
	"write() of more than there is memory");

  check(read(fd[1], in, 1) == -1 && errno == EBADF, "read() of the write end");
  check(write(fd[0], out, 1) == -1 && errno == EBADF,
	"write() to the read end");
  check(lseek(fd[0], 0, SEEK_CUR) == -1 && errno == ESPIPE, "lseek()");
  check(fstat(fd[0], &st) == 0 && S_ISFIFO(st.st_mode), "fstat()");
  check(isatty(fd[0]) == 0 && errno == ENOTTY, "isatty()");

  check(write(fd[1], "x", 1) == 1 && close(fd[0]) == 0,
	"close() of the read end");
  check(write(fd[1], out, 0) == 0, "write() of 0 bytes without a reader");
  signal(SIGPIPE, on_sigpipe);
  check(write(fd[1], out, 1) == -1 && errno == EPIPE && sigpipes == 1,
	"write() without a reader");
  check(close(fd[1]) == 0, "close() of the write end");
  check(lseek(fd[1], 0, SEEK_CUR) == -1 && errno == EBADF
	&& fstat(fd[1], &st) == -1 && errno == EBADF,
	"lseek() and fstat() of a closed pipe");

  check(pipe(fd) == 0 && write(fd[1], "12 ab", 5) == 5 && close(fd[1]) == 0
	&& (f = fdopen(fd[0], "r")) != NULL && fscanf(f, "%d %s", &n, in) == 2
	&& n == 12 && strcmp(in, "ab") == 0 && getc(f) == EOF
	&& fclose(f) == 0, "stdio reads a pipe to its end");
}

#ifdef _RETARGETABLE_LOCKING

/* libgcc's threads, from gthr-amigaos.h, which isn't installed for C.  */
extern __stdargs int __gthread_create (void **, void *(*) (void *), void *);
extern __stdargs int __gthread_join (void *, void **);

static int thread_fd[2];
static int result;

static void *reader(void *arg)
{
  char buf[16];

  (void) arg;
  result = read(thread_fd[0], buf, sizeof buf);
  return 0;
}

/* Another thread reads the empty pipe, and waits until END, the write end or
   the read end, is closed, or else 5 bytes are written.  */
static void test_waiting(int end, int want, const char *what)
{
  void *t;

  result = -2;
  if (pipe(thread_fd) != 0 || __gthread_create(&t, reader, 0) != 0)
    {
      check(0, "a pipe and a thread");
      return;
    }
  usleep(100000);
  check(result == -2, "read() of an empty pipe waits");
  if (end < 0)
    write(thread_fd[1], "hello", 5);
  else
    close(thread_fd[end]);
  __gthread_join(t, 0);
  check(result == want, what);
  if (end != 0)
    close(thread_fd[0]);
  if (end != 1)
    close(thread_fd[1]);
}

#endif

int main(void)
{
  test_one_thread();
#ifdef _RETARGETABLE_LOCKING
  test_waiting(-1, 5, "write() ends the wait");
  test_waiting(1, 0, "close() of the write end ends the wait");
  test_waiting(0, 0, "close() of the read end ends the wait");
#endif
  printf("%d failures\n", failures);
  return failures;
}
