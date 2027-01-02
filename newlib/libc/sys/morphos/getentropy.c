/* MorphOS random.library V2 supplies RandomBytes.  Open it on demand
   so programs which do not need it have no startup dependency.  */
#include <errno.h>
#include <unistd.h>
#include <proto/exec.h>
#include <proto/random.h>

int
getentropy (void *buf, size_t len)
{
  if (len > 256)
    {
      errno = EIO;
      return -1;
    }
  if (len == 0)
    return 0;

  struct Library *RandomBase = OpenLibrary ("random.library", 2);
  if (!RandomBase)
    {
      errno = ENOSYS;
      return -1;
    }
  RandomBytes (buf, len);
  CloseLibrary (RandomBase);
  return 0;
}
