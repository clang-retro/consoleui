/* A file viewer with Character Windows (<cwin.h>): a menu bar with
 * accelerators, a status line with menu help, a viewer window with a
 * scroll bar, an SDM Open dialog with a list of files, an Options dialog,
 * message boxes, and two overlapping windows that move, size and close
 * with the mouse or the keyboard. Works with the keyboard alone (Alt or
 * F10 for the menus, Tab between the items of a dialog, Enter and Esc)
 * and with a mouse.
 *
 * Build: clang --target=i8086-pc-msdos -mcmodel=medium -Os cwdemo.c -lcwin -o cwdemo.exe
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include <cwin.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- The menus. ---- */

enum {
    midFile = 100, midOpen, midInfo, midExit,
    midView = 200, midTop, midBottom, midOptions,
    midWindow = 300, midNotes, midClock, midMove, midSize,
    midHelp = 400, midKeys, midAbout,
};

static MENUITEM rgmiFile[] = {
    menuitem(midOpen, "Open...\tF3", 0),
    menuitem(midInfo, "Information", 0),
    menuitemSep(),
    menuitemX(midExit, "Exit\tAlt+F4", 1, 0),
};
static MENUITEM rgmiView[] = {
    menuitem(midTop, "Top\tCtrl+Home", 0),
    menuitem(midBottom, "Bottom\tCtrl+End", 0),
    menuitemSep(),
    menuitem(midOptions, "Options...", 0),
};
static MENUITEM rgmiWindow[] = {
    menuitem(midNotes, "Notes", 0),
    menuitem(midClock, "Clock", 0),
    menuitemSep(),
    menuitem(midMove, "Move", 0),
    menuitem(midSize, "Size", 0),
};
static MENUITEM rgmiHelp[] = {
    menuitem(midKeys, "Keys", 0),
    menuitem(midAbout, "About...", 0),
};
static MENU rgmenu[] = {
    menuStatic(midFile, 2, "File", rgmiFile, 0),
    menuStatic(midView, 8, "View", rgmiView, 0),
    menuStatic(midWindow, 14, "Window", rgmiWindow, 0),
    menuStatic(midHelp, 22, "Help", rgmiHelp, 0),
};
static MPVKEYID rgkey[] = {
    { VkeyOfVkKk(VK_F3, 0), midOpen },
    { VkeyOfVkKk(VK_F4, KK_ALT), midExit },
    { VkeyOfVkKk(VK_HOME, KK_CONTROL), midTop },
    { VkeyOfVkKk(VK_END, KK_CONTROL), midBottom },
    { 0, 0 },
};
static MENUBAR menubar = { 4, rgmenu, rgkey };

/* The status line text of each menu item and menu. */
static const struct {
    WORD id;
    const char *sz;
} rghelp[] = {
    { midFile, "Open a file, or leave the program" },
    { midOpen, "Show a file in the viewer" },
    { midInfo, "Show the size of the file" },
    { midExit, "Leave the program" },
    { midView, "Move in the file, or change the options" },
    { midTop, "Go to the first line" },
    { midBottom, "Go to the last line" },
    { midOptions, "Change the colors and the tab size" },
    { midWindow, "Show, move or size the overlapping windows" },
    { midNotes, "Show or hide the Notes window" },
    { midClock, "Show or hide the Clock window" },
    { midMove, "Move the top window with the arrow keys" },
    { midSize, "Size the top window with the arrow keys" },
    { midHelp, "Get help" },
    { midKeys, "Show the keys of the program" },
    { midAbout, "Show the name of the program" },
};

/* ---- The windows. ---- */

#define isaText   (isaUser + 0)
#define isaStatus (isaUser + 1)
#define isaNotes  (isaUser + 2)
#define isaClock  (isaUser + 3)

static LONG FAR PASCAL MainProc(PWND, WORD, WPARAM, LPARAM);
static LONG FAR PASCAL ViewProc(PWND, WORD, WPARAM, LPARAM);
static LONG FAR PASCAL OverProc(PWND, WORD, WPARAM, LPARAM);

