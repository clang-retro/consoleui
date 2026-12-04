/* The Standard Dialog Manager (SDM) of Character Windows: modal dialogs
 * from DLG templates, their items, and MessageBox.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <stdlib.h>
#include <string.h>

#define CCH_EDIT 256

/* An item of a running dialog. */
typedef struct {
    TM *ptm;
    PFN_DLG pfnItem;  /* from tmItemProc */
    WORD wItem;
    WORD val;         /* check box, radio group, list box selection */
    BYTE fEnabled;
    int iGroup;       /* a radio or toggle button: its group item */
    int ax, ay;       /* the screen position */
    PWND pwnd;        /* an edit item or a list box */
    char *sz;         /* text from SetTmcText (malloc) */
} DITEM;

/* A running dialog. */
typedef struct DS {
    DLG *pdlg;
    HCAB hcab;
    PWND pwnd;
    DITEM *rgdi;
    int cdi;
    int iFocus;
    int iDefault;
    BYTE fEnd, fInTerm;
    TMC tmcEnd;
    int ax, ay, dx, dy;
    WORD FAR *pwSave;
    PWND pwndFocusOld;
    PWND pwndCaptureOld;
    struct DS *pdsPrev;
} DS;

static DS *pdsCur;
static char rgchOld[CCH_EDIT], rgchNew[CCH_EDIT];

/* ---- Items. ---- */

/* Return the item index of tmc in the current dialog, or -1. */
static int
iOfTmc(DS *pds, TMC tmc)
{
    for (int i = 0; pds && i < pds->cdi; i++)
        if (pds->rgdi[i].ptm->tmc == tmc && tmc != tmcNull)
            return i;
    return -1;
}

/* Return the TMC of an item (a radio button gives its group). */
static TMC
tmcOf(DS *pds, int i)
{
    DITEM *pdi = &pds->rgdi[i];
    return pdi->iGroup >= 0 ? pds->rgdi[pdi->iGroup].ptm->tmc : pdi->ptm->tmc;
}

/* Return the text of an item. */
static char *
textOf(DITEM *pdi)
{
    return pdi->sz ? pdi->sz : (pdi->ptm->sz ? pdi->ptm->sz : "");
}

/* Return the type of an item. */
static TMT
tmtOf(DS *pds, int i)
{
    return pds->rgdi[i].ptm->tmt;
}

/* Return TRUE if the item can take the focus. */
static BOOL
canFocus(DS *pds, int i)
{
    DITEM *pdi = &pds->rgdi[i];
    if (!pdi->fEnabled || (pdi->iGroup >= 0 && !pds->rgdi[pdi->iGroup].fEnabled))
        return FALSE;
    switch (pdi->ptm->tmt) {
    case tmtPushButton:
    case tmtCheckBox:
    case tmtToggleBox:
    case tmtEdit:
    case tmtListBox:
        return TRUE;
    case tmtRadioButton:
    case tmtToggleButton:
        /* The group is one stop: the selected button. */
        return pds->rgdi[pdi->iGroup].val == (WORD)(i - pdi->iGroup - 1) ||
               (pds->rgdi[pdi->iGroup].val == uNinchRadio && i == pdi->iGroup + 1);
    }
    return FALSE;
}

/* Call the global dialog procedure, the item procedure and the dialog
 * procedure. Return FALSE if one refuses. */
static BOOL
callDlg(DS *pds, DLM dlm, int i, WORD wNew, WORD wOld)
{
    TMC tmc = i >= 0 ? tmcOf(pds, i) : tmcNull;
    if (!FGlobalDialogProc(dlm, tmc, wNew, wOld, 0))
        return FALSE;
    if (i >= 0) {
        DITEM *pdi = &pds->rgdi[pds->rgdi[i].iGroup >= 0 ? pds->rgdi[i].iGroup : i];
        if (pdi->pfnItem && !pdi->pfnItem(dlm, tmc, wNew, wOld, pdi->wItem))
            return FALSE;
    }
    if (pds->pdlg->pfnDlg && !pds->pdlg->pfnDlg(dlm, tmc, wNew, wOld, 0))
        return FALSE;
    return TRUE;
}

/* ---- Drawing. ---- */

/* Draw text with a '&' mnemonic, aligned in a field of dx cells. */
static void
drawText(DS *pds, int ax, int ay, int dx, const char *sz, WORD ftm, WORD di, WORD diHot)
{
    CWRC rc;
    cw_clientrc(pds->pwnd, &rc);
    int n = cw_textlen(sz);
    cw_fill(pds->pwnd, &rc, ax, ay, dx, 1, ' ', di);
    if (ftm & ftmCenter)
        ax += (dx - n) / 2;
    else if (ftm & ftmRight)
        ax += dx - n;
    cw_text(pds->pwnd, &rc, ax, ay, sz, -1, di, diHot);
}

