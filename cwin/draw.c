/* Drawing in Character Windows: the cell buffer, the ISA colors, the draw
 * modes, clipping, rectangles and boxes.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <stdlib.h>
#include <string.h>

BYTE axMac = 80, ayMac = 25;
BOOL fMonochrome;
char chShadow;
WORD diShadow = isaShadow;
BOX boxSingle = { (char)0xda, (char)0xbf, (char)0xc0, (char)0xd9,
                  (char)0xc4, (char)0xc4, (char)0xb3, (char)0xb3 };
BOX boxDouble = { (char)0xc9, (char)0xbb, (char)0xc8, (char)0xbc,
                  (char)0xcd, (char)0xcd, (char)0xba, (char)0xba };
BOX boxActiveWindowOut = { (char)0xc9, (char)0xbb, (char)0xc8, (char)0xbc,
                           (char)0xcd, (char)0xcd, (char)0xba, (char)0xba };
BOX boxInactiveWindowOut = { (char)0xda, (char)0xbf, (char)0xc0, (char)0xd9,
                             (char)0xc4, (char)0xc4, (char)0xb3, (char)0xb3 };
BOX boxInactiveWindowIn = { ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ' };

INCH inch = {
    (char)0xda, (char)0xbf, (char)0xc0, (char)0xd9, (char)0xc4, (char)0xc4, (char)0xb3, (char)0xb3,
    (char)0xc3, (char)0xb4,
    (char)0xc9, (char)0xbb, (char)0xc8, (char)0xbc, (char)0xcd, (char)0xcd, (char)0xba, (char)0xba,
    (char)0x18, (char)0x19, (char)0x1b, (char)0x1a,
    (char)0x07, (char)0xfa, (char)0xb0, (char)0xdb, (char)0xb1,
    (char)0xfe, (char)0x18, (char)0x19, (char)0x12, (char)0x1d,
};

BYTE cw_rgca[isaMax];
WORD *cw_rgpca[isaMax];
BYTE cw_dirty;

/* The default attributes of the system ISAs, for color screens. */
static const BYTE rgcaColor[isaUserMin] = {
    0x17, /* isaBackground */
    0x71, /* isaHilite */
    0x78, /* isaGreyed */
    0x70, /* isaEnabled */
    0x78, /* isaDisabled */
    0x4f, /* isaAlert */
    0x70, /* isaDialogBox */
    0x70, /* isaPushButton */
    0x7f, /* isaButtonDown */
    0x70, /* isaListBox */
    0x70, /* isaScrollbar */
    0x70, /* isaElevator */
    0x70, /* isaMenuBox */
    0x70, /* isaMenu */
    0x07, /* isaMenuSelected */
    0x7f, /* isaMenuHilite */
    0x0f, /* isaMenuHiliteSel */
    0x1f, /* isaItemHiliteSel */
    0x7f, /* isaDialogAccel */
    0x08, /* isaShadow */
    0x07, /* isaEdit */
    0x30, /* isaStatusLine */
    0x17, /* isaBorder */
    0x1f, /* isaTitle */
};

/* The default attributes of the system ISAs, for monochrome screens. */
static const BYTE rgcaMono[isaUserMin] = {
    0x07, 0x70, 0x07, 0x70, 0x70, 0x70, 0x70, 0x70, 0x0f, 0x70, 0x70, 0x07,
    0x70, 0x70, 0x07, 0x7f, 0x0f, 0x0f, 0x7f, 0x08, 0x07, 0x70, 0x07, 0x0f,
};

/* Set the default attributes of all ISAs (color or monochrome). */
void
cw_defcolors(void)
{
    const BYTE *p = fMonochrome ? rgcaMono : rgcaColor;
    for (int i = 0; i < isaMax; i++) {
        cw_rgca[i] = i < isaUserMin ? p[i] : 0x07;
        cw_rgpca[i] = NULL;
    }
}

/* Return the text attribute of the ISA in di. */
BYTE
cw_ca(WORD di)
{
    WORD isa = di & 0xff;
    return isa < isaMax ? cw_rgca[isa] : 0x07;
}

/* ---- Clipping. ---- */

