/* The default global dialog procedure of the Standard Dialog Manager.
 *
 * The program can supply its own version of FGlobalDialogProc: then the linker
 * does not use this file.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"

/* Called for each dialog message before the item and dialog procedures.
 * Return FALSE to refuse the action. The default returns TRUE. */
BOOL FAR PASCAL
FGlobalDialogProc(DLM dlm, TMC tmc, WORD wNew, WORD wOld, WORD wParam)
{
    (void)dlm;
    (void)tmc;
    (void)wNew;
    (void)wOld;
    (void)wParam;
    return TRUE;
}