/* Draw one item (not the windows of edit items and list boxes). */
static void
drawItem(DS *pds, int i)
{
    DITEM *pdi = &pds->rgdi[i];
    TM *ptm = pdi->ptm;
    CWRC rc;
    cw_clientrc(pds->pwnd, &rc);
    BOOL fOn = pdi->fEnabled && (pdi->iGroup < 0 || pds->rgdi[pdi->iGroup].fEnabled);
    WORD di = fOn ? isaDialogBox : isaGreyed;
    WORD diHot = fOn ? isaDialogAccel : isaGreyed;
    switch (ptm->tmt) {
    case tmtStaticText:
    case tmtFormattedText:
    case tmtTrackingText:
        drawText(pds, pdi->ax, pdi->ay, ptm->drx, textOf(pdi), ptm->ftm, di,
                 ptm->tmt == tmtStaticText ? diHot : 0);
        break;
    case tmtGroupBox:
        cw_box(pds->pwnd, &rc, pdi->ax, pdi->ay, ptm->drx, ptm->dry, &boxSingle, di, di);
        if (*textOf(pdi)) {
            cw_put(pds->pwnd, &rc, pdi->ax + 1, pdi->ay, ' ', di);
            int n = cw_text(pds->pwnd, &rc, pdi->ax + 2, pdi->ay, textOf(pdi), -1, di, diHot);
            cw_put(pds->pwnd, &rc, pdi->ax + 2 + n, pdi->ay, ' ', di);
        }
        break;
    case tmtPushButton: {
        BOOL fDef = i == pds->iDefault;
        WORD diB = fOn ? isaPushButton : isaGreyed;
        WORD diE = fDef && fOn ? isaDialogAccel : diB;
        cw_fill(pds->pwnd, &rc, pdi->ax, pdi->ay, ptm->drx, 1, ' ', diB);
        cw_put(pds->pwnd, &rc, pdi->ax, pdi->ay, '<', diE);
        cw_put(pds->pwnd, &rc, pdi->ax + ptm->drx - 1, pdi->ay, '>', diE);
        int n = cw_textlen(textOf(pdi));
        cw_text(pds->pwnd, &rc, pdi->ax + (ptm->drx - n) / 2, pdi->ay, textOf(pdi), -1, diB,
                fOn ? isaDialogAccel : diB);
        break;
    }
    case tmtCheckBox:
    case tmtToggleBox: {
        char ch = pdi->val == wNinchCheck ? '?' : (pdi->val ? 'X' : ' ');
        cw_put(pds->pwnd, &rc, pdi->ax, pdi->ay, '[', di);
        cw_put(pds->pwnd, &rc, pdi->ax + 1, pdi->ay, (BYTE)ch, di);
        cw_put(pds->pwnd, &rc, pdi->ax + 2, pdi->ay, ']', di);
        drawText(pds, pdi->ax + 3, pdi->ay, ptm->drx - 3, "", 0, di, 0);
        cw_text(pds->pwnd, &rc, pdi->ax + 4, pdi->ay, textOf(pdi), -1, di, diHot);
        break;
    }
    case tmtRadioButton:
    case tmtToggleButton: {
        BOOL fSel = pds->rgdi[pdi->iGroup].val == (WORD)(i - pdi->iGroup - 1);
        cw_put(pds->pwnd, &rc, pdi->ax, pdi->ay, '(', di);
        cw_put(pds->pwnd, &rc, pdi->ax + 1, pdi->ay, fSel ? (BYTE)inch.chBullet : ' ', di);
        cw_put(pds->pwnd, &rc, pdi->ax + 2, pdi->ay, ')', di);
        drawText(pds, pdi->ax + 3, pdi->ay, ptm->drx - 3, "", 0, di, 0);
        cw_text(pds->pwnd, &rc, pdi->ax + 4, pdi->ay, textOf(pdi), -1, di, diHot);
        break;
    }
    case tmtListBox:
        cw_box(pds->pwnd, &rc, pdi->ax, pdi->ay, ptm->drx, ptm->dry, &boxSingle, di, di);
        break;
    case tmtEdit:
        if (pdi->pwnd)
            EnableWindow(pdi->pwnd, fOn);
        break;
    }
}

/* Draw the radio buttons of a group. */
static void
drawGroup(DS *pds, int iGroup)
{
    for (int i = iGroup + 1; i < pds->cdi && pds->rgdi[i].iGroup == iGroup; i++)
        drawItem(pds, i);
}

/* Put the dialog cursor on the item with the focus (items that are not
 * windows). */
static void
placeCursor(DS *pds)
{
    if (pds->iFocus < 0)
        return;
    DITEM *pdi = &pds->rgdi[pds->iFocus];
    if (pdi->pwnd)
        return;
    int x = pdi->ax + 1;
    if (pdi->ptm->tmt == tmtPushButton)
        x = pdi->ax + (pdi->ptm->drx - cw_textlen(textOf(pdi))) / 2;
    MoveCursor(pds->pwnd, (RX)RxOfAx(pds->pwnd, x), (RY)RyOfAy(pds->pwnd, pdi->ay));
    EnableCursor(pds->pwnd, TRUE);
}

/* The window procedure of the dialog window: draw the box and the items;
 * take the keys that edit items and list boxes do not use. */
static LONG FAR PASCAL dlgKeyProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam);

/* Draw the whole dialog (the windows draw themselves after it). */
static void
paintDialog(DS *pds)
{
    PWND pwnd = pds->pwnd;
    CWRC rc;
    rc.l = pwnd->arcWindow.axLeft;
    rc.t = pwnd->arcWindow.ayTop;
    rc.r = pwnd->arcWindow.axRight;
    rc.b = pwnd->arcWindow.ayBottom;
    cw_fill(pwnd, &rc, rc.l, rc.t, rc.r - rc.l, rc.b - rc.t, ' ', isaDialogBox);
    cw_box(pwnd, &rc, rc.l, rc.t, rc.r - rc.l, rc.b - rc.t, &boxSingle, isaDialogBox, isaDialogBox);
    const char *szTitle = pds->pdlg->szTitle;
    if (szTitle && *szTitle) {
        int n = (int)strlen(szTitle);
        int x = rc.l + (rc.r - rc.l - n - 2) / 2;
        cw_put(pwnd, &rc, x, rc.t, ' ', isaDialogBox);
        cw_text(pwnd, &rc, x + 1, rc.t, szTitle, n, isaDialogBox, 0);
        cw_put(pwnd, &rc, x + 1 + n, rc.t, ' ', isaDialogBox);
    }
    for (int i = 0; i < pds->cdi; i++)
        drawItem(pds, i);
}

/* ---- Focus. ---- */

/* Give the focus to item i (send dlmKillFocus and dlmSetFocus). */
static void
focusItem(DS *pds, int i)
{
    int iOld = pds->iFocus;
    if (i == iOld && (i < 0 || !pds->rgdi[i].pwnd || cw_pwndFocus == pds->rgdi[i].pwnd))
        return;
    if (iOld >= 0 && i != iOld)
        callDlg(pds, dlmKillFocus, iOld, 0, 0);
    pds->iFocus = i;
    int iDefOld = pds->iDefault;
    if (i >= 0 && tmtOf(pds, i) == tmtPushButton) {
        pds->iDefault = i;
    } else {
        pds->iDefault = -1;
        for (int k = 0; k < pds->cdi; k++)
            if (tmtOf(pds, k) == tmtPushButton && (pds->rgdi[k].ptm->ftm & ftmDefault))
                pds->iDefault = k;
    }
    if (iDefOld != pds->iDefault) {
        if (iDefOld >= 0)
            drawItem(pds, iDefOld);
        if (pds->iDefault >= 0)
            drawItem(pds, pds->iDefault);
    }
    if (i < 0)
        return;
    DITEM *pdi = &pds->rgdi[i];
    if (pdi->pwnd) {
        EnableCursor(pds->pwnd, FALSE);
        SetFocus(pdi->pwnd);
        if (pdi->ptm->tmt == tmtEdit)
            SendMessage(pdi->pwnd, EM_SETSEL, 0, (LPARAM)MAKELONG(0, 32767));
    } else {
        SetFocus(pds->pwnd);
        placeCursor(pds);
    }
    if (i != iOld)
        callDlg(pds, dlmSetFocus, i, 0, 0);
}

/* Move the focus to the next (d = 1) or the previous (d = -1) item that
 * can take it. */
