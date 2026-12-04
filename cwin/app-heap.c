/* The default heap of the Standard Dialog Manager.
 *
 * The program can supply its own version of HeapAlloc, HeapFree, HeapLock and HeapUnlock: then the linker
 * does not use this file.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <stdlib.h>

/* Allocate a handle to cb bytes. Return NULL when there is no memory. */
VOID **
HeapAlloc(WORD cb)
{
    VOID **h = (VOID **)malloc(sizeof(VOID *));
    if (!h)
        return NULL;
    *h = malloc(cb ? cb : 1);
    if (!*h) {
        free(h);
        return NULL;
    }
    return h;
}

/* Free a handle from HeapAlloc and its memory. */
VOID
HeapFree(VOID **h)
{
    if (!h)
        return;
    free(*h);
    free(h);
}

/* Return the memory of a handle (it does not move). */
char *
HeapLock(VOID **h)
{
    return (char *)*h;
}

/* The memory does not move: nothing to do. */
VOID
HeapUnlock(VOID **h)
{
    (void)h;
}
