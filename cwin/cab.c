/* Command argument blocks (CABs) of the Standard Dialog Manager.
 *
 * A CAB is a CABH header, a WORD of sub-dialog flags (sab) when the cabi
 * has fSab, cagHandle handles (from HeapAlloc), then the other values.
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include "cw-local.h"
#include <stddef.h>
#include <string.h>

/* The layouts of the start of a CAB, for the offset of the handles. */
struct cabNoSab {
    CABH cabh;
    VOID **h;
};
struct cabSab {
    CABH cabh;
    WORD sab;
    VOID **h;
};

#define CbOfCabi(cabi)  ((WORD)((cabi) & 0x03ff))
#define CagOfCabi(cabi) ((WORD)(((cabi) >> 10) & 0x1f))
#define FSabOfCabi(cabi) (((cabi) & 0x8000) != 0)

/* Return the address of the handle at iag of a CAB. */
static VOID ***
phOf(HCAB hcab, WORD iag)
{
    return (VOID ***)((char *)*hcab + iag);
}

/* Start a CAB in memory that the program has: zero it and set the
 * header. */
VOID
InitCab(HCAB hcab, WORD cabi)
{
    CABH *p = *hcab;
    memset(p, 0, CbOfCabi(cabi));
    p->cbCab = CbOfCabi(cabi);
    p->cagHandle = (WORD)(CagOfCabi(cabi) | (FSabOfCabi(cabi) ? fCabSab : 0));
    p->bArgFirst = (WORD)(FSabOfCabi(cabi) ? offsetof(struct cabSab, h) : offsetof(struct cabNoSab, h));
}

/* Allocate and start a CAB. Return NULL when there is no memory. */
HCAB
HcabAlloc(WORD cabi)
{
    HCAB hcab = (HCAB)HeapAlloc(CbOfCabi(cabi));
    if (hcab)
        InitCab(hcab, cabi);
    return hcab;
}

/* Free the strings of a CAB (its handles become NULL). */
VOID
FreeCabData(HCAB hcab)
{
    CABH *p = *hcab;
    for (WORD i = 0; i < (p->cagHandle & ~fCabSab); i++) {
        VOID ***ph = phOf(hcab, (WORD)(p->bArgFirst + i * sizeof(VOID **)));
        if (*ph)
            HeapFree(*ph);
        *ph = NULL;
    }
}

/* Free the strings of a CAB, then start it again. */
VOID
ReinitCab(HCAB hcab, WORD cabi)
{
    FreeCabData(hcab);
    InitCab(hcab, cabi);
}

/* Free a CAB from HcabAlloc and its strings. */
VOID
FreeCab(HCAB hcab)
{
    if (!hcab)
        return;
    FreeCabData(hcab);
    HeapFree((VOID **)hcab);
}

/* Return a pointer to the CAB. */
VOID *
PcabLockCab(HCAB hcab)
{
    return *hcab;
}

/* The CAB does not move: nothing to do. */
VOID
UnlockCab(HCAB hcab)
{
    (void)hcab;
}

/* Put a copy of cb bytes in a new handle at iag (the old one is freed). */
VOID
RgbToCab(HCAB hcab, VOID *rgb, WORD cb, WORD iag)
{
    VOID ***ph = phOf(hcab, iag);
    if (*ph)
        HeapFree(*ph);
    *ph = HeapAlloc(cb);
    if (*ph)
        memcpy(HeapLock(*ph), rgb, cb);
}

/* Put a copy of a string in the handle at iag. */
VOID
SzToCab(HCAB hcab, char *sz, WORD iag)
{
    RgbToCab(hcab, sz ? sz : "", (WORD)(sz ? strlen(sz) + 1 : 1), iag);
}

/* Put a copy of a length-prefixed string in the handle at iag. */
VOID
StToCab(HCAB hcab, char *st, WORD iag)
{
    RgbToCab(hcab, st, (WORD)((BYTE)st[0] + 1), iag);
}

/* Copy the string of the handle at iag to sz (at most cchMac bytes with
 * the NUL). Return sz. */
char *
SzFromCab(HCAB hcab, char *sz, WORD cchMac, WORD iag)
{
    VOID **h = *phOf(hcab, iag);
    const char *s = h ? HeapLock(h) : "";
    if (!cchMac)
        return sz;
    size_t n = strlen(s);
    if (n >= cchMac)
        n = cchMac - 1;
    memcpy(sz, s, n);
    sz[n] = 0;
    return sz;
}

/* Copy the length-prefixed string of the handle at iag. Return st. */
char *
StFromCab(HCAB hcab, char *st, WORD cchMac, WORD iag)
{
    VOID **h = *phOf(hcab, iag);
    const char *s = h ? HeapLock(h) : "";
    WORD n = h ? (BYTE)s[0] : 0;
    if (!cchMac)
        return st;
    if (n >= cchMac)
        n = (WORD)(cchMac - 1);
    st[0] = (char)n;
    if (n)
        memcpy(st + 1, s + 1, n);
    return st;
}

/* Copy cb bytes of the handle at iag to rgb. Return rgb. */
VOID *
RgbFromCab(HCAB hcab, VOID *rgb, WORD cb, WORD iag)
{
    VOID **h = *phOf(hcab, iag);
    if (h)
        memcpy(rgb, HeapLock(h), cb);
    else
        memset(rgb, 0, cb);
    return rgb;
}
