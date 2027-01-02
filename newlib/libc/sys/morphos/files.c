/* Native MorphOS DOS handles for Newlib.  Paths use AmigaDOS syntax.
   Each descriptor owns its handle except those inherited at startup.  */

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/lock.h>
#include <sys/stat.h>
#include <sys/syslimits.h>
#include <unistd.h>
#include <proto/dos.h>
#include <proto/exec.h>

#include "../amigaos/amigatime.h"

struct descriptor
{
  BPTR handle;
  int flags;
  unsigned users : 31;
  unsigned borrowed : 1;
};

static struct descriptor files[OPEN_MAX];
/* Keep blocking I/O off the table lock.  A position lock spans a complete
   operation, including both calls to Seek in lseek.  */
static struct SignalSemaphore position[OPEN_MAX];
static struct SignalSemaphore append_lock;
#ifdef _RETARGETABLE_LOCKING
__LOCK_INIT (static, __morphos_fd_lock);
#endif
static struct Task *main_task;
static BPTR initial_dir;
static int changed_dir;

static int
fail (int error)
{
  errno = error;
  return -1;
}

int
__morphos_dos_error (void)
{
  switch (IoErr ())
    {
    case ERROR_NO_FREE_STORE: return fail (ENOMEM);
    case ERROR_OBJECT_IN_USE: return fail (EBUSY);
    case ERROR_OBJECT_EXISTS: return fail (EEXIST);
    case ERROR_DIR_NOT_FOUND:
    case ERROR_OBJECT_NOT_FOUND: return fail (ENOENT);
    case ERROR_BAD_STREAM_NAME:
    case ERROR_INVALID_COMPONENT_NAME: return fail (EINVAL);
    case ERROR_LINE_TOO_LONG: return fail (ENAMETOOLONG);
    case ERROR_OBJECT_TOO_LARGE: return fail (EOVERFLOW);
    case ERROR_ACTION_NOT_KNOWN:
    case ERROR_NOT_IMPLEMENTED: return fail (ENOSYS);
    case ERROR_INVALID_LOCK: return fail (EBADF);
    case ERROR_OBJECT_WRONG_TYPE: return fail (ENOTDIR);
    case ERROR_DISK_WRITE_PROTECTED: return fail (EROFS);
    case ERROR_RENAME_ACROSS_DEVICES: return fail (EXDEV);
    case ERROR_DIRECTORY_NOT_EMPTY: return fail (ENOTEMPTY);
    case ERROR_TOO_MANY_LEVELS: return fail (ELOOP);
    case ERROR_DEVICE_NOT_MOUNTED:
    case ERROR_NO_DISK: return fail (ENODEV);
    case ERROR_SEEK_ERROR: return fail (EINVAL);
    case ERROR_DISK_FULL: return fail (ENOSPC);
    case ERROR_DELETE_PROTECTED:
    case ERROR_WRITE_PROTECTED:
    case ERROR_READ_PROTECTED: return fail (EACCES);
    default: return fail (EIO);
    }
}

void
__morphos_init_files (void)
{
  main_task = FindTask (NULL);
  struct Process *process = (struct Process *) main_task;
  BPTR out = Output ();

  InitSemaphore (&append_lock);
  for (int i = 0; i < 3; ++i)
    InitSemaphore (&position[i]);
  files[0] = (struct descriptor) { Input (), O_RDONLY, 0, 1 };
  files[1] = (struct descriptor) { out, O_WRONLY, 0, 1 };
  files[2] = (struct descriptor) { process->pr_CES ? process->pr_CES : out,
                                   O_WRONLY, 0, 1 };
  /* Workbench can launch processes without standard handles.  Reserve the
     slots anyway so the first open cannot accidentally become stdout.  */
  for (int i = 0; i < 3; ++i)
    if (!files[i].handle)
      {
        files[i].handle = Open ("NIL:", MODE_OLDFILE);
        files[i].borrowed = 0;
        if (!files[i].handle)
          files[i].users = 1;
      }
}

void
__morphos_close_files (void)
{
  for (int i = 0; i < OPEN_MAX; ++i)
    if (files[i].handle && !files[i].borrowed)
      Close (files[i].handle);
  if (changed_dir)
    UnLock (CurrentDir (initial_dir));
}

/* Keep the descriptor lock out of blocking DOS I/O.  Until an operation
   finishes, close cannot free its handle or open reuse its slot.  */
