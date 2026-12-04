/* The edit window of Character Windows: one line of text in a buffer of
 * the program.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <stdlib.h>
#include <string.h>

static char szEmpty[1];

/* Return the data of an edit window. Allocate it (with a buffer of 81
 * characters) when the window has none. */
static CWEDIT *
pedOf(PWND pwnd)
{
    if (!pwnd->pvCw) {
        CWEDIT *p = (CWEDIT *)calloc(1, sizeof(CWEDIT) + 81);
        if (!p)
            return NULL;
        p->cwk = cwkEdit;
        p->isa = isaEdit;
        p->isaSel = isaHilite;
        p->chFill = ' ';
        p->rgch = (char *)(p + 1);
        p->cchMax = 81;
        p->cchFixed = -1;
        pwnd->pvCw = p;
    }
    CWEDIT *ped = (CWEDIT *)pwnd->pvCw;
    if (!ped->rgch) {
        ped->rgch = szEmpty;
        ped->cchMax = 1;
    }
    return ped;
}

/* Return the number of characters in the buffer. */
static WORD
lenOf(CWEDIT *ped)
{
    return (WORD)strlen(ped->rgch);
}

/* Return the most characters that the buffer can hold. */
static WORD
limitOf(CWEDIT *ped)
{
    WORD n = ped->cchMax ? (WORD)(ped->cchMax - 1) : 0;
    if (ped->cchFixed >= 0 && (WORD)ped->cchFixed < n)
        n = (WORD)ped->cchFixed;
    return n;
}

/* Return the width of the client area. */
static int
widthOf(PWND pwnd)
{
    return pwnd->arcClient.axRight - pwnd->arcClient.axLeft;
}

/* Scroll the text so that the cursor shows, and move the cursor. */
static void
showCursor(PWND pwnd, CWEDIT *ped)
{
    int w = widthOf(pwnd);
    if (ped->ich < ped->ichFirst)
        ped->ichFirst = ped->ich;
    if (w > 0 && ped->ich >= ped->ichFirst + w)
        ped->ichFirst = (WORD)(ped->ich - w + 1);
    MoveCursor(pwnd, (RX)(ped->ich - ped->ichFirst), 0);
}

/* Draw the text, the selection and the fill characters. */
static void
paintEdit(PWND pwnd, CWEDIT *ped)
{
    int w = widthOf(pwnd);
    WORD len = lenOf(ped);
    WORD s1 = ped->ich < ped->ichSel ? ped->ich : ped->ichSel;
    WORD s2 = ped->ich < ped->ichSel ? ped->ichSel : ped->ich;
    BOOL fSel = cw_pwndFocus == pwnd && s1 != s2;
    showCursor(pwnd, ped);
    for (int x = 0; x < w; x++) {
        WORD i = (WORD)(ped->ichFirst + x);
        char ch = i < len ? ped->rgch[i] : ped->chFill;
        WORD di = fSel && i >= s1 && i < s2 ? ped->isaSel : ped->isa;
        CharOut(pwnd, (RX)x, 0, ch, di);
    }
}

/* Delete the selected characters. Return TRUE if there were some. */
static BOOL
deleteSel(CWEDIT *ped)
{
    WORD s1 = ped->ich < ped->ichSel ? ped->ich : ped->ichSel;
    WORD s2 = ped->ich < ped->ichSel ? ped->ichSel : ped->ich;
    WORD len = lenOf(ped);
    if (s2 > len)
        s2 = len;
    if (s1 >= s2) {
        ped->ichSel = ped->ich;
        return FALSE;
    }
    memmove(ped->rgch + s1, ped->rgch + s2, len - s2 + 1);
    ped->ich = ped->ichSel = s1;
    ped->fChanged = 1;
    return TRUE;
}

/* Put the characters of sz (n of them) in place of the selection. */
static void
insertText(CWEDIT *ped, const char *sz, WORD n)
{
    deleteSel(ped);
    WORD len = lenOf(ped), lim = limitOf(ped);
    if (len + n > lim)
        n = len < lim ? (WORD)(lim - len) : 0;
    if (!n) {
        cw_beep();
        return;
    }
    memmove(ped->rgch + ped->ich + n, ped->rgch + ped->ich, len - ped->ich + 1);
    memcpy(ped->rgch + ped->ich, sz, n);
    ped->ich = ped->ichSel = (WORD)(ped->ich + n);
    ped->fChanged = 1;
}

/* Copy the selection to sz (with a NUL). */
static void
copySel(CWEDIT *ped, char *sz)
{
    WORD s1 = ped->ich < ped->ichSel ? ped->ich : ped->ichSel;
    WORD s2 = ped->ich < ped->ichSel ? ped->ichSel : ped->ich;
    if (!sz)
        return;
    memcpy(sz, ped->rgch + s1, s2 - s1);
    sz[s2 - s1] = 0;
}

/* Move the cursor to ich; with fExtend, keep the other end of the
 * selection. */
static void
moveTo(CWEDIT *ped, int ich, BOOL fExtend)
{
    int len = lenOf(ped);
    if (ich < 0)
        ich = 0;
    if (ich > len)
        ich = len;
    ped->ich = (WORD)ich;
    if (!fExtend)
        ped->ichSel = (WORD)ich;
}