static void
tabFocus(DS *pds, int d)
{
    int i = pds->iFocus;
    for (int k = 0; k < pds->cdi; k++) {
        i = (i + d + pds->cdi) % pds->cdi;
        if (canFocus(pds, i)) {
            focusItem(pds, i);
            return;
        }
    }
}

/* ---- Values and the CAB. ---- */

/* Return the address of the WORD at iag of the CAB. */
static WORD *
pwOfIag(DS *pds, WORD iag)
{
    return (WORD *)((char *)*pds->hcab + iag);
}

/* Return the string of the handle at iag of the CAB (or ""). */
static char *
szOfIag(DS *pds, WORD iag)
{
    VOID **h = *(VOID ***)((char *)*pds->hcab + iag);
    return h ? HeapLock(h) : "";
}

/* Find the list string sz. Return its index, or uNinchList. */
static WORD
findString(PWND pwnd, const char *sz)
{
    CWLISTBOX *plb = (CWLISTBOX *)pwnd->pvCw;
    SZI *rg = (SZI *)plb->rgszi;
    for (WORD i = 0; i < plb->csz; i++)
        if (strcmp(rg[i].sz, sz) == 0)
            return i;
    return uNinchList;
}

/* Format the text of a formatted text item from the CAB. */
static void
formatItem(DS *pds, int i)
{
    DITEM *pdi = &pds->rgdi[i];
    TM *ptm = pdi->ptm;
    if (!pds->hcab || ptm->iag == iagNil || !ptm->pfnParse)
        return;
    char sz[CCH_EDIT];
    sz[0] = 0;
    ptm->pfnParse(tmmFormat, sz, (void **)pds->hcab, ptm->tmc, ptm->wParam, ptm->iag);
    free(pdi->sz);
    pdi->sz = (char *)malloc(strlen(sz) + 1);
    if (pdi->sz)
        strcpy(pdi->sz, sz);
}

/* Set the values of the items from the CAB. */
static void
loadCab(DS *pds)
{
    for (int i = 0; i < pds->cdi; i++) {
        DITEM *pdi = &pds->rgdi[i];
        TM *ptm = pdi->ptm;
        if (!pds->hcab || ptm->iag == iagNil)
            continue;
        switch (ptm->tmt) {
        case tmtEdit:
            if (ptm->pfnParse) {
                char sz[CCH_EDIT];
                sz[0] = 0;
                ptm->pfnParse(tmmFormat, sz, (void **)pds->hcab, ptm->tmc, ptm->wParam, ptm->iag);
                SetEditText(pdi->pwnd, sz, FALSE);
            } else {
                SetEditText(pdi->pwnd, szOfIag(pds, ptm->iag), FALSE);
            }
            break;
        case tmtCheckBox:
        case tmtToggleBox:
        case tmtRadioGroup:
        case tmtToggleGroup:
            pdi->val = *pwOfIag(pds, ptm->iag);
            break;
        case tmtListBox:
            pdi->val = (ptm->ftm & ftmListString) ? findString(pdi->pwnd, szOfIag(pds, ptm->iag))
                                                  : *pwOfIag(pds, ptm->iag);
            SendMessage(pdi->pwnd, LB_SETCURSEL, pdi->val, 0);
            break;
        case tmtFormattedText:
            formatItem(pds, i);
            break;
        }
    }
}

/* Put the values of the items in the CAB. Return FALSE (and put the focus
 * on the item) when a parse procedure refuses a value. */
static BOOL
storeCab(DS *pds)
{
    if (!pds->hcab)
        return TRUE;
    for (int i = 0; i < pds->cdi; i++) {
        DITEM *pdi = &pds->rgdi[i];
        TM *ptm = pdi->ptm;
        if (ptm->iag == iagNil)
            continue;
        switch (ptm->tmt) {
        case tmtEdit: {
            char sz[CCH_EDIT];
            GetEditText(pdi->pwnd, sz, sizeof sz);
            if (ptm->pfnParse) {
                if (!ptm->pfnParse(tmmParse, sz, (void **)pds->hcab, ptm->tmc, ptm->wParam, ptm->iag)) {
                    focusItem(pds, i);
                    return FALSE;
                }
            } else {
                SzToCab(pds->hcab, sz, ptm->iag);
            }
            break;
        }
        case tmtCheckBox:
        case tmtToggleBox:
        case tmtRadioGroup:
        case tmtToggleGroup:
            *pwOfIag(pds, ptm->iag) = pdi->val;
            break;
        case tmtListBox:
            pdi->val = (WORD)SendMessage(pdi->pwnd, LB_GETCURSEL, 0, 0);
            if (ptm->ftm & ftmListString) {
                char sz[CCH_EDIT];
                SendMessage(pdi->pwnd, LB_GETTEXT, WParamOfPv(sz), (LPARAM)MAKELONG(0, sizeof sz));
                SzToCab(pds->hcab, sz, ptm->iag);
            } else {
                *pwOfIag(pds, ptm->iag) = pdi->val;
            }
            break;
        }
    }
    return TRUE;
}

/* Try to end the dialog with tmc: put the values in the CAB (not for
 * tmcCancel) and ask the dialog procedure with dlmTerm. */
static BOOL
tryEnd(DS *pds, TMC tmc)
{
    if (pds->fInTerm) {
        pds->fEnd = 1;
        pds->tmcEnd = tmc;
        return TRUE;
    }
    if (tmc != tmcCancel && !storeCab(pds))
        return FALSE;
    pds->fInTerm = 1;
    BOOL f = callDlg(pds, dlmTerm, iOfTmc(pds, tmc), tmc, 0);
    pds->fInTerm = 0;
    if (!f)
        return FALSE;
    pds->fEnd = 1;
    pds->tmcEnd = tmc;
    return TRUE;
}

/* ---- Actions. ---- */

/* Update the edit item of a combo list box and the tracking texts after a
 * change of the selection of list box i. */
static void
listChanged(DS *pds, int i)
{
    DITEM *pdi = &pds->rgdi[i];
    char sz[CCH_EDIT];
    sz[0] = 0;
    SendMessage(pdi->pwnd, LB_GETTEXT, WParamOfPv(sz), (LPARAM)MAKELONG(0, sizeof sz));
    pdi->val = (WORD)SendMessage(pdi->pwnd, LB_GETCURSEL, 0, 0);
    if (pdi->ptm->ftm & ftmCombo) {
        int iEdit = iOfTmc(pds, pdi->ptm->wParam);
        if (iEdit >= 0 && pds->rgdi[iEdit].pwnd)
            SetEditText(pds->rgdi[iEdit].pwnd, sz, TRUE);
    }
    for (int k = 0; k < pds->cdi; k++) {
        DITEM *pdk = &pds->rgdi[k];
        if (pdk->ptm->tmt == tmtTrackingText && pdk->ptm->wParam == pdi->ptm->tmc) {
            free(pdk->sz);
            pdk->sz = (char *)malloc(strlen(sz) + 1);
            if (pdk->sz)
                strcpy(pdk->sz, sz);
            drawItem(pds, k);
        }
    }
}

