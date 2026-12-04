/* The list box window of Character Windows.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <stdlib.h>
#include <string.h>

/* Return the data of a list box. Allocate it when the window has none. */
static CWLISTBOX *
plbOf(PWND pwnd)
{
    if (!pwnd->pvCw) {
        CWLISTBOX *p = (CWLISTBOX *)calloc(1, sizeof(CWLISTBOX));
        if (!p)
            return NULL;
        p->cwk = cwkListBox;
        p->isaNormal = isaListBox;
        p->isaSelect = isaHilite;
        p->fSorted = (pwnd->style & LBS_SORT) != 0;
        p->ctickRep = 2;
        p->isz = iszNil;
        pwnd->pvCw = p;
    }
    return (CWLISTBOX *)pwnd->pvCw;
}

/* Return the strings of a list box. */
static SZI *
rgsziOf(CWLISTBOX *plb)
{
    return (SZI *)plb->rgszi;
}

/* Return the number of lines that show. */
static int
linesOf(PWND pwnd)
{
    return pwnd->arcClient.ayBottom - pwnd->arcClient.ayTop;
}

/* Send a notification to the parent of a list box. */
void
cw_lbnotify(PWND pwnd, WORD lbn, WORD lbr)
{
    SendMessage(pwnd->pwndParent, WM_LISTBOX_COMMAND, pwnd->id, (LPARAM)MAKELONG(lbr, lbn));
}

/* Make the scroll bar child agree with the list. */
static void
updateScroll(PWND pwnd, CWLISTBOX *plb, BOOL fRedraw)
{
    PWND pwndSb = cw_scrollchild(pwnd, TRUE);
    if (!pwndSb)
        return;
    int max = (int)plb->csz - linesOf(pwnd);
    SetScrollRange(pwndSb, 0, (short)(max > 0 ? max : 0), FALSE);
    SetScrollPos(pwndSb, (short)plb->iszTop, fRedraw);
}

/* Draw line i of the list box (an index into the client area). */
static void
paintLine(PWND pwnd, CWLISTBOX *plb, int i)
{
    WORD isz = (WORD)(plb->iszTop + i);
    int w = pwnd->arcClient.axRight - pwnd->arcClient.axLeft;
    WORD di = plb->isaNormal;
    const char *sz = "";
    if (isz < plb->csz) {
        SZI *p = &rgsziOf(plb)[isz];
        sz = p->sz;
        if (p->isa != isaNil)
            di = p->isa;
        if (isz == plb->isz)
            di = plb->isaSelect;
    }
    RRC rrc;
    SetRect(&rrc, 0, (RY)i, (RX)w, (RY)(i + 1));
    FillRrc(pwnd, &rrc, ' ', di);
    TextOut(pwnd, 1, (RY)i, (char *)sz, -1, di);
}

/* Draw all lines of the list box. */
static void
paintList(PWND pwnd, CWLISTBOX *plb)
{
    for (int i = 0; i < linesOf(pwnd); i++)
        paintLine(pwnd, plb, i);
    if (cw_pwndFocus == pwnd && plb->isz != iszNil && plb->isz >= plb->iszTop)
        MoveCursor(pwnd, 0, (RY)(plb->isz - plb->iszTop));
}

/* Set the top line (clamped) and draw. */
static void
setTop(PWND pwnd, CWLISTBOX *plb, int top, BOOL fRedraw)
{
    int max = (int)plb->csz - linesOf(pwnd);
    if (top > max)
        top = max;
    if (top < 0)
        top = 0;
    plb->iszTop = (WORD)top;
    updateScroll(pwnd, plb, fRedraw);
    if (fRedraw)
        paintList(pwnd, plb);
}

/* Select isz (iszNil: no selection), scroll it into view and draw. */
static void
setSel(PWND pwnd, CWLISTBOX *plb, WORD isz, BOOL fRedraw)
{
    if (isz != iszNil && isz >= plb->csz)
        isz = plb->csz ? (WORD)(plb->csz - 1) : iszNil;
    plb->isz = isz;
    int top = plb->iszTop;
    if (isz != iszNil) {
        if ((int)isz < top)
            top = isz;
        else if ((int)isz >= top + linesOf(pwnd))
            top = isz - linesOf(pwnd) + 1;
    }
    setTop(pwnd, plb, top, fRedraw);
}

