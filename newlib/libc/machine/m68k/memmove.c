/* memmove.c -- memmove for the m68k, with an unrolled copy loop
 *
 * Derived from libnix's bcopy, sources/nix/misc/bcopy.c, which is in the
 * public domain:
 *
 *   libnix is public domain.  As far as the law allows, this software comes
 *   as is, without any warranty or condition, and no contributor will be
 *   liable to anyone for any damages related to this software or this
 *   license, under any kind of legal claim.
 *
 * Adapted for newlib: the memmove argument order, the destination as the
 * return value, and the longword runs unrolled eight times.  The copy runs
 * backwards when the destination lies above the source, which is what an
 * overlapping move needs, and forwards otherwise.
 *
 * The byte and word prefix aligns the destination, so the longword runs
 * never fault on a 68000.  A 68020 and later can write unaligned, and skips
 * that parity test.
 */

#include <string.h>

#define NNN 16

/* One move with the address registers updated in place.  "+a" makes both
   pointers read-write operands in address registers, which the (An)+ and
   -(An) modes need; the move sets the condition codes and touches memory
   the compiler cannot see through the operands.  */
#define COPY_UP(sz) \
  asm volatile ("move." sz " (%1)+,(%0)+" : "+a" (to), "+a" (from) \
		: : "cc", "memory")
#define COPY_DOWN(sz) \
  asm volatile ("move." sz " -(%1),-(%0)" : "+a" (to), "+a" (from) \
		: : "cc", "memory")

#if !defined (__mc68020__) && !defined (__mc68030__) && !defined (__mc68040__) \
    && !defined (__mc68060__) && !defined (__mc68080__)
# define ALIGNED_ONLY 1
#else
# define ALIGNED_ONLY 0
#endif

void *
memmove (void *dst, const void *src, size_t n)
{
  size_t m;
  /* Pinning the pointers to a1 and a0 is not needed for correctness, the
     "+a" operands are, but it keeps GCC from copying them between data and
     address registers around the copy loops.  */
  register char const *from asm ("a1") = (char const *) src;
  register char *to asm ("a0") = (char *) dst;

  if (!n)
    return dst;

  /* The buffers need not be parts of one object, so compare the addresses
     as integers: a relational test of unrelated pointers is undefined.  */
  if ((unsigned long) to < (unsigned long) from)
    {
      if (n > NNN)
	{
#if ALIGNED_ONLY
	  if ((((char) (long) from) ^ ((char) (long) to)) % 2 == 0)
	    {
#endif
	      if (((long) to) & 1)
		{
		  COPY_UP ("b");
		  n--;
		}
	      if (((long) to) & 2)
		{
		  COPY_UP ("w");
		  n -= 2;
		}
	      for (m = n / (8 * sizeof (long)); m; --m)
		{
		  COPY_UP ("l");
		  COPY_UP ("l");
		  COPY_UP ("l");
		  COPY_UP ("l");
		  COPY_UP ("l");
		  COPY_UP ("l");
		  COPY_UP ("l");
		  COPY_UP ("l");
		}
	      n &= 8 * sizeof (long) - 1;
	      for (m = n / sizeof (long); m; --m)
		COPY_UP ("l");
	      n &= sizeof (long) - 1;
	      if (!n)
		return dst;
#if ALIGNED_ONLY
	    }
#endif
	}
      while (n--)
	COPY_UP ("b");
    }
  else
    {
      from += n;
      to += n;
#if ALIGNED_ONLY
      if ((((char) (long) from) ^ ((char) (long) to)) % 2 == 0)
	{
#endif
	  if (n > NNN)
	    {
	      if (((long) to) & 1)
		{
		  COPY_DOWN ("b");
		  n--;
		}
	      if (((long) to) & 2)
		{
		  COPY_DOWN ("w");
		  n -= 2;
		}
	      for (m = n / (8 * sizeof (long)); m; --m)
		{
		  COPY_DOWN ("l");
		  COPY_DOWN ("l");
		  COPY_DOWN ("l");
		  COPY_DOWN ("l");
		  COPY_DOWN ("l");
		  COPY_DOWN ("l");
		  COPY_DOWN ("l");
		  COPY_DOWN ("l");
		}
	      n &= 8 * sizeof (long) - 1;
	      for (m = n / sizeof (long); m; --m)
		COPY_DOWN ("l");
	      n &= sizeof (long) - 1;
	      if (!n)
		return dst;
	    }
#if ALIGNED_ONLY
	}
#endif
      while (n--)
	COPY_DOWN ("b");
    }
  return dst;
}