/* Push button i: send dlmClick, then end the dialog for a dismiss
 * button. */
static void
pushButton(DS *pds, int i)
{
    DITEM *pdi = &pds->rgdi[i];
    if (!pdi->fEnabled)
        return;
    if (!callDlg(pds, dlmClick, i, 0, 0))
        return;
    if ((pdi->ptm->ftm & ftmDismiss) || pdi->ptm->tmc == tmcOK || pdi->ptm->tmc == tmcCancel)
        tryEnd(pds, pdi->ptm->tmc);
}

/* Set the value of a check box or a radio group (item i) because of the
 * user; send dlmClick, and put the old value back if it is refused. */
static void
userValue(DS *pds, int i, WORD val)
{
    DITEM *pdi = &pds->rgdi[i];
    WORD old = pdi->val;
    if (val == old)
        return;
    pdi->val = val;
    if (!callDlg(pds, dlmClick, i, val, old))
        pdi->val = old;
    if (pdi->ptm->tmt == tmtRadioGroup || pdi->ptm->tmt == tmtToggleGroup)
        drawGroup(pds, i);
    else
        drawItem(pds, i);
}

/* Activate item i as the user did with its mnemonic or a click. */
static void
activate(DS *pds, int i)
{
    DITEM *pdi = &pds->rgdi[i];
    if (!pdi->fEnabled)
        return;
    switch (pdi->ptm->tmt) {
    case tmtStaticText:
    case tmtGroupBox:
        for (int k = i + 1; k < pds->cdi; k++)
            if (canFocus(pds, k) || (pds->rgdi[k].iGroup >= 0 && pds->rgdi[k].fEnabled)) {
                if (canFocus(pds, k))
                    focusItem(pds, k);
                else
                    activate(pds, k);
                return;
            }
        break;
    case tmtPushButton:
        focusItem(pds, i);
        pushButton(pds, i);
        break;
    case tmtCheckBox:
    case tmtToggleBox:
        focusItem(pds, i);
        userValue(pds, i, pdi->val == 1 ? 0 : 1);
        break;
    case tmtRadioButton:
    case tmtToggleButton:
        userValue(pds, pdi->iGroup, (WORD)(i - pdi->iGroup - 1));
        focusItem(pds, i);
        break;
    case tmtEdit:
    case tmtListBox:
        focusItem(pds, i);
        break;
    }
}

/* Return the item with the mnemonic letter c, or -1. */
static int
iOfMnemonic(DS *pds, int c)
{
    for (int i = 0; i < pds->cdi; i++) {
        DITEM *pdi = &pds->rgdi[i];
        switch (pdi->ptm->tmt) {
        case tmtStaticText:
        case tmtGroupBox:
        case tmtPushButton:
        case tmtCheckBox:
        case tmtToggleBox:
        case tmtRadioButton:
        case tmtToggleButton:
            if (cw_mnemonic(textOf(pdi)) == c && pdi->fEnabled)
                return i;
        }
    }
    return -1;
}

/* Handle a dialog key: Tab, Enter, Esc, the arrows of radio groups,
 * space, F1 and the mnemonics. Other keys go to the dialog procedure as
 * dlmKey. */
static void
dialogKey(DS *pds, WPARAM w, WORD kk)
{
    int i = pds->iFocus;
    DITEM *pdi = i >= 0 ? &pds->rgdi[i] : NULL;
    TMT tmt = pdi ? pdi->ptm->tmt : tmtEnd;
    switch (w) {
    case VK_TAB:
        tabFocus(pds, (kk & KK_SHIFT) ? -1 : 1);
        return;
    case VK_ESCAPE:
        tryEnd(pds, tmcCancel);
        return;
    case VK_RETURN:
        if (pds->iDefault >= 0)
            pushButton(pds, pds->iDefault);
        return;
    case VK_HELP_KEY:
        Help(hemDialog, pds->pdlg->hid, pds->pdlg, kk);
        return;
    case ' ':
        if (tmt == tmtPushButton || tmt == tmtCheckBox || tmt == tmtToggleBox) {
            activate(pds, i);
            return;
        }
        break;
    case VK_UP:
    case VK_DOWN:
    case VK_LEFT:
    case VK_RIGHT:
        if (tmt == tmtRadioButton || tmt == tmtToggleButton) {
            int g = pdi->iGroup, n = 0;
            while (g + 1 + n < pds->cdi && pds->rgdi[g + 1 + n].iGroup == g)
                n++;
            int d = (w == VK_UP || w == VK_LEFT) ? -1 : 1;
            int k = (int)(i - g - 1);
            for (int c = 0; c < n; c++) {
                k = (k + d + n) % n;
                if (pds->rgdi[g + 1 + k].fEnabled)
                    break;
            }
            userValue(pds, g, (WORD)k);
            focusItem(pds, g + 1 + k);
            return;
        }
        if (w == VK_UP || w == VK_LEFT)
            tabFocus(pds, -1);
        else
            tabFocus(pds, 1);
        return;
    }
    int c = 0;
    WORD vk = kk & KK_VK;
    if (vk >= VK_A && vk <= VK_A + 25)
        c = 'A' + vk - VK_A;
    else if (vk >= VK_0 && vk <= VK_0 + 9)
        c = '0' + vk - VK_0;
    else if (w > ' ' && w < 256)
        c = cw_upper((int)w);
    BOOL fText = tmt == tmtEdit || tmt == tmtListBox;
    if (c && ((kk & KK_ALT) || !fText)) {
        int k = iOfMnemonic(pds, c);
        if (k >= 0) {
            activate(pds, k);
            return;
        }
    }
    callDlg(pds, dlmKey, i, (WORD)w, kk);
}

/* The window procedure of the dialog window and the place where edit
 * items and list boxes send what they do not use. */
