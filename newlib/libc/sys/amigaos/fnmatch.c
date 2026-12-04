/* fnmatch() from libc/posix, which newlib does not build for AmigaOS.
   It is POSIX fnmatch(), not MatchPattern(): #? is no wildcard, and only
   FNM_CASEFOLD ignores case.  AmigaOS loads no collation tables, so a
   range such as [a-z] compares character codes.  collate.c is left out:
   it would link fopen() and the rest of stdio into every program that
   matches a name.  */

/* As libc/posix is built: fnmatch() takes the GNU flags.  */
#define _GNU_SOURCE

/* A constant, so that the collation branch and its strcoll() go.  */
#include "../../posix/collate.h"
#define __collate_load_error 1

#include "../../posix/fnmatch.c"
