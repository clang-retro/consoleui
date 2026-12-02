/* The terminal layer of consoleui for POSIX systems (Linux and others).
 *
 * The DOS libraries write screen cells (a code page 437 character in the
 * low byte, a text attribute in the high byte) to video memory and read
 * the keyboard through the BIOS. On a POSIX terminal, this layer does the
 * same work: it keeps a screen of cells, sends the cells that changed to
 * the terminal with ANSI escape sequences, and changes the terminal's key
 * sequences and mouse reports into BIOS key codes and mouse events.
 *
 * Only one screen exists. The libraries that use it (cwin, tui, CXL and
 * PDCurses) share it.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#ifndef CONSOLEUI_TERM_H
#define CONSOLEUI_TERM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The BIOS shift flags of cui_term_shift. */
#define CUI_SHIFT 0x02
#define CUI_CTRL  0x04
#define CUI_ALT   0x08

/* The mouse buttons of cui_term_mouse. */
#define CUI_LEFT  1
#define CUI_RIGHT 2

/* Open the terminal: raw input, the alternate screen, mouse reports. Set
 * *cols and *rows to the size of the screen. Return 0 on success, or -1
 * when standard input or output is not a terminal. A second call only
 * sets the size. */
int cui_term_open(int *cols, int *rows);

/* Put the terminal back as it was before cui_term_open. The layer also
 * does this at exit. */
void cui_term_close(void);

/* Return 1 when the terminal is open. */
int cui_term_isopen(void);

/* Return the screen: rows * cols cells, row by row. A cell is
 * attribute << 8 | character, as in DOS video memory. Writes go to the
 * terminal at the next cui_term_flush. */
uint16_t *cui_term_screen(void);

/* Send the cells that changed to the terminal. Put the cursor at column
 * x, row y (from 0), or hide it when the position is not on the screen. */
void cui_term_flush(int x, int y);

/* Return the cell at column x, row y that the last flush sent to the
 * terminal. The tests use it as DOS tests read video memory. */
uint16_t cui_term_shown(int x, int y);

/* Return 1 when a key is ready. Flushes the screen first. */
int cui_term_keyready(void);

/* Return the next key as a BIOS key code: scan code << 8 | character.
 * Wait for it when no key is ready. Flushes the screen first. */
uint16_t cui_term_getkey(void);

/* Put a key at the end of the key queue, as a key from the terminal.
 * Return 0, or -1 when the queue is full. */
int cui_term_putkey(uint16_t key);

/* Remove all keys from the key queue. */
void cui_term_clearkeys(void);

/* Return the BIOS shift flags (CUI_SHIFT, CUI_CTRL, CUI_ALT) of the last
 * key that cui_term_getkey returned. A terminal does not report a shift
 * key by itself, so the flags go back to 0 a short time after that key. */
unsigned cui_term_shift(void);

/* Return 1 when the terminal sends mouse reports. */
int cui_term_hasmouse(void);

/* Read the mouse: set *x and *y to the cell under it and return the
 * buttons that are down (CUI_LEFT, CUI_RIGHT). */
unsigned cui_term_mouse(int *x, int *y);

/* Return how many times the mouse button (CUI_LEFT or CUI_RIGHT) went
 * down (release 0) or up (release 1) since the last call for it, as
 * INT 33h functions 5 and 6 do. Set *x and *y to the cell of the last
 * such event. */
unsigned cui_term_mousecount(unsigned button, int release, int *x, int *y);

/* Return the BIOS clock: 18.2 ticks each second. */
uint32_t cui_term_ticks(void);

/* Wait for input, for at most ms milliseconds. Flushes the screen first.
 * Use it when the program has nothing to do. */
void cui_term_idle(int ms);

/* Ring the terminal's bell. */
void cui_term_beep(void);

#ifdef __cplusplus
}
#endif

#endif