static BPTR
get_handle (int fd, int *flags)
{
  BPTR handle = 0;
  __lock_acquire (__morphos_fd_lock);
  if ((unsigned) fd < OPEN_MAX && (handle = files[fd].handle) != 0)
    {
      files[fd].users++;
      if (flags)
        *flags = files[fd].flags;
    }
  __lock_release (__morphos_fd_lock);
  if (!handle)
    errno = EBADF;
  return handle;
}

static void
put_handle (int fd)
{
  __lock_acquire (__morphos_fd_lock);
  files[fd].users--;
  __lock_release (__morphos_fd_lock);
}

int
close (int fd)
{
  struct descriptor file;
  __lock_acquire (__morphos_fd_lock);
  if ((unsigned) fd >= OPEN_MAX || !files[fd].handle || files[fd].users)
    {
      int err = (unsigned) fd < OPEN_MAX && files[fd].handle ? EBUSY : EBADF;
      __lock_release (__morphos_fd_lock);
      return fail (err);
    }
  file = files[fd];
  files[fd] = (struct descriptor) { 0 };
  __lock_release (__morphos_fd_lock);
  if (!file.borrowed && !Close (file.handle))
    return __morphos_dos_error ();
  return 0;
}

static BPTR
open_file (const char *name, int flags)
{
  /* MODE_NEWFILE removes an existing file and MODE_READWRITE opens it.
     Neither can create a file exclusively, even after a failed Lock.  */
  if ((flags & (O_CREAT | O_EXCL)) == (O_CREAT | O_EXCL))
    {
      BPTR lock = Lock (name, SHARED_LOCK);
      if (lock)
        {
          UnLock (lock);
          errno = EEXIST;
          return 0;
        }
      LONG error = IoErr ();
      if (error == ERROR_OBJECT_IN_USE)
        errno = EEXIST;
      else if (error == ERROR_OBJECT_NOT_FOUND)
        errno = ENOTSUP;
      else
        __morphos_dos_error ();
      return 0;
    }

  LONG mode = !(flags & O_CREAT) ? MODE_OLDFILE
              : flags & O_TRUNC ? MODE_NEWFILE : MODE_READWRITE;
  BPTR handle = Open (name, mode);
  if (!handle)
    __morphos_dos_error ();
  else if (mode == MODE_OLDFILE && (flags & O_TRUNC)
           && SetFileSize (handle, 0, OFFSET_BEGINNING) == -1)
    {
      __morphos_dos_error ();
      Close (handle);
      return 0;
    }
  return handle;
}

int
open (const char *name, int flags, ...)
{
  int fd;
  if ((flags & O_ACCMODE) == O_ACCMODE
      || ((flags & O_TRUNC) && (flags & O_ACCMODE) == O_RDONLY))
    return fail (EINVAL);
  if (flags & ~(O_ACCMODE | O_CREAT | O_TRUNC | O_APPEND | O_EXCL
                | O_CLOEXEC | O_NOCTTY | O_SYNC))
    return fail (ENOTSUP);

  /* Reserve the slot before truncating a file.  */
  __lock_acquire (__morphos_fd_lock);
  for (fd = 0; fd < OPEN_MAX; ++fd)
    if (!files[fd].handle && !files[fd].users)
      {
        files[fd].users = 1;
        break;
      }
  __lock_release (__morphos_fd_lock);
  if (fd == OPEN_MAX)
    return fail (EMFILE);

  BPTR handle = open_file (name, flags);
  if (handle)
    InitSemaphore (&position[fd]);
  __lock_acquire (__morphos_fd_lock);
  files[fd] = (struct descriptor) {
    handle, flags & (O_ACCMODE | O_APPEND | O_CLOEXEC), 0, 0
  };
  __lock_release (__morphos_fd_lock);
  return handle ? fd : -1;
}

int
creat (const char *name, mode_t mode)
{
  return open (name, O_CREAT | O_WRONLY | O_TRUNC, mode);
}

