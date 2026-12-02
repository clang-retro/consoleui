#!/bin/sh
# Build the tests and the examples of the consoleui libraries for a POSIX
# terminal, run the tests in a pseudo-terminal of 80 columns and 25 rows
# and report which fail.
#
#   PREFIX   install directory of scripts/build-posix.sh (argument 1)
#   CC       C compiler (default: cc)
#   CXX      C++ compiler (default: c++)
#   CFLAGS   more compiler flags (default: -O2)
#   NO_RUN   set to only build (for a cross compiler)
#   NO_CXX   set to skip the C++ example
#   WORK     build directory (default: ./build-posix-tests)
#
# The tests run under script(1), which gives them a terminal. The tests
# read back the cells that the terminal layer sent to the terminal.
PREFIX=${1:?usage: run-posix-tests.sh PREFIX}
PREFIX=$(cd "$PREFIX" && pwd)
tests=$(cd "$(dirname "$0")" && pwd)
root=$tests/..
CC=${CC:-cc}
CXX=${CXX:-c++}
CFLAGS=${CFLAGS:--O2}
out=${WORK:-$PWD/build-posix-tests}
mkdir -p "$out"
cd "$out" || exit 1
cflags="$CFLAGS -I$PREFIX/include -I$root/term"
libs="-L$PREFIX/lib"
pass=0
fail=0

# check NAME PATTERN COMMAND...: run COMMAND and count a pass when it
# succeeds and its output has PATTERN. Show the output when it fails.
check() {
  name=$1 pattern=$2
  shift 2
  if "$@" >"$name.out" 2>&1 && grep -q -- "$pattern" "$name.out"; then
    pass=$((pass + 1))
  else
    fail=$((fail + 1))
    echo "FAIL $name"
    sed 's/^/    /' "$name.out" | tail -20
  fi
}

# build NAME COMMAND...: build NAME with COMMAND. Return 1 and count a
# failure when the build fails.
build() {
  name=$1
  shift
  if "$@" -o "$name" >"$name.log" 2>&1; then
    return 0
  fi
  fail=$((fail + 1))
  echo "FAIL $name (build)"
  sed 's/^/    /' "$name.log" | head -20
  return 1
}

# build_only NAME COMMAND...: build NAME and count a pass when the build
# succeeds. The examples need a person at the keyboard, so they are only
# built.
build_only() {
  if build "$@"; then pass=$((pass + 1)); fi
}

# script(1) sends Ctrl+D to the program when its standard input ends. A
# FIFO opened for read and write gives a standard input that does not end.
stdin_fifo=$out/stdin.fifo
rm -f "$stdin_fifo"
mkfifo "$stdin_fifo"

# run_screen NAME PATTERN SECONDS: run NAME on an 80 by 25 terminal and
# look for PATTERN in its output.
run_screen() {
  if [ -n "${NO_RUN:-}" ]; then
    pass=$((pass + 1))
    return
  fi
  check "$1" "$2" sh -c "timeout $3 script -qec 'stty rows 25 cols 80; TERM=xterm ./$1' /dev/null 0<>'$stdin_fifo'"
}

build "curses" $CC $cflags "$tests/curses.c" $libs -lcurses &&
  run_screen curses "ALL PASSED" 30
build "cwin" $CC $cflags "$tests/cwin.c" $libs -lcwin &&
  run_screen cwin "ALL PASSED" 60
build "cxl" $CC $cflags "$tests/cxl.c" $libs -lcxl &&
  run_screen cxl "PASSED" 30
build_only cursdemo $CC $cflags "$root/examples/cursdemo.c" $libs -lcurses
build_only cwdemo $CC $cflags "$root/examples/cwdemo.c" $libs -lcwin
build_only cxldemo $CC $cflags "$root/examples/cxldemo.c" $libs -lcxl
if [ -z "${NO_CXX:-}" ]; then
  build_only tuidemo $CXX $cflags "$root/examples/tuidemo.cpp" $libs -ltui
  # Turbo Vision, when scripts/build-tvision-posix.sh installed it.
  if [ -f "$PREFIX/lib/libtvision.a" ]; then
    build_only tvhello $CXX $cflags "$root/examples/tvhello.cpp" $libs -ltvision -lncursesw
  fi
fi
echo "$pass passed, $fail failed"
[ "$fail" = 0 ]
