/*
 * $Id$
 *
 * Adapted for NewLib3 by Dennis van der Boon in 2019
 */

#pragma pack(push,2)
#include <devices/timer.h>
#include <powerpc/powerpc_protos.h>
#pragma pack(pop)

#include <_ansi.h>
#include <_syslist.h>
#include <sys/times.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <errno.h>

static struct timeval initclock;

void __inittimer(void)
{
  GetSysTimePPC(&initclock);
}

/* The PPC time base has no fixed epoch.  Use it only for intervals.  */
static void elapsed(struct timeval *delta)
{
  struct timeval now;

  GetSysTimePPC(&now);
  timersub(&now, &initclock, delta);
}

int getrusage(int who, struct rusage *rusage)
{
  switch (who) {
    case RUSAGE_SELF:
      elapsed(&rusage->ru_utime);
      break;
    case RUSAGE_CHILDREN:
      timerclear(&rusage->ru_utime);
      break;
    default:
      errno = EINVAL;
      return -1;
  }
  timerclear(&rusage->ru_stime);
  return 0;
}

clock_t times(struct tms *tp)
{
  struct timeval delta, now;

  elapsed(&delta);

  tp->tms_utime = (unsigned long)delta.tv_sec * CLK_TCK
                  + (delta.tv_usec * CLK_TCK) / 1000000;
  tp->tms_stime = 0;
  tp->tms_cutime = 0;
  tp->tms_cstime = 0;

  /* Preserve the wall-clock based return value and 32-bit wraparound.
     Calling time() here would pull in libc after its last archive scan
     when a program only calls clock().  */
  if (gettimeofday(&now, NULL) < 0 || now.tv_sec == (time_t)-1)
    return (clock_t)-1;
  return (unsigned long)now.tv_sec * CLK_TCK;
}

static void *const __hunkctor_init_inittimer[2]
  __attribute__((section(".init"), used)) = { (void *) __inittimer, (void *) 200 };