/* Move the selection to isz because of the user, and notify the parent. */
static void
userSel(PWND pwnd, CWLISTBOX *plb, int isz, WORD lbr)
{
    if (!plb->csz)
        return;
    if (isz < 0)
        isz = 0;
    if (isz >= (int)plb->csz)
        isz = plb->csz - 1;
    if ((WORD)isz == plb->isz)
        lbr |= flbrReselect;
    setSel(pwnd, plb, (WORD)isz, TRUE);
    cw_lbnotify(pwnd, LBN_SELCHANGE, lbr);
}

/* Free all strings. */
static void
resetContent(CWLISTBOX *plb)
{
    for (WORD i = 0; i < plb->csz; i++)
        free(rgsziOf(plb)[i].sz);
    free(plb->rgszi);
    plb->rgszi = NULL;
    plb->csz = plb->cszMax = 0;
    plb->isz = iszNil;
    plb->iszTop = 0;
}

/* Insert a copy of sz with isa at isz (iszNil or past the end: at the
 * end; in a sorted list box: in order). Return the index, or iszNil. */
static WORD
insertString(CWLISTBOX *plb, const char *sz, WORD isa, WORD isz)
{
    if (plb->csz == plb->cszMax) {
        WORD n = (WORD)(plb->cszMax ? plb->cszMax * 2 : 16);
        void *p = realloc(plb->rgszi, (size_t)n * sizeof(SZI));
        if (!p)
            return iszNil;
        plb->rgszi = p;
        plb->cszMax = n;
    }
    size_t cb = strlen(sz) + 1;
    char *szCopy = (char *)malloc(cb);
    if (!szCopy)
        return iszNil;
    memcpy(szCopy, sz, cb);
    if (plb->fSorted) {
        for (isz = 0; isz < plb->csz && strcmp(rgsziOf(plb)[isz].sz, sz) <= 0; isz++)
            ;
    } else if (isz > plb->csz) {
        isz = plb->csz;
    }
    SZI *rg = rgsziOf(plb);
    memmove(&rg[isz + 1], &rg[isz], (plb->csz - isz) * sizeof(SZI));
    rg[isz].sz = szCopy;
    rg[isz].isa = isa;
    plb->csz++;
    if (plb->isz != iszNil && plb->isz >= isz)
        plb->isz++;
    return isz;
}

/* Delete the string isz. */
static void
deleteString(CWLISTBOX *plb, WORD isz)
{
    if (isz >= plb->csz)
        return;
    SZI *rg = rgsziOf(plb);
    free(rg[isz].sz);
    memmove(&rg[isz], &rg[isz + 1], (plb->csz - isz - 1) * sizeof(SZI));
    plb->csz--;
    if (plb->isz == isz)
        plb->isz = iszNil;
    else if (plb->isz != iszNil && plb->isz > isz)
        plb->isz--;
}

/* Handle a key. Return FALSE when the list box does not use it. */
static BOOL
listKey(PWND pwnd, CWLISTBOX *plb, WPARAM w)
{
    int cl = linesOf(pwnd), isz = plb->isz == iszNil ? -1 : plb->isz;
    switch (w) {
    case VK_UP: userSel(pwnd, plb, isz - 1, lbrKeys); return TRUE;
    case VK_DOWN: userSel(pwnd, plb, isz + 1, lbrKeys); return TRUE;
    case VK_PRIOR: userSel(pwnd, plb, isz - cl + 1, lbrKeys); return TRUE;
    case VK_NEXT: userSel(pwnd, plb, isz + cl - 1, lbrKeys); return TRUE;
    case VK_HOME: userSel(pwnd, plb, 0, lbrKeys); return TRUE;
    case VK_END: userSel(pwnd, plb, (int)plb->csz - 1, lbrKeys); return TRUE;
    case ' ': userSel(pwnd, plb, isz < 0 ? 0 : isz, lbrSpace); return TRUE;
    }
    if (w > ' ' && w < 256) {
        int c = cw_upper((int)w);
        for (int k = 1; k <= (int)plb->csz; k++) {
            int i = (isz + k) % (int)plb->csz;
            if (cw_upper((BYTE)rgsziOf(plb)[i].sz[0]) == c) {
                userSel(pwnd, plb, i, lbrKeys);
                return TRUE;
            }
        }
        return TRUE;
    }
    return FALSE;
}

