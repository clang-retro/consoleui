/* The default Help procedure of Character Windows.
 *
 * The program can supply its own version of Help: then the linker
 * does not use this file.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"

/* Show help for a menu, a menu item, a dialog or a message box. The
 * default has no help: it sounds a beep. */
VOID FAR PASCAL
Help(WORD hem, WORD hid, VOID *pv, WORD kk)
{
    (void)hem;
    (void)hid;
    (void)pv;
    (void)kk;
    Beep();
}