static WND wndMain, wndView, wndScroll, wndNotes, wndClock;

static char szFile[80] = "(none)";
static char *pchText;   /* the text of the file */
static WORD *rgichLine; /* the start of each line */
static WORD clines, ilineTop, cchTab = 8;
static WORD iScheme;
static char szStatus[81];
static BOOL fQuit;

/* Show text on the status line (the last line of the screen). */
static void
SetStatus(const char *sz)
{
    strncpy(szStatus, sz, sizeof szStatus - 1);
    RRC rrc;
    SetRect(&rrc, 0, (RY)(ayMac - 1), axMac, ayMac);
    FillRrc(NULL, &rrc, ' ', isaStatus);
    TextOut(NULL, 1, (RY)(ayMac - 1), szStatus, -1, isaStatus);
}

/* Return the status line text of a menu or a menu item. */
static const char *
SzHelp(WORD id)
{
    for (unsigned i = 0; i < sizeof rghelp / sizeof rghelp[0]; i++)
        if (rghelp[i].id == id)
            return rghelp[i].sz;
    return "";
}

/* The built-in text, when no file is open. */
static const char szWelcome[] =
    "Character Windows demonstration\n"
    "\n"
    "This program uses the CW (COW) programming interface:\n"
    "  - a menu bar (Alt or F10), with accelerators such as F3\n"
    "  - the status line shows help for the menu items\n"
    "  - this viewer window has a scroll bar\n"
    "  - File Open is an SDM dialog with a list of files\n"
    "  - View Options is an SDM dialog with radio buttons\n"
    "  - Window Notes and Window Clock show overlapping windows\n"
    "\n"
    "Click a title bar and drag it to move an overlapping window.\n"
    "Drag the bottom right corner to change its size.\n"
    "Click [x] to close it. The Window menu does the same with keys.\n";

/* Index the lines of pchText. */
static void
IndexLines(void)
{
    WORD n = 1;
    for (const char *p = pchText; *p; p++)
        if (*p == '\n')
            n++;
    free(rgichLine);
    rgichLine = (WORD *)malloc(n * sizeof(WORD));
    clines = 0;
    if (!rgichLine)
        return;
    rgichLine[clines++] = 0;
    for (WORD i = 0; pchText[i]; i++)
        if (pchText[i] == '\n' && pchText[i + 1])
            rgichLine[clines++] = (WORD)(i + 1);
    ilineTop = 0;
}

/* Load a file into the viewer (at most 30000 bytes). Return FALSE when
 * the file cannot be read. */
static BOOL
FLoadFile(const char *sz)
{
    FILE *pf = fopen(sz, "rb");
    if (!pf)
        return FALSE;
    char *p = (char *)malloc(30001);
    if (!p) {
        fclose(pf);
        return FALSE;
    }
    size_t n = fread(p, 1, 30000, pf);
    fclose(pf);
    p[n] = 0;
    for (size_t i = 0; i < n; i++)
        if (p[i] == 0)
            p[i] = ' ';
    if (pchText != szWelcome)
        free(pchText);
    pchText = p;
    strncpy(szFile, sz, sizeof szFile - 1);
    IndexLines();
    return TRUE;
}

/* Return the number of lines in the viewer. */
static int
CLinesView(void)
{
    return wndView.arcClient.ayBottom - wndView.arcClient.ayTop;
}

/* Scroll the viewer to line iline and draw it. */
static void
ScrollTo(int iline)
{
    int max = (int)clines - CLinesView();
    if (iline > max)
        iline = max;
    if (iline < 0)
        iline = 0;
    ilineTop = (WORD)iline;
    SetScrollRange(&wndScroll, 0, (short)(max > 0 ? max : 0), FALSE);
    SetScrollPos(&wndScroll, (short)ilineTop, TRUE);
    DrawWindow(&wndView);
}

