/* The window tree of Character Windows: AddChild, RemoveChild, painting,
 * window sizes, the focus, the capture, the cursor and the clipping table
 * of WS_CLIPOUT windows.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <stdlib.h>
#include <string.h>

PWND cw_pwndRoot;
PWND cw_pwndFocus;
PWND cw_pwndCapture;
BYTE cw_fRethink = 1;
PWND *cw_rgpwndOwner;

static BYTE fClipAny;     /* a window in the tree has WS_CLIPOUT */
static PWND pwndLastClip; /* the last window that cw_visible checked */
static BYTE fLastClip;    /* it, or a parent, has WS_CLIPOUT */
static int cOwnerCells;   /* the size of cw_rgpwndOwner */

/* Return the address of the pointer that links to pwnd (in its parent or
 * in the root list), or NULL when pwnd is not in the tree. */
static PWND *
linkOf(PWND pwnd)
{
    PWND *pp = pwnd->pwndParent ? &pwnd->pwndParent->pwndChild : &cw_pwndRoot;
    for (; *pp; pp = &(*pp)->pwndSibling)
        if (*pp == pwnd)
            return pp;
    return NULL;
}

/* Calculate the client area of pwnd from its window rectangle and style. */
void
cw_calcclient(PWND pwnd)
{
    ARC a = pwnd->arcWindow;
    if (pwnd->style & WS_BORDER) {
        a.axLeft++;
        a.ayTop++;
        a.axRight--;
        a.ayBottom--;
    } else {
        if (pwnd->style & WS_VSCROLL)
            a.axRight--;
        if (pwnd->style & WS_HSCROLL)
            a.ayBottom--;
    }
    if (a.axRight < a.axLeft)
        a.axRight = a.axLeft;
    if (a.ayBottom < a.ayTop)
        a.ayBottom = a.ayTop;
    pwnd->arcClient = a;
}

/* Allocate a zeroed window with cbCtl bytes of control data after it. */
PWND
cw_newwnd(WORD cbCtl)
{
    PWND pwnd = (PWND)calloc(1, sizeof(WND) + cbCtl);
    if (pwnd && cbCtl)
        pwnd->pvCw = (char *)pwnd + sizeof(WND);
    if (pwnd)
        pwnd->fEnabled = TRUE;
    return pwnd;
}

/* Make pwndChild a child of pwndParent, at the end of the children. With
 * fHead, put it at the start. */
static void
addChild(PWND pwndParent, PWND pwndChild, BOOL fHead)
{
    if (!pwndChild)
        return;
    PWND *pp = linkOf(pwndChild);
    if (pp)
        *pp = pwndChild->pwndSibling;
    pwndChild->pwndParent = pwndParent;
    pp = pwndParent ? &pwndParent->pwndChild : &cw_pwndRoot;
    if (fHead) {
        pwndChild->pwndSibling = *pp;
    } else {
        while (*pp)
            pp = &(*pp)->pwndSibling;
        pwndChild->pwndSibling = NULL;
    }
    *pp = pwndChild;
    cw_fRethink = 1;
}

/* Make pwndChild the last child of pwndParent (NULL: a root window). */
VOID
AddChild(PWND pwndParent, PWND pwndChild)
{
    addChild(pwndParent, pwndChild, FALSE);
}

/* Make pwndChild the first (lowest) child of pwndParent. */
VOID
AddChildHead(PWND pwndParent, PWND pwndChild)
{
    addChild(pwndParent, pwndChild, TRUE);
}

/* Make pwndChild the last (highest) child of pwndParent. */
VOID
AddChildTail(PWND pwndParent, PWND pwndChild)
{
    addChild(pwndParent, pwndChild, FALSE);
}

/* Return TRUE if pwnd is pwndTop or one of its descendants. */
static BOOL
inTree(PWND pwnd, PWND pwndTop)
{
    for (; pwnd; pwnd = pwnd->pwndParent)
        if (pwnd == pwndTop)
            return TRUE;
    return FALSE;
}

/* Remove a window (and its children) from the tree. */
VOID
RemoveChild(PWND pwndChild)
{
    if (!pwndChild)
        return;
    PWND *pp = linkOf(pwndChild);
    if (pp)
        *pp = pwndChild->pwndSibling;
    if (inTree(cw_pwndFocus, pwndChild))
        cw_pwndFocus = NULL;
    if (inTree(cw_pwndCapture, pwndChild))
        cw_pwndCapture = NULL;
    pwndChild->pwndSibling = NULL;
    cw_fRethink = 1;
}

/* Enable or disable a window. */
VOID
EnableWindow(PWND pwnd, BOOL fEnable)
{
    pwnd->fEnabled = fEnable ? TRUE : FALSE;
}

/* Get the client area as a rectangle from (0, 0). */
VOID
GetClientRrc(PWND pwnd, RRC *prrc)
{
    if (!pwnd) {
        SetRect(prrc, 0, 0, axMac, ayMac);
        return;
    }
    SetRect(prrc, 0, 0, pwnd->arcClient.axRight - pwnd->arcClient.axLeft,
            pwnd->arcClient.ayBottom - pwnd->arcClient.ayTop);
}

