/* The scroll bar window of Character Windows.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <stdlib.h>

/* The scroll action while the mouse button is down. */
static PWND pwndAction;
static WORD sbAction;      /* SB_ code; SB_THUMBTRACK while the thumb moves */
static short posTrack;

/* Return the data of a scroll bar. Allocate it when the window has none. */
static CWSCROLL *
psbOf(PWND pwnd)
{
    if (!pwnd->pvCw) {
        CWSCROLL *p = (CWSCROLL *)calloc(1, sizeof(CWSCROLL));
        if (!p)
            return NULL;
        p->cwk = cwkScroll;
        p->fVert = (pwnd->style & SBS_HORZ) == 0;
        p->ctickRep = 2;
        pwnd->pvCw = p;
    }
    return (CWSCROLL *)pwnd->pvCw;
}

/* Return the length of the scroll bar in cells. */
static int
lengthOf(PWND pwnd, CWSCROLL *psb)
{
    return psb->fVert ? pwnd->arcClient.ayBottom - pwnd->arcClient.ayTop
                      : pwnd->arcClient.axRight - pwnd->arcClient.axLeft;
}

/* Return the cell of the thumb, from 1 to the length - 2. */
static int
thumbOf(PWND pwnd, CWSCROLL *psb)
{
    int track = lengthOf(pwnd, psb) - 2;
    if (track <= 1 || psb->posMax <= psb->posMin)
        return 1;
    long n = (long)(psb->pos - psb->posMin) * (track - 1);
    return 1 + (int)(n / (psb->posMax - psb->posMin));
}

/* Return the position for cell i of the track. */
static short
posOfCell(PWND pwnd, CWSCROLL *psb, int i)
{
    int track = lengthOf(pwnd, psb) - 2;
    if (track <= 1)
        return psb->posMin;
    if (i < 1)
        i = 1;
    if (i > track)
        i = track;
    long n = (long)(i - 1) * (psb->posMax - psb->posMin);
    return (short)(psb->posMin + (n + (track - 1) / 2) / (track - 1));
}

/* Draw the scroll bar. */
static void
paintScroll(PWND pwnd, CWSCROLL *psb)
{
    int n = lengthOf(pwnd, psb);
    int t = thumbOf(pwnd, psb);
    for (int i = 0; i < n; i++) {
        char ch = inch.chScrollbar;
        WORD di = isaScrollbar;
        if (i == 0)
            ch = psb->fVert ? inch.chUpArrow : inch.chLeftArrow;
        else if (i == n - 1)
            ch = psb->fVert ? inch.chDownArrow : inch.chRightArrow;
        else if (i == t && pwnd->fEnabled) {
            ch = inch.chElevator;
            di = isaElevator;
        }
        if (psb->fVert)
            CharOut(pwnd, 0, (RY)i, ch, di);
        else
            CharOut(pwnd, (RX)i, 0, ch, di);
    }
}

/* Send a scroll code to the parent. */
static void
notify(PWND pwnd, CWSCROLL *psb, WORD sb, short pos)
{
    SendMessage(pwnd->pwndParent, psb->fVert ? WM_VSCROLL : WM_HSCROLL, sb, LParamOfScroll(pos, pwnd));
}

/* The window procedure of scroll bars. */
LONG FAR PASCAL
ScrollBarWndProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam)
{
    CWSCROLL *psb = psbOf(pwnd);
    if (!psb)
        return 0;
    int cell = (signed char)(psb->fVert ? HIBYTE(LOWORD(lParam)) : LOBYTE(LOWORD(lParam)));
    switch (message) {
    case WM_PAINT:
        paintScroll(pwnd, psb);
        return 0;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        int n = lengthOf(pwnd, psb), t = thumbOf(pwnd, psb);
        pwndAction = pwnd;
        if (cell == 0)
            sbAction = SB_LINEUP;
        else if (cell >= n - 1)
            sbAction = SB_LINEDOWN;
        else if (cell == t)
            sbAction = SB_THUMBTRACK;
        else
            sbAction = cell < t ? SB_PAGEUP : SB_PAGEDOWN;
        SetCapture(pwnd);
        posTrack = psb->pos;
        if (sbAction != SB_THUMBTRACK) {
            notify(pwnd, psb, sbAction, psb->pos);
            cw_repeat(pwnd, psb->ctickRep);
        }
        return 0;
    }
    case WM_CWREPEAT:
        if (pwndAction == pwnd && sbAction != SB_THUMBTRACK) {
            int t = thumbOf(pwnd, psb);
            if ((sbAction == SB_PAGEUP && cell >= t) || (sbAction == SB_PAGEDOWN && cell <= t))
                return 0;
            notify(pwnd, psb, sbAction, psb->pos);
        }
        return 0;
    case WM_MOUSEMOVE:
        if (pwndAction == pwnd && sbAction == SB_THUMBTRACK) {
            short pos = posOfCell(pwnd, psb, cell);
            if (pos != posTrack) {
                posTrack = pos;
                notify(pwnd, psb, SB_THUMBTRACK, pos);
            }
        }
        return 0;
    case WM_LBUTTONUP:
        if (pwndAction == pwnd) {
            if (sbAction == SB_THUMBTRACK)
                notify(pwnd, psb, SB_THUMBPOSITION, posTrack);
            pwndAction = NULL;
            cw_repeat(NULL, 0);
            ReleaseCapture();
            notify(pwnd, psb, SB_ENDSCROLL, psb->pos);
        }
        return 0;
    }
    (void)wParam;
    return 0;
}

/* Set the scroll position (clamped to the range). Return the old one. */
short
SetScrollPos(PWND pwnd, short pos, BOOL fRedraw)
{
    CWSCROLL *psb = psbOf(pwnd);
    if (!psb)
        return 0;
    short posOld = psb->pos;
    if (pos > psb->posMax)
        pos = psb->posMax;
    if (pos < psb->posMin)
        pos = psb->posMin;
    psb->pos = pos;
    if (fRedraw)
        paintScroll(pwnd, psb);
    return posOld;
}

/* Return the scroll position. */
short
GetScrollPos(PWND pwnd)
{
    CWSCROLL *psb = psbOf(pwnd);
    return psb ? psb->pos : 0;
}

/* Set the scroll range; the position stays in the range. */
VOID
SetScrollRange(PWND pwnd, short posMin, short posMax, BOOL fRedraw)
{
    CWSCROLL *psb = psbOf(pwnd);
    if (!psb)
        return;
    psb->posMin = posMin;
    psb->posMax = posMax < posMin ? posMin : posMax;
    SetScrollPos(pwnd, psb->pos, fRedraw);
}

/* Return the scroll bar child of pwnd (vertical or horizontal), or NULL. */
PWND
cw_scrollchild(PWND pwnd, BOOL fVert)
{
    for (PWND p = pwnd->pwndChild; p; p = p->pwndSibling)
        if ((p->style & WS_TYPE) == WS_SCROLL && ((p->style & SBS_HORZ) == 0) == (fVert != 0))
            return p;
    return NULL;
}