/* The window procedure of list boxes. Keys that it does not use go to
 * the parent window. */
LONG FAR PASCAL
ListBoxWndProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam)
{
    CWLISTBOX *plb = plbOf(pwnd);
    if (!plb)
        return 0;
    int ry = (signed char)HIBYTE(LOWORD(lParam));
    switch (message) {
    case WM_PAINT:
        updateScroll(pwnd, plb, FALSE);
        paintList(pwnd, plb);
        return 0;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        EnableCursor(pwnd, message == WM_SETFOCUS);
        paintList(pwnd, plb);
        return 0;
    case WM_CHAR:
        if (!listKey(pwnd, plb, wParam))
            return (LONG)SendMessage(pwnd->pwndParent, message, wParam, lParam);
        return 0;
    case WM_VSCROLL: {
        int top = plb->iszTop, cl = linesOf(pwnd);
        switch (wParam) {
        case SB_LINEUP: top--; break;
        case SB_LINEDOWN: top++; break;
        case SB_PAGEUP: top -= cl - 1; break;
        case SB_PAGEDOWN: top += cl - 1; break;
        case SB_TOP: top = 0; break;
        case SB_BOTTOM: top = plb->csz; break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: top = PosOfScrollLParam(lParam); break;
        default: return 0;
        }
        setTop(pwnd, plb, top, TRUE);
        return 0;
    }
    case WM_LBUTTONDOWN:
        if (cw_pwndFocus != pwnd)
            SetFocus(pwnd);
        if (wParam & MK_NONCLIENT_X)
            return 0;
        SetCapture(pwnd);
        cw_repeat(pwnd, plb->ctickRep);
        /* fall through */
    case WM_MOUSEMOVE:
        if (cw_pwndCapture == pwnd && (wParam & MK_LBUTTON) && ry >= 0 && ry < linesOf(pwnd) &&
            plb->iszTop + ry < plb->csz && (WORD)(plb->iszTop + ry) != plb->isz)
            userSel(pwnd, plb, plb->iszTop + ry, lbrMouse);
        return 0;
    case WM_CWREPEAT:
        if (cw_pwndCapture == pwnd) {
            if (ry < 0 && plb->isz != iszNil && plb->isz > 0)
                userSel(pwnd, plb, plb->isz - 1, lbrMouse);
            else if (ry >= linesOf(pwnd) && plb->isz != iszNil)
                userSel(pwnd, plb, plb->isz + 1, lbrMouse);
        }
        return 0;
    case WM_LBUTTONUP:
        if (cw_pwndCapture == pwnd) {
            ReleaseCapture();
            cw_repeat(NULL, 0);
            cw_lbnotify(pwnd, LBN_SELECT_DONE, lbrMouse);
        }
        return 0;
    case WM_LBUTTONDBLCLK:
        if (ry >= 0 && plb->iszTop + ry < plb->csz) {
            userSel(pwnd, plb, plb->iszTop + ry, lbrMouse);
            cw_lbnotify(pwnd, LBN_DBLCLK, lbrMouse);
        }
        return 0;
    case LB_RESETCONTENT:
        resetContent(plb);
        setTop(pwnd, plb, 0, TRUE);
        return 0;
    case LB_ADDSTRING: {
        WORD isz = insertString(plb, (char *)PvOfWParam(wParam), HIWORD(lParam), iszNil);
        updateScroll(pwnd, plb, LOWORD(lParam));
        if (LOWORD(lParam))
            paintList(pwnd, plb);
        return isz;
    }
    case LB_INSERTSTRING: {
        SZI *pszi = (SZI *)PvOfWParam(wParam);
        WORD isz = insertString(plb, pszi->sz, pszi->isa, HIWORD(lParam));
        updateScroll(pwnd, plb, LOWORD(lParam));
        if (LOWORD(lParam))
            paintList(pwnd, plb);
        return isz;
    }
    case LB_DELETESTRING:
        deleteString(plb, HIWORD(lParam));
        setTop(pwnd, plb, plb->iszTop, LOWORD(lParam));
        return plb->csz;
    case LB_REPLACESTRING: {
        WORD isz = HIWORD(lParam);
        char *sz = (char *)PvOfWParam(wParam);
        if (isz >= plb->csz || !sz)
            return 0;
        SZI *p = &rgsziOf(plb)[isz];
        size_t n = strlen(p->sz);
        strncpy(p->sz, sz, n);
        if (LOWORD(lParam) != isaNil)
            p->isa = LOWORD(lParam);
        if (isz >= plb->iszTop && isz < plb->iszTop + linesOf(pwnd))
            paintLine(pwnd, plb, isz - plb->iszTop);
        return 1;
    }
    case LB_SETCURSEL:
        setSel(pwnd, plb, (WORD)wParam, TRUE);
        return 0;
    case LB_GETCURSEL:
        return plb->isz;
    case LB_HILITECURSEL: {
        RRC *prrc = (RRC *)PvOfWParam(wParam);
        if (prrc)
            FillRrc(pwnd, prrc, ' ', DiMake(dmAttrOnly, LOWORD(lParam)));
        return 0;
    }
    case LB_GETCOUNT:
        return plb->csz;
    case LB_GETTEXT: {
        char *sz = (char *)PvOfWParam(wParam);
        WORD cch = HIWORD(lParam);
        if (!sz || !cch)
            return 0;
        const char *s = plb->isz != iszNil ? rgsziOf(plb)[plb->isz].sz : "";
        WORD n = (WORD)strlen(s);
        if (n >= cch)
            n = (WORD)(cch - 1);
        memcpy(sz, s, n);
        sz[n] = 0;
        return n;
    }
    }
    return 0;
}