/* ---- Dialogs. ---- */

typedef struct {
    CABH cabh;
    char **hszName;
    WORD iFile;
} CABOPEN;
typedef CABOPEN **HCABOPEN;

#define tmcOpenName (tmcUserMin + 0)
#define tmcOpenList (tmcUserMin + 1)

/* The list of files in the current directory. */
static char (*rgszFiles)[13];
static WORD cFiles;

/* Find the files in the current directory. */
static void
FindFiles(void)
{
    FDE fde;
    cFiles = 0;
    free(rgszFiles);
    rgszFiles = (char (*)[13])malloc(200 * 13);
    if (!rgszFiles)
        return;
    for (WORD f = FFindFirst(&fde, "*.*", 0); f && cFiles < 200; f = FFindNext(&fde))
        strcpy(rgszFiles[cFiles++], fde.szName);
    FindClose();
}

/* The fill procedure of the file list box. */
static WORD FAR PASCAL
FileList(WORD tmm, char *sz, WORD isz, WORD tmc, WORD wParam, WPARAM bArg)
{
    (void)tmc;
    (void)wParam;
    (void)bArg;
    if (tmm == tmmCount)
        return cFiles;
    if (tmm == tmmText && isz < cFiles) {
        strcpy(sz, rgszFiles[isz]);
        return TRUE;
    }
    return FALSE;
}

static TM rgtmOpen[] = {
    tmStaticText(tmcNull, 1, 0, 10, "File &name:"),
    tmEdit(tmcOpenName, 12, 0, 26, Iag(HCABOPEN, hszName)),
    tmStaticText(tmcNull, 1, 2, 10, "&Files:"),
    tmListBox(tmcOpenList, 1, 3, 24, 9, Iag(HCABOPEN, iFile), FileList, ftmCombo),
    tmOkButton(27, 4),
    tmCancelButton(27, 6),
    tmEnd,
};
static DLG dlgOpen = dlgMake(42, 14, "Open", 0, NULL, rgtmOpen);

/* Run the Open dialog and load the file. */
static void
DoOpen(void)
{
    FindFiles();
    rgtmOpen[3].wParam = tmcOpenName; /* the combo list fills the name */
    HCABOPEN hcab = (HCABOPEN)HcabAlloc(cabiOf(CABOPEN, 1));
    if (!hcab) {
        OutOfMemory();
        return;
    }
    SzToCab((HCAB)hcab, "", Iag(HCABOPEN, hszName));
    if (TmcDoDlg(&dlgOpen, (HCAB)hcab) == tmcOK) {
        char sz[80];
        SzFromCab((HCAB)hcab, sz, sizeof sz, Iag(HCABOPEN, hszName));
        if (!FLoadFile(sz))
            MessageBox("The file cannot be read:", sz, NULL, MB_OK | MB_BEEP);
        ScrollTo(0);
    }
    FreeCab((HCAB)hcab);
}

typedef struct {
    CABH cabh;
    WORD iScheme;
    WORD fWide;
} CABOPT;
typedef CABOPT **HCABOPT;

#define tmcScheme (tmcUserMin + 0)
#define tmcWide   (tmcUserMin + 1)

static TM rgtmOptions[] = {
    tmGroupBox(1, 0, 24, 5, "Colors"),
    tmRadioGroup(tmcScheme, Iag(HCABOPT, iScheme)),
    tmRadioButton(3, 1, 18, "&Blue"),
    tmRadioButton(3, 2, 18, "B&lack"),
    tmRadioButton(3, 3, 18, "&Cyan"),
    tmCheckBox(tmcWide, 1, 6, 24, "&Wide tabs (8)", Iag(HCABOPT, fWide)),
    tmOkButton(27, 1),
    tmCancelButton(27, 3),
    tmEnd,
};
static DLG dlgOptions = dlgMake(42, 10, "Options", 0, NULL, rgtmOptions);

