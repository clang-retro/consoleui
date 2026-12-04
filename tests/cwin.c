/* Character Windows (<cwin.h>) without a person: static windows, drawing,
 * colors, messages, the focus, edit windows, list boxes, scroll bars,
 * menus driven by inserted keys, accelerators, the alarm, SDM dialogs and
 * CABs, MessageBox, overlapping windows, and what reaches the screen.
 * Prints ALL PASSED.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */
#include <cwin.h>
#ifndef __MSDOS__
#include "term.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails, line[32], nfail;
#define CHECK(c) do { if (!(c) && nfail < 32) line[nfail++] = __LINE__, fails++; } while (0)

static int paintsMain, paintsBox, userMsg, lastChar, lastKk, setFocus, killFocus;
static int lastCmd, lastCmdHi, initPopup, menuSelect, menuInactive, disabledCmd, alarms;
static int enChange, lbCmd, lbLbn, lbLbr;

/* Send the keys of s to the keyboard input as WM_CHAR messages. */
static void
typeText(const char *s)
{
    for (; *s; s++)
        InsertKeyboardMessage(WM_CHAR, (BYTE)*s, 0);
}

/* Send one key (a character or a VK) with the shift states kk. */
static void
key(WPARAM w, WORD kk)
{
    InsertKeyboardMessage(WM_CHAR, w, (LPARAM)MAKELONG(1, kk));
}

/* Dispatch all messages that are waiting. */
static void
pump(void)
{
    MSG msg;
    while (PeekMessage(&msg))
        DispatchMessage(&msg);
}

/* The window procedure of the main window: count the messages. */
static LONG FAR PASCAL
MainProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_PAINT:
        paintsMain++;
        FillWindow(pwnd, isaBackground);
        TextOut(pwnd, 1, 0, "MAIN", -1, isaBackground);
        return 0;
    case WM_USER + 1:
        userMsg = (int)wParam * 100 + (int)LOWORD(lParam);
        return 0;
    case WM_USER + 2:
        return 1234;
    case WM_CHAR:
        lastChar = (int)wParam;
        lastKk = HIWORD(lParam);
        return 0;
    case WM_SETFOCUS:
        setFocus++;
        return 0;
    case WM_KILLFOCUS:
        killFocus++;
        return 0;
    case WM_COMMAND:
        lastCmd = (int)wParam;
        lastCmdHi = HIWORD(lParam);
        return 0;
    case WM_INITMENUPOPUP:
        initPopup++;
        return 0;
    case WM_MENUSELECT:
        menuSelect++;
        return 0;
    case WM_MENUINACTIVE:
        menuInactive++;
        return 0;
    case WM_DISABLEDCOMMAND:
        disabledCmd = (int)wParam;
        return 0;
    case WM_ALARM:
        alarms++;
        return 0;
    case EN_CHANGE:
        enChange = (int)wParam;
        return 0;
    case WM_LISTBOX_COMMAND:
        lbCmd = (int)wParam;
        lbLbn = HIWORD(lParam);
        lbLbr = LOWORD(lParam) & lbrCause;
        return 0;
    }
    return 0;
}

/* The window procedure of the bordered box window. */
static LONG FAR PASCAL
BoxProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_PAINT:
        paintsBox++;
        FillWindow(pwnd, isaUser);
        DrawBorder(pwnd, &boxSingle, isaUser, "Box");
        TextOut(pwnd, 0, 0, "hello", -1, isaUser);
        return 0;
    }
    (void)wParam;
    (void)lParam;
    return 0;
}

static char rgchEdit[16] = "abc";

