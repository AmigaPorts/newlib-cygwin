/* access(): the protection bits decide, and a lock that someone else holds
   on the object doesn't matter.  Each check prints what failed; the exit
   code is the number of failures.  */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <proto/dos.h>

#define FILE_NAME "T:newlib-access.tmp"
#define DIR_NAME "T:newlib-access.dir"
#define MISSING "T:newlib-access.none"
#define RWX (R_OK | W_OK | X_OK)

static int failures;

static void check(int ok, const char *what)
{
  if (!ok)
    {
      printf("FAIL: %s: %s\n", what, strerror(errno));
      failures++;
    }
}

/* Is access() denied, with the errno WANT?  */
static int denied(const char *name, int mode, int want)
{
  errno = 0;
  return access(name, mode) == -1 && errno == want;
}

int main(void)
{
  FILE *f = fopen(FILE_NAME, "w");
  BPTR lock;

  check(f && fclose(f) == 0, "making a file");
  check(mkdir(DIR_NAME, 0777) == 0, "making a directory");

  check(chmod(FILE_NAME, 0700) == 0 && access(FILE_NAME, RWX) == 0, "file with rwx");
  check(chmod(FILE_NAME, 0600) == 0 && access(FILE_NAME, R_OK | W_OK) == 0, "file with rw");
  check(denied(FILE_NAME, X_OK, EACCES), "X_OK of a file with rw");
  check(chmod(FILE_NAME, 0500) == 0 && access(FILE_NAME, R_OK | X_OK) == 0, "file with rx");
  check(denied(FILE_NAME, W_OK, EACCES), "W_OK of a file with rx");
  check(chmod(FILE_NAME, 0300) == 0 && access(FILE_NAME, W_OK | X_OK) == 0, "file with wx");
  check(denied(FILE_NAME, R_OK, EACCES), "R_OK of a file with wx");
  check(access(FILE_NAME, F_OK) == 0, "F_OK of a file with wx");
  check(chmod(DIR_NAME, 0600) == 0 && access(DIR_NAME, X_OK) == 0, "X_OK of a directory with rw");

  check(denied(MISSING, F_OK, ENOENT), "F_OK of a missing file");
  check(denied(MISSING, RWX, ENOENT), "RWX of a missing file");

  chmod(FILE_NAME, 0700);
  f = fopen(FILE_NAME, "r");
  check(access(FILE_NAME, RWX) == 0, "file open for reading");
  fclose(f);
  lock = Lock((CONST_STRPTR) DIR_NAME, SHARED_LOCK);
  check(access(DIR_NAME, RWX) == 0, "locked directory");
  UnLock(lock);
  check(access("PROGDIR:", RWX) == 0, "PROGDIR:");
  check(access("T:", RWX) == 0, "T:");
  check(access("", RWX) == 0, "current directory");

  check(unlink(FILE_NAME) == 0 && rmdir(DIR_NAME) == 0, "cleaning up");
  return failures;
}