/* Set the colors of the viewer for a scheme. */
static void
SetScheme(WORD i)
{
    static const BYTE rgco[3][2] = { { 15, 1 }, { 7, 0 }, { 0, 3 } };
    iScheme = i < 3 ? i : 0;
    SetIsaColor(isaText, rgco[iScheme][0], rgco[iScheme][1]);
}

/* Run the Options dialog. */
static void
DoOptions(void)
{
    CABOPT cab;
    CABOPT *pcab = &cab;
    HCAB hcab = (HCAB)&pcab;
    InitCab(hcab, cabiOf(CABOPT, 0));
    cab.iScheme = iScheme;
    cab.fWide = cchTab == 8;
    if (TmcDoDlg(&dlgOptions, hcab) == tmcOK) {
        SetScheme(cab.iScheme);
        cchTab = cab.fWide ? 8 : 4;
        DrawWindow(&wndView);
    }
}

/* ---- Window procedures. ---- */

/* Show or hide an overlapping window. */
static void
ToggleOverlap(PWND pwnd)
{
    if (pwnd->pwndParent) {
        CloseWindowOverlap(pwnd);
        pwnd->pwndParent = NULL;
        RedrawDamagedRegions();
    } else {
        AddChild(&wndMain, pwnd);
        DrawWindow(pwnd);
        DrawOverlapShadow(pwnd);
    }
}

/* Return the top overlapping window, or NULL. */
static PWND
PwndTopOverlap(void)
{
    PWND p = PwndGetTopWindow(&wndView);
    return p && (p->style & WS_OVERLAP) ? p : NULL;
}

/* The main window: the menu commands, menu help and the clock. */
static LONG FAR PASCAL
MainProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_PAINT:
        FillWindow(pwnd, isaBackground);
        return 0;
    case WM_MENUSELECT:
        if (lParam == 0)
            SetStatus("F1 Help  F3 Open  F10 Menu  Alt+F4 Exit");
        else
            SetStatus(SzHelp((WORD)wParam));
        return 0;
    case WM_ALARM:
        if (wndClock.pwndParent)
            DrawWindow(&wndClock);
        SetAlarm(pwnd, 18);
        return 0;
    case WM_CHAR:
        if (wParam == VK_ESCAPE)
            SetStatus("Press Alt+F4 to leave");
        return 0;
    case WM_COMMAND:
        if (HIWORD(lParam) == 2)
            return 0; /* a menu closed with no choice */
        switch (wParam) {
        case midOpen:
            DoOpen();
            break;
        case midInfo: {
            char sz[60];
            sprintf(sz, "%u lines", clines);
            MessageBox("File", szFile, sz, MB_OK | MB_CAPTION);
            break;
        }
        case midExit:
            if (MessageBox("Leave the program?", NULL, NULL, MB_YESNO) == IDYES)
                fQuit = TRUE;
            break;
        case midTop:
            ScrollTo(0);
            break;
        case midBottom:
            ScrollTo(clines);
            break;
        case midOptions:
            DoOptions();
            break;
        case midNotes:
            ToggleOverlap(&wndNotes);
            break;
        case midClock:
            ToggleOverlap(&wndClock);
            break;
        case midMove:
            if (PwndTopOverlap())
                FMoveOverlapWithKeyboard(PwndTopOverlap());
            break;
        case midSize:
            if (PwndTopOverlap())
                FSizeOverlapWithKeyboard(PwndTopOverlap());
            break;
        case midKeys:
            MessageBox("Alt or F10: the menus.  F3: Open.", "Arrows, PgUp, PgDn: scroll the file.",
                       "Tab, Enter, Esc: dialog boxes.", MB_OK);
            break;
        case midAbout:
            MessageBox("About", "Character Windows demonstration", "clang-retro consoleui", MB_OK | MB_CAPTION);
            break;
        }
        return 0;
    case WM_INITMENUPOPUP:
        if (wParam == midWindow) {
            CheckMenuItem(midNotes, wndNotes.pwndParent != NULL);
            CheckMenuItem(midClock, wndClock.pwndParent != NULL);
            EnableMenuItem(midMove, PwndTopOverlap() != NULL);
            EnableMenuItem(midSize, PwndTopOverlap() != NULL);
        }
        return 0;
    }
    return 0;
}

