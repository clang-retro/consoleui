/* Messages and input of Character Windows: the message queue, the input
 * queue, key translation, mouse routing, the alarm and the keyboard hooks.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <string.h>

BOOL fMessage;
WORD abAbort;
BOOL fPollKeyboard = TRUE;
BYTE fKeyIsUp = TRUE, fKeyWasUp = TRUE;

VK cw_vkMenu1 = VK_MENU, cw_vkMenu2 = VK_F11;
void (*cw_pfnIdle)(void);

#define CMSGQ 32
#define CINQ  32

static MSG rgmsgQ[CMSGQ]; /* posted messages */
static int imsgFirst, cmsgQ;
static CWIN rginQ[CINQ];  /* keyboard and mouse input */
static int iinFirst, cinQ;
static MSG msgUnget;
static BYTE fUnget;

static PWND pwndAlarm;
static DWORD tickAlarm;
static PWND pwndRepeat;
static WORD ctickRepeat;
static DWORD tickRepeat;
static LPARAM lParamRepeat;
static BYTE btnState;     /* the mouse buttons that are down */
static BYTE shiftLast;
static BYTE fKbdOff;
BYTE cw_fNoExtended; /* recorded only */
static VOID (FAR PASCAL *pfnKeyHook)(WORD, WPARAM, LPARAM);
static VOID (FAR PASCAL *pfnPollHook)(void);
WORD cw_wTsrProtocol; /* recorded only */

/* ---- Key translation. ---- */

/* Return the virtual key of a BIOS key (scan code << 8 | character). */
static WORD
vkOfKey(WORD key)
{
    int ch = key & 0xff, sc = key >> 8;
    if (ch >= 'a' && ch <= 'z')
        return (WORD)(VK_A + ch - 'a');
    if (ch >= 'A' && ch <= 'Z')
        return (WORD)(VK_A + ch - 'A');
    if (ch >= '0' && ch <= '9' && !(sc >= 0x47 && sc <= 0x53))
        return (WORD)(VK_0 + ch - '0');
    if (sc >= 0x3b && sc <= 0x44)
        return (WORD)(VK_F1 + sc - 0x3b);
    if (sc >= 0x54 && sc <= 0x5d)
        return (WORD)(VK_F1 + sc - 0x54); /* shift */
    if (sc >= 0x5e && sc <= 0x67)
        return (WORD)(VK_F1 + sc - 0x5e); /* ctrl */
    if (sc >= 0x68 && sc <= 0x71)
        return (WORD)(VK_F1 + sc - 0x68); /* alt */
    if (sc >= 0x78 && sc <= 0x80)
        return (WORD)(VK_0 + 1 + sc - 0x78); /* alt digits */
    static const char letters[] = "QWERTYUIOP\0\0\0\0ASDFGHJKL\0\0\0\0\0ZXCVBNM";
    if (sc >= 0x10 && sc <= 0x32 && letters[sc - 0x10])
        return (WORD)(VK_A + letters[sc - 0x10] - 'A');
    switch (sc) {
    case 0x01: return VK_ESCAPE;
    case 0x0e: return VK_BACK;
    case 0x0f: case 0x94: case 0xa5: return VK_TAB;
    case 0x1c: case 0xa6: case 0xe0: return VK_RETURN;
    case 0x39: return VK_SPACE;
    case 0x81: return VK_0;
    case 0x47: case 0x77: case 0x97: return VK_HOME;
    case 0x48: case 0x8d: case 0x98: return VK_UP;
    case 0x49: case 0x84: case 0x99: return VK_PRIOR;
    case 0x4a: case 0x8e: return VK_SUBTRACT;
    case 0x4b: case 0x73: case 0x9b: return VK_LEFT;
    case 0x4c: case 0x8f: return VK_CLEAR;
    case 0x4d: case 0x74: case 0x9d: return VK_RIGHT;
    case 0x4e: case 0x90: return VK_ADD;
    case 0x37: case 0x96: return VK_MULTIPLY;
    case 0x4f: case 0x75: case 0x9f: return VK_END;
    case 0x50: case 0x91: case 0xa0: return VK_DOWN;
    case 0x51: case 0x76: case 0xa1: return VK_NEXT;
    case 0x52: case 0x92: case 0xa2: return VK_INSERT;
    case 0x53: case 0x93: case 0xa3: return VK_DELETE;
    case 0x85: case 0x87: case 0x89: case 0x8b: return VK_F11;
    case 0x86: case 0x88: case 0x8a: case 0x8c: return VK_F12;
    }
    return 0;
}

