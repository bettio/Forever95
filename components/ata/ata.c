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
 *
 * Where the controller is a PCI bus master (the start list's PCI grant
 * found its channel's bus-master ports, ADR-571) and the drive says a DMA
 * mode is selected, as the firmware leaves it, a request is one READ or
 * WRITE DMA between the drive and the window itself, which the start list
 * took where a device reaches and whose address it wrote here (ADR-574):
 * one interrupt, and no word through a port. The controller's timings stay
 * the firmware's. A DMA request that fails takes the channel back to
 * programmed I/O.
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
/*
 * The channel's bus-master ports, which the kernel found, 0 for none; the
 * windows' physical addresses; the table of the transfer's regions, and its
 * own physical address (ADR-574).
 */
uintptr_t ata_dma_id;
uintptr_t ata_dma;
uintptr_t block_window_paddr;
uintptr_t slave_window_paddr;
uintptr_t prd_table;
uintptr_t prd_paddr;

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
#define COMMAND_READ_DMA 0xC8U
#define COMMAND_WRITE_DMA 0xCAU
#define COMMAND_SET_MULTIPLE 0xC6U
#define COMMAND_FLUSH 0xE7U
#define COMMAND_IDENTIFY 0xECU

/* IDENTIFY's word whose low byte is the most sectors READ and WRITE MULTIPLE move at a time. */
#define IDENTIFY_MULTIPLE 47
/*
 * IDENTIFY's words that say DMA: its capabilities (bit 8, DMA), which words
 * are valid (bit 2, word 88), and the modes, multiword in 63 and Ultra in 88,
 * each with the one selected in its high byte.
 */
#define IDENTIFY_CAPABILITIES 49
#define IDENTIFY_CAPABILITY_DMA 0x0100U
#define IDENTIFY_VALID 53
#define IDENTIFY_VALID_ULTRA 0x0004U
#define IDENTIFY_MULTIWORD 63
#define IDENTIFY_ULTRA 88
#define IDENTIFY_SELECTED 0xFF00U

/*
 * A channel's bus-master registers (SFF-8038i): the command, with its start
 * bit and its direction (set: the controller writes memory, as a read from
 * the drive); the status, whose interrupt and error bits a one clears; the
 * table's physical address. A table entry is a region's address and its
 * byte count, 0 for 64 KiB, the last marked; no region may cross a 64 KiB
 * boundary, which the window, aligned to its 64 KiB, never does.
 */
#define BUS_MASTER_COMMAND 0U
#define BUS_MASTER_STATUS 2U
#define BUS_MASTER_TABLE 4U
#define BUS_MASTER_START 0x01U
#define BUS_MASTER_ACTIVE 0x01U
#define BUS_MASTER_TO_MEMORY 0x08U
#define BUS_MASTER_ERROR 0x02U
#define BUS_MASTER_INTERRUPT 0x04U
#define TABLE_LAST 0x80000000U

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
    /* Its requests go by DMA (ADR-574). */
    bool dma;
} Drive;

static Drive drives[DRIVES];
/* A DMA request failed once: the channel's drives keep to programmed I/O. */
static bool dma_failed;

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
static bool identify(uint32_t drive, uint32_t *sectors_out, uint32_t *multiple_out, bool *dma_out)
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
    *dma_out = (words[IDENTIFY_CAPABILITIES] & IDENTIFY_CAPABILITY_DMA) != 0 &&
               ((words[IDENTIFY_MULTIWORD] & IDENTIFY_SELECTED) != 0 ||
                ((words[IDENTIFY_VALID] & IDENTIFY_VALID_ULTRA) != 0 &&
                 (words[IDENTIFY_ULTRA] & IDENTIFY_SELECTED) != 0));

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

/* The drive's status as the alternate register reads it, which takes no interrupt back. */
static uint8_t alternate_status(void)
{
    return (uint8_t) microkit_x86_ioport_read_8((microkit_ioport) ata_control_id, ata_control);
}

static uint8_t bus_master_read(uint32_t which)
{
    return (uint8_t) microkit_x86_ioport_read_8((microkit_ioport) ata_dma_id, ata_dma + which);
}

static void bus_master_write(uint32_t which, uint8_t value)
{
    microkit_x86_ioport_write_8((microkit_ioport) ata_dma_id, ata_dma + which, value);
}

/*
 * The bus master's interrupt, waited for as programmed I/O's is: a
 * notification that finds the transfer still going is waited past, the line
 * acknowledged each time once the drive's status has taken its interrupt
 * back. The transfer is done when the interrupt bit is set and the bus
 * master has stopped, or the drive is idle, as after an error before any
 * data: an interrupt in the middle, a disc changed, is not its end. False
 * for the time passing.
 */
