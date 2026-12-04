/* <csdm.h>: the Standard Dialog Manager (SDM 2.0) of Character Windows.
 *
 * A dialog is a DLG template: a size, a title, a dialog procedure and an
 * array of TM items that ends with tmEnd. The values of a dialog go in and
 * out through a CAB (command argument block): a structure that starts with
 * a CABH header, then the string handles, then the other values. TmcDoDlg
 * runs a modal dialog and returns the TMC (item code) that ended it.
 *
 * In CW 2.22 a dialog editor made the templates. Here the templates are C
 * data made with the tm... macros below. The layout of TM and DLG is
 * private to this library.
 *
 *     typedef struct {
 *         CABH cabh;
 *         char **hszName;     // handles first
 *         WORD fBackup;       // then values
 *         WORD iFormat;
 *     } CABSAVE;
 *     typedef CABSAVE **HCABSAVE;
 *     #define cabiCABSAVE cabiOf(CABSAVE, 1)
 *
 *     static TM rgtmSave[] = {
 *         tmStaticText(tmcNull, 2, 1, 10, "File &name:"),
 *         tmEdit(tmcName, 13, 1, 30, Iag(HCABSAVE, hszName)),
 *         tmCheckBox(tmcBackup, 2, 3, 20, "Make &backup", Iag(HCABSAVE, fBackup)),
 *         tmRadioGroup(tmcFormat, Iag(HCABSAVE, iFormat)),
 *         tmRadioButton(2, 5, 12, "&Text"),
 *         tmRadioButton(2, 6, 12, "B&inary"),
 *         tmOkButton(10, 8), tmCancelButton(25, 8),
 *         tmEnd
 *     };
 *     static DLG dlgSave = dlgMake(48, 12, "Save As", 0, NULL, rgtmSave);
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#ifndef _CSDM_H_
#define _CSDM_H_

#include "cwindows.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef WORD TMC;   /* an item code */
typedef WORD DLM;   /* a dialog message */
typedef WORD TMM;   /* an item (control procedure) message */
typedef WORD TMT;   /* an item type */

/* Special item codes. The program's own codes start at tmcUserMin. */
#define tmcNull      0
#define tmcOK        1
#define tmcCancel    2
#define tmcYes       3
#define tmcNo        4
#define tmcRetry     5
#define tmcAbort     6
#define tmcUserMin   16

/* Dialog messages to dialog procedures and item procedures. */
#define dlmInit            1
#define dlmClick           2
#define dlmChange          3
#define dlmTerm            4
#define dlmKey             5
#define dlmDblClk          6
#define dlmUnclick         7
#define dlmClientMouse     8
#define dlmNonClientMouse  9
#define dlmIdle            10
#define dlmSetFocus        11
#define dlmKillFocus       12

/* Messages to control procedures. */
#define tmmParse     1
#define tmmFormat    2
#define tmmCwVal     3
#define tmmCount     4
#define tmmText      5
#define tmmEditText  6

/* No input, no change. */
#define uNinchRadio  0xffff
#define uNinchList   0xffff
#define wNinchCheck  2

/* A dialog procedure or item procedure. Return FALSE to refuse the
 * action. */
typedef BOOL (FAR PASCAL *PFN_DLG)(DLM dlm, TMC tmc, WORD wNew, WORD wOld, WORD wParam);
/* A parse procedure (also a format procedure): bArg is the offset of the
 * value in **hobj. */
typedef WORD (FAR PASCAL *PFN_PARSE)(TMM tmm, char *sz, void **hobj, TMC tmc, WORD wParam,
                                     WPARAM bArg);
/* A list box procedure is a PWFN (refer to <cwindows.h>): for tmmText,
 * bArg is a pointer to the ISA of the string (WParamOfPv). */
typedef PWFN PFN_LIST;

/* ---- Argument blocks. ---- */

/* The header of each CAB. */
typedef struct {
    WORD cbCab;      /* the size of the CAB */
    WORD cagHandle;  /* the number of handles, | fCabSab */
    WORD bArgFirst;  /* the offset of the first handle */
} CABH;
#define fCabSab 0x8000 /* in cagHandle: a sab WORD follows the header */
typedef CABH **HCAB;

