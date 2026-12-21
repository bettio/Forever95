/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The IDE disks of one channel (ADR-194, ADR-195): its master drive on
 * channel 0 and its slave drive on channel 1, each served through the block
 * calls (forever95/block.h) as the RAM disk serves its image, so what is
 * written stays on the disk after the boot. The two drives share the
 * channel's registers, which only one component may be given, so one
 * component serves both, a request at a time. Each request is ATA
 * programmed I/O, and the driver sleeps until the channel's interrupt says
 * the drive is ready for the next block, or done (ADR-573): it waits for its
 * line inside the protected call (ADR-572), so the processor runs whatever
 * else can while the drive works. The ports and the line are the start
 * list's grants (ADR-193, ADR-380). Looking for a drive is polled, with the
 * drive's interrupt masked (nIEN), and so are the few waits for a drive to
 * take a command: a bounded count of status reads.
 *
 * A drive is looked for at its first request: a status that reads 0x00 or
 * 0xFF has nothing there, and a drive that aborts IDENTIFY, or says it is a
 * packet device (a CD-ROM), is no disk; each answers BLOCK_ERROR_NO_DISK.
 * Sectors are addressed LBA28, so a disk of up to 128 GiB is served whole.
 *
 * A drive that can is put in multiple mode at its first request (SET
 * MULTIPLE MODE, to the most IDENTIFY says it moves at a time), and read and
 * written by READ and WRITE MULTIPLE: one wait and one string transfer for
 * each block of up to that many sectors, where READ and WRITE SECTORS take a
 * wait and 256 word accesses for each sector. On a virtualised machine every
 * port access is an exit to the emulator, and QEMU fetches a READ SECTORS
 * command's sectors a request at a time, polled for each.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/block.h"
#include "forever95/wait_channel.h"
#include "microkit.h"

/*
 * Where the start list maps the master's window and the slave's, and the
 * ports it gives: their ids and first ports. A list that serves one drive
 * maps only its window.
 */
uintptr_t block_window;
uintptr_t block_window_size;
uintptr_t slave_window;
uintptr_t slave_window_size;
uintptr_t ata_command_id;
uintptr_t ata_command;
uintptr_t ata_control_id;
uintptr_t ata_control;
/* The channel's interrupt, its id as the start list wrote it. */
uintptr_t ata_irq;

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
#define COMMAND_READ_MULTIPLE 0xC4U
#define COMMAND_WRITE_MULTIPLE 0xC5U
#define COMMAND_SET_MULTIPLE 0xC6U
#define COMMAND_FLUSH 0xE7U
#define COMMAND_IDENTIFY 0xECU

/* IDENTIFY's word whose low byte is the most sectors READ and WRITE MULTIPLE move at a time. */
#define IDENTIFY_MULTIPLE 47

/* The drive register's value for the master, its bit for the slave, and LBA addressing. */
#define DRIVE_MASTER 0xA0U
#define DRIVE_SLAVE_BIT 0x10U
#define DRIVE_LBA 0xE0U

/* Which drive a channel serves: the master on 0, the slave on 1. */
#define MASTER_CHANNEL 0U
#define SLAVE_CHANNEL 1U
#define DRIVES 2U
/* The device control register's bit that keeps the drive from interrupting. */
#define CONTROL_NO_INTERRUPT 0x02U

/* How many status reads a wait takes at most (PROVISIONAL: ample under QEMU's TCG). */
#define WAIT_READS 4000000U

/*
 * How long a drive may take to interrupt, and how many times a notification
 * may come while the drive still says it is busy (one left from before, or
 * another device's on a shared line), before the request fails (PROVISIONAL:
 * a drive spinning up takes seconds).
 */
#define INTERRUPT_MS 10000U
#define INTERRUPT_TRIES 64U
/* The device control register's software reset, held while the drives start again. */
#define CONTROL_RESET 0x04U

typedef struct
{
    bool looked;
    /* Said once, though a reset has it looked for again. */
    bool told;
    bool present;
    uint32_t sectors;
    /* The sectors moved at a time: the multiple mode set, or 1 for none. */
    uint32_t block;
} Drive;

static Drive drives[DRIVES];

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

/*
 * The drive no longer busy, by its interrupt: its status read, which takes
 * the drive's interrupt back, before the line is acknowledged, so an edge
 * that comes after is kept by the controller until then. A notification
 * that finds the drive still busy is waited past. False for an error, or
 * for the time passing with the drive busy.
 */
