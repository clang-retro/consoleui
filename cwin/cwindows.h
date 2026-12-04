/* <cwindows.h>: Character Windows (CW) for 16-bit DOS and terminals.
 *
 * Character Windows, first named Character Oriented Windows (COW), is the
 * text-mode window system of the Microsoft character-mode applications of
 * 1986 to 1992 (Works, Word 5, Multiplan 4, QuickC, the DOS Shell). This
 * header has the CW 2.22 programming interface: statically defined WND
 * structures linked into a window tree with AddChild, window procedures
 * that get CW messages, drawing in character cells with ISA colors and
 * draw modes, a menu bar from MENUBAR/MENU/MENUITEM tables, scroll bars,
 * edit items and list boxes, MessageBox, the Standard Dialog Manager (SDM,
 * in <csdm.h>), overlapping windows, and the screen and keyboard driver
 * calls (FInitCow, FQueryInst, FInitScreen, EndCow).
 *
 * This is an independent implementation, written from the descriptions of
 * the API. It is not Microsoft's COW.LIB, and the numeric values of the
 * constants are not the same as Microsoft's. Programs must be compiled
 * again with this header.
 *
 * Message parameters. With near data pointers (tiny, small and medium
 * models) WPARAM is a WORD and LPARAM a DWORD, and a pointer in a message
 * is in LOWORD or HIWORD as in the CW documentation. With far data or on
 * a 32-bit or 64-bit system, a pointer does not fit in 16 bits: then
 * LPARAM has 64 bits, the word parts stay in LOWORD and HIWORD, and the
 * pointer is in the other bits. Portable code gets pointers from messages
 * with PvOfLParam and PwndOfScrollLParam.
 *
 * Link with -lcwin.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#ifndef _CWINDOWS_H_
#define _CWINDOWS_H_

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Base types. ---- */

#define FAR
#define NEAR
#define PASCAL
#define CDECL
#define STATIC static
#define VOID void

#ifndef NULL
#define NULL 0
#endif
#define FALSE 0
#define TRUE 1

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
#if defined(__LP64__) || defined(_LP64)
typedef unsigned int DWORD;
typedef int LONG;
#else
typedef unsigned long DWORD;
typedef long LONG;
#endif
typedef unsigned BITS;
typedef WORD HANDLE;

/* Coordinates: absolute (screen) and relative (client area), in cells. */
typedef WORD AX;
typedef WORD AY;
typedef WORD RX;
typedef WORD RY;
typedef WORD ISA;   /* an index to a screen attribute */
typedef WORD DI;    /* draw info: a draw mode | an ISA */
typedef WORD VK;    /* a virtual key, 256 or more */
typedef WORD KK;    /* key shift states */

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 2
#define CW_NEAR_DATA 1
typedef WORD WPARAM;
typedef DWORD LPARAM;
#else
typedef unsigned long WPARAM;
typedef unsigned long long LPARAM;
#endif

#define LOBYTE(w) ((BYTE)(w))
#define HIBYTE(w) ((BYTE)((WORD)(w) >> 8))
#define LOWORD(l) ((WORD)(l))
#define HIWORD(l) ((WORD)((DWORD)(l) >> 16))
#define MAKEWORD(lo, hi) ((WORD)(((BYTE)(lo)) | ((WORD)(BYTE)(hi)) << 8))
#define MAKELONG(lo, hi) ((DWORD)(((WORD)(lo)) | ((DWORD)(WORD)(hi)) << 16))

/* Pointers in message parameters (refer to the comment at the top).
 * LParamOfPvW: a pointer in the LOWORD part and w in HIWORD (WM_COMMAND,
 * WM_INITMENUPOPUP, WM_MENUSELECT). LParamOfScroll: pos in LOWORD and the
 * scroll bar window in the HIWORD part (WM_VSCROLL, WM_HSCROLL). */
#ifdef CW_NEAR_DATA
#define LParamOfPvW(pv, w) ((LPARAM)MAKELONG((WORD)(pv), (w)))
#define PvOfLParam(l) ((void *)LOWORD(l))
#define LParamOfScroll(pos, pwnd) ((LPARAM)MAKELONG((pos), (WORD)(pwnd)))
#define PwndOfScrollLParam(l) ((PWND)HIWORD(l))
#define WParamOfPv(pv) ((WPARAM)(pv))
#define PvOfWParam(w) ((void *)(w))
#else
#define CW_PVHI(pv) ((LPARAM)((unsigned long)(pv) >> 16) << 32)
#define CW_PVOF(lo, l) ((void *)(unsigned long)((lo) | (((l) >> 32) << 16)))
#define LParamOfPvW(pv, w) \
    ((LPARAM)((unsigned long)(pv) & 0xffff) | ((LPARAM)(WORD)(w) << 16) | CW_PVHI(pv))
#define PvOfLParam(l) CW_PVOF((l) & 0xffff, (LPARAM)(l))
#define LParamOfScroll(pos, pwnd) \
    ((LPARAM)(WORD)(pos) | ((LPARAM)((unsigned long)(pwnd) & 0xffff) << 16) | CW_PVHI(pwnd))
#define PwndOfScrollLParam(l) ((PWND)CW_PVOF(((l) >> 16) & 0xffff, (LPARAM)(l)))
#define WParamOfPv(pv) ((WPARAM)(pv))
#define PvOfWParam(w) ((void *)(w))
#endif
#define PosOfScrollLParam(l) ((short)LOWORD(l))

/* ---- Rectangles, boxes and the window. ---- */

/* A rectangle relative to the client area of a window. The right and
 * bottom values are one more than the last column and row. */
