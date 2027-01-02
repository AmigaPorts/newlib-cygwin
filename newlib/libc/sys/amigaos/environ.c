/* environ for AmigaOS and MorphOS: it starts as a copy of the process's local
   variables, those of the shell or the ones a parent passed to System().
   This object replaces stdlib's environ.o, so any program that uses the
   environment gets it.

   As in POSIX, names are case sensitive, and setenv() and the others only
   change the program's copy: a program started from a shell runs on the
   shell's process, so a changed local variable would stay in the shell.  A
   command run with System() inherits the local variables, not environ, so it
   doesn't see what setenv() changed.

   A variable is copied as it is, for its whole length: getenv() stops at a
   NUL, but not at a newline as GetVar() would.  When memory runs out,
   environ holds the variables copied so far.  */

#include "../../stdlib/environ.c"

#include <string.h>
#include <exec/execbase.h>
#include <dos/dosextens.h>
#include <dos/var.h>
#include <proto/exec.h>
#ifndef __MORPHOS__
#include "stabs.h"

/* <sys/unistd.h> declares environ as (*environ_ptr), as libnix's does.  */
char ***environ_ptr = &environ;
#endif

static struct LocalVar *next_var(struct LocalVar *v) {
	for (v = (struct LocalVar *) v->lv_Node.ln_Succ; v->lv_Node.ln_Succ; v = (struct LocalVar *) v->lv_Node.ln_Succ)
		if (v->lv_Node.ln_Type == LV_VAR)
			return v;
	return NULL;
}

void __initenviron(void) {
	struct Process *proc = (struct Process *) FindTask(NULL);
	/* The list head works as a node whose successor is the first variable.  */
	struct LocalVar *head = (struct LocalVar *) &proc->pr_LocalVars;
	size_t n = 0;

	for (struct LocalVar *v = next_var(head); v; v = next_var(v))
		n++;
	if (n == 0)
		return;

	char **env = malloc((n + 1) * sizeof *env);
	if (env == NULL)
		return;

	n = 0;
	for (struct LocalVar *v = next_var(head); v; v = next_var(v)) {
		size_t len = strlen(v->lv_Node.ln_Name);
		char *entry = malloc(len + v->lv_Len + 2);
		if (entry == NULL)
			break;
		memcpy(entry, v->lv_Node.ln_Name, len);
		entry[len] = '=';
		memcpy(entry + len + 1, v->lv_Value, v->lv_Len);
		entry[len + 1 + v->lv_Len] = '\0';
		env[n++] = entry;
	}
	env[n] = NULL;
	environ = env;
}

#ifndef __MORPHOS__
ADD2INIT(__initenviron, -2);
#endif
