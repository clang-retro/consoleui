/* PDCurses */

/* The terminal port of PDCurses for consoleui: PDCurses on the terminal
 * layer of term/term.h, with the code page 437 characters and the BIOS
 * keys of the DOS port.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#ifndef PDCTERM_H
#define PDCTERM_H

#include <curspriv.h>
#include <string.h>

#include "term.h"

/* The PC color of each curses color (pdcscrn.c). */
extern short pdc_curstoreal[16];

#endif