/* cabi: the size of a CAB type, the number of string handles at its
 * start, and fSab when a WORD of sub-dialog flags (sab) comes before
 * them. */
#define CabiMake(cb, cagHandle, fSab) \
    ((WORD)((cb) | ((WORD)(cagHandle) << 10) | ((fSab) ? 0x8000 : 0)))
#define cabiOf(T, cagHandle) CabiMake(sizeof(T), (cagHandle), 0)
#define cabiOfSab(T, cagHandle) CabiMake(sizeof(T), (cagHandle), 1)

/* The argument index (an offset) of a field, from the handle type. */
#define Iag(HT, field) ((WORD)__builtin_offsetof(__typeof__(**(HT)0), field))
#define iagNil 0xffff

/** Allocate and start a CAB. Return NULL when there is no memory. */
HCAB HcabAlloc(WORD cabi);
/** Start a CAB in memory that the program has (old contents ignored). */
VOID InitCab(HCAB hcab, WORD cabi);
/** Free the strings of a CAB, then start it again. */
VOID ReinitCab(HCAB hcab, WORD cabi);
/** Free a CAB from HcabAlloc and its strings. */
VOID FreeCab(HCAB hcab);
/** Free the strings of a CAB. */
VOID FreeCabData(HCAB hcab);
/** Return a pointer to the CAB. */
VOID *PcabLockCab(HCAB hcab);
/** Nothing (the CAB does not move). */
VOID UnlockCab(HCAB hcab);
/** Put a copy of a string in the handle at iag. */
VOID SzToCab(HCAB hcab, char *sz, WORD iag);
/** Put a copy of a length-prefixed string in the handle at iag. */
VOID StToCab(HCAB hcab, char *st, WORD iag);
/** Put a copy of cb bytes in the handle at iag. */
VOID RgbToCab(HCAB hcab, VOID *rgb, WORD cb, WORD iag);
/** Copy the string of the handle at iag (at most cchMac with the NUL). */
char *SzFromCab(HCAB hcab, char *sz, WORD cchMac, WORD iag);
/** Copy the length-prefixed string of the handle at iag. */
char *StFromCab(HCAB hcab, char *st, WORD cchMac, WORD iag);
/** Copy cb bytes of the handle at iag. */
VOID *RgbFromCab(HCAB hcab, VOID *rgb, WORD cb, WORD iag);

/* ---- Templates. ---- */

#define tmtEnd            0
#define tmtStaticText     1
#define tmtFormattedText  2
#define tmtTrackingText   3
#define tmtGroupBox       4
#define tmtPushButton     5
#define tmtCheckBox       6
#define tmtRadioGroup     7
#define tmtRadioButton    8
#define tmtToggleBox      9
#define tmtToggleGroup    10
#define tmtToggleButton   11
#define tmtEdit           12
#define tmtListBox        13
#define tmtCond           14  /* pseudo item: condition for the next items */
#define tmtItemProc       15  /* pseudo item: an item procedure for the item before */

#define ftmDismiss    0x0001 /* the item ends the dialog */
#define ftmAction     0x0002 /* the dialog procedure gets dlmClick and dlmChange */
#define ftmDefault    0x0004 /* the default push button (Enter) */
#define ftmDisabled   0x0008 /* greyed at the start */
#define ftmCenter     0x0010
#define ftmRight      0x0020
#define ftmListString 0x0040 /* the list box puts a string in the CAB, not an index */
#define ftmCombo      0x0080 /* the list box fills the edit item wParam */
#define ftmValidated  0x0100 /* the edit item sends dlmChange for each key */
#define ftmNoCab      0x0200

/* An item. Use the tm... macros. */
typedef struct {
    TMT tmt;
    WORD ftm;
    TMC tmc;
    BYTE rx, ry, drx, dry;
    char *sz;
    WORD iag;
    WORD wParam;
    PFN_DLG pfnItem;
    PFN_PARSE pfnParse;
    PFN_LIST pfnList;
} TM;

