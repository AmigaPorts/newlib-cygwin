/* popen() and pclose() for m68k-amigaos, from libnix.

   popen() runs the command asynchronously with one end of a PIPE: channel as
   its input or output, and returns the other end.  An NP_ExitCode hook records
   the command's return code, which pclose() waits for, in any task.

   With "w", the command's output goes to the console, or to NIL: without one,
   not to our stdout as in POSIX: AmigaOS 3.x can't duplicate a file handle,
   and the shell closes SYS_Output when an asynchronous command ends.  */

/* Starting a process takes far longer than any of this, so make it small.  */
#pragma GCC optimize ("Os")

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dos/dosextens.h>
#include <dos/dostags.h>
#include <exec/execbase.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include "stabs.h"

struct popen_child {
	struct popen_child *next;
	FILE *fp;
	struct Task *waiter;	/* in pclose() */
	volatile LONG rc;
	volatile BYTE done;
};

static struct popen_child *children;
static unsigned counter;

/* Runs in the command's process as it exits, with the process's return code in
   d0 and NP_ExitData in d1.  That process is the shell, whose own return code
   is not the command's (OS 3.2 always passes 3976), so take the command's from
   the shell's CLI structure.  It must not touch our globals: in -fbaserel
   builds a4 does not point at our data there.  Forbid() keeps pclose() from
   freeing c between setting done and Signal().  */
static void child_exit(LONG rc asm("d0"), struct popen_child *c asm("d1")) {
	struct ExecBase *SysBase = *(struct ExecBase **)4;
	struct Process *me = (struct Process *)SysBase->ThisTask;
	struct CommandLineInterface *cli = BADDR(me->pr_CLI);

	Forbid();
	c->rc = cli ? cli->cli_ReturnCode : rc;
	c->done = 1;
	if (c->waiter)
		Signal(c->waiter, SIGF_SINGLE);
	Permit();
}

FILE *popen(const char *command, const char *type) {
	char pname[40];
	struct popen_child *c;
	BPTR end, other;
	FILE *fp;
	int reading;

	if ((type[0] != 'r' && type[0] != 'w') || type[1] != '\0') {
		errno = EINVAL;
		return NULL;
	}
	reading = type[0] == 'r';

	if ((c = malloc(sizeof(*c))) == NULL) {
		errno = ENOMEM;
		return NULL;
	}
	c->waiter = NULL;
	c->done = 0;

	/* A name for the channel, without linking printf().  */
	utoa((unsigned)c, stpcpy(pname, "PIPE:newlib-popen-"), 16);
	utoa(counter++, stpcpy(pname + strlen(pname), "-"), 10);

	/* Open both ends before starting the command: if it finished before we
	   opened ours, the channel would be gone and we would wait on a new,
	   empty one.  */
	end = Open((CONST_STRPTR)pname, reading ? MODE_NEWFILE : MODE_OLDFILE);
	fp = end ? fopen(pname, type) : NULL;
	if (fp) {
		/* The command's other stream: no input while we read its output,
		   and our console, if there is one, for its output while we feed
		   its input.  */
		if (reading)
			other = Open((CONST_STRPTR)"NIL:", MODE_OLDFILE);
		else if ((other = Open((CONST_STRPTR)"*", MODE_NEWFILE)) == 0)
			other = Open((CONST_STRPTR)"NIL:", MODE_NEWFILE);
		if (other) {
			/* On success the command's process closes end and other.  */
			if (SystemTags((CONST_STRPTR)command,
				       SYS_Input, reading ? other : end,
				       SYS_Output, reading ? end : other,
				       SYS_Asynch, TRUE,
				       SYS_UserShell, TRUE,
				       NP_ExitCode, (ULONG)child_exit,
				       NP_ExitData, (ULONG)c,
				       TAG_END) != -1) {
				c->fp = fp;
				Forbid();
				c->next = children;
				children = c;
				Permit();
				return fp;
			}
			Close(other);
		}
		fclose(fp);
	}
	if (end)
		Close(end);
	free(c);
	errno = EIO;
	return NULL;
}

/* Returns the command's AmigaDOS return code, as system() does.  A Ctrl-C
   while it waits stays with the caller, as pclose() has no process to pass it
   on to, unlike waitpid().  */
int pclose(FILE *fp) {
	struct popen_child **p, *c;
	LONG rc;
	int closed, err;

	Forbid();
	for (p = &children; (c = *p) != NULL; p = &c->next)
		if (c->fp == fp) {
			*p = c->next;
			break;
		}
	Permit();
	if (c == NULL) {
		errno = ECHILD;
		return -1;
	}

	/* Closing our end gives the command end of file on its input.  A failed
	   flush of what we wrote to it is an error, whatever the command
	   returns.  */
	closed = fclose(fp);
	err = errno;
	Forbid();
	c->waiter = FindTask(NULL);
	while (!c->done)
		Wait(SIGF_SINGLE);
	/* also used by semaphores, so leave none behind */
	SetSignal(0, SIGF_SINGLE);
	Permit();
	rc = c->rc;
	free(c);
	if (closed != 0) {
		errno = err;
		return -1;
	}
	return rc;
}

/* A command still running would call child_exit() after our code is unloaded,
   so wait for it.  This runs before __exitstdio() closes the files.  */
void __exitpopen(void) {
	while (children)
		pclose(children->fp);
}

ADD2EXIT(__exitpopen, 10);
