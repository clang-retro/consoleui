# consoleui

[![built with clang-retro](https://clang-retro.github.io/assets/brand/badges/built-with.svg)](https://clang-retro.github.io/)
[![target: MS-DOS](https://clang-retro.github.io/assets/brand/badges/msdos.svg)](https://clang-retro.github.io/consoleui/)

consoleui has the full-screen libraries for 16-bit DOS programs made
with [clang-retro](https://github.com/clang-retro/llvm). It has BGI,
Microsoft C and Fastgraph graphics, PDCurses, Character Windows, a C++
window toolkit, CXL and TCXL, and Turbo Vision. The libraries work in
all memory models that have space for them. The text-mode libraries
also work in Linux and macOS terminals. The DOS sysroot of the
toolchain package includes them.

## Get started

- [The libraries and how to link them](docs/libraries.md)
- [Linux and macOS terminals](docs/terminals.md)

## Documentation

- [Character Windows](docs/cwin.md)
- [Building and testing](docs/building.md)
- [Documentation site](https://clang-retro.github.io/consoleui/)

## License

Apache License v2.0 with LLVM Exceptions. PDCurses is in the public
domain, and Turbo Vision is under the MIT license. Refer to
[docs/license.md](docs/license.md).