typedef struct {
    BYTE rxLeft;
    BYTE ryTop;
    BYTE rxRight;
    BYTE ryBottom;
} RRC;
typedef RRC *PRRC;

/* A rectangle in screen coordinates. */
typedef struct {
    BYTE axLeft;
    BYTE ayTop;
    BYTE axRight;
    BYTE ayBottom;
} ARC;
typedef ARC *PARC;

/* The characters of a box. */
typedef struct {
    char chTopLeftCorner;
    char chTopRightCorner;
    char chBottomLeftCorner;
    char chBottomRightCorner;
    char chTopSide;
    char chBottomSide;
    char chLeftSide;
    char chRightSide;
} BOX;
typedef BOX *PBOX;

struct _wnd;
typedef LONG (FAR PASCAL *PLFN)(struct _wnd *, WORD, WPARAM, LPARAM);
typedef void (FAR PASCAL *PFN)();

#ifndef cwExtraWnd
#define cwExtraWnd 1
#endif

/* The window. Use the macros and functions, not the fields. */
typedef struct _wnd {
    WORD id;
    BITS style : 14;
    BITS fCursorOn : 1;
    BITS fEnabled : 1;
    ARC arcWindow;
    ARC arcClient;
    PLFN pfnWndProc;
    struct _wnd *pwndParent;
    struct _wnd *pwndSibling;
    struct _wnd *pwndChild;
    BYTE axCursor;
    BYTE ayCursor;
    void *pvCw; /* the data of a CW control (private) */
    WORD rgwExtra[cwExtraWnd];
} WND;
typedef WND *PWND;

/* Window styles: the type in the low bits, then the flags. */
#define WS_TILED     0x0000 /* a root window */
#define WS_CHILD     0x0001
#define WS_BORDER    0x0002
#define WS_VSCROLL   0x0004
#define WS_HSCROLL   0x0008
#define WS_CLIPOUT   0x0010 /* clip output where other windows overlap */
#define WS_OVERLAP   0x0020 /* a moveable overlapping window */
#define WS_TYPE      0x01c0
#define WS_STATIC    0x0040
#define WS_BUTTON    0x0080
#define WS_EDIT      0x00c0
#define WS_LISTBOX   0x0100
#define WS_DIALOG    0x0140
#define WS_SCROLL    0x0180
#define WS_SUBTYPE   0x3e00
#define SBS_VERT     0x0200
#define SBS_HORZ     0x0400
#define LBS_SORT     0x0200
#define ES_LEFT      0x0000
#define ES_CENTER    0x0200
#define ES_RIGHT     0x0400

/* The message. */
typedef struct {
    PWND pwnd;
    WORD message;
    WPARAM wParam;
    LPARAM lParam;
    DWORD time;
} MSG;
typedef MSG *PMSG;

/* ---- Menus. ---- */

typedef struct {
    WORD idItem;
    BITS fEnabled : 1;
    BITS fChecked : 1;
    BITS fSeparator : 1;
    BITS fHandle : 1;
    BITS ichHilite : 4;
    BITS bParamUser : 8;
    union {
        char *szItem;
        char **pszItem;
    } u;
    WORD wParamUser;
} MENUITEM;
typedef MENUITEM *PMENUITEM;

typedef struct {
    WORD idMenu;
    BYTE rxTitle;
    BITS ichHilite : 4;
    BITS fHandle : 1;
    BITS fEnabled : 1;
    BITS filler : 2;
    WORD cchTitle;
    char *pchTitle;
    WORD citem;
    WORD cchitemMax;
    union {
        MENUITEM *rgmenuitem;   /* when fHandle is FALSE */
        MENUITEM **prgmenuitem; /* when fHandle is TRUE */
    } u;
    WORD wParamUser;
} MENU;
typedef MENU *PMENU;

/* An accelerator: a key (VkeyOfVkKk) and the menu item it chooses. */
typedef struct {
    WORD vkey;
    WORD idItem;
} MPVKEYID;

typedef struct {
    WORD cmenu;
    MENU *rgmenu;
    MPVKEYID *rgmpvkeyid; /* ends with { 0, 0 } */
} MENUBAR;

/* Static menu items. */
#define menuitem(mid, sz, w) { (mid), TRUE, FALSE, FALSE, FALSE, 0, 0, { (sz) }, (w) }
#define menuitemD(mid, sz, w) { (mid), FALSE, FALSE, FALSE, FALSE, 0, 0, { (sz) }, (w) }
#define menuitemX(mid, sz, ich, w) { (mid), TRUE, FALSE, FALSE, FALSE, (ich), 0, { (sz) }, (w) }
#define menuitemSep() { 0, FALSE, FALSE, TRUE, FALSE, 0, 0, { 0 }, 0 }
/* A static menu: title at column rx, an array of items. */
#define menuStatic(mid, rx, sz, rgitem, w) \
    { (mid), (rx), 0, FALSE, TRUE, 0, sizeof(sz) - 1, (sz), \
      sizeof(rgitem) / sizeof(MENUITEM), 0, { (rgitem) }, (w) }

/* ---- Messages. ---- */

