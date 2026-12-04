/* The built-in screen, keyboard and mouse driver of Character Windows:
 * video memory, the BIOS and INT 33h on DOS; the terminal layer on POSIX.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#ifndef __MSDOS__
#include "term.h"
#include <sys/ioctl.h>
#include <unistd.h>
#endif
#include <stdlib.h>
#include <string.h>

int cw_cols = 80, cw_rows = 25;
uint16_t *cw_buf;
BYTE cw_inited;
BYTE cw_mouse;
BYTE cw_mouseOn = 1;
int cw_mx = -1, cw_my = -1;
WORD cw_mouseAnd = 0xffff, cw_mouseXor = 0x7700;
BYTE cw_swapButtons;
WORD cw_dblTime = 8;
BYTE cw_mono;

static BYTE mbuttons;
static DWORD lastClick;
static int lastX = -1, lastY;

/* Make the press, release and move events from a new mouse state. */
static int
mouseEvent(struct cwev *e, int x, int y, BYTE b)
{
    if (cw_swapButtons)
        b = (BYTE)((b & ~3) | ((b & 1) << 1) | ((b & 2) >> 1));
    e->x = x;
    e->y = y;
    e->buttons = b;
    if (b && !mbuttons) {
        DWORD now = cw_ticks32();
        e->type = EV_DOWN;
        e->dbl = x == lastX && y == lastY && now - lastClick <= cw_dblTime;
        lastClick = now;
        lastX = e->dbl ? -1 : x;
        lastY = y;
    } else if (!b && mbuttons) {
        e->type = EV_UP;
        e->buttons = mbuttons;
    } else if (x != cw_mx || y != cw_my) {
        e->type = EV_MOVE;
    }
    mbuttons = b;
    cw_mx = x;
    cw_my = y;
    return e->type != EV_NONE;
}

#ifdef __MSDOS__

static uint16_t vseg;
static uint16_t *shown;  /* what is in video memory */
static uint16_t *saved;  /* the screen before cw_hwinit */
static uint16_t savedCursor, savedShape;
static BYTE savedMode, savedRows;
static BYTE cursorOn = 1, cursorBlock;
static BYTE altDown, altAlone;

typedef volatile uint8_t __far *bptr;
typedef volatile uint16_t __far *wptr;

/* Read a byte of the BIOS data area. */
static uint8_t bda8(unsigned off) { return *(bptr)(((uint32_t)0x40 << 16) | off); }
/* Read a word of the BIOS data area. */
static uint16_t bda16(unsigned off) { return *(wptr)(((uint32_t)0x40 << 16) | off); }
/* The far address of cell i of video memory. */
static wptr video(unsigned i) { return (wptr)(((uint32_t)vseg << 16) | (uint16_t)(i * 2)); }

/* Call the video BIOS. */
static uint16_t
int10(uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx)
{
    __asm__ __volatile__("pushw %%bp\n\tint $0x10\n\tpopw %%bp"
                         : "+a"(ax), "+b"(bx), "+c"(cx), "+d"(dx)
                         :
                         : "si", "di", "memory", "cc");
    return ax;
}

/* Call the mouse driver. */
static void
int33(uint16_t *ax, uint16_t *bx, uint16_t *cx, uint16_t *dx)
{
    uint16_t a = *ax, b = *bx, c = *cx, d = *dx;
    __asm__ __volatile__("pushw %%bp\n\tint $0x33\n\tpopw %%bp"
                         : "+a"(a), "+b"(b), "+c"(c), "+d"(d)
                         :
                         : "si", "di", "memory", "cc");
    *ax = a;
    *bx = b;
    *cx = c;
    *dx = d;
}

/* Call the mouse driver with ax, cx and dx. */
static void
mouse(uint16_t ax, uint16_t cx, uint16_t dx)
{
    uint16_t bx = 0;
    int33(&ax, &bx, &cx, &dx);
}

/* Return 1 when the display is EGA or VGA (INT 10h AH=12h BL=10h). */
static int
isEgaVga(void)
{
    uint16_t bx = 0x10;
    uint16_t ax = 0x1200, cx = 0, dx = 0;
    __asm__ __volatile__("pushw %%bp\n\tint $0x10\n\tpopw %%bp"
                         : "+a"(ax), "+b"(bx), "+c"(cx), "+d"(dx)
                         :
                         : "si", "di", "memory", "cc");
    return (bx & 0xff) != 0x10;
}

/* Fill *pinst for a mode: 0 the current text mode, 1 80x25 color, 2 80x43
 * or 80x50 color (EGA and VGA). Return 0 when the mode does not exist. */
int
cw_hwquery(INST *pinst, WORD imode)
{
    memset(pinst, 0, sizeof *pinst);
    pinst->imode = imode;
    uint8_t mode = cw_inited ? savedMode : (bda8(0x49) & 0x7f);
    int mono = mode == 7;
    switch (imode) {
    case 0: {
        int cols = bda16(0x4a), last = bda8(0x84);
        pinst->axMac = (BYTE)((cols >= 40 && cols <= 132) ? cols : 80);
        pinst->ayMac = (BYTE)((last >= 24 && last < 100) ? last + 1 : 25);
        pinst->finst = finstText | finstAvailable | (mono ? finstMonochrome : 0);
        break;
    }
    case 1:
        pinst->axMac = 80;
        pinst->ayMac = 25;
        pinst->finst = finstText | (mono ? 0 : finstAvailable);
        break;
    case 2:
        pinst->axMac = 80;
        pinst->ayMac = isEgaVga() && bda8(0x89) & 0x10 ? 50 : 43;
        pinst->finst = finstText | (!mono && isEgaVga() ? finstAvailable : 0);
        break;
    default:
        return 0;
    }
    pinst->coMac = mono ? 2 : 16;
    pinst->inft.dxChar = 8;
    pinst->inft.dyChar = pinst->ayMac > 25 ? 8 : (mono ? 14 : 16);
    return 1;
}

/* Open the screen in mode imode: save it, set the mode, make the buffers,
 * find the mouse. Return 0 on failure. */
int
cw_hwinit(WORD imode)
{
    if (cw_inited)
        return 1;
    savedMode = bda8(0x49) & 0x7f;
    savedRows = (BYTE)(bda8(0x84) + 1);
    savedCursor = bda16(0x50 + 2 * bda8(0x62));
    savedShape = bda16(0x60);
    uint8_t mode = savedMode;
    if (imode == 1 || imode == 2 || (mode != 2 && mode != 3 && mode != 7)) {
        int10(0x0003, 0, 0, 0);
        mode = 3;
        if (imode == 2)
            int10(0x1112, 0, 0, 0); /* the 8x8 font: 43 or 50 rows */
    }
    cw_mono = mode == 7;
    cw_cols = bda16(0x4a);
    if (cw_cols < 40 || cw_cols > 132)
        cw_cols = 80;
    uint8_t last = bda8(0x84);
    cw_rows = (last >= 24 && last < 100) ? last + 1 : 25;
    vseg = (mode == 7 ? 0xb000 : 0xb800) + (bda16(0x4e) >> 4);
    unsigned n = (unsigned)cw_cols * cw_rows;
    free(cw_buf);
    cw_buf = (uint16_t *)calloc(n, 2);
    shown = (uint16_t *)malloc(n * 2);
    saved = (uint16_t *)malloc(n * 2);
    if (!cw_buf)
        return 0;
    for (unsigned i = 0; i < n; i++) {
        uint16_t c = *video(i);
        cw_buf[i] = c;
        if (saved)
            saved[i] = c;
        if (shown)
            shown[i] = c;
    }
    /* Bright backgrounds instead of blinking. */
    int10(0x1003, 0, 0, 0);
    wptr vec = (wptr)(uint32_t)(0x33 * 4);
    cw_mouse = 0;
    if (vec[0] || vec[1]) {
        uint16_t ax = 0, bx = 0, cx = 0, dx = 0;
        int33(&ax, &bx, &cx, &dx);
        if (ax == 0xffff) {
            cw_mouse = 1;
            mouse(7, 0, (uint16_t)((cw_cols - 1) * 8));
            mouse(8, 0, (uint16_t)((cw_rows - 1) * 8));
            mouse(4, (uint16_t)(cw_cols / 2 * 8), (uint16_t)(cw_rows / 2 * 8));
            cw_mx = cw_cols / 2;
            cw_my = cw_rows / 2;
        }
    }
    cw_inited = 1;
    return 1;
}

