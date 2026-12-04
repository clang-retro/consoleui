/* The default near work buffers of Character Windows.
 *
 * The program can supply its own version of PbAllocWork and FreeWork: then the linker
 * does not use this file.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <stdlib.h>

/* Allocate a work buffer of cb bytes. Return NULL when there is no
 * memory. */
BYTE *
PbAllocWork(WORD cb)
{
    return (BYTE *)malloc(cb ? cb : 1);
}

/* Free a work buffer from PbAllocWork. */
VOID
FreeWork(BYTE *pb)
{
    free(pb);
}
