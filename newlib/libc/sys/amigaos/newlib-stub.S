/* Like ixemul, tail-call the vector using the C ABI.  Preserve a4 for
   resident programs and for callbacks into the executable.  */
#ifdef STUB
	.text
	.set offset,-30
	.macro vector name
	.ifc \name,STUB
	.globl _\name
_\name:
#if __PIC__ == 4
	move.l _NewlibBase:L(a4),a0
#elif defined(__PIC__)
	move.l _NewlibBase:W(a4),a0
#else
	move.l _NewlibBase,a0
#endif
	jmp offset(a0)
	.endif
	.set offset,offset-6
	.endm
#define VECTOR(name) vector name
#include "newlib.def"
#else
	/* The normal newlib startup opens and closes this library along
	   with dos.library.  No extra startup code or writable jumps.  */
	.text
name:	.asciz "newlib.library"
	.section .dlist___LIB_LIST__,"aw"
	.globl _NewlibBase
_NewlibBase:
	.long -1,name
#endif
