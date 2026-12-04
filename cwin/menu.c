/* The menu bar of Character Windows: drawing, the drop-down menus, the
 * menu keys, the mnemonics and the accelerators.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <string.h>

MENUBAR *cw_pmenubar;
PWND cw_pwndMenu;    /* the window that gets the menu messages */
BYTE cw_fMenuBar;    /* the menu is active */

static BYTE fBarEnabled = TRUE;
static int imenuSel = -1; /* the selected title, while the menu is active */

/* The state of an open drop-down menu. */
typedef struct {
    MENU *pmenu;
    int ax, ay, dx, dy;   /* the box */
    int iitem;            /* the selected item, or -1 */
    WORD FAR *pwSave;     /* the cells under the box and the shadow */
} DROP;

/* Return the items of a menu. */
MENUITEM *
cw_items(MENU *pmenu)
{
    return pmenu->fHandle ? *pmenu->u.prgmenuitem : pmenu->u.rgmenuitem;
}

/* Return the text of a menu item. */
char *
cw_itemtext(MENUITEM *pmi)
{
    if (pmi->fSeparator)
        return "";
    return pmi->fHandle ? *pmi->u.pszItem : pmi->u.szItem;
}

/* Return the number of cells of the item text: the part before a tab,
 * two spaces and the part after the tab. */
static int
itemWidth(MENUITEM *pmi)
{
    char *sz = cw_itemtext(pmi);
    char *tab = sz ? strchr(sz, '\t') : NULL;
    if (!sz)
        return 0;
    return tab ? (int)(tab - sz) + 2 + (int)strlen(tab + 1) : (int)strlen(sz);
}

/* Return the upper case mnemonic letter of an item. */
static int
itemMnemonic(MENUITEM *pmi)
{
    char *sz = cw_itemtext(pmi);
    if (!sz || pmi->fSeparator || (size_t)pmi->ichHilite >= strlen(sz))
        return 0;
    return cw_upper((BYTE)sz[pmi->ichHilite]);
}

/* Return the upper case mnemonic letter of a menu title. */
static int
titleMnemonic(MENU *pmenu)
{
    if (!pmenu->pchTitle || pmenu->ichHilite >= pmenu->cchTitle)
        return 0;
    return cw_upper((BYTE)pmenu->pchTitle[pmenu->ichHilite]);
}

/* Return the upper case letter or digit of a key record, or 0. */
static int
keyLetter(const CWIN *pin)
{
    WORD vk = pin->kk & KK_VK;
    if (pin->wParam < 256 && pin->wParam > ' ')
        return cw_upper((int)pin->wParam);
    if (vk >= VK_A && vk <= VK_A + 25)
        return 'A' + vk - VK_A;
    if (vk >= VK_0 && vk <= VK_0 + 9)
        return '0' + vk - VK_0;
    return 0;
}

/* Draw the menu bar on the top line of the screen. */
VOID
DrawMenubar(void)
{
    if (!cw_pmenubar || !cw_buf)
        return;
    CWRC rc;
    cw_screenrc(&rc);
    cw_fill(NULL, &rc, 0, 0, cw_cols, 1, ' ', isaMenu);
    for (int i = 0; i < (int)cw_pmenubar->cmenu; i++) {
        MENU *pmenu = &cw_pmenubar->rgmenu[i];
        int fSel = cw_fMenuBar && i == imenuSel;
        int fOn = pmenu->fEnabled && fBarEnabled;
        WORD di = fSel ? isaMenuSelected : (fOn ? isaMenu : isaDisabled);
        int x = pmenu->rxTitle;
        cw_put(NULL, &rc, x - 1, 0, ' ', di);
        for (int j = 0; j < (int)pmenu->cchTitle; j++) {
            WORD d = di;
            if (j == pmenu->ichHilite && fOn)
                d = fSel ? isaMenuHiliteSel : isaMenuHilite;
            cw_put(NULL, &rc, x + j, 0, (BYTE)pmenu->pchTitle[j], d);
        }
        cw_put(NULL, &rc, x + pmenu->cchTitle, 0, ' ', di);
    }
}

/* Attach a menu bar to pwnd and draw it. NULL removes the menu bar. */
VOID
InitMenu(PWND pwnd, MENUBAR *pmenubar)
{
    cw_pwndMenu = pwnd;
    cw_pmenubar = pmenubar;
    DrawMenubar();
}