extern WND wndMain, wndBox, wndEdit, wndList, wndSb;
WND wndMain = wndGeneric(1, WS_TILED, TRUE, 0, 1, 80, 24, MainProc, NULL, NULL, NULL) { 0 } endWndGeneric;
WND wndBox = wndGeneric(2, WS_CHILD | WS_BORDER, TRUE, 10, 3, 20, 6, BoxProc, NULL, NULL, NULL) { 7 } endWndGeneric;
WND wndEdit = wndEdit(3, FALSE, TRUE, 40, 3, 10, 1, NULL, NULL, rgchEdit, sizeof rgchEdit, ' ', isaEdit,
                      isaHilite);
WND wndList = wndListBox(4, FALSE, FALSE, TRUE, 40, 5, 12, 4, ListBoxWndProc, NULL, NULL, NULL, isaListBox,
                         isaHilite, 2);
WND wndSb = wndScrollBar(5, TRUE, TRUE, 31, 3, 1, 6, NULL, NULL, 2);

/* The menus. */
#define midFile 100
#define midOpen 101
#define midSave 102
#define midExit 103
#define midEdit 200
#define midCut  201
#define midGone 202
static MENUITEM rgmiFile[] = {
    menuitem(midOpen, "Open...\tF5", 0),
    menuitem(midSave, "Save", 0),
    menuitemSep(),
    menuitemX(midExit, "Exit", 1, 0),
};
static MENUITEM rgmiEdit[] = {
    menuitemX(midCut, "Cut\tDel", 2, 0),
    menuitemD(midGone, "Gone\tF6", 0),
};
static MENU rgmenu[] = {
    menuStatic(midFile, 2, "File", rgmiFile, 0),
    menuStatic(midEdit, 8, "Edit", rgmiEdit, 0),
};
static MPVKEYID rgkey[] = {
    { VkeyOfVkKk(VK_F5, 0), midOpen },
    { VkeyOfVkKk(VK_F6, 0), midGone },
    { VkeyOfVkKk(VK_X, KK_CONTROL), midCut },
    { 0, 0 },
};
static MENUBAR menubar = { 2, rgmenu, rgkey };

/* Return a cell of the screen (character in the low byte). */
static unsigned
cell(int x, int y)
{
#ifndef __MSDOS__
    return cui_term_shown(x, y);
#else
    unsigned char mode = *(volatile unsigned char __far *)0x00400049L;
    unsigned long seg = mode == 7 ? 0xb000 : 0xb800;
    return *(volatile unsigned __far *)((seg << 16) | (unsigned)((y * axMac + x) * 2));
#endif
}

/* Return 1 when the screen has s at row y, from column x. */
static int
screenHas(int x, int y, const char *s)
{
    for (int i = 0; s[i]; i++)
        if ((cell(x + i, y) & 0xff) != (unsigned char)s[i])
            return 0;
    return 1;
}

/* ---- A dialog. ---- */

typedef struct {
    CABH cabh;
    char **hszName;
    WORD fBackup;
    WORD iFormat;
    WORD iColor;
    WORD wCount;
} CABTEST;
typedef CABTEST **HCABTEST;
#define cabiCABTEST cabiOf(CABTEST, 1)

#define tmcName   (tmcUserMin + 0)
#define tmcBackup (tmcUserMin + 1)
#define tmcFormat (tmcUserMin + 2)
#define tmcColor  (tmcUserMin + 3)
#define tmcCount  (tmcUserMin + 4)
#define tmcTrack  (tmcUserMin + 5)

static int dlmInits, dlmTerms, dlmClicks, dlmChanges;
static const char *rgszColor[] = { "Red", "Green", "Blue", "White" };

/* The fill procedure of the color list box. */
static WORD FAR PASCAL
ColorList(WORD tmm, char *sz, WORD isz, WORD tmc, WORD wParam, WPARAM bArg)
{
    (void)tmc;
    (void)wParam;
    (void)bArg;
    if (tmm == tmmCount)
        return 4;
    if (tmm == tmmText && isz < 4) {
        strcpy(sz, rgszColor[isz]);
        return TRUE;
    }
    return FALSE;
}

