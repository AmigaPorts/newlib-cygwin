/* Native ABox checks for the Newlib startup modes.  */
#include "check.h"

#ifdef __MORPHOS__
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

static volatile sig_atomic_t caught;

static void
handle (int sig)
{
  caught = sig;
}

static void
check_files (void)
{
  char dir[] = "T:newlibXXXXXX";
  char src[64], dst[64];
  struct dirent **entries;
  char c;

  CHECK (mkdtemp (dir) == dir);
  snprintf (src, sizeof src, "%s/source", dir);
  snprintf (dst, sizeof dst, "%s/dest", dir);
  int fd = open (src, O_CREAT | O_WRONLY | O_NOCTTY | O_SYNC, 0600);
  CHECK (fd >= 0);
  CHECK (fcntl (fd, F_SETFL, O_WRONLY | O_APPEND | O_CREAT) == 0);
  CHECK (write (fd, "a", 1) == 1);
  CHECK (close (fd) == 0);
  CHECK (open (src, O_CREAT | O_EXCL | O_WRONLY, 0600) == -1);
  CHECK (errno == EEXIST);
  fd = open (dst, O_CREAT | O_WRONLY, 0600);
  CHECK (fd >= 0);
  CHECK (close (fd) == 0);
  CHECK (scandir (dir, &entries, NULL, alphasort) == 2);
  CHECK (strcmp (entries[0]->d_name, "dest") == 0);
  free (entries[0]);
  free (entries[1]);
  free (entries);
  CHECK (rename (src, dst) == 0);
  fd = open (dst, O_RDONLY);
  CHECK (fd >= 0);
  CHECK (read (fd, &c, 1) == 1 && c == 'a');
  CHECK (close (fd) == 0);
  CHECK (unlink (dst) == 0);
  CHECK (rmdir (dir) == 0);
}
#endif

int
main (void)
{
#ifdef __MORPHOS__
  unsigned char data[257];
  CHECK (getentropy (data, sizeof data) == -1);
  CHECK (errno == EIO);
  CHECK (getentropy (data, 256) == 0);
  arc4random_buf (data, sizeof data);
  for (size_t alignment = 16; alignment <= 4096; alignment *= 4)
    {
      void *p = NULL;
      CHECK (posix_memalign (&p, alignment, 4097) == 0);
      CHECK (p != NULL && ((uintptr_t) p & (alignment - 1)) == 0);
      volatile unsigned char *v = p;
      v[0] = 1;
      v[4096] = 2;
      CHECK (v[0] == 1 && v[4096] == 2);
      free (p);
    }
  CHECK (signal (SIGTERM, handle) != SIG_ERR);
  CHECK (kill (getpid (), SIGTERM) == 0);
  CHECK (caught == SIGTERM);
  check_files ();
#endif
  return 0;
}