/* Return the KK shift bits of the BIOS shift flags. */
static WORD
kkOfShift(BYTE shift)
{
    WORD kk = 0;
    if (shift & 3)
        kk |= KK_SHIFT;
    if (shift & 4)
        kk |= KK_CONTROL;
    if (shift & 8)
        kk |= KK_ALT;
    if (shift & 0x10)
        kk |= KK_SCRLOCK;
    if (shift & 0x20)
        kk |= KK_NUMLOCK;
    if (shift & 0x40)
        kk |= KK_CAPLOCK;
    return kk;
}

/* Translate a BIOS key: *pw gets the character (less than 256) or, when
 * there is none, the virtual key; *pkk gets the KK states and the
 * virtual key. */
void
cw_keytrans(WORD key, BYTE shift, WPARAM *pw, WORD *pkk)
{
    int ch = key & 0xff, sc = key >> 8;
    WORD vk = vkOfKey(key);
    WORD kk = (WORD)((vk & KK_VK) | kkOfShift(shift));
    if (ch == 0 && ((sc >= 0x47 && sc <= 0x53) || sc >= 0x85))
        kk |= KK_EXTENDED;
    if (ch >= 0x20 && ch != 0x7f && !(shift & 8))
        *pw = (WPARAM)ch;
    else
        *pw = vk ? vk : (WPARAM)ch;
    *pkk = kk;
}

/* Return the virtual key of a WM_CHAR wParam. */
static WORD
vkOfWParam(WPARAM w)
{
    if (w >= VK_MIN)
        return (WORD)(w & KK_VK);
    if (w >= 'a' && w <= 'z')
        return (WORD)(VK_A + w - 'a');
    if (w >= 'A' && w <= 'Z')
        return (WORD)(VK_A + w - 'A');
    if (w >= '0' && w <= '9')
        return (WORD)(VK_0 + w - '0');
    if (w == ' ')
        return VK_SPACE;
    return 0;
}

/* ---- The input queue. ---- */

/* Put an input record at the end of the input queue. */
static void
pushInput(const CWIN *pin)
{
    if (cinQ == CINQ)
        return;
    rginQ[(iinFirst + cinQ++) % CINQ] = *pin;
    fMessage = TRUE;
}

/* Put a key message in the input queue (no hook). */
static void
pushKey(WORD message, WPARAM wParam, WORD kk)
{
    CWIN in;
    memset(&in, 0, sizeof in);
    in.message = message;
    in.wParam = wParam;
    in.kk = kk;
    pushInput(&in);
}

/* Put a key in the input queue, or give it to the keyboard hook. */
static void
keyIn(WORD message, WPARAM wParam, WORD kk)
{
    if (pfnKeyHook)
        pfnKeyHook(message, wParam, (LPARAM)MAKELONG(1, kk));
    else
        pushKey(message, wParam, kk);
}

/* Put a key message in the keyboard input. When HIWORD(lParam) has no
 * virtual key, the virtual key of wParam is added. */
VOID
InsertKeyboardMessage(WORD message, WPARAM wParam, LPARAM lParam)
{
    WORD kk = HIWORD(lParam);
    if (!(kk & KK_VK))
        kk |= vkOfWParam(wParam);
    pushKey(message, wParam, kk);
}

/* Send each key to pfn instead of the queue (fEnable FALSE: stop). */
VOID
HookKeyboardMessage(BOOL fEnable, VOID (FAR PASCAL *pfn)(WORD, WPARAM, LPARAM))
{
    pfnKeyHook = fEnable ? pfn : NULL;
}

/* Call pfn instead of the keyboard driver (fEnable FALSE: stop). */
VOID
HookKeyboardPoll(BOOL fEnable, VOID (FAR PASCAL *pfn)(void))
{
    pfnPollHook = fEnable ? pfn : NULL;
}

/* Enable or disable keyboard input. */
VOID
EnableKeyboard(BOOL fEnable)
{
    fKbdOff = (BYTE)!fEnable;
}

/* Do not use the extended keyboard calls (recorded; the driver uses the
 * calls that the BIOS has). */
VOID
DisableExtendedKeyboard(void)
{
    cw_fNoExtended = 1;
}

