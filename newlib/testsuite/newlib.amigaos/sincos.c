/* sincos() and sincosf() give the bits of sin() and cos(), which gcc relies on
   when it turns the two calls into one.  The functions are called through
   volatile pointers, so that gcc doesn't.  Prints what fails; the exit code
   is the number of failures.  */

#define _GNU_SOURCE
#include <math.h>
#include <stdio.h>
#include <string.h>

static double (*volatile dsin)(double) = sin;
static double (*volatile dcos)(double) = cos;
static float (*volatile fsin_)(float) = sinf;
static float (*volatile fcos_)(float) = cosf;
static void (*volatile dsincos)(double, double *, double *) = sincos;
static void (*volatile fsincos_)(float, float *, float *) = sincosf;

static int failures;

static void check_double(double x)
{
  double s, c, s2, c2;

  dsincos(x, &s, &c);
  s2 = dsin(x);
  c2 = dcos(x);
  if (memcmp(&s, &s2, sizeof s) || memcmp(&c, &c2, sizeof c))
    {
      printf("FAIL: sincos(%a): %a %a; sin and cos: %a %a\n", x, s, c, s2, c2);
      failures++;
    }
}

static void check_float(float x)
{
  float s, c, s2, c2;

  fsincos_(x, &s, &c);
  s2 = fsin_(x);
  c2 = fcos_(x);
  if (memcmp(&s, &s2, sizeof s) || memcmp(&c, &c2, sizeof c))
    {
      printf("FAIL: sincosf(%a): %a %a; sinf and cosf: %a %a\n", x, s, c, s2, c2);
      failures++;
    }
}

int main(void)
{
  static const double special[] = {
    0.0, 1e-310, 1e-40, 1e-8, 0.5, 0.78539816339744828, 0.7853982, 1.0,
    1.5707963267948966, 3.141592653589793, 1e6, 1e22, 1e300, 3.4e38,
    1.7976931348623157e308, INFINITY, NAN,
  };
  unsigned long seed = 12345;
  unsigned i;

  for (i = 0; i < sizeof special / sizeof special[0]; i++)
    {
      check_double(special[i]);
      check_double(-special[i]);
      check_float((float) special[i]);
      check_float((float) -special[i]);
    }
  /* all four quadrants after the reduction: few, as the 68000 is slow */
  for (i = 0; i < 24; i++)
    {
      double x;

      seed = seed * 1103515245UL + 12345;
      x = ((double) (seed >> 8) / 16777216.0 - 0.5) * (i < 16 ? 20.0 : 2e5);
      check_double(x);
      check_float((float) x);
    }
  return failures;
}
