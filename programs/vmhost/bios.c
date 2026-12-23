/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The BIOS a DOS program finds under DOSHOST, as D1BIOS read Windows 95's DOS
 * box (PROVISIONAL, one sample). Windows 95 ran on QEMU's SeaBIOS there, and
 * some of what D1 read is SeaBIOS's: the equipment word, the configuration
 * table, the ROM's last bytes. They are kept as read, so that a program sees
 * what it saw there.
 */
#include "bios.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define DATA_SEGMENT 0x0040U
#define ROM_SEGMENT 0xF000U
#define CONFIGURATION 0xE6F5U
#define ROM_END 0xFFF0U
#define VIDEO_ROM_SEGMENT 0xC000U

#define CARRY 0x0001U
#define UNSUPPORTED 0x86U
#define DISK_PARAMETERS 0x08U
#define HARD_DISK 0x80U
#define NO_SUCH_DISK 0x0700U

typedef struct
{
    uint8_t at;
    uint8_t size;
    uint16_t value;
} Field;

/* 40:xx as D1BIOS read it at a program's start; every other byte 0. */
/* clang-format off */
static const Field fields[] = {
    {0x00, 2, 0x03F8}, /* COM1 */
    {0x08, 2, 0x0378}, /* LPT1 */
    {0x10, 2, 0xC227}, /* the equipment word, SeaBIOS's */
    {0x13, 2, 0x0280}, /* 640 KiB */
    {0x1A, 2, 0x001E}, /* the keyboard buffer's head and tail: empty */
    {0x1C, 2, 0x001E},
    {0x49, 1, 0x03},   /* video mode 3, 80 columns, 4 KiB a page */
    {0x4A, 2, 0x0050},
    {0x4C, 2, 0x1000},
    {0x60, 2, 0x0E0F}, /* the cursor's end line 0Fh, then its start 0Eh */
    {0x63, 2, 0x03D4}, /* the CRTC's port */
    {0x75, 1, 0x01},   /* one hard disk */
    {0x80, 2, 0x001E}, /* the keyboard buffer's start and end */
    {0x82, 2, 0x003E},
    {0x84, 1, 0x18},   /* 25 rows, less one */
    {0x85, 2, 0x0010}, /* a character's height */
    {0x87, 1, 0x60},   /* the video controls and switches */
    {0x88, 1, 0xF9},
    {0x89, 1, 0x51},
    {0x8A, 1, 0x08},
    {0x96, 1, 0x10},   /* a 101-key keyboard */
};
/* clang-format on */

/* INT 15h C0h's table: its size, model FCh, submodel 0, revision 1, features (bit 4 of 74h: INT 9 calls 15h 4Fh). */
static const uint8_t configuration[] = {0x08, 0x00, 0xFC, 0x00, 0x01, 0x74, 0x40, 0x00, 0x00, 0x00};

/* F000:FFF0: INT 19h where the reset vector would be, the date, the model. */
static const uint8_t rom_end[] = {0xCD, 0x19, 0xE0, 0x00, 0xF0, '0',  '6',  '/',
                                  '2',  '3',  '/',  '9',  '9',  0x00, 0xFC, 0xBF};

/* A video ROM's signature and size at C000:0000, and a far return where its entry would be. */
static const uint8_t video_rom[] = {0x55, 0xAA, 0x4D, 0xCB};

bool bios_start(Vm *vm)
{
    for (size_t at = 0; at < sizeof(fields) / sizeof(fields[0]); at++) {
        const Field *field = &fields[at];
        uint8_t bytes[2] = {(uint8_t) (field->value & 0xFFU), (uint8_t) (field->value >> 8)};

        if (!cpu_write(vm, DATA_SEGMENT, field->at, bytes, field->size)) {
            return false;
        }
    }

    return cpu_write(vm, ROM_SEGMENT, CONFIGURATION, configuration, sizeof(configuration)) &&
           cpu_write(vm, ROM_SEGMENT, ROM_END, rom_end, sizeof(rom_end)) &&
           cpu_write(vm, VIDEO_ROM_SEGMENT, 0, video_rom, sizeof(video_rom));
}

static void set_word(uint32_t *reg, uint16_t value)
{
    *reg = (*reg & 0xFFFF0000U) | value;
}

static void set_ah(GuestRegs *regs, uint8_t value)
{
    regs->eax = (regs->eax & 0xFFFF00FFU) | ((uint32_t) value << 8);
}

static void set_carry(GuestRegs *regs, bool carry)
{
    if (carry) {
        regs->eflags |= CARRY;
    } else {
        regs->eflags &= ~(uint32_t) CARRY;
    }
}

/* INT 15h: the configuration, no extended memory past XMS's, the keyboard's intercept. */
static void system_call(GuestRegs *regs)
{
    switch ((regs->eax >> 8) & 0xFFU) {
    case 0xC0:
        regs->es = ROM_SEGMENT;
        set_word(&regs->ebx, CONFIGURATION);
        set_ah(regs, 0);
        set_carry(regs, false);
        return;
    case 0x88:
        set_word(&regs->eax, 0);
        set_carry(regs, false);
        return;
    /* The keyboard's byte is the BIOS's to take: the default sets CF (D1KEY2). */
    case 0x4F:
        set_carry(regs, true);
        return;
    default:
        set_ah(regs, UNSUPPORTED);
        set_carry(regs, true);
        return;
    }
}

/*
 * INT 13h 08h for a hard disk: an AT's answer for one it does not have. The
 * disks are their drivers', and none is there to be read by sectors, whatever
 * 40:75 counts (PROVISIONAL).
 */
static bool disk_call(GuestRegs *regs)
{
    if (((regs->eax >> 8) & 0xFFU) != DISK_PARAMETERS || (regs->edx & HARD_DISK) == 0) {
        return false;
    }
    set_word(&regs->eax, NO_SUCH_DISK);
    set_word(&regs->ecx, 0);
    set_word(&regs->edx, 0);
    set_carry(regs, true);

    return true;
}

bool bios_call(Vm *vm, uint8_t vector, GuestRegs *regs)
{
    uint16_t word = 0;

    switch (vector) {
    case 0x11:
    case 0x12:
        (void) cpu_read16(vm, DATA_SEGMENT, vector == 0x11 ? 0x10U : 0x13U, &word);
        set_word(&regs->eax, word);
        return true;
    case 0x13:
        return disk_call(regs);
    case 0x15:
        system_call(regs);
        return true;
    default:
        return false;
    }
}
