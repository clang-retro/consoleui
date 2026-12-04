/* Overlapping windows of Character Windows: the order of windows, moving
 * and sizing with an outline, the close and zoom buttons, and the repaint
 * of damaged regions.
 *
 * A WS_OVERLAP window with WS_BORDER has a close button at the left of the
 * top border and a zoom button at the right (DrawBorder2 draws them).
 * With EnableOverlap(TRUE), a click brings the window to the top, a drag
 * of the top border moves the outline (then WM_MOVE), a drag of the
 * bottom right corner sizes the outline (then WM_SIZE), and the buttons
 * send WM_CLOSE and WM_ZOOM.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <string.h>

BYTE cw_fOverlap;
int (*cw_overlapmouse)(PWND pwnd, const CWIN *pin);

static BYTE fDamaged;

/* Make the clipping table. The table is made when needed: return TRUE. */
BOOL
FAllocOverlapTable(void *pinst, PFN lpfnAlloc)
{
    (void)pinst;
    (void)lpfnAlloc;
    cw_fRethink = 1;
    return TRUE;
}

/* The table is freed with the screen: nothing to do. */
VOID
FreeOverlapTable(PFN lpfnFree)
{
    (void)lpfnFree;
}

/* Move a window and its children to (ax, ay); repaint later. */
VOID
MoveWindowOverlap(PWND pwnd, AX ax, AY ay)
{
    MoveWindow(pwnd, ax, ay);
    fDamaged = 1;
}

/* Set the size of a window; repaint later. */
VOID
SizeWindowOverlap(PWND pwnd, BYTE drx, BYTE dry)
{
    SetWindowSize(pwnd, drx, dry);
    fDamaged = 1;
}

/* Remove a window from the screen; repaint later. */
VOID
CloseWindowOverlap(PWND pwnd)
{
    RemoveChild(pwnd);
    fDamaged = 1;
}

/* Paint the windows again after the Overlap calls. */
VOID
RedrawDamagedRegions(void)
{
    if (!fDamaged)
        return;
    fDamaged = 0;
    DrawWindow(NULL);
}

/* Return the top sibling of pwnd. */
PWND
PwndGetTopWindow(PWND pwnd)
{
    PWND p = pwnd->pwndParent ? pwnd->pwndParent->pwndChild : cw_pwndRoot;
    while (p && p->pwndSibling)
        p = p->pwndSibling;
    return p;
}

/* Return TRUE if pwnd is the top window of its siblings. */
BOOL
FIsTopWindow(PWND pwnd)
{
    return PwndGetTopWindow(pwnd) == pwnd;
}

/* Bring a window to the top of its siblings; repaint later. */
VOID
WindowToTop(PWND pwnd)
{
    if (FIsTopWindow(pwnd))
        return;
    AddChildTail(pwnd->pwndParent, pwnd);
    fDamaged = 1;
}

/* Draw a shadow at the right and bottom of a window. */
VOID
DrawOverlapShadow(PWND pwnd)
{
    cw_shadow(pwnd->arcWindow.axLeft, pwnd->arcWindow.ayTop,
              pwnd->arcWindow.axRight - pwnd->arcWindow.axLeft,
              pwnd->arcWindow.ayBottom - pwnd->arcWindow.ayTop);
}

/* ---- The outline. ---- */

/* Draw the outline of a window box on a copy of the screen. */
static void
drawOutline(WORD FAR *pwScreen, int ax, int ay, int dx, int dy)
{
    for (int i = 0; i < cw_cols * cw_rows; i++)
        cw_buf[i] = pwScreen[i];
    CWRC rc;
    cw_screenrc(&rc);
    cw_box(NULL, &rc, ax, ay, dx, dy, &boxDouble, isaHilite, isaHilite);
}

/* Send the outline box to the window as WM_MOVE or WM_SIZE. */
static void
sendOutline(PWND pwnd, WORD message, int ax, int ay, int dx, int dy)
{
    SendMessage(pwnd, message, 0, (LPARAM)MAKELONG(MAKEWORD(dy, dx), MAKEWORD(ay, ax)));
}

/* Move (fSize FALSE) or size the outline of pwnd with the keyboard or
 * with the mouse (pin not NULL: the button is down). Return TRUE and send
 * WM_MOVE or WM_SIZE when the user accepts the outline. */