/* The viewer window: the lines of the file, keys and the scroll bar. */
static LONG FAR PASCAL
ViewProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_PAINT: {
        FillWindow(pwnd, isaText);
        DrawBorder(pwnd, &boxDouble, isaText, szFile);
        RRC rrc;
        GetClientRrc(pwnd, &rrc);
        for (int y = 0; y < CLinesView() && ilineTop + y < clines; y++) {
            char sz[256];
            const char *p = pchText + rgichLine[ilineTop + y];
            int x = 0;
            for (; *p && *p != '\n' && x < (int)sizeof sz - 8 && x < rrc.rxRight; p++) {
                if (*p == '\t') {
                    do
                        sz[x++] = ' ';
                    while (x % cchTab);
                } else if (*p != '\r') {
                    sz[x++] = *p;
                }
            }
            TextOut(pwnd, 0, (RY)y, sz, (short)x, isaText);
        }
        return 0;
    }
    case WM_CHAR: {
        int page = CLinesView() - 1;
        switch (wParam) {
        case VK_UP: ScrollTo(ilineTop - 1); break;
        case VK_DOWN: ScrollTo(ilineTop + 1); break;
        case VK_PRIOR: ScrollTo(ilineTop - page); break;
        case VK_NEXT: ScrollTo(ilineTop + page); break;
        case VK_HOME: ScrollTo(0); break;
        case VK_END: ScrollTo(clines); break;
        default: return (LONG)SendMessage(pwnd->pwndParent, message, wParam, lParam);
        }
        return 0;
    }
    case WM_VSCROLL: {
        int page = CLinesView() - 1;
        switch (wParam) {
        case SB_LINEUP: ScrollTo(ilineTop - 1); break;
        case SB_LINEDOWN: ScrollTo(ilineTop + 1); break;
        case SB_PAGEUP: ScrollTo(ilineTop - page); break;
        case SB_PAGEDOWN: ScrollTo(ilineTop + page); break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: ScrollTo(PosOfScrollLParam(lParam)); break;
        }
        return 0;
    }
    case WM_LBUTTONDOWN:
        SetFocus(pwnd);
        return 0;
    }
    return 0;
}

/* The overlapping windows: Notes shows text, Clock shows the time. */
static LONG FAR PASCAL
OverProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_PAINT: {
        WORD isa = pwnd == &wndClock ? isaClock : isaNotes;
        FillWindow(pwnd, isa);
        DrawBorder(pwnd, FIsTopWindow(pwnd) ? &boxDouble : &boxSingle, isa,
                   pwnd == &wndClock ? "Clock" : "Notes");
        if (pwnd == &wndClock) {
            char sz[20];
            DWORD t = ClockTicks() * 10 / 182;
            sprintf(sz, "%02lu:%02lu:%02lu", (unsigned long)(t / 3600 % 24), (unsigned long)(t / 60 % 60),
                    (unsigned long)(t % 60));
            TextOut(pwnd, 1, 1, sz, -1, isa);
        } else {
            TextOut(pwnd, 1, 0, "Drag the title to move.", -1, isa);
            TextOut(pwnd, 1, 1, "Drag the corner to size.", -1, isa);
            TextOut(pwnd, 1, 2, "Click [x] to close.", -1, isa);
        }
        return 0;
    }
    case WM_ACTIVATE:
        return TRUE;
    case WM_MOVE:
        MoveWindowOverlap(pwnd, HIBYTE(HIWORD(lParam)), LOBYTE(HIWORD(lParam)));
        RedrawDamagedRegions();
        DrawOverlapShadow(pwnd);
        return 0;
    case WM_SIZE:
        SizeWindowOverlap(pwnd, HIBYTE(LOWORD(lParam)), LOBYTE(LOWORD(lParam)));
        RedrawDamagedRegions();
        DrawOverlapShadow(pwnd);
        return 0;
    case WM_CLOSE:
        ToggleOverlap(pwnd);
        return 0;
    case WM_ZOOM:
        MessageBox("Zoom is not available here.", NULL, NULL, MB_OK);
        return 0;
    }
    (void)wParam;
    return 0;
}

