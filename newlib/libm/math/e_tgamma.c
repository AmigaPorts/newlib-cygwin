
/* __ieee754_tgamma(x)
 * Gamma function. Returns gamma(x)
 *
 * Method:
 *   1. |x| < 23: gamma(x+1) = x*gamma(x) reduces x to z in [0.5,1.5], where
 *	1/gamma(z) is a polynomial in z-1.  The factorials are exact.
 *   2. x >= 23: Stirling's formula,
 *	gamma(x) = x**(x-0.5) * exp(-x) * w(1/x).
 *   3. x <= -23: the reflection formula,
 *	gamma(x) = -pi / (|x| * sin(pi*|x|) * gamma(|x|)).
 *
 * Special cases:
 *	tgamma(+-0) is +-inf
 *	tgamma(x) is NaN for a negative integer and for -inf
 */

#include "fdlibm.h"

#ifndef _DOUBLE_IS_32BITS

static const double
pi = 3.14159265358979311600e+00,
two1023 = 8.98846567431157953865e+307,

/* 1/gamma(1+t) for |t| <= 0.5, from the highest power down: error < 2**-55 */
g[] = {
  5.012871942505546e-09,
 -2.0089029426546426e-07,
  1.1334404156830634e-06,
 -1.2522789061953959e-06,
 -2.0134933638703093e-05,
  0.00012805062395872252,
 -0.00021524166605274466,
 -0.0011651676268270008,
  0.007218943246239921,
 -0.009621971526040088,
 -0.04219773455553454,
  0.16653861138224896,
 -0.0420026350340953,
 -0.6558780715202536,
  0.5772156649015329,
  1.0,
},

/* w(1/x) for 23 <= x <= 186: error < 2**-53 */
w[] = {
 -4.2784902888827406e-05,
  0.0019777705003128318,
 -0.0005755552319544193,
 -0.006721085315821931,
  0.008703570362088301,
  0.20888568955267545,
  2.5066282746310007,
};

static double
poly(double x, const double *c, int n)
{
	double r = *c;

	while(--n)
	    r = r*x + *++c;
	return r;
}

/* sin(pi*x) for x > 0 */
static double
sin_pi(double x)
{
	int n;

	x *= 0.5;
	x = 2.0*(x - floor(x));		/* x mod 2 */
	n = ((int) (4.0*x) + 1)/2;	/* the nearest multiple of 0.5 */
	x = (x - 0.5*n)*pi;
	x = (n & 1) ? __kernel_cos(x,0.0) : __kernel_sin(x,0.0,0);
	return (n & 2) ? -x : x;
}

double
__ieee754_tgamma(double x)
{
	volatile double ret;	/* rounds to double before returning */
	double num,den,r,y,z;
	__int32_t hx,ix;
	int n;

	GET_HIGH_WORD(hx,x);
	ix = hx&0x7fffffff;

	if(hx<0 && ix>=0x3ff00000 && floor(x)==x)
	    return (x-x)/(x-x);			/* negative integer, -inf */

	if(ix<0x40370000) {			/* |x| < 23 */
	    num = den = 1.0;
	    z = x;
	    n = (int) (x+64.5) - 65;		/* floor(x-0.5) */
	    for(; n>0; n--) {
		z -= 1.0;
		num *= z;
	    }
	    for(; n<0; n++) {
		den *= z;
		z += 1.0;
	    }
	    ret = num/(den*poly(z-1.0,g,sizeof g/sizeof *g));
	    return ret;
	}

	if(ix>=0x40670000) {			/* |x| >= 184 */
	    if(hx>=0) {
		ret = x*two1023;		/* overflow, +inf, NaN */
		return ret;
	    }
	    x -= 2.0*floor(0.5*x) + 186.0;	/* underflow, with the same sign */
	}

	z = fabs(x);
	r = __ieee754_exp(-z)*poly(1.0/z,w,sizeof w/sizeof *w);
	y = 0.5*z - 0.25;
	if(hx<0) {
	    r = -pi/(z*sin_pi(z)*r);
	    y = -y;
	}
	y = __ieee754_pow(z,y);			/* half the power: no overflow */
	ret = r*y*y;
	return ret;
}

#endif /* defined(_DOUBLE_IS_32BITS) */