#define WM_NULL            0x0000
#define WM_CREATE          0x0001
#define WM_MOVE            0x0003
#define WM_SIZE            0x0005
#define WM_ACTIVATE        0x0006
#define WM_SETFOCUS        0x0007
#define WM_KILLFOCUS       0x0008
#define WM_PAINT           0x000f
#define WM_CLOSE           0x0010
#define WM_QUIT            0x0012
#define WM_NCLBUTTONDOWN   0x00a1
#define WM_KEYDOWN         0x0100
#define WM_KEYUP           0x0101
#define WM_CHAR            0x0102
#define WM_COMMAND         0x0111
#define WM_HSCROLL         0x0114
#define WM_VSCROLL         0x0115
#define WM_INITMENUPOPUP   0x0117
#define WM_MENUSELECT      0x011f
#define WM_MOUSEMOVE       0x0200
#define WM_LBUTTONDOWN     0x0201
#define WM_LBUTTONUP       0x0202
#define WM_LBUTTONDBLCLK   0x0203
#define WM_RBUTTONDOWN     0x0204
#define WM_RBUTTONUP       0x0205
#define WM_RBUTTONDBLCLK   0x0206
#define WM_CUT             0x0300
#define WM_COPY            0x0301
#define WM_PASTE           0x0302
#define WM_REPAINT         0x0380
#define WM_ZOOM            0x0381
#define WM_ALARM           0x0382
#define WM_DISABLEDCOMMAND 0x0383
#define WM_MENUINACTIVE    0x0384
#define WM_INSERT          0x0385
#define WM_LISTBOX_COMMAND 0x0386
#define WM_DIALOG          0x0387
#define WM_WANTFOCUS       0x0388
#define EN_CHANGE          0x0389 /* sent to the parent of an edit window */
#define EM_SETSEL          0x038a
#define LB_RESETCONTENT    0x0390
#define LB_ADDSTRING       0x0391
#define LB_INSERTSTRING    0x0392
#define LB_DELETESTRING    0x0393
#define LB_REPLACESTRING   0x0394
#define LB_SETCURSEL       0x0395
#define LB_GETCURSEL       0x0396
#define LB_HILITECURSEL    0x0397
#define LB_GETCOUNT        0x0398
#define LB_GETTEXT         0x0399
#define WM_USER            0x0400

/* WM_MENUSELECT wParam when lParam is 0. */
#define enClear   0
#define enCommand 1

/* Mouse message wParam. */
#define MK_LBUTTON     0x0001
#define MK_RBUTTON     0x0002
#define MK_SHIFT       0x0004
#define MK_CONTROL     0x0008
#define MK_MBUTTON     0x0010
#define MK_NONCLIENT_X 0x0020
#define MK_NONCLIENT_Y 0x0040
#define MK_NONCLIENT   (MK_NONCLIENT_X | MK_NONCLIENT_Y)

/* Scroll codes of WM_VSCROLL and WM_HSCROLL. */
#define SB_LINEUP        0
#define SB_LINEDOWN      1
#define SB_PAGEUP        2
#define SB_PAGEDOWN      3
#define SB_THUMBPOSITION 4
#define SB_THUMBTRACK    5
#define SB_TOP           6
#define SB_BOTTOM        7
#define SB_ENDSCROLL     8

/* List box notifications (HIWORD of WM_LISTBOX_COMMAND lParam) and the
 * cause of a selection (LOWORD). */
#define LBN_SELCHANGE    1
#define LBN_DBLCLK       2
#define LBN_SELECT_DONE  3
#define lbrCause         0x00ff
#define lbrOther         0
#define lbrMouse         1
#define lbrScroll        2
#define lbrKeys          3
#define lbrSpace         4
#define flbrReselect     0x0100
#define iszNil           0xffff

/* LB_INSERTSTRING: a string with its color. */
typedef struct {
    char *sz;
    ISA isa;
} SZI;

/* ---- Keys. ---- */

/* KK: the shift states, in HIWORD(lParam) of key messages. The low 9
 * bits are the virtual key before translation. */
#define KK_VK       0x01ff
#define KK_SHIFT    0x0200
#define KK_CONTROL  0x0400
#define KK_ALT      0x0800
#define KK_MENU     KK_ALT
#define KK_SCRLOCK  0x1000
#define KK_NUMLOCK  0x2000
#define KK_CAPLOCK  0x4000
#define KK_CAPITAL  KK_CAPLOCK
#define KK_EXTENDED 0x8000

#define VkeyOfVkKk(vk, kk) ((WORD)(((vk) & KK_VK) | ((kk) & ~KK_VK)))

/* Virtual keys: all are 256 or more, so that WM_CHAR can have a character
 * (less than 256) or a virtual key in wParam. */
