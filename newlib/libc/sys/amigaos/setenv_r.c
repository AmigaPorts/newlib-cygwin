/* setenv(), putenv() and unsetenv() for m68k-amigaos: as in libnix, they
   also set or delete the process's local variable, so that a command run
   with System() inherits the environment.  This object replaces stdlib's
   setenv_r.o.

   As in libnix and clib2:
   - A program started from a shell runs on the shell's process, so the
     changes stay in the shell after the program exits.
   - environ keeps its names case sensitive; the local variables are not, so
     names that differ only in case share one, and the local variable has the
     last one set.
   - A thread is a process of its own: its changes reach environ, which all
     threads share, but only its own local variables.  As in POSIX, the
     functions are not safe to call from several threads at once.  */

#include <errno.h>
#include <reent.h>
#include <stdlib.h>
#include <string.h>
#include <dos/var.h>
#include <proto/dos.h>

/* The generic functions, under other names.  */
#define _setenv_r __environ_setenv_r
#define _unsetenv_r __environ_unsetenv_r
#include "../../stdlib/setenv_r.c"
#undef _setenv_r
#undef _unsetenv_r

int _setenv_r(struct _reent *reent_ptr, const char *name, const char *value, int rewrite) {
	int offset, ret;

	if (*name == '\0' || strchr(name, '=') != NULL) {
		errno = EINVAL;
		return -1;
	}
	if (!rewrite && _findenv_r(reent_ptr, name, &offset))
		return 0;
	/* environ first: if it runs out of memory, the local variable keeps its
	   value too.  A local variable that can't be set only misses in the
	   commands the program runs.  */
	ret = __environ_setenv_r(reent_ptr, name, value, 1);
	if (ret == 0)
		SetVar((CONST_STRPTR) name, (CONST_STRPTR) value, -1, GVF_LOCAL_ONLY | LV_VAR);
	return ret;
}

int _unsetenv_r(struct _reent *reent_ptr, const char *name) {
	int ret = __environ_unsetenv_r(reent_ptr, name);

	if (ret == 0)
		DeleteVar((CONST_STRPTR) name, GVF_LOCAL_ONLY | LV_VAR);
	return ret;
}