/* Close the screen: clear it or put back the old cells, the old mode and
 * the cursor. */
void
cw_hwend(BOOL fClear)
{
    if (!cw_inited)
        return;
    unsigned n = (unsigned)cw_cols * cw_rows;
    uint8_t mode = bda8(0x49) & 0x7f;
    if (mode != savedMode || (BYTE)(bda8(0x84) + 1) != savedRows) {
        int10(savedMode, 0, 0, 0);
        n = 0;
    }
    for (unsigned i = 0; i < n; i++)
        *video(i) = fClear || !saved ? 0x0720 : saved[i];
    int10(0x1003, 1, 0, 0);
    int10(0x0100, 0, savedShape, 0);
    int10(0x0200, (uint16_t)bda8(0x62) << 8, 0, fClear ? 0 : savedCursor);
    free(saved);
    free(shown);
    saved = shown = 0;
    cw_inited = 0;
}

/* Send the cells that changed to video memory and put the cursor at
 * (curx, cury), or hide it when that is off the screen. */
void
cw_flush(int curx, int cury)
{
    unsigned n = (unsigned)cw_cols * cw_rows;
    unsigned m = cw_mouse && cw_mouseOn && cw_mx >= 0 && cw_mx < cw_cols && cw_my >= 0 &&
                         cw_my < cw_rows
                     ? (unsigned)(cw_my * cw_cols + cw_mx)
                     : n;
    for (unsigned i = 0; i < n; i++) {
        uint16_t c = cw_buf[i];
        if (i == m)
            c = (uint16_t)((c & cw_mouseAnd) ^ cw_mouseXor);
        if (!shown || shown[i] != c) {
            *video(i) = c;
            if (shown)
                shown[i] = c;
        }
    }
    if (curx >= 0 && curx < cw_cols && cury >= 0 && cury < cw_rows) {
        int10(0x0200, (uint16_t)bda8(0x62) << 8, 0, (uint16_t)(cury << 8 | curx));
        if (!cursorOn) {
            cw_cursorshape(cursorBlock);
            cursorOn = 1;
        }
    } else if (cursorOn) {
        int10(0x0100, 0, 0x2000, 0);
        cursorOn = 0;
    }
}

/* Send every cell again on the next flush. */
void
cw_flushall(void)
{
    if (shown)
        memset(shown, 0xff, (size_t)cw_cols * cw_rows * 2);
}

/* Set a block cursor or an underline cursor. */
void
cw_cursorshape(BOOL fBlock)
{
    cursorBlock = (BYTE)fBlock;
    uint16_t shape = fBlock ? 0x0007 : (cw_mono ? 0x0b0c : 0x0607);
    int10(0x0100, 0, shape, 0);
}

/* Return the BIOS clock (18.2 ticks each second). */
DWORD
cw_ticks32(void)
{
    return *(volatile uint32_t __far *)(((uint32_t)0x40 << 16) | 0x6c);
}

/* Return 1 when a key is in the BIOS buffer. */
static BYTE
keyReady(void)
{
    uint16_t ax = 0x1100, flags;
    __asm__ __volatile__("int $0x16\n\tpushfw\n\tpopw %1" : "+a"(ax), "=r"(flags) : : "cc");
    return !(flags & 0x40);
}