/* Fill a list box from a fill procedure: tmmCount gives the number of
 * strings (uNinchList: call tmmText until it returns FALSE), and tmmText
 * gives each string and (with bArg) its ISA. */
static void
fill(PWND pwnd, PWFN pwfn)
{
    CWLISTBOX *plb = plbOf(pwnd);
    if (!plb)
        return;
    resetContent(plb);
    if (!pwfn)
        return;
    WORD csz = pwfn(tmmCount, NULL, 0, pwnd->id, 0, 0);
    char sz[256];
    for (WORD i = 0; csz == uNinchList || i < csz; i++) {
        ISA isa = isaNil;
        sz[0] = 0;
        if (!pwfn(tmmText, sz, i, pwnd->id, 0, WParamOfPv(&isa)) && csz == uNinchList)
            break;
        insertString(plb, sz, isa, iszNil);
    }
}

/* Fill a list box from a fill procedure and draw it. */
VOID
InitListBox(PWND pwndListBox, PWFN pwfn)
{
    fill(pwndListBox, pwfn);
    CWLISTBOX *plb = plbOf(pwndListBox);
    if (plb)
        setTop(pwndListBox, plb, 0, TRUE);
}

/* Get the selection and its distance from the top line. */
VOID
GetListBoxOrientation(PWND pwndListBox, WORD *pisz, WORD *pdisz)
{
    CWLISTBOX *plb = plbOf(pwndListBox);
    if (!plb)
        return;
    *pisz = plb->isz;
    *pdisz = plb->isz == iszNil ? 0 : (WORD)(plb->isz - plb->iszTop);
}

/* Fill a list box again, select *pisz and show it *pdisz lines from the
 * top. */
VOID
InitListBoxOriented(PWND pwndListBox, PWFN pwfn, WORD *pisz, WORD *pdisz)
{
    fill(pwndListBox, pwfn);
    CWLISTBOX *plb = plbOf(pwndListBox);
    if (!plb)
        return;
    WORD isz = *pisz;
    plb->isz = isz < plb->csz ? isz : iszNil;
    setTop(pwndListBox, plb, isz == iszNil ? 0 : (int)isz - (int)*pdisz, FALSE);
    setSel(pwndListBox, plb, plb->isz, TRUE);
    GetListBoxOrientation(pwndListBox, pisz, pdisz);
}
