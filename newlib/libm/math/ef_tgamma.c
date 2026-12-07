/* ef_tgamma.c -- float version of e_tgamma.c.
 */

/* __ieee754_tgammaf(x)
 * Float version of the Gamma function. Returns gamma(x)
 *
 * Method: as __ieee754_tgamma for |x| < 23, with the product in double.
 */

#include "fdlibm.h"

static const float two127 = 1.7014118346e+38;

/* 1/gamma(1+t) for |t| <= 0.5, from the highest power down: error < 2**-26 */
static const double g[] = {
 -0.0011013677517448977,
  0.007107919348621729,
 -0.009631929144338228,
 -0.04218022398858772,
  0.16653910904054833,
 -0.042003513788776176,
 -0.6558780754078866,
  0.577215671771469,
  1.0,
};

float
__ieee754_tgammaf(float x)
{
	volatile float ret;	/* rounds to float before returning */
	double num,den,r,z;
	__int32_t hx,ix;
	int n;

	GET_FLOAT_WORD(hx,x);
	ix = hx&0x7fffffff;

	if(hx<0 && ix>=0x3f800000 && floorf(x)==x)
	    return (x-x)/(x-x);			/* negative integer, -inf */

	if(hx>=0x42140000 || ix>0x7f800000) {	/* x >= 37 or NaN */
	    ret = x*two127;			/* overflow, +inf, NaN */
	    return ret;
	}

	z = x;
	if(ix>=0x42300000)			/* x <= -44 */
	    z -= 2.0*floor(0.5*z) + 46.0;	/* underflow, with the same sign */

	num = den = 1.0;
	n = (int) (z+64.5) - 65;		/* floor(z-0.5) */
	for(; n>0; n--) {
	    z -= 1.0;
	    num *= z;
	}
	for(; n<0; n++) {
	    den *= z;
	    z += 1.0;
	}

	z -= 1.0;
	r = g[0];
	for(n=1; n<(int) (sizeof g/sizeof *g); n++)
	    r = r*z + g[n];
	ret = num/(den*r);
	return ret;
}
