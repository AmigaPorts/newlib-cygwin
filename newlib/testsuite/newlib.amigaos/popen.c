/* system(), popen() and pclose(), from libnix.  It runs itself as the command,
   with an argument that tells it what to do:
     --exit N     return N
     --emit N     print N numbered lines, return 7
     --count      count the lines on stdin, return the count
     --wait       sleep a second, return 0  */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dos/dostags.h>
#include <proto/dos.h>

static int failures;

/* The full name of this program.  */
static char self[256];

static void check(int ok, const char *what)
{
  if (!ok)
    {
      printf("FAIL: %s\n", what);
      failures++;
    }
}

/* The command line that runs this program with ARGS.  */
static const char *command(const char *args)
{
  static char cmd[300];

  /* volamos 0.25 and older can't run a quoted command.  */
  snprintf(cmd, sizeof cmd, strchr(self, ' ') ? "\"%s\" %s" : "%s %s",
	   self, args);
  return cmd;
}

/* How many lines are left to read from F.  */
static int count(FILE *f)
{
  char line[64];
  int n = 0;

  while (fgets(line, sizeof line, f))
    n++;
  return n;
}

/* Another task, which starts a command.  */
static FILE *volatile opened;

#ifdef __baserel__
__saveds
#endif
static void opener(void)
{
  opened = popen(command("--wait"), "r");
}

static void test_popen(void)
{
  char line[64], want[24];
  FILE *a, *b;
  int n;

  check(popen("echo", "rw") == NULL && errno == EINVAL,
	"popen() rejects mode \"rw\"");
  check(pclose(stdin) == -1 && errno == ECHILD,
	"pclose() rejects a FILE popen() did not open");

  a = popen(command("--emit 3"), "r");
  check(a != NULL, "popen() to read");
  if (a == NULL)
    return;
  for (n = 0; fgets(line, sizeof line, a); n++)
    {
      snprintf(want, sizeof want, "line %d\n", n);
      if (strcmp(line, want))
	break;
    }
  check(n == 3, "read 3 lines");
  check(pclose(a) == 7, "pclose() returns the command's return code");

  a = popen(command("--count"), "w");
  check(a != NULL, "popen() to write");
  if (a)
    {
      for (n = 0; n < 5; n++)
	fprintf(a, "x%d\n", n);
      check(pclose(a) == 5, "the command read 5 lines");
    }

  /* Stop reading early: pclose() must not hang on a writer.  */
  a = popen(command("--emit 20000"), "r");
  check(a && fgets(line, sizeof line, a), "read the first line of many");
  if (a)
    pclose(a);

  a = popen(command("--emit 1"), "r");
  b = popen(command("--emit 2"), "r");
  check(a && b, "two at once");
  if (a && b)
    {
      n = count(b);
      check(pclose(b) == 7 && n == 2, "the second one first");
      n = count(a);
      check(pclose(a) == 7 && n == 1, "then the first");
    }

  /* popen() in another task, and pclose() here after that has ended.  */
  if (CreateNewProcTags(NP_Entry, (ULONG) opener, NP_StackSize, 16384,
			TAG_END))
    {
      for (n = 0; n < 50 && !opened; n++)
	Delay(5);
      check(opened != NULL, "popen() in another task");
      Delay(10);
      check(opened && pclose(opened) == 0, "pclose() of another task's");
    }
}

int main(int argc, char **argv)
{
  int i, n;

  if (argc > 1)
    {
      n = argc > 2 ? atoi(argv[2]) : 0;
      if (!strcmp(argv[1], "--exit"))
	return n;
      if (!strcmp(argv[1], "--count"))
	return count(stdin);
      if (!strcmp(argv[1], "--wait"))
	sleep(1);
      if (!strcmp(argv[1], "--emit"))
	{
	  for (i = 0; i < n; i++)
	    printf("line %d\n", i);
	  return 7;
	}
      return 0;
    }

  /* The full name: a command's PROGDIR: is its own.  */
  check(NameFromLock(GetProgramDir(), (STRPTR) self, sizeof self)
	&& AddPart((STRPTR) self, FilePart((STRPTR) argv[0]), sizeof self),
	"the name of the program");

  check(system(NULL) != 0, "system() of NULL");
  check(system(command("--exit 0")) == 0, "system()");
  check(system(command("--exit 9")) == 9, "system() of a command that fails");
  test_popen();

  /* Leave one running: our exit has to wait for it.  */
  check(popen(command("--wait"), "r") != NULL, "popen() left open at exit");
  printf("%d failures\n", failures);
  return failures;
}
