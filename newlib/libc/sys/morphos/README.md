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