#define VK_MIN      0x0100
#define VK_LBUTTON  0x0101
#define VK_RBUTTON  0x0102
#define VK_CANCEL   0x0103
#define VK_BACK     0x0108
#define VK_TAB      0x0109
#define VK_CLEAR    0x010c
#define VK_RETURN   0x010d
#define VK_SHIFT    0x0110
#define VK_CONTROL  0x0111
#define VK_MENU     0x0112
#define VK_ALT      VK_MENU
#define VK_PAUSE    0x0113
#define VK_CAPLOCK  0x0114
#define VK_ESCAPE   0x011b
#define VK_SPACE    0x0120
#define VK_PRIOR    0x0121
#define VK_NEXT     0x0122
#define VK_END      0x0123
#define VK_HOME     0x0124
#define VK_LEFT     0x0125
#define VK_UP       0x0126
#define VK_RIGHT    0x0127
#define VK_DOWN     0x0128
#define VK_PRINT    0x012a
#define VK_INSERT   0x012d
#define VK_DELETE   0x012e
#define VK_0        0x0130
#define VK_1        0x0131
#define VK_2        0x0132
#define VK_3        0x0133
#define VK_4        0x0134
#define VK_5        0x0135
#define VK_6        0x0136
#define VK_7        0x0137
#define VK_8        0x0138
#define VK_9        0x0139
#define VK_A        0x0141
#define VK_B        0x0142
#define VK_C        0x0143
#define VK_D        0x0144
#define VK_E        0x0145
#define VK_F        0x0146
#define VK_G        0x0147
#define VK_H        0x0148
#define VK_I        0x0149
#define VK_J        0x014a
#define VK_K        0x014b
#define VK_L        0x014c
#define VK_M        0x014d
#define VK_N        0x014e
#define VK_O        0x014f
#define VK_P        0x0150
#define VK_Q        0x0151
#define VK_R        0x0152
#define VK_S        0x0153
#define VK_T        0x0154
#define VK_U        0x0155
#define VK_V        0x0156
#define VK_W        0x0157
#define VK_X        0x0158
#define VK_Y        0x0159
#define VK_Z        0x015a
#define VK_NUMPAD0  0x0160
#define VK_NUMPAD1  0x0161
#define VK_NUMPAD2  0x0162
#define VK_NUMPAD3  0x0163
#define VK_NUMPAD4  0x0164
#define VK_NUMPAD5  0x0165
#define VK_NUMPAD6  0x0166
#define VK_NUMPAD7  0x0167
#define VK_NUMPAD8  0x0168
#define VK_NUMPAD9  0x0169
#define VK_MULTIPLY 0x016a
#define VK_ADD      0x016b
#define VK_SUBTRACT 0x016d
#define VK_DECIMAL  0x016e
#define VK_DIVIDE   0x016f
#define VK_F1       0x0170
#define VK_F2       0x0171
#define VK_F3       0x0172
#define VK_F4       0x0173
#define VK_F5       0x0174
#define VK_F6       0x0175
#define VK_F7       0x0176
#define VK_F8       0x0177
#define VK_F9       0x0178
#define VK_F10      0x0179
#define VK_F11      0x017a
#define VK_F12      0x017b
#define VK_NUMLOCK  0x0190
#define VK_SCRLOCK  0x0191
#define VK_HELP_KEY VK_F1

/* ---- Colors and drawing. ---- */

/* System ISAs. The program can change their colors; it uses the ISAs from
 * isaUserMin to isaUserMax - 1 for itself. */
#define isaBackground      0
#define isaHilite          1  /* selections */
#define isaGreyed          2
#define isaEnabled         3
#define isaDisabled        4
#define isaAlert           5
#define isaDialogBox       6
#define isaPushButton      7
#define isaButtonDown      8
#define isaListBox         9
#define isaScrollbar       10
#define isaElevator        11
#define isaMenuBox         12
#define isaMenu            13
#define isaMenuSelected    14
#define isaMenuHilite      15
#define isaMenuHiliteSel   16
#define isaItemHiliteSel   17
#define isaDialogAccel     18
#define isaShadow          19
#define isaEdit            20
#define isaStatusLine      21
#define isaBorder          22
#define isaTitle           23
#define isaUserMin         24
#define isaUser            isaUserMin
#define isaUserMax         64
#define isaMax             isaUserMax
#define isaNil             0x00ff

/* Draw modes. A DI is a draw mode | an ISA. */
#define dmNormal     0x0000
#define dmText       0x0100
#define dmTextOnly   dmText
#define dmForeBack   0x0200
#define dmAttrOnly   dmForeBack
#define dmFore       0x0300
#define dmBack       0x0400
#define dmTextFore   0x0500
#define dmTextBack   0x0600
#define dmTextMapB   0x0700
#define dmTextMapF   0x0800
#define dmMapB       0x0900
#define dmMapF       0x0a00
#define DiMake(dm, isa) ((DI)((dm) | (isa)))

/* The characters that are safe on the current screen. */
typedef struct {
    char chTopLeftCorner1, chTopRightCorner1, chBottomLeftCorner1, chBottomRightCorner1;
    char chTopSide1, chBottomSide1, chLeftSide1, chRightSide1;
    char chMiddleLeft1, chMiddleRight1;
    char chTopLeftCorner2, chTopRightCorner2, chBottomLeftCorner2, chBottomRightCorner2;
    char chTopSide2, chBottomSide2, chLeftSide2, chRightSide2;
    char chUpArrow, chDownArrow, chLeftArrow, chRightArrow;
    char chBullet, chMiddleDot, chScrollbar, chElevator, chShadowInit;
    char chClose, chZoomIn, chZoomOut, chUpDownArrow, chLeftRightArrow;
} INCH;
extern INCH inch;

/* ---- Globals. ---- */

extern BYTE axMac, ayMac;           /* the size of the screen */
extern BYTE fMousePresent;
extern BOOL fMonochrome;
extern char chShadow;               /* the shadow of menus and dialogs */
extern WORD diShadow;               /* 0: no shadows */
extern BOOL fMessage;               /* a message is ready */
extern WORD abAbort;                /* the user pushed Esc or Ctrl+Break */
extern BOOL fPollKeyboard;          /* call PollKeyboard */
extern BYTE fKeyIsUp, fKeyWasUp;
extern BYTE fSingleFloppy;
extern BOOL fFontAvailable;
extern BOOL fInt24Error;
extern BOX boxSingle, boxDouble;
extern BOX boxActiveWindowOut, boxInactiveWindowOut, boxInactiveWindowIn;
#define boxActiveWnd boxActiveWindowOut

#define abAbortNone 0
#define abAbortESC  1
#define abAbortBRK  2

/* ---- Statically defined windows. ---- */

