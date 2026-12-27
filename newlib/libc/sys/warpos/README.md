# WarpOS

This port adapts [Dennis van der Boon (Hedeon)](https://github.com/DvdBoon)'s
[Newlib_WarpOS](https://github.com/DvdBoon/Newlib_WarpOS/tree/29a91c36f89c834e0418a8e3eb8a66208ebb5c9c)
to the shared AmigaPorts Newlib tree. Keep the individual file notices,
including those by Frank Wille and [Olaf Barthel](https://github.com/obarthel).

* The upstream `libgloss` sources here build as `libglosswos.a`. Newlib
  supplies errno. The port provides the allocator and WarpOS locking.
* Compare upstream's target headers and its changes to stdio, environment,
  locale and time handling when updating the port. Rebuild consumers of
  private Newlib structures such as `_reent` when changing versions.
* The [toolchain build](https://github.com/AmigaPorts/m68k-amigaos-gcc)
  assembles the 68000 loader and builds the PowerPC startup and end objects
  from `startup/`. It installs libc as `libcwos.a` beside libm and libglosswos.
  Use relocatable PowerPC code throughout for Hunk output.

The WarpOS SDK still supplies system headers and platform support libraries.
This is a static runtime and has no dependency on AmigaOS 4's newlib.library.
