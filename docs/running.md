# Running the examples in DOSBox

Set `SYSROOT` to a sysroot that has the consoleui libraries, such as
`sysroots/i8086-msdos` in the toolchain package. Each command is from the
root of the repository.

The examples need a real display adapter, so `tests/run-tests.sh` only
builds them. To look at them, build them and run them in DOSBox:

```sh
clang --target=i8086-pc-msdos --sysroot=$SYSROOT -Os \
    examples/bgidemo.c -lgraph -o out/bgidemo.exe
clang --target=i8086-pc-msdos --sysroot=$SYSROOT -Os \
    examples/fgdemo.c -lgraph -o out/fgdemo.exe
clang --target=i8086-pc-msdos --sysroot=$SYSROOT -mcmodel=medium -Os \
    examples/cwdemo.c -lcwin -o out/cwdemo.exe
clang++ --target=i8086-pc-msdos --sysroot=$SYSROOT -Os \
    examples/tuidemo.cpp -ltui -o out/tuidemo.exe
clang --target=i8086-pc-msdos --sysroot=$SYSROOT -Os \
    examples/cursdemo.c -lcurses -o out/cursdemo.exe
dosbox -c "mount c out" -c "c:" -c "bgidemo"
```

`bgidemo` takes a driver and a mode (the numbers of `<graphics.h>`) and
`fgdemo` a Fastgraph mode number:

| Command | Screen |
| --- | --- |
| `bgidemo` | the best mode found (VGA 640x480 in DOSBox) |
| `bgidemo 1 0` ... `bgidemo 1 4` | CGA 320x200 palettes 0-3, 640x200 |
| `bgidemo 3 0`, `bgidemo 3 1` | EGA 640x200, 640x350 |
| `bgidemo 7 0` | Hercules 720x348 (DOSBox with `machine=hercules`) |
| `bgidemo 11 0` | VGA 320x200, 256 colors |
| `bgidemo 12 1` | VESA 640x480, 256 colors |
| `fgdemo 13`, `fgdemo 18`, `fgdemo 19`, `fgdemo 25` | EGA, VGA, 256-color VGA and VESA |

DOSBox's `machine=` setting picks the adapter: `cga`, `ega`, `hercules`,
`vgaonly` or `svga_s3` (the default, with VESA). A screenshot is Ctrl+F5.

`tuidemo` runs in 80x25 text mode on any adapter. With the keyboard: F10
or Alt and a letter for the menus, F6 for the next window, F5 to zoom,
Alt+F3 to close, Tab between the controls of a dialog. The mouse works
when DOSBox has captured it (click in its window): drag a title bar to
move a window, its bottom right corner to resize it.

`cursdemo` shows the curses colors, panels sliding over each other, the
line drawing characters and the name of each key pressed. Up and Down
choose a page, Enter opens it and Esc leaves. PDCurses' own demos in
`curses/demos` build the same way (`tuidemo.c` with `tui.c`); the two
largest, `testcurs.c` and `tuidemo.c`, need the medium, large or huge
model:

```sh
clang --target=i8086-pc-msdos --sysroot=$SYSROOT -mcmodel=large -Os \
    curses/demos/testcurs.c -lcurses -o out/testcurs.exe
```

`cwdemo` is a file viewer in Character Windows. It takes a file name.
Alt or F10 opens the menu bar, and Alt and a letter open a menu. F3 opens
the Open dialog. In a dialog, Tab and Shift+Tab move between the items,
the arrows move in a group of radio buttons, Enter pushes the default
button and Esc cancels. The Window menu shows two overlapping windows.
Drag the title of a window to move it, and drag its bottom right corner
to change its size. Alt+F4 stops the program.

`cxl.c` tests the CXL compatible library (`-lcxl`): strings, overlapping
windows, menus, a form, pick lists and the TCXL names. It types its own
keys with `kbput()` and reads the screen back, so `run-tests.sh` runs it
in emu2 under `script(1)`. `examples/cxldemo.c` is
only built; to try it, copy `cxldemo.hlp` next to it as `CXLDEMO.HLP`:

```sh
clang --target=i8086-pc-msdos --sysroot=$SYSROOT -Os \
    examples/cxldemo.c -lcxl -o out/cxldemo.exe
cp examples/cxldemo.hlp out/CXLDEMO.HLP
dosbox -c "mount c out" -c "c:" -c "cxldemo"
```

`cxldemo /tour` types the keys that open the address form and fill in
part of it.
