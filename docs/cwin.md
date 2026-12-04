# Character Windows (cwin)

`libcwin` is a text-mode window system with the programming interface of
Microsoft **Character Windows** (CW). The first name of Character Windows
was **Character Oriented Windows** (COW). Microsoft used it from 1986 to
1992 for its character-mode applications, for example Word 5, Works,
Multiplan 4, QuickC and the DOS Shell. Microsoft did not sell it as a
product.

This library is an independent implementation. We wrote it from the
descriptions of the CW 2.22 interface. It has the names of the CW
functions, structures, messages and constants. It is not Microsoft's
`COW.LIB`:

- The numeric values of the constants (messages, virtual keys, styles,
  ISAs) are our values. Compile CW programs again with these headers.
- Object files and driver files of Microsoft CW do not operate with this
  library.
- Some parts of CW are not available. Refer to
  [What is not available](#what-is-not-available).

The library operates on 16-bit DOS (all memory models that have space for
it) and on Linux, macOS and other POSIX terminals.

## Headers

| Header | Contents |
| --- | --- |
| `<cwin.h>` | Includes all the headers below. Use this header. |
| `<cwindows.h>` | Windows, drawing, colors, messages, menus, scroll bars, edit windows, list boxes, `MessageBox`, overlapping windows, start and end |
| `<csdm.h>` | The Standard Dialog Manager (SDM 2.0): dialog templates, CABs and the item calls |
| `<cwdrv.h>` | The screen modes, the keyboard calls and the driver calls |

Link with `-lcwin`:

```sh
clang --config=dos.cfg -mcmodel=medium -Os app.c -lcwin -o app.exe
cc -I$PREFIX/include app.c -L$PREFIX/lib -lcwin -o app
```

## A small program

```c
#include <cwin.h>

#define midFile 100
#define midExit 101

static MENUITEM rgmiFile[] = { menuitemX(midExit, "Exit", 1, 0) };
static MENU rgmenu[] = { menuStatic(midFile, 2, "File", rgmiFile, 0) };
static MPVKEYID rgkey[] = { { 0, 0 } };
static MENUBAR menubar = { 1, rgmenu, rgkey };
static BOOL fQuit;

static LONG FAR PASCAL MainProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_PAINT:
        FillWindow(pwnd, isaBackground);
        TextOut(pwnd, 2, 1, "Hello, world", -1, isaBackground);
        return 0;
    case WM_COMMAND:
        if (wParam == midExit)
            fQuit = TRUE;
        return 0;
    }
    return 0;
}

static WND wndMain = wndGeneric(1, WS_TILED, TRUE, 0, 1, 80, 24, MainProc,
                                NULL, NULL, NULL) { 0 } endWndGeneric;

int main(void)
{
    INST inst;
    if (!FInitCow() || !FQueryInst(&inst, 0) || !FInitScreen(&inst))
        return 1;
    AddChild(NULL, &wndMain);
    InitMenu(&wndMain, &menubar);
    DrawWindow(NULL);
    while (!fQuit) {
        MSG msg;
        if (PeekMessage(&msg))
            DispatchMessage(&msg);
    }
    EndCow(TRUE);
    return 0;
}
```

`examples/cwdemo.c` is a larger example. It has a viewer window with a
scroll bar, SDM dialogs, a status line with menu help and overlapping
windows.

## Start and end

1. Call `FInitCow`. It sets the default colors.
2. Call `FQueryInst(&inst, imode)` to get a screen mode.
3. Call `FInitScreen(&inst)` to start the screen. `axMac` and `ayMac`
   then have the size of the screen.
4. At the end, call `EndCow(fClearScreen)`.

The screen modes are:

| `imode` | DOS | POSIX terminal |
| --- | --- | --- |
| 0 | The text mode at start (80 or more columns, 25 or more rows) | The terminal size |
| 1 | 80 by 25 color text | Not available |
| 2 | 80 by 43 (EGA) or 80 by 50 (VGA) color text | Not available |

`FQueryInst` returns `FALSE` for a mode that is not available. On a
monochrome adapter, the library uses monochrome colors.

`LeaveCow` gives the screen back to DOS (for example, to run a command).
`BackToCow` takes the screen again and shows the windows.

## Windows

A window is a `WND` structure. A program usually declares its windows as
static data with the `wnd...` macros:

| Macro | Window |
| --- | --- |
| `wndGeneric(id, style, fEnable, ax, ay, dax, day, pfnWndProc, pwndParent, pwndSibling, pwndChild) { extra words } endWndGeneric` | A window with a window procedure |
| `wndScrollBar(id, fVert, fEnable, ax, ay, dax, day, pwndParent, pwndSibling, ctickRep)` | A scroll bar |
| `wndEdit(id, fBorder, fEnable, ax, ay, dax, day, pwndParent, pwndSibling, rgch, cch, chFill, isa, isaSel)` | An edit window with a buffer of the program |
| `wndListBox(id, fBorder, fSorted, fEnable, ax, ay, dax, day, pfnWndProc, pwndParent, pwndSibling, pwndChild, isaBox, isaHilite, ctickRep)` | A list box |

The macros use C99 compound literals for the data of the controls. Use
them in C, not in C++.

`AddChild(pwndParent, pwnd)` puts a window in the window tree, at the end
of the children of `pwndParent`. A `NULL` parent makes a root window.
`RemoveChild` takes a window out of the tree. The last child is on top
of the other children. Do not change `pwndParent`, `pwndChild` and
`pwndSibling` yourself; read them with `PwndParent`, `PwndChild` and
`PwndSibling`.

All positions are in character cells. An `AX` and an `AY` are screen
coordinates. An `RX` and an `RY` are relative to the client area of a
window. `AxOfRx`, `AyOfRy`, `RxOfAx` and `RyOfAy` change one to the
other.

Styles:

| Style | Effect |
| --- | --- |
| `WS_TILED` | A root window |
| `WS_CHILD` | A child window |
| `WS_BORDER` | A border of one cell. The client area is inside the border. |
| `WS_VSCROLL`, `WS_HSCROLL` | Without a border: one column at the right (one row at the bottom) is not in the client area. Put a scroll bar there. |
| `WS_CLIPOUT` | Output to the window does not go into the cells of the windows above it |
| `WS_OVERLAP` | A moveable overlapping window (refer to [Overlapping windows](#overlapping-windows)) |

`DrawWindow(pwnd)` sends `WM_PAINT` to a window and to all its children.
`DrawWindow(NULL)` paints all root windows and the menu bar. The library
does not send `WM_PAINT` at other times.

`GetWindowWord` and `SetWindowWord` read and write the extra words of a
window (`rgwExtra`). The default number of extra words is 1. To change it,
define `cwExtraWnd` before you include `<cwin.h>`.

## Drawing and colors

Each draw call has a `DI`: an ISA (index to a screen attribute) and a
draw mode. An ISA from 0 to 23 is a system ISA, for example
`isaBackground`, `isaMenu` or `isaDialogBox`. The program uses the ISAs
from `isaUserMin` (24) to `isaUserMax - 1` (63).

- `SetIsaColor(isa, coFore, coBack)` sets the colors of an ISA. A color
  is 0 to 15, as on the PC (8 to 15 are bright).
- `SetSysColor` sets the colors from 3-bit colors and two bright flags.
- `GetIsaColor` reads the colors.

Draw modes (`DiMake(dm, isa)`):

| Mode | Character | Attribute |
| --- | --- | --- |
| `dmNormal` | new | the ISA |
| `dmText` | new | not changed |
| `dmAttrOnly` (`dmForeBack`) | not changed | the ISA |
| `dmFore`, `dmBack` | not changed | the foreground (background) of the ISA |
| `dmTextFore`, `dmTextBack` | new | the foreground (background) of the ISA |
| `dmMapB`, `dmTextMapB` | not changed, new | `rgca[old background]` |
| `dmMapF`, `dmTextMapF` | not changed, new | `rgca[old foreground]` |

`SetRgca(isa, rgca)` gives the 16 attributes of the map modes.

The draw calls are `TextOut`, `CharOut`, `CharOutBorder`, `FillRrc`,
`FillWindow`, `DrawBox`, `DrawBorder`, `DrawBorder2`, `BltRrc`, `SaveRrc`
and `RestoreRrc`. The output stays in the client area. A `NULL` window
draws in screen coordinates. `DrawBorder2` puts the title at the left of
the top line. The rectangle calls (`SetRect`, `IntersectRect`,
`UnionRect` and the others) operate on `RRC` and `ARC`.

The box characters are in `boxSingle`, `boxDouble` and the other `BOX`
globals. `inch` has the arrows, the bullet and the other special
characters. All characters are in code page 437. On a POSIX terminal,
the library sends them as UTF-8.

The library draws in a buffer. `PeekMessage` sends the cells that changed
to the screen when no message is waiting.

## Messages

`PeekMessage(&msg)` gets the next message, or returns `FALSE` when no
message is waiting. It does not wait. When it returns `FALSE`, it shows
the changes on the screen and waits for a short time. `DispatchMessage`
calls the window procedure. `SendMessage` calls the window procedure
immediately. `PostMessage` puts a message in the queue. `UngetMessage`
puts one message back.

A window procedure is:

```c
LONG FAR PASCAL WndProc(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam);
```

### Keys

Keys go to the window that has the focus (`SetFocus`). If no window has
the focus, keys go to the first root window.

`WM_CHAR` has the character (less than 256) in `wParam`. For a key that
has no character, `wParam` has the virtual key, for example `VK_HOME`. All
`VK_` values are 256 or more. These keys give a virtual key, not a
control character: Esc, Enter, Tab, Backspace, and Ctrl or Alt with a
letter. `HIWORD(lParam)` has the `KK_` shift states and, in `KK_VK`, the
virtual key before translation.

The built-in keyboard driver sends only `WM_CHAR`. `SynthesizeShiftKeys`
sends `WM_KEYDOWN` and `WM_KEYUP` for the shift keys.
`InsertKeyboardMessage` puts a key in the input, as if the user typed it.
When its `HIWORD(lParam)` has no virtual key, the library adds the
virtual key of the character.

`abAbort` is set when the user pushes Esc (`abAbortESC`) or Ctrl+Break
(`abAbortBRK`). Call `PollKeyboard` during long operations to update
`abAbort` and `fMessage`. `FlushAbort` removes the Esc key and the keys
before it.

### The mouse

Mouse messages go to the window under the mouse, or to the window that
has the capture (`SetCapture`). The window and its parents must be
enabled. In `lParam`, `LOBYTE(LOWORD)` is the `rx`, `HIBYTE(LOWORD)` is
the `ry`, and `HIWORD` has the `ax` and the `ay`. `wParam` has the `MK_`
flags. `MK_NONCLIENT_X` and `MK_NONCLIENT_Y` tell that the mouse is
outside the client area. A second click in the double-click time
(`SetDoubleClickTime`) sends `WM_LBUTTONDBLCLK` in place of
`WM_LBUTTONDOWN`.

### Message parameters in each memory model

In the tiny, small and medium models, a data pointer has 16 bits.
`WPARAM` is a `WORD` and `LPARAM` is a `DWORD`, as in CW 2.22. A pointer
in a message is in `LOWORD(lParam)` or `HIWORD(lParam)`.

In the compact, large and huge models, and on 32-bit and 64-bit systems,
a pointer does not fit in 16 bits. Then `WPARAM` is an `unsigned long`
and `LPARAM` has 64 bits. `LOWORD` and `HIWORD` have the same values as
before, and the other bits of the pointer are in bits 32 to 63. Use these
macros for pointers in messages:

| Macro | Use |
| --- | --- |
| `LParamOfPvW(pv, w)` | Make an `lParam` with the pointer in the `LOWORD` part and `w` in `HIWORD` |
| `PvOfLParam(lParam)` | Get the pointer of the `LOWORD` part (`WM_COMMAND`, `WM_INITMENUPOPUP`, `WM_MENUSELECT`, `WM_CUT`, `WM_COPY`, `WM_PASTE`) |
| `LParamOfScroll(pos, pwnd)`, `PwndOfScrollLParam(lParam)`, `PosOfScrollLParam(lParam)` | The position and the scroll bar of `WM_VSCROLL` and `WM_HSCROLL` |
| `WParamOfPv(pv)`, `PvOfWParam(wParam)` | A pointer in `wParam` (`LB_ADDSTRING`, `LB_GETTEXT` and the other list box messages) |

### The alarm

`SetAlarm(pwnd, ctick)` sends `WM_ALARM` to `pwnd` after `ctick` clock
ticks (about 18.2 ticks each second). `KillAlarm` stops it. There is one
alarm.

## Focus and the cursor

`SetFocus` sends `WM_KILLFOCUS` to the old window and posts `WM_SETFOCUS`
to the new window. `EnableCursor(pwnd, TRUE)` shows the cursor of a
window, and `MoveCursor` moves it. The cursor shows only for the window
that has the focus.

## Menus

A menu bar is a `MENUBAR`: an array of `MENU` and an array of
accelerators (`MPVKEYID`) that ends with `{ 0, 0 }`. Use the macros:

- `menuStatic(id, rx, "Title", rgmenuitem, wParamUser)`: a menu with its
  title at column `rx` of the top line.
- `menuitem(id, "Text", w)`: an item.
- `menuitemD(id, "Text", w)`: a disabled item.
- `menuitemX(id, "Text", ich, w)`: an item with its mnemonic at character
  `ich` (`menuitem` uses character 0).
- `menuitemSep()`: a separator line.

A tab in the item text puts the rest of the text at the right (for
example, `"Open...\tF3"`).

`InitMenu(pwnd, &menubar)` attaches the menu bar to `pwnd` and draws it
on the top line of the screen. The menu messages go to `pwnd`.

The keys:

- The menu keys open the menu bar. The defaults are `VK_MENU` (push and
  release Alt) and `VK_F11`, as in CW. Use `SetMenuKeys` to change them,
  for example `SetMenuKeys(VK_MENU, VK_F10)`.
- Alt and the mnemonic of a title open that menu.
- In the menus: the arrows, Home, End, the mnemonic letters, Enter, Esc,
  and F1 (calls `Help`).
- An accelerator is `VkeyOfVkKk(vk, kk)` with `KK_SHIFT`, `KK_CONTROL`
  and `KK_ALT`.

The messages to the menu window:

| Message | When |
| --- | --- |
| `WM_INITMENUPOPUP` | Before a menu opens. `wParam` is the menu id. `HIWORD(lParam)` is 1 for an accelerator. |
| `WM_MENUSELECT` | The user moves to an item (`HIWORD(lParam)` 0) or a title (2). `lParam` 0 clears the help: `wParam` is `enClear` or `enCommand`. |
| `WM_COMMAND` | The user chooses an item (`HIWORD(lParam)` 0), uses an accelerator (1), or closes a menu with no choice (2, `wParam` is the menu id) |
| `WM_DISABLEDCOMMAND` | The user chooses a disabled item |
| `WM_MENUINACTIVE` | The menu bar is not active again |

`EnableMenu`, `EnableMenuItem`, `CheckMenuItem`, `FMenuItemChecked`,
`FindMenuItem`, `OpenMenu`, `FEnableMenuBar` and `DrawMenubar` change
and show the menus.

## Scroll bars, edit windows and list boxes

A **scroll bar** (`ScrollBarWndProc`) sends `WM_VSCROLL` or `WM_HSCROLL`
to its parent with an `SB_` code. A click on an arrow or on the bar
repeats while the button is down. A drag of the thumb sends
`SB_THUMBTRACK`, then `SB_THUMBPOSITION` and `SB_ENDSCROLL`.
`SetScrollRange`, `SetScrollPos` and `GetScrollPos` set and get the
position.

An **edit window** (`EditWndProc`) has one line of text in a buffer.
`SetEditText`, `GetEditText` and `SetEditWidth` set and get the text.
The keys are the arrows, Home, End, Backspace, Del and Shift with the
arrows (to select). The edit window sends the keys that it does not use
to its parent. When it loses the focus after a change, it sends
`EN_CHANGE` to its parent. It also takes `EM_SETSEL`, `WM_CUT`,
`WM_COPY`, `WM_PASTE` and `WM_INSERT`. For `WM_CUT`, `WM_COPY` and
`WM_PASTE`, give the string with `LParamOfPvW(sz, 0)`.

A **list box** (`ListBoxWndProc`) has a list of strings, each with an
ISA. It takes the `LB_` messages. It sends `WM_LISTBOX_COMMAND` to its
parent: `wParam` is the list box id, `HIWORD(lParam)` is `LBN_SELCHANGE`,
`LBN_DBLCLK` or `LBN_SELECT_DONE`, and `LOWORD(lParam)` is the `lbr`
cause. A scroll bar child of the list box shows the position.
`InitListBox` fills a list box from a fill procedure.

## Dialogs (SDM)

A dialog is a `DLG` template with an array of `TM` items. The values go
in and out through a CAB (command argument block). `TmcDoDlg(&dlg, hcab)`
runs the dialog and returns the item code (`TMC`) that ended it.

```c
typedef struct {
    CABH cabh;
    char **hszName;   /* string handles first */
    WORD fBackup;     /* then the other values */
} CABSAVE;
typedef CABSAVE **HCABSAVE;

static TM rgtmSave[] = {
    tmStaticText(tmcNull, 1, 0, 10, "File &name:"),
    tmEdit(tmcName, 12, 0, 24, Iag(HCABSAVE, hszName)),
    tmCheckBox(tmcBackup, 1, 2, 20, "Make &backup", Iag(HCABSAVE, fBackup)),
    tmOkButton(6, 4),
    tmCancelButton(22, 4),
    tmEnd,
};
static DLG dlgSave = dlgMake(40, 7, "Save As", 0, NULL, rgtmSave);

HCABSAVE hcab = (HCABSAVE)HcabAlloc(cabiOf(CABSAVE, 1));
SzToCab((HCAB)hcab, "NEW.TXT", Iag(HCABSAVE, hszName));
if (TmcDoDlg(&dlgSave, (HCAB)hcab) == tmcOK) {
    /* use (*hcab)->fBackup and the name */
}
FreeCab((HCAB)hcab);
```

In CW 2.22 a dialog editor made the templates. In this library the
templates are C data. The layout of `TM` and `DLG` is our layout. The
positions of the items are relative to the inside of the dialog border.
The dialog shows at the center of the screen.

Items:

| Macro | Item | Value in the CAB |
| --- | --- | --- |
| `tmStaticText`, `tmStaticTextF` | Text, with a `&` mnemonic for the next item | none |
| `tmFormattedText` | Text from a format procedure | the value that the procedure formats |
| `tmTrackingText` | The selection of a list box | none |
| `tmGroupBox` | A box with a title | none |
| `tmPushButton`, `tmOkButton`, `tmCancelButton` | A button (`< OK >`) | none |
| `tmCheckBox`, `tmToggleBox` | `[X]` | a `WORD`: 0, 1 or `wNinchCheck` |
| `tmRadioGroup`, then `tmRadioButton` items | `(•)` buttons | a `WORD`: the index of the button |
| `tmToggleGroup`, then `tmToggleButton` items | The same as radio buttons | a `WORD` |
| `tmEdit` | An edit item | a string handle |
| `tmParsedEdit` | An edit item with a parse procedure | the value that the procedure parses |
| `tmListBox` | A list box with a fill procedure | a `WORD` index, or a string handle with `ftmListString` |
| `tmComboListBox` | A list box that puts its selection in an edit item | none |
| `tmCond(wSab)` | The next items exist only if `sab & wSab` is not 0 | |
| `tmItemProc(pfn, wParam)` | An item procedure for the item before it | |

The CAB:

- A CAB starts with a `CABH`. A `WORD` of sub-dialog flags (`sab`) comes
  next when the `cabi` has `fSab` (`cabiOfSab`). Then come the string
  handles, then the other values.
- `cabiOf(T, cagHandle)` gives the `cabi` of a CAB type. A CAB has at
  most 1023 bytes and 31 handles.
- `Iag(HT, field)` gives the argument index (the offset) of a field.
- `HcabAlloc`, `FreeCab`, `InitCab`, `ReinitCab`, `SzToCab`, `SzFromCab`
  and the other CAB calls manage the CAB. The handles come from
  `HeapAlloc`.

The values go into the CAB when the dialog ends with an item that is not
`tmcCancel`. If a parse procedure returns `FALSE`, the dialog does not
end and the focus goes to that item.

The dialog procedure (`PFN_DLG`) gets `dlmInit`, `dlmClick`, `dlmChange`,
`dlmTerm`, `dlmKey`, `dlmDblClk`, `dlmClientMouse`, `dlmIdle`,
`dlmSetFocus` and `dlmKillFocus`. If it returns `FALSE` for `dlmClick` or
`dlmTerm`, the library does not do the action. `FGlobalDialogProc` gets
each message first.

The keys of a dialog: Tab and Shift+Tab move between the items. The
arrows move in a radio group. Enter pushes the default button (or the
button that has the focus). Esc ends the dialog with `tmcCancel`. Alt and
a mnemonic letter choose an item. Without Alt, a mnemonic letter also
operates when the focus is not on an edit item or a list box. F1 calls
`Help`.

While a dialog runs, the item calls (`SetTmcVal`, `GetTmcVal`,
`SetTmcText`, `EnableTmc`, `SetFocusTmc`, `RedisplayListBox` and the
others) change the items of that dialog. `EndDlgTmc` ends it.

`MessageBox(szText, sz1, sz2, mb)` shows up to three lines and the
buttons of the `MB_` type. With `MB_CAPTION`, `szText` is the title. It
returns `IDOK`, `IDCANCEL`, `IDYES`, `IDNO`, `IDRETRY` or `IDABORT`.

## Overlapping windows

Give the windows `WS_OVERLAP` and `WS_CLIPOUT`, and call
`EnableOverlap(TRUE)`. Then:

- A click in a window that is not on top sends `WM_ACTIVATE` (`FALSE`)
  to the top window and `WM_ACTIVATE` (`TRUE`) to the window. When the
  two windows return `TRUE`, the window comes to the top.
- A window with `WS_BORDER` has a close button `[■]` at the left of the
  top border and a zoom button at the right. `DrawBorder` draws them.
  They send `WM_CLOSE` and `WM_ZOOM`.
- A drag of the top border moves an outline. When the user releases the
  button, the window gets `WM_MOVE`. A drag of the bottom right corner
  sizes the outline and sends `WM_SIZE`. The new position is in `lParam`:
  `ax` in `HIBYTE(HIWORD)`, `ay` in `LOBYTE(HIWORD)`, the width in
  `HIBYTE(LOWORD)` and the height in `LOBYTE(LOWORD)`.
- The window procedure moves or sizes the window with
  `MoveWindowOverlap` or `SizeWindowOverlap`, then calls
  `RedrawDamagedRegions`.

`FMoveOverlapWithKeyboard` and `FSizeOverlapWithKeyboard` do the same
with the arrow keys. Enter accepts the outline and Esc cancels it.
`WindowToTop`, `CloseWindowOverlap`, `FIsTopWindow`, `PwndGetTopWindow`
and `DrawOverlapShadow` complete the set.

## Procedures that the program can supply

CW calls these procedures. The library has a default for each one, in
its own object file. When the program defines one, the linker uses the
procedure of the program.

| Procedure | Default |
| --- | --- |
| `Help(hem, hid, pv, kk)` | Sounds a beep |
| `RspAppIdle(cnx, lParam)` | Returns `rspSleep` |
| `PbAllocWork`, `FreeWork` | `malloc` and `free` |
| `LpbAllocWorkFar`, `FreeWorkFar` | `malloc` and `free` |
| `OutOfMemory` | Sounds a beep |
| `FTrapMouseRbutton` | Returns `FALSE` |
| `UpdateShiftKk(kkNew, kkOld)` | Does nothing |
| `LpwAllocDriverMem`, `FreeDriverMem` | `malloc` and `free` |
| `HeapAlloc`, `HeapFree`, `HeapLock`, `HeapUnlock` | A handle that points to `malloc` memory |
| `Alert(sz)` | A message box with an OK button |
| `FGlobalDialogProc` | Returns `TRUE` |

## Drivers, files and other calls

- The screen, keyboard and mouse drivers are part of the library. On DOS
  they use the BIOS, video memory and INT 33h. On POSIX they use the
  terminal. `RerrLoadCwDrv` returns `rerrBadFile`, and the built-in
  drivers stay. `RerrLoadDrv` loads no services.
- `FFindFirst`, `FFindNext` and `FindClose` find files. The patterns use
  `*` and `?`. On POSIX, `*.*` finds all names, case is not important,
  and names longer than 12 characters are not found.
- `FValidDrive` returns `TRUE` for a DOS drive that exists. On POSIX it
  returns `FALSE`.
- `ClockTicks`, `Beep` and `Click` use the BIOS clock and the speaker.
- `FEnableMouse`, `SetMouseCursor` (the text masks), `SwapMouseButton`,
  `SetDoubleClickTime`, `SetMouseDoubleSpeed` and the mouse state calls
  control the mouse.
- `FSaveVids`, `SaveVidData`, `RestoreVidData` and the other `VIDS` calls
  save the cells of the screen.

## What is not available

- Graphics modes, the graphics drawing calls and fonts (`cwgraph`). The
  palette calls do nothing and `FQueryInft` returns `FALSE`.
- Kanji (double-byte characters) and the Japanese keyboard.
- OS/2, Windows (`CWOW`) and TSR support. `SetTsrProtocol` only records
  its argument.
- Modeless dialogs. `HdlgStartModeless` returns `NULL`.
- Multi-column list boxes. `SetTmcListWidth` does nothing.
- Swapped code and the other memory managers of CW.
- Loadable screen and keyboard drivers.

## Size and memory models

The library is about 40K of code. It is built with `-Oz`. It fits with a
small program in the small model. The far-code models (medium, large and
huge) have room for larger programs. Tiny and compact are too small.

## Tests

`tests/cwin.c` checks windows, drawing, colors, messages, the focus, the
controls, the menus (with inserted keys), accelerators, the alarm, SDM
dialogs and CABs, `MessageBox` and overlapping windows. It reads the
screen back. `tests/run-tests.sh` runs it in emu2 in each memory model,
and `tests/run-posix-tests.sh` runs it on a POSIX terminal.
