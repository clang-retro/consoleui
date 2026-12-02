#!/bin/sh
# Build Turbo Vision (magiblot/tvision) for a POSIX terminal:
#   $PREFIX/include/tvision/            headers (#include <tvision/tv.h>)
#   $PREFIX/lib/libtvision.a            library
#   $PREFIX/share/tvision/COPYRIGHT     licence
#
# Upstream Turbo Vision supports Linux and macOS, so this build uses the
# sources with no patch. It needs CMake and the ncursesw headers. A
# program links with -ltvision -lncursesw.
#
#   PREFIX       install directory (argument 1)
#   TVISION_SRC  magiblot/tvision checkout at the commit in
#                tools/fetch-tvision.sh (tools/fetch-tvision.sh gets it)
#   CXX          C++ compiler (default: c++)
#   WORK         build directory (default: ./build-posix)
set -e
PREFIX=${1:?usage: build-tvision-posix.sh PREFIX}
: "${TVISION_SRC:?set TVISION_SRC}"
WORK=${WORK:-$PWD/build-posix}
out=$WORK/tvision
rm -rf "$out"
cmake -S "$TVISION_SRC" -B "$out" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_CXX_COMPILER="${CXX:-c++}" -DCMAKE_INSTALL_PREFIX="$PREFIX" \
  -DTV_BUILD_EXAMPLES=OFF -DTV_BUILD_USING_GPM=OFF >"$WORK/tvision-cmake.log"
cmake --build "$out" -j"$(nproc 2>/dev/null || echo 2)"
cmake --install "$out" >/dev/null
mkdir -p "$PREFIX/share/tvision"
cp "$TVISION_SRC/COPYRIGHT" "$PREFIX/share/tvision/"
echo "Turbo Vision installed in $PREFIX"
