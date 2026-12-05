/* The environment and the process's local variables: setenv(), putenv()
   and unsetenv() write to them, and a command run with System() inherits
   them, and finds them in its environ, but not the aliases.  The command is
   this program, run again with an argument.  */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dos/var.h>
#include <proto/dos.h>

static int failures;

static void check(int ok, const char *what)
{
  if (!ok)
    {
      printf("FAIL: %s\n", what);
      failures++;
    }
}

/* Whether the local variable NAME holds WANT, or doesn't exist when WANT
   is null.  */
static int local_is(const char *name, const char *want)
{
  char buf[32];
  LONG n = GetVar((STRPTR) name, (STRPTR) buf, sizeof buf,
		  GVF_LOCAL_ONLY | LV_VAR);
  if (want == NULL)
    return n < 0;
  return n >= 0 && strcmp(buf, want) == 0;
}

/* Runs this program with ARG, and returns its return code.  */
static LONG run_self(const char *self, const char *arg)
{
  char cmd[256];
  snprintf(cmd, sizeof cmd, "PROGDIR:%s %s", FilePart((STRPTR) self), arg);
  return System((STRPTR) cmd, NULL);
}

int main(int argc, char **argv)
{
  if (argc > 1)
    {
      /* The command: its environ starts with the inherited variables.  */
      const char *set = getenv("ENVTEST_SET");
      const char *local = getenv("ENVTEST_LOCAL");
      int found = 0;
      for (char **p = environ; *p; p++)
	if (strcmp(*p, "ENVTEST_LOCAL=three") == 0)
	  found = 1;
      return set && strcmp(set, "one") == 0
	     && local && strcmp(local, "three") == 0 && found
	     && getenv("ENVTEST_ALIAS") == NULL ? 0 : 5;
    }

  check(setenv("ENVTEST_SET", "one", 1) == 0, "setenv()");
  check(local_is("ENVTEST_SET", "one"), "setenv() sets the local variable");
  check(setenv("ENVTEST_SET", "two", 0) == 0
	&& local_is("ENVTEST_SET", "one")
	&& strcmp(getenv("ENVTEST_SET"), "one") == 0,
	"setenv() without overwrite keeps the value");

  check(setenv("", "x", 1) == -1 && errno == EINVAL,
	"setenv() of an empty name fails with EINVAL");

  check(SetVar((STRPTR) "ENVTEST_LOCAL", (STRPTR) "three", -1,
	       GVF_LOCAL_ONLY | LV_VAR) != 0, "SetVar()");
  /* volamos has no aliases: there, this fails, and the command can't find
     one either.  */
  SetVar((STRPTR) "ENVTEST_ALIAS", (STRPTR) "echo", -1,
	 GVF_LOCAL_ONLY | LV_ALIAS);
  check(run_self(argv[0], "child") == 0,
	"a System() command finds the variables in its environment");

  check(unsetenv("ENVTEST_SET") == 0 && getenv("ENVTEST_SET") == NULL,
	"unsetenv()");
  check(local_is("ENVTEST_SET", NULL),
	"unsetenv() deletes the local variable");

  check(putenv("ENVTEST_PUT=four") == 0 && local_is("ENVTEST_PUT", "four"),
	"putenv() sets the local variable");
  check(putenv("ENVTEST_PUT=five") == 0 && local_is("ENVTEST_PUT", "five")
	&& strcmp(getenv("ENVTEST_PUT"), "five") == 0,
	"putenv() overwrites the value");

  /* As in libnix: environ tells the names apart, the local variable has
     the last one set.  */
  check(setenv("ENVTEST_Case", "lower", 1) == 0
	&& setenv("ENVTEST_CASE", "upper", 1) == 0
	&& strcmp(getenv("ENVTEST_Case"), "lower") == 0
	&& strcmp(getenv("ENVTEST_CASE"), "upper") == 0
	&& local_is("envtest_case", "upper"),
	"names that differ in case share a local variable");

  unsetenv("ENVTEST_PUT");
  unsetenv("ENVTEST_Case");
  unsetenv("ENVTEST_CASE");
  DeleteVar((STRPTR) "ENVTEST_LOCAL", GVF_LOCAL_ONLY | LV_VAR);
  DeleteVar((STRPTR) "ENVTEST_ALIAS", GVF_LOCAL_ONLY | LV_ALIAS);

  printf("%d failures\n", failures);
  return failures;
}