int
main(int argc, char **argv)
{
    INST inst;
    if (!FInitCow() || !FQueryInst(&inst, 0) || !FInitScreen(&inst)) {
        fprintf(stderr, "cwdemo: the screen cannot be used\n");
        return 1;
    }
    SetMenuKeys(VK_MENU, VK_F10);
    SetIsaColor(isaStatus, 0, 3);
    SetIsaColor(isaNotes, 0, 6);
    SetIsaColor(isaClock, 15, 5);
    SetScheme(0);

    /* The windows: the main window, the viewer with its scroll bar, and
     * two overlapping windows (not shown at first). */
    int ax = axMac, ay = ayMac;
    static WND wndInit = wndGeneric(0, 0, TRUE, 0, 0, 0, 0, NULL, NULL, NULL, NULL) { 0 } endWndGeneric;
    wndMain = wndInit;
    wndMain.style = WS_TILED;
    wndMain.pfnWndProc = MainProc;
    wndMain.arcWindow = (ARC){ 0, 1, (BYTE)ax, (BYTE)(ay - 1) };
    SetWindowStyle(&wndMain, WS_TILED);

    wndView = wndInit;
    wndView.id = 1;
    wndView.pfnWndProc = ViewProc;
    wndView.arcWindow = (ARC){ 0, 1, (BYTE)ax, (BYTE)(ay - 1) };
    SetWindowStyle(&wndView, WS_CHILD | WS_BORDER | WS_CLIPOUT);

    wndScroll = wndInit;
    wndScroll.id = 2;
    wndScroll.pfnWndProc = ScrollBarWndProc;
    wndScroll.arcWindow = (ARC){ (BYTE)(ax - 1), 2, (BYTE)ax, (BYTE)(ay - 2) };
    SetWindowStyle(&wndScroll, WS_CHILD | WS_SCROLL | SBS_VERT);

    wndNotes = wndInit;
    wndNotes.id = 3;
    wndNotes.pfnWndProc = OverProc;
    wndNotes.arcWindow = (ARC){ 40, 6, 68, 12 };
    SetWindowStyle(&wndNotes, WS_CHILD | WS_BORDER | WS_OVERLAP | WS_CLIPOUT);

    wndClock = wndInit;
    wndClock.id = 4;
    wndClock.pfnWndProc = OverProc;
    wndClock.arcWindow = (ARC){ 50, 14, 66, 18 };
    SetWindowStyle(&wndClock, WS_CHILD | WS_BORDER | WS_OVERLAP | WS_CLIPOUT);

    AddChild(NULL, &wndMain);
    AddChild(&wndMain, &wndView);
    AddChild(&wndView, &wndScroll);
    EnableOverlap(TRUE);
    InitMenu(&wndMain, &menubar);

    pchText = (char *)szWelcome;
    IndexLines();
    if (argc > 1 && !FLoadFile(argv[1]))
        pchText = (char *)szWelcome;
    DrawWindow(NULL);
    ScrollTo(0);
    SetStatus("F1 Help  F3 Open  F10 Menu  Alt+F4 Exit");
    SetFocus(&wndView);
    SetAlarm(&wndMain, 18);

    while (!fQuit) {
        MSG msg;
        if (PeekMessage(&msg))
            DispatchMessage(&msg);
    }
    EndCow(TRUE);
    return 0;
}
