/* Replaces libc/string/memmove.c: copies words at any address.  */

#include <string.h>
#include "../../string/local.h"
#include "wordcopy.h"

void *
__inhibit_loop_to_libcall
memmove (void *dst_void,
	const void *src_void,
	size_t length)
{
  const char *src = (const char *)src_void;
  char *dst = (char *)dst_void;

  if (src < dst && dst < src + length)
    return copy_down (dst, src, length);
  return copy_up (dst, src, length);
}
