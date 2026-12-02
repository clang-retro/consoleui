#!/bin/sh
# Build the consoleui libraries into an i8086-msdos sysroot that has
# picolibc, the compiler-rt builtins and (for the C++ libraries) libc++.
# clang-retro/dos-sdk's scripts/build-sysroot.sh makes such a sysroot and
# then runs this script.
#
#   build-sysroot.sh SYSROOT
#
#   BIN          directory with clang, clang++ and llvm-ar
#   WORK         build directory (default: ./build)
#   MODELS       memory models of the C libraries (default: all seven)
#   NO_CXX       set to skip libtui and Turbo Vision, which are C++
#   TVISION_SRC  magiblot/tvision checkout at the commit in
#                tools/fetch-tvision.sh. When it is not set, the script
#                gets that commit into $WORK/tvision.
#   NO_TVISION   set to skip Turbo Vision
#
# See docs/building.md.
set -e
SYSROOT=${1:?usage: build-sysroot.sh SYSROOT}
: "${BIN:?set BIN}"
here=$(cd "$(dirname "$0")" && pwd)
WORK=${WORK:-$PWD/build}
mkdir -p "$WORK"
SYSROOT=$(cd "$SYSROOT" && pwd) WORK=$(cd "$WORK" && pwd)
export BIN SYSROOT WORK NO_CXX
sh "$here/scripts/build-libs.sh"
# Turbo Vision is only for the models with far code. MODELS is for the
# other libraries, so the script uses its own default.
if [ -z "$NO_CXX" ] && [ -z "$NO_TVISION" ]; then
  if [ -z "$TVISION_SRC" ]; then
    TVISION_SRC=$WORK/tvision
    rm -rf "$TVISION_SRC"
    sh "$here/tools/fetch-tvision.sh" "$TVISION_SRC"
  fi
  TVISION_SRC=$TVISION_SRC MODELS= sh "$here/scripts/build-tvision.sh"
fi
mkdir -p "$SYSROOT/share/consoleui"
cp "$here/LICENSE" "$SYSROOT/share/consoleui/LICENSE"
cp "$here/docs/license.md" "$SYSROOT/share/consoleui/license.md"
echo "consoleui installed in $SYSROOT"
