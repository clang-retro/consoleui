# Building and testing

This page is about the DOS libraries. For Linux and macOS terminals,
refer to [Linux, macOS and other POSIX terminals](terminals.md).

## What you need

- The clang-retro toolchain: clang, clang++, llvm-ar and JWlink. The
  toolchain package has them in `bin/`.
- An `i8086-msdos` sysroot with picolibc and the compiler-rt builtins.
  The C++ libraries (`libtui.a` and Turbo Vision) also need libc++.
  The toolchain package has this sysroot in `i8086-msdos/`.
  clang-retro/dos-sdk builds it from source.
- git, to get Turbo Vision.
- emu2, `script(1)` and DOSBox for the tests.

## Build the libraries

`build-sysroot.sh` builds all the libraries into a sysroot:

```sh
BIN=/path/to/clang-retro/bin sh build-sysroot.sh /path/to/sysroot
```

| Variable | Meaning |
| --- | --- |
| `BIN` | The directory with `clang`, `clang++` and `llvm-ar`. You must set it. |
| `WORK` | The build directory. The default is `./build`. |
| `MODELS` | The memory models of the C libraries. The default is all seven: `tiny small medium compact large huge huge16`. |
| `NO_CXX` | Set it to skip `libtui.a` and Turbo Vision. Use it for a sysroot without libc++. |
| `TVISION_SRC` | A magiblot/tvision checkout at the commit in `tools/fetch-tvision.sh`. When you do not set it, the script gets that commit into `$WORK/tvision`. |
| `NO_TVISION` | Set it to skip Turbo Vision. |

The script installs these files:

| File | Contents |
| --- | --- |
| `include/graphics.h`, `graph.h`, `fastgraf.h` | the graphics headers |
| `include/curses.h`, `panel.h` | PDCurses |
| `include/cwin.h`, `cwindows.h`, `csdm.h`, `cwdrv.h`, `tui.h`, `cxl*.h`, `tcxl*.h` | the window libraries |
| `include/tvision/` | Turbo Vision |
| `lib/<model>/libgraph.a`, `libcurses.a`, `libpanel.a`, `libcwin.a`, `libtui.a`, `libcxl.a` | the libraries for each model |
| `lib/<model>/libtvision.a` | Turbo Vision, for medium, large, huge and huge16 |
| `share/consoleui/`, `share/tvision/COPYRIGHT` | the licenses |

`libpanel.a` is empty. The panel functions are in `libcurses.a`, as in
PDCurses. `-lpanel` only keeps makefiles for ncurses working.

`scripts/build-libs.sh` builds the C libraries and `libtui.a`.
`scripts/build-tvision.sh` builds Turbo Vision. `build-sysroot.sh` runs
the two scripts.

clang-retro/dos-sdk runs `build-sysroot.sh` when it builds the DOS
sysroot of the toolchain package. Its `CONSOLEUI` variable names the
consoleui checkout.

## Run the tests

`tests/run-tests.sh` builds the tests and the examples for each memory
model at `-O0`, `-Os` and `-O2`:

```sh
BIN=/path/to/clang-retro/bin SYSROOT=/path/to/sysroot EMU2=/path/to/emu2 \
  DOSBOX=dosbox sh tests/run-tests.sh
```

- `tests/curses.c`, `tests/cxl.c` and `tests/cwin.c` read video memory
  back. They run in emu2. emu2 shows video memory only on a terminal, so
  the script runs them under `script(1)`.
- `tests/msgraph.c` sets VGA modes, draws and reads the pixels back. It
  runs in DOSBox when `DOSBOX` is set. When it is not set, the script
  only builds it.
- The examples need a display, so the script only builds them. Refer to
  [Running the examples](running.md).

`MODELS` and `OPTS` select fewer models and optimization levels. `NO_CXX`
skips the C++ examples. `WORK` is the build directory (the default is
`./build-tests`).

## CI

`.github/workflows/ci.yml` gets the nightly toolchain package with the
`setup-toolchain` action of clang-retro/dos-sdk. It builds the libraries
into a copy of the package's DOS sysroot and runs `tests/run-tests.sh`.