static BOOL
trackOutline(PWND pwnd, BOOL fSize, const CWIN *pinDown)
{
    int ax = pwnd->arcWindow.axLeft, ay = pwnd->arcWindow.ayTop;
    int dx = pwnd->arcWindow.axRight - ax, dy = pwnd->arcWindow.ayBottom - ay;
    int mx = pinDown ? pinDown->ev.x : 0, my = pinDown ? pinDown->ev.y : 0;
    WORD FAR *pw = cw_save(0, 0, cw_cols, cw_rows);
    if (!pw)
        return FALSE;
    BOOL fOk = FALSE;
    drawOutline(pw, ax, ay, dx, dy);
    for (;;) {
        CWIN in;
        if (!cw_waitinput(&in, cnxMenu, 0))
            break;
        int nx = ax, ny = ay, ndx = dx, ndy = dy;
        if (CW_ISKEY(&in)) {
            if (in.message != WM_CHAR)
                continue;
            if (in.wParam == VK_RETURN) {
                fOk = TRUE;
                break;
            }
            if (in.wParam == VK_ESCAPE)
                break;
            int ddx = in.wParam == VK_LEFT ? -1 : in.wParam == VK_RIGHT ? 1 : 0;
            int ddy = in.wParam == VK_UP ? -1 : in.wParam == VK_DOWN ? 1 : 0;
            if (fSize) {
                ndx += ddx;
                ndy += ddy;
            } else {
                nx += ddx;
                ny += ddy;
            }
        } else if (pinDown) {
            if (in.ev.type == EV_UP) {
                fOk = TRUE;
                break;
            }
            if (fSize) {
                ndx += in.ev.x - mx;
                ndy += in.ev.y - my;
            } else {
                nx += in.ev.x - mx;
                ny += in.ev.y - my;
            }
            mx = in.ev.x;
            my = in.ev.y;
        } else {
            continue;
        }
        if (ndx < 4 || ndy < 3 || nx < 0 || ny < 0 || nx + ndx > cw_cols || ny + ndy > cw_rows)
            continue;
        ax = nx;
        ay = ny;
        dx = ndx;
        dy = ndy;
        drawOutline(pw, ax, ay, dx, dy);
    }
    cw_restore(pw, 0, 0, cw_cols, cw_rows);
    if (fOk)
        sendOutline(pwnd, fSize ? WM_SIZE : WM_MOVE, ax, ay, dx, dy);
    return fOk;
}

/* Move the outline of a window with the arrow keys. Enter sends WM_MOVE
 * and returns TRUE; Esc returns FALSE. */
BOOL
FMoveOverlapWithKeyboard(PWND pwnd)
{
    return trackOutline(pwnd, FALSE, NULL);
}

/* Size the outline of a window with the arrow keys. Enter sends WM_SIZE
 * and returns TRUE; Esc returns FALSE. */
BOOL
FSizeOverlapWithKeyboard(PWND pwnd)
{
    return trackOutline(pwnd, TRUE, NULL);
}

/* Return the WS_OVERLAP window that holds pwnd, or NULL. */
static PWND
overlapOf(PWND pwnd)
{
    for (; pwnd; pwnd = pwnd->pwndParent)
        if (pwnd->style & WS_OVERLAP)
            return pwnd;
    return NULL;
}

/* Handle a mouse record for overlapping windows. Return TRUE if used. */
static int
overlapMouse(PWND pwndUnused, const CWIN *pin)
{
    (void)pwndUnused;
    const struct cwev *e = &pin->ev;
    if (e->type != EV_DOWN || !(e->buttons & 1))
        return 0;
    PWND pwnd = overlapOf(cw_hit(e->x, e->y));
    if (!pwnd || !pwnd->fEnabled)
        return 0;
    if (!FIsTopWindow(pwnd)) {
        PWND pwndTop = PwndGetTopWindow(pwnd);
        if (pwndTop && (pwndTop->style & WS_OVERLAP) && !SendMessage(pwndTop, WM_ACTIVATE, FALSE, 0))
            return 1;
        if (!SendMessage(pwnd, WM_ACTIVATE, TRUE, 0))
            return 1;
        WindowToTop(pwnd);
        RedrawDamagedRegions();
    }
    if (!(pwnd->style & WS_BORDER))
        return 0;
    int l = pwnd->arcWindow.axLeft, t = pwnd->arcWindow.ayTop;
    int r = pwnd->arcWindow.axRight - 1, b = pwnd->arcWindow.ayBottom - 1;
    BOOL fTop = e->y == t, fCorner = e->x == r && e->y == b;
    if (!fTop && !fCorner)
        return 0;
    MSG msg;
    msg.pwnd = pwnd;
    msg.message = WM_NCLBUTTONDOWN;
    msg.wParam = MK_LBUTTON | MK_NONCLIENT;
    msg.lParam = (LPARAM)MAKELONG(MAKEWORD(e->x - pwnd->arcClient.axLeft, e->y - pwnd->arcClient.ayTop),
                                  MAKEWORD(e->x, e->y));
    if (DispatchMessage(&msg))
        return 1;
    if (fTop && e->x >= l + 1 && e->x <= l + 3)
        PostMessage(pwnd, WM_CLOSE, 0, 0);
    else if (fTop && e->x >= r - 3 && e->x <= r - 1)
        PostMessage(pwnd, WM_ZOOM, 0, 0);
    else
        trackOutline(pwnd, fCorner, pin);
    return 1;
}

/* Enable or disable the mouse actions on overlapping windows. */
VOID
EnableOverlap(BOOL fEnable)
{
    cw_fOverlap = (BYTE)(fEnable != 0);
    cw_overlapmouse = fEnable ? overlapMouse : NULL;
    cw_fRethink = 1;
}
