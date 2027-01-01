/* Native MorphOS ABox startup for Newlib.  The loader calls __start with
   the DOS command tail in r3/r4 and its ELF handle in r5.  Return to the
   loader on the original stack, even when the program calls _exit.  */

#include <setjmp.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

#include <dos/dosextens.h>
#include <exec/memory.h>
#include <workbench/startup.h>
#include <proto/exec.h>
#include <proto/dos.h>

struct ExecBase *SysBase;
struct DosLibrary *DOSBase;
struct WBStartup *_WBenchMsg;
void *__elfobject;
int __amigappc__ = 1;
unsigned long __stack __attribute__ ((weak)) = DEFAULT_PPCSTACKSIZE;

extern int main (int, char **);
extern void __init (void);
extern void __fini (void);
extern int __morphos_memory_init (void);
extern void __morphos_memory_fini (void);
extern void __morphos_init_time (void);
extern void __initenviron (void);
extern void __morphos_init_files (void);
extern void __morphos_close_files (void);

struct Task *__morphos_main_task;
/* Optional so single-threaded programs do not pull in libgcc's workers.  */
extern void __gthr_morphos_worker_exit (void) __attribute__ ((weak));
static jmp_buf return_to_dos;
static int exit_status;
static int argc;
static char **argv;
static int run (const char *, unsigned long, void *, struct ExecBase *,
                struct Process *, struct WBStartup *) __attribute__ ((noipa));

/* This is the first code in .text.  Establish the data base before any
   reference to writable globals, including the SysBase used by Exec calls.  */
int
__start (const char *tail, unsigned long len, void *elf)
{
  /* Receive the launch message even if allocating resident data fails.
     Only use locals until the new data base is ready.  */
  struct ExecBase *SysBase;
  __asm__ volatile ("lwz %0,4(0)" : "=r" (SysBase));
  struct Process *process = (struct Process *) FindTask (NULL);
  struct WBStartup *wb = NULL;
  int result = RETURN_FAIL;
  if (!process->pr_CLI)
    {
      WaitPort (&process->pr_MsgPort);
      wb = (struct WBStartup *) GetMsg (&process->pr_MsgPort);
    }
#ifdef MORPHOS_BASEREL
  uintptr_t saved, base;
  __asm__ volatile ("mr %0,13\n\t"
                    "lis %1,__r13_init@ha\n\t"
                    "addi %1,%1,__r13_init@l"
                    : "=r" (saved), "=b" (base));
#ifdef MORPHOS_RESIDENT
  /* The resident program's data section is a template.  The linker
     provides the offsets of pointers within it that need rebasing.  */
  uintptr_t data_size, bss_size;
  const uint32_t *relocs;
  __asm__ ("lis %0,__sdata_size@ha\n\t"
           "addi %0,%0,__sdata_size@l\n\t"
           "lis %1,__sbss_size@ha\n\t"
           "addi %1,%1,__sbss_size@l\n\t"
           "lis %2,__datadata_relocs@ha\n\t"
           "addi %2,%2,__datadata_relocs@l"
           : "=b" (data_size), "=b" (bss_size), "=b" (relocs));
  uintptr_t original = base - 0x8000;
  void *allocation = AllocVec (data_size + bss_size + 15, MEMF_CLEAR);
  if (!allocation)
    goto done;
  uintptr_t copy = ((uintptr_t) allocation + 15) & ~(uintptr_t) 15;
  CopyMem ((void *) original, (void *) copy, data_size);
  /* ld emits a signed count of -1 for an empty ddrelocs section.  */
  for (int32_t count = (int32_t) *relocs++; count > 0; --count)
    {
      struct __attribute__ ((packed, may_alias)) pointer { uintptr_t value; };
      struct pointer *p = (struct pointer *) (copy + *relocs++);
      p->value += copy - original;
    }
  base = copy + 0x8000;
#endif
  __asm__ volatile ("mr 13,%0" : : "r" (base) : "memory");
#endif
  result = run (tail, len, elf, SysBase, process, wb);
#ifdef MORPHOS_BASEREL
  __asm__ volatile ("mr 13,%0" : : "r" (saved) : "memory");
#ifdef MORPHOS_RESIDENT
  FreeVec (allocation);
done:
#endif
#endif
  if (wb)
    {
      /* Workbench can unload the executable as soon as it gets the reply.  */
      Forbid ();
      ReplyMsg (&wb->sm_Message);
    }
  return result;
}