/* Set *pc to the whole screen. */
void
cw_screenrc(CWRC *pc)
{
    pc->l = 0;
    pc->t = 0;
    pc->r = cw_cols;
    pc->b = cw_rows;
}

/* Set *pc to the client area of pwnd, or to the screen for NULL. */
void
cw_clientrc(PWND pwnd, CWRC *pc)
{
    if (!pwnd) {
        cw_screenrc(pc);
        return;
    }
    pc->l = pwnd->arcClient.axLeft;
    pc->t = pwnd->arcClient.ayTop;
    pc->r = pwnd->arcClient.axRight;
    pc->b = pwnd->arcClient.ayBottom;
}

/* Return the cell value after drawing ch with the draw mode and ISA of di
 * on the cell value old. */
static uint16_t
drawcell(uint16_t old, BYTE ch, WORD di)
{
    BYTE ca = cw_ca(di), oca = (BYTE)(old >> 8), och = (BYTE)old;
    WORD isa = di & 0xff;
    WORD *map = isa < isaMax ? cw_rgpca[isa] : NULL;
    switch (di & 0xff00) {
    case dmText:
        return (uint16_t)((oca << 8) | ch);
    case dmForeBack:
        return (uint16_t)((ca << 8) | och);
    case dmFore:
        return (uint16_t)((((oca & 0xf0) | (ca & 0x0f)) << 8) | och);
    case dmBack:
        return (uint16_t)((((oca & 0x0f) | (ca & 0xf0)) << 8) | och);
    case dmTextFore:
        return (uint16_t)((((oca & 0xf0) | (ca & 0x0f)) << 8) | ch);
    case dmTextBack:
        return (uint16_t)((((oca & 0x0f) | (ca & 0xf0)) << 8) | ch);
    case dmTextMapB:
        return (uint16_t)(((map ? (BYTE)map[oca >> 4] : ca) << 8) | ch);
    case dmTextMapF:
        return (uint16_t)(((map ? (BYTE)map[oca & 15] : ca) << 8) | ch);
    case dmMapB:
        return (uint16_t)(((map ? (BYTE)map[oca >> 4] : ca) << 8) | och);
    case dmMapF:
        return (uint16_t)(((map ? (BYTE)map[oca & 15] : ca) << 8) | och);
    default:
        return (uint16_t)((ca << 8) | ch);
    }
}

/* Put one cell at (ax, ay): clipped to *pc, to the screen, and to the
 * windows over pwnd. */
void
cw_put(PWND pwnd, const CWRC *pc, int ax, int ay, BYTE ch, WORD di)
{
    if (ax < pc->l || ax >= pc->r || ay < pc->t || ay >= pc->b)
        return;
    if (ax < 0 || ay < 0 || ax >= cw_cols || ay >= cw_rows || !cw_buf)
        return;
    if (pwnd && !cw_visible(pwnd, ax, ay))
        return;
    uint16_t *p = &cw_buf[ay * cw_cols + ax];
    *p = drawcell(*p, ch, di);
    cw_dirty = 1;
}

/* Fill a dx by dy block at (ax, ay) with ch. */
void
cw_fill(PWND pwnd, const CWRC *pc, int ax, int ay, int dx, int dy, BYTE ch, WORD di)
{
    for (int y = ay; y < ay + dy; y++)
        for (int x = ax; x < ax + dx; x++)
            cw_put(pwnd, pc, x, y, ch, di);
}

/* Draw n characters of s (n < 0: to the NUL). With diHot != 0, a single
 * '&' is not drawn and the character after it is drawn with diHot; "&&"
 * draws one '&'. Return the number of cells. */
int
cw_text(PWND pwnd, const CWRC *pc, int ax, int ay, const char *s, int n, WORD di, WORD diHot)
{
    int x = ax, hot = 0;
    for (int i = 0; s && (n < 0 ? s[i] != 0 : i < n); i++) {
        BYTE c = (BYTE)s[i];
        if (diHot && c == '&' && !hot) {
            if (s[i + 1] == '&') {
                i++;
            } else {
                hot = 1;
                continue;
            }
        }
        cw_put(pwnd, pc, x++, ay, c, hot == 1 ? diHot : di);
        if (hot == 1)
            hot = 2;
    }
    return x - ax;
}

