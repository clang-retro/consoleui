/* Starting and ending Character Windows, the screen modes, the mouse, the
 * clock, the speaker, saving the screen, and finding files.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <stdlib.h>
#include <string.h>
#ifdef __MSDOS__
#include <dos.h>
#else
#include <dirent.h>
#include <stdio.h>
#include <sys/stat.h>
#include <time.h>
#endif

INST instCur;
BYTE fMousePresent;
BYTE fSingleFloppy;
BOOL fFontAvailable;
BOOL fInt24Error;

static BYTE fCowInit;
static uint16_t *pwLeave; /* the cells while the program is out (LeaveCow) */
static int colsLeave, rowsLeave;

/* ---- Start and end. ---- */

/* Start CW (not the screen): the default colors for the current mode. */
BOOL
FInitCow(void)
{
    INST inst;
    if (cw_hwquery(&inst, 0))
        fMonochrome = (inst.finst & finstMonochrome) != 0;
#ifdef __MSDOS__
    {
        WORD equip = *(volatile WORD __far *)(((uint32_t)0x40 << 16) | 0x10);
        fSingleFloppy = (equip & 1) && ((equip >> 6) & 3) == 0;
    }
#endif
    cw_defcolors();
    fCowInit = 1;
    return TRUE;
}

/* Return the mode that the screen has now: 0. */
WORD
ImodeGuessCurrent(void)
{
    return 0;
}

/* Fill *pinst for a screen mode. Return FALSE when there is no such mode. */
BOOL
FQueryInst(INST *pinst, WORD imode)
{
    return cw_hwquery(pinst, imode) != 0;
}

/* The built-in driver needs no buffers: return TRUE. */
BOOL
FAllocInstBuffers(INST *pinst, PFN pfnAlloc, BOOL fFonts)
{
    (void)pinst;
    (void)pfnAlloc;
    (void)fFonts;
    return TRUE;
}

/* The built-in driver has no buffers: nothing to do. */
VOID
FreeInstBuffers(INST *pinst, PFN pfnFree)
{
    (void)pinst;
    (void)pfnFree;
}

/* Set the screen mode and start the screen. Return FALSE on failure. */
BOOL
FInitScreen(INST *pinst)
{
    if (!fCowInit)
        FInitCow();
    if (!cw_hwinit(pinst ? pinst->imode : 0))
        return FALSE;
    cw_hwquery(&instCur, pinst ? pinst->imode : 0);
    instCur.axMac = (BYTE)cw_cols;
    instCur.ayMac = (BYTE)cw_rows;
    axMac = (BYTE)cw_cols;
    ayMac = (BYTE)cw_rows;
    if (cw_mono != (BYTE)fMonochrome) {
        fMonochrome = cw_mono;
        cw_defcolors();
    }
    fMousePresent = cw_mouse;
    cw_fRethink = 1;
    return TRUE;
}

/* Stop the use of the screen. */
VOID
EndScreen(BOOL fClearScreen)
{
    cw_update();
    cw_hwend(fClearScreen);
}

/* End CW and the screen. */
VOID
EndCow(BOOL fClearScreen)
{
    EndScreen(fClearScreen);
    free(cw_rgpwndOwner);
    cw_rgpwndOwner = NULL;
    cw_fRethink = 1;
    fCowInit = 0;
}

/* Give the screen back for a time (BackToCow continues). */
VOID
LeaveCow(BOOL fClearScreen)
{
    cw_update();
    free(pwLeave);
    pwLeave = cw_buf;
    colsLeave = cw_cols;
    rowsLeave = cw_rows;
    cw_hwend(fClearScreen);
    cw_buf = NULL;
}

/* Take the screen again after LeaveCow and show the old cells. */
VOID
BackToCow(void)
{
    if (!cw_hwinit(instCur.imode))
        return;
    if (pwLeave && colsLeave == cw_cols && rowsLeave == cw_rows) {
        memcpy(cw_buf, pwLeave, (size_t)cw_cols * cw_rows * 2);
        cw_flushall();
    } else {
        DrawWindow(NULL);
    }
    free(pwLeave);
    pwLeave = NULL;
    cw_update();
}

/* Send all cells to the screen again. */
VOID
RepaintScreen(WORD wParam)
{
    (void)wParam;
    cw_flushall();
    cw_update();
}

/* Use a block cursor or an underline cursor. */
VOID
SetCursorBlock(BOOL fBlock)
{
    cw_cursorshape(fBlock);
}

/* There is no palette in the built-in driver: return FALSE. */
BOOL
FGetColorPalette(WORD co, WORD *pcov, WORD *rgcoi)
{
    (void)co;
    (void)pcov;
    (void)rgcoi;
    return FALSE;
}

/* There is no palette in the built-in driver: nothing to do. */
VOID
SetColorPalette(WORD co, WORD cov, WORD *rgcoi)
{
    (void)co;
    (void)cov;
    (void)rgcoi;
}

