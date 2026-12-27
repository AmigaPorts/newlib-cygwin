/* MorphOS process heap.  Exec owns the pool, so _exit can reclaim even
   allocations still live at shutdown.  Use the process's pool across
   tasks: a block can be freed by a different task than the allocator.  */
#include <errno.h>
#include <malloc.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <exec/memory.h>
#include <proto/exec.h>

static void *pool;

int
__morphos_memory_init (void)
{
  ULONG flags = MEMF_PUBLIC;
#ifdef _RETARGETABLE_LOCKING
  extern void __morphos_locks_init (void);
  __morphos_locks_init ();
  flags |= MEMF_SEM_PROTECTED;
#endif
  pool = CreatePool (flags, 32768, 4096);
  return pool != NULL;
}

void
__morphos_memory_fini (void)
{
  if (pool)
    DeletePool (pool);
  pool = NULL;
}

/* AllocPooledAligned (Exec V50) reserves the offset *inside* the requested
   block, in multiples of MEM_BLOCKSIZE.  FreePooled needs the original
   address and size, including this header.  */
struct block
{
  size_t size;
  size_t alignment;
};
_Static_assert (sizeof (struct block) % MEM_BLOCKSIZE == 0,
                "Invalid AllocPooledAligned offset");

void *
_memalign_r (struct _reent *r, size_t alignment, size_t size)
{
  struct block *b;

  if (alignment == 0 || (alignment & (alignment - 1)) != 0)
    {
      _REENT_ERRNO (r) = EINVAL;
      return NULL;
    }
  if (alignment < __BIGGEST_ALIGNMENT__)
    alignment = __BIGGEST_ALIGNMENT__;
  if (!size)
    size = 1;
  if (!pool || alignment > PTRDIFF_MAX || size > PTRDIFF_MAX - sizeof (*b))
    goto nomem;
  b = AllocPooledAligned (pool, size + sizeof (*b), alignment, sizeof (*b));
  if (!b)
    goto nomem;
  b->size = size;
  b->alignment = alignment;
  return b + 1;

nomem:
  _REENT_ERRNO (r) = ENOMEM;
  return NULL;
}

void *
_malloc_r (struct _reent *r, size_t size)
{
  return _memalign_r (r, __BIGGEST_ALIGNMENT__, size);
}

void
_free_r (struct _reent *r, void *ptr)
{
  (void) r;
  if (ptr)
    {
      struct block *b = (struct block *) ptr - 1;
      FreePooled (pool, b, b->size + sizeof (*b));
    }
}

void *
_calloc_r (struct _reent *r, size_t count, size_t size)
{
  size_t total;
  if (__builtin_mul_overflow (count, size, &total))
    {
      _REENT_ERRNO (r) = ENOMEM;
      return NULL;
    }
  void *p = _malloc_r (r, total);
  if (p)
    memset (p, 0, total);
  return p;
}

void *
_realloc_r (struct _reent *r, void *ptr, size_t size)
{
  if (!ptr)
    return _malloc_r (r, size);
  if (!size)
    {
      _free_r (r, ptr);
      return NULL;
    }
  struct block *b = (struct block *) ptr - 1;
  if (size <= b->size)
    return ptr;
  void *p = _memalign_r (r, b->alignment, size);
  if (p)
    {
      memcpy (p, ptr, b->size);
      _free_r (r, ptr);
    }
  return p;
}

size_t
_malloc_usable_size_r (struct _reent *r, void *ptr)
{
  (void) r;
  return ptr ? ((struct block *) ptr)[-1].size : 0;
}

/* The PowerPC page size is 4096 bytes.  */
void *
_valloc_r (struct _reent *r, size_t size)
{
  return _memalign_r (r, 4096, size);
}

void *
_pvalloc_r (struct _reent *r, size_t size)
{
  if (size > SIZE_MAX - 4095)
    {
      _REENT_ERRNO (r) = ENOMEM;
      return NULL;
    }
  return _valloc_r (r, size ? (size + 4095) & ~(size_t) 4095 : 4096);
}

/* MALLOC_PROVIDED also suppresses Newlib's public wrappers.  */
void *malloc (size_t size) { return _malloc_r (_REENT, size); }
void free (void *ptr) { _free_r (_REENT, ptr); }
void cfree (void *ptr) { _free_r (_REENT, ptr); }
void *calloc (size_t n, size_t size) { return _calloc_r (_REENT, n, size); }
void *realloc (void *ptr, size_t size) { return _realloc_r (_REENT, ptr, size); }
void *valloc (size_t size) { return _valloc_r (_REENT, size); }
void *pvalloc (size_t size) { return _pvalloc_r (_REENT, size); }

void *
memalign (size_t alignment, size_t size)
{
  return _memalign_r (_REENT, alignment, size);
}

size_t
malloc_usable_size (void *ptr)
{
  return _malloc_usable_size_r (_REENT, ptr);
}

int
posix_memalign (void **result, size_t alignment, size_t size)
{
  if (alignment < sizeof (void *) || (alignment & (alignment - 1)) != 0)
    return EINVAL;

  struct _reent *r = _REENT;
  int saved = _REENT_ERRNO (r);
  void *ptr = _memalign_r (r, alignment, size);
  _REENT_ERRNO (r) = saved;
  if (!ptr)
    return ENOMEM;
  *result = ptr;
  return 0;
}