/* The parse and format procedure of the count: a number from 0 to 99. */
static WORD FAR PASCAL
ParseCount(TMM tmm, char *sz, void **hobj, TMC tmc, WORD wParam, WPARAM bArg)
{
    WORD *pw = (WORD *)((char *)*hobj + bArg);
    (void)tmc;
    (void)wParam;
    if (tmm == tmmFormat) {
        sprintf(sz, "%u", *pw);
        return TRUE;
    }
    if (tmm == tmmParse) {
        if (!*sz || sz[0] < '0' || sz[0] > '9')
            return FALSE;
        int n = atoi(sz);
        if (n > 99)
            return FALSE;
        *pw = (WORD)n;
        return TRUE;
    }
    return 0;
}

/* The dialog procedure: count the messages. */
static BOOL FAR PASCAL
TestDlgProc(DLM dlm, TMC tmc, WORD wNew, WORD wOld, WORD wParam)
{
    (void)tmc;
    (void)wNew;
    (void)wOld;
    (void)wParam;
    switch (dlm) {
    case dlmInit: dlmInits++; break;
    case dlmTerm: dlmTerms++; break;
    case dlmClick: dlmClicks++; break;
    case dlmChange: dlmChanges++; break;
    }
    return TRUE;
}

static TM rgtmTest[] = {
    tmStaticText(tmcNull, 1, 0, 6, "&Name:"),
    tmEdit(tmcName, 8, 0, 20, Iag(HCABTEST, hszName)),
    tmCheckBox(tmcBackup, 1, 2, 20, "Make &backup", Iag(HCABTEST, fBackup)),
    tmRadioGroup(tmcFormat, Iag(HCABTEST, iFormat)),
    tmRadioButton(1, 4, 12, "&Text"),
    tmRadioButton(1, 5, 12, "B&inary"),
    tmRadioButton(1, 6, 12, "&Raw"),
    tmListBox(tmcColor, 16, 3, 12, 6, Iag(HCABTEST, iColor), ColorList, 0),
    tmParsedEdit(tmcCount, 30, 3, 4, Iag(HCABTEST, wCount), ParseCount, 0),
    tmTrackingText(tmcTrack, 30, 5, 8, tmcColor),
    tmOkButton(4, 9),
    tmCancelButton(20, 9),
    tmEnd,
};
static DLG dlgTest = dlgMake(44, 12, "Test", 0, TestDlgProc, rgtmTest);

/* ---- Overlapping windows. ---- */

static int paintsA, paintsB;

/* The window procedure of the overlapping windows: fill with a letter. */
static LONG FAR PASCAL
OverProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam)
{
    (void)wParam;
    (void)lParam;
    if (message == WM_PAINT) {
        char ch = (char)GetWindowWord(pwnd, 0);
        RRC rrc;
        GetClientRrc(pwnd, &rrc);
        FillRrc(pwnd, &rrc, (BYTE)ch, isaUser + 1);
        DrawBorder(pwnd, &boxDouble, isaUser + 1, NULL);
        if (ch == 'A')
            paintsA++;
        else
            paintsB++;
    }
    return message == WM_ACTIVATE ? TRUE : 0;
}

extern WND wndA, wndB;
WND wndA = wndGeneric(10, WS_CHILD | WS_BORDER | WS_OVERLAP | WS_CLIPOUT, TRUE, 50, 10, 16, 6, OverProc, NULL,
                      NULL, NULL) { 'A' } endWndGeneric;
WND wndB = wndGeneric(11, WS_CHILD | WS_BORDER | WS_OVERLAP | WS_CLIPOUT, TRUE, 56, 13, 16, 6, OverProc, NULL,
                      NULL, NULL) { 'B' } endWndGeneric;

