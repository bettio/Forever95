/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Every DOS call our 16-bit DOS programs make, each in one place; the BIOS's
 * keyboard, disks and text screen, and the CD extender's list of drives; and
 * the two steps that need the processor itself: whether it runs DOS in
 * virtual 8086 mode, and a character out of COM1.
 */

#include "dos16.h"

#include <stdbool.h>
#include <stdint.h>

#define COM1 0x3F8U
#define COM1_STATUS 0x3FDU
#define COM1_READY 0x20U
#define COM1_TRIES 0x10000U
/* The DTA's fields: what DOS found, in the record a search keeps. */
#define DTA_ATTRIBUTES 0x15U
#define DTA_TIME 0x16U
#define DTA_DATE 0x18U
#define DTA_SIZE 0x1AU
#define DTA_NAME 0x1EU
/* A write that takes more than DOS does in one call goes in pieces of this many bytes. */
#define WRITE_PIECE 0x8000U
#define CURSOR_HIDDEN 0x2000U
#define CURSOR_UNDERLINE 0x0607U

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

uint32_t dos16_oem(void)
{
    uint32_t ax;
    uint32_t bx;

    __asm__ volatile("int $0x21" : "=a"(ax), "=b"(bx) : "a"(0x3000U) : "ecx", "cc");

    return (bx >> 8) & 0xFFU;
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

bool dos16_create(const char *path, uint32_t *handle)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x21"
                     : "=@ccc"(failed), "=a"(ax)
                     : "a"(0x3C00U), "c"(0U), "d"(path)
                     : "memory");
    if (failed) {
        return false;
    }
    *handle = ax & 0xFFFFU;

    return true;
}

bool dos16_write_file(uint32_t handle, const void *data, uint32_t length)
{
    const char *at = data;

    while (length > 0) {
        uint32_t piece = length < WRITE_PIECE ? length : WRITE_PIECE;
        uint32_t ax;
        bool failed;

        __asm__ volatile("int $0x21"
                         : "=@ccc"(failed), "=a"(ax)
                         : "a"(0x4000U), "b"(handle), "c"(piece), "d"(at)
                         : "memory");
        /* Fewer bytes than asked means the disk is full. */
        if (failed || (ax & 0xFFFFU) != piece) {
            return false;
        }
        at += piece;
        length -= piece;
    }

    return true;
}

/* DS:DX the old name, ES:DI the new: both in the one segment. */
bool dos16_rename(const char *from, const char *to)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x21"
                     : "=@ccc"(failed), "=a"(ax)
                     : "a"(0x5600U), "d"(from), "D"(to)
                     : "memory");

    return !failed;
}

bool dos16_mkdir(const char *path)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x21" : "=@ccc"(failed), "=a"(ax) : "a"(0x3900U), "d"(path) : "memory");

    return !failed;
}

bool dos16_attributes(const char *path, uint32_t *attributes)
{
    uint32_t ax;
    uint32_t cx;
    bool failed;

    __asm__ volatile("int $0x21"
                     : "=@ccc"(failed), "=a"(ax), "=c"(cx)
                     : "a"(0x4300U), "d"(path)
                     : "memory");
    if (failed) {
        return false;
    }
    *attributes = cx & 0xFFFFU;

    return true;
}

bool dos16_set_attributes(const char *path, uint32_t attributes)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x21"
                     : "=@ccc"(failed), "=a"(ax)
                     : "a"(0x4301U), "c"(attributes), "d"(path)
                     : "memory");

    return !failed;
}

bool dos16_set_time(uint32_t handle, uint32_t time, uint32_t date)
{
    uint32_t ax;
    bool failed;

    __asm__ volatile("int $0x21"
                     : "=@ccc"(failed), "=a"(ax)
                     : "a"(0x5701U), "b"(handle), "c"(time), "d"(date)
                     : "memory");

    return !failed;
}

/*
 * Drive 1 is A:, 3 is C:. DOS answers with 16-bit fields, so a drive past
 * 2 GB says 2 GB, which is more than any of our checks asks for.
 */
bool dos16_free_space(uint32_t drive, uint32_t *bytes)
{
    uint32_t ax;
    uint32_t bx;
    uint32_t cx;
    uint32_t dx = drive;

    __asm__ volatile("int $0x21" : "=a"(ax), "=b"(bx), "=c"(cx), "+d"(dx) : "a"(0x3600U) : "cc");
    if ((ax & 0xFFFFU) == 0xFFFFU) {
        return false;
    }
    *bytes = (ax & 0xFFFFU) * (bx & 0xFFFFU) * (cx & 0xFFFFU);

    return true;
}

static void set_dta(Dos16Find *find)
{
    uint32_t ax;

    __asm__ volatile("int $0x21" : "=a"(ax) : "a"(0x1A00U), "d"(find->dta) : "cc", "memory");
}

/* The record is DOS's: set again before each step, since EXEC and other programs move it. */
bool dos16_find_first(const char *pattern, uint32_t attributes, Dos16Find *find)
{
    uint32_t ax;
    bool failed;

    set_dta(find);
    __asm__ volatile("int $0x21"
                     : "=@ccc"(failed), "=a"(ax)
                     : "a"(0x4E00U), "c"(attributes), "d"(pattern)
                     : "memory");

    return !failed;
}