/* Draw a box with the characters of *pbox; the top line with diTop. */
void
cw_box(PWND pwnd, const CWRC *pc, int ax, int ay, int dx, int dy, const BOX *pbox, WORD diTop,
       WORD diRest)
{
    if (dx < 2 || dy < 2)
        return;
    int r = ax + dx - 1, b = ay + dy - 1;
    cw_put(pwnd, pc, ax, ay, (BYTE)pbox->chTopLeftCorner, diTop);
    cw_put(pwnd, pc, r, ay, (BYTE)pbox->chTopRightCorner, diTop);
    cw_fill(pwnd, pc, ax + 1, ay, dx - 2, 1, (BYTE)pbox->chTopSide, diTop);
    cw_put(pwnd, pc, ax, b, (BYTE)pbox->chBottomLeftCorner, diRest);
    cw_put(pwnd, pc, r, b, (BYTE)pbox->chBottomRightCorner, diRest);
    cw_fill(pwnd, pc, ax + 1, b, dx - 2, 1, (BYTE)pbox->chBottomSide, diRest);
    cw_fill(pwnd, pc, ax, ay + 1, 1, dy - 2, (BYTE)pbox->chLeftSide, diRest);
    cw_fill(pwnd, pc, r, ay + 1, 1, dy - 2, (BYTE)pbox->chRightSide, diRest);
}

/* Copy the cells of a block to new work memory. Return NULL when there
 * is no memory. */
WORD FAR *
cw_save(int ax, int ay, int dx, int dy)
{
    WORD FAR *p = (WORD FAR *)LpbAllocWorkFar((WORD)(dx * dy * 2));
    if (!p)
        return NULL;
    for (int y = 0; y < dy; y++)
        for (int x = 0; x < dx; x++) {
            int sx = ax + x, sy = ay + y;
            p[y * dx + x] = (sx >= 0 && sy >= 0 && sx < cw_cols && sy < cw_rows)
                                ? cw_buf[sy * cw_cols + sx]
                                : 0x0720;
        }
    return p;
}

/* Put back the cells of a block from cw_save and free the memory. */
void
cw_restore(WORD FAR *p, int ax, int ay, int dx, int dy)
{
    if (!p)
        return;
    for (int y = 0; y < dy; y++)
        for (int x = 0; x < dx; x++) {
            int sx = ax + x, sy = ay + y;
            if (sx >= 0 && sy >= 0 && sx < cw_cols && sy < cw_rows)
                cw_buf[sy * cw_cols + sx] = p[y * dx + x];
        }
    cw_dirty = 1;
    FreeWorkFar((BYTE FAR *)p);
}

/* Draw the shadow of a block: two columns at the right, one row below. */
void
cw_shadow(int ax, int ay, int dx, int dy)
{
    if (!diShadow)
        return;
    CWRC rc;
    cw_screenrc(&rc);
    WORD di = chShadow ? DiMake(dmNormal, diShadow & 0xff) : DiMake(dmForeBack, diShadow & 0xff);
    BYTE ch = (BYTE)chShadow;
    cw_fill(NULL, &rc, ax + dx, ay + 1, 2, dy, ch, di);
    cw_fill(NULL, &rc, ax + 2, ay + dy, dx - 2, 1, ch, di);
}

/* Return the number of cells of s when drawn with a '&' mark. */
int
cw_textlen(const char *s)
{
    int n = 0;
    for (; s && *s; s++) {
        if (*s == '&') {
            if (s[1] != '&')
                continue;
            s++;
        }
        n++;
    }
    return n;
}

/* Return c in upper case (ASCII). */
int
cw_upper(int c)
{
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}

/* Return the upper case letter after the first single '&' of s, or 0. */
int
cw_mnemonic(const char *s)
{
    for (; s && *s; s++) {
        if (*s == '&') {
            if (s[1] == '&') {
                s++;
                continue;
            }
            return cw_upper((BYTE)s[1]);
        }
    }
    return 0;
}

/* ---- Rectangles. ---- */