static bool wait_interrupt(uint8_t *status_out)
{
    for (uint32_t i = 0; i < INTERRUPT_TRIES; i++) {
        bool came = forever95_wait_channel((unsigned int) ata_irq, INTERRUPT_MS);
        uint8_t status = read_register(REGISTER_STATUS);

        if (came) {
            microkit_irq_ack((microkit_channel) ata_irq);
        }
        if (status == 0xFFU) {
            return false;
        }
        if ((status & STATUS_BUSY) == 0) {
            *status_out = status;
            return (status & (STATUS_ERROR | STATUS_FAULT)) == 0;
        }
        if (!came) {
            return false;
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

/* The drive register's value for a drive, with an LBA's top bits for a transfer. */
static uint8_t drive_select(uint32_t drive, uint8_t base)
{
    return (uint8_t) (base | (drive == SLAVE_CHANNEL ? DRIVE_SLAVE_BIT : 0U));
}

/*
 * IDENTIFY DEVICE: whether a drive is a disk, its size in LBA28 sectors and
 * the most sectors it moves at a time in multiple mode (0 for none).
 */
static bool identify(uint32_t drive, uint32_t *sectors_out, uint32_t *multiple_out)
{
    uint16_t words[256];
    uint8_t status;

    microkit_x86_ioport_write_8((microkit_ioport) ata_control_id, ata_control,
                                CONTROL_NO_INTERRUPT);
    write_register(REGISTER_DRIVE, drive_select(drive, DRIVE_MASTER));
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
    microkit_x86_ioport_read_16_rep((microkit_ioport) ata_command_id, ata_command + REGISTER_DATA,
                                    words, 256);
    *sectors_out = (uint32_t) words[60] | ((uint32_t) words[61] << 16);
    *multiple_out = words[IDENTIFY_MULTIPLE] & 0xFFU;

    return *sectors_out != 0;
}

/* SET MULTIPLE MODE to @p most sectors at a time; 1, a sector at a time, where it fails. */
static uint32_t set_multiple(uint32_t drive, uint32_t most)
{
    if (most <= 1U) {
        return 1U;
    }
    write_register(REGISTER_DRIVE, drive_select(drive, DRIVE_LBA));
    (void) settle();
    if (!wait_for(false)) {
        return 1U;
    }
    write_register(REGISTER_COUNT, (uint8_t) most);
    write_register(REGISTER_COMMAND, COMMAND_SET_MULTIPLE);
    (void) settle();

    return wait_for(false) ? most : 1U;
}

/*
 * Sectors moved between a drive's window and the drive, a block at a time as
 * its multiple mode moves them, the last block what is left. The drive is
 * selected first, then waited for: the status read before the select would
 * be the other drive's.
 */
static bool transfer(uint32_t drive, uint16_t *window, uint32_t label, uint32_t first,
                     uint32_t count)
{
    uint32_t block = drives[drive].block;
    bool write = label == BLOCK_WRITE;
    uint8_t command = block > 1U ? (write ? COMMAND_WRITE_MULTIPLE : COMMAND_READ_MULTIPLE)
                                 : (write ? COMMAND_WRITE : COMMAND_READ);

    write_register(REGISTER_DRIVE,
                   drive_select(drive, (uint8_t) (DRIVE_LBA | ((first >> 24) & 0x0FU))));
    (void) settle();
    if (!wait_for(false)) {
        return false;
    }
    write_register(REGISTER_COUNT, (uint8_t) count);
    write_register(REGISTER_LBA_LOW, (uint8_t) first);
    write_register(REGISTER_LBA_MIDDLE, (uint8_t) (first >> 8));
    write_register(REGISTER_LBA_HIGH, (uint8_t) (first >> 16));
    write_register(REGISTER_COMMAND, command);
    for (uint32_t sector = 0; sector < count; sector += block) {
        uint32_t sectors = count - sector < block ? count - sector : block;
        uint16_t *words = window + sector * (BLOCK_SECTOR_SIZE / 2U);
        uint32_t many = sectors * (BLOCK_SECTOR_SIZE / 2U);
        uint8_t status;

        /*
         * A read's every block comes with an interrupt; a write's first block
         * is asked for without one, and each next one with the interrupt that
         * says the last was taken.
         */
        (void) settle();
        if (write && sector == 0 ? !wait_for(true)
                                 : !wait_interrupt(&status) || (status & STATUS_DATA) == 0) {
            return false;
        }
        if (write) {
            microkit_x86_ioport_write_16_rep((microkit_ioport) ata_command_id,
                                             ata_command + REGISTER_DATA, words, many);
        } else {
            microkit_x86_ioport_read_16_rep((microkit_ioport) ata_command_id,
                                            ata_command + REGISTER_DATA, words, many);
        }
    }

    /* A write is done when the interrupt after its last block says the drive took it. */
    uint8_t status;

    return !write || wait_interrupt(&status);
}

static bool flush(uint32_t drive)
{
    uint8_t status;

    write_register(REGISTER_DRIVE, drive_select(drive, DRIVE_LBA));
    (void) settle();
    if (!wait_for(false)) {
        return false;
    }
    write_register(REGISTER_COMMAND, COMMAND_FLUSH);

    return wait_interrupt(&status);
}

/*
 * The channel's drives started again (SRST), after a request the drive did
 * not finish in time: each is looked for again at its next request, since a
 * reset takes a drive out of multiple mode.
 */
static void reset_channel(void)
{
    microkit_x86_ioport_write_8((microkit_ioport) ata_control_id, ata_control,
                                CONTROL_RESET | CONTROL_NO_INTERRUPT);
    (void) settle();
    microkit_x86_ioport_write_8((microkit_ioport) ata_control_id, ata_control,
                                CONTROL_NO_INTERRUPT);
    (void) settle();
    (void) wait_for(false);
    for (uint32_t drive = 0; drive < DRIVES; drive++) {
        drives[drive].looked = false;
    }
}

void init(void)
{
}

void notified(microkit_channel ch)
{
    (void) ch;
}

/* A drive looked for once, at its first request, and said so. */
static void look_for(uint32_t drive)
{
    Drive *found = &drives[drive];
    uint32_t multiple = 0;

    if (found->looked) {
        return;
    }
    found->looked = true;
    found->present = identify(drive, &found->sectors, &multiple);
    if (found->present) {
        found->block = set_multiple(drive, multiple);
    }
    /* From here on the drives interrupt; identify() masked them while it polled. */
    microkit_x86_ioport_write_8((microkit_ioport) ata_control_id, ata_control, 0);
    if (found->told) {
        return;
    }
    found->told = true;
    if (found->present) {
        say_number(drive == SLAVE_CHANNEL ? "the second IDE disk: " : "the IDE disk: ",
                   found->sectors);
        say_number(" sectors, ", found->block);
        microkit_dbg_puts(" at a time, by interrupts\n");
    } else {
        microkit_dbg_puts(drive == SLAVE_CHANNEL ? "no second IDE disk\n" : "no IDE disk\n");
    }
}

microkit_msginfo protected(microkit_channel ch, microkit_msginfo msginfo)
{
    uint32_t label = (uint32_t) microkit_msginfo_get_label(msginfo);
    uint32_t drive = (uint32_t) ch;

    if (drive != MASTER_CHANNEL && drive != SLAVE_CHANNEL) {
        return microkit_msginfo_new(BLOCK_ERROR_REQUEST, 0);
    }

    uintptr_t window = drive == SLAVE_CHANNEL ? slave_window : block_window;
    uintptr_t window_size = drive == SLAVE_CHANNEL ? slave_window_size : block_window_size;
    const Drive *served = &drives[drive];

    look_for(drive);
    if (label == BLOCK_INFO) {
        microkit_mr_set(0, served->present ? served->sectors : 0);
        microkit_mr_set(1, BLOCK_SECTOR_SIZE);
        return microkit_msginfo_new(served->present ? BLOCK_OK : BLOCK_ERROR_NO_DISK, 2);
    }
    if (label == BLOCK_SYNC) {
        if (!served->present) {
            return microkit_msginfo_new(BLOCK_ERROR_NO_DISK, 0);
        }
        if (!flush(drive)) {
            reset_channel();
            return microkit_msginfo_new(BLOCK_ERROR_IO, 0);
        }
        return microkit_msginfo_new(BLOCK_OK, 0);
    }
    if ((label != BLOCK_READ && label != BLOCK_WRITE) || microkit_msginfo_get_count(msginfo) != 2 ||
        window_size < BLOCK_WINDOW_SIZE) {
        return microkit_msginfo_new(BLOCK_ERROR_REQUEST, 0);
    }
    if (!served->present) {
        return microkit_msginfo_new(BLOCK_ERROR_NO_DISK, 0);
    }

    uint32_t first = (uint32_t) microkit_mr_get(0);
    uint32_t count = (uint32_t) microkit_mr_get(1);

    if (count == 0 || count > BLOCK_WINDOW_SECTORS) {
        return microkit_msginfo_new(BLOCK_ERROR_REQUEST, 0);
    }
    if (first >= served->sectors || count > served->sectors - first) {
        return microkit_msginfo_new(BLOCK_ERROR_RANGE, 0);
    }

    if (!transfer(drive, (uint16_t *) window, label, first, count)) {
        reset_channel();
        return microkit_msginfo_new(BLOCK_ERROR_IO, 0);
    }

    return microkit_msginfo_new(BLOCK_OK, 0);
}
