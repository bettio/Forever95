/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The IDE disk (ADR-194): the primary channel's master drive, served
 * through the block calls (forever95/block.h) as the RAM disk serves its
 * image, so what is written stays on the disk after the boot. Each request
 * is ATA programmed I/O, polled: the drive's interrupt is masked (nIEN), and
 * IRQ 14 stays shut in the PIC. The ports are the start list's grants
 * (ADR-193), reached through Microkit's x86 port calls. A component has no
 * timer (ADR-177), so every wait is a bounded count of status reads.
 *
 * The drive is looked for at the first request: a status that reads 0x00 or
 * 0xFF has nothing on the channel, and a drive that aborts IDENTIFY, or says
 * it is a packet device (a CD-ROM), is no disk; each answers
 * BLOCK_ERROR_NO_DISK. Sectors are addressed LBA28, so a disk of up to
 * 128 GiB is served whole.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/block.h"
#include "microkit.h"

/* Where the start list maps the window, and the ports it gives: their ids and first ports. */
uintptr_t block_window;
uintptr_t block_window_size;
uintptr_t ata_command_id;
uintptr_t ata_command;
uintptr_t ata_control_id;
uintptr_t ata_control;

#define REGISTER_DATA 0U
#define REGISTER_COUNT 2U
#define REGISTER_LBA_LOW 3U
#define REGISTER_LBA_MIDDLE 4U
#define REGISTER_LBA_HIGH 5U
#define REGISTER_DRIVE 6U
#define REGISTER_STATUS 7U
#define REGISTER_COMMAND 7U

#define STATUS_ERROR 0x01U
#define STATUS_DATA 0x08U
#define STATUS_FAULT 0x20U
#define STATUS_BUSY 0x80U

#define COMMAND_READ 0x20U
#define COMMAND_WRITE 0x30U
#define COMMAND_FLUSH 0xE7U
#define COMMAND_IDENTIFY 0xECU

/* The master drive, its sectors addressed as LBA. */
#define DRIVE_MASTER 0xA0U
#define DRIVE_LBA 0xE0U
/* The device control register's bit that keeps the drive from interrupting. */
#define CONTROL_NO_INTERRUPT 0x02U

/* How many status reads a wait takes at most (PROVISIONAL: ample under QEMU's TCG). */
#define WAIT_READS 4000000U

static bool looked;
static bool present;
static uint32_t sectors;

static uint8_t read_register(uint32_t which)
{
    return (uint8_t) microkit_x86_ioport_read_8((microkit_ioport) ata_command_id,
                                                ata_command + which);
}

static void write_register(uint32_t which, uint8_t value)
{
    microkit_x86_ioport_write_8((microkit_ioport) ata_command_id, ata_command + which, value);
}

/* The alternate status, read four times: the 400 ns a drive takes to say its new state. */
static uint8_t settle(void)
{
    uint8_t status = 0;

    for (int i = 0; i < 4; i++) {
        status =
            (uint8_t) microkit_x86_ioport_read_8((microkit_ioport) ata_control_id, ata_control);
    }

    return status;
}

/* The drive no longer busy, and with data to move when @p data; false for an error or no answer. */
static bool wait_for(bool data)
{
    for (uint32_t i = 0; i < WAIT_READS; i++) {
        uint8_t status = read_register(REGISTER_STATUS);

        if (status == 0xFFU) {
            return false;
        }
        if ((status & STATUS_BUSY) != 0) {
            continue;
        }
        if ((status & (STATUS_ERROR | STATUS_FAULT)) != 0) {
            return false;
        }
        if (!data || (status & STATUS_DATA) != 0) {
            return true;
        }
    }

    return false;
}

static void say_number(const char *before, uint32_t value)
{
    char digits[11];
    int at = 10;

    digits[at] = '\0';
    do {
        digits[--at] = (char) ('0' + value % 10U);
        value /= 10U;
    } while (value != 0);
    microkit_dbg_puts(before);
    microkit_dbg_puts(&digits[at]);
}

