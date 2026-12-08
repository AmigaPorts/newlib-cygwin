/* system() for m68k-amigaos: it replaces stdlib's object of the same name.
   Returns the command's AmigaDOS return code, as in libnix and clib2, or -1
   if it can't start a shell.  The command inherits the process's local
   variables, not environ: see environ.c.  */

#include <reent.h>
#include <stdlib.h>
#include <dos/dos.h>
#include <proto/dos.h>

extern void __seterrno(void);

int system(const char *command) {
	LONG rc;

	/* There is a shell.  */
	if (command == NULL)
		return 1;
	rc = SystemTagList((CONST_STRPTR)command, NULL);
	if (rc == -1)
		__seterrno();
	return rc;
}

int _system_r(struct _reent *r, const char *command) {
	return system(command);
}