/* Enable or disable the menu bar. Return the old state. */
BOOL
FEnableMenuBar(BOOL fEnable)
{
    BOOL fOld = fBarEnabled;
    fBarEnabled = (BYTE)(fEnable != 0);
    DrawMenubar();
    return fOld;
}

/* Find the menu with the id. Return NULL when there is none. */
static MENU *
findMenu(WORD id)
{
    for (int i = 0; cw_pmenubar && i < (int)cw_pmenubar->cmenu; i++)
        if (cw_pmenubar->rgmenu[i].idMenu == id)
            return &cw_pmenubar->rgmenu[i];
    return NULL;
}

/* Find the menu item with the id, and its menu in *ppmenu. */
static MENUITEM *
findItem(WORD id, MENU **ppmenu)
{
    for (int i = 0; cw_pmenubar && i < (int)cw_pmenubar->cmenu; i++) {
        MENU *pmenu = &cw_pmenubar->rgmenu[i];
        MENUITEM *rgmi = cw_items(pmenu);
        for (int j = 0; j < (int)pmenu->citem; j++)
            if (!rgmi[j].fSeparator && rgmi[j].idItem == id) {
                if (ppmenu)
                    *ppmenu = pmenu;
                return &rgmi[j];
            }
    }
    return NULL;
}

/* Return the menu item with the id, or NULL. */
MENUITEM *
FindMenuItem(WORD id)
{
    return findItem(id, NULL);
}

/* Enable or disable a menu title. */
VOID
EnableMenu(WORD id, BOOL fEnable)
{
    MENU *pmenu = findMenu(id);
    if (pmenu) {
        pmenu->fEnabled = fEnable ? TRUE : FALSE;
        DrawMenubar();
    }
}

/* Enable or disable a menu item. */
VOID
EnableMenuItem(WORD id, BOOL fEnable)
{
    MENUITEM *pmi = FindMenuItem(id);
    if (pmi)
        pmi->fEnabled = fEnable ? TRUE : FALSE;
}

/* Put a check mark on a menu item, or remove it. */
VOID
CheckMenuItem(WORD id, BOOL fChecked)
{
    MENUITEM *pmi = FindMenuItem(id);
    if (pmi)
        pmi->fChecked = fChecked ? TRUE : FALSE;
}

/* Return TRUE if the menu item has a check mark. */
BOOL
FMenuItemChecked(WORD id)
{
    MENUITEM *pmi = FindMenuItem(id);
    return pmi && pmi->fChecked;
}

/* Set the two menu keys. */
VOID
SetMenuKeys(VK vkPrim, VK vkSec)
{
    cw_vkMenu1 = vkPrim;
    cw_vkMenu2 = vkSec;
}

/* ---- Drop-down menus. ---- */

/* Draw one item of an open menu. */
static void
drawItem(DROP *pd, int i)
{
    CWRC rc;
    cw_screenrc(&rc);
    MENUITEM *pmi = &cw_items(pd->pmenu)[i];
    int y = pd->ay + 1 + i;
    if (pmi->fSeparator) {
        cw_put(NULL, &rc, pd->ax, y, (BYTE)inch.chMiddleLeft1, isaMenuBox);
        cw_fill(NULL, &rc, pd->ax + 1, y, pd->dx - 2, 1, (BYTE)boxSingle.chTopSide, isaMenuBox);
        cw_put(NULL, &rc, pd->ax + pd->dx - 1, y, (BYTE)inch.chMiddleRight1, isaMenuBox);
        return;
    }
    int fSel = i == pd->iitem;
    WORD di = fSel ? isaMenuSelected : (pmi->fEnabled ? isaMenu : isaDisabled);
    cw_fill(NULL, &rc, pd->ax + 1, y, pd->dx - 2, 1, ' ', di);
    if (pmi->fChecked)
        cw_put(NULL, &rc, pd->ax + 1, y, 0xfb, di);
    char *sz = cw_itemtext(pmi);
    int x = pd->ax + 2;
    for (int j = 0; sz && sz[j]; j++) {
        if (sz[j] == '\t') {
            int n = (int)strlen(sz + j + 1);
            cw_text(NULL, &rc, pd->ax + pd->dx - 2 - n, y, sz + j + 1, n, di, 0);
            break;
        }
        WORD d = di;
        if (j == pmi->ichHilite && pmi->fEnabled)
            d = fSel ? isaMenuHiliteSel : isaMenuHilite;
        cw_put(NULL, &rc, x++, y, (BYTE)sz[j], d);
    }
}

/* Open the drop-down box of a menu: send WM_INITMENUPOPUP, save the cells
 * under it and draw it. */