/* The client area of a window at (ax, ay), dax by day cells. */
#define CW_ARCCLIENT(style, ax, ay, dax, day) \
    { (BYTE)((ax) + (((style) & WS_BORDER) ? 1 : 0)), \
      (BYTE)((ay) + (((style) & WS_BORDER) ? 1 : 0)), \
      (BYTE)((ax) + (dax) - (((style) & WS_BORDER) ? 1 : (((style) & WS_VSCROLL) ? 1 : 0))), \
      (BYTE)((ay) + (day) - (((style) & WS_BORDER) ? 1 : (((style) & WS_HSCROLL) ? 1 : 0))) }
#define CW_WNDHEAD(id, style, fEnable, ax, ay, dax, day, pfn, parent, sibling, child) \
    (id), (style), FALSE, (fEnable), \
    { (BYTE)(ax), (BYTE)(ay), (BYTE)((ax) + (dax)), (BYTE)((ay) + (day)) }, \
    CW_ARCCLIENT(style, ax, ay, dax, day), (PLFN)(pfn), (parent), (sibling), (child), 0, 0

/* The data of the CW controls (private: use the functions). */
typedef struct {
    BYTE cwk;
    BYTE fVert;
    WORD ctickRep;
    short posMin, posMax, pos;
} CWSCROLL;
typedef struct {
    BYTE cwk;
    BYTE isa, isaSel;
    char chFill;
    char *rgch;
    WORD cchMax;
    short cchFixed;
    WORD ich, ichSel, ichFirst;
    BYTE fChanged;
} CWEDIT;
typedef struct {
    BYTE cwk;
    BYTE isaNormal, isaSelect;
    BYTE fSorted;
    WORD ctickRep;
    WORD isz, iszTop, csz, cszMax;
    void *rgszi;
} CWLISTBOX;
#define cwkScroll  1
#define cwkEdit    2
#define cwkListBox 3

/* wndGeneric(...) { rgwExtra } endWndGeneric */
#define wndGeneric(id, style, fEnable, ax, ay, dax, day, pfnWndProc, pwndParent, pwndSibling, pwndChild) \
    { CW_WNDHEAD(id, style, fEnable, ax, ay, dax, day, pfnWndProc, pwndParent, pwndSibling, pwndChild), NULL,
#define endWndGeneric }

#define wndScrollBar(id, fVert, fEnable, ax, ay, dax, day, pwndParent, pwndSibling, ctickRep) \
    { CW_WNDHEAD(id, WS_CHILD | WS_SCROLL | ((fVert) ? SBS_VERT : SBS_HORZ), fEnable, ax, ay, dax, day, \
                 ScrollBarWndProc, pwndParent, pwndSibling, NULL), \
      (void *)&(CWSCROLL){ cwkScroll, (fVert), (ctickRep), 0, 0, 0 }, { 0 } }

#define wndListBox(id, fBorder, fSorted, fEnable, ax, ay, dax, day, pfnWndProc, pwndParent, \
                   pwndSibling, pwndChild, isaBox, isaHilite, ctickRep) \
    { CW_WNDHEAD(id, WS_CHILD | WS_LISTBOX | ((fBorder) ? WS_BORDER : 0) | ((fSorted) ? LBS_SORT : 0), \
                 fEnable, ax, ay, dax, day, pfnWndProc, pwndParent, pwndSibling, pwndChild), \
      (void *)&(CWLISTBOX){ cwkListBox, (isaBox), (isaHilite), (fSorted), (ctickRep), \
                            iszNil, 0, 0, 0, NULL }, { 0 } }

#define wndEdit(id, fBorder, fEnable, ax, ay, dax, day, pwndParent, pwndSibling, rgchEdit, cchEdit, \
                chFill, isa, isaSel) \
    { CW_WNDHEAD(id, WS_CHILD | WS_EDIT | ((fBorder) ? WS_BORDER : 0), fEnable, ax, ay, dax, day, \
                 EditWndProc, pwndParent, pwndSibling, NULL), \
      (void *)&(CWEDIT){ cwkEdit, (isa), (isaSel), (chFill), (rgchEdit), (cchEdit), -1, 0, 0, 0, 0 }, \
      { 0 } }

#define IsaListBox(pwnd) (((CWLISTBOX *)(pwnd)->pvCw)->isaNormal)
#define IsaHiliteListBox(pwnd) (((CWLISTBOX *)(pwnd)->pvCw)->isaSelect)

/* Walk the window tree (do not change it with these). */
#define PwndParent(pwnd) ((pwnd)->pwndParent)
#define PwndChild(pwnd) ((pwnd)->pwndChild)
#define PwndSibling(pwnd) ((pwnd)->pwndSibling)

/* Coordinate conversions. */
#define AxOfRx(pwnd, rx) ((AX)((pwnd) ? (pwnd)->arcClient.axLeft + (rx) : (rx)))
#define AyOfRy(pwnd, ry) ((AY)((pwnd) ? (pwnd)->arcClient.ayTop + (ry) : (ry)))
#define RxOfAx(pwnd, ax) ((RX)((pwnd) ? (ax) - (pwnd)->arcClient.axLeft : (ax)))
#define RyOfAy(pwnd, ay) ((RY)((pwnd) ? (ay) - (pwnd)->arcClient.ayTop : (ay)))

/* ---- Windows. ---- */

/** Make pwndChild a child of pwndParent, at the end of the sibling chain.
 *  A NULL parent makes it a root window. */
