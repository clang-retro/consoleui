---
hide:
  - navigation
---

# consoleui

Full-screen libraries for 16-bit DOS programs made with clang-retro:
graphics in the style of Borland C++, Microsoft C and Fastgraph, PDCurses,
text-mode windows, CXL and Turbo Vision. The clang-retro toolchain package
has them in its DOS sysroot.

```sh
clang --config=dos.cfg -Os demo.c -lgraph -o demo.exe
clang --config=dos.cfg -mcmodel=medium -Os app.c -lcwin -o app.exe
clang++ --config=dos.cfg -mcmodel=large -Os app.cpp -ltvision -o app.exe
```

<div class="grid cards" markdown>

-   :material-monitor-screenshot: **The libraries**

    ---

    BGI graphics, `<graph.h>`, Fastgraph, curses, a text-mode Windows
    API and a C++ toolkit: [the libraries](libraries.md).

-   :material-application-outline: **Old programs**

    ---

    [CXL and TCXL](cxl.md), [Turbo Vision](tvision.md) and
    [PDCurses](curses.md).

-   :material-play-box-outline: **Try the examples**

    ---

    [Run the examples in DOSBox](running.md).

-   :material-hammer-wrench: **Build it yourself**

    ---

    [Build the libraries and run the tests](building.md).

</div>

<figure markdown>
![The CXL demo, built with clang-retro, running in DOSBox](images/cxldemo-tour.png){ width="640" }
<figcaption>The CXL demo program, built with clang-retro, in DOSBox.</figcaption>
</figure>
