/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Every call F95 makes into the BIOS, the XMS driver and the VBE BIOS, each
 * in one place; its DOS calls are the runtime's (programs/dos16). Built with
 * -m16: a pointer is an offset in F95's one segment, which DS, ES and SS all
 * hold, so a buffer passed in DX, SI or DI is where the BIOS looks for it.
 */

#include "f95_real.h"

#include <stdbool.h>
#include <stdint.h>

#define SMAP 0x534D4150U
#define VBE_OK 0x004FU
#define VBE_LINEAR_FRAMEBUFFER 0x4000U

bool f95_bios_memory_map(uint32_t *cursor, uint8_t entry[24], uint32_t *size)
{
    uint32_t eax;
    uint32_t ebx = *cursor;
    uint32_t ecx = 24;
    uint32_t edx = SMAP;
    bool failed;

    __asm__ volatile("int $0x15"
                     : "=@ccc"(failed), "=a"(eax), "+b"(ebx), "+c"(ecx), "+d"(edx)
                     : "a"(0xE820U), "D"(entry)
                     : "memory");
    if (failed || eax != SMAP) {
        return false;
    }
    *cursor = ebx;
    *size = ecx;

    return true;
}

bool f95_bios_move(uint8_t table[48], uint32_t words)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x15"
                     : "=@ccc"(failed), "=a"(ax)
                     : "a"(0x8700U), "c"(words), "S"(table)
                     : "memory");

    return !failed && (ax & 0xFF00U) == 0;
}

bool f95_bios_a20(void)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x15" : "=@ccc"(failed), "=a"(ax) : "a"(0x2401U) : "memory");

    return !failed && (ax & 0xFF00U) == 0;
}

/* The fast gate: bit 1 opens A20, and bit 0, which would reset the machine, stays clear. */
void f95_port_92_a20(void)
{
    uint8_t value;

    __asm__ volatile("inb $0x92, %0" : "=a"(value));
    value = (uint8_t) ((value | 0x02U) & ~0x01U);
    __asm__ volatile("outb %0, $0x92" : : "a"(value));
}

bool f95_xms_find(void)
{
    uint32_t ax;
    uint16_t segment;
    uint32_t offset;

    __asm__ volatile("int $0x2F" : "=a"(ax) : "a"(0x4300U) : "cc");
    if ((ax & 0xFFU) != 0x80U) {
        return false;
    }
    __asm__ volatile("pushw %%es\n\t"
                     "int $0x2F\n\t"
                     "movw %%es, %0\n\t"
                     "popw %%es"
                     : "=&r"(segment), "=b"(offset)
                     : "a"(0x4310U)
                     : "cc", "memory");
    f95_xms_entry = ((uint32_t) segment << 16) | (offset & 0xFFFFU);

    return true;
}

/*
 * Some video BIOSes of the time did not keep BP across INT 10h, and -m16
 * code may use EBP: these calls keep it themselves.
 */
bool f95_vbe_controller(uint8_t info[512])
{
    uint32_t ax;

    info[0] = 'V';
    info[1] = 'B';
    info[2] = 'E';
    info[3] = '2';
    __asm__ volatile("pushl %%ebp\n\t"
                     "int $0x10\n\t"
                     "popl %%ebp"
                     : "=a"(ax)
                     : "a"(0x4F00U), "D"(info)
                     : "ebx", "ecx", "edx", "esi", "cc", "memory");

    return (ax & 0xFFFFU) == VBE_OK;
}

bool f95_vbe_mode(uint32_t mode, uint8_t info[256])
{
    uint32_t ax;

    __asm__ volatile("pushl %%ebp\n\t"
                     "int $0x10\n\t"
                     "popl %%ebp"
                     : "=a"(ax)
                     : "a"(0x4F01U), "c"(mode), "D"(info)
                     : "ebx", "edx", "esi", "cc", "memory");

    return (ax & 0xFFFFU) == VBE_OK;
}

bool f95_vbe_set(uint32_t mode)
{
    uint32_t ax;

    __asm__ volatile("pushl %%ebp\n\t"
                     "int $0x10\n\t"
                     "popl %%ebp"
                     : "=a"(ax)
                     : "a"(0x4F02U), "b"(mode | VBE_LINEAR_FRAMEBUFFER)
                     : "ecx", "edx", "esi", "edi", "cc", "memory");

    return (ax & 0xFFFFU) == VBE_OK;
}