static LONG FAR PASCAL
dlgKeyProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam)
{
    DS *pds = pdsCur;
    if (!pds || pwnd != pds->pwnd)
        return 0;
    switch (message) {
    case WM_PAINT:
        paintDialog(pds);
        return 0;
    case WM_SETFOCUS:
        placeCursor(pds);
        return 0;
    case WM_CHAR:
        dialogKey(pds, wParam, HIWORD(lParam));
        return 0;
    case WM_LISTBOX_COMMAND: {
        int i = iOfTmc(pds, (TMC)wParam);
        if (i < 0)
            return 0;
        WORD lbn = HIWORD(lParam);
        if (lbn == LBN_SELCHANGE) {
            WORD old = pds->rgdi[i].val;
            listChanged(pds, i);
            callDlg(pds, dlmChange, i, pds->rgdi[i].val, old);
        } else if (lbn == LBN_DBLCLK) {
            if (!callDlg(pds, dlmDblClk, i, pds->rgdi[i].val, 0))
                return 0;
            if (pds->iDefault >= 0)
                pushButton(pds, pds->iDefault);
        }
        return 0;
    }
    }
    return 0;
}

/* Handle a mouse record in the dialog. */
static void
dialogMouse(DS *pds, const CWIN *pin)
{
    const struct cwev *e = &pin->ev;
    PWND pwndHit = cw_pwndCapture ? cw_pwndCapture : cw_hit(e->x, e->y);
    PWND p = pwndHit;
    while (p && p != pds->pwnd)
        p = p->pwndParent;
    if (!p) {
        if (e->type == EV_DOWN)
            Beep();
        return;
    }
    if (pwndHit != pds->pwnd) {
        if (e->type == EV_DOWN) {
            for (int i = 0; i < pds->cdi; i++) {
                PWND q = pwndHit;
                while (q && q != pds->rgdi[i].pwnd)
                    q = q->pwndParent;
                if (q && pds->rgdi[i].fEnabled)
                    focusItem(pds, i);
            }
        }
        if (pwndHit->fEnabled)
            cw_mousemsg(pwndHit, pin);
        return;
    }
    if (e->type != EV_DOWN)
        return;
    for (int i = 0; i < pds->cdi; i++) {
        DITEM *pdi = &pds->rgdi[i];
        TM *ptm = pdi->ptm;
        if (pdi->pwnd || ptm->tmt == tmtRadioGroup || ptm->tmt == tmtToggleGroup)
            continue;
        if (e->x >= pdi->ax && e->x < pdi->ax + ptm->drx && e->y >= pdi->ay &&
            e->y < pdi->ay + (ptm->dry ? ptm->dry : 1)) {
            if (ptm->tmt == tmtPushButton || ptm->tmt == tmtCheckBox || ptm->tmt == tmtToggleBox ||
                ptm->tmt == tmtRadioButton || ptm->tmt == tmtToggleButton) {
                activate(pds, i);
                return;
            }
        }
    }
    callDlg(pds, e->dbl ? dlmDblClk : dlmClientMouse, -1, (WORD)(e->x - pds->pwnd->arcClient.axLeft),
            (WORD)(e->y - pds->pwnd->arcClient.ayTop));
}

/* Send dlmIdle to the current dialog. */
static void
dialogIdle(void)
{
    if (pdsCur)
        callDlg(pdsCur, dlmIdle, -1, 0, 0);
}

/* ---- Making and running a dialog. ---- */

/* Return the sub-dialog flags of the CAB (0xffff when there are none). */
static WORD
sabOf(HCAB hcab)
{
    if (!hcab || !((*hcab)->cagHandle & fCabSab))
        return 0xffff;
    return *(WORD *)((char *)*hcab + sizeof(CABH));
}

/* Make the window of an edit item or a list box (and its scroll bar). */
static PWND
makeWindow(DS *pds, DITEM *pdi)
{
    TM *ptm = pdi->ptm;
    PWND pwnd;
    if (ptm->tmt == tmtEdit) {
        pwnd = cw_newwnd(sizeof(CWEDIT) + CCH_EDIT);
        if (!pwnd)
            return NULL;
        CWEDIT *ped = (CWEDIT *)pwnd->pvCw;
        ped->cwk = cwkEdit;
        ped->isa = isaEdit;
        ped->isaSel = isaHilite;
        ped->chFill = ' ';
        ped->rgch = (char *)(ped + 1);
        ped->cchMax = CCH_EDIT;
        ped->cchFixed = -1;
        pwnd->style = WS_CHILD | WS_EDIT;
        pwnd->pfnWndProc = EditWndProc;
        pwnd->arcWindow.axLeft = (BYTE)pdi->ax;
        pwnd->arcWindow.ayTop = (BYTE)pdi->ay;
        pwnd->arcWindow.axRight = (BYTE)(pdi->ax + ptm->drx);
        pwnd->arcWindow.ayBottom = (BYTE)(pdi->ay + 1);
    } else {
        pwnd = cw_newwnd(sizeof(CWLISTBOX));
        if (!pwnd)
            return NULL;
        CWLISTBOX *plb = (CWLISTBOX *)pwnd->pvCw;
        plb->cwk = cwkListBox;
        plb->isaNormal = isaListBox;
        plb->isaSelect = isaHilite;
        plb->ctickRep = 2;
        plb->isz = iszNil;
        pwnd->style = WS_CHILD | WS_LISTBOX | WS_BORDER;
        pwnd->pfnWndProc = ListBoxWndProc;
        pwnd->arcWindow.axLeft = (BYTE)pdi->ax;
        pwnd->arcWindow.ayTop = (BYTE)pdi->ay;
        pwnd->arcWindow.axRight = (BYTE)(pdi->ax + ptm->drx);
        pwnd->arcWindow.ayBottom = (BYTE)(pdi->ay + ptm->dry);
        PWND pwndSb = cw_newwnd(sizeof(CWSCROLL));
        if (pwndSb) {
            CWSCROLL *psb = (CWSCROLL *)pwndSb->pvCw;
            psb->cwk = cwkScroll;
            psb->fVert = TRUE;
            psb->ctickRep = 1;
            pwndSb->style = WS_CHILD | WS_SCROLL | SBS_VERT;
            pwndSb->pfnWndProc = ScrollBarWndProc;
            pwndSb->arcWindow.axLeft = (BYTE)(pdi->ax + ptm->drx - 1);
            pwndSb->arcWindow.axRight = (BYTE)(pdi->ax + ptm->drx);
            pwndSb->arcWindow.ayTop = (BYTE)(pdi->ay + 1);
            pwndSb->arcWindow.ayBottom = (BYTE)(pdi->ay + ptm->dry - 1);
            cw_calcclient(pwndSb);
            AddChild(pwnd, pwndSb);
        }
    }
    pwnd->id = ptm->tmc;
    cw_calcclient(pwnd);
    AddChild(pds->pwnd, pwnd);
    return pwnd;
}

/* Free the window of an item. */
static void
freeWindow(PWND pwnd)
{
    if (!pwnd)
        return;
    if ((pwnd->style & WS_TYPE) == WS_LISTBOX)
        SendMessage(pwnd, LB_RESETCONTENT, 0, 0);
    while (pwnd->pwndChild) {
        PWND p = pwnd->pwndChild;
        RemoveChild(p);
        free(p);
    }
    free(pwnd);
}