/* IDENTIFY DEVICE: whether the master is a disk, and its size in LBA28 sectors. */
static bool identify(void)
{
    uint16_t words[256];
    uint8_t status;

    microkit_x86_ioport_write_8((microkit_ioport) ata_control_id, ata_control,
                                CONTROL_NO_INTERRUPT);
    write_register(REGISTER_DRIVE, DRIVE_MASTER);
    status = settle();
    if (status == 0x00U || status == 0xFFU) {
        return false;
    }
    write_register(REGISTER_COUNT, 0);
    write_register(REGISTER_LBA_LOW, 0);
    write_register(REGISTER_LBA_MIDDLE, 0);
    write_register(REGISTER_LBA_HIGH, 0);
    write_register(REGISTER_COMMAND, COMMAND_IDENTIFY);
    if (settle() == 0x00U) {
        return false;
    }
    if (!wait_for(false) || read_register(REGISTER_LBA_MIDDLE) != 0 ||
        read_register(REGISTER_LBA_HIGH) != 0 || !wait_for(true)) {
        return false;
    }
    for (int i = 0; i < 256; i++) {
        words[i] = (uint16_t) microkit_x86_ioport_read_16((microkit_ioport) ata_command_id,
                                                          ata_command + REGISTER_DATA);
    }
    sectors = (uint32_t) words[60] | ((uint32_t) words[61] << 16);

    return sectors != 0;
}

/* Sectors moved between the window and the disk, one at a time as PIO moves them. */
static bool transfer(uint32_t label, uint32_t first, uint32_t count)
{
    uint16_t *window = (uint16_t *) block_window;

    if (!wait_for(false)) {
        return false;
    }
    write_register(REGISTER_DRIVE, (uint8_t) (DRIVE_LBA | ((first >> 24) & 0x0FU)));
    write_register(REGISTER_COUNT, (uint8_t) count);
    write_register(REGISTER_LBA_LOW, (uint8_t) first);
    write_register(REGISTER_LBA_MIDDLE, (uint8_t) (first >> 8));
    write_register(REGISTER_LBA_HIGH, (uint8_t) (first >> 16));
    write_register(REGISTER_COMMAND, label == BLOCK_WRITE ? COMMAND_WRITE : COMMAND_READ);
    for (uint32_t sector = 0; sector < count; sector++) {
        uint16_t *words = window + sector * (BLOCK_SECTOR_SIZE / 2U);

        (void) settle();
        if (!wait_for(true)) {
            return false;
        }
        for (uint32_t i = 0; i < BLOCK_SECTOR_SIZE / 2U; i++) {
            if (label == BLOCK_WRITE) {
                microkit_x86_ioport_write_16((microkit_ioport) ata_command_id,
                                             ata_command + REGISTER_DATA, words[i]);
            } else {
                words[i] = (uint16_t) microkit_x86_ioport_read_16((microkit_ioport) ata_command_id,
                                                                  ata_command + REGISTER_DATA);
            }
        }
    }
    /* A write is done when the drive is no longer busy with its last sector. */
    if (label == BLOCK_WRITE) {
        (void) settle();
        return wait_for(false);
    }

    return true;
}

static bool flush(void)
{
    write_register(REGISTER_COMMAND, COMMAND_FLUSH);
    (void) settle();

    return wait_for(false);
}

void init(void)
{
}

void notified(microkit_channel ch)
{
    (void) ch;
}

microkit_msginfo protected(microkit_channel ch, microkit_msginfo msginfo)
{
    uint32_t label = (uint32_t) microkit_msginfo_get_label(msginfo);

    (void) ch;
    if (!looked) {
        looked = true;
        present = identify();
        if (present) {
            say_number("the IDE disk: ", sectors);
            microkit_dbg_puts(" sectors\n");
        } else {
            microkit_dbg_puts("no IDE disk\n");
        }
    }
    if (label == BLOCK_INFO) {
        microkit_mr_set(0, present ? sectors : 0);
        return microkit_msginfo_new(present ? BLOCK_OK : BLOCK_ERROR_NO_DISK, 1);
    }
    if (label == BLOCK_SYNC) {
        if (!present) {
            return microkit_msginfo_new(BLOCK_ERROR_NO_DISK, 0);
        }
        return microkit_msginfo_new(flush() ? BLOCK_OK : BLOCK_ERROR_IO, 0);
    }
    if ((label != BLOCK_READ && label != BLOCK_WRITE) || microkit_msginfo_get_count(msginfo) != 2 ||
        block_window_size < BLOCK_WINDOW_SIZE) {
        return microkit_msginfo_new(BLOCK_ERROR_REQUEST, 0);
    }
    if (!present) {
        return microkit_msginfo_new(BLOCK_ERROR_NO_DISK, 0);
    }

    uint32_t first = (uint32_t) microkit_mr_get(0);
    uint32_t count = (uint32_t) microkit_mr_get(1);

    if (count == 0 || count > BLOCK_WINDOW_SECTORS) {
        return microkit_msginfo_new(BLOCK_ERROR_REQUEST, 0);
    }
    if (first >= sectors || count > sectors - first) {
        return microkit_msginfo_new(BLOCK_ERROR_RANGE, 0);
    }

    return microkit_msginfo_new(transfer(label, first, count) ? BLOCK_OK : BLOCK_ERROR_IO, 0);
}