bool dos16_find_next(Dos16Find *find)
{
    uint32_t ax;
    bool failed;

    set_dta(find);
    __asm__ volatile("int $0x21" : "=@ccc"(failed), "=a"(ax) : "a"(0x4F00U) : "memory");

    return !failed;
}

const char *dos16_find_name(const Dos16Find *find)
{
    return (const char *) find->dta + DTA_NAME;
}

uint32_t dos16_find_size(const Dos16Find *find)
{
    const uint8_t *at = find->dta + DTA_SIZE;

    return (uint32_t) at[0] | ((uint32_t) at[1] << 8) | ((uint32_t) at[2] << 16) |
           ((uint32_t) at[3] << 24);
}

uint32_t dos16_find_attributes(const Dos16Find *find)
{
    return find->dta[DTA_ATTRIBUTES];
}

uint32_t dos16_find_time(const Dos16Find *find)
{
    return (uint32_t) find->dta[DTA_TIME] | ((uint32_t) find->dta[DTA_TIME + 1] << 8);
}

uint32_t dos16_find_date(const Dos16Find *find)
{
    return (uint32_t) find->dta[DTA_DATE] | ((uint32_t) find->dta[DTA_DATE + 1] << 8);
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

/*
 * Whether Windows runs DOS: INT 2Fh AX=1600h answers the version of Windows'
 * enhanced mode in AL, or 01h or FFh for Windows/386 2.x, and leaves 00h or
 * 80h without it.
 */
bool dos16_windows_runs(void)
{
    uint32_t ax;

    __asm__ volatile("int $0x2F" : "=a"(ax) : "a"(0x1600U) : "ebx", "ecx", "edx", "cc", "memory");
    ax &= 0xFFU;

    return ax != 0x00U && ax != 0x80U;
}

/*
 * Whether a VCPI server answers, the interface through which a memory manager
 * that runs DOS in virtual 8086 mode lets a program take protected mode: INT
 * 67h AX=DE00h leaves AH 0. INT 67h is called only if its vector is set.
 */
bool dos16_vcpi(void)
{
    uint32_t vector = 0;
    uint32_t ax;

    dos16_far_read(0x67U * 4U, &vector, sizeof(vector));
    if (vector == 0) {
        return false;
    }
    __asm__ volatile("int $0x67" : "=a"(ax) : "a"(0xDE00U) : "ebx", "ecx", "edx", "cc", "memory");

    return (ax & 0xFF00U) == 0;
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

uint32_t dos16_key(void)
{
    uint32_t ax;

    __asm__ volatile("int $0x16" : "=a"(ax) : "a"(0x0000U) : "cc");

    return ax & 0xFFFFU;
}

/* Keys typed before a question are not its answer. */
void dos16_keys_drop(void)
{
    for (;;) {
        uint32_t ax;
        bool none;

        __asm__ volatile("int $0x16" : "=@ccz"(none), "=a"(ax) : "a"(0x0100U));
        if (none) {
            return;
        }
        (void) dos16_key();
    }
}

/* The BIOS's count of hard disks; INT 13h AH=08h may point ES:DI at a table, so ES is kept. */
uint32_t dos16_hard_disks(void)
{
    uint32_t ax;
    uint32_t dx = 0x0080U;
    bool failed;

    __asm__ volatile("pushw %%es\n\t"
                     "int $0x13\n\t"
                     "popw %%es"
                     : "=@ccc"(failed), "=a"(ax), "+d"(dx)
                     : "a"(0x0800U)
                     : "ebx", "ecx", "edi", "memory");

    return failed ? 0 : dx & 0xFFU;
}

/* The CD extender's drives: how many, and the first one's letter, 0 for A:. */
bool dos16_cd_drives(uint32_t *count, uint32_t *first)
{
    uint32_t ax;
    uint32_t bx = 0;
    uint32_t cx = 0;

    __asm__ volatile("int $0x2F" : "=a"(ax), "+b"(bx), "+c"(cx) : "a"(0x1500U) : "edx", "cc");
    *count = bx & 0xFFFFU;
    *first = cx & 0xFFFFU;

    return *count != 0;
}

/*
 * Some video BIOSes of the time did not keep BP across INT 10h, and -m16
 * code may use EBP: these calls keep it themselves.
 */
void dos16_video_text_mode(void)
{
    uint32_t ax;

    __asm__ volatile("pushl %%ebp\n\t"
                     "int $0x10\n\t"
                     "popl %%ebp"
                     : "=a"(ax)
                     : "a"(0x0003U)
                     : "ebx", "ecx", "edx", "esi", "edi", "cc", "memory");
}

void dos16_cursor_at(uint32_t row, uint32_t column)
{
    uint32_t ax;

    __asm__ volatile("pushl %%ebp\n\t"
                     "int $0x10\n\t"
                     "popl %%ebp"
                     : "=a"(ax)
                     : "a"(0x0200U), "b"(0U), "d"((row << 8) | column)
                     : "ecx", "esi", "edi", "cc", "memory");
}

void dos16_cursor_shown(bool shown)
{
    uint32_t ax;

    __asm__ volatile("pushl %%ebp\n\t"
                     "int $0x10\n\t"
                     "popl %%ebp"
                     : "=a"(ax)
                     : "a"(0x0100U), "c"(shown ? CURSOR_UNDERLINE : CURSOR_HIDDEN)
                     : "ebx", "edx", "esi", "edi", "cc", "memory");
}