int
fcntl (int fd, int command, ...)
{
  int flags;
  if (!get_handle (fd, &flags))
    return -1;
  int result = 0;
  if (command == F_GETFL)
    result = flags & ~O_CLOEXEC;
  else if (command == F_GETFD)
    result = flags & O_CLOEXEC ? FD_CLOEXEC : 0;
  else if (command == F_SETFL || command == F_SETFD)
    {
      va_list ap;
      va_start (ap, command);
      int arg = va_arg (ap, int);
      va_end (ap);
      int mask = command == F_SETFL ? O_APPEND : O_CLOEXEC;
      if (command == F_SETFD)
        arg = arg & FD_CLOEXEC ? O_CLOEXEC : 0;
      else
        /* freopen (NULL, mode, stream) passes the original open flags.  */
        arg &= ~(O_CREAT | O_EXCL | O_TRUNC | O_NOCTTY | O_SYNC | O_CLOEXEC);
      if (arg & ~(O_ACCMODE | mask))
        result = fail (ENOTSUP);
      else
        {
          __lock_acquire (__morphos_fd_lock);
          files[fd].flags = (files[fd].flags & ~mask) | (arg & mask);
          __lock_release (__morphos_fd_lock);
        }
    }
  else
    result = fail (EINVAL);
  put_handle (fd);
  return result;
}

ssize_t
read (int fd, void *buffer, size_t count)
{
  int flags;
  BPTR handle = get_handle (fd, &flags);
  if (!handle)
    return -1;
  LONG n;
  if ((flags & O_ACCMODE) == O_WRONLY)
    n = fail (EBADF);
  else
    {
      ObtainSemaphore (&position[fd]);
      n = Read (handle, buffer, count > LONG_MAX ? LONG_MAX : count);
      if (n < 0)
        __morphos_dos_error ();
      ReleaseSemaphore (&position[fd]);
    }
  put_handle (fd);
  return n;
}

/* DOS has no append mode.  Serialize appends across handles in this
   process, but never hold the append lock while writing to a pipe.  */
static LONG
write_file (BPTR handle, const void *buffer, LONG count, int append)
{
  if (append)
    {
      ObtainSemaphore (&append_lock);
      if (Seek (handle, 0, OFFSET_END) == -1)
        {
          LONG error = IoErr ();
          ReleaseSemaphore (&append_lock);
          if (error != ERROR_ACTION_NOT_KNOWN && error != ERROR_NOT_IMPLEMENTED)
            return __morphos_dos_error ();
          append = 0;
        }
    }
  LONG n = Write (handle, (APTR) buffer, count);
  if (n < 0)
    __morphos_dos_error ();
  if (append)
    ReleaseSemaphore (&append_lock);
  return n;
}

ssize_t
write (int fd, const void *buffer, size_t count)
{
  int flags;
  BPTR handle = get_handle (fd, &flags);
  if (!handle)
    return -1;
  LONG n;
  if ((flags & O_ACCMODE) == O_RDONLY)
    n = fail (EBADF);
  else
    {
      ObtainSemaphore (&position[fd]);
      n = write_file (handle, buffer, count > LONG_MAX ? LONG_MAX : count,
                      flags & O_APPEND);
      ReleaseSemaphore (&position[fd]);
    }
  put_handle (fd);
  return n;
}

off_t
lseek (int fd, off_t offset, int whence)
{
  if (whence != SEEK_SET && whence != SEEK_CUR && whence != SEEK_END)
    return fail (EINVAL);
  BPTR handle = get_handle (fd, NULL);
  if (!handle)
    return -1;
  ObtainSemaphore (&position[fd]);
  /* DOS Seek returns the old position.  */
  SetIoErr (0);
  LONG pos = Seek (handle, offset, whence - SEEK_CUR);
  if (pos != -1 && (offset || whence != SEEK_CUR))
    pos = Seek (handle, 0, OFFSET_CURRENT);
  if (IoErr () == ERROR_ACTION_NOT_KNOWN)
    pos = fail (ESPIPE);
  else if (pos == -1)
    __morphos_dos_error ();
  ReleaseSemaphore (&position[fd]);
  put_handle (fd);
  return pos;
}

int
isatty (int fd)
{
  BPTR handle = get_handle (fd, NULL);
  if (!handle)
    return 0;
  int interactive = IsInteractive (handle) != 0;
  put_handle (fd);
  if (!interactive)
    errno = ENOTTY;
  return interactive;
}

