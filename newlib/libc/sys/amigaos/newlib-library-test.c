/* Run through the shared vectors.  The comparison calls a second
   vector and changes a global through the executable's own a4.  */
#define _GNU_SOURCE
#include <errno.h>
#include <fnmatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int comparisons;

static int
compare (const void *a, const void *b)
{
  comparisons++;
  return strcmp (*(const char *const *) a, *(const char *const *) b);
}

int
main (void)
{
  const char *names[] = { "Charlie", "Alpha", "Bravo" };
  const char *key = "Bravo";
  char buf[64];
  wchar_t wide[4];

  errno = EDOM;
  qsort (names, 3, sizeof *names, compare);
  if (!comparisons || strcmp (names[0], "Alpha") || strcmp (names[2], "Charlie"))
    return 1;
  if (bsearch (&key, names, 3, sizeof *names, compare) != &names[1])
    return 2;
  if (fnmatch ("[AB]*o", names[1], 0) || !fnmatch ("[AB]*o", names[0], 0))
    return 3;
  if (errno != EDOM)
    return 4;
  if (snprintf (buf, sizeof buf, "Hello, %s!", names[0]) != 13
      || strstr (buf, "Alpha") != buf + 7
      || memmem (buf, 13, "lo,", 3) != buf + 3)
    return 5;
  if (wcscmp (L"Alpha", L"Bravo") >= 0
      || wmemset (wide, L'A', 4) != wide || wide[3] != L'A')
    return 6;
  puts (buf);
  return 0;
}
