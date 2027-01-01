/*
 * $Id$
 *
 * Adapted for NewLib3 by Dennis van der Boon in 2019
 */

#pragma pack(push,2)
#include <dos/dos.h>
#include <proto/dos.h>
#include <devices/timer.h>
#pragma pack(pop)

#include <_ansi.h>
#include <_syslist.h>
#include <sys/time.h>
#include <sys/times.h>
#include <sys/timeb.h>

/* GetSysTimePPC can count from the time the PowerPC was started.
   Only DateStamp supplies the calendar date, relative to 1 January 1978.  */
int _gettimeofday (struct timeval *ptimeval, void *ptimezone)
{
  if (ptimeval) {
    struct DateStamp t;
    DateStamp(&t);
    ptimeval->tv_sec = ((t.ds_Days + 2922UL) * 1440 + t.ds_Minute) * 60
                       + t.ds_Tick / TICKS_PER_SECOND;
    ptimeval->tv_usec = (t.ds_Tick % TICKS_PER_SECOND) * 1000000 / TICKS_PER_SECOND;
  }
  return 0;
}

int ftime(struct timeb *tbp)
{
  struct timeval tv;

  gettimeofday(&tv, NULL);
  tbp->time = tv.tv_sec;
  tbp->millitm = tv.tv_usec / 1000;
  /* WarpOS does not supply timezone information.  */
  tbp->timezone = 0;
  tbp->dstflag = 0;
  return 0;
}
