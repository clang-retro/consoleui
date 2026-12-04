#!/bin/sh
# Build PDCurses (libcurses.a, libpanel.a), Character Windows
# (libcwin.a), the text window toolkit (libtui.a) and the CXL/TCXL
# compatible library (libcxl.a) for a POSIX terminal (Linux and others):
#   $PREFIX/include/curses.h, panel.h, cwin.h, cwindows.h, cwdrv.h, csdm.h,
#   tui.h, cxl*.h, tcxl*.h
#   $PREFIX/lib/libcurses.a, libpanel.a, libcwin.a, libtui.a, libcxl.a
# Each library contains the terminal layer (term/term.c), so a program
# links with one library and nothing more.
#
#   PREFIX   install directory (argument 1)
#   CC       C compiler (default: cc)
#   CXX      C++ compiler (default: c++)
#   AR       archiver (default: ar)
#   CFLAGS   more compiler flags (default: -O2)
#   WORK     build directory (default: ./build-posix)
#   NO_CXX   set to skip libtui, which is C++
set -e
PREFIX=${1:?usage: build-posix.sh PREFIX}
root=$(cd "$(dirname "$0")/.." && pwd)
CC=${CC:-cc}
CXX=${CXX:-c++}
AR=${AR:-ar}
CFLAGS=${CFLAGS:--O2}
WORK=${WORK:-$PWD/build-posix}
flags="$CFLAGS -Wall -I$root/term"

# lib NAME COMPILER EXTRA-FLAGS SOURCE...: compile the sources and the
# terminal layer, and put them in $PREFIX/lib/libNAME.a.
lib() {
  name=$1 comp=$2 extra=$3
  shift 3
  out=$WORK/$name
  rm -rf "$out"
  mkdir -p "$out"
  $CC $flags -std=gnu99 -c "$root/term/term.c" -o "$out/cui-term.o"
  for f in "$@"; do
    b=$(basename "$f")
    $comp $flags $extra -c "$f" -o "$out/${b%.*}.o"
  done
  rm -f "$PREFIX/lib/lib$name.a"
  $AR rcs "$PREFIX/lib/lib$name.a" "$out"/*.o
}

mkdir -p "$PREFIX/include" "$PREFIX/lib"
cp "$root/cwin/cwin.h" "$root/cwin/cwindows.h" "$root/cwin/cwdrv.h" "$root/cwin/csdm.h" "$root/curses/curses.h" "$root/curses/panel.h" "$PREFIX/include/"
cp "$root"/cxl/include/*.h "$PREFIX/include/"
lib curses "$CC" "-std=gnu99 -I$root/curses -I$root/curses/term" \
  "$root"/curses/pdcurses/*.c "$root"/curses/term/*.c
rm -f "$PREFIX/lib/libpanel.a"
$AR rcs "$PREFIX/lib/libpanel.a"
lib cwin "$CC" "-std=gnu99" "$root"/cwin/*.c
lib cxl "$CC" "-std=gnu99 -I$root/cxl/include" "$root"/cxl/src/*.c
if [ -z "$NO_CXX" ]; then
  cp "$root/tui/tui.h" "$PREFIX/include/"
  lib tui "$CXX" "" "$root"/tui/*.cpp
fi
echo "curses, cwin, tui and cxl libraries installed in $PREFIX"