static void
dropOpen(DROP *pd, MENU *pmenu)
{
    SendMessage(cw_pwndMenu, WM_INITMENUPOPUP, pmenu->idMenu, LParamOfPvW(pmenu, 0));
    MENUITEM *rgmi = cw_items(pmenu);
    int w = pmenu->cchitemMax;
    for (int i = 0; i < (int)pmenu->citem; i++) {
        int n = itemWidth(&rgmi[i]);
        if (n > w)
            w = n;
    }
    pd->pmenu = pmenu;
    pd->dx = w + 4;
    pd->dy = pmenu->citem + 2;
    pd->ax = pmenu->rxTitle > 0 ? pmenu->rxTitle - 1 : 0;
    if (pd->ax + pd->dx + 2 > cw_cols)
        pd->ax = cw_cols - pd->dx - 2 > 0 ? cw_cols - pd->dx - 2 : 0;
    pd->ay = 1;
    pd->iitem = -1;
    pd->pwSave = cw_save(pd->ax, pd->ay, pd->dx + 2, pd->dy + 1);
    CWRC rc;
    cw_screenrc(&rc);
    cw_box(NULL, &rc, pd->ax, pd->ay, pd->dx, pd->dy, &boxSingle, isaMenuBox, isaMenuBox);
    for (int i = 0; i < (int)pmenu->citem; i++)
        drawItem(pd, i);
    cw_shadow(pd->ax, pd->ay, pd->dx, pd->dy);
}

/* Close the drop-down box and put back the cells under it. */
static void
dropClose(DROP *pd)
{
    if (!pd->pmenu)
        return;
    cw_restore(pd->pwSave, pd->ax, pd->ay, pd->dx + 2, pd->dy + 1);
    pd->pmenu = NULL;
    pd->pwSave = NULL;
}

/* Select item i of the open menu and send WM_MENUSELECT. */
static void
dropSelect(DROP *pd, int i)
{
    int iOld = pd->iitem;
    pd->iitem = i;
    if (iOld >= 0)
        drawItem(pd, iOld);
    if (i >= 0) {
        MENUITEM *pmi = &cw_items(pd->pmenu)[i];
        drawItem(pd, i);
        SendMessage(cw_pwndMenu, WM_MENUSELECT, pmi->idItem, LParamOfPvW(pmi, 0));
    }
}

/* Return the next item from i in direction d that is not a separator. */
static int
nextItem(MENU *pmenu, int i, int d)
{
    MENUITEM *rgmi = cw_items(pmenu);
    int n = pmenu->citem;
    for (int k = 0; k < n; k++) {
        i = (i + d + n) % n;
        if (!rgmi[i].fSeparator)
            return i;
    }
    return -1;
}

/* Return the next enabled title from i in direction d. */
static int
nextTitle(int i, int d)
{
    int n = cw_pmenubar->cmenu;
    for (int k = 0; k < n; k++) {
        i = (i + d + n) % n;
        if (cw_pmenubar->rgmenu[i].fEnabled)
            return i;
    }
    return i < 0 ? 0 : i;
}

/* Select title i; send WM_MENUSELECT for it when no menu will open. */
static void
selectTitle(int i, BOOL fDropped)
{
    imenuSel = i;
    DrawMenubar();
    if (!fDropped) {
        MENU *pmenu = &cw_pmenubar->rgmenu[i];
        SendMessage(cw_pwndMenu, WM_MENUSELECT, pmenu->idMenu, LParamOfPvW(pmenu, 2));
    }
}

/* Return the title at screen column ax of the menu bar, or -1. */
static int
titleAt(int ax)
{
    for (int i = 0; cw_pmenubar && i < (int)cw_pmenubar->cmenu; i++) {
        MENU *pmenu = &cw_pmenubar->rgmenu[i];
        if (ax >= pmenu->rxTitle - 1 && ax <= pmenu->rxTitle + (int)pmenu->cchTitle)
            return i;
    }
    return -1;
}

/* Close the open menu (if any), select title i and open its menu. With
 * fFirst, select the first item. */
static void
dropTitle(DROP *pd, int i, BOOL fFirst)
{
    dropClose(pd);
    selectTitle(i, TRUE);
    dropOpen(pd, &cw_pmenubar->rgmenu[i]);
    if (fFirst)
        dropSelect(pd, nextItem(pd->pmenu, -1, 1));
}

