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
  register char const *from asm ("a1") = (char const *) src;
  register char *to asm ("a0") = (char *) dst;

  if (!n)
    return dst;

  if (to < from)
    {
      if (n > NNN)
	{
#if ALIGNED_ONLY
	  if ((((char) (long) from) ^ ((char) (long) to)) % 2 == 0)
	    {
#endif
	      if (((long) to) & 1)
		{
		  asm volatile ("move.b (%1)+,(%0)+" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  n--;
		}
	      if (((long) to) & 2)
		{
		  asm volatile ("move.w (%1)+,(%0)+" : "+rm" (to), "+rm" (from) : "r" (to), "r" (from));
		  n -= 2;
		}
	      for (m = n / (8 * sizeof (long)); m; --m)
		{
		  asm volatile ("move.l (%1)+,(%0)+" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l (%1)+,(%0)+" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l (%1)+,(%0)+" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l (%1)+,(%0)+" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l (%1)+,(%0)+" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l (%1)+,(%0)+" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l (%1)+,(%0)+" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l (%1)+,(%0)+" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		}
	      n &= 8 * sizeof (long) - 1;
	      for (m = n / sizeof (long); m; --m)
		asm volatile ("move.l (%1)+,(%0)+" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
	      n &= sizeof (long) - 1;
	      if (!n)
		return dst;
#if ALIGNED_ONLY
	    }
#endif
	}
      while (n--)
	asm volatile ("move.b (%1)+,(%0)+" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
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
		  asm volatile ("move.b -(%1),-(%0)" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  n--;
		}
	      if (((long) to) & 2)
		{
		  asm volatile ("move.w -(%1),-(%0)" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  n -= 2;
		}
	      for (m = n / (8 * sizeof (long)); m; --m)
		{
		  asm volatile ("move.l -(%1),-(%0)" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l -(%1),-(%0)" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l -(%1),-(%0)" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l -(%1),-(%0)" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l -(%1),-(%0)" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l -(%1),-(%0)" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l -(%1),-(%0)" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		  asm volatile ("move.l -(%1),-(%0)" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
		}
	      n &= 8 * sizeof (long) - 1;
	      for (m = n / sizeof (long); m; --m)
		asm volatile ("move.l -(%1),-(%0)" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
	      n &= sizeof (long) - 1;
	      if (!n)
		return dst;
	    }
#if ALIGNED_ONLY
	}
#endif
      while (n--)
	asm volatile ("move.b -(%1),-(%0)" : "=r" (to), "=r" (from) : "r" (to), "r" (from));
    }
  return dst;
}