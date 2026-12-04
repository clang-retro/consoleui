/* The insides of Character Windows.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#ifndef CW_LOCAL_H
#define CW_LOCAL_H

#include "cwindows.h"
#include "csdm.h"
#include <stdint.h>

/* A private message: the mouse button is still down (auto-repeat). */
#define WM_CWREPEAT 0x03ff

/* ---- hw.c: the screen, keyboard and mouse driver. ---- */

enum { EV_NONE, EV_KEY, EV_DOWN, EV_UP, EV_MOVE, EV_ALTTAP };

/* Raw input. */
struct cwev {
    BYTE type;
    BYTE shift;   /* BIOS shift flags */
    BYTE buttons; /* 1 left, 2 right */
    BYTE dbl;
    WORD key;     /* BIOS key: scan << 8 | character */
    int x, y;
};

extern int cw_cols, cw_rows;
extern uint16_t *cw_buf;
extern BYTE cw_inited;    /* the screen is open */
extern BYTE cw_mouse;     /* a mouse is present */
extern BYTE cw_mouseOn;   /* FEnableMouse */
extern int cw_mx, cw_my;
extern WORD cw_mouseAnd, cw_mouseXor;
extern BYTE cw_swapButtons;
extern WORD cw_dblTime;
extern BYTE cw_mono;

/* Open the screen in the current text mode (or mode imode on DOS). */
int cw_hwinit(WORD imode);
/* Close the screen; clear it, or put back what was there. */
void cw_hwend(BOOL fClear);
/* Send the cells that changed to the screen, and the cursor. */
void cw_flush(int curx, int cury);
/* Send all cells to the screen again. */
void cw_flushall(void);
/* Get one raw input event. Return 0 when none is waiting. */
int cw_poll(struct cwev *e);
/* Wait a short time. */
void cw_idle(void);
/* The clock, in BIOS ticks. */
DWORD cw_ticks32(void);
/* The BIOS shift flags. */
BYTE cw_shiftflags(void);
/* Set the lock bits of the BIOS shift flags. */
void cw_setlocks(BYTE locks);
/* Sound a beep, a click. */
void cw_beep(void);
void cw_click(void);
/* Set the cursor shape. */
void cw_cursorshape(BOOL fBlock);
/* The modes that cw_hwinit knows: fill *pinst, or return 0. */
int cw_hwquery(INST *pinst, WORD imode);
/* Mouse driver calls (DOS). */
WORD cw_mousestate(int fn, BYTE FAR *lpb);
void cw_mousespeed(WORD mps);

/* ---- draw.c: cells, colors and clipping. ---- */

/* A rectangle in screen cells, with ints (can be off the screen). */
typedef struct {
    int l, t, r, b;
} CWRC;

extern BYTE cw_rgca[isaMax];
extern WORD *cw_rgpca[isaMax];
extern BYTE cw_dirty;

/* Set the default colors (color or monochrome). */
void cw_defcolors(void);
/* The text attribute of an ISA. */
BYTE cw_ca(WORD di);
/* Put one cell, with the draw mode of di, clipped to *pc and to the
 * windows over pwnd (when pwnd has WS_CLIPOUT). */
void cw_put(PWND pwnd, const CWRC *pc, int ax, int ay, BYTE ch, WORD di);
/* Fill a rectangle of cells. */
void cw_fill(PWND pwnd, const CWRC *pc, int ax, int ay, int dx, int dy, BYTE ch, WORD di);
/* Draw text. With diHot != 0, the character after a '&' is in diHot and
 * the '&' is not shown. Return the number of cells. */
int cw_text(PWND pwnd, const CWRC *pc, int ax, int ay, const char *s, int n, WORD di, WORD diHot);
/* Draw a box with a BOX. */
void cw_box(PWND pwnd, const CWRC *pc, int ax, int ay, int dx, int dy, const BOX *pbox, WORD diTop,
            WORD diRest);
/* The whole screen as a clip rectangle. */
void cw_screenrc(CWRC *pc);
/* The client area of pwnd as a clip rectangle (the screen for NULL). */
void cw_clientrc(PWND pwnd, CWRC *pc);
/* Copy the cells of a screen rectangle to new memory (LpbAllocWorkFar). */
WORD FAR *cw_save(int ax, int ay, int dx, int dy);
/* Put back cells from cw_save and free the memory. */
void cw_restore(WORD FAR *p, int ax, int ay, int dx, int dy);
/* Draw the shadow of a box at the right and at the bottom. */
void cw_shadow(int ax, int ay, int dx, int dy);
/* The display width of a text with '&' marks. */
int cw_textlen(const char *s);
/* The letter after the first single '&' (upper case), or 0. */
int cw_mnemonic(const char *s);
int cw_upper(int c);

/* ---- wnd.c: the window tree. ---- */

extern PWND cw_pwndRoot;    /* the first root window */
extern PWND cw_pwndFocus;
extern PWND cw_pwndCapture;
extern BYTE cw_fRethink;    /* the clipping table is old */
extern PWND *cw_rgpwndOwner; /* the clipping table: the top window of each cell */

/* Calculate the client area of pwnd from its rectangle and style. */
void cw_calcclient(PWND pwnd);
/* Return the deepest enabled window at (ax, ay), or NULL. */
PWND cw_hit(int ax, int ay);
/* Return TRUE if cell (ax, ay) is visible for pwnd (clipping table). */
int cw_visible(PWND pwnd, int ax, int ay);
/* Make the clipping table again if it is old. */
void cw_rethink(void);
/* Allocate a window (zeroed) with cbCtl bytes of control data. */
PWND cw_newwnd(WORD cbCtl);
/* The position of the hardware cursor (-1 when off). */
void cw_cursorpos(int *px, int *py);

/* ---- msg.c: messages and input. ---- */

/* An input record of the keyboard queue or of the mouse. */
typedef struct {
    WORD message;  /* WM_CHAR, WM_KEYDOWN, WM_KEYUP; 0 for the mouse */
    WPARAM wParam;
    WORD kk;
    BYTE fHooked;  /* came back from the keyboard hook */
    struct cwev ev; /* the mouse event */
} CWIN;

extern VK cw_vkMenu1, cw_vkMenu2;

/* Make the screen right: flush the buffer with the cursor. */
void cw_update(void);
/* Read the hardware into the input queue. */
void cw_pollhw(void);
/* Get the next input record. Return 0 when there is none. */
int cw_getinput(CWIN *pin);
/* Wait for the next input record, in a modal loop. Run RspAppIdle while
 * waiting. Dispatch the posted messages. Return 0 if RspAppIdle returned
 * rspAbort. */
int cw_waitinput(CWIN *pin, WORD cnx, DWORD lParam);
/* Called by cw_waitinput when it is idle, before RspAppIdle (or NULL). */
extern void (*cw_pfnIdle)(void);
/* Send a mouse input record to a window as a mouse message. */
void cw_mousemsg(PWND pwnd, const CWIN *pin);
/* Translate a BIOS key to a WM_CHAR wParam and a KK. */
void cw_keytrans(WORD key, BYTE shift, WPARAM *pw, WORD *pkk);
/* Start or stop the auto-repeat of WM_CWREPEAT to pwnd every ctick ticks. */
void cw_repeat(PWND pwnd, WORD ctick);
/* Read a key for a modal loop: return the WM_CHAR wParam and *pkk, or 0
 * for a mouse record. */
#define CW_ISKEY(pin) ((pin)->message != 0)

/* ---- menu.c ---- */

extern MENUBAR *cw_pmenubar;
extern PWND cw_pwndMenu;
extern BYTE cw_fMenuBar;
/* Handle a key for the menu bar (menu keys and accelerators). Return
 * TRUE if it was used. */
int cw_menukey(const CWIN *pin);
/* Handle a mouse record on the menu bar. Return TRUE if it was used. */
int cw_menumouse(const CWIN *pin);
/* The text of a menu item. */
char *cw_itemtext(MENUITEM *pmi);
/* The items of a menu. */
MENUITEM *cw_items(MENU *pmenu);

/* ---- overlap.c ---- */

extern BYTE cw_fOverlap;
/* Handle a mouse record for overlapping windows. Return TRUE if used. */
extern int (*cw_overlapmouse)(PWND pwnd, const CWIN *pin);

/* ---- Controls. ---- */

/* Notify the parent of a list box. */
void cw_lbnotify(PWND pwnd, WORD lbn, WORD lbr);
/* The scroll bar child of a window, or NULL. */
PWND cw_scrollchild(PWND pwnd, BOOL fVert);

/* ---- sdm.c ---- */

/* Run a message box with the SDM engine. */
WORD cw_mbox(char *szCaption, char **rgsz, int csz, WORD mb);

#endif
