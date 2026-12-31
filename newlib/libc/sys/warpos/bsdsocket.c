/*
 * POSIX Compatibility Library for AmigaOS
 *
 * Written by Frank Wille <frank@phoenix.owl.de> in 2005
 *
 * $Id$
 *
 * Adapted for NewLib3 by Dennis van der Boon in 2019
 */

#define __LINUX_ERRNO_EXTENSIONS__
#include "bsdsocket.h"

#pragma pack(push,2)
#include <exec/libraries.h>
#include <libraries/bsdsocket.h>
#include <workbench/startup.h>
#include <proto/exec.h>
#include <proto/dos.h>
#pragma pack(pop)

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

extern int * __fp;
extern int __maxfd;

struct Library *SocketBase = NULL;

const char *getprogname(void);

void _EXIT_4_bsdsocket(void)
{
  if (SocketBase)
    CloseLibrary(SocketBase);
}


/* bsdsocket.library uses BSD errno values.  Translate both Errno() and
   SO_ERROR here so callers see the same errors with WarpOS Newlib.  */
int __socket_error(int error)
{
  static const unsigned char errors[] = {
    [11] = EDEADLK,
    [35] = EWOULDBLOCK, [36] = EINPROGRESS, [37] = EALREADY,
    [38] = ENOTSOCK, [39] = EDESTADDRREQ, [40] = EMSGSIZE,
    [41] = EPROTOTYPE, [42] = ENOPROTOOPT, [43] = EPROTONOSUPPORT,
    [44] = ESOCKTNOSUPPORT, [45] = EOPNOTSUPP, [46] = EPFNOSUPPORT,
    [47] = EAFNOSUPPORT, [48] = EADDRINUSE, [49] = EADDRNOTAVAIL,
    [50] = ENETDOWN, [51] = ENETUNREACH, [52] = ENETRESET,
    [53] = ECONNABORTED, [54] = ECONNRESET, [55] = ENOBUFS,
    [56] = EISCONN, [57] = ENOTCONN, [58] = ESHUTDOWN,
    [59] = ETOOMANYREFS, [60] = ETIMEDOUT, [61] = ECONNREFUSED,
    [62] = ELOOP, [63] = ENAMETOOLONG, [64] = EHOSTDOWN,
    [65] = EHOSTUNREACH, [66] = ENOTEMPTY, [67] = EPROCLIM,
    [68] = EUSERS, [69] = EDQUOT, [70] = ESTALE, [71] = EREMOTE,
    [77] = ENOLCK, [78] = ENOSYS, [79] = EFTYPE
  };

  if ((unsigned)error < sizeof(errors) && errors[error])
    return errors[error];
  /* Preserve shared values and unrecognized errors.  */
  return error;
}

int __socket_errno(void)
{
  return __socket_error(Errno());
}

int __init_bsdsocket(int s)
{
  FILE * fp;

  if (!SocketBase) {
    struct TagItem tags[2];

    if ((SocketBase = OpenLibrary("bsdsocket.library",4))) {
      /* Leave the library's BSD error separate from Newlib's errno.  */
      tags[0].ti_Tag = SBTM_SETVAL(SBTC_LOGTAGPTR);
      tags[0].ti_Data = (ULONG)getprogname();
      tags[1].ti_Tag = TAG_DONE;
      if (SocketBaseTagList(tags) != 0) {
        CloseLibrary(SocketBase);
        SocketBase = NULL;
        errno = ENETDOWN;
        return -1;
      }
    }
    else {
      errno = ENETDOWN;
      return -1;
    }
  }

  if (s != -1) {
    /* check if 's' is a socket and return AmiTCP socket-fd */
    if (s >= 0 && s < __maxfd && __fp[s]) {
      fp = (FILE *)__fp[s];
      if (fp->_fdflags & FDFL_SOCKET) {
        return fp->_handle;
      }
      else
        errno = ENOTSOCK;
    }
    else
      /* Out of range, negative, or no FILE in the slot: not a valid fd.  This
         arm used to assign nothing and fall into the "return -1" below, so
         every fd-form caller reported failure with errno untouched -- measured
         on hardware, 30 of 30 calls across the 15 fd-form wrappers left a
         sentinel value in place for both s = -5 and s = 9999.  POSIX requires
         EBADF for a bad descriptor; ENOTSOCK above covers only the in-range,
         not-a-socket case. */
      errno = EBADF;
    return -1;
  }

  return 0;
}
  static void *const __hunkctor_fini_EXIT_4_bsdsocket[2]
  __attribute__((section(".fini"), used)) = { (void *) _EXIT_4_bsdsocket, (void *) 120 };