#define tmItem(tmt, ftm, tmc, rx, ry, drx, dry, sz, iag, wParam, pfnParse, pfnList) \
    { (tmt), (ftm), (tmc), (rx), (ry), (drx), (dry), (sz), (iag), (wParam), NULL, (pfnParse), (pfnList) }

#define tmStaticText(tmc, rx, ry, drx, sz) \
    tmItem(tmtStaticText, 0, tmc, rx, ry, drx, 1, sz, iagNil, 0, NULL, NULL)
#define tmStaticTextF(tmc, rx, ry, drx, dry, sz, ftm) \
    tmItem(tmtStaticText, ftm, tmc, rx, ry, drx, dry, sz, iagNil, 0, NULL, NULL)
#define tmFormattedText(tmc, rx, ry, drx, iag, pfnFormat, wParam) \
    tmItem(tmtFormattedText, 0, tmc, rx, ry, drx, 1, NULL, iag, wParam, pfnFormat, NULL)
#define tmTrackingText(tmc, rx, ry, drx, tmcList) \
    tmItem(tmtTrackingText, 0, tmc, rx, ry, drx, 1, NULL, iagNil, tmcList, NULL, NULL)
#define tmGroupBox(rx, ry, drx, dry, sz) \
    tmItem(tmtGroupBox, 0, tmcNull, rx, ry, drx, dry, sz, iagNil, 0, NULL, NULL)
#define tmPushButton(tmc, rx, ry, drx, sz, ftm) \
    tmItem(tmtPushButton, ftm, tmc, rx, ry, drx, 1, sz, iagNil, 0, NULL, NULL)
#define tmOkButton(rx, ry) tmPushButton(tmcOK, rx, ry, 10, "OK", ftmDismiss | ftmDefault)
#define tmCancelButton(rx, ry) tmPushButton(tmcCancel, rx, ry, 10, "Cancel", ftmDismiss)
#define tmCheckBox(tmc, rx, ry, drx, sz, iag) \
    tmItem(tmtCheckBox, 0, tmc, rx, ry, drx, 1, sz, iag, 0, NULL, NULL)
#define tmRadioGroup(tmc, iag) \
    tmItem(tmtRadioGroup, 0, tmc, 0, 0, 0, 0, NULL, iag, 0, NULL, NULL)
#define tmRadioButton(rx, ry, drx, sz) \
    tmItem(tmtRadioButton, 0, tmcNull, rx, ry, drx, 1, sz, iagNil, 0, NULL, NULL)
#define tmToggleBox(tmc, rx, ry, drx, sz, iag) \
    tmItem(tmtToggleBox, 0, tmc, rx, ry, drx, 1, sz, iag, 0, NULL, NULL)
#define tmToggleGroup(tmc, iag) \
    tmItem(tmtToggleGroup, 0, tmc, 0, 0, 0, 0, NULL, iag, 0, NULL, NULL)
#define tmToggleButton(rx, ry, drx, sz) \
    tmItem(tmtToggleButton, 0, tmcNull, rx, ry, drx, 1, sz, iagNil, 0, NULL, NULL)
#define tmEdit(tmc, rx, ry, drx, iag) \
    tmItem(tmtEdit, 0, tmc, rx, ry, drx, 1, NULL, iag, 0, NULL, NULL)
#define tmParsedEdit(tmc, rx, ry, drx, iag, pfnParse, wParam) \
    tmItem(tmtEdit, 0, tmc, rx, ry, drx, 1, NULL, iag, wParam, pfnParse, NULL)
#define tmListBox(tmc, rx, ry, drx, dry, iag, pfnList, ftm) \
    tmItem(tmtListBox, ftm, tmc, rx, ry, drx, dry, NULL, iag, 0, NULL, pfnList)
#define tmComboListBox(tmc, rx, ry, drx, dry, tmcEdit, pfnList) \
    tmItem(tmtListBox, ftmCombo, tmc, rx, ry, drx, dry, NULL, iagNil, tmcEdit, NULL, pfnList)
