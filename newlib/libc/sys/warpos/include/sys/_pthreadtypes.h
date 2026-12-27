#ifndef _SYS__PTHREADTYPES_H_
#define _SYS__PTHREADTYPES_H_

/* The SDK pthread.h defines semaphore-based locks incompatible with the
   generic Newlib pthread types.  Only these two names are needed before
   including pthread.h, for the declarations in sys/signal.h.  */
typedef unsigned int pthread_t;
typedef struct pthread_attr pthread_attr_t;

#endif