/* Set a rectangle. */
VOID
SetRect(PRRC prrc, RX rx1, RY ry1, RX rx2, RY ry2)
{
    prrc->rxLeft = (BYTE)rx1;
    prrc->ryTop = (BYTE)ry1;
    prrc->rxRight = (BYTE)rx2;
    prrc->ryBottom = (BYTE)ry2;
}

/* Return TRUE if the rectangle has no cells. */
BOOL
IsRectEmpty(PRRC prrc)
{
    return prrc->rxLeft >= prrc->rxRight || prrc->ryTop >= prrc->ryBottom;
}

/* Set *prrcDest to the intersection of two rectangles. Return TRUE if it
 * is not empty. */
BOOL
IntersectRect(PRRC prrcDest, PRRC prrcSrc1, PRRC prrcSrc2)
{
    RRC r;
    r.rxLeft = prrcSrc1->rxLeft > prrcSrc2->rxLeft ? prrcSrc1->rxLeft : prrcSrc2->rxLeft;
    r.ryTop = prrcSrc1->ryTop > prrcSrc2->ryTop ? prrcSrc1->ryTop : prrcSrc2->ryTop;
    r.rxRight = prrcSrc1->rxRight < prrcSrc2->rxRight ? prrcSrc1->rxRight : prrcSrc2->rxRight;
    r.ryBottom = prrcSrc1->ryBottom < prrcSrc2->ryBottom ? prrcSrc1->ryBottom : prrcSrc2->ryBottom;
    if (IsRectEmpty(&r))
        SetRectEmpty(&r);
    *prrcDest = r;
    return !IsRectEmpty(&r);
}

/* Set *prrcDest to the smallest rectangle that holds the two. */
VOID
UnionRect(PRRC prrcDest, PRRC prrcSrc1, PRRC prrcSrc2)
{
    RRC r;
    if (IsRectEmpty(prrcSrc1)) {
        *prrcDest = *prrcSrc2;
        return;
    }
    if (IsRectEmpty(prrcSrc2)) {
        *prrcDest = *prrcSrc1;
        return;
    }
    r.rxLeft = prrcSrc1->rxLeft < prrcSrc2->rxLeft ? prrcSrc1->rxLeft : prrcSrc2->rxLeft;
    r.ryTop = prrcSrc1->ryTop < prrcSrc2->ryTop ? prrcSrc1->ryTop : prrcSrc2->ryTop;
    r.rxRight = prrcSrc1->rxRight > prrcSrc2->rxRight ? prrcSrc1->rxRight : prrcSrc2->rxRight;
    r.ryBottom = prrcSrc1->ryBottom > prrcSrc2->ryBottom ? prrcSrc1->ryBottom : prrcSrc2->ryBottom;
    *prrcDest = r;
}

/* Return TRUE if (rx, ry) is in the rectangle. */
BOOL
PtInRect(PRRC prrc, RX rx, RY ry)
{
    return rx >= prrc->rxLeft && rx < prrc->rxRight && ry >= prrc->ryTop && ry < prrc->ryBottom;
}

/* Copy a rectangle. */
VOID
CopyRect(PRRC prrcDest, PRRC prrcSrc)
{
    *prrcDest = *prrcSrc;
}

/* Make a rectangle empty. */
VOID
SetRectEmpty(PRRC prrcDest)
{
    SetRect(prrcDest, 0, 0, 0, 0);
}

/* ---- Drawing in windows. ---- */

/* Draw cch characters of pch (cch -1: to the NUL) at (rx, ry). */
VOID
TextOut(PWND pwnd, RX rx, RY ry, char *pch, short cch, WORD di)
{
    CWRC rc;
    cw_clientrc(pwnd, &rc);
    cw_text(pwnd, &rc, AxOfRx(pwnd, rx), AyOfRy(pwnd, ry), pch, cch, di, 0);
}

/* Draw one character at (rx, ry). */
VOID
CharOut(PWND pwnd, RX rx, RY ry, char ch, WORD di)
{
    CWRC rc;
    cw_clientrc(pwnd, &rc);
    cw_put(pwnd, &rc, AxOfRx(pwnd, rx), AyOfRy(pwnd, ry), (BYTE)ch, di);
}

/* Draw one character, with (0, 0) at the top left corner of the window
 * (the corner of the border). */