/* The next items exist only when (sab & wSab) != 0 (0: always). */
#define tmCond(wSab) tmItem(tmtCond, 0, tmcNull, 0, 0, 0, 0, NULL, iagNil, wSab, NULL, NULL)
/* Add an item procedure (and its wParam) to the item before. */
#define tmItemProc(pfn, wParam) \
    { tmtItemProc, 0, tmcNull, 0, 0, 0, 0, NULL, iagNil, (wParam), (pfn), NULL, NULL }
#define tmEnd tmItem(tmtEnd, 0, tmcNull, 0, 0, 0, 0, NULL, iagNil, 0, NULL, NULL)

/* A dialog: the size with the border, the title, the help id, the dialog
 * procedure (or NULL), and the items. In the items, (0, 0) is the corner
 * inside the border. */
typedef struct {
    BYTE dax, day;
    char *szTitle;
    WORD hid;
    PFN_DLG pfnDlg;
    TM *rgtm;
} DLG;
#define dlgMake(dax, day, szTitle, hid, pfnDlg, rgtm) \
    { (dax), (day), (szTitle), (hid), (pfnDlg), (rgtm) }

typedef PWND HDLG;

/* ---- Dialogs. ---- */

/** Run a modal dialog. Return the item code that ended it (tmcCancel for
 *  Esc). When it ends with tmcOK or another dismiss item that is not
 *  tmcCancel, the values go into the CAB. */
TMC TmcDoDlg(DLG *pdlg, HCAB hcab);
/** Modeless dialogs are not available in CW: returns NULL. */
HDLG HdlgStartModeless(DLG *pdlg, HCAB hcab);
/** End a modeless dialog (no effect). */
VOID EndModeless(HDLG hdlg, TMC tmc);
/** End the current dialog with tmc, if the dialog procedure agrees to
 *  dlmTerm. */
BOOL EndDlgTmc(TMC tmc);

/* ---- Items of the current dialog. ---- */

VOID SetTmcVal(TMC tmc, WORD val);
WORD GetTmcVal(TMC tmc);
VOID SetTmcText(TMC tmc, char *sz);
VOID GetTmcText(TMC tmc, char *sz, WORD cchMac);
VOID EnableTmc(TMC tmc, BOOL fEnable);
BOOL FEnabledTmc(TMC tmc);
VOID SetFocusTmc(TMC tmc);
VOID SetTmcSel(TMC tmc, WORD ichFirst, WORD ichLim);
VOID SetTmcEditWidth(TMC tmc, WORD cch);
VOID SetDefaultTmc(TMC tmc);
VOID RedisplayListbox(TMC tmc);
#define RedisplayListBox RedisplayListbox
VOID GetTmcListBoxOrientation(TMC tmc, WORD *pisz, WORD *pdisz);
VOID RedisplayListBoxOriented(TMC tmc, WORD *pisz, WORD *pdisz);
VOID TmcListBoxResetContent(TMC tmc);
VOID TmcListBoxAddstring(TMC tmc, ISA isa, char *sz, BOOL fRedraw);
VOID TmcListBoxInsertstring(TMC tmc, ISA isa, char *sz, WORD isz, BOOL fRedraw);
VOID TmcListBoxDeletestring(TMC tmc, WORD isz, BOOL fRedraw);
VOID TmcListBoxReplacestring(TMC tmc, ISA isa, char *sz, WORD isz);
VOID TmcListBoxRepaint(TMC tmc);
PWND PwndOfTmc(TMC tmc);
/** Set the number of columns of a list box (TWIN style). */
VOID SetTmcListWidth(TMC tmc, WORD citem);

/* ---- Procedures that the program can supply (the library has
 * defaults). A handle is a pointer to a pointer. ---- */

VOID **HeapAlloc(WORD cb);
VOID HeapFree(VOID **h);
char *HeapLock(VOID **h);
VOID HeapUnlock(VOID **h);
VOID Alert(char *sz);
BOOL FAR PASCAL FGlobalDialogProc(DLM dlm, TMC tmc, WORD wNew, WORD wOld, WORD wParam);

#ifdef __cplusplus
}
#endif

#endif
