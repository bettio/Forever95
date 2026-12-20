/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The CD-ROM drives of one IDE channel (ADR-465): its master on channel 0
 * and its slave on channel 1, each served through the block calls
 * (forever95/block.h) in the disc's own blocks of 2048 bytes, read only. A
 * PC's CD-ROM drives sit on the secondary channel, whose registers only one
 * component may be given, as the ATA component has the primary's (ADR-195).
 * A drive is an ATAPI device, told its SCSI commands in packets (PACKET),
 * by programmed I/O, polled as the ATA component polls: the drive's
 * interrupt is masked (nIEN), and every wait is a bounded count of status
 * reads, since a component has no timer (ADR-177).
 *
 * Each drive is looked for once, at the start, by IDENTIFY PACKET DEVICE,
 * which a disk refuses: a drive that says it is a CD-ROM is served, and
 * anything else answers BLOCK_ERROR_NO_DISK. Whether a disc is in, and
 * whether it is the one asked about before, is what the drive says of its
 * medium at each request. A disc taken out or put in is told to the
 * client: every read answers BLOCK_ERROR_CHANGED until it asks BLOCK_INFO
 * again, whose answer says so too. The tray is never locked, as Windows 95
 * never locked it (Q77MED).
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/block.h"
#include "microkit.h"

/*
 * Where the start list maps the master's window and the slave's, and the
 * ports it gives, under the ATA component's names: their ids and first
 * ports. A list that serves one drive maps only its window.
 */
uintptr_t block_window;
uintptr_t block_window_size;
uintptr_t slave_window;
uintptr_t slave_window_size;
uintptr_t ata_command_id;
uintptr_t ata_command;
uintptr_t ata_control_id;
uintptr_t ata_control;

#define REGISTER_DATA 0U
#define REGISTER_FEATURES 1U
#define REGISTER_BYTES_LOW 4U
#define REGISTER_BYTES_HIGH 5U
#define REGISTER_DRIVE 6U
#define REGISTER_STATUS 7U
#define REGISTER_COMMAND 7U

#define STATUS_ERROR 0x01U
#define STATUS_DATA 0x08U
#define STATUS_FAULT 0x20U
#define STATUS_BUSY 0x80U

#define COMMAND_PACKET 0xA0U
#define COMMAND_IDENTIFY_PACKET 0xA1U

/* The drive register's value for the master, and its bit for the slave. */
#define DRIVE_MASTER 0xA0U
#define DRIVE_SLAVE_BIT 0x10U

/* Which drive a channel serves: the master on 0, the slave on 1. */
#define MASTER_CHANNEL 0U
#define SLAVE_CHANNEL 1U
#define DRIVES 2U
/* The device control register's bit that keeps the drive from interrupting. */
#define CONTROL_NO_INTERRUPT 0x02U

/* How many status reads a wait takes at most (PROVISIONAL: ample under QEMU's TCG). */
#define WAIT_READS 4000000U
/* How many times a drive answers data at most for one packet: a bound on a drive gone wrong. */
#define DATA_ROUNDS 64U

/* IDENTIFY PACKET DEVICE's first word: a packet device, and its type, a CD-ROM's being 5. */
#define GENERAL_PACKET 0x8000U
#define GENERAL_KIND_MASK 0xC000U
#define GENERAL_TYPE(word) (((word) >> 8) & 0x1FU)
#define TYPE_CD_ROM 5U
/* Where the model's 40 characters are, two a word, the first in each word's high byte. */
#define MODEL_FIRST_WORD 27U
#define MODEL_CHARACTERS 40U

/* SCSI's commands, each in a packet of 12 bytes. */
#define PACKET_BYTES 12U
#define SCSI_TEST_UNIT_READY 0x00U
#define SCSI_REQUEST_SENSE 0x03U
#define SCSI_READ_CAPACITY 0x25U
#define SCSI_READ_10 0x28U

/* What the sense data says of the medium: its key, and the additional codes. */
#define SENSE_BYTES 18U
#define SENSE_KEY_NOT_READY 0x02U
#define SENSE_KEY_UNIT_ATTENTION 0x06U
#define SENSE_NOT_READY_YET 0x04U
#define SENSE_NO_MEDIUM 0x3AU

/* A disc's blocks, and as many of them as the window holds. */
#define CD_BLOCK_SIZE 2048U
#define CD_WINDOW_BLOCKS (BLOCK_WINDOW_SIZE / CD_BLOCK_SIZE)
/* The most a drive is let move at a time: whole blocks, under the register's 0xFFFF. */
#define TRANSFER_LIMIT 0xF800U

/*
 * How often the medium is asked about again while the drive says it is
 * getting it ready, or tells of a change, each time after a pause of
 * status reads (PROVISIONAL: a spinning-up drive is given a few seconds).
 */