VOID AddChild(PWND pwndParent, PWND pwndChild);
/** Remove a window from its parent (or from the root windows). */
VOID RemoveChild(PWND pwndChild);
/** Enable or disable a window. A disabled window gets no mouse input. */
VOID EnableWindow(PWND pwnd, BOOL fEnable);
/** Get the client area as a relative rectangle (from 0, 0). */
VOID GetClientRrc(PWND pwnd, RRC *prrc);
/** Change the style of a window, and calculate its client area again. */
VOID SetWindowStyle(PWND pwnd, WORD style);
/** Change the size of a window. */
VOID SetWindowSize(PWND pwnd, BYTE dax, BYTE day);
/** Move a window and its children (no painting). */
VOID MoveWindow(PWND pwnd, AX ax, AY ay);
/** Set the window procedure. */
VOID SetWindowProc(PWND pwnd, PLFN pfn);
/** Get an extra word of the window. */
WORD GetWindowWord(PWND pwnd, WORD iw);
/** Set an extra word of the window. */
VOID SetWindowWord(PWND pwnd, WORD iw, WORD wExtra);
/** Paint a window and its children (WM_PAINT). NULL paints all root
 *  windows and the menu bar. */
VOID DrawWindow(PWND pwnd);
/** Draw the border of a WS_BORDER window, with a title at the top. */
VOID DrawBorder2(PWND pwnd, BOX *pbox, WORD diTop, WORD diRest, char *szTitle);
#define DrawBorder(pwnd, pbox, di, szTitle) DrawBorder2((pwnd), (pbox), (di), (di), (szTitle))
/** Fill the client area of a window with spaces. */
VOID FillWindow(PWND pwnd, WORD di);

/* ---- Rectangles (for RRC and ARC). ---- */

/** Set a rectangle. rx2 and ry2 are one more than the last cell. */
VOID SetRect(PRRC prrc, RX rx1, RY ry1, RX rx2, RY ry2);
/** Set *prrcDest to the intersection. Return TRUE if it is not empty. */
BOOL IntersectRect(PRRC prrcDest, PRRC prrcSrc1, PRRC prrcSrc2);
/** Set *prrcDest to the smallest rectangle that holds the two. */
VOID UnionRect(PRRC prrcDest, PRRC prrcSrc1, PRRC prrcSrc2);
/** Return TRUE if the rectangle is empty. */
BOOL IsRectEmpty(PRRC prrc);
/** Return TRUE if (rx, ry) is in the rectangle. */
BOOL PtInRect(PRRC prrc, RX rx, RY ry);
/** Copy a rectangle. */
VOID CopyRect(PRRC prrcDest, PRRC prrcSrc);
/** Make a rectangle empty. */
VOID SetRectEmpty(PRRC prrcDest);

/* ---- Drawing in a window (relative coordinates, clipped to the client
 * area; a NULL pwnd draws in screen coordinates). ---- */

/** Draw cch characters (-1: to the NUL) at (rx, ry). */
VOID TextOut(PWND pwnd, RX rx, RY ry, char *pch, short cch, WORD di);
/** Draw one character. */
VOID CharOut(PWND pwnd, RX rx, RY ry, char ch, WORD di);
/** Draw one character, with (0, 0) at the corner of the border. */
VOID CharOutBorder(PWND pwnd, RX rx, RY ry, char ch, WORD di);
/** Draw a box on the rectangle. */
VOID DrawBox(PWND pwnd, PRRC prrc, PBOX pbox, WORD di);
/** Fill a rectangle with the character ch. */
VOID FillRrc(PWND pwnd, PRRC prrc, WORD ch, WORD di);
/** Move a drx by dry block from (rxSrc, rySrc) to (rxDest, ryDest). */
VOID BltRrc(PWND pwnd, RX rxDest, RY ryDest, BYTE drx, BYTE dry, RX rxSrc, RY rySrc);
/** Save the cells of a rectangle in a buffer of CbSizeRrc bytes. */
VOID SaveRrc(PWND pwnd, PRRC prrc, BYTE FAR *lpbBuff);
/** Put back cells that SaveRrc saved. */
VOID RestoreRrc(PWND pwnd, PRRC prrc, BYTE FAR *lpbBuff);
/** The number of bytes that SaveRrc needs. */
WORD CbSizeRrc(PRRC prrc);
/** The number of words that SaveRrc needs. */
WORD CwSizeRrc(PRRC prrc);
/** Show or hide the cursor of a window (it shows when it has the focus). */
VOID EnableCursor(PWND pwnd, BOOL fDisplay);
/** Move the cursor of a window. */
VOID MoveCursor(PWND pwnd, RX rx, RY ry);

/* ---- Colors. Colors are 0 to 15, the PC text colors. ---- */

/** Set the colors of an ISA from 3-bit colors and highlight bits. */
VOID SetSysColor(ISA isa, WORD coBack, WORD coFore, BOOL fHiBack, BOOL fHiFore);
/** Set the colors of an ISA. */
VOID SetIsaColor(ISA isa, WORD coFore, WORD coBack);
/** Get the colors of an ISA. */
VOID GetIsaColor(ISA isa, WORD *pcoFore, WORD *pcoBack);
/** Set the 16 attributes that dmMapB, dmMapF, dmTextMapB and dmTextMapF
 *  use for an ISA. */
VOID SetRgca(ISA isa, WORD *rgca);
/** Set the font attributes of an ISA (text modes have none). */
VOID SetIsaFfont(ISA isa, WORD ffont);

/* ---- Focus, capture and the mouse. ---- */

/** Give the keyboard focus to pwnd: WM_KILLFOCUS goes to the old window,
 *  WM_SETFOCUS is posted to the new one. Return the old window. */
PWND SetFocus(PWND pwnd);
/** Return the window with the focus, or NULL. */
PWND GetFocus(void);
/** Send all mouse messages to pwnd. Return the old capture window. */
PWND SetCapture(PWND pwnd);
/** Stop the capture of the mouse. */
VOID ReleaseCapture(void);

