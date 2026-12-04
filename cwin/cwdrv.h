/* <cwdrv.h>: the screen and keyboard driver calls of Character Windows.
 *
 * In CW 2.22 the screen (CSD) and keyboard (KBD) drivers could come from
 * a driver file at run time. Here the drivers are built in: the DOS
 * version uses the BIOS, video memory and the INT 33h mouse, the POSIX
 * version uses the terminal. RerrLoadCwDrv and RerrLoadDrv do not load
 * files; they tell the program that the built-in drivers stay.
 *
 * <cwindows.h> includes this header.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#ifndef _CWDRV_H_
#define _CWDRV_H_

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Driver files. ---- */

#define fmemFixed 0x0001
#define fmemNear  0x0002

#define rerrOk          0
#define rerrBadFile     1
#define rerrBadRead     2
#define rerrBadFormat   3
#define rerrNoMemory    4
#define rerrBadMemReq   5
#define rerrBadVersion  6

/* A request for a driver service. */
typedef struct {
    WORD indt;          /* the service type */
    PFN *rglpfn;        /* receives the entry points */
    WORD cpfnNeedMin;
    WORD cpfnNeedMac;
    WORD psLoaded;      /* set by RerrLoadDrv: 0 when not loaded */
    WORD cpfnLoaded;
} INDV;

/** Supplied by the program (the library has a default): allocate cw
 *  words of driver memory. */
WORD FAR *LpwAllocDriverMem(WORD cw, WORD fmem);
/** Supplied by the program (the library has a default): free driver
 *  memory. */
VOID FreeDriverMem(WORD FAR *lpw);
/** Load the CW drivers from a file. The drivers are built in, so this
 *  returns rerrBadFile and the built-in drivers stay. */
WORD RerrLoadCwDrv(char *szFile);
/** Load other driver services. None are available: psLoaded stays 0. */
WORD RerrLoadDrv(char *szFile, INDV *rgindv, WORD cindv);
/** Free driver services. */
VOID FreeDrv(INDV *rgindv, WORD cindv);

/* ---- Keyboard. ---- */

/** Do not use the extended BIOS keyboard calls. */
VOID DisableExtendedKeyboard(void);
/** Enable or disable keyboard input. */
VOID EnableKeyboard(BOOL fEnable);
/** Post WM_KEYDOWN and WM_KEYUP for changes of the shift keys (call it
 *  from UpdateShiftKk). */
VOID SynthesizeShiftKeys(WORD kkNew, WORD kkOld);
/** Set the lock states (KK_CAPLOCK, KK_NUMLOCK, KK_SCRLOCK). */
BOOL SetShiftKk(WORD kkNew);
/** Put a key message (WM_CHAR, WM_KEYDOWN or WM_KEYUP) in the keyboard
 *  input. wParam is a character or a VK; lParam is the repeat count and,
 *  in HIWORD, the KK states. */
VOID InsertKeyboardMessage(WORD message, WPARAM wParam, LPARAM lParam);
/** Send each key message to pfn instead of the queue. */
VOID HookKeyboardMessage(BOOL fEnable, VOID (FAR PASCAL *pfn)(WORD, WPARAM, LPARAM));
/** Call pfn instead of the keyboard driver in PollKeyboard. */
VOID HookKeyboardPoll(BOOL fEnable, VOID (FAR PASCAL *pfn)(void));

/* ---- Screen modes. ---- */

/* Font information. */
typedef struct {
    WORD dxChar;     /* pixels; 0 if not known */
    WORD dyChar;
    WORD dyBaseLine;
    BYTE FAR *lpbFont;
} INFT;

/* A screen mode. */
typedef struct {
    WORD imode;
    WORD finst;
    BYTE axMac;
    BYTE ayMac;
    WORD coMac, covMac, coiMac;
    WORD ffontSupported;
    INFT inft;
    WORD psPrim, psSec, cwExtra, psExtra;
    WORD wDriver1, wDriver2, wDriver3, wDriver4;
} INST;

#define imodeUnknown 0xffff

#define finstText         0x0001
#define finstGraphics     0x0002
#define finstMonochrome   0x0004
#define finstAlternate    0x0008
#define finstFont         0x0010
#define finstAttrFont     0x0020
#define finstExtendedMono 0x0040
#define finstDisableMouse 0x0080
#define finstFastScroll   0x0100
#define finstQuestionable 0x0200
#define finstAvailable    0x8000

#define ffontUnderline          0x0001
#define ffontDoubleUnderline    0x0002
#define ffontOrUnderline        0x0003
#define ffontStrikeThrough      0x0004
#define ffontBold               0x0008
#define ffontSubscript          0x0010
#define ffontSuperscript        0x0020
#define ffontItalic             0x0040
#define ffontOrCharacter        0x0080
#define ffontOrUnderlineSupport 0x0100
#define ffontExtraMask          0xf000

extern INST instCur;

/** Return the current mode (0, the text mode at start), or imodeUnknown. */
WORD ImodeGuessCurrent(void);
/** Fill *pinst for a mode. Return FALSE when imode is too high. Mode 0 is
 *  the text mode that the screen had at start; on DOS, mode 1 is 80 by 25
 *  color text and mode 2 is 80 by 50 (or 43) color text on EGA and VGA. */
BOOL FQueryInst(INST *pinst, WORD imode);
/** Allocate the buffers of a mode. */
BOOL FAllocInstBuffers(INST *pinst, PFN pfnAlloc, BOOL fFonts);
/** Free the buffers of a mode. */
VOID FreeInstBuffers(INST *pinst, PFN pfnFree);
/** Set the screen mode and start the screen. Return FALSE on failure. */
BOOL FInitScreen(INST *pinst);
/** Stop the use of the screen. */
VOID EndScreen(BOOL fClearScreen);
/** Use a block cursor (TRUE) or an underline cursor. */
VOID SetCursorBlock(BOOL fBlock);
/** Get a palette color. Return FALSE when there is no palette. */
BOOL FGetColorPalette(WORD co, WORD *pcov, WORD *rgcoi);
/** Set a palette color. */
VOID SetColorPalette(WORD co, WORD cov, WORD *rgcoi);
/** Get the information of a font. Return FALSE when there is none. */
BOOL FQueryInft(INFT *pinft, WORD ifont);
/** Get the bitmap of a character (zeros when not known). */
VOID GetCharMap(INFT *pinft, char ch, BYTE *pbitmap);

/* ---- Saving the screen. ---- */

/* The video state. */
typedef struct {
    WORD mode;
    WORD page;
    WORD fvids;
    WORD cwVidData;
    WORD cwExtra;
    WORD rgwExtra[4];
} VIDS;
#define fvidsChAttr 0x0001

/** The size of a VIDS. */
WORD CbSizeVids(void);
/** Record the current video state. */
BOOL FSaveVids(VIDS *pvids, INST *pinstNew);
/** Save the cells of the screen (pvids->cwVidData words). */
VOID SaveVidData(VIDS *pvids, WORD FAR *lpw);
/** Restore the video state. */
BOOL FRestoreVids(VIDS *pvids);
/** Restore the cells of the screen (NULL: blank). */
VOID RestoreVidData(VIDS *pvids, WORD FAR *lpw);
/** Watch for palette changes (no effect here). */
VOID EnableVidsMonitor(BOOL fEnable);

#ifdef __cplusplus
}
#endif

#endif