/* The owner protection bits are inverted, unlike group and other.  */
static void
fib_stat (const struct FileInfoBlock *fib, struct stat *st)
{
  ULONG p = fib->fib_Protection;
  const struct DateStamp *d = &fib->fib_Date;

  *st = (struct stat) { 0 };
  st->st_mode = (fib->fib_DirEntryType < 0 ? S_IFREG : S_IFDIR)
                | (((~p >> FIBB_EXECUTE) & 7) << 6)
                | (((p >> FIBB_GRP_EXECUTE) & 7) << 3)
                | ((p >> FIBB_OTR_EXECUTE) & 7);
  st->st_ino = fib->fib_DiskKey;
  st->st_uid = fib->fib_OwnerUID;
  st->st_gid = fib->fib_OwnerGID;
  st->st_nlink = 1;
  st->st_blksize = 512;
  st->st_size = fib->fib_Size;
  st->st_blocks = fib->fib_NumBlocks;
  st->st_mtime = (time_t) d->ds_Days * 86400 + d->ds_Minute * 60
                 + d->ds_Tick / TICKS_PER_SECOND + AMIGA_EPOCH + __gmtoffset;
  st->st_mtim.tv_nsec = (d->ds_Tick % TICKS_PER_SECOND)
                        * (1000000000 / TICKS_PER_SECOND);
  st->st_atim = st->st_ctim = st->st_mtim;
}

int
fstat (int fd, struct stat *st)
{
  struct FileInfoBlock fib __attribute__ ((aligned (4)));
  BPTR handle = get_handle (fd, NULL);
  if (!handle)
    return -1;
  int ret = 0;
  if (IsInteractive (handle)
      || !((struct FileHandle *) BADDR (handle))->fh_Type)
    *st = (struct stat) { .st_mode = S_IFCHR | 0666, .st_nlink = 1,
                          .st_blksize = 512 };
  else if (ExamineFH (handle, &fib))
    fib_stat (&fib, st);
  else
    ret = __morphos_dos_error ();
  put_handle (fd);
  return ret;
}

int
stat (const char *name, struct stat *st)
{
  struct FileInfoBlock fib __attribute__ ((aligned (4)));
  BPTR lock = Lock (name, SHARED_LOCK);
  if (!lock)
    return __morphos_dos_error ();
  int ret = 0;
  if (Examine (lock, &fib))
    fib_stat (&fib, st);
  else
    ret = __morphos_dos_error ();
  UnLock (lock);
  return ret;
}

int
access (const char *path, int mode)
{
  struct stat st;
  if (mode & ~(R_OK | W_OK | X_OK))
    return fail (EINVAL);
  if (stat (path, &st) < 0)
    return -1;
  return (mode & ~(st.st_mode >> 6)) ? fail (EACCES) : 0;
}

/* DOS Lock follows soft links.  Inspect the directory entry itself so a
   dangling link or a link to a directory can be unlinked, but not rmdir'd.  */
static int
entry_is_directory (const char *name)
{
  const char *leaf = FilePart (name);
  char parent[PATH_MAX];
  size_t len = PathPart (name) - name;
  if (!*leaf)
    return fail (EBUSY);
  if (len >= sizeof (parent))
    return fail (ENAMETOOLONG);
  memcpy (parent, name, len);
  parent[len] = '\0';

  BPTR dir = Lock (parent, SHARED_LOCK);
  if (!dir)
    return __morphos_dos_error ();
  struct FileInfoBlock fib __attribute__ ((aligned (4)));
  int result;
  if (!Examine (dir, &fib))
    result = __morphos_dos_error ();
  else if (fib.fib_DirEntryType < 0)
    result = fail (ENOTDIR);
  else
    {
      while (ExNext (dir, &fib))
        if (strcasecmp ((const char *) fib.fib_FileName, leaf) == 0)
          {
            result = fib.fib_DirEntryType >= 0
                     && fib.fib_DirEntryType != ST_SOFTLINK;
            goto out;
          }
      result = IoErr () == ERROR_NO_MORE_ENTRIES ? fail (ENOENT)
                                                 : __morphos_dos_error ();
    }
out:
  UnLock (dir);
  return result;
}

/* Return 0 for the same object, 1 if replacement is allowed, -1 on error.  */
static int
can_replace (BPTR source, BPTR target)
{
  LONG same = SameLock (source, target);
  if (same == LOCK_SAME)
    return 0;
  if (same == LOCK_DIFFERENT)
    return fail (EXDEV);

  struct FileInfoBlock fib __attribute__ ((aligned (4)));
  if (!Examine (source, &fib))
    return __morphos_dos_error ();
  int directory = fib.fib_DirEntryType >= 0;
  if (!Examine (target, &fib))
    return __morphos_dos_error ();
  if (directory != (fib.fib_DirEntryType >= 0))
    return fail (directory ? ENOTDIR : EISDIR);
  if (fib.fib_Protection & FIBF_DELETE)
    return fail (EACCES);
  if (directory)
    {
      if (ExNext (target, &fib))
        return fail (ENOTEMPTY);
      if (IoErr () != ERROR_NO_MORE_ENTRIES)
        return __morphos_dos_error ();
    }
  return 1;
}

