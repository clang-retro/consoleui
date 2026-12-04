# Linux, macOS and other POSIX terminals

The text-mode libraries also work in a terminal on a POSIX system. Use
them to run a DOS program on Linux or macOS with no change to its source.

| Library | Header | Library file |
| --- | --- | --- |
| PDCurses | `curses.h`, `panel.h` | `libcurses.a` |
| Character Windows (CW) | `cwin.h` | `libcwin.a` |
| C++ window toolkit | `tui.h` | `libtui.a` |
| CXL and TCXL | `cxl*.h`, `tcxl*.h` | `libcxl.a` |
| Turbo Vision | `tvision/tv.h` | `libtvision.a` (also link `-lncursesw`) |

The graphics libraries (`graphics.h`, `graph.h` and `fastgraf.h`) are
for DOS only. They need the VGA hardware.

## Status

| System | Status |
| --- | --- |
| Linux | Tested. CI runs the tests in a pseudo-terminal. |
| macOS 11 and later | Built. CI compiles and links the libraries and the tests on Linux with the `macos11` sysroot of the toolchain package. CI does not run them. |
| NeXTSTEP 3.3 (68k and i386) | Built and tested. clang-retro/nextstep-sdk builds `libcurses.a`, `libcwin.a` and `libcxl.a` with its sysroot, and runs the tests in its emulator with no terminal. |
| Haiku | Not tested. The terminal layer uses only POSIX functions, so it must work. The Haiku Terminal possibly does not send mouse reports. |

## How it works

The DOS libraries write cells to video memory. A cell is a code page 437
character and a text attribute. The libraries read keys from the BIOS.
On a POSIX system, the terminal layer (`term/term.c`) does the same work:

- It keeps a screen of cells. At each flush, it sends only the cells that
  changed. It changes each character to UTF-8 and each attribute to ANSI
  colors.
- It puts the terminal in raw mode and uses the alternate screen. At
  exit, it puts the terminal back.
- It changes the key sequences of the terminal into BIOS key codes
  (scan code and character), as INT 16h gives them.
- It reads xterm mouse reports (SGR mode 1006) and gives the INT 33h
  button counts to the libraries.
- It reads the new size of the terminal when the terminal sends
  `SIGWINCH`, and draws the screen again.

The libraries keep their DOS code. Each POSIX part is in
`#ifdef __MSDOS__ ... #else ... #endif`.

### Environment variables

| Variable | Effect |
| --- | --- |
| `TERM` | When it is `dumb` or `linux`, the terminal layer does not ask for mouse reports. |
| `CONSOLEUI_NOMOUSE` | When it is set, the terminal layer does not ask for mouse reports. |
| `CONSOLEUI_HEADLESS` | When it is set, the terminal layer sends nothing to the terminal. The program gets keys only from the key buffer. When standard input or standard output is not a terminal, this mode is also used. |
| `CXL_PRINTER` | The file that the CXL printer functions write to. |

### Differences from DOS

- A terminal does not report the Shift, Ctrl and Alt keys alone. The
  shift flags come from the last key, for 250 ms.
- A program cannot set Caps Lock or Num Lock.
- EMS is not present. The CXL EMS functions return errors.
- The cursor shape cannot change. The cursor is visible or hidden.
- The screen is 255 columns and 255 rows or smaller.

## Build the libraries

`scripts/build-posix.sh` builds the C and C++ libraries:

```sh
sh scripts/build-posix.sh /path/to/prefix
```

| Variable | Meaning |
| --- | --- |
| `CC` | The C compiler. The default is `cc`. |
| `CXX` | The C++ compiler. The default is `c++`. |
| `AR` | The archiver. The default is `ar`. |
| `CFLAGS` | More compiler flags. The default is `-O2`. |
| `WORK` | The build directory. The default is `./build-posix`. |
| `NO_CXX` | Set it to skip `libtui.a`. |

The script installs the headers in `include/` and the libraries in
`lib/`. Each library contains the terminal layer. Thus, a program links
with one library only.

`scripts/build-tvision-posix.sh` builds Turbo Vision. Upstream Turbo
Vision supports Linux and macOS, thus this build does not patch it. It
needs CMake and the ncursesw headers:

```sh
sh tools/fetch-tvision.sh tvision-src
TVISION_SRC=$PWD/tvision-src sh scripts/build-tvision-posix.sh /path/to/prefix
```

## Build a program

```sh
cc -O2 -I/path/to/prefix/include app.c -L/path/to/prefix/lib -lcwin -o app
c++ -O2 -I/path/to/prefix/include app.cpp -L/path/to/prefix/lib -ltvision -lncursesw -o app
```

Do not install the libraries in `/usr` or `/usr/local`. Their
`curses.h` and `libcurses.a` replace the ncurses files of the system.

For macOS on Linux, use clang with the `macos11` sysroot of the toolchain
package:

```sh
flags="--target=arm64-apple-macos11 -isysroot $CLANG_RETRO/macos11/MacOSX11.sdk -fuse-ld=lld"
CC="clang $flags" CXX="clang++ $flags" AR=llvm-ar sh scripts/build-posix.sh prefix-macos
```

## Run the tests

`tests/run-posix-tests.sh` builds the tests and the examples, and runs
the tests in a pseudo-terminal of 80 columns and 25 rows:

```sh
sh tests/run-posix-tests.sh /path/to/prefix
```

It uses the same `CC`, `CXX` and `CFLAGS` variables. Set `NO_RUN` to only
build, for example for macOS on Linux. The tests need `script(1)` and
`timeout(1)`.
