/* The default out-of-memory procedure of Character Windows.
 *
 * The program can supply its own version of OutOfMemory: then the linker
 * does not use this file.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"

/* Called when there is no memory. The default sounds a beep. */
VOID
OutOfMemory(void)
{
    Beep();
}
