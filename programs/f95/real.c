/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Every call F95 makes into DOS, the BIOS, the XMS driver and the VBE BIOS,
 * each in one place. Built with -m16: a pointer is an offset in F95's one
 * segment, which DS, ES and SS all hold, so a buffer passed in DX, SI or DI
 * is where DOS and the BIOS look for it.
 */

#include "f95_real.h"

#include <stdbool.h>
#include <stdint.h>

#define SMAP 0x534D4150U
#define VBE_OK 0x004FU
#define VBE_LINEAR_FRAMEBUFFER 0x4000U
#define COM1 0x3F8U
#define COM1_STATUS 0x3FDU
#define COM1_READY 0x20U
#define COM1_TRIES 0x10000U

uint32_t f95_segment(void)
{
    uint16_t segment;

    __asm__("movw %%ds, %0" : "=r"(segment));

    return segment;
}

uint32_t f95_dos_version(void)
{
    uint32_t ax;

    __asm__ volatile("int $0x21" : "=a"(ax) : "a"(0x3000U) : "ebx", "ecx", "cc");

    return ax & 0xFFFFU;
}

bool f95_dos_open(const char *path, uint32_t *handle)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x21" : "=@ccc"(failed), "=a"(ax) : "a"(0x3D00U), "d"(path) : "memory");
    if (failed) {
        return false;
    }
    *handle = ax & 0xFFFFU;

    return true;
}

bool f95_dos_read(uint32_t handle, void *buffer, uint32_t size, uint32_t *done)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x21"
                     : "=@ccc"(failed), "=a"(ax)
                     : "a"(0x3F00U), "b"(handle), "c"(size), "d"(buffer)
                     : "memory");
    if (failed) {
        return false;
    }
    *done = ax & 0xFFFFU;

    return true;
}

bool f95_dos_seek(uint32_t handle, uint32_t offset, uint32_t whence, uint32_t *position)
{
    uint32_t ax;
    uint32_t dx = offset & 0xFFFFU;
    bool failed;

    __asm__ volatile("int $0x21"
                     : "=@ccc"(failed), "=a"(ax), "+d"(dx)
                     : "a"(0x4200U | whence), "b"(handle), "c"(offset >> 16)
                     : "memory");
    if (failed) {
        return false;
    }
    *position = ((dx & 0xFFFFU) << 16) | (ax & 0xFFFFU);

    return true;
}

void f95_dos_close(uint32_t handle)
{
    uint32_t ax;

    __asm__ volatile("int $0x21" : "=a"(ax) : "a"(0x3E00U), "b"(handle) : "cc", "memory");
}

bool f95_dos_delete(const char *path)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x21" : "=@ccc"(failed), "=a"(ax) : "a"(0x4100U), "d"(path) : "memory");

    return !failed;
}

void f95_dos_write(uint32_t handle, const char *text, uint32_t length)
{
    uint32_t ax;

    __asm__ volatile("int $0x21"
                     : "=a"(ax)
                     : "a"(0x4000U), "b"(handle), "c"(length), "d"(text)
                     : "cc", "memory");
}

/* A .COM program's block starts at its PSP, which is its own segment: ES already holds it. */
bool f95_dos_resize(uint32_t paragraphs)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x21"
                     : "=@ccc"(failed), "=a"(ax)
                     : "a"(0x4A00U), "b"(paragraphs)
                     : "memory");

    return !failed;
}

void f95_dos_flush(void)
{
    uint32_t ax;

    __asm__ volatile("int $0x21" : "=a"(ax) : "a"(0x0D00U) : "cc", "memory");
}

/*
 * SMARTDRV keeps writes back in XMS memory, which the kernel is about to
 * overwrite: INT 2Fh AX=4A10h BX=0001h has it write them now. Without it the
 * call answers nothing and changes nothing.
 */
void f95_dos_commit_caches(void)
{
    uint32_t ax;
    uint32_t bx = 0x0001U;

    __asm__ volatile("int $0x2F"
                     : "=a"(ax), "+b"(bx)
                     : "a"(0x4A10U)
                     : "ecx", "edx", "cc", "memory");
}

uint32_t f95_dos_exit_code(void)
{
    uint32_t ax;

    __asm__ volatile("int $0x21" : "=a"(ax) : "a"(0x4D00U) : "cc");

    return ax & 0xFFFFU;
}

/* The machine status word's protection bit, set in real mode's look-alike: virtual 8086 mode. */
bool f95_virtual_8086(void)
{
    uint16_t status;

    __asm__ volatile("smsw %0" : "=r"(status));

    return (status & 1U) != 0;
}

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

void f95_serial_put(char c)
{
    for (uint32_t tries = 0; tries < COM1_TRIES; tries++) {
        uint8_t status;

        __asm__ volatile("inb %1, %0" : "=a"(status) : "d"((uint16_t) COM1_STATUS));
        if ((status & COM1_READY) != 0) {
            break;
        }
    }
    __asm__ volatile("outb %0, %1" : : "a"(c), "d"((uint16_t) COM1));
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
