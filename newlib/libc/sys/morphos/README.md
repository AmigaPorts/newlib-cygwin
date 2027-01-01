# MorphOS ABox

Use the MorphOS SDK headers and the AmigaPorts `ppc-morphos` compiler.
Build Newlib after installing the compiler and before building GCC's target
libraries. The [toolchain wrapper](https://github.com/AmigaPorts/m68k-amigaos-gcc)
handles that order with `make TARGET=ppc-morphos newlib` and
`make TARGET=ppc-morphos libgcc`.

Select `-mclib=newlib` at both compile and link time. The SDK's ixemul
remains the compiler default. This port uses native Exec and DOS calls
and shares the AmigaDOS directory routines in `../amigaos/dirent.c`.
The SDK's timer.device V51 or later is required for GetUpTime.

| Compiler flags in addition to `-mclib=newlib` | Startup in `lib/newlib` | Archive directory |
| --- | --- | --- |
| none | crt0i.o | lib/newlib |
| `-mbaserel32` | lcrt0i.o | lib/libb32/newlib |
| `-mresident32` | scrt0i.o | lib/libb32/newlib |

Headers install in `include-newlib`. Avoid copying these files into
`include` or replacing the SDK's `lib/libc.a`.

## Scope

- Programs accept DOS command tails and Workbench startup messages. The
  startup code initializes the heap and standard handles before C++
  constructors and returns to the loader after exit handlers.
- Use AmigaDOS paths and the default DOS protection bits for new files.
  The descriptor table is limited to OPEN_MAX. Delays use DOS ticks.
- Retargetable locking protects the pool, descriptor table and Newlib
  locks. Newlib reentrancy state, including errno, is shared. The port
  does not implement POSIX threads, fork, exec or cross-process signals.

## Runtime checks and limitations

Run `testsuite/newlib.stdlib/morphos.c` with the Newlib compiler on an
ABox system. The test uses a new directory in `T:`. Try all three startup
modes above. The test checks both ends of each aligned allocation, including
alignments larger than the allocator's header.

- Startup copies local DOS variables into `environ` before constructors.
  `setenv` changes the program's copy. `times` reports CPU time for the
  calling task and returns an error if CPU accounting is unavailable.
- `getentropy` uses `random.library` V2 on demand. A missing library gives
  `ENOSYS`. There is no fallback to timer values.
- DOS has no atomic exclusive file creation. For `O_CREAT | O_EXCL`, an
  existing name gives `EEXIST` and an absent name gives `ENOTSUP`. This
  also limits `mkstemp` and `tmpfile`. Use `mkdtemp` for a private directory.
- Appends are serialized within this process. Replacing an existing file
  with `rename` takes several DOS operations. Other processes can see an
  intermediate state. If restoration fails, look for the original file
  under the destination name with a suffix from `.~0` to `.~9`.
- Return from a worker function for normal thread cleanup. A worker's
  `_exit` ends its DOS process without returning to the startup task.
  Use the matching GCC thread runtime to remove it from the join list.
  Calling `exit` from a worker runs process-wide exit handlers.