/* Call the keyboard BIOS. */
static uint16_t
int16(uint16_t ax)
{
    __asm__ __volatile__("int $0x16" : "+a"(ax) : : "cc");
    return ax;
}

/* Return the BIOS shift flags. */
BYTE cw_shiftflags(void) { return bda8(0x17); }

/* Set the lock bits (0x10 scroll, 0x20 num, 0x40 caps) of the shift
 * flags. */
void
cw_setlocks(BYTE locks)
{
    bptr p = (bptr)(((uint32_t)0x40 << 16) | 0x17);
    *p = (uint8_t)((*p & ~0x70) | (locks & 0x70));
}

/* Get the next key or mouse event into *e. Return 0 when none waits. */
int
cw_poll(struct cwev *e)
{
    memset(e, 0, sizeof *e);
    BYTE sh = cw_shiftflags();
    e->shift = sh;
    if (keyReady()) {
        e->type = EV_KEY;
        e->key = int16(0x1000);
        if ((e->key & 0xff) == 0xe0 && (e->key >> 8))
            e->key &= 0xff00;
        altAlone = 0;
        return 1;
    }
    /* Alt pressed and released with no key between: the menu key. */
    if (sh & 0x08) {
        if (!altDown)
            altAlone = 1;
        altDown = 1;
    } else if (altDown) {
        altDown = 0;
        if (altAlone) {
            altAlone = 0;
            e->type = EV_ALTTAP;
            return 1;
        }
    }
    if (!cw_mouse)
        return 0;
    uint16_t ax = 3, bx = 0, cx = 0, dx = 0;
    int33(&ax, &bx, &cx, &dx);
    if (bx & 3)
        altAlone = 0;
    return mouseEvent(e, cx / 8, dx / 8, (BYTE)(bx & 3));
}

/* Give the time slice away while there is nothing to do. */
void
cw_idle(void)
{
    __asm__ __volatile__("int $0x28" : : : "memory");
    uint16_t ax = 0x1680;
    __asm__ __volatile__("int $0x2f" : "+a"(ax) : : "memory", "cc");
}

/* Ring the bell (the BIOS teletype beeps for BEL). */
void cw_beep(void) { int10(0x0e07, 0, 0, 0); }

/* Click the speaker: move the cone once. */
void
cw_click(void)
{
    uint8_t v;
    __asm__ __volatile__("inb $0x61, %0" : "=a"(v));
    __asm__ __volatile__("outb %0, $0x61" : : "a"((uint8_t)((v & 0xfc) | 2)));
    __asm__ __volatile__("outb %0, $0x61" : : "a"((uint8_t)(v & 0xfc)));
}

/* Save (fn 0x16) or restore (fn 0x17) the mouse driver state into lpb,
 * or return its size (fn 0x15). */
WORD
cw_mousestate(int fn, BYTE FAR *lpb)
{
    if (!cw_mouse)
        return 0;
    uint16_t ax = (uint16_t)fn, bx = 0, cx = 0, dx = 0;
    if (fn == 0x15) {
        int33(&ax, &bx, &cx, &dx);
        return bx;
    }
    uint32_t a = (uint32_t)lpb;
    uint16_t es = (uint16_t)(a >> 16), off = (uint16_t)a;
    __asm__ __volatile__("pushw %%es\n\tmovw %4, %%es\n\tpushw %%bp\n\tint $0x33\n\tpopw %%bp\n\t"
                         "popw %%es"
                         : "+a"(ax), "+b"(bx), "+c"(cx), "+d"(off), "+D"(es)
                         :
                         : "si", "memory", "cc");
    return 1;
}

/* Set the double speed threshold of the mouse. */
void
cw_mousespeed(WORD mps)
{
    if (cw_mouse)
        mouse(0x13, 0, mps);
}

