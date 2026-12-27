/* A single Exec library base, shared by every caller.  These are ordinary
   C entry points.  The jump stubs preserve the stack arguments and a4.  */
#include <exec/libraries.h>
#include <stabs.h>

const UWORD LibVersion = 1;
const UWORD LibRevision = 0;
const char LibName[] = "newlib.library";
const char LibIdString[] = "newlib.library 1.0\r\n";

LONG
__UserLibInit (struct Library *base, APTR data __asm ("a4"))
{
  (void) base;
  (void) data;
  return 0;
}

VOID
__UserLibCleanup (APTR data __asm ("a4"))
{
  (void) data;
}

#define VECTOR(name) ADD2LIST(name, __FuncTable__, 22)
#include "newlib.def"
ADDTABL_END()