/* There are no loadable fonts: return FALSE. */
BOOL
FQueryInft(INFT *pinft, WORD ifont)
{
    (void)ifont;
    *pinft = instCur.inft;
    return FALSE;
}

/* The bitmaps of the characters are not known: fill with zeros. */
VOID
GetCharMap(INFT *pinft, char ch, BYTE *pbitmap)
{
    (void)ch;
    memset(pbitmap, 0, pinft->dyChar ? pinft->dyChar : 16);
}

/* ---- Saving the screen. ---- */

/* Return the size of a VIDS. */
WORD
CbSizeVids(void)
{
    return sizeof(VIDS);
}

/* Record the current video state. */
BOOL
FSaveVids(VIDS *pvids, INST *pinstNew)
{
    (void)pinstNew;
    memset(pvids, 0, sizeof *pvids);
    pvids->mode = instCur.imode;
    pvids->fvids = fvidsChAttr;
    pvids->cwVidData = (WORD)(cw_cols * cw_rows);
    return TRUE;
}

/* Save the cells of the screen in lpw (pvids->cwVidData words). */
VOID
SaveVidData(VIDS *pvids, WORD FAR *lpw)
{
    for (WORD i = 0; cw_buf && i < pvids->cwVidData && i < (WORD)(cw_cols * cw_rows); i++)
        lpw[i] = cw_buf[i];
}

/* The mode does not change: return TRUE. */
BOOL
FRestoreVids(VIDS *pvids)
{
    (void)pvids;
    return TRUE;
}

/* Put back the cells of the screen (NULL: blank). */
VOID
RestoreVidData(VIDS *pvids, WORD FAR *lpw)
{
    for (WORD i = 0; cw_buf && i < pvids->cwVidData && i < (WORD)(cw_cols * cw_rows); i++)
        cw_buf[i] = lpw ? lpw[i] : 0x0720;
    cw_flushall();
    cw_update();
}

/* There is no palette to watch: nothing to do. */
VOID
EnableVidsMonitor(BOOL fEnable)
{
    (void)fEnable;
}

/* ---- Driver files. ---- */

/* The drivers are built in: return rerrBadFile. */
WORD
RerrLoadCwDrv(char *szFile)
{
    (void)szFile;
    return rerrBadFile;
}

/* No driver services can be loaded: psLoaded stays 0. */
WORD
RerrLoadDrv(char *szFile, INDV *rgindv, WORD cindv)
{
    (void)szFile;
    for (WORD i = 0; i < cindv; i++) {
        rgindv[i].psLoaded = 0;
        rgindv[i].cpfnLoaded = 0;
    }
    return rerrOk;
}

/* There are no loaded services: nothing to do. */
VOID
FreeDrv(INDV *rgindv, WORD cindv)
{
    (void)rgindv;
    (void)cindv;
}

/* ---- The mouse. ---- */

static WORD cbMouseState;

/* Show (TRUE) or hide the mouse. Return the old state. */
BOOL
FEnableMouse(BOOL fDisplay)
{
    BOOL fOld = cw_mouseOn;
    cw_mouseOn = (BYTE)(fDisplay != 0);
    return fOld;
}

/* Set the mouse cursor: the text masks are used. */
VOID
SetMouseCursor(MCB *pmcb)
{
    cw_mouseAnd = pmcb->wAndMaskText;
    cw_mouseXor = pmcb->wXorMaskText;
}

/* The mouse cell is drawn with the screen: nothing to do. */
VOID
MouseConditionalOff(MCOB *pmcob)
{
    (void)pmcob;
}

/* Swap the mouse buttons. Return the old state. */
BOOL
SwapMouseButton(BOOL fSwap)
{
    BOOL fOld = cw_swapButtons;
    cw_swapButtons = (BYTE)(fSwap != 0);
    return fOld;
}

/* Set the double speed threshold of the mouse. */
VOID
SetMouseDoubleSpeed(WORD mps)
{
    cw_mousespeed(mps);
}

/* Set the double click time in clock ticks. Return the old time. */
WORD
SetDoubleClickTime(WORD time)
{
    WORD old = cw_dblTime;
    cw_dblTime = time;
    return old;
}

/* Return the size of the buffer for SaveMouseState (0: not possible). */
WORD
CbSizeMouseState(void)
{
    cbMouseState = cw_mousestate(0x15, NULL);
    return cbMouseState;
}

/* Save the state of the mouse driver. Return nonzero on success. */
WORD
SaveMouseState(BYTE FAR *lpbBuffer)
{
    return cw_mousestate(0x16, lpbBuffer);
}

/* Restore the state of the mouse driver. Return nonzero on success. */
WORD
RestoreMouseState(BYTE FAR *lpbBuffer)
{
    return cw_mousestate(0x17, lpbBuffer);
}

/* ---- The clock and the speaker. ---- */

/* Return the time in clock ticks (about 18.2 each second). */
DWORD
ClockTicks(void)
{
    return cw_ticks32();
}