/* Make the items of a dialog. Return FALSE when there is no memory. */
static BOOL
makeItems(DS *pds)
{
    TM *rgtm = pds->pdlg->rgtm;
    int ctm = 0;
    while (rgtm[ctm].tmt != tmtEnd)
        ctm++;
    pds->rgdi = (DITEM *)calloc(ctm ? ctm : 1, sizeof(DITEM));
    if (!pds->rgdi)
        return FALSE;
    WORD sab = sabOf(pds->hcab);
    BOOL fExist = TRUE;
    int iGroup = -1;
    for (int k = 0; k < ctm; k++) {
        TM *ptm = &rgtm[k];
        if (ptm->tmt == tmtCond) {
            fExist = ptm->wParam == 0 || (sab & ptm->wParam) != 0;
            continue;
        }
        if (ptm->tmt == tmtItemProc) {
            if (fExist && pds->cdi > 0) {
                pds->rgdi[pds->cdi - 1].pfnItem = ptm->pfnItem;
                pds->rgdi[pds->cdi - 1].wItem = ptm->wParam;
            }
            continue;
        }
        if (!fExist)
            continue;
        DITEM *pdi = &pds->rgdi[pds->cdi];
        pdi->ptm = ptm;
        pdi->fEnabled = !(ptm->ftm & ftmDisabled);
        pdi->iGroup = -1;
        pdi->ax = pds->ax + 1 + ptm->rx;
        pdi->ay = pds->ay + 1 + ptm->ry;
        if (ptm->tmt == tmtRadioGroup || ptm->tmt == tmtToggleGroup) {
            iGroup = pds->cdi;
        } else if (ptm->tmt == tmtRadioButton || ptm->tmt == tmtToggleButton) {
            pdi->iGroup = iGroup;
            if (iGroup < 0)
                continue;
        } else {
            iGroup = -1;
        }
        if (ptm->tmt == tmtEdit || ptm->tmt == tmtListBox) {
            pdi->pwnd = makeWindow(pds, pdi);
            if (!pdi->pwnd)
                return FALSE;
            if (ptm->tmt == tmtListBox && ptm->pfnList)
                InitListBox(pdi->pwnd, ptm->pfnList);
            if (ptm->tmt == tmtListBox)
                pdi->val = uNinchList;
        }
        pds->cdi++;
    }
    return TRUE;
}

/* Run a modal dialog. Return the item code that ended it. */
TMC
TmcDoDlg(DLG *pdlg, HCAB hcab)
{
    DS ds;
    memset(&ds, 0, sizeof ds);
    ds.pdlg = pdlg;
    ds.hcab = hcab;
    ds.iFocus = -1;
    ds.iDefault = -1;
    ds.dx = pdlg->dax;
    ds.dy = pdlg->day;
    ds.ax = (cw_cols - ds.dx) / 2;
    ds.ay = (cw_rows - ds.dy) / 2;
    if (ds.ax < 0)
        ds.ax = 0;
    if (ds.ay < 0)
        ds.ay = 0;
    ds.pwnd = cw_newwnd(0);
    if (!ds.pwnd)
        return tmcCancel;
    ds.pwnd->style = WS_DIALOG | WS_BORDER;
    ds.pwnd->pfnWndProc = dlgKeyProc;
    ds.pwnd->arcWindow.axLeft = (BYTE)ds.ax;
    ds.pwnd->arcWindow.ayTop = (BYTE)ds.ay;
    ds.pwnd->arcWindow.axRight = (BYTE)(ds.ax + ds.dx);
    ds.pwnd->arcWindow.ayBottom = (BYTE)(ds.ay + ds.dy);
    cw_calcclient(ds.pwnd);
    ds.pdsPrev = pdsCur;
    ds.pwndFocusOld = cw_pwndFocus;
    ds.pwndCaptureOld = cw_pwndCapture;
    cw_pwndCapture = NULL;
    ds.pwSave = cw_save(ds.ax, ds.ay, ds.dx + 2, ds.dy + 1);
    void (*pfnIdleOld)(void) = cw_pfnIdle;
    pdsCur = &ds;
    cw_pfnIdle = dialogIdle;
    AddChild(NULL, ds.pwnd);
    BOOL fOk = makeItems(&ds);
    if (fOk) {
        loadCab(&ds);
        callDlg(&ds, dlmInit, -1, 0, 0);
        for (int i = 0; i < ds.cdi; i++)
            if (tmtOf(&ds, i) == tmtListBox)
                listChanged(&ds, i);
        focusItem(&ds, -1);
        if (ds.iFocus < 0)
            tabFocus(&ds, 1);
        DrawWindow(ds.pwnd);
        cw_shadow(ds.ax, ds.ay, ds.dx, ds.dy);
    } else {
        ds.fEnd = 1;
        ds.tmcEnd = tmcCancel;
    }
    while (!ds.fEnd) {
        CWIN in;
        if (!cw_waitinput(&in, cnxDialog, (DWORD)LParamOfPvW(pdlg, 0))) {
            tryEnd(&ds, tmcCancel);
            break;
        }
        if (CW_ISKEY(&in)) {
            if (in.message != WM_CHAR)
                continue;
            PWND pwndF = cw_pwndFocus;
            int iF = ds.iFocus;
            BOOL fEdit = iF >= 0 && tmtOf(&ds, iF) == tmtEdit && pwndF == ds.rgdi[iF].pwnd;
            if (fEdit)
                GetEditText(pwndF, rgchOld, sizeof rgchOld);
            SendMessage(pwndF ? pwndF : ds.pwnd, WM_CHAR, in.wParam, (LPARAM)MAKELONG(1, in.kk));
            if (fEdit && !ds.fEnd) {
                GetEditText(pwndF, rgchNew, sizeof rgchNew);
                if (strcmp(rgchOld, rgchNew) != 0)
                    callDlg(&ds, dlmChange, iF, 0, 0);
            }
        } else {
            dialogMouse(&ds, &in);
        }
    }
    cw_pfnIdle = pfnIdleOld;
    RemoveChild(ds.pwnd);
    for (int i = 0; i < ds.cdi; i++) {
        freeWindow(ds.rgdi[i].pwnd);
        free(ds.rgdi[i].sz);
    }
    free(ds.rgdi);
    free(ds.pwnd);
    cw_restore(ds.pwSave, ds.ax, ds.ay, ds.dx + 2, ds.dy + 1);
    pdsCur = ds.pdsPrev;
    cw_pwndCapture = ds.pwndCaptureOld;
    cw_repeat(NULL, 0);
    cw_pwndFocus = NULL;
    if (ds.pwndFocusOld)
        SetFocus(ds.pwndFocusOld);
    return ds.tmcEnd;
}

