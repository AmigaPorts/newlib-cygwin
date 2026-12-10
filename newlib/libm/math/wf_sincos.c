/* sincosf -- the argument reduction and the kernels of sinf and cosf,
   shared.  The results are the same as those of the two separate calls.  */
#include "fdlibm.h"
#if __OBSOLETE_MATH

#ifdef __STDC__
	void sincosf(float x, float *sinx, float *cosx)
#else
	void sincosf(x, sinx, cosx)
	float x;
        float *sinx;
        float *cosx;
#endif
{
	float y[2],s,c;
	__int32_t n,ix;

	GET_FLOAT_WORD(ix,x);

    /* |x| ~< pi/4 */
	ix &= 0x7fffffff;
	if(ix <= 0x3f490fd8) {
	    *sinx = __kernel_sinf(x,0.0f,0);
	    *cosx = __kernel_cosf(x,0.0f);
	    return;
	}

    /* sin and cos of Inf or NaN are NaN */
	if (!FLT_UWORD_IS_FINITE(ix)) {
	    *sinx = *cosx = x-x;
	    return;
	}

    /* argument reduction needed */
	n = __ieee754_rem_pio2f(x,y);
	s = __kernel_sinf(y[0],y[1],1);
	c = __kernel_cosf(y[0],y[1]);
	switch(n&3) {
	    case 0: *sinx =  s; *cosx =  c; break;
	    case 1: *sinx =  c; *cosx = -s; break;
	    case 2: *sinx = -s; *cosx = -c; break;
	    default:
		    *sinx = -c; *cosx =  s; break;
	}
}

#ifdef _DOUBLE_IS_32BITS

#ifdef __STDC__
	void sincos(double x, double *sinx, double *cosx)
#else
	void sincos(x, sinx, cosx)
	double x;
        double sinx;
        double cosx;
#endif
{
  *sinx = sinf((float) x);
  *cosx = cosf((float) x);
}
#endif /* defined(_DOUBLE_IS_32BITS) */
#endif /* __OBSOLETE_MATH */
