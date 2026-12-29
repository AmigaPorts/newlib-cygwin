/* A WarpOS drawer name needs a separator unless one is already present.  */
#include "check.h"
#include <string.h>

#ifdef __WARPOS__
static void
check_name (const char *dir, const char *expected)
{
  char *name = tempnam (dir, "abc");
  CHECK (name != NULL);
  CHECK (strncmp (name, expected, strlen (expected)) == 0);
  free (name);
}
#endif

int
main (void)
{
#ifdef __WARPOS__
  check_name ("T:drawer", "T:drawer/abc");
  check_name ("T:drawer/", "T:drawer/abc");
  check_name ("T:", "T:abc");
  check_name ("", "abc");
  check_name ("drawer", "drawer/abc");
#endif
  return 0;
}