/* The mouse cursor. */
typedef struct {
    WORD colHot, rowHot;
    WORD rgwAndMaskGfx[16];
    WORD rgwXorMaskGfx[16];
    WORD wAndMaskText;
    WORD wXorMaskText;
} MCB;
typedef struct {
    WORD xLeft, yTop, xRight, yBottom;
} MCOB;

/** Show (TRUE) or hide the mouse. Return the old state. */
BOOL FEnableMouse(BOOL fDisplay);
/** Set the mouse cursor (the text masks are used). */
VOID SetMouseCursor(MCB *pmcb);
/** Do not show the mouse in the given region (pixels, 8 for each cell). */
VOID MouseConditionalOff(MCOB *pmcob);
/** Swap the mouse buttons. Return the old state. */
BOOL SwapMouseButton(BOOL fSwap);
/** Set the double speed threshold of the mouse (mickeys per second). */
VOID SetMouseDoubleSpeed(WORD mps);
/** Set the double click time, in clock ticks. Return the old time. */
WORD SetDoubleClickTime(WORD time);
/** The size of the buffer for SaveMouseState (0: not possible). */
WORD CbSizeMouseState(void);
/** Save the state of the mouse driver. */
WORD SaveMouseState(BYTE FAR *lpbBuffer);
/** Restore the state of the mouse driver. */
WORD RestoreMouseState(BYTE FAR *lpbBuffer);

/* ---- Messages. ---- */

/** Get the next message into *pmsg. Return FALSE when there is none. */
BOOL PeekMessage(MSG *pmsg);
/** Put a message back at the front of the queue (one level). */
VOID UngetMessage(MSG *pmsg);
/** Call the window procedure of the message. */
DWORD DispatchMessage(MSG *pmsg);
/** Put a message in the queue. Return FALSE when the queue is full. */
BOOL PostMessage(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam);
/** Call the window procedure of pwnd now. */
DWORD SendMessage(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam);
/** Remove the abort key, and the keys before it, from the input. */
VOID FlushAbort(void);
/** Read the keyboard and the mouse into the queue (call it in the idle
 *  loop when fPollKeyboard is set). */
VOID PollKeyboard(void);
/** Send WM_ALARM to pwnd after ctick clock ticks. */
WORD SetAlarm(PWND pwnd, WORD ctick);
/** Stop the alarm. */
WORD KillAlarm(void);
/** Set the TSR protocol (recorded only). */
VOID SetTsrProtocol(WORD wProtocol, BYTE verMajor, BYTE verMinor);

/* ---- Menus. ---- */

/** Attach a menu bar to pwnd and draw it on the top line. NULL removes it. */
VOID InitMenu(PWND pwnd, MENUBAR *pmenubar);
/** Enable or disable the menu bar. Return the old state. */
BOOL FEnableMenuBar(BOOL fEnable);
/** Enable or disable (grey) a menu title. */
VOID EnableMenu(WORD id, BOOL fEnable);
/** Enable or disable a menu item. */
VOID EnableMenuItem(WORD id, BOOL fEnable);
/** Put a check mark on a menu item, or remove it. */
VOID CheckMenuItem(WORD id, BOOL fChecked);
/** Return TRUE if the menu item has a check mark. */
BOOL FMenuItemChecked(WORD id);
/** Return the menu item with the id, or NULL. */
MENUITEM *FindMenuItem(WORD id);
/** Draw the menu bar. */
VOID DrawMenubar(void);
/** Open a menu of the menu bar, as if the user did. */
VOID OpenMenu(WORD id);
/** Set the two keys that activate the menu bar (VK_MENU and VK_F10 at
 *  first). */
VOID SetMenuKeys(VK vkPrim, VK vkSec);

/* ---- Help. The program can supply Help(); the library has a stub. ---- */

#define hemMenu     1
#define hemMenuItem 2
#define hemDialog   3
#define hemMbox     4
#define hemUserMin  16
#define hidMbox     0xff00 /* + the MB_ type */
VOID FAR PASCAL Help(WORD hem, WORD hid, VOID *pv, WORD kk);

/* ---- Miscellaneous. ---- */

/** The time in clock ticks (about 18.2 each second). */
DWORD ClockTicks(void);
/** Sound a beep. */
VOID Beep(void);
/** Sound a click. */
VOID Click(void);
/** Send all cells to the screen again (for WM_REPAINT). */
VOID RepaintScreen(WORD wParam);

/* Called by CW when it is idle in a menu, a dialog or a message box. The
 * program can supply it; the library has a default. */
#define cnxDialog 1
#define cnxMenu   2
#define cnxMBox   3
#define rspSleep    0
#define rspContinue 1
#define rspAbort    2
WORD FAR PASCAL RspAppIdle(WORD cnx, DWORD lParam);

/* MessageBox types and results. */
#define MB_OK          0
#define MB_OKCANCEL    1
#define MB_ABORT       2
#define MB_YESNOCANCEL 3
#define MB_YESNO       4
#define MB_RETRYCANCEL 5
#define MB_RETRY       6
#define MB_TYPE        0x000f
#define MB_BEEP        0x0010
#define MB_CAPTION     0x0020
#define IDOK     1
#define IDCANCEL 2
#define IDABORT  3
#define IDRETRY  4
#define IDIGNORE 5
#define IDYES    6
#define IDNO     7
/** Show a message (szText, then the lines sz1 and sz2) with buttons.
 *  Return the button: IDOK, IDCANCEL, IDYES, IDNO, IDRETRY or IDABORT. */
WORD MessageBox(char *szText, char *sz1, char *sz2, WORD mb);

