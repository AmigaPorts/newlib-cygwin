/* The environment starts as a copy of the process's local variables, without
   the aliases, and setenv(), putenv() and unsetenv() leave the variables
   themselves alone.  The checks are in a command that this program runs with
   System(), itself with an argument, which inherits a variable.  */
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

/* Whether the variable NAME of the environment holds WANT, or doesn't exist
   when WANT is null.  */
static int env_is(const char *name, const char *want)
{
  const char *value = getenv(name);

  return want && value ? strcmp(value, want) == 0 : want == value;
}

/* The same for a local variable.  */
static int local_is(const char *name, const char *want)
{
  char buf[32];
  LONG n = GetVar((STRPTR) name, (STRPTR) buf, sizeof buf,
		  GVF_LOCAL_ONLY | LV_VAR);

  return want ? n >= 0 && strcmp(buf, want) == 0 : n < 0;
}

static void child(void)
{
  int found = 0;

  check(env_is("ENVTEST_LOCAL", "one"), "getenv() of a local variable");
  for (char **p = environ; *p; p++)
    if (strcmp(*p, "ENVTEST_LOCAL=one") == 0)
      found = 1;
  check(found, "a local variable in environ");
  check(env_is("ENVTEST_ALIAS", NULL), "an alias isn't in the environment");
  check(env_is("envtest_local", NULL), "names are case sensitive");

  check(setenv("ENVTEST_LOCAL", "two", 0) == 0
	&& env_is("ENVTEST_LOCAL", "one"), "setenv() without overwrite");
  check(setenv("ENVTEST_LOCAL", "a longer value", 1) == 0
	&& env_is("ENVTEST_LOCAL", "a longer value"), "setenv()");
  check(local_is("ENVTEST_LOCAL", "one"),
	"setenv() leaves the local variable alone");
  check(setenv("envtest_local", "three", 1) == 0
	&& env_is("envtest_local", "three")
	&& env_is("ENVTEST_LOCAL", "a longer value")
	&& local_is("ENVTEST_LOCAL", "one"),
	"setenv() of a name that differs in case");

  check(setenv("", "x", 1) == -1 && errno == EINVAL,
	"setenv() of an empty name");

  check(putenv("ENVTEST_PUT=four") == 0 && env_is("ENVTEST_PUT", "four"),
	"putenv()");
  check(local_is("ENVTEST_PUT", NULL), "putenv() makes no local variable");

  check(unsetenv("ENVTEST_LOCAL") == 0 && env_is("ENVTEST_LOCAL", NULL)
	&& env_is("envtest_local", "three"), "unsetenv()");
  check(local_is("ENVTEST_LOCAL", "one"),
	"unsetenv() leaves the local variable alone");
}

int main(int argc, char **argv)
{
  char cmd[256];

  if (argc > 1)
    {
      child();
      printf("%d failures\n", failures);
      return failures;
    }

  check(SetVar((STRPTR) "ENVTEST_LOCAL", (STRPTR) "one", -1,
	       GVF_LOCAL_ONLY | LV_VAR) != 0, "SetVar()");
  /* volamos has no aliases: there, this fails, and the command can't find
     one either.  */
  SetVar((STRPTR) "ENVTEST_ALIAS", (STRPTR) "echo", -1,
	 GVF_LOCAL_ONLY | LV_ALIAS);
  /* The full name: a command's PROGDIR: is its own.  */
  check(NameFromLock(GetProgramDir(), (STRPTR) cmd, sizeof cmd)
	&& AddPart((STRPTR) cmd, FilePart((STRPTR) argv[0]), sizeof cmd)
	&& strlcat(cmd, " child", sizeof cmd) < sizeof cmd
	&& System((STRPTR) cmd, NULL) == 0, "the command's checks");
  DeleteVar((STRPTR) "ENVTEST_LOCAL", GVF_LOCAL_ONLY | LV_VAR);
  DeleteVar((STRPTR) "ENVTEST_ALIAS", GVF_LOCAL_ONLY | LV_ALIAS);
  return failures;
}