void
_exit (int code)
{
  /* A gthread worker is a separate DOS process.  Its stack can never
     resume the startup task's call_main().  */
  if (FindTask (NULL) != __morphos_main_task)
    {
      if (__gthr_morphos_worker_exit)
        __gthr_morphos_worker_exit ();
      Exit (code);
      __builtin_unreachable ();
    }
  exit_status = code;
  longjmp (return_to_dos, 1);
}

/* Keep writable argument strings alive until all exit handlers have run.
   AmigaDOS uses '*' escapes inside quotes, including *N and *E.  */
static int
arguments (const char *tail, unsigned long len)
{
  if (_WBenchMsg)
    {
      argc = 0;
      argv = (char **) _WBenchMsg;
      return 1;
    }

  if (!tail)
    len = 0;
  if (len > (SIZE_MAX - 257 - 2 * sizeof (*argv)) / (1 + sizeof (*argv)))
    return 0;
  argv = malloc ((len + 2) * sizeof (*argv) + 256 + len + 1);
  if (!argv)
    return 0;
  argv[0] = (char *) (argv + len + 2);
  if (!GetProgramName (argv[0], 256))
    argv[0][0] = '\0';
  char *out = argv[0] + 256;
  argc = 1;
  int quoted = 0, in_arg = 0;
  for (unsigned long i = 0; i < len; ++i)
    {
      char c = tail[i];
      if (!c || c == '\n' || c == '\r')
        break;
      if (!quoted && (c == ' ' || c == '\t'))
        {
          if (in_arg)
            *out++ = '\0';
          in_arg = 0;
          continue;
        }
      if (!in_arg)
        argv[argc++] = out;
      in_arg = 1;
      if (c == '"')
        {
          quoted = !quoted;
          continue;
        }
      if (quoted && c == '*' && i + 1 < len && tail[i + 1])
        {
          c = tail[++i];
          if (c == 'n' || c == 'N')
            c = '\n';
          else if (c == 'e' || c == 'E')
            c = '\033';
        }
      *out++ = c;
    }
  *out = '\0';
  argv[argc] = NULL;
  return 1;
}

static int
call_main (void)
{
  if (setjmp (return_to_dos) == 0)
    {
      if (atexit (__fini))
        return RETURN_FAIL;
      /* ecrti.o and ecrtn.o supply separate .init and .fini sections.  */
      void (*volatile init) (void) = __init;
      init ();
      exit (main (argc, argv));
    }
  return exit_status;
}

static int
with_stack (struct Task *task)
{
  ULONG size;
  if (!__stack || !NewGetTaskAttrsA (task, &size, sizeof (size),
                                     TASKINFOTYPE_STACKSIZE, NULL)
      || size >= __stack)
    return call_main ();

  struct StackSwapStruct stack;
  stack.stk_Lower = AllocVec (__stack, MEMF_PUBLIC);
  if (!stack.stk_Lower)
    return RETURN_FAIL;
  stack.stk_Upper = (ULONG) stack.stk_Lower + __stack;
  stack.stk_Pointer = (APTR) (stack.stk_Upper & ~15UL);
  int result = NewPPCStackSwap (&stack, call_main, NULL);
  FreeVec (stack.stk_Lower);
  return result;
}

static int
run (const char *tail, unsigned long len, void *elf, struct ExecBase *exec,
     struct Process *process, struct WBStartup *wb)
{
  int result = RETURN_FAIL;
  SysBase = exec;
  __elfobject = elf;
  __morphos_main_task = &process->pr_Task;
  _WBenchMsg = wb;
  DOSBase = (struct DosLibrary *) OpenLibrary ("dos.library", 50);
  if (DOSBase)
    {
      BPTR olddir = 0, dir = 0;
      if (_WBenchMsg && _WBenchMsg->sm_NumArgs && _WBenchMsg->sm_ArgList)
        {
          dir = DupLock (_WBenchMsg->sm_ArgList[0].wa_Lock);
          if (dir)
            olddir = CurrentDir (dir);
        }
      if (__morphos_memory_init ())
        {
          __initenviron ();
          __morphos_init_time ();
          __morphos_init_files ();
          if (arguments (tail, len))
            result = with_stack (&process->pr_Task);
          __morphos_close_files ();
          if (!_WBenchMsg)
            free (argv);
        }
      __morphos_memory_fini ();
      if (dir)
        UnLock (CurrentDir (olddir));
      CloseLibrary ((struct Library *) DOSBase);
    }
  return result;
}