static bool wait_transfer(void)
{
    for (uint32_t i = 0; i < INTERRUPT_TRIES; i++) {
        bool came = forever95_wait_channel((unsigned int) ata_irq, INTERRUPT_MS);
        uint8_t status = bus_master_read(BUS_MASTER_STATUS);
        bool done = (status & BUS_MASTER_INTERRUPT) != 0 &&
                    ((status & BUS_MASTER_ACTIVE) == 0 ||
                     (alternate_status() & (STATUS_BUSY | STATUS_DATA)) == 0);

        if (came || done) {
            (void) read_register(REGISTER_STATUS);
        }
        if (came) {
            microkit_irq_ack((microkit_channel) ata_irq);
        }
        if (done) {
            return true;
        }
        if (!came) {
            return false;
        }
    }

    return false;
}

/*
 * Sectors moved between the window and the drive by DMA: one table entry,
 * the whole request, which must be exact, since a controller given fewer
 * bytes than the drive moves ends the transfer without an interrupt. The
 * order is the controller's: the table, the direction and the status
 * cleared, then the drive's command, then the start.
 */
static bool transfer_dma(uint32_t drive, uint32_t window_paddr, uint32_t label, uint32_t first,
                         uint32_t count)
{
    volatile uint32_t *table = (volatile uint32_t *) prd_table;
    bool write = label == BLOCK_WRITE;
    uint8_t direction = write ? 0U : BUS_MASTER_TO_MEMORY;
    uint8_t status;
    bool done;

    write_register(REGISTER_DRIVE,
                   drive_select(drive, (uint8_t) (DRIVE_LBA | ((first >> 24) & 0x0FU))));
    (void) settle();
    if (!wait_for(false)) {
        return false;
    }
    table[0] = window_paddr;
    table[1] = ((count * BLOCK_SECTOR_SIZE) & 0xFFFFU) | TABLE_LAST;
    microkit_x86_ioport_write_32((microkit_ioport) ata_dma_id, ata_dma + BUS_MASTER_TABLE,
                                 prd_paddr);
    bus_master_write(BUS_MASTER_COMMAND, direction);
    bus_master_write(BUS_MASTER_STATUS, (uint8_t) (bus_master_read(BUS_MASTER_STATUS) |
                                                   BUS_MASTER_ERROR | BUS_MASTER_INTERRUPT));
    write_register(REGISTER_COUNT, (uint8_t) count);
    write_register(REGISTER_LBA_LOW, (uint8_t) first);
    write_register(REGISTER_LBA_MIDDLE, (uint8_t) (first >> 8));
    write_register(REGISTER_LBA_HIGH, (uint8_t) (first >> 16));
    write_register(REGISTER_COMMAND, write ? COMMAND_WRITE_DMA : COMMAND_READ_DMA);
    bus_master_write(BUS_MASTER_COMMAND, (uint8_t) (direction | BUS_MASTER_START));

    done = wait_transfer();
    bus_master_write(BUS_MASTER_COMMAND, direction);
    status = bus_master_read(BUS_MASTER_STATUS);
    bus_master_write(BUS_MASTER_STATUS,
                     (uint8_t) (status | BUS_MASTER_ERROR | BUS_MASTER_INTERRUPT));

    return done && (status & BUS_MASTER_ERROR) == 0 &&
           (read_register(REGISTER_STATUS) & (STATUS_BUSY | STATUS_ERROR | STATUS_FAULT)) == 0;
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

/*
 * An interrupt that came while no request waited for it, as a CD-ROM drive's
 * when its disc changes: its line is let through again, or it would stay
 * masked and every later request would wait out its time.
 */
void notified(microkit_channel ch)
{
    if (ata_irq != 0 && ch == (microkit_channel) ata_irq) {
        microkit_irq_ack(ch);
    }
}

/* A drive looked for once, at its first request, and said so. */
static void look_for(uint32_t drive)
{
    Drive *found = &drives[drive];
    uint32_t multiple = 0;
    bool dma = false;

    if (found->looked) {
        return;
    }
    found->looked = true;
    found->present = identify(drive, &found->sectors, &multiple, &dma);
    if (found->present) {
        found->block = set_multiple(drive, multiple);
        found->dma = dma && !dma_failed && ata_dma != 0 && prd_paddr != 0 &&
                     (drive == SLAVE_CHANNEL ? slave_window_paddr : block_window_paddr) != 0;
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
        microkit_dbg_puts(found->dma ? " at a time, by DMA\n" : " at a time, by interrupts\n");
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

    if (served->dma) {
        uint32_t paddr = drive == SLAVE_CHANNEL ? slave_window_paddr : block_window_paddr;

        if (transfer_dma(drive, paddr, label, first, count)) {
            return microkit_msginfo_new(BLOCK_OK, 0);
        }
        /* Programmed I/O from here on: the reset that follows looks for the drives again. */
        microkit_dbg_puts("DMA failed: programmed I/O from now on\n");
        dma_failed = true;
        reset_channel();
        return microkit_msginfo_new(BLOCK_ERROR_IO, 0);
    }
    if (!transfer(drive, (uint16_t *) window, label, first, count)) {
        reset_channel();
        return microkit_msginfo_new(BLOCK_ERROR_IO, 0);
    }

    return microkit_msginfo_new(BLOCK_OK, 0);
}
