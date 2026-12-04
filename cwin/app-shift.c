/* The default shift state procedure of Character Windows.
 *
 * The program can supply its own version of UpdateShiftKk: then the linker
 * does not use this file.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"

/* Called when the shift states change. The program can call
 * SynthesizeShiftKeys here. The default does nothing. */
VOID FAR PASCAL
UpdateShiftKk(WORD kkNew, WORD kkOld)
{
    (void)kkNew;
    (void)kkOld;
}