VOID
CharOutBorder(PWND pwnd, RX rx, RY ry, char ch, WORD di)
{
    CWRC rc;
    if (!pwnd) {
        CharOut(NULL, rx, ry, ch, di);
        return;
    }
    rc.l = pwnd->arcWindow.axLeft;
    rc.t = pwnd->arcWindow.ayTop;
    rc.r = pwnd->arcWindow.axRight;
    rc.b = pwnd->arcWindow.ayBottom;
    cw_put(pwnd, &rc, rc.l + rx, rc.t + ry, (BYTE)ch, di);
}

/* Draw a box on the edge of the rectangle. */
VOID
DrawBox(PWND pwnd, PRRC prrc, PBOX pbox, WORD di)
{
    CWRC rc;
    cw_clientrc(pwnd, &rc);
    cw_box(pwnd, &rc, AxOfRx(pwnd, prrc->rxLeft), AyOfRy(pwnd, prrc->ryTop),
           prrc->rxRight - prrc->rxLeft, prrc->ryBottom - prrc->ryTop, pbox, di, di);
}

/* Fill a rectangle with the character ch. */
VOID
FillRrc(PWND pwnd, PRRC prrc, WORD ch, WORD di)
{
    CWRC rc;
    cw_clientrc(pwnd, &rc);
    cw_fill(pwnd, &rc, AxOfRx(pwnd, prrc->rxLeft), AyOfRy(pwnd, prrc->ryTop),
            prrc->rxRight - prrc->rxLeft, prrc->ryBottom - prrc->ryTop, (BYTE)ch, di);
}

/* Fill the client area of a window with spaces. */
VOID
FillWindow(PWND pwnd, WORD di)
{
    RRC rrc;
    GetClientRrc(pwnd, &rrc);
    FillRrc(pwnd, &rrc, ' ', di);
}

/* Move a block of cells inside the client area (the blocks can overlap). */
VOID
BltRrc(PWND pwnd, RX rxDest, RY ryDest, BYTE drx, BYTE dry, RX rxSrc, RY rySrc)
{
    CWRC rc;
    cw_clientrc(pwnd, &rc);
    int sx = AxOfRx(pwnd, rxSrc), sy = AyOfRy(pwnd, rySrc);
    int dx = AxOfRx(pwnd, rxDest), dy = AyOfRy(pwnd, ryDest);
    WORD FAR *p = cw_save(sx, sy, drx, dry);
    if (!p)
        return;
    for (int y = 0; y < dry; y++)
        for (int x = 0; x < drx; x++) {
            uint16_t c = p[y * drx + x];
            int ax = dx + x, ay = dy + y;
            if (ax >= rc.l && ax < rc.r && ay >= rc.t && ay < rc.b && ax < cw_cols && ay < cw_rows &&
                (!pwnd || cw_visible(pwnd, ax, ay)))
                cw_buf[ay * cw_cols + ax] = c;
        }
    FreeWorkFar((BYTE FAR *)p);
}

/* Return the number of words that SaveRrc needs for a rectangle. */
WORD
CwSizeRrc(PRRC prrc)
{
    if (IsRectEmpty(prrc))
        return 0;
    return (WORD)((prrc->rxRight - prrc->rxLeft) * (prrc->ryBottom - prrc->ryTop));
}

/* Return the number of bytes that SaveRrc needs for a rectangle. */
WORD
CbSizeRrc(PRRC prrc)
{
    return (WORD)(CwSizeRrc(prrc) * 2);
}

/* Save the cells of a rectangle of the client area in lpbBuff. */
VOID
SaveRrc(PWND pwnd, PRRC prrc, BYTE FAR *lpbBuff)
{
    WORD FAR *p = (WORD FAR *)lpbBuff;
    for (int y = prrc->ryTop; y < prrc->ryBottom; y++)
        for (int x = prrc->rxLeft; x < prrc->rxRight; x++) {
            int ax = AxOfRx(pwnd, x), ay = AyOfRy(pwnd, y);
            *p++ = (ax < cw_cols && ay < cw_rows && cw_buf) ? cw_buf[ay * cw_cols + ax] : 0x0720;
        }
}