/* Change the style of a window and calculate the client area again. */
VOID
SetWindowStyle(PWND pwnd, WORD style)
{
    pwnd->style = style;
    cw_calcclient(pwnd);
    cw_fRethink = 1;
}

/* Change the size of a window; the top left corner stays. */
VOID
SetWindowSize(PWND pwnd, BYTE dax, BYTE day)
{
    pwnd->arcWindow.axRight = (BYTE)(pwnd->arcWindow.axLeft + dax);
    pwnd->arcWindow.ayBottom = (BYTE)(pwnd->arcWindow.ayTop + day);
    cw_calcclient(pwnd);
    cw_fRethink = 1;
}

/* Move a window and its children by (dx, dy). */
static void
shift(PWND pwnd, int dx, int dy)
{
    pwnd->arcWindow.axLeft = (BYTE)(pwnd->arcWindow.axLeft + dx);
    pwnd->arcWindow.axRight = (BYTE)(pwnd->arcWindow.axRight + dx);
    pwnd->arcWindow.ayTop = (BYTE)(pwnd->arcWindow.ayTop + dy);
    pwnd->arcWindow.ayBottom = (BYTE)(pwnd->arcWindow.ayBottom + dy);
    pwnd->arcClient.axLeft = (BYTE)(pwnd->arcClient.axLeft + dx);
    pwnd->arcClient.axRight = (BYTE)(pwnd->arcClient.axRight + dx);
    pwnd->arcClient.ayTop = (BYTE)(pwnd->arcClient.ayTop + dy);
    pwnd->arcClient.ayBottom = (BYTE)(pwnd->arcClient.ayBottom + dy);
    pwnd->axCursor = (BYTE)(pwnd->axCursor + dx);
    pwnd->ayCursor = (BYTE)(pwnd->ayCursor + dy);
    for (PWND p = pwnd->pwndChild; p; p = p->pwndSibling)
        shift(p, dx, dy);
}

/* Move a window and its children so that the window is at (ax, ay). */
VOID
MoveWindow(PWND pwnd, AX ax, AY ay)
{
    shift(pwnd, (int)ax - pwnd->arcWindow.axLeft, (int)ay - pwnd->arcWindow.ayTop);
    cw_fRethink = 1;
}

/* Set the window procedure. */
VOID
SetWindowProc(PWND pwnd, PLFN pfn)
{
    pwnd->pfnWndProc = pfn;
}

/* Return the extra word iw of the window. */
WORD
GetWindowWord(PWND pwnd, WORD iw)
{
    return pwnd->rgwExtra[iw];
}

/* Set the extra word iw of the window. */
VOID
SetWindowWord(PWND pwnd, WORD iw, WORD wExtra)
{
    pwnd->rgwExtra[iw] = wExtra;
}

/* Send WM_PAINT to a window, then paint its children. */
static void
paint(PWND pwnd)
{
    SendMessage(pwnd, WM_PAINT, 0, 0);
    for (PWND p = pwnd->pwndChild; p; p = p->pwndSibling)
        paint(p);
}

/* Paint a window and its children. NULL paints all root windows and the
 * menu bar. */
VOID
DrawWindow(PWND pwnd)
{
    cw_rethink();
    if (pwnd) {
        paint(pwnd);
        return;
    }
    for (PWND p = cw_pwndRoot; p; p = p->pwndSibling)
        paint(p);
    DrawMenubar();
}

/* ---- Hit testing and clipping. ---- */

/* Return TRUE if (ax, ay) is in the window rectangle of pwnd. */
static BOOL
inWindow(PWND pwnd, int ax, int ay)
{
    return ax >= pwnd->arcWindow.axLeft && ax < pwnd->arcWindow.axRight &&
           ay >= pwnd->arcWindow.ayTop && ay < pwnd->arcWindow.ayBottom;
}

/* Return the deepest window at (ax, ay) among pwnd and its siblings (the
 * last sibling is on top), or NULL. */
static PWND
hitList(PWND pwnd, int ax, int ay)
{
    PWND pwndHit = NULL;
    for (; pwnd; pwnd = pwnd->pwndSibling)
        if (inWindow(pwnd, ax, ay))
            pwndHit = pwnd;
    if (pwndHit) {
        PWND p = hitList(pwndHit->pwndChild, ax, ay);
        if (p)
            return p;
    }
    return pwndHit;
}

/* Return the deepest window at (ax, ay), or NULL. The caller checks that
 * the window and its parents are enabled. */
PWND
cw_hit(int ax, int ay)
{
    return hitList(cw_pwndRoot, ax, ay);
}

/* Mark the cells of pwnd and of its children, clipped to the parent
 * block, in the clipping table. */