/* Return TRUE if (x, y) is on an item line of the open menu. */
static BOOL
inItems(DROP *pd, int x, int y)
{
    return pd->pmenu && x > pd->ax && x < pd->ax + pd->dx - 1 && y > pd->ay && y < pd->ay + pd->dy - 1;
}

/* Run the active menu bar in a modal loop. Start at title imenu, with its
 * menu open if fDrop, and with the mouse button down if fMouse. */
static void
menuLoop(int imenu, BOOL fDrop, BOOL fMouse)
{
    DROP drop;
    memset(&drop, 0, sizeof drop);
    MENUITEM *pmiChosen = NULL;
    MENU *pmenuDropped = NULL;
    cw_fMenuBar = 1;
    if (fDrop)
        dropTitle(&drop, imenu, !fMouse);
    else
        selectTitle(imenu, FALSE);
    for (;;) {
        CWIN in;
        if (drop.pmenu)
            pmenuDropped = drop.pmenu;
        void *pvCnx = drop.pmenu ? (drop.iitem >= 0 ? (void *)&cw_items(drop.pmenu)[drop.iitem]
                                                    : (void *)drop.pmenu)
                                 : NULL;
        if (!cw_waitinput(&in, cnxMenu, (DWORD)LParamOfPvW(pvCnx, 0)))
            break;
        if (CW_ISKEY(&in)) {
            if (in.message != WM_CHAR)
                continue;
            WPARAM w = in.wParam;
            if (w == cw_vkMenu1 || w == cw_vkMenu2 || w == VK_ESCAPE)
                break;
            if (w == VK_LEFT || w == VK_RIGHT) {
                int i = nextTitle(imenuSel, w == VK_LEFT ? -1 : 1);
                if (drop.pmenu) {
                    dropTitle(&drop, i, TRUE);
                } else {
                    selectTitle(i, FALSE);
                }
                continue;
            }
            if (w == VK_HELP_KEY) {
                if (drop.pmenu && drop.iitem >= 0) {
                    MENUITEM *pmi = &cw_items(drop.pmenu)[drop.iitem];
                    Help(hemMenuItem, pmi->idItem, pmi, in.kk);
                } else {
                    MENU *pmenu = &cw_pmenubar->rgmenu[imenuSel];
                    Help(hemMenu, pmenu->idMenu, pmenu, in.kk);
                }
                continue;
            }
            int c = keyLetter(&in);
            if (!drop.pmenu) {
                if (w == VK_DOWN || w == VK_UP || w == VK_RETURN) {
                    dropTitle(&drop, imenuSel, TRUE);
                    continue;
                }
                for (int i = 0; c && i < (int)cw_pmenubar->cmenu; i++)
                    if (titleMnemonic(&cw_pmenubar->rgmenu[i]) == c && cw_pmenubar->rgmenu[i].fEnabled) {
                        dropTitle(&drop, i, TRUE);
                        break;
                    }
                continue;
            }
            if (w == VK_DOWN || w == VK_UP) {
                int i = drop.iitem < 0 ? (w == VK_UP ? 0 : -1) : drop.iitem;
                dropSelect(&drop, nextItem(drop.pmenu, i, w == VK_UP ? -1 : 1));
                continue;
            }
            if (w == VK_HOME || w == VK_END) {
                dropSelect(&drop, nextItem(drop.pmenu, w == VK_HOME ? -1 : 0, w == VK_HOME ? 1 : -1));
                continue;
            }
            if (w == VK_RETURN) {
                if (drop.iitem >= 0) {
                    pmiChosen = &cw_items(drop.pmenu)[drop.iitem];
                    break;
                }
                continue;
            }
            MENUITEM *rgmi = cw_items(drop.pmenu);
            for (int i = 0; c && i < (int)drop.pmenu->citem; i++)
                if (itemMnemonic(&rgmi[i]) == c) {
                    dropSelect(&drop, i);
                    pmiChosen = &rgmi[i];
                    break;
                }
            if (pmiChosen)
                break;
            continue;
        }
        /* The mouse. */
        const struct cwev *e = &in.ev;
        if (e->type == EV_DOWN || (e->type == EV_MOVE && e->buttons)) {
            if (e->y == 0) {
                int i = titleAt(e->x);
                if (i >= 0 && (i != imenuSel || !drop.pmenu) && cw_pmenubar->rgmenu[i].fEnabled)
                    dropTitle(&drop, i, FALSE);
                fMouse = TRUE;
                continue;
            }
            if (inItems(&drop, e->x, e->y)) {
                int i = e->y - drop.ay - 1;
                if (!cw_items(drop.pmenu)[i].fSeparator && i != drop.iitem)
                    dropSelect(&drop, i);
                fMouse = TRUE;
                continue;
            }
            if (e->type == EV_DOWN)
                break; /* a click outside the menu */
            if (drop.iitem >= 0)
                dropSelect(&drop, -1);
            continue;
        }
        if (e->type == EV_UP && fMouse) {
            fMouse = FALSE;
            if (drop.iitem >= 0 && inItems(&drop, e->x, e->y)) {
                pmiChosen = &cw_items(drop.pmenu)[drop.iitem];
                break;
            }
            if (e->y != 0 && !inItems(&drop, e->x, e->y))
                break;
        }
    }
    dropClose(&drop);
    cw_fMenuBar = 0;
    imenuSel = -1;
    DrawMenubar();
    if (pmiChosen) {
        SendMessage(cw_pwndMenu, WM_MENUSELECT, enCommand, 0);
        PostMessage(cw_pwndMenu, pmiChosen->fEnabled ? WM_COMMAND : WM_DISABLEDCOMMAND, pmiChosen->idItem,
                    LParamOfPvW(pmiChosen, 0));
    } else {
        SendMessage(cw_pwndMenu, WM_MENUSELECT, enClear, 0);
        if (pmenuDropped)
            PostMessage(cw_pwndMenu, WM_COMMAND, pmenuDropped->idMenu, LParamOfPvW(pmenuDropped, 2));
    }
    SendMessage(cw_pwndMenu, WM_MENUINACTIVE, 0, 0);
}