/* Handle a key. Return FALSE when the edit window does not use it. */
static BOOL
editKey(PWND pwnd, CWEDIT *ped, WPARAM w, WORD kk)
{
    BOOL fShift = (kk & KK_SHIFT) != 0;
    switch (w) {
    case VK_LEFT:
        moveTo(ped, ped->ich - 1, fShift);
        break;
    case VK_RIGHT:
        moveTo(ped, ped->ich + 1, fShift);
        break;
    case VK_HOME:
        moveTo(ped, 0, fShift);
        break;
    case VK_END:
        moveTo(ped, lenOf(ped), fShift);
        break;
    case VK_BACK:
        if (!deleteSel(ped) && ped->ich > 0) {
            ped->ichSel = (WORD)(ped->ich - 1);
            deleteSel(ped);
        }
        break;
    case VK_DELETE:
        if (fShift) {
            ped->ichSel = ped->ich;
            break;
        }
        if (!deleteSel(ped) && ped->ich < lenOf(ped)) {
            ped->ichSel = (WORD)(ped->ich + 1);
            deleteSel(ped);
        }
        break;
    default:
        if (w >= ' ' && w < 256 && !(kk & (KK_CONTROL | KK_ALT))) {
            char ch = (char)w;
            insertText(ped, &ch, 1);
            break;
        }
        return FALSE;
    }
    paintEdit(pwnd, ped);
    return TRUE;
}

/* The window procedure of edit windows. Keys that it does not use go to
 * the parent window. */
LONG FAR PASCAL
EditWndProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam)
{
    CWEDIT *ped = pedOf(pwnd);
    if (!ped)
        return 0;
    switch (message) {
    case WM_PAINT:
        paintEdit(pwnd, ped);
        return 0;
    case WM_SETFOCUS:
        EnableCursor(pwnd, TRUE);
        paintEdit(pwnd, ped);
        return 0;
    case WM_KILLFOCUS:
        EnableCursor(pwnd, FALSE);
        paintEdit(pwnd, ped);
        if (ped->fChanged) {
            ped->fChanged = 0;
            SendMessage(pwnd->pwndParent, EN_CHANGE, pwnd->id, LParamOfPvW(pwnd, 0));
        }
        return 0;
    case WM_CHAR:
        if (!editKey(pwnd, ped, wParam, HIWORD(lParam)))
            return (LONG)SendMessage(pwnd->pwndParent, message, wParam, lParam);
        return 0;
    case EM_SETSEL: {
        WORD len = lenOf(ped);
        WORD a = LOWORD(lParam), b = HIWORD(lParam);
        ped->ichSel = a > len ? len : a;
        ped->ich = b > len ? len : b;
        paintEdit(pwnd, ped);
        return 0;
    }
    case WM_CUT:
        copySel(ped, (char *)PvOfLParam(lParam));
        deleteSel(ped);
        paintEdit(pwnd, ped);
        return 0;
    case WM_COPY:
        copySel(ped, (char *)PvOfLParam(lParam));
        return 0;
    case WM_PASTE: {
        char *sz = (char *)PvOfLParam(lParam);
        if (sz)
            insertText(ped, sz, (WORD)strlen(sz));
        paintEdit(pwnd, ped);
        return 0;
    }
    case WM_INSERT: {
        char ch = (char)wParam;
        insertText(ped, &ch, 1);
        paintEdit(pwnd, ped);
        return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if (cw_pwndFocus != pwnd)
            SetFocus(pwnd);
        if (message == WM_LBUTTONDBLCLK) {
            ped->ichSel = 0;
            ped->ich = lenOf(ped);
        } else {
            moveTo(ped, ped->ichFirst + (signed char)LOBYTE(LOWORD(lParam)), (wParam & MK_SHIFT) != 0);
            SetCapture(pwnd);
        }
        paintEdit(pwnd, ped);
        return 0;
    case WM_MOUSEMOVE:
        if (cw_pwndCapture == pwnd && (wParam & MK_LBUTTON)) {
            moveTo(ped, ped->ichFirst + (signed char)LOBYTE(LOWORD(lParam)), TRUE);
            paintEdit(pwnd, ped);
        }
        return 0;
    case WM_LBUTTONUP:
        if (cw_pwndCapture == pwnd)
            ReleaseCapture();
        return 0;
    }
    return 0;
}

/* Copy sz into the buffer of an edit window (cut to the buffer size). The
 * cursor goes to the end. */
VOID
SetEditText(PWND pwnd, char *sz, BOOL fRedraw)
{
    CWEDIT *ped = pedOf(pwnd);
    if (!ped || !ped->cchMax || ped->rgch == szEmpty)
        return;
    WORD n = sz ? (WORD)strlen(sz) : 0, lim = limitOf(ped);
    if (n > lim)
        n = lim;
    memcpy(ped->rgch, sz, n);
    ped->rgch[n] = 0;
    ped->ich = ped->ichSel = n;
    ped->ichFirst = 0;
    ped->fChanged = 0;
    if (fRedraw)
        paintEdit(pwnd, ped);
}

/* Set the most characters that the edit window takes (-1: the buffer
 * size). */
VOID
SetEditWidth(PWND pwnd, WORD cch)
{
    CWEDIT *ped = pedOf(pwnd);
    if (ped)
        ped->cchFixed = (short)cch;
}

/* Copy the text of an edit window to sz (at most cchMax bytes with the
 * NUL). Return the number of characters. */
WORD
GetEditText(PWND pwnd, char *sz, WORD cchMax)
{
    CWEDIT *ped = pedOf(pwnd);
    if (!ped || !cchMax)
        return 0;
    WORD n = lenOf(ped);
    if (n >= cchMax)
        n = (WORD)(cchMax - 1);
    memcpy(sz, ped->rgch, n);
    sz[n] = 0;
    return n;
}