/* Put back the cells that SaveRrc saved. */
VOID
RestoreRrc(PWND pwnd, PRRC prrc, BYTE FAR *lpbBuff)
{
    WORD FAR *p = (WORD FAR *)lpbBuff;
    for (int y = prrc->ryTop; y < prrc->ryBottom; y++)
        for (int x = prrc->rxLeft; x < prrc->rxRight; x++, p++) {
            int ax = AxOfRx(pwnd, x), ay = AyOfRy(pwnd, y);
            if (ax < cw_cols && ay < cw_rows && cw_buf)
                cw_buf[ay * cw_cols + ax] = *p;
        }
    cw_dirty = 1;
}

/* Draw the border of a WS_BORDER window: the box on the window rectangle,
 * the top line with diTop, and szTitle at the left of the top line. */
VOID
DrawBorder2(PWND pwnd, BOX *pbox, WORD diTop, WORD diRest, char *szTitle)
{
    if (!pwnd || !(pwnd->style & WS_BORDER))
        return;
    CWRC rc;
    rc.l = pwnd->arcWindow.axLeft;
    rc.t = pwnd->arcWindow.ayTop;
    rc.r = pwnd->arcWindow.axRight;
    rc.b = pwnd->arcWindow.ayBottom;
    cw_box(pwnd, &rc, rc.l, rc.t, rc.r - rc.l, rc.b - rc.t, pbox, diTop, diRest);
    int xTitle = rc.l + 1;
    if ((pwnd->style & WS_OVERLAP) && rc.r - rc.l >= 12) {
        /* The close button at the left and the zoom button at the right. */
        cw_put(pwnd, &rc, rc.l + 1, rc.t, '[', diTop);
        cw_put(pwnd, &rc, rc.l + 2, rc.t, (BYTE)inch.chClose, diTop);
        cw_put(pwnd, &rc, rc.l + 3, rc.t, ']', diTop);
        cw_put(pwnd, &rc, rc.r - 4, rc.t, '[', diTop);
        cw_put(pwnd, &rc, rc.r - 3, rc.t, (BYTE)inch.chZoomIn, diTop);
        cw_put(pwnd, &rc, rc.r - 2, rc.t, ']', diTop);
        xTitle = rc.l + 4;
    }
    if (szTitle && *szTitle) {
        int x = xTitle;
        cw_put(pwnd, &rc, x++, rc.t, ' ', diTop);
        x += cw_text(pwnd, &rc, x, rc.t, szTitle, -1, diTop, 0);
        cw_put(pwnd, &rc, x, rc.t, ' ', diTop);
    }
}

/* ---- Colors. ---- */

/* Set the colors of an ISA from 3-bit colors and the highlight bits. */
VOID
SetSysColor(ISA isa, WORD coBack, WORD coFore, BOOL fHiBack, BOOL fHiFore)
{
    SetIsaColor(isa, (WORD)((coFore & 7) | (fHiFore ? 8 : 0)), (WORD)((coBack & 7) | (fHiBack ? 8 : 0)));
}

/* Set the foreground and background colors (0 to 15) of an ISA. */
VOID
SetIsaColor(ISA isa, WORD coFore, WORD coBack)
{
    if (isa < isaMax)
        cw_rgca[isa] = (BYTE)(((coBack & 15) << 4) | (coFore & 15));
}

/* Get the foreground and background colors of an ISA. */
VOID
GetIsaColor(ISA isa, WORD *pcoFore, WORD *pcoBack)
{
    BYTE ca = isa < isaMax ? cw_rgca[isa] : 0x07;
    if (pcoFore)
        *pcoFore = ca & 15;
    if (pcoBack)
        *pcoBack = ca >> 4;
}

/* Set the 16 attributes that the map draw modes use for an ISA. The
 * array must stay in memory. NULL stops the map. */
VOID
SetRgca(ISA isa, WORD *rgca)
{
    if (isa < isaMax)
        cw_rgpca[isa] = rgca;
}

/* Text modes have no font attributes: nothing to do. */
VOID
SetIsaFfont(ISA isa, WORD ffont)
{
    (void)isa;
    (void)ffont;
}
