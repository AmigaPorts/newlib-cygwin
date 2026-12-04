/* Copyright (C) 2002 by  Red Hat, Incorporated. All rights reserved.
 *
 * Permission to use, copy, modify, and distribute this software
 * is freely granted, provided that this notice is preserved.
 */

#include "fdlibm.h"

#ifdef __STDC__
	float fmaxf(float x, float y)
#else
	float fmaxf(x,y)
	float x;
	float y;
#endif
{
  if (QUIET_GREATER(x, y))
    return x;
  if (QUIET_GREATER(y, x))
    return y;
  /* Equal or unordered.  */
  if (__fpclassifyf(y) == FP_NAN)
    return x;
  if (__fpclassifyf(x) == FP_NAN)
    return y;
  /* +0 is larger than -0, as in other C libraries.  */
  return signbit (x) ? y : x;
}

#ifdef _DOUBLE_IS_32BITS

#ifdef __STDC__
	double fmax(double x, double y)
#else
	double fmax(x,y)
	double x;
	double y;
#endif
{
  return (double) fmaxf((float) x, (float) y);
}

#endif /* defined(_DOUBLE_IS_32BITS) */
