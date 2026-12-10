/*-
 * SPDX-License-Identifier: BSD-2-Clause-FreeBSD
 *
 * Copyright (c) 2007 Steven G. Kargl
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice unmodified, this list of conditions, and the following
 *    disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * sincosl: s_sinl.c and s_cosl.c with one argument reduction.  The results
 * are the same as those of sinl() and cosl().
 */

#include <float.h>
#ifdef __i386__
#include <ieeefp.h>
#endif

#include "fpmath.h"
#include "math.h"
#include "math_private.h"
#if LDBL_MANT_DIG == 64
#include "../ld80/e_rem_pio2l.h"
static const union IEEEl2bits
pio4u = LD80C(0xc90fdaa22168c235, -00001,  7.85398163397448309628e-01L);
#define	pio4	(pio4u.e)
#elif LDBL_MANT_DIG == 113
#include "../ld128/e_rem_pio2l.h"
long double pio4 =  7.85398163397448309615660845819875721e-1L;
#else
#error "Unsupported long double format"
#endif

void
sincosl(long double x, long double *sn, long double *cs)
{
	union IEEEl2bits z;
	int e0, s;
	long double y[2];
	long double hi, lo, sh, ch, c;

	z.e = x;
	s = z.bits.sign;
	z.bits.sign = 0;

	/* If x = +-0 or x is a subnormal number, then sin(x) = x and cos(x) = 1 */
	if (z.bits.exp == 0) {
		*sn = x;
		*cs = 1.0;
		return;
	}

	/* If x = NaN or Inf, then sin(x) and cos(x) are NaN. */
	if (z.bits.exp == 32767) {
		*sn = *cs = (x - x) / (x - x);
		return;
	}

	ENTERV();

	/*
	 * Optimize the case where x is already within range: up to pio4 for
	 * cosl(), and up to M_PI_4, the double below it, for sinl().
	 */
	if (z.e < pio4) {
		*cs = __kernel_cosl(z.e, 0);
		if (z.e < M_PI_4) {
			hi = __kernel_sinl(z.e, 0, 0);
			*sn = s ? -hi : hi;
			RETURNV();
		}
	}

	e0 = __ieee754_rem_pio2l(x, y);
	hi = y[0];
	lo = y[1];
	sh = __kernel_sinl(hi, lo, 1);
	ch = __kernel_cosl(hi, lo);

	switch (e0 & 3) {
	case 0:
	    *sn = sh;
	    c = ch;
	    break;
	case 1:
	    *sn = ch;
	    c = - sh;
	    break;
	case 2:
	    *sn = - sh;
	    c = - ch;
	    break;
	default:
	    *sn = - ch;
	    c = sh;
	    break;
	}
	if (z.e >= pio4)
		*cs = c;

	RETURNV();
}
