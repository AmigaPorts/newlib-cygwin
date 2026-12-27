#include <time.h>

/* Global timezone variables.  */

/* Default timezone to GMT */
#if defined (__MORPHOS__) || defined (__WARPOS__)
/* Both PowerPC ports declare these variables directly.  Only the classic
   AmigaOS headers use an extra indirection through a library base.  */
char *_tzname[2] = {"GMT", "GMT"};
int _daylight = 0;
long _timezone = 0;
#else
char *__tzname__data[2] = {"GMT", "GMT"};
int  __daylight__data = 0;
long __timezone__data = 0;

char **__tzname = __tzname__data;
int  * __daylight = &__daylight__data;
long * __timezone = &__timezone__data;
#endif