int
main(void)
{
    INST inst;
    CHECK(FInitCow());
    CHECK(FQueryInst(&inst, 0));
    CHECK(!FQueryInst(&inst, 99));
    CHECK(FInitScreen(&inst));
    CHECK(axMac >= 80 && ayMac >= 25);
    CHECK(RerrLoadCwDrv("CW.DRV") == rerrBadFile);

    /* Rectangles. */
    RRC r1, r2, r3;
    SetRect(&r1, 0, 0, 10, 5);
    SetRect(&r2, 5, 2, 20, 8);
    CHECK(IntersectRect(&r3, &r1, &r2) && r3.rxLeft == 5 && r3.ryTop == 2 && r3.rxRight == 10 &&
          r3.ryBottom == 5);
    UnionRect(&r3, &r1, &r2);
    CHECK(r3.rxLeft == 0 && r3.ryBottom == 8);
    CHECK(PtInRect(&r1, 9, 4) && !PtInRect(&r1, 10, 4));
    SetRect(&r2, 20, 20, 30, 30);
    CHECK(!IntersectRect(&r3, &r1, &r2) && IsRectEmpty(&r3));
    CHECK(CbSizeRrc(&r1) == 100 && CwSizeRrc(&r1) == 50);

    /* The window tree. */
    SetIsaColor(isaUser, 14, 1);
    SetIsaColor(isaUser + 1, 15, 4);
    WORD coF, coB;
    GetIsaColor(isaUser, &coF, &coB);
    CHECK(coF == 14 && coB == 1);
    AddChild(NULL, &wndMain);
    AddChild(&wndMain, &wndBox);
    AddChild(&wndBox, &wndSb);
    AddChild(&wndMain, &wndEdit);
    AddChild(&wndMain, &wndList);
    CHECK(PwndParent(&wndBox) == &wndMain && PwndChild(&wndMain) == &wndBox);
    CHECK(PwndSibling(&wndBox) == &wndEdit && PwndSibling(&wndList) == NULL);
    CHECK(GetWindowWord(&wndBox, 0) == 7);
    SetWindowWord(&wndBox, 0, 9);
    CHECK(GetWindowWord(&wndBox, 0) == 9);
    RRC rrc;
    GetClientRrc(&wndBox, &rrc);
    CHECK(rrc.rxRight == 18 && rrc.ryBottom == 4);
    CHECK(AxOfRx(&wndBox, 0) == 11 && AyOfRy(&wndBox, 0) == 4);
    InitMenu(&wndMain, &menubar);
    SetMenuKeys(VK_MENU, VK_F10);
    DrawWindow(NULL);
    pump();
    CHECK(paintsMain == 1 && paintsBox == 1);
    CHECK(screenHas(1, 1, "MAIN"));
    CHECK(screenHas(11, 4, "hello"));
    CHECK((cell(11, 4) >> 8) == 0x1e);
    CHECK((cell(10, 3) & 0xff) == 0xda && screenHas(12, 3, "Box"));
    CHECK(screenHas(2, 0, "File") && screenHas(8, 0, "Edit"));
    CHECK(screenHas(40, 3, "abc"));

    /* Draw modes. */
    TextOut(NULL, 60, 20, "xy", -1, isaUser);
    TextOut(NULL, 60, 20, "Q", 1, DiMake(dmText, isaBackground));
    TextOut(NULL, 61, 20, "R", 1, DiMake(dmAttrOnly, isaUser + 1));
    pump();
    CHECK(cell(60, 20) == 0x1e51 && cell(61, 20) == 0x4f79);
    CharOut(&wndBox, 100, 0, 'Z', isaUser); /* clipped */
    BYTE save[8];
    SetRect(&r1, 0, 0, 2, 2);
    SaveRrc(&wndBox, &r1, save);
    FillRrc(&wndBox, &r1, '#', isaUser);
    pump();
    CHECK((cell(11, 4) & 0xff) == '#');
    RestoreRrc(&wndBox, &r1, save);
    pump();
    CHECK(screenHas(11, 4, "he"));

    /* Messages. */
    CHECK(PostMessage(&wndMain, WM_USER + 1, 5, 7));
    CHECK(fMessage);
    pump();
    CHECK(userMsg == 507);
    CHECK(SendMessage(&wndMain, WM_USER + 2, 0, 0) == 1234);
    MSG msg = { &wndMain, WM_USER + 1, 3, 4, 0 };
    UngetMessage(&msg);
    pump();
    CHECK(userMsg == 304);

    /* Keys go to the focus window. */
    SetFocus(&wndMain);
    pump();
    CHECK(setFocus == 1 && GetFocus() == &wndMain);
    typeText("x");
    pump();
    CHECK(lastChar == 'x' && (lastKk & KK_VK) == (VK_X & KK_VK));
    key(VK_HOME, KK_SHIFT);
    pump();
    CHECK(lastChar == VK_HOME && (lastKk & KK_SHIFT));
    key(VK_ESCAPE, 0);
    FlushAbort();
    pump();
    CHECK(lastChar == VK_HOME && abAbort == abAbortNone);

    /* An edit window. */
    SetFocus(&wndEdit);
    pump();
    CHECK(killFocus == 1);
    key(VK_END, 0);
    typeText("de");
    key(VK_LEFT, 0);
    typeText("Z");
    key(VK_BACK, 0);
    key(VK_HOME, 0);
    key(VK_DELETE, 0);
    pump();
    char sz[40];
    CHECK(GetEditText(&wndEdit, sz, sizeof sz) == 4 && !strcmp(sz, "bcde"));
    CHECK(screenHas(40, 3, "bcde "));
    key(VK_F2, 0); /* not used by the edit window: goes to the parent */
    pump();
    CHECK(lastChar == VK_F2);
    SendMessage(&wndEdit, EM_SETSEL, 0, (LPARAM)MAKELONG(1, 3));
    SendMessage(&wndEdit, WM_CUT, 0, LParamOfPvW(sz, 0));
    CHECK(!strcmp(sz, "cd") && !strcmp(rgchEdit, "be"));
    SendMessage(&wndEdit, WM_PASTE, 0, LParamOfPvW("XY", 0));
    CHECK(!strcmp(rgchEdit, "bXYe"));
    SetEditText(&wndEdit, "a very long text here", TRUE);
    CHECK(strlen(rgchEdit) == sizeof rgchEdit - 1);
    key(VK_BACK, 0);
    SetFocus(&wndMain);
    pump();
    CHECK(enChange == 0); /* the key came after the focus moved */
    SetFocus(&wndEdit);
    pump();
    key(VK_BACK, 0);
    pump();
    SetFocus(&wndMain);
    pump();
    CHECK(enChange == 3);

    /* A list box. */
    static char *rgsz[] = { "one", "two", "three", "four", "five", "six" };
    for (int i = 0; i < 6; i++)
        SendMessage(&wndList, LB_ADDSTRING, WParamOfPv(rgsz[i]), (LPARAM)MAKELONG(FALSE, isaNil));
    DrawWindow(&wndList);
    CHECK(SendMessage(&wndList, LB_GETCOUNT, 0, 0) == 6);
    CHECK(SendMessage(&wndList, LB_GETCURSEL, 0, 0) == iszNil);
    SendMessage(&wndList, LB_SETCURSEL, 1, 0);
    SetFocus(&wndList);
    key(VK_DOWN, 0);
    key(VK_DOWN, 0);
    key(VK_DOWN, 0);
    pump();
    CHECK(SendMessage(&wndList, LB_GETCURSEL, 0, 0) == 4);
    CHECK(lbCmd == 4 && lbLbn == LBN_SELCHANGE && lbLbr == lbrKeys);
    SendMessage(&wndList, LB_GETTEXT, WParamOfPv(sz), (LPARAM)MAKELONG(0, sizeof sz));
    CHECK(!strcmp(sz, "five"));
    pump();
    CHECK(screenHas(41, 8, "five"));
    typeText("t");
    pump();
    CHECK(SendMessage(&wndList, LB_GETCURSEL, 0, 0) == 1); /* "two", after "five" */
    SZI szi = { "zero", isaNil };
    SendMessage(&wndList, LB_INSERTSTRING, WParamOfPv(&szi), (LPARAM)MAKELONG(TRUE, 0));
    CHECK(SendMessage(&wndList, LB_GETCURSEL, 0, 0) == 2);
    SendMessage(&wndList, LB_DELETESTRING, 0, (LPARAM)MAKELONG(TRUE, 0));
    CHECK(SendMessage(&wndList, LB_GETCOUNT, 0, 0) == 6);
    WORD isz, disz;
    GetListBoxOrientation(&wndList, &isz, &disz);
    CHECK(isz == 1);
    SetFocus(&wndMain);

    /* A scroll bar. */
    SetScrollRange(&wndSb, 0, 10, FALSE);
    CHECK(SetScrollPos(&wndSb, 4, TRUE) == 0 && GetScrollPos(&wndSb) == 4);
    SetScrollPos(&wndSb, 50, FALSE);
    CHECK(GetScrollPos(&wndSb) == 10);
    pump();
    CHECK((cell(31, 3) & 0xff) == (BYTE)inch.chUpArrow && (cell(31, 8) & 0xff) == (BYTE)inch.chDownArrow);

    /* Accelerators. */
    key(VK_F5, 0);
    pump();
    CHECK(lastCmd == midOpen && lastCmdHi == 1 && initPopup == 1);
    key(VK_X, KK_CONTROL);
    pump();
    CHECK(lastCmd == midCut && lastCmdHi == 1);
    key(VK_F6, 0);
    pump();
    CHECK(disabledCmd == midGone);

    /* The menu with keys: the menu key, Down to open, Down, Enter. */
    lastCmd = 0;
    key(VK_F10, 0);
    key(VK_DOWN, 0);
    key(VK_DOWN, 0);
    key(VK_RETURN, 0);
    pump();
    CHECK(lastCmd == midSave && lastCmdHi == 0);
    CHECK(menuSelect >= 3 && menuInactive == 1);
    CHECK(screenHas(2, 0, "File") && screenHas(1, 1, "MAIN"));
    /* Alt+E opens Edit; Right goes to File; X chooses Exit. */
    key('e', KK_ALT);
    key(VK_RIGHT, 0);
    typeText("x");
    pump();
    CHECK(lastCmd == midExit && menuInactive == 2);
    /* Open a menu and close it with Esc: WM_COMMAND with HIWORD 2. */
    key(VK_ESCAPE, 0);
    OpenMenu(midEdit);
    pump();
    CHECK(lastCmd == midEdit && lastCmdHi == 2);
    CHECK(screenHas(1, 1, "MAIN"));
    EnableMenuItem(midSave, FALSE);
    CheckMenuItem(midOpen, TRUE);
    CHECK(FMenuItemChecked(midOpen) && !FindMenuItem(midSave)->fEnabled && FindMenuItem(999) == NULL);
    abAbort = abAbortNone;

    /* The alarm. */
    SetAlarm(&wndMain, 2);
    DWORD t0 = ClockTicks();
    while (!alarms && ClockTicks() - t0 < 40)
        pump();
    CHECK(alarms == 1);

    /* A dialog: type in the edit item, check the box, change the radio
     * group and the list box, type a count, then Enter. */
    HCABTEST hcab = (HCABTEST)HcabAlloc(cabiCABTEST);
    CHECK(hcab != NULL && ((*hcab)->cabh.cagHandle & ~fCabSab) == 1);
    SzToCab((HCAB)hcab, "abc", Iag(HCABTEST, hszName));
    (*hcab)->iFormat = 1;
    (*hcab)->wCount = 7;
    key(VK_END, 0);
    typeText("d");
    key(VK_TAB, 0);
    typeText(" ");
    key(VK_TAB, 0);
    key(VK_DOWN, 0);
    key(VK_TAB, 0);
    key(VK_DOWN, 0);
    key(VK_TAB, 0);
    typeText("42");
    key(VK_RETURN, 0);
    TMC tmc = TmcDoDlg(&dlgTest, (HCAB)hcab);
    CHECK(tmc == tmcOK);
    CHECK(dlmInits == 1 && dlmTerms == 1 && dlmClicks >= 2 && dlmChanges >= 2);
    CHECK(!strcmp(SzFromCab((HCAB)hcab, sz, sizeof sz, Iag(HCABTEST, hszName)), "abcd"));
    CHECK((*hcab)->fBackup == 1 && (*hcab)->iFormat == 2 && (*hcab)->iColor == 1);
    CHECK((*hcab)->wCount == 42);
    pump();
    CHECK(screenHas(1, 1, "MAIN")); /* the cells under the dialog are back */

    /* Mnemonics and Esc: nothing goes into the CAB. */
    key('b', KK_ALT);
    key(VK_ESCAPE, 0);
    CHECK(TmcDoDlg(&dlgTest, (HCAB)hcab) == tmcCancel);
    CHECK((*hcab)->fBackup == 1);
    /* A bad count keeps the dialog open; Esc ends it. */
    for (int i = 0; i < 4; i++)
        key(VK_TAB, 0);
    typeText("x");
    key(VK_RETURN, 0);
    key(VK_ESCAPE, 0);
    CHECK(TmcDoDlg(&dlgTest, (HCAB)hcab) == tmcCancel && (*hcab)->wCount == 42);
    FreeCab((HCAB)hcab);

    /* A message box: Tab to No and press Space. */
    key(VK_TAB, 0);
    typeText(" ");
    CHECK(MessageBox("Proceed?", NULL, NULL, MB_YESNO) == IDNO);
    key(VK_RETURN, 0);
    CHECK(MessageBox("Title", "Line one", "Line two", MB_OKCANCEL | MB_CAPTION) == IDOK);
    key(VK_ESCAPE, 0);
    CHECK(MessageBox("Stop?", NULL, NULL, MB_OK) == IDOK);
    pump();
    CHECK(GetFocus() == &wndMain);

    /* Overlapping windows: B is over A, so A cannot draw where B is. */
    AddChild(&wndMain, &wndA);
    AddChild(&wndMain, &wndB);
    DrawWindow(&wndA);
    DrawWindow(&wndB);
    DrawWindow(&wndA);
    pump();
    CHECK((cell(52, 11) & 0xff) == 'A' && (cell(60, 14) & 0xff) == 'B');
    CHECK(paintsA == 2 && paintsB == 1);
    CHECK(FIsTopWindow(&wndB) && PwndGetTopWindow(&wndA) == &wndB);
    WindowToTop(&wndA);
    RedrawDamagedRegions();
    pump();
    CHECK((cell(60, 14) & 0xff) == 'A' && FIsTopWindow(&wndA));
    CHECK(screenHas(51, 10, "[") && (cell(52, 10) & 0xff) == (BYTE)inch.chClose);
    MoveWindowOverlap(&wndB, 20, 15);
    RedrawDamagedRegions();
    pump();
    CHECK((cell(22, 16) & 0xff) == 'B' && (cell(60, 12) & 0xff) == 'A');
    CloseWindowOverlap(&wndB);
    RedrawDamagedRegions();
    pump();
    CHECK((cell(22, 16) & 0xff) != 'B');

    /* Files. */
    FDE fde;
    CHECK(FFindFirst(&fde, "*.*", 0x10));
    FindClose();

    EndCow(TRUE);
    for (int i = 0; i < nfail; i++)
        printf("FAIL cwin.c:%d\n", line[i]);
    printf(fails ? "%d FAILED\n" : "ALL PASSED\n", fails);
    return fails != 0;
}
