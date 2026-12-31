/*
 * POSIX Compatibility Library for AmigaOS
 *
 * Written by Frank Wille <frank@phoenix.owl.de> in 2003-2005
 *
 * $Id$
 *
 * Adapted for NewLib3 by Dennis van der Boon in 2019
 */


#pragma pack(push,2)
#include <dos/dos.h>
#include <proto/dos.h>
#pragma pack(pop)

#include <stdarg.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include "fdflags.h"

extern int * __fp;
extern int __maxfd;

int getfd_from (int);

int fcntl(int fd, int cmd, ...)
{
  va_list vl;
  int newfd,flags,rc=0;
  FILE * fp;

  /* __fp holds __maxfd entries, so fd must be below it - the same guard
     read.c, write.c, lseek.c and the rest use. */
  if (fd >= __maxfd || fd < 0 || !(fp = (FILE *)__fp[fd]))
    {
    errno = EBADF;
    return -1;
    }

  va_start(vl,cmd);

  switch (cmd) {
    case F_DUPFD:
      newfd = va_arg(vl,int);
      if (newfd < 0 || newfd > 1023) {
        errno = EINVAL;
        rc = -1;
        break;
      }
      if ((newfd = getfd_from(newfd)) < 0) {
        rc = -1;
        break;
      }
      __fp[newfd] = (int)fp;
      fp->_nestcnt++;
      rc = newfd;
      break;

    case F_GETFD:
    case F_SETFD:
      break;            /* close-on-exec() not implemented */

    case F_GETFL:
      rc = fp->_fcntl & (O_ACCMODE | O_NONBLOCK | O_APPEND);
      break;

    case F_SETFL:
      flags = va_arg(vl,int) & (O_NONBLOCK | O_APPEND);
      if (flags & O_APPEND) {
        /* Only file handles can be passed to Seek.  */
        if (fp->_fdflags & (FDFL_SOCKET | FDFL_DIRLOCK)) {
          errno = EINVAL;
          rc = -1;
          break;
        }
        Seek(fp->_handle,0,OFFSET_END);
      }
      if (fp->_fdflags & FDFL_SOCKET) {
        /* ioctl updates O_NONBLOCK only after the stack accepts it.  */
        LONG on = (flags & O_NONBLOCK) != 0;
        rc = ioctl(fd,FIONBIO,(char *)&on);
        break;
      }
      fp->_fcntl = (fp->_fcntl & ~(O_NONBLOCK | O_APPEND)) | flags;
      break;

    default:
      errno = EINVAL;
      rc = -1;
      break;
  }

  va_end(vl);
  return rc;
}
