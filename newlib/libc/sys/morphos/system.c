/* MorphOS process and clock services.  DOS dates are local, relative to
   1978.  Keep the system offset separate from the application's TZ.  */
#include <errno.h>
#include <reent.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/time.h>
#include <sys/times.h>
#include <time.h>
#include <unistd.h>
#include <dos/dosextens.h>
#include <exec/system.h>
#include <devices/timer.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/locale.h>
#include <proto/timer.h>
#include "../amigaos/amigatime.h"

/* dos.library keeps timer.device open for the life of the program.  */
#define TimerBase (DOSBase->dl_TimeReq->tr_node.io_Device)
long __gmtoffset;
static uint64_t started;
static ULONG frequency;
extern struct Task *__morphos_main_task;

extern int __morphos_dos_error (void);

/* The common AmigaDOS directory routines call this on an IoErr().  */
void
__seterrno (void)
{
  __morphos_dos_error ();
}

static clock_t
uptime (void)
{
  struct TimeVal tv;
  GetUpTime (&tv);
  return tv.tv_secs * CLOCKS_PER_SEC + tv.tv_micro / (1000000 / CLOCKS_PER_SEC);
}

void
__morphos_init_time (void)
{
  /* A shell command can run on a task that predates the program.  */
  if (NewGetTaskAttrsA (NULL, &started, sizeof (started),
                        TASKINFOTYPE_CPUTIME, NULL) != sizeof (started)
      || NewGetSystemAttrsA (&frequency, sizeof (frequency),
                             SYSTEMINFOTYPE_TBCLOCKFREQUENCY, NULL)
         != sizeof (frequency))
    frequency = 0;
  struct Library *LocaleBase = OpenLibrary ("locale.library", 38);
  if (LocaleBase)
    {
      struct Locale *locale = OpenLocale (NULL);
      if (locale)
        {
          __gmtoffset = locale->loc_GMTOffset * 60;
          CloseLocale (locale);
        }
      CloseLibrary (LocaleBase);
    }
}

int
gettimeofday (struct timeval *tv, void *zone)
{
  if (tv)
    {
      struct TimeVal now;
      GetSysTime (&now);
      tv->tv_sec = now.tv_secs + AMIGA_EPOCH + __gmtoffset;
      tv->tv_usec = now.tv_micro;
    }
  if (zone)
    {
      struct timezone *tz = zone;
      tz->tz_minuteswest = __gmtoffset / 60;
      tz->tz_dsttime = 0;
    }
  return 0;
}

int
clock_getres (clockid_t id, struct timespec *res)
{
  if (id != CLOCK_REALTIME && id != CLOCK_MONOTONIC)
    {
      errno = EINVAL;
      return -1;
    }
  if (res)
    *res = (struct timespec) {0, 1000};
  return 0;
}

int
clock_gettime (clockid_t id, struct timespec *ts)
{
  if (id == CLOCK_MONOTONIC)
    {
      struct TimeVal tv;
      GetUpTime (&tv);
      ts->tv_sec = tv.tv_secs;
      ts->tv_nsec = tv.tv_micro * 1000;
    }
  else if (id == CLOCK_REALTIME)
    {
      struct timeval tv;
      gettimeofday (&tv, NULL);
      ts->tv_sec = tv.tv_sec;
      ts->tv_nsec = tv.tv_usec * 1000;
    }
  else
    {
      errno = EINVAL;
      return -1;
    }
  return 0;
}

clock_t
times (struct tms *buf)
{
  uint64_t ticks;
  if (!frequency || NewGetTaskAttrsA (NULL, &ticks, sizeof (ticks),
                                      TASKINFOTYPE_CPUTIME, NULL) != sizeof (ticks))
    {
      errno = ENOSYS;
      return (clock_t) -1;
    }
  /* Workers have their own DOS tasks.  Only the startup task needs its
     pre-launch CPU time subtracted.  Split before scaling to avoid overflow. */
  if (FindTask (NULL) == __morphos_main_task)
    ticks -= started;
  if (buf)
    {
      clock_t cpu = (ticks / frequency) * CLOCKS_PER_SEC
                    + (ticks % frequency) * CLOCKS_PER_SEC / frequency;
      *buf = (struct tms) {cpu, 0, 0, 0};
    }
  return uptime ();
}

int
nanosleep (const struct timespec *req, struct timespec *rem)
{
  if (req->tv_sec < 0 || (unsigned long) req->tv_nsec >= 1000000000UL)
    {
      errno = EINVAL;
      return -1;
    }
  /* Round positive delays up to the DOS clock tick.  */
  uint64_t ticks = (uint64_t) req->tv_sec * TICKS_PER_SECOND
    + ((uint64_t) req->tv_nsec * TICKS_PER_SECOND + 999999999) / 1000000000;
  while (ticks)
    {
      unsigned long n = ticks > INT32_MAX ? INT32_MAX : ticks;
      Delay (n);
      ticks -= n;
    }
  return 0;
}

unsigned
sleep (unsigned seconds)
{
  while (seconds)
    {
      unsigned n = seconds > 86400 ? 86400 : seconds;
      Delay (n * TICKS_PER_SECOND);
      seconds -= n;
    }
  return 0;
}

int
usleep (useconds_t us)
{
  struct timespec ts = {us / 1000000, us % 1000000 * 1000};
  return nanosleep (&ts, NULL);
}

pid_t
getpid (void)
{
  return (pid_t) ((uintptr_t) FindTask (NULL) >> 2);
}

/* Newlib's raise() delegates default signal actions here.  Never treat an
   arbitrary process id as a task pointer.  */
int
kill (pid_t pid, int sig)
{
  if (pid != getpid ())
    {
      errno = ESRCH;
      return -1;
    }
  if (!sig)
    return 0;
  if (sig < 0 || sig >= NSIG)
    {
      errno = EINVAL;
      return -1;
    }
  /* raise() calls back here for SIG_DFL.  Delegate only when it has
     a handler to dispatch or the disposition is SIG_IGN.  */
  if (sig != SIGKILL && _REENT_SIG_FUNC (_REENT)
      && _REENT_SIG_FUNC (_REENT)[sig] != SIG_DFL)
    return raise (sig);
  if (sig == SIGABRT || sig == SIGINT || sig == SIGTERM || sig == SIGKILL)
    _exit (RETURN_FAIL);
  errno = ENOSYS;
  return -1;
}

int
system (const char *command)
{
  if (!command)
    return 1;
  LONG rc = SystemTagList (command, NULL);
  return rc == -1 ? __morphos_dos_error () : rc;
}

int
_system_r (struct _reent *r, const char *command)
{
  int rc = system (command);
  if (rc == -1)
    _REENT_ERRNO (r) = errno;
  return rc;
}