/* Post WM_KEYDOWN and WM_KEYUP for the shift keys that changed. */
VOID
SynthesizeShiftKeys(WORD kkNew, WORD kkOld)
{
    static const WORD rgkk[3] = { KK_SHIFT, KK_CONTROL, KK_ALT };
    static const WORD rgvk[3] = { VK_SHIFT, VK_CONTROL, VK_MENU };
    for (int i = 0; i < 3; i++)
        if ((kkNew ^ kkOld) & rgkk[i])
            pushKey((kkNew & rgkk[i]) ? WM_KEYDOWN : WM_KEYUP, rgvk[i],
                    (WORD)((kkNew & ~KK_VK) | (rgvk[i] & KK_VK)));
}

/* Set the lock states. Return TRUE. */
BOOL
SetShiftKk(WORD kkNew)
{
    cw_setlocks((BYTE)(((kkNew & KK_SCRLOCK) ? 0x10 : 0) | ((kkNew & KK_NUMLOCK) ? 0x20 : 0) |
                       ((kkNew & KK_CAPLOCK) ? 0x40 : 0)));
    return TRUE;
}

/* Read the keyboard and the mouse into the input queue. */
void
cw_pollhw(void)
{
    if (!cw_inited)
        return;
    BYTE sh = cw_shiftflags();
    if (sh != shiftLast) {
        WORD kkOld = kkOfShift(shiftLast);
        shiftLast = sh;
        UpdateShiftKk(kkOfShift(sh), kkOld);
    }
    if (pfnPollHook) {
        pfnPollHook();
        return;
    }
    struct cwev e;
    while (cinQ < CINQ && cw_poll(&e)) {
        if (e.type == EV_KEY) {
            if (fKbdOff)
                continue;
            if (e.key == 0) { /* Ctrl+Break */
                abAbort = abAbortBRK;
                continue;
            }
            WPARAM w;
            WORD kk;
            cw_keytrans(e.key, e.shift, &w, &kk);
            if (w == VK_ESCAPE)
                abAbort = abAbortESC;
            keyIn(WM_CHAR, w, kk);
        } else if (e.type == EV_ALTTAP) {
            if (!fKbdOff)
                keyIn(WM_CHAR, VK_MENU, (WORD)(VK_MENU & KK_VK));
        } else {
            CWIN in;
            memset(&in, 0, sizeof in);
            in.ev = e;
            if (e.type == EV_MOVE && cinQ > 0) {
                CWIN *plast = &rginQ[(iinFirst + cinQ - 1) % CINQ];
                if (plast->message == 0 && plast->ev.type == EV_MOVE) {
                    *plast = in;
                    continue;
                }
            }
            pushInput(&in);
        }
    }
}

/* Take the next input record. Return 0 when there is none. */
int
cw_getinput(CWIN *pin)
{
    cw_pollhw();
    if (cinQ == 0)
        return 0;
    *pin = rginQ[iinFirst];
    iinFirst = (iinFirst + 1) % CINQ;
    cinQ--;
    if (pin->message == 0) {
        if (pin->ev.type == EV_DOWN || pin->ev.type == EV_MOVE)
            btnState = pin->ev.buttons;
        else if (pin->ev.type == EV_UP)
            btnState = 0;
    }
    return 1;
}

/* Read the keyboard into the queue and set fMessage and abAbort. */
VOID
PollKeyboard(void)
{
    cw_pollhw();
    fMessage = cinQ != 0 || cmsgQ != 0 || fUnget;
}

/* Remove the abort key and the keys before it from the input queue. */
VOID
FlushAbort(void)
{
    cw_pollhw();
    int iLast = -1;
    for (int i = 0; i < cinQ; i++) {
        CWIN *p = &rginQ[(iinFirst + i) % CINQ];
        if (p->message == WM_CHAR && p->wParam == VK_ESCAPE)
            iLast = i;
    }
    if (iLast >= 0) {
        iinFirst = (iinFirst + iLast + 1) % CINQ;
        cinQ -= iLast + 1;
    }
    abAbort = abAbortNone;
}

/* ---- Messages. ---- */

/* Put a message at the end of the message queue. Return FALSE when the
 * queue is full. */
BOOL
PostMessage(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam)
{
    if (cmsgQ == CMSGQ)
        return FALSE;
    MSG *p = &rgmsgQ[(imsgFirst + cmsgQ++) % CMSGQ];
    p->pwnd = pwnd;
    p->message = message;
    p->wParam = wParam;
    p->lParam = lParam;
    p->time = ClockTicks();
    fMessage = TRUE;
    return TRUE;
}

