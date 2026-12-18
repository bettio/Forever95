/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Every DOS call our 16-bit DOS programs make, each in one place, and the
 * two steps beside them that need the processor itself: whether it runs DOS
 * in virtual 8086 mode, and a character out of COM1.
 */

#include "dos16.h"

#include <stdbool.h>
#include <stdint.h>

#define COM1 0x3F8U
#define COM1_STATUS 0x3FDU
#define COM1_READY 0x20U
#define COM1_TRIES 0x10000U

uint32_t dos16_segment(void)
{
    uint16_t segment;

    __asm__("movw %%ds, %0" : "=r"(segment));

    return segment;
}

uint32_t dos16_psp_word(uint32_t offset)
{
    uint16_t value;

    __asm__ volatile("movw (%1), %0" : "=r"(value) : "r"(offset) : "memory");

    return value;
}

uint32_t dos16_version(void)
{
    uint32_t ax;

    __asm__ volatile("int $0x21" : "=a"(ax) : "a"(0x3000U) : "ebx", "ecx", "cc");

    return ax & 0xFFFFU;
}

bool dos16_open(const char *path, uint32_t *handle)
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

bool dos16_read(uint32_t handle, void *buffer, uint32_t size, uint32_t *done)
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

bool dos16_seek(uint32_t handle, uint32_t offset, uint32_t whence, uint32_t *position)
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

void dos16_close(uint32_t handle)
{
    uint32_t ax;

    __asm__ volatile("int $0x21" : "=a"(ax) : "a"(0x3E00U), "b"(handle) : "cc", "memory");
}

bool dos16_delete(const char *path)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x21" : "=@ccc"(failed), "=a"(ax) : "a"(0x4100U), "d"(path) : "memory");

    return !failed;
}

void dos16_write(uint32_t handle, const char *text, uint32_t length)
{
    uint32_t ax;

    __asm__ volatile("int $0x21"
                     : "=a"(ax)
                     : "a"(0x4000U), "b"(handle), "c"(length), "d"(text)
                     : "cc", "memory");
}

/* The program's block starts at its PSP, which is its own segment: ES already holds it. */
bool dos16_resize(uint32_t paragraphs)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x21"
                     : "=@ccc"(failed), "=a"(ax)
                     : "a"(0x4A00U), "b"(paragraphs)
                     : "memory");

    return !failed;
}

void dos16_flush(void)
{
    uint32_t ax;

    __asm__ volatile("int $0x21" : "=a"(ax) : "a"(0x0D00U) : "cc", "memory");
}

/*
 * SMARTDRV keeps writes back in XMS memory, which the kernel is about to
 * overwrite: INT 2Fh AX=4A10h BX=0001h has it write them now. Without it the
 * call answers nothing and changes nothing.
 */
void dos16_commit_caches(void)
{
    uint32_t ax;
    uint32_t bx = 0x0001U;

    __asm__ volatile("int $0x2F"
                     : "=a"(ax), "+b"(bx)
                     : "a"(0x4A10U)
                     : "ecx", "edx", "cc", "memory");
}

uint32_t dos16_exit_code(void)
{
    uint32_t ax;

    __asm__ volatile("int $0x21" : "=a"(ax) : "a"(0x4D00U) : "cc");

    return ax & 0xFFFFU;
}

/* The machine status word's protection bit, set in real mode's look-alike: virtual 8086 mode. */
bool dos16_virtual_8086(void)
{
    uint16_t status;

    __asm__ volatile("smsw %0" : "=r"(status));

    return (status & 1U) != 0;
}

void dos16_serial_put(char c)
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
