/* The default far work buffers of Character Windows.
 *
 * The program can supply its own version of LpbAllocWorkFar and FreeWorkFar: then the linker
 * does not use this file.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <stdlib.h>

/* Allocate a far work buffer of cb bytes. Return NULL when there is no
 * memory. */
BYTE FAR *
LpbAllocWorkFar(WORD cb)
{
    return (BYTE FAR *)malloc(cb ? cb : 1);
}

/* Free a work buffer from LpbAllocWorkFar. */
VOID
FreeWorkFar(BYTE FAR *lpb)
{
    free((void *)lpb);
}
