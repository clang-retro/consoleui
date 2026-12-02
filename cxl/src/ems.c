/* CXL compatible library: LIM expanded memory (INT 67h).
 *
 * Copyright (c) 2026 clang-retro contributors
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include <stdio.h>
#include "cxl-local.h"
#include "cxlems.h"

#ifdef __MSDOS__
#include <dos.h>

/* Call the expanded memory manager: INT 67h. */
static void ems(union REGS *r)
{
    int86(0x67, r, r);
}

/* Return 1 when an EMS driver is present. */
int emsexist(void)
{
    static const char name[] = "EMMXXXX0";
    void(__interrupt __far * v)() = _dos_getvect(0x67);
    const char __far *p;
    int i;
    union REGS r;
    if (!v)
        return 0;
    p = (const char __far *)MK_FP(FP_SEG(v), 10);
    for (i = 0; i < 8; i++)
        if (p[i] != name[i])
            return 0;
    r.h.ah = 0x40; /* status */
    ems(&r);
    return r.h.ah == 0;
}

/* Return the segment of the EMS page frame. */
unsigned emsframe(void)
{
    union REGS r;
    r.h.ah = 0x41;
    ems(&r);
    return r.h.ah ? 0 : r.x.bx;
}

/* Return the number of free EMS pages. */
unsigned emsfree(void)
{
    union REGS r;
    r.h.ah = 0x42;
    ems(&r);
    return r.h.ah ? 0 : r.x.bx;
}

/* Return the total number of EMS pages. */
unsigned emstotal(void)
{
    union REGS r;
    r.h.ah = 0x42;
    ems(&r);
    return r.h.ah ? 0 : r.x.dx;
}

/* Allocate numpages EMS pages. Return the handle, or -1 on error. */
int emsalloc(int numpages)
{
    union REGS r;
    r.h.ah = 0x43;
    r.x.bx = numpages;
    ems(&r);
    return r.h.ah ? -1 : (int)r.x.dx;
}

/* Release the EMS pages of handle. Return 0 on success. */
int emsdealloc(int handle)
{
    union REGS r;
    r.h.ah = 0x45;
    r.x.dx = handle;
    ems(&r);
    return r.h.ah != 0;
}

/* Map logical page lpage of handle to physical page ppage. Return 0 on
 * success. */
int emsmap(int handle, int lpage, int ppage)
{
    union REGS r;
    r.h.ah = 0x44;
    r.h.al = ppage;
    r.x.bx = lpage;
    r.x.dx = handle;
    ems(&r);
    return r.h.ah != 0;
}

/* Return the EMS version as a string, or NULL when EMS is not present. */
char *emsver(void)
{
    static char buf[8];
    union REGS r;
    r.h.ah = 0x46;
    ems(&r);
    if (r.h.ah)
        return NULL;
    snprintf(buf, sizeof buf, "%d.%d", r.h.al >> 4, r.h.al & 15);
    return buf;
}

/* Copy numbytes bytes from EMS offset emsofs to dest. Return 0 on success. */
int emsread(char *dest, unsigned emsofs, unsigned numbytes)
{
    unsigned seg = emsframe();
    const char __far *src;
    if (!seg || (unsigned long)emsofs + numbytes > 0x10000UL)
        return 1;
    src = (const char __far *)MK_FP(seg, emsofs);
    while (numbytes--)
        *dest++ = *src++;
    return 0;
}

/* Copy numbytes bytes from src to EMS offset emsofs. Return 0 on success. */
int emswrite(char *src, unsigned emsofs, unsigned numbytes)
{
    unsigned seg = emsframe();
    char __far *dst;
    if (!seg || (unsigned long)emsofs + numbytes > 0x10000UL)
        return 1;
    dst = (char __far *)MK_FP(seg, emsofs);
    while (numbytes--)
        *dst++ = *src++;
    return 0;
}

#else /* POSIX: no expanded memory manager. */

/* Return 1 when an EMS driver is present. */
int emsexist(void) { return 0; }
/* Return the segment of the EMS page frame. */
unsigned emsframe(void) { return 0; }
/* Return the number of free EMS pages. */
unsigned emsfree(void) { return 0; }
/* Return the total number of EMS pages. */
unsigned emstotal(void) { return 0; }
/* Allocate numpages EMS pages. Return the handle, or -1 on error. */
int emsalloc(int numpages) { (void)numpages; return -1; }
/* Release the EMS pages of handle. Return 0 on success. */
int emsdealloc(int handle) { (void)handle; return 1; }
/* Map logical page lpage of handle to physical page ppage. Return 0 on
 * success. */
int emsmap(int handle, int lpage, int ppage) { (void)handle; (void)lpage; (void)ppage; return 1; }
/* Return the EMS version as a string, or NULL when EMS is not present. */
char *emsver(void) { return NULL; }
/* Copy numbytes bytes from EMS offset emsofs to dest. Return 0 on success. */
int emsread(char *dest, unsigned emsofs, unsigned numbytes) { (void)dest; (void)emsofs; (void)numbytes; return 1; }
/* Copy numbytes bytes from src to EMS offset emsofs. Return 0 on success. */
int emswrite(char *src, unsigned emsofs, unsigned numbytes) { (void)src; (void)emsofs; (void)numbytes; return 1; }

#endif
