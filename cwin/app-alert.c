/* The default alert procedure of the Standard Dialog Manager.
 *
 * The program can supply its own version of Alert: then the linker
 * does not use this file.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"

/* Show an error message (for example, from a parse procedure). The
 * default shows a message box with an OK button. */
VOID
Alert(char *sz)
{
    MessageBox(sz, NULL, NULL, MB_OK | MB_BEEP);
}