/* Sound a beep. */
VOID
Beep(void)
{
    cw_beep();
}

/* Sound a click. */
VOID
Click(void)
{
    cw_click();
}

/* ---- Files. ---- */

#ifdef __MSDOS__

/* Find the first file that matches szName and atr. Return nonzero if
 * found. */
WORD
FFindFirst(PFDE pfde, char *szName, WORD atr)
{
    return _dos_findfirst(szName, atr, (struct find_t *)pfde) == 0;
}

/* Find the next file. Return nonzero if found. */
WORD
FFindNext(PFDE pfde)
{
    return _dos_findnext((struct find_t *)pfde) == 0;
}

/* DOS needs no end of a search: return TRUE. */
WORD
FindClose(void)
{
    return TRUE;
}

/* Return TRUE if the drive (a letter) exists. */
BOOL
FValidDrive(char chDrive)
{
    unsigned d = (unsigned)(cw_upper((BYTE)chDrive) - 'A' + 1), cur, now, n;
    if (d < 1 || d > 26)
        return FALSE;
    _dos_getdrive(&cur);
    _dos_setdrive(d, &n);
    _dos_getdrive(&now);
    _dos_setdrive(cur, &n);
    return now == d;
}

#else /* POSIX */

static DIR *pdirFind;
static char szFindDir[256];
static char szFindPat[64];
static WORD atrFind;

/* Return TRUE if name matches the DOS pattern pat (* and ?, with no case).
 * "*.*" matches all names. */
static BOOL
match(const char *pat, const char *name)
{
    if (strcmp(pat, "*.*") == 0)
        return TRUE;
    for (; *pat; pat++, name++) {
        if (*pat == '*') {
            for (const char *p = name;; p++) {
                if (match(pat + 1, p))
                    return TRUE;
                if (!*p)
                    return FALSE;
            }
        }
        if (!*name)
            return FALSE;
        if (*pat != '?' && cw_upper((BYTE)*pat) != cw_upper((BYTE)*name))
            return FALSE;
    }
    return *name == 0;
}

/* Fill *pfde from the next directory entry that matches. Return nonzero
 * if found. */
static WORD
findNext(PFDE pfde)
{
    struct dirent *pde;
    while (pdirFind && (pde = readdir(pdirFind)) != NULL) {
        size_t n = strlen(pde->d_name);
        if (n > 12 || !match(szFindPat, pde->d_name))
            continue;
        char path[512];
        struct stat st;
        snprintf(path, sizeof path, "%s/%s", szFindDir, pde->d_name);
        if (stat(path, &st) != 0)
            continue;
        BYTE atr = S_ISDIR(st.st_mode) ? 0x10 : 0;
        if (pde->d_name[0] == '.' && strcmp(pde->d_name, ".") && strcmp(pde->d_name, ".."))
            atr |= 0x02;
        if ((atr & 0x12) & ~atrFind)
            continue;
        memset(pfde, 0, sizeof *pfde);
        pfde->atr = atr;
        pfde->cbSize = (DWORD)st.st_size;
        struct tm *ptm = localtime(&st.st_mtime);
        if (ptm) {
            pfde->wTime = (WORD)((ptm->tm_hour << 11) | (ptm->tm_min << 5) | (ptm->tm_sec / 2));
            pfde->wDate = (WORD)(((ptm->tm_year - 80) << 9) | ((ptm->tm_mon + 1) << 5) | ptm->tm_mday);
        }
        memcpy(pfde->szName, pde->d_name, n + 1);
        return TRUE;
    }
    return FALSE;
}

/* Find the first file that matches szName and atr. Names longer than 12
 * characters are not found. Return nonzero if found. */
WORD
FFindFirst(PFDE pfde, char *szName, WORD atr)
{
    FindClose();
    const char *slash = strrchr(szName, '/');
    if (!slash)
        slash = strrchr(szName, '\\');
    if (slash) {
        size_t n = (size_t)(slash - szName);
        if (n >= sizeof szFindDir)
            return FALSE;
        memcpy(szFindDir, szName, n);
        szFindDir[n ? n : 1] = 0;
        if (!n)
            szFindDir[0] = '/';
        slash++;
    } else {
        strcpy(szFindDir, ".");
        slash = szName;
    }
    strncpy(szFindPat, slash, sizeof szFindPat - 1);
    szFindPat[sizeof szFindPat - 1] = 0;
    atrFind = atr;
    pdirFind = opendir(szFindDir);
    return findNext(pfde);
}

/* Find the next file. Return nonzero if found. */
WORD
FFindNext(PFDE pfde)
{
    return findNext(pfde);
}

/* End a search. Return TRUE. */
WORD
FindClose(void)
{
    if (pdirFind)
        closedir(pdirFind);
    pdirFind = NULL;
    return TRUE;
}

/* There are no drive letters on POSIX systems: return FALSE. */
BOOL
FValidDrive(char chDrive)
{
    (void)chDrive;
    return FALSE;
}

#endif