#else /* POSIX: the terminal layer of term/term.h. */

/* Fill *pinst for mode 0, the terminal. Return 0 for other modes. */
int
cw_hwquery(INST *pinst, WORD imode)
{
    memset(pinst, 0, sizeof *pinst);
    if (imode != 0)
        return 0;
    int cols = 80, rows = 25;
    if (cw_inited) {
        cols = cw_cols;
        rows = cw_rows;
    } else {
#ifdef TIOCGWINSZ
        struct winsize ws;
        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col && ws.ws_row) {
            cols = ws.ws_col;
            rows = ws.ws_row;
        }
#endif
    }
    pinst->axMac = (BYTE)(cols > 255 ? 255 : cols);
    pinst->ayMac = (BYTE)(rows > 255 ? 255 : rows);
    pinst->finst = finstText | finstAvailable;
    pinst->coMac = 16;
    return 1;
}

/* Open the terminal and make the screen buffer. */
int
cw_hwinit(WORD imode)
{
    (void)imode;
    if (cw_inited)
        return 1;
    if (cui_term_open(&cw_cols, &cw_rows) != 0)
        return 0;
    if (cw_cols > 255)
        cw_cols = 255;
    if (cw_rows > 255)
        cw_rows = 255;
    free(cw_buf);
    cw_buf = (uint16_t *)calloc((size_t)cw_cols * cw_rows, 2);
    if (!cw_buf)
        return 0;
    for (int i = 0; i < cw_cols * cw_rows; i++)
        cw_buf[i] = 0x0720;
    cw_mouse = (BYTE)cui_term_hasmouse();
    /* No mouse cell is drawn: the terminal shows its own pointer. */
    cw_mx = cw_my = -1;
    cw_inited = 1;
    return 1;
}

/* Put the terminal back as it was. */
void
cw_hwend(BOOL fClear)
{
    (void)fClear;
    if (!cw_inited)
        return;
    cui_term_close();
    cw_inited = 0;
}

/* Copy the buffer to the terminal and put the cursor at (curx, cury). */
void
cw_flush(int curx, int cury)
{
    memcpy(cui_term_screen(), cw_buf, (size_t)cw_cols * cw_rows * 2);
    cui_term_flush(curx, cury);
}

/* The terminal layer sends only changes; nothing to do. */
void cw_flushall(void) {}

/* Terminals have one cursor shape here. */
void cw_cursorshape(BOOL fBlock) { (void)fBlock; }

/* Return the clock in BIOS ticks. */
DWORD cw_ticks32(void) { return (DWORD)cui_term_ticks(); }

/* Return the shift flags of the last key. */
BYTE cw_shiftflags(void) { return (BYTE)cui_term_shift(); }

/* Terminals have no lock lights to set. */
void cw_setlocks(BYTE locks) { (void)locks; }

/* Get the next key or mouse event into *e. Return 0 when none waits. */
int
cw_poll(struct cwev *e)
{
    memset(e, 0, sizeof *e);
    if (cui_term_keyready()) {
        e->type = EV_KEY;
        e->key = cui_term_getkey();
        e->shift = (BYTE)cui_term_shift();
        return 1;
    }
    if (!cw_mouse)
        return 0;
    int x, y;
    BYTE b = (BYTE)cui_term_mouse(&x, &y);
    return mouseEvent(e, x, y, b);
}

/* Wait a short time for input. */
void cw_idle(void) { cui_term_idle(10); }

/* Ring the terminal bell. */
void cw_beep(void) { cui_term_beep(); }

/* Terminals have no click. */
void cw_click(void) {}

/* There is no mouse driver state on a terminal. */
WORD
cw_mousestate(int fn, BYTE FAR *lpb)
{
    (void)fn;
    (void)lpb;
    return 0;
}

/* There is no mouse speed on a terminal. */
void cw_mousespeed(WORD mps) { (void)mps; }

#endif