/* Modeless dialogs are not available: return NULL. */
HDLG
HdlgStartModeless(DLG *pdlg, HCAB hcab)
{
    (void)pdlg;
    (void)hcab;
    return NULL;
}

/* There are no modeless dialogs: nothing to do. */
VOID
EndModeless(HDLG hdlg, TMC tmc)
{
    (void)hdlg;
    (void)tmc;
}

/* End the current dialog with tmc, if the dialog procedure agrees. */
BOOL
EndDlgTmc(TMC tmc)
{
    return pdsCur ? tryEnd(pdsCur, tmc) : FALSE;
}

/* ---- Items of the current dialog. ---- */

/* Return the item of tmc in the current dialog, or NULL. */
static DITEM *
pdiOfTmc(TMC tmc)
{
    int i = iOfTmc(pdsCur, tmc);
    return i >= 0 ? &pdsCur->rgdi[i] : NULL;
}

/* Set the value of a check box, radio group or list box. */
VOID
SetTmcVal(TMC tmc, WORD val)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (!pdi)
        return;
    pdi->val = val;
    int i = (int)(pdi - pdsCur->rgdi);
    switch (pdi->ptm->tmt) {
    case tmtListBox:
        SendMessage(pdi->pwnd, LB_SETCURSEL, val, 0);
        listChanged(pdsCur, i);
        break;
    case tmtRadioGroup:
    case tmtToggleGroup:
        drawGroup(pdsCur, i);
        break;
    default:
        drawItem(pdsCur, i);
    }
}

/* Return the value of a check box, radio group or list box. */
WORD
GetTmcVal(TMC tmc)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (!pdi)
        return 0;
    if (pdi->ptm->tmt == tmtListBox)
        return (WORD)SendMessage(pdi->pwnd, LB_GETCURSEL, 0, 0);
    return pdi->val;
}

/* Set the text of an item (an edit item, a static text or a button). */
VOID
SetTmcText(TMC tmc, char *sz)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (!pdi)
        return;
    if (pdi->ptm->tmt == tmtEdit) {
        SetEditText(pdi->pwnd, sz, TRUE);
        return;
    }
    free(pdi->sz);
    pdi->sz = (char *)malloc(strlen(sz) + 1);
    if (pdi->sz)
        strcpy(pdi->sz, sz);
    drawItem(pdsCur, (int)(pdi - pdsCur->rgdi));
}

/* Copy the text of an item to sz (at most cchMac bytes with the NUL). */
VOID
GetTmcText(TMC tmc, char *sz, WORD cchMac)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (!cchMac)
        return;
    sz[0] = 0;
    if (!pdi)
        return;
    if (pdi->ptm->tmt == tmtEdit) {
        GetEditText(pdi->pwnd, sz, cchMac);
    } else if (pdi->ptm->tmt == tmtListBox) {
        SendMessage(pdi->pwnd, LB_GETTEXT, WParamOfPv(sz), (LPARAM)MAKELONG(0, cchMac));
    } else {
        strncpy(sz, textOf(pdi), cchMac - 1);
        sz[cchMac - 1] = 0;
    }
}

/* Enable or disable (grey) an item. */
VOID
EnableTmc(TMC tmc, BOOL fEnable)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (!pdi)
        return;
    pdi->fEnabled = fEnable ? 1 : 0;
    int i = (int)(pdi - pdsCur->rgdi);
    if (pdi->pwnd)
        EnableWindow(pdi->pwnd, fEnable);
    if (pdi->ptm->tmt == tmtRadioGroup || pdi->ptm->tmt == tmtToggleGroup)
        drawGroup(pdsCur, i);
    else
        drawItem(pdsCur, i);
    if (!fEnable && pdsCur->iFocus >= 0 &&
        (pdsCur->iFocus == i || pdsCur->rgdi[pdsCur->iFocus].iGroup == i))
        tabFocus(pdsCur, 1);
}

/* Return TRUE if the item is enabled. */
BOOL
FEnabledTmc(TMC tmc)
{
    DITEM *pdi = pdiOfTmc(tmc);
    return pdi && pdi->fEnabled;
}

/* Give the focus to an item. */
VOID
SetFocusTmc(TMC tmc)
{
    int i = iOfTmc(pdsCur, tmc);
    if (i < 0)
        return;
    TMT tmt = tmtOf(pdsCur, i);
    if (tmt == tmtRadioGroup || tmt == tmtToggleGroup) {
        WORD v = pdsCur->rgdi[i].val;
        i = i + 1 + (v == uNinchRadio ? 0 : v);
    }
    focusItem(pdsCur, i);
}

/* Select characters ichFirst to ichLim of an edit item. */
VOID
SetTmcSel(TMC tmc, WORD ichFirst, WORD ichLim)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (pdi && pdi->ptm->tmt == tmtEdit)
        SendMessage(pdi->pwnd, EM_SETSEL, 0, (LPARAM)MAKELONG(ichFirst, ichLim));
}

/* Set the most characters of an edit item. */
VOID
SetTmcEditWidth(TMC tmc, WORD cch)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (pdi && pdi->ptm->tmt == tmtEdit)
        SetEditWidth(pdi->pwnd, cch);
}

/* Make a push button the default button. */
VOID
SetDefaultTmc(TMC tmc)
{
    int i = iOfTmc(pdsCur, tmc);
    if (i < 0 || tmtOf(pdsCur, i) != tmtPushButton)
        return;
    int iOld = pdsCur->iDefault;
    pdsCur->iDefault = i;
    if (iOld >= 0)
        drawItem(pdsCur, iOld);
    drawItem(pdsCur, i);
}

/* Fill a list box again from its list procedure. */
VOID
RedisplayListbox(TMC tmc)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (pdi && pdi->ptm->tmt == tmtListBox) {
        InitListBox(pdi->pwnd, pdi->ptm->pfnList);
        listChanged(pdsCur, (int)(pdi - pdsCur->rgdi));
    }
}

/* Get the selection of a list box and its distance from the top line. */
VOID
GetTmcListBoxOrientation(TMC tmc, WORD *pisz, WORD *pdisz)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (pdi && pdi->ptm->tmt == tmtListBox)
        GetListBoxOrientation(pdi->pwnd, pisz, pdisz);
}