#define MEDIUM_TRIES 32U
#define MEDIUM_PAUSE_READS 100000U
/*
 * How often a drive that says it has no disc is asked again: a drive given
 * a new disc may say so for a command before it tells of the change, as
 * QEMU's does.
 */
#define NO_MEDIUM_TRIES 3U

typedef enum
{
    PacketDone,
    PacketCheck,
    PacketFailed
} packet_result_t;

typedef enum
{
    MediumReady,
    MediumNone,
    MediumFailed
} medium_t;

typedef struct
{
    bool present;
    /* The disc's size in blocks, while it is known; 0 until BLOCK_INFO asks. */
    uint32_t blocks;
    /* A disc taken out or put in since the client last asked BLOCK_INFO. */
    bool changed;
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

static uint16_t read_data(void)
{
    return (uint16_t) microkit_x86_ioport_read_16((microkit_ioport) ata_command_id,
                                                  ata_command + REGISTER_DATA);
}

static void write_data(uint16_t value)
{
    microkit_x86_ioport_write_16((microkit_ioport) ata_command_id, ata_command + REGISTER_DATA,
                                 value);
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

static void wait_a_while(void)
{
    for (uint32_t i = 0; i < MEDIUM_PAUSE_READS; i++) {
        (void) microkit_x86_ioport_read_8((microkit_ioport) ata_control_id, ata_control);
    }
}

/* The status once the drive is no longer busy; 0xFF for no answer. */
static uint8_t wait_not_busy(void)
{
    for (uint32_t i = 0; i < WAIT_READS; i++) {
        uint8_t status = read_register(REGISTER_STATUS);

        if (status == 0xFFU || (status & STATUS_BUSY) == 0) {
            return status;
        }
    }

    return 0xFFU;
}

static uint8_t drive_select(uint32_t drive)
{
    return (uint8_t) (DRIVE_MASTER | (drive == SLAVE_CHANNEL ? DRIVE_SLAVE_BIT : 0U));
}

static void say_text(const char *before, const char *text)
{
    microkit_dbg_puts(before);
    microkit_dbg_puts(text);
    microkit_dbg_puts("\n");
}

/*
 * IDENTIFY PACKET DEVICE: whether a drive is a CD-ROM, and its model, the
 * trailing blanks taken off. A disk, or nothing at all, refuses it.
 */
static bool identify(uint32_t drive, char *model)
{
    uint16_t words[256];
    uint8_t status;
    uint32_t length = 0;

    microkit_x86_ioport_write_8((microkit_ioport) ata_control_id, ata_control,
                                CONTROL_NO_INTERRUPT);
    write_register(REGISTER_DRIVE, drive_select(drive));
    status = settle();
    if (status == 0x00U || status == 0xFFU) {
        return false;
    }
    write_register(REGISTER_COMMAND, COMMAND_IDENTIFY_PACKET);
    if (settle() == 0x00U) {
        return false;
    }
    status = wait_not_busy();
    if (status == 0xFFU || (status & (STATUS_ERROR | STATUS_FAULT)) != 0 ||
        (status & STATUS_DATA) == 0) {
        return false;
    }
    for (int i = 0; i < 256; i++) {
        words[i] = read_data();
    }
    if ((words[0] & GENERAL_KIND_MASK) != GENERAL_PACKET || GENERAL_TYPE(words[0]) != TYPE_CD_ROM) {
        return false;
    }
    for (uint32_t i = 0; i < MODEL_CHARACTERS; i++) {
        uint16_t word = words[MODEL_FIRST_WORD + i / 2U];

        model[i] = (char) ((i % 2U) == 0 ? word >> 8 : word & 0xFFU);
        if (model[i] != ' ') {
            length = i + 1U;
        }
    }
    model[length] = '\0';

    return true;
}

/*
 * One packet command: its 12 bytes sent once the drive asks for them, then
 * the data it gives, up to @p length bytes into @p buffer (what goes past is
 * read and dropped), for as many rounds as it says it has some. PacketCheck
 * is the drive's CHECK CONDITION: its sense data says why.
 */
static packet_result_t packet(uint32_t drive, const uint8_t command[PACKET_BYTES], uint8_t *buffer,
                              uint32_t length)
{
    uint32_t limit = length != 0 && length < TRANSFER_LIMIT ? length : TRANSFER_LIMIT;
    uint32_t at = 0;
    uint8_t status;

    write_register(REGISTER_DRIVE, drive_select(drive));
    (void) settle();
    status = wait_not_busy();
    if (status == 0xFFU || (status & STATUS_DATA) != 0) {
        return PacketFailed;
    }
    write_register(REGISTER_FEATURES, 0);
    write_register(REGISTER_BYTES_LOW, (uint8_t) limit);
    write_register(REGISTER_BYTES_HIGH, (uint8_t) (limit >> 8));
    write_register(REGISTER_COMMAND, COMMAND_PACKET);
    (void) settle();
    status = wait_not_busy();
    if (status == 0xFFU || (status & STATUS_FAULT) != 0) {
        return PacketFailed;
    }
    if ((status & STATUS_ERROR) != 0) {
        return PacketCheck;
    }
    if ((status & STATUS_DATA) == 0) {
        return PacketFailed;
    }
    for (uint32_t i = 0; i < PACKET_BYTES; i += 2U) {
        write_data((uint16_t) (command[i] | (command[i + 1U] << 8)));
    }
    for (uint32_t round = 0; round < DATA_ROUNDS; round++) {
        (void) settle();
        status = wait_not_busy();
        if (status == 0xFFU || (status & STATUS_FAULT) != 0) {
            return PacketFailed;
        }
        if ((status & STATUS_ERROR) != 0) {
            return PacketCheck;
        }
        if ((status & STATUS_DATA) == 0) {
            return PacketDone;
        }

        uint32_t bytes = read_register(REGISTER_BYTES_LOW) |
                         ((uint32_t) read_register(REGISTER_BYTES_HIGH) << 8);
        /*
         * As much as the buffer takes in whole words, in one string transfer:
         * a word at a time, each of a disc's blocks is 1024 exits to the
         * emulator of a virtualised machine. What goes past the buffer is read
         * and dropped a word at a time.
         */
        uint32_t whole = 0;

        if (at < length) {
            whole = (length - at < bytes ? length - at : bytes) & ~1U;
            microkit_x86_ioport_read_16_rep((microkit_ioport) ata_command_id,
                                            ata_command + REGISTER_DATA, buffer + at, whole / 2U);
            at += whole;
        }
        for (uint32_t i = whole; i < bytes; i += 2U) {
            uint16_t word = read_data();

            if (at < length) {
                buffer[at] = (uint8_t) word;
            }
            if (at + 1U < length) {
                buffer[at + 1U] = (uint8_t) (word >> 8);
            }
            at += 2U;
        }
    }

    return PacketFailed;
}

/* REQUEST SENSE: what the drive's last CHECK CONDITION was about. */
static bool request_sense(uint32_t drive, uint8_t *key, uint8_t *code)
{
    uint8_t command[PACKET_BYTES] = {SCSI_REQUEST_SENSE, 0, 0, 0, SENSE_BYTES};
    uint8_t sense[SENSE_BYTES] = {0};

    if (packet(drive, command, sense, SENSE_BYTES) != PacketDone) {
        return false;
    }
    *key = sense[2] & 0x0FU;
    *code = sense[12];

    return true;
}

/*
 * Whether a disc is in the drive, asked by TEST UNIT READY. A unit attention
 * is the drive telling of a disc put in or taken out, or of its own reset,
 * and is answered by asking again; a drive getting its disc ready is asked
 * again after a pause. Anything but a ready disc marks a change for the
 * client, which asks BLOCK_INFO before it reads again.
 */
static medium_t medium(uint32_t drive)
{
    static const uint8_t command[PACKET_BYTES] = {SCSI_TEST_UNIT_READY};
    Drive *served = &drives[drive];
    uint32_t none = 0;

    for (uint32_t tries = 0; tries < MEDIUM_TRIES; tries++) {
        packet_result_t result = packet(drive, command, NULL, 0);
        uint8_t key;
        uint8_t code;

        if (result == PacketDone) {
            return MediumReady;
        }
        if (result == PacketFailed || !request_sense(drive, &key, &code)) {
            return MediumFailed;
        }
        served->changed = true;
        if (key == SENSE_KEY_UNIT_ATTENTION) {
            continue;
        }
        if (key == SENSE_KEY_NOT_READY && code == SENSE_NO_MEDIUM) {
            if (++none >= NO_MEDIUM_TRIES) {
                return MediumNone;
            }
            continue;
        }
        if (key != SENSE_KEY_NOT_READY || code != SENSE_NOT_READY_YET) {
            return MediumFailed;
        }
        wait_a_while();
    }

    return MediumNone;
}

static uint32_t big_endian(const uint8_t *bytes)
{
    return ((uint32_t) bytes[0] << 24) | ((uint32_t) bytes[1] << 16) | ((uint32_t) bytes[2] << 8) |
           bytes[3];
}

/* READ CAPACITY: the disc's size in blocks, which must be a data disc's 2048 bytes. */
static bool capacity(uint32_t drive, uint32_t *blocks)
{
    uint8_t command[PACKET_BYTES] = {SCSI_READ_CAPACITY};
    uint8_t answer[8] = {0};

    if (packet(drive, command, answer, sizeof(answer)) != PacketDone ||
        big_endian(&answer[4]) != CD_BLOCK_SIZE || big_endian(answer) == 0xFFFFFFFFU) {
        return false;
    }
    *blocks = big_endian(answer) + 1U;

    return true;
}

static packet_result_t read_blocks(uint32_t drive, uint8_t *window, uint32_t first, uint32_t count)
{
    uint8_t command[PACKET_BYTES] = {SCSI_READ_10,
                                     0,
                                     (uint8_t) (first >> 24),
                                     (uint8_t) (first >> 16),
                                     (uint8_t) (first >> 8),
                                     (uint8_t) first,
                                     0,
                                     (uint8_t) (count >> 8),
                                     (uint8_t) count};

    return packet(drive, command, window, count * CD_BLOCK_SIZE);
}

/*
 * BLOCK_INFO: the disc in the drive now, its size kept for the reads that
 * follow and asked again only when the disc changed; @p told whether it did
 * since the last BLOCK_INFO.
 */
static uint32_t disc_info(uint32_t drive, bool *told)
{
    Drive *served = &drives[drive];
    medium_t state = medium(drive);

    *told = served->changed;
    if (state == MediumFailed) {
        served->blocks = 0;
        return BLOCK_ERROR_IO;
    }
    if (state == MediumNone) {
        served->blocks = 0;
        served->changed = false;
        return BLOCK_ERROR_NO_MEDIUM;
    }
    if ((served->changed || served->blocks == 0) && !capacity(drive, &served->blocks)) {
        served->blocks = 0;
        return BLOCK_ERROR_IO;
    }
    served->changed = false;

    return BLOCK_OK;
}

/* BLOCK_READ: the blocks asked for, unless the disc has changed or gone since BLOCK_INFO. */
static uint32_t read_disc(uint32_t drive, uint8_t *window, uint32_t first, uint32_t count)
{
    Drive *served = &drives[drive];
    uint8_t key;
    uint8_t code;

    if (served->changed) {
        return BLOCK_ERROR_CHANGED;
    }
    if (served->blocks == 0) {
        return BLOCK_ERROR_NO_MEDIUM;
    }
    if (first >= served->blocks || count > served->blocks - first) {
        return BLOCK_ERROR_RANGE;
    }
    switch (read_blocks(drive, window, first, count)) {
    case PacketDone:
        return BLOCK_OK;
    case PacketCheck:
        if (!request_sense(drive, &key, &code)) {
            return BLOCK_ERROR_IO;
        }
        if (key == SENSE_KEY_UNIT_ATTENTION || key == SENSE_KEY_NOT_READY) {
            served->changed = true;
            return BLOCK_ERROR_CHANGED;
        }
        return BLOCK_ERROR_IO;
    default:
        return BLOCK_ERROR_IO;
    }
}

/* Each drive looked for, and said so: the model of a CD-ROM drive, or that there is none. */
void init(void)
{
    for (uint32_t drive = 0; drive < DRIVES; drive++) {
        char model[MODEL_CHARACTERS + 1U];
        const char *which =
            drive == SLAVE_CHANNEL ? "the second CD-ROM drive: " : "the CD-ROM drive: ";

        drives[drive].present = identify(drive, model);
        drives[drive].changed = true;
        if (drives[drive].present) {
            say_text(which, model);
        } else {
            microkit_dbg_puts(drive == SLAVE_CHANNEL ? "no second CD-ROM drive\n"
                                                     : "no CD-ROM drive\n");
        }
    }
}

void notified(microkit_channel ch)
{
    (void) ch;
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

    if (label == BLOCK_INFO) {
        bool told = false;
        uint32_t answer = served->present ? disc_info(drive, &told) : BLOCK_ERROR_NO_DISK;

        microkit_mr_set(0, served->blocks);
        microkit_mr_set(1, CD_BLOCK_SIZE);
        microkit_mr_set(2, told ? 1 : 0);
        return microkit_msginfo_new(answer, 3);
    }
    if (label == BLOCK_WRITE || label == BLOCK_SYNC) {
        return microkit_msginfo_new(served->present ? BLOCK_ERROR_READ_ONLY : BLOCK_ERROR_NO_DISK,
                                    0);
    }
    if (label != BLOCK_READ || microkit_msginfo_get_count(msginfo) != 2 ||
        window_size < BLOCK_WINDOW_SIZE) {
        return microkit_msginfo_new(BLOCK_ERROR_REQUEST, 0);
    }
    if (!served->present) {
        return microkit_msginfo_new(BLOCK_ERROR_NO_DISK, 0);
    }

    uint32_t first = (uint32_t) microkit_mr_get(0);
    uint32_t count = (uint32_t) microkit_mr_get(1);

    if (count == 0 || count > CD_WINDOW_BLOCKS) {
        return microkit_msginfo_new(BLOCK_ERROR_REQUEST, 0);
    }

    return microkit_msginfo_new(read_disc(drive, (uint8_t *) window, first, count), 0);
}
