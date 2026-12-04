/* The default driver memory procedures of Character Windows.
 *
 * The program can supply its own version of LpwAllocDriverMem and FreeDriverMem: then the linker
 * does not use this file.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <stdlib.h>

/* Allocate cw words of driver memory. Return NULL when there is none. */
WORD FAR *
LpwAllocDriverMem(WORD cw, WORD fmem)
{
    (void)fmem;
    return (WORD FAR *)malloc((size_t)cw * 2 + 1);
}

/* Free driver memory from LpwAllocDriverMem. */
VOID
FreeDriverMem(WORD FAR *lpw)
{
    free((void *)lpw);
}
