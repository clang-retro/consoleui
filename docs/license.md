# License

Copyright (C) clang-retro contributors.

consoleui is free software under the Apache License v2.0 with LLVM
Exceptions (`Apache-2.0 WITH LLVM-exception`), the license of the LLVM
Project. The full text is in [LICENSE](../LICENSE). When parts of the
libraries go into a program that you compile, the LLVM exception lets you
distribute the program without the notices that sections 4(a), 4(b) and
4(d) of the license ask for.

These parts come from other projects and keep their own licenses:

- `curses/` is PDCurses 3.9, in the public domain, except
  `curses/demos/rain.c` and `curses/demos/worm.c`, which are under the
  ncurses license (refer to [curses/README.md](../curses/README.md)). The
  clang-retro changes to its DOS port (the `PDC_CLANG_RETRO` parts of
  `curses/dos/pdcdos.h`, `pdcdisp.c` and `pdcscrn.c`) are under
  Apache-2.0 WITH LLVM-exception.
- `tvision/` builds Turbo Vision, which is under the MIT license with
  Borland's disclaimer for the original code. The repository does not
  contain Turbo Vision: `tools/fetch-tvision.sh` gets it from
  magiblot/tvision. The port's own code (the changes in
  `tvision/clang-retro.patch`, and `tvision/doshw.cpp` and
  `tvision/dosrtl.cpp`) is under Apache-2.0 WITH LLVM-exception. The
  sysroot has the Turbo Vision license in `share/tvision/COPYRIGHT`.

`build-sysroot.sh` puts this file and the LICENSE in
`share/consoleui/` of the sysroot.

Each contributor keeps the copyright in their own work and contributes
it under the same license. Refer to [CONTRIBUTING.md](../CONTRIBUTING.md).