/* Open a menu of the menu bar, as if the user did. */
VOID
OpenMenu(WORD id)
{
    MENU *pmenu = findMenu(id);
    if (!pmenu || !fBarEnabled)
        return;
    menuLoop((int)(pmenu - cw_pmenubar->rgmenu), TRUE, FALSE);
}

/* Handle a key for the menu bar: the menu keys, Alt and a title letter,
 * and the accelerators. Return TRUE if the key was used. */
int
cw_menukey(const CWIN *pin)
{
    if (!cw_pmenubar || !fBarEnabled || !cw_pmenubar->cmenu)
        return 0;
    WPARAM w = pin->wParam;
    WORD kk = pin->kk;
    if ((w == cw_vkMenu1 || w == cw_vkMenu2) && !(kk & (KK_SHIFT | KK_CONTROL))) {
        menuLoop(nextTitle(-1, 1), FALSE, FALSE);
        return 1;
    }
    WORD vk = kk & KK_VK;
    if ((kk & KK_ALT) && !(kk & KK_CONTROL) && vk >= VK_A && vk <= VK_A + 25) {
        int c = 'A' + vk - VK_A;
        for (int i = 0; i < (int)cw_pmenubar->cmenu; i++)
            if (titleMnemonic(&cw_pmenubar->rgmenu[i]) == c && cw_pmenubar->rgmenu[i].fEnabled) {
                menuLoop(i, TRUE, FALSE);
                return 1;
            }
    }
    WORD vkey = VkeyOfVkKk(vk, kk & (KK_SHIFT | KK_CONTROL | KK_ALT));
    for (MPVKEYID *p = cw_pmenubar->rgmpvkeyid; vk && p && (p->vkey || p->idItem); p++) {
        if (p->vkey != vkey)
            continue;
        MENU *pmenu = NULL;
        MENUITEM *pmi = findItem(p->idItem, &pmenu);
        if (!pmi)
            continue;
        SendMessage(cw_pwndMenu, WM_INITMENUPOPUP, pmenu->idMenu, LParamOfPvW(pmenu, 1));
        PostMessage(cw_pwndMenu, (pmi->fEnabled && pmenu->fEnabled) ? WM_COMMAND : WM_DISABLEDCOMMAND,
                    pmi->idItem, LParamOfPvW(pmi, 1));
        return 1;
    }
    return 0;
}

/* Handle a mouse record on the menu bar line. Return TRUE if used. */
int
cw_menumouse(const CWIN *pin)
{
    if (!cw_pmenubar || pin->ev.y != 0)
        return 0;
    if (pin->ev.type != EV_DOWN || !(pin->ev.buttons & 1))
        return pin->ev.type != EV_MOVE || pin->ev.buttons;
    int i = titleAt(pin->ev.x);
    if (i >= 0 && fBarEnabled && cw_pmenubar->rgmenu[i].fEnabled)
        menuLoop(i, TRUE, TRUE);
    return 1;
}
