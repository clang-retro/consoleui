/* The default idle procedure of Character Windows.
 *
 * The program can supply its own version of RspAppIdle: then the linker
 * does not use this file.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"

/* Called while CW waits in a menu, a dialog or a message box. Return
 * rspSleep (wait for input), rspContinue (call again at once) or rspAbort
 * (end the menu or the dialog). The default returns rspSleep. */
WORD FAR PASCAL
RspAppIdle(WORD cnx, DWORD lParam)
{
    (void)cnx;
    (void)lParam;
    return rspSleep;
}