int
_rename (const char *from, const char *to)
{
  if (Rename (from, to))
    return 0;
  if (IoErr () != ERROR_OBJECT_EXISTS)
    return __morphos_dos_error ();

  /* Never remove a destination to make room for a rename that may fail.
     Check identities and types before releasing the locks for Rename.  */
  BPTR source = Lock (from, SHARED_LOCK);
  if (!source)
    return __morphos_dos_error ();
  BPTR target = Lock (to, SHARED_LOCK);
  int replace = target ? can_replace (source, target) : __morphos_dos_error ();
  if (target)
    UnLock (target);
  UnLock (source);
  if (replace <= 0)
    return replace;

  /* DOS Rename refuses occupied names.  Move the old entry aside on the
     same volume and restore it if the second rename fails.  This cannot
     provide atomic replacement to other processes.  */
  char backup[PATH_MAX];
  size_t len = strlen (to);
  if (len > sizeof (backup) - sizeof (".~0"))
    return fail (ENAMETOOLONG);
  memcpy (backup, to, len);
  memcpy (backup + len, ".~0", sizeof (".~0"));
  while (!Rename (to, backup))
    {
      if (IoErr () != ERROR_OBJECT_EXISTS || backup[len + 2] == '9')
        return __morphos_dos_error ();
      ++backup[len + 2];
    }
  if (!Rename (from, to))
    {
      __morphos_dos_error ();
      /* On a second failure leave the original intact under its backup
         name.  Never delete a file another process has just created.  */
      return Rename (backup, to) ? -1 : fail (EIO);
    }
  /* Once the new file is in place a cleanup failure must not undo the
     rename.  In that case the old entry survives under its backup name.  */
  DeleteFile (backup);
  return 0;
}

int
unlink (const char *name)
{
  int directory = entry_is_directory (name);
  if (directory < 0)
    return -1;
  if (directory)
    return fail (EISDIR);
  return DeleteFile (name) ? 0 : __morphos_dos_error ();
}

int
mkdir (const char *name, mode_t mode)
{
  (void) mode;
  BPTR lock = CreateDir (name);
  if (!lock)
    return __morphos_dos_error ();
  UnLock (lock);
  return 0;
}

int
rmdir (const char *name)
{
  int directory = entry_is_directory (name);
  if (directory < 0)
    return -1;
  if (!directory)
    return fail (ENOTDIR);
  return DeleteFile (name) ? 0 : __morphos_dos_error ();
}

int
chdir (const char *name)
{
  /* A child process has its own pr_CurrentDir.  It must never give up
     the shell's lock or pass its own lock on to the main process.  */
  if (FindTask (NULL) != main_task)
    return fail (ENOTSUP);
  struct FileInfoBlock fib __attribute__ ((aligned (4)));
  BPTR lock = Lock (name, SHARED_LOCK);
  if (!lock)
    return __morphos_dos_error ();
  int ok = Examine (lock, &fib);
  if (!ok || fib.fib_DirEntryType < 0)
    {
      int result = ok ? fail (ENOTDIR) : __morphos_dos_error ();
      UnLock (lock);
      return result;
    }

  /* Restore the shell's original directory at exit.  */
  BPTR old = CurrentDir (lock);
  if (changed_dir)
    UnLock (old);
  else
    {
      initial_dir = old;
      changed_dir = 1;
    }
  return 0;
}

char *
getcwd (char *buf, size_t size)
{
  if (buf && !size)
    {
      errno = EINVAL;
      return NULL;
    }
  if (!size)
    size = PATH_MAX;
  char *result = buf ? buf : malloc (size);
  if (!result)
    return NULL;

  BPTR lock = Lock ("", SHARED_LOCK);
  if (lock && NameFromLock (lock, result, size > LONG_MAX ? LONG_MAX : size))
    {
      UnLock (lock);
      return result;
    }
  if (IoErr () == ERROR_LINE_TOO_LONG)
    errno = ERANGE;
  else
    __morphos_dos_error ();
  if (lock)
    UnLock (lock);
  if (!buf)
    free (result);
  return NULL;
}