/* Fill a list box again and show the given selection and distance. */
VOID
RedisplayListBoxOriented(TMC tmc, WORD *pisz, WORD *pdisz)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (pdi && pdi->ptm->tmt == tmtListBox) {
        InitListBoxOriented(pdi->pwnd, pdi->ptm->pfnList, pisz, pdisz);
        listChanged(pdsCur, (int)(pdi - pdsCur->rgdi));
    }
}

/* Remove all strings of a list box. */
VOID
TmcListBoxResetContent(TMC tmc)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (pdi && pdi->pwnd)
        SendMessage(pdi->pwnd, LB_RESETCONTENT, 0, 0);
}

/* Add a string to a list box. */
VOID
TmcListBoxAddstring(TMC tmc, ISA isa, char *sz, BOOL fRedraw)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (pdi && pdi->pwnd)
        SendMessage(pdi->pwnd, LB_ADDSTRING, WParamOfPv(sz), (LPARAM)MAKELONG(fRedraw, isa));
}

/* Insert a string in a list box before isz. */
VOID
TmcListBoxInsertstring(TMC tmc, ISA isa, char *sz, WORD isz, BOOL fRedraw)
{
    DITEM *pdi = pdiOfTmc(tmc);
    SZI szi;
    szi.sz = sz;
    szi.isa = isa;
    if (pdi && pdi->pwnd)
        SendMessage(pdi->pwnd, LB_INSERTSTRING, WParamOfPv(&szi), (LPARAM)MAKELONG(fRedraw, isz));
}

/* Delete a string of a list box. */
VOID
TmcListBoxDeletestring(TMC tmc, WORD isz, BOOL fRedraw)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (pdi && pdi->pwnd)
        SendMessage(pdi->pwnd, LB_DELETESTRING, 0, (LPARAM)MAKELONG(fRedraw, isz));
}

/* Replace a string of a list box (the same length). */
VOID
TmcListBoxReplacestring(TMC tmc, ISA isa, char *sz, WORD isz)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (pdi && pdi->pwnd)
        SendMessage(pdi->pwnd, LB_REPLACESTRING, WParamOfPv(sz), (LPARAM)MAKELONG(isa, isz));
}

/* Draw a list box again. */
VOID
TmcListBoxRepaint(TMC tmc)
{
    DITEM *pdi = pdiOfTmc(tmc);
    if (pdi && pdi->pwnd)
        DrawWindow(pdi->pwnd);
}

/* Return the window of an edit item or a list box, or NULL. */
PWND
PwndOfTmc(TMC tmc)
{
    DITEM *pdi = pdiOfTmc(tmc);
    return pdi ? pdi->pwnd : NULL;
}

/* Multi-column list boxes are not available: nothing to do. */
VOID
SetTmcListWidth(TMC tmc, WORD citem)
{
    (void)tmc;
    (void)citem;
}

/* ---- MessageBox. ---- */

/* Run a message box: the lines of rgsz, and the buttons of the MB_ type.
 * Return the IDxxx of the button. */
WORD
cw_mbox(char *szCaption, char **rgsz, int csz, WORD mb)
{
    static const struct {
        TMC tmc;
        char *sz;
        WORD id;
    } rgbtn[] = {
        { tmcOK, "OK", IDOK },        { tmcCancel, "Cancel", IDCANCEL }, { tmcYes, "&Yes", IDYES },
        { tmcNo, "&No", IDNO },       { tmcRetry, "&Retry", IDRETRY },   { tmcAbort, "&Abort", IDABORT },
    };
    static const BYTE rgib[7][3] = {
        { 0, 0xff, 0xff }, /* MB_OK */
        { 0, 1, 0xff },    /* MB_OKCANCEL */
        { 5, 0xff, 0xff }, /* MB_ABORT */
        { 2, 3, 1 },       /* MB_YESNOCANCEL */
        { 2, 3, 0xff },    /* MB_YESNO */
        { 4, 1, 0xff },    /* MB_RETRYCANCEL */
        { 4, 0xff, 0xff }, /* MB_RETRY */
    };
    WORD type = mb & MB_TYPE;
    if (type > MB_RETRY)
        type = MB_OK;
    int cbtn = 0, w = 0;
    while (cbtn < 3 && rgib[type][cbtn] != 0xff)
        cbtn++;
    for (int i = 0; i < csz; i++) {
        int n = (int)strlen(rgsz[i]);
        if (n > w)
            w = n;
    }
    if (szCaption && (int)strlen(szCaption) + 2 > w)
        w = (int)strlen(szCaption) + 2;
    if (cbtn * 12 > w)
        w = cbtn * 12;
    if (w > cw_cols - 6)
        w = cw_cols - 6;
    TM rgtm[3 + 3 + 1];
    int ctm = 0;
    for (int i = 0; i < csz && i < 3; i++) {
        TM tm = tmStaticTextF(tmcNull, 2, (BYTE)(1 + i), (BYTE)w, 1, rgsz[i], ftmCenter);
        rgtm[ctm++] = tm;
    }
    int x = 2 + (w - cbtn * 12 + 2) / 2;
    for (int i = 0; i < cbtn; i++) {
        int ib = rgib[type][i];
        TM tm = tmPushButton(rgbtn[ib].tmc, (BYTE)(x + i * 12), (BYTE)(csz + 2), 10, rgbtn[ib].sz,
                             ftmDismiss | (i == 0 ? ftmDefault : 0));
        rgtm[ctm++] = tm;
    }
    TM tmEndItem = tmEnd;
    rgtm[ctm] = tmEndItem;
    DLG dlg = dlgMake((BYTE)(w + 6), (BYTE)(csz + 5), szCaption, (WORD)(hidMbox + type), NULL, rgtm);
    if (mb & MB_BEEP)
        Beep();
    TMC tmc = TmcDoDlg(&dlg, NULL);
    for (int i = 0; i < cbtn; i++)
        if (rgbtn[rgib[type][i]].tmc == tmc)
            return rgbtn[rgib[type][i]].id;
    /* Esc: the cancel button, or the last button. */
    return rgbtn[rgib[type][cbtn - 1]].id;
}

/* Show a message with buttons. With MB_CAPTION, szText is the title and
 * sz1 and sz2 are the lines. Return IDOK, IDCANCEL, IDYES, IDNO, IDRETRY
 * or IDABORT. */
WORD
MessageBox(char *szText, char *sz1, char *sz2, WORD mb)
{
    char *rgsz[3];
    int csz = 0;
    char *szCaption = NULL;
    if (mb & MB_CAPTION)
        szCaption = szText;
    else if (szText)
        rgsz[csz++] = szText;
    if (sz1)
        rgsz[csz++] = sz1;
    if (sz2)
        rgsz[csz++] = sz2;
    return cw_mbox(szCaption, rgsz, csz, mb);
}