/* Call the window procedure of pwnd now. */
DWORD
SendMessage(PWND pwnd, WORD message, WPARAM wParam, LPARAM lParam)
{
    if (!pwnd || !pwnd->pfnWndProc)
        return 0;
    return (DWORD)pwnd->pfnWndProc(pwnd, message, wParam, lParam);
}

/* Call the window procedure of the message. */
DWORD
DispatchMessage(MSG *pmsg)
{
    return SendMessage(pmsg->pwnd, pmsg->message, pmsg->wParam, pmsg->lParam);
}

/* Put a message back at the front of the queue (one level). */
VOID
UngetMessage(MSG *pmsg)
{
    msgUnget = *pmsg;
    fUnget = 1;
    fMessage = TRUE;
}

/* Send WM_ALARM to pwnd after ctick clock ticks. Return TRUE. */
WORD
SetAlarm(PWND pwnd, WORD ctick)
{
    pwndAlarm = pwnd;
    tickAlarm = ClockTicks() + ctick;
    return TRUE;
}

/* Stop the alarm. Return TRUE. */
WORD
KillAlarm(void)
{
    pwndAlarm = NULL;
    return TRUE;
}

/* Record the TSR protocol (there is no TSR support). */
VOID
SetTsrProtocol(WORD wProtocol, BYTE verMajor, BYTE verMinor)
{
    (void)verMajor;
    (void)verMinor;
    cw_wTsrProtocol = wProtocol;
}

/* Start (pwnd not NULL) or stop the auto-repeat: while a mouse button is
 * down, WM_CWREPEAT goes to pwnd each ctick clock ticks. */
void
cw_repeat(PWND pwnd, WORD ctick)
{
    pwndRepeat = pwnd;
    ctickRepeat = ctick ? ctick : 1;
    tickRepeat = ClockTicks() + 4; /* a longer wait before the first */
}

/* Get a posted message, the alarm or a repeat into *pmsg. Return FALSE
 * when there is none. */
static BOOL
peekPosted(MSG *pmsg)
{
    if (cmsgQ) {
        *pmsg = rgmsgQ[imsgFirst];
        imsgFirst = (imsgFirst + 1) % CMSGQ;
        cmsgQ--;
        return TRUE;
    }
    DWORD now = ClockTicks();
    if (pwndAlarm && (LONG)(now - tickAlarm) >= 0) {
        pmsg->pwnd = pwndAlarm;
        pmsg->message = WM_ALARM;
        pmsg->wParam = 0;
        pmsg->lParam = 0;
        pmsg->time = now;
        pwndAlarm = NULL;
        return TRUE;
    }
    if (pwndRepeat && !btnState)
        pwndRepeat = NULL;
    if (pwndRepeat && (LONG)(now - tickRepeat) >= 0) {
        tickRepeat = now + ctickRepeat;
        pmsg->pwnd = pwndRepeat;
        pmsg->message = WM_CWREPEAT;
        pmsg->wParam = (btnState & 1 ? MK_LBUTTON : 0) | (btnState & 2 ? MK_RBUTTON : 0);
        pmsg->lParam = lParamRepeat;
        pmsg->time = now;
        return TRUE;
    }
    return FALSE;
}

/* Return TRUE if pwnd and all its parents are enabled. */
static BOOL
enabledTree(PWND pwnd)
{
    for (; pwnd; pwnd = pwnd->pwndParent)
        if (!pwnd->fEnabled)
            return FALSE;
    return TRUE;
}

/* Make the mouse message for pwnd from a mouse input record. Return FALSE
 * when there is no message. */
static BOOL
mouseToMsg(PWND pwnd, const CWIN *pin, MSG *pmsg)
{
    const struct cwev *e = &pin->ev;
    WORD message;
    switch (e->type) {
    case EV_DOWN:
        if (e->buttons & 1)
            message = e->dbl ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN;
        else
            message = e->dbl ? WM_RBUTTONDBLCLK : WM_RBUTTONDOWN;
        break;
    case EV_UP:
        message = (e->buttons & 1) ? WM_LBUTTONUP : WM_RBUTTONUP;
        break;
    case EV_MOVE:
        message = WM_MOUSEMOVE;
        break;
    default:
        return FALSE;
    }
    BYTE b = e->type == EV_UP ? 0 : e->buttons;
    WPARAM mk = (WPARAM)((b & 1 ? MK_LBUTTON : 0) | (b & 2 ? MK_RBUTTON : 0) |
                         ((e->shift & 3) ? MK_SHIFT : 0) | ((e->shift & 4) ? MK_CONTROL : 0));
    int rx = e->x, ry = e->y;
    if (pwnd) {
        if (e->x < pwnd->arcClient.axLeft || e->x >= pwnd->arcClient.axRight)
            mk |= MK_NONCLIENT_X;
        if (e->y < pwnd->arcClient.ayTop || e->y >= pwnd->arcClient.ayBottom)
            mk |= MK_NONCLIENT_Y;
        rx -= pwnd->arcClient.axLeft;
        ry -= pwnd->arcClient.ayTop;
    }
    pmsg->pwnd = pwnd;
    pmsg->message = message;
    pmsg->wParam = mk;
    pmsg->lParam = (LPARAM)MAKELONG(MAKEWORD(rx, ry), MAKEWORD(e->x, e->y));
    pmsg->time = ClockTicks();
    if (pwnd == pwndRepeat)
        lParamRepeat = pmsg->lParam;
    return TRUE;
}

