/* The default right mouse button procedure of Character Windows.
 *
 * The program can supply its own version of FTrapMouseRbutton: then the linker
 * does not use this file.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"

/* Called when the right mouse button goes down. Return TRUE to remove the
 * message. The default returns FALSE. */
BOOL FAR PASCAL
FTrapMouseRbutton(void)
{
    return FALSE;
}
