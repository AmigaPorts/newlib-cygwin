/* sincosl() gives the bits of sinl() and cosl(), which gcc relies on when it
   turns the two calls into one.  The functions are called through volatile
   pointers, so that gcc doesn't.  Prints what fails; the exit code is the
   number of failures.  */

#define _GNU_SOURCE
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static long double (*volatile lsin)(long double) = sinl;
static long double (*volatile lcos)(long double) = cosl;
static void (*volatile lsincos)(long double, long double *, long double *) = sincosl;

static int failures;

/* The sign and exponent, and the mantissa, without the padding word between.  */
static int same(long double a, long double b)
{
  return memcmp(&a, &b, 2) == 0 && memcmp((char *) &a + 4, (char *) &b + 4, 8) == 0;
}

static void check(long double x)
{
  long double s, c, s2, c2;

  lsincos(x, &s, &c);
  s2 = lsin(x);
  c2 = lcos(x);
  if (!same(s, s2) || !same(c, c2))
    {
      printf("FAIL: sincosl(%La): %La %La; sinl and cosl: %La %La\n", x, s, c, s2, c2);
      failures++;
    }
}

int main(void)
{
  static const long double special[] = {
    0.0L, 1e-4950L, 1e-310L, 1e-8L, 0.5L, 0.785398163397448279L, 0.785398163397448295L,
    1.0L, 1.5707963267948966L, 3.141592653589793L,
    1e6L, 1e22L, 1e300L, 1e4000L, LDBL_MAX, INFINITY, NAN,
  };
  /* sinl() reduces the argument from the double nearest pi/4, cosl() from pi/4 in
     long double, which is above it.  */
  long double pio4 = 0.78539816339744830962L;
  unsigned long seed = 12345;
  unsigned i;

  for (i = 0; i < sizeof special / sizeof special[0]; i++)
    {
      check(special[i]);
      check(-special[i]);
    }
  for (i = 0; i < 4; i++)
    {
      check(pio4 - i * LDBL_EPSILON / 4);
      check(pio4 + i * LDBL_EPSILON / 4);
    }
  /* all four quadrants after the reduction: few, as the 68000 is slow */
  for (i = 0; i < 24; i++)
    {
      long double x;

      seed = seed * 1103515245UL + 12345;
      x = ((long double) (seed >> 8) / 16777216.0L - 0.5L) * (i < 16 ? 20.0L : 1e30L);
      check(x);
    }
  return failures;
}