/* ---- Scroll bars, edit windows and list boxes. ---- */

/** The window procedure of scroll bars. */
LONG FAR PASCAL ScrollBarWndProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam);
/** The window procedure of edit windows. */
LONG FAR PASCAL EditWndProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam);
/** The window procedure of list boxes. */
LONG FAR PASCAL ListBoxWndProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam);
#define WndListBoxProc ListBoxWndProc

/** Set the scroll position. Return the old position. */
short SetScrollPos(PWND pwnd, short pos, BOOL fRedraw);
/** Return the scroll position. */
short GetScrollPos(PWND pwnd);
/** Set the scroll range. */
VOID SetScrollRange(PWND pwnd, short posMin, short posMax, BOOL fRedraw);
/** Copy sz into the buffer of an edit window. */
VOID SetEditText(PWND pwnd, char *sz, BOOL fRedraw);
/** Make an edit window fixed at cch characters (-1: normal). */
VOID SetEditWidth(PWND pwnd, WORD cch);
/** Copy the text of an edit window. Return the number of characters. */
WORD GetEditText(PWND pwnd, char *sz, WORD cchMax);

/* A list box fill procedure (refer to <csdm.h>, tmmCount and tmmText). */
typedef WORD (FAR PASCAL *PWFN)(WORD tmm, char *sz, WORD isz, WORD tmc, WORD wParam, WPARAM bArg);
/** Fill a list box from a fill procedure. */
VOID InitListBox(PWND pwndListBox, PWFN pwfn);
/** Get the selection and its distance from the top line. */
VOID GetListBoxOrientation(PWND pwndListBox, WORD *pisz, WORD *pdisz);
/** Fill a list box again and show the given selection and distance. */
VOID InitListBoxOriented(PWND pwndListBox, PWFN pwfn, WORD *pisz, WORD *pdisz);

/* ---- Work buffers and other procedures the program can supply (the
 * library has defaults that use malloc). ---- */

BYTE *PbAllocWork(WORD cb);
VOID FreeWork(BYTE *pb);
BYTE FAR *LpbAllocWorkFar(WORD cb);
VOID FreeWorkFar(BYTE FAR *lpb);
VOID OutOfMemory(void);
BOOL FAR PASCAL FTrapMouseRbutton(void);
VOID FAR PASCAL UpdateShiftKk(WORD kkNew, WORD kkOld);

/* ---- Files and drives. ---- */

typedef struct {
    char reserved[21];
    BYTE atr;
    WORD wTime;
    WORD wDate;
    DWORD cbSize;
    char szName[13];
} FDE;
typedef FDE *PFDE;

/** Find the first file that matches szName (wildcards * and ?) and the
 *  attributes atr. Return nonzero if found. */
WORD FFindFirst(PFDE pfde, char *szName, WORD atr);
/** Find the next file. Return nonzero if found. */
WORD FFindNext(PFDE pfde);
/** End a search. */
WORD FindClose(void);
/** Return TRUE if the drive (a letter) exists. */
BOOL FValidDrive(char chDrive);

/* ---- Start and end. ---- */

/** Start CW (but not the screen). Return FALSE on failure. */
BOOL FInitCow(void);
/** Give the screen back to DOS for a time (BackToCow to continue). */
VOID LeaveCow(BOOL fClearScreen);
/** Take the screen again after LeaveCow, and repaint. */
VOID BackToCow(void);
/** End CW and the screen. Call it before exit. */
VOID EndCow(BOOL fClearScreen);

/* ---- Overlapping windows. ---- */

/** Make a clipping table for the screen of *pinst (the table is made
 *  automatically when needed; this only checks the memory). */
BOOL FAllocOverlapTable(void *pinst, PFN lpfnAlloc);
/** Free the clipping table. */
VOID FreeOverlapTable(PFN lpfnFree);
/** Make pwndChild the first (lowest) child of pwndParent. */
VOID AddChildHead(PWND pwndParent, PWND pwndChild);
/** Make pwndChild the last (highest) child of pwndParent. */
VOID AddChildTail(PWND pwndParent, PWND pwndChild);
/** Move a window and its children to (ax, ay). */
VOID MoveWindowOverlap(PWND pwnd, AX ax, AY ay);
/** Set the size of a window. */
VOID SizeWindowOverlap(PWND pwnd, BYTE drx, BYTE dry);
/** Remove a window from the screen. */
VOID CloseWindowOverlap(PWND pwnd);
/** Paint the windows again after the Overlap calls. */
VOID RedrawDamagedRegions(void);
/** Make the clipping table again (after MoveWindow and the others). */
VOID RethinkDisplay(void);
/** Bring a window to the top of its siblings. */
VOID WindowToTop(PWND pwnd);
/** Return TRUE if pwnd is the top window of its siblings. */
BOOL FIsTopWindow(PWND pwnd);
/** Return the top sibling of pwnd. */
PWND PwndGetTopWindow(PWND pwnd);
/** Draw a shadow at the right and bottom of a window. */
VOID DrawOverlapShadow(PWND pwnd);
/** Enable or disable the mouse actions on overlapping windows. */
VOID EnableOverlap(BOOL fEnable);
/** Move the outline of a window with the arrow keys. Enter sends WM_MOVE
 *  and returns TRUE; Esc returns FALSE. */
BOOL FMoveOverlapWithKeyboard(PWND pwnd);
/** Change the size of the outline with the arrow keys (WM_SIZE). */
BOOL FSizeOverlapWithKeyboard(PWND pwnd);

#ifdef __cplusplus
}
#endif

#include "cwdrv.h"

#endif
