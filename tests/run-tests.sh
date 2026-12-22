#!/bin/sh
# Build the tests and the examples of the consoleui libraries for each
# memory model and optimization level, run the tests in emu2 (and the
# <graph.h> test in DOSBox) and report which fail.
#
#   BIN      directory with clang
#   SYSROOT  sysroot with the consoleui libraries (build-sysroot.sh)
#   LD       the linker, for --ld-path (default: omf-ld, next to clang)
#   EMU2     emu2 (default: emu2 on PATH)
#   DOSBOX   DOSBox, for the <graph.h> test (default: build it only)
#   MODELS   memory models (default: tiny small medium compact large huge
#            huge16)
#   OPTS     optimization levels (default: O0 Os O2)
#   NO_CXX   set to skip the C++ examples (for a sysroot without libc++)
#   WORK     build directory (default: ./build-tests)
#
# The tests that read video memory run under script(1), because emu2
# shows video memory only on a terminal.
: "${BIN:?set BIN}" "${SYSROOT:?set SYSROOT}"
EMU2=${EMU2:-emu2}
tests=$(cd "$(dirname "$0")" && pwd)
examples=$tests/../examples
out=${WORK:-$PWD/build-tests}
mkdir -p "$out"
cd "$out" || exit 1
ldflag=${LD:+--ld-path=$LD}
pass=0
fail=0

# Print the clang flags for the memory model $1. huge16 is the huge model
# with a 16-bit size_t, as in Open Watcom.
model_flags() {
  case $1 in
    huge16) echo "-mcmodel=huge -msize-t=16" ;;
    *) echo "-mcmodel=$1" ;;
  esac
}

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
    sed 's/^/    /' "$name.out" | head -20
  fi
}

# build NAME COMMAND...: build NAME.$ext with COMMAND. Return 1 and count
# a failure when the build fails.
build() {
  name=$1
  shift
  if "$@" -o "$name.$ext" >"$name.log" 2>&1; then
    return 0
  fi
  fail=$((fail + 1))
  echo "FAIL $name (build)"
  sed 's/^/    /' "$name.log" | head -20
  return 1
}

# build_only NAME COMMAND...: build NAME.$ext and count a pass when the
# build succeeds. The examples need a display, so they are only built.
build_only() {
  if build "$@"; then pass=$((pass + 1)); fi
}

# script(1) sends Ctrl+D to the program when its standard input ends.
# emu2 reads that key and then shows Ctrl as held down, which changes the
# result of GetKeyState and TranslateAccelerator. A FIFO opened for read
# and write gives a standard input that does not end.
stdin_fifo=$out/stdin.fifo
rm -f "$stdin_fifo"
mkfifo "$stdin_fifo"

# run_screen NAME PATTERN SECONDS: run NAME.$ext in emu2 on a terminal
# and look for PATTERN in its output.
run_screen() {
  check "$1" "$2" sh -c "timeout $3 script -qc '$EMU2 $1.$ext' /dev/null 0<>'$stdin_fifo'"
}

for m in ${MODELS:-tiny small medium compact large huge huge16}; do
  ext=exe
  [ "$m" = tiny ] && ext=com
  for o in ${OPTS:-O0 Os O2}; do
    cc="$BIN/clang --target=i8086-pc-msdos $(model_flags $m) --sysroot=$SYSROOT $ldflag -$o"
    cxx="$BIN/clang++ --target=i8086-pc-msdos $(model_flags $m) --sysroot=$SYSROOT $ldflag -$o"
    # PDCurses. Its screens take about 20 KiB of heap, which a tiny model
    # program does not have.
    if [ "$m" != tiny ]; then
      build "curses-$m-$o" $cc "$tests/curses.c" -lcurses &&
        run_screen "curses-$m-$o" "ALL.*PASSED" 30
      build_only "cursdemo-$m-$o" $cc "$examples/cursdemo.c" -lcurses
    fi
    # <graph.h> draws in VGA modes and reads the pixels back. It runs in
    # DOSBox when DOSBOX is set. Else it is only built.
    if build "msgraph-$m-$o" $cc "$tests/msgraph.c" -lgraph; then
      if [ -n "${DOSBOX:-}" ]; then
        check "msgraph-$m-$o" "ALL PASSED" env DOSBOX="$DOSBOX" sh "$tests/../tools/dosbox-run.sh" "msgraph-$m-$o.$ext"
      else
        pass=$((pass + 1))
      fi
    fi
    build_only "bgidemo-$m-$o" $cc "$examples/bgidemo.c" -lgraph
    build_only "fgdemo-$m-$o" $cc "$examples/fgdemo.c" -lgraph
    # The CXL demo's code is over 64 KB with far data pointers, so it
    # needs near data with near code (small) or far code.
    case $m in
      tiny | compact) ;;
      *) build_only "cxldemo-$m-$o" $cc "$examples/cxldemo.c" -lcxl ;;
    esac
    # The CXL self-test puts its own keys in the buffer and reads the
    # screen back.
    build "cxl-$m-$o" $cc "$tests/cxl.c" -lcxl &&
      run_screen "cxl-$m-$o" "PASSED" 30
    if [ -z "$NO_CXX" ]; then
      build_only "tuidemo-$m-$o" $cxx "$examples/tuidemo.cpp" -ltui
      # Turbo Vision is only in the models with far code.
      case $m in
        medium | large | huge*)
          if [ -f "$SYSROOT/lib/$m/libtvision.a" ]; then
            build_only "tvhello-$m-$o" $cxx "$examples/tvhello.cpp" -ltvision
          fi
          ;;
      esac
    fi
    # The character window system is about 40K of code. It fits with a
    # program in a near-code model only in small, with optimization, and
    # in the far-code models everywhere.
    case $m-$o in
      small-Os | medium-* | large-* | huge-* | huge16-*)
        build "cwin-$m-$o" $cc "$tests/cwin.c" -lcwin &&
          run_screen "cwin-$m-$o" "ALL PASSED" 60
        build_only "cwdemo-$m-$o" $cc "$examples/cwdemo.c" -lcwin
        ;;
    esac
  done
done
echo "$pass passed, $fail failed"
[ "$fail" = 0 ]
