/* MorphOS retargetable locks.  Exec semaphores are recursive.  */
#include <sys/lock.h>

#ifdef _RETARGETABLE_LOCKING
#include <stdlib.h>
#include <exec/semaphores.h>
#include <proto/exec.h>

struct __lock
{
  struct SignalSemaphore sem;
};

struct __lock __lock___sfp_recursive_mutex;
struct __lock __lock___atexit_recursive_mutex;
struct __lock __lock___at_quick_exit_mutex;
struct __lock __lock___malloc_recursive_mutex;
struct __lock __lock___env_recursive_mutex;
struct __lock __lock___tz_mutex;
struct __lock __lock___dd_hash_mutex;
struct __lock __lock___arc4random_mutex;
struct __lock __lock___morphos_fd_lock;
static struct __lock fallback;

void
__morphos_locks_init (void)
{
  InitSemaphore (&__lock___sfp_recursive_mutex.sem);
  InitSemaphore (&__lock___atexit_recursive_mutex.sem);
  InitSemaphore (&__lock___at_quick_exit_mutex.sem);
  InitSemaphore (&__lock___malloc_recursive_mutex.sem);
  InitSemaphore (&__lock___env_recursive_mutex.sem);
  InitSemaphore (&__lock___tz_mutex.sem);
  InitSemaphore (&__lock___dd_hash_mutex.sem);
  InitSemaphore (&__lock___arc4random_mutex.sem);
  InitSemaphore (&__lock___morphos_fd_lock.sem);
  InitSemaphore (&fallback.sem);
}

void
__retarget_lock_init (_LOCK_T *lock)
{
  /* Newlib has no error return here.  On allocation failure share a
     recursive lock instead of leaving a stream without protection.  */
  struct __lock *l = calloc (1, sizeof (*l));
  if (l)
    InitSemaphore (&l->sem);
  *lock = l ? l : &fallback;
}

void
__retarget_lock_close (_LOCK_T lock)
{
  if (lock != &fallback)
    free (lock);
}

void
__retarget_lock_acquire (_LOCK_T lock)
{
  ObtainSemaphore (&lock->sem);
}

int
__retarget_lock_try_acquire (_LOCK_T lock)
{
  return AttemptSemaphore (&lock->sem) != 0;
}

void
__retarget_lock_release (_LOCK_T lock)
{
  ReleaseSemaphore (&lock->sem);
}

void
__retarget_lock_init_recursive (_LOCK_T *lock)
{
  __retarget_lock_init (lock);
}

void
__retarget_lock_close_recursive (_LOCK_T lock)
{
  __retarget_lock_close (lock);
}

void
__retarget_lock_acquire_recursive (_LOCK_T lock)
{
  __retarget_lock_acquire (lock);
}

int
__retarget_lock_try_acquire_recursive (_LOCK_T lock)
{
  return __retarget_lock_try_acquire (lock);
}

void
__retarget_lock_release_recursive (_LOCK_T lock)
{
  __retarget_lock_release (lock);
}
#endif