static void
ownCells(PWND pwnd, int l, int t, int r, int b)
{
    for (; pwnd; pwnd = pwnd->pwndSibling) {
        int l2 = pwnd->arcWindow.axLeft > l ? pwnd->arcWindow.axLeft : l;
        int t2 = pwnd->arcWindow.ayTop > t ? pwnd->arcWindow.ayTop : t;
        int r2 = pwnd->arcWindow.axRight < r ? pwnd->arcWindow.axRight : r;
        int b2 = pwnd->arcWindow.ayBottom < b ? pwnd->arcWindow.ayBottom : b;
        if (pwnd->style & (WS_CLIPOUT | WS_OVERLAP))
            fClipAny = 1;
        for (int y = t2; y < b2; y++)
            for (int x = l2; x < r2; x++)
                cw_rgpwndOwner[y * cw_cols + x] = pwnd;
        if (l2 < r2 && t2 < b2)
            ownCells(pwnd->pwndChild, l2, t2, r2, b2);
    }
}

/* Make the clipping table again if a window moved or the tree changed. */
void
cw_rethink(void)
{
    if (!cw_fRethink)
        return;
    cw_fRethink = 0;
    pwndLastClip = NULL;
    int n = cw_cols * cw_rows;
    if (n != cOwnerCells) {
        free(cw_rgpwndOwner);
        cw_rgpwndOwner = (PWND *)malloc((size_t)n * sizeof(PWND));
        cOwnerCells = cw_rgpwndOwner ? n : 0;
    }
    fClipAny = 0;
    if (!cw_rgpwndOwner)
        return;
    memset(cw_rgpwndOwner, 0, (size_t)n * sizeof(PWND));
    ownCells(cw_pwndRoot, 0, 0, cw_cols, cw_rows);
}

/* Make the clipping table again now. */
VOID
RethinkDisplay(void)
{
    cw_fRethink = 1;
    cw_rethink();
}

/* Return TRUE if pwnd can draw at (ax, ay): when pwnd or a parent has
 * WS_CLIPOUT or WS_OVERLAP, the cell must belong to pwnd or to one of its
 * children in the clipping table. */
int
cw_visible(PWND pwnd, int ax, int ay)
{
    if (cw_fRethink)
        cw_rethink();
    if (!fClipAny || !cw_rgpwndOwner)
        return 1;
    if (pwnd != pwndLastClip) {
        pwndLastClip = pwnd;
        fLastClip = 0;
        for (PWND p = pwnd; p; p = p->pwndParent)
            if (p->style & (WS_CLIPOUT | WS_OVERLAP))
                fLastClip = 1;
    }
    if (!fLastClip)
        return 1;
    return inTree(cw_rgpwndOwner[ay * cw_cols + ax], pwnd);
}

/* ---- Focus, capture and the cursor. ---- */

/* Give the focus to pwnd. Send WM_KILLFOCUS to the old window and post
 * WM_SETFOCUS to the new one. Return the old window. */
PWND
SetFocus(PWND pwnd)
{
    PWND pwndOld = cw_pwndFocus;
    if (pwnd == pwndOld)
        return pwndOld;
    cw_pwndFocus = pwnd;
    if (pwndOld)
        SendMessage(pwndOld, WM_KILLFOCUS, WParamOfPv(pwnd), 0);
    if (pwnd && cw_pwndFocus == pwnd)
        PostMessage(pwnd, WM_SETFOCUS, WParamOfPv(pwndOld), 0);
    return pwndOld;
}

/* Return the window with the focus, or NULL. */
PWND
GetFocus(void)
{
    return cw_pwndFocus;
}

/* Send all mouse messages to pwnd. Return the old capture window. */
PWND
SetCapture(PWND pwnd)
{
    PWND pwndOld = cw_pwndCapture;
    cw_pwndCapture = pwnd;
    return pwndOld;
}

/* Stop the capture of the mouse. */
VOID
ReleaseCapture(void)
{
    cw_pwndCapture = NULL;
}

/* Show or hide the cursor of a window. */
VOID
EnableCursor(PWND pwnd, BOOL fDisplay)
{
    pwnd->fCursorOn = fDisplay ? TRUE : FALSE;
}

/* Move the cursor of a window to (rx, ry) of its client area. */
VOID
MoveCursor(PWND pwnd, RX rx, RY ry)
{
    pwnd->axCursor = (BYTE)AxOfRx(pwnd, rx);
    pwnd->ayCursor = (BYTE)AyOfRy(pwnd, ry);
}

/* Set the position of the hardware cursor: the cursor of the focus
 * window, or -1 when no cursor shows. */
void
cw_cursorpos(int *px, int *py)
{
    PWND p = cw_pwndFocus;
    *px = *py = -1;
    if (!p || !p->fCursorOn || cw_fMenuBar)
        return;
    int x = p->axCursor, y = p->ayCursor;
    if (x < p->arcClient.axLeft || x >= p->arcClient.axRight || y < p->arcClient.ayTop ||
        y >= p->arcClient.ayBottom || x >= cw_cols || y >= cw_rows || !cw_visible(p, x, y))
        return;
    *px = x;
    *py = y;
}
