/* Replaces libc/string/memcpy.c: copies words at any address.  */

#include <string.h>
#include "../../string/local.h"
#include "wordcopy.h"

void *
__inhibit_loop_to_libcall
memcpy (void *__restrict dst0,
	const void *__restrict src0,
	size_t len0)
{
  return copy_up (dst0, src0, len0);
}
