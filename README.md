# consoleui

[![built with clang-retro](https://clang-retro.github.io/assets/brand/badges/built-with.svg)](https://clang-retro.github.io/)
[![target: MS-DOS](https://clang-retro.github.io/assets/brand/badges/msdos.svg)](https://clang-retro.github.io/consoleui/)

consoleui has the full-screen libraries for 16-bit DOS programs made with
the [clang-retro toolchain](https://github.com/clang-retro/llvm):
BGI, Microsoft C and Fastgraph graphics, PDCurses, Character Windows
(`cwin`, the CW or COW interface), a C++ window toolkit (`tui`), CXL and
TCXL, and Turbo Vision.
They work in all memory models that have space for them. The toolchain
package has them in its DOS sysroot.

The text-mode libraries also work in Linux and macOS terminals. Refer to
[docs/terminals.md](docs/terminals.md).

## Quick start

```sh
clang --config=dos.cfg -Os demo.c -lgraph -o demo.exe
clang --config=dos.cfg -mcmodel=small -Os menu.c -lcurses -o menu.exe
```

## Documentation

- [The libraries](docs/libraries.md)
- [Character Windows](docs/cwin.md)
- [Building and testing](docs/building.md)
- [Linux and macOS terminals](docs/terminals.md)
- [Documentation site](https://clang-retro.github.io/consoleui/)

## License

Apache License v2.0 with LLVM Exceptions. PDCurses is in the public
domain, and Turbo Vision is under the MIT license. Refer to
[docs/license.md](docs/license.md).