/* Send a mouse input record to pwnd as a mouse message. */
void
cw_mousemsg(PWND pwnd, const CWIN *pin)
{
    MSG msg;
    if (mouseToMsg(pwnd, pin, &msg))
        DispatchMessage(&msg);
}

/* Return the window for a mouse record: the capture window, or the
 * enabled window under the mouse. */
static PWND
mouseTarget(const CWIN *pin)
{
    if (cw_pwndCapture)
        return cw_pwndCapture;
    PWND pwnd = cw_hit(pin->ev.x, pin->ev.y);
    if (!pwnd || !enabledTree(pwnd))
        return NULL;
    return pwnd;
}

/* Make a message from an input record. Return FALSE when the record gave
 * no message (the menu or the overlap code used it). */
static BOOL
inputToMsg(const CWIN *pin, MSG *pmsg)
{
    if (CW_ISKEY(pin)) {
        if (pin->message == WM_CHAR && cw_menukey(pin))
            return FALSE;
        PWND pwnd = cw_pwndFocus ? cw_pwndFocus : cw_pwndRoot;
        if (!pwnd)
            return FALSE;
        pmsg->pwnd = pwnd;
        pmsg->message = pin->message;
        pmsg->wParam = pin->wParam;
        pmsg->lParam = (LPARAM)MAKELONG(1, pin->kk);
        pmsg->time = ClockTicks();
        return TRUE;
    }
    if (pin->ev.type == EV_DOWN && (pin->ev.buttons & 2) && FTrapMouseRbutton())
        return FALSE;
    if (!cw_pwndCapture && cw_menumouse(pin))
        return FALSE;
    if (!cw_pwndCapture && cw_overlapmouse && cw_overlapmouse(NULL, pin))
        return FALSE;
    PWND pwnd = mouseTarget(pin);
    if (!pwnd)
        return FALSE;
    return mouseToMsg(pwnd, pin, pmsg);
}

/* Get the next message into *pmsg. Return FALSE when there is none (the
 * screen is brought up to date first). */
BOOL
PeekMessage(MSG *pmsg)
{
    if (fUnget) {
        fUnget = 0;
        *pmsg = msgUnget;
        return TRUE;
    }
    for (;;) {
        if (peekPosted(pmsg))
            return TRUE;
        CWIN in;
        if (!cw_getinput(&in))
            break;
        if (inputToMsg(&in, pmsg))
            return TRUE;
    }
    fMessage = FALSE;
    cw_update();
    cw_idle();
    return FALSE;
}

/* Wait for the next input record in a modal loop. Dispatch the posted
 * messages, the alarm and the repeats while waiting, and call RspAppIdle.
 * Return 0 when RspAppIdle returns rspAbort. */
int
cw_waitinput(CWIN *pin, WORD cnx, DWORD lParam)
{
    for (;;) {
        MSG msg;
        while (peekPosted(&msg))
            DispatchMessage(&msg);
        if (cw_getinput(pin)) {
            if (pin->message == 0 && pin->ev.type == EV_DOWN && (pin->ev.buttons & 2) &&
                FTrapMouseRbutton())
                continue;
            return 1;
        }
        cw_update();
        if (cw_pfnIdle)
            cw_pfnIdle();
        WORD rsp = RspAppIdle(cnx, lParam);
        if (rsp == rspAbort)
            return 0;
        if (rsp == rspSleep)
            cw_idle();
    }
}

/* Bring the screen up to date: send the changed cells and the cursor. */
void
cw_update(void)
{
    if (!cw_inited)
        return;
    int x, y;
    cw_cursorpos(&x, &y);
    cw_flush(x, y);
    cw_dirty = 0;
}
