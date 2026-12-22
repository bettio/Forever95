/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * VWIN32's disk calls (ADR-601): how a program reaches a disk's sectors on
 * Windows 95. It opens \\.\VWIN32 and hands DeviceIoControl the registers of
 * an interrupt: INT 21h's 44h, 7303h and 7305h, INT 25h and INT 26h. What
 * DOS refuses is a success of DeviceIoControl's, with the carry set and the
 * error in AX. Sectors are written only by a program that has locked their
 * volume (ADR-602, volume_lock.h). Each answer is Q111VW32's, Q111VW2W's,
 * Q111VW16's or Q111FMT's unless it says otherwise.
 */

#include <stdbool.h>
#include <stdint.h>

#include "abi.h"
#include "bios_disk.h"
#include "change.h"
#include "disk_shape.h"
#include "fs_drive_error.h"
#include "fs_protocol.h"
#include "handle_table.h"
#include "kernel32.h"
#include "libk.h"
#include "process.h"
#include "thread.h"
#include "user_startup.h"
#include "volume.h"
#include "volume_lock.h"

/* VWIN32's control codes. */
#define VWIN32_DOS_IOCTL 1U
#define VWIN32_INT25 2U
#define VWIN32_INT26 3U
#define VWIN32_INT13 4U
#define VWIN32_DRIVEINFO 6U

/* INT 21h's 44h, whose functions are in AL; and those of code 6, in AX. */
#define IOCTL_DEVICE_DATA 0x00U
#define IOCTL_BLOCK 0x0DU
#define DOS_FREE_SPACE 0x7303U
#define DOS_ABSOLUTE 0x7305U
/* 440Dh's categories in CH, any volume's and FAT32's, and its minor codes in CL. */
#define CATEGORY_DISK 0x08U
#define CATEGORY_FAT32 0x48U
#define MINOR_LOCK 0x4AU
#define MINOR_PARAMETERS 0x60U
#define MINOR_MEDIA_ID 0x66U
#define MINOR_UNLOCK 0x6AU
#define MINOR_LOCK_FLAG 0x6CU
#define MINOR_DRIVE_MAP 0x6FU
#define MINOR_LOCK_LEVEL 0x70U
/* 7305h's SI: a write. ECX says that EBX points at a DISKIO. */
#define ABSOLUTE_WRITE 0x0001U
#define DISKIO_FORM 0xFFFFU

/* What AX comes back as, 0 for no error: DOS's errors, then a disk's own, its status in AH. */
#define DOS_OK 0x0000U
#define DOS_INVALID_FUNCTION 0x0001U
#define DOS_ACCESS_DENIED 0x0005U
#define DOS_INVALID_HANDLE 0x0006U
#define DOS_INVALID_DRIVE 0x000FU
#define DISK_LOCKED 0x0107U
#define DISK_NO_DRIVE 0x0207U
#define DISK_WRITE_PROTECTED 0x0300U
#define DISK_NO_SECTOR 0x0408U
/* PROVISIONAL, both: a disk that fails, and a drive whose server has ended. */
#define DISK_FAILED 0x200CU
#define DISK_NOT_READY 0x8002U
/*
 * No answer of DOS's: a pointer in the registers that the program could not
 * use itself. The whole call fails then, as for one of DeviceIoControl's own
 * (PROVISIONAL).
 */
#define BAD_POINTER 0xFFFFFFFFU

/* DOS's device data for the console, which its handles 0, 1 and 2 are. */
#define CONSOLE_HANDLES 3U
#define CONSOLE_DEVICE_DATA 0x80D3U

#define FLAG_CARRY 0x00000001U
/* A call done leaves these flags: interrupts, zero, parity, and the bit that is always set. */
#define FLAGS_DONE 0x00000246U

#define ERROR_WRITE_PROTECT 19U
#define ERROR_SECTOR_NOT_FOUND 27U

#define SECTOR_SIZE 512U
/* What a DISKIO's count holds, and so SYSCALL_DISK's. */
#define DISK_CALL_SECTORS_MAX 0xFFFFU
/* The first hard disk's BIOS number. */
#define FIRST_HARD_DISK 0x80U
/* 6Fh's block, and its flags: the drive and its disk both have a protected-mode driver. */
#define DRIVE_MAP_SIZE 16U
#define DRIVE_MAP_FLAGS 0x03U
/* 7303h's block. */
#define FREE_SPACE_SIZE 44U

/* DIOC_REGISTERS. */
typedef struct
{
    DWORD ebx;
    DWORD edx;
    DWORD ecx;
    DWORD eax;
    DWORD edi;
    DWORD esi;
    DWORD flags;
} Registers;

/* A DISKIO, 10 bytes packed in the program's memory. */
typedef struct
{
    uint32_t start;
    uint32_t count;
    uint32_t buffer;
} DiskIo;

/* A drive's disk, as its server gives it (FS_OP_DISK). */
typedef struct
{
    uint32_t sectors;
    uint32_t first;
    uint32_t length;
    uint8_t type;
    bool mounted;
} DriveDisk;

/* What SYSCALL_DISK is handed, and its information, word by word as user_startup.h has them. */
typedef struct
{
    uint32_t operation;
    uint32_t letter;
    uint32_t first;
    uint32_t count;
    uint32_t buffer;
} DiskCall;

typedef struct
{
    uint32_t sectors;
    uint32_t partition_first;
    uint32_t partition_sectors;
    uint32_t partition_type;
    uint32_t mounted;
    uint32_t number;
    uint32_t heads;
    uint32_t track_sectors;
} DiskInformation;

/* What every handle to VWIN32 names. It has no state, so no handle holds it or lets it go. */
static char vwin32_driver;

/*
 * Each drive's shape, the last its boot sector gave: Windows 95 answers 60h
 * from it when the boot sector is wiped, locked or not (Q111FMT).
 */
static DiskShape shapes[VOLUME_DRIVES];

static uint32_t get_u16(const uint8_t *at)
{
    return (uint32_t) at[0] | ((uint32_t) at[1] << 8);
}

static uint32_t get_u32(const uint8_t *at)
{
    return get_u16(at) | (get_u16(at + 2) << 16);
}

static void put_u32(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
    at[2] = (uint8_t) (value >> 16);
    at[3] = (uint8_t) (value >> 24);
}

/* ---- the device's name and handle --------------------------------------------------------- */

/*
 * Q111VW32 name: VWIN32 in any case, whatever access or disposition is asked;
 * every other name of this form is not found, a drive's, a disk's and NUL's
 * too. No other driver of Windows 95's is one a program of ours has asked for.
 */
bool k32_open_driver(const char *lpFileName, void *lpSecurityAttributes, DWORD *handle_out)
{
    char prefix[4];
    char name[sizeof("VWIN32")];

    if (!process_copy_in(prefix, lpFileName, sizeof(prefix)) ||
        memcmp(prefix, "\\\\.\\", sizeof(prefix)) != 0) {
        return false;
    }

    user_access_result_t copied =
        process_user_string(name, sizeof(name), lpFileName + sizeof(prefix));

    *handle_out = INVALID_HANDLE_VALUE;
    if (copied != UserAccessOk || libk_strcasecmp(name, "VWIN32") != 0) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return true;
    }

    uint32_t handle = handle_table_add(process_handles(), Win32HandleDriver, &vwin32_driver);

    if (handle == WIN32_HANDLE_NONE) {
        thread_set_last_error(ERROR_TOO_MANY_OPEN_FILES);
        return true;
    }
    handle_table_set_inheritable(process_handles(), handle,
                                 k32_inherit_requested(lpSecurityAttributes));
    *handle_out = handle;

    return true;
}

/* ---- the drive a call names ----------------------------------------------------------------- */

/* A drive number, 1 for A: and 0 for the current one, as a letter; 0 for no hard disk's. */
static uint32_t letter_of(uint32_t number)
{
    if (number > VOLUME_DRIVES) {
        return 0;
    }

    uint32_t letter = number != 0 ? 'A' + number - 1
                                  : (uint32_t) (uint8_t) process_current_directory()[0] & ~0x20U;

    return volume_exists(letter) && !volume_is_cd_rom(letter) ? letter : 0;
}

/*
 * The BIOS number of a drive's disk: the hard disks in their letters' order,
 * one volume each, as the reference machine's were (Q111LETR mapped).
 */
static uint8_t disk_number(uint32_t letter)
{
    uint8_t number = FIRST_HARD_DISK;

    for (uint32_t before = 'A'; before < letter; before++) {
        if (volume_exists(before) && !volume_is_cd_rom(before)) {
            number++;
        }
    }

    return number;
}

/* The disk as its BIOS cuts it into tracks, by the BIOS's own table for the first two. */
static DiskGeometry disk_geometry(uint32_t letter, uint32_t disk_sectors)
{
    uint8_t table[BIOS_DISK_TABLE_SIZE];

    return disk_shape_geometry(disk_sectors,
                               bios_disk_table(disk_number(letter), table) ? table : NULL);
}

/*
 * A write that no lock of the program's allows answers as Windows 95's does
 * once its user has chosen to go on, in the box that asks about an old disk
 * utility (Q111NOLK). The box itself is not shown (PROVISIONAL).
 */
static uint32_t disk_error(DWORD error)
{
    switch (error) {
    case ERROR_SUCCESS:
        return DOS_OK;
    case ERROR_WRITE_PROTECT:
        return DISK_WRITE_PROTECTED;
    case FS_DRIVE_LOCKED:
        return DISK_LOCKED;
    case ERROR_NOT_READY:
        return DISK_NOT_READY;
    case ERROR_SECTOR_NOT_FOUND:
        return DISK_NO_SECTOR;
    default:
        return DISK_FAILED;
    }
}

/* A slot with the drive's request in it, or NULL when its server has ended. */
static FsSlot *begin_drive(uint32_t letter, uint32_t op, const uint32_t arguments[4])
{
    volume_result_t result;
    FsSlot *slot = volume_begin(letter, &result);

    if (slot != NULL) {
        slot->op = op;
        if (arguments != NULL) {
            memcpy(slot->arguments, arguments, 4 * sizeof(arguments[0]));
        }
    }

    return slot;
}

static DWORD ask(FsSlot *slot)
{
    return volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;
}

/* The drive's request asked, its slot kept for the answer; NULL with the error for none. */
static FsSlot *ask_drive(uint32_t letter, uint32_t op, const uint32_t arguments[4], DWORD *error)
{
    FsSlot *slot = begin_drive(letter, op, arguments);

    if (slot == NULL) {
        *error = ERROR_NOT_READY;
        return NULL;
    }
    *error = ask(slot);
    if (*error != ERROR_SUCCESS) {
        volume_end(slot);
        return NULL;
    }

    return slot;
}

static DWORD drive_disk(uint32_t letter, DriveDisk *out)
{
    DWORD error;
    FsSlot *slot = ask_drive(letter, FS_OP_DISK, NULL, &error);

    if (slot == NULL) {
        return error;
    }
    out->sectors = volume_read_once(&slot->results[0]);
    out->first = volume_read_once(&slot->results[1]);
    out->length = volume_read_once(&slot->results[2]);
    out->type = (uint8_t) volume_read_once(&slot->results[3]);
    out->mounted = volume_read_once(&slot->results[4]) != 0;
    volume_end(slot);

    return ERROR_SUCCESS;
}

/* Whether the volume's boot sector is one, its shape kept for the drive then. */
static bool read_shape(uint32_t letter)
{
    const uint32_t arguments[4] = {FS_SECTORS_VOLUME, 0, 1, 1};
    DWORD error;
    FsSlot *slot = ask_drive(letter, FS_OP_READ_SECTORS, arguments, &error);

    if (slot == NULL) {
        return false;
    }

    bool read = disk_shape_read(slot->data, &shapes[letter - 'A']);

    volume_end(slot);

    return read;
}

/*
 * The drive's shape: its boot sector's, the last one it had, or what a new
 * volume there would get. A disk with no partition has none, and on Windows
 * 95 no letter either (PROVISIONAL).
 */
static bool drive_shape(uint32_t letter, DiskShape *out)
{
    DriveDisk disk;

    if (read_shape(letter) || shapes[letter - 'A'].known) {
        *out = shapes[letter - 'A'];
        return true;
    }
    if (drive_disk(letter, &disk) != ERROR_SUCCESS || disk.length == 0) {
        return false;
    }
    disk_shape_default(disk.first, disk.length, disk.type, disk_geometry(letter, disk.sectors),
                       out);

    return true;
}

/* ---- INT 21h's 44h -------------------------------------------------------------------------- */

static uint32_t device_parameters(uint32_t letter, bool fat32_form, void *program_block)
{
    uint8_t block[DISK_SHAPE_PARAMETERS32_SIZE];
    uint32_t size = fat32_form ? DISK_SHAPE_PARAMETERS32_SIZE : DISK_SHAPE_PARAMETERS_SIZE;
    DiskShape shape;

    memset(block, 0, sizeof(block));
    if (!process_copy_in(block, program_block, 1)) {
        return BAD_POINTER;
    }
    if (!drive_shape(letter, &shape)) {
        return DOS_INVALID_DRIVE;
    }
    disk_shape_parameters(&shape, fat32_form, block);

    return process_copy_out(program_block, block, size) ? DOS_OK : BAD_POINTER;
}

/* Q111FMT media_id: a volume whose boot sector is wiped has none, and the call is refused. */
static uint32_t media_id(uint32_t letter, void *program_block)
{
    uint8_t block[DISK_SHAPE_MEDIA_ID_SIZE];

    if (!read_shape(letter)) {
        return DOS_INVALID_FUNCTION;
    }
    disk_shape_media_id(&shapes[letter - 'A'], block);

    return process_copy_out(program_block, block, sizeof(block)) ? DOS_OK : BAD_POINTER;
}

/* The block's first byte is its size, and no more than that is written (PROVISIONAL below 16). */
static uint32_t drive_map(uint32_t letter, void *program_block)
{
    uint8_t block[DRIVE_MAP_SIZE];
    DriveDisk disk;

    memset(block, 0, sizeof(block));
    if (!process_copy_in(block, program_block, 1)) {
        return BAD_POINTER;
    }

    uint32_t size = block[0] < sizeof(block) ? block[0] : sizeof(block);

    if (drive_disk(letter, &disk) != ERROR_SUCCESS) {
        return DOS_INVALID_DRIVE;
    }
    block[1] = sizeof(block);
    block[2] = DRIVE_MAP_FLAGS;
    block[3] = disk_number(letter);
    put_u32(block + 8, disk.first);

    return process_copy_out(program_block, block, size) ? DOS_OK : BAD_POINTER;
}

/*
 * The first lock of a volume finds everything on its disk: the server writes
 * what it holds before any sector is read or written, and what the INI calls
 * hold goes out here. The shape is kept for 60h, whatever the program makes
 * of the boot sector.
 */
static uint32_t lock_volume(uint32_t letter, uint32_t level, uint32_t permissions)
{
    if (volume_lock_level(volume_lock_of(letter)) == VOLUME_LOCK_NO_LEVEL) {
        k32_profile_drive_closing(letter);
        (void) read_shape(letter);
    }

    return volume_take_lock(letter, level, permissions, kernel32_drive_watched(letter))
               ? DOS_OK
               : DOS_ACCESS_DENIED;
}

/* 440Dh answers 60h and 6Fh with EAX 0, and the others with it as it was or their own answer. */
static uint32_t block_ioctl(Registers *registers)
{
    uint32_t category = (registers->ecx >> 8) & 0xFFU;
    uint32_t letter = letter_of(registers->ebx & 0xFFU);
    void *block = (void *) (uintptr_t) registers->edx;
    uint32_t changed;
    uint32_t error;

    if (category != CATEGORY_DISK && category != CATEGORY_FAT32) {
        return DOS_INVALID_FUNCTION;
    }
    if (letter == 0) {
        return DOS_INVALID_DRIVE;
    }

    switch (registers->ecx & 0xFFU) {
    case MINOR_PARAMETERS:
        error = device_parameters(letter, category == CATEGORY_FAT32, block);
        break;
    case MINOR_DRIVE_MAP:
        error = drive_map(letter, block);
        break;
    case MINOR_MEDIA_ID:
        return media_id(letter, block);
    case MINOR_LOCK:
        return lock_volume(letter, (registers->ebx >> 8) & 0xFFU, registers->edx & 0xFFFFU);
    case MINOR_UNLOCK:
        if (!volume_give_lock(letter)) {
            return DOS_ACCESS_DENIED;
        }
        registers->eax = volume_lock_level(volume_lock_of(letter));
        return DOS_OK;
    case MINOR_LOCK_FLAG:
        if (!volume_ask_lock_flag(letter, &changed)) {
            return DOS_ACCESS_DENIED;
        }
        registers->eax = changed;
        return DOS_OK;
    case MINOR_LOCK_LEVEL:
        registers->eax = volume_lock_level(volume_lock_of(letter));
        registers->ecx = volume_lock_permissions(volume_lock_of(letter));
        return DOS_OK;
    default:
        return DOS_INVALID_FUNCTION;
    }
    if (error == DOS_OK) {
        registers->eax = 0;
    }

    return error;
}

/*
 * A call of code 1 is INT 21h's 44h, whatever AH says: asked for 30h, DOS's
 * version, Windows 95 answers 0x80D3, 4400h's device data for the console on
 * handle 0 (Q111VW32 dos_version; PROVISIONAL past that handle).
 */
static uint32_t dos_ioctl(Registers *registers)
{
    switch (registers->eax & 0xFFU) {
    case IOCTL_BLOCK:
        return block_ioctl(registers);
    case IOCTL_DEVICE_DATA:
        if ((registers->ebx & 0xFFFFU) >= CONSOLE_HANDLES) {
            return DOS_INVALID_HANDLE;
        }
        registers->eax = CONSOLE_DEVICE_DATA;
        registers->edx = CONSOLE_DEVICE_DATA;
        return DOS_OK;
    default:
        return DOS_INVALID_FUNCTION;
    }
}

/* ---- sectors --------------------------------------------------------------------------------- */

static bool buffer_usable(const DiskIo *io, bool write)
{
    void *buffer = (void *) (uintptr_t) io->buffer;
    uint32_t size = io->count * SECTOR_SIZE;

    return size == 0 ||
           (write ? process_user_readable(buffer, size) : process_user_writable(buffer, size));
}

/*
 * The volume's sectors, or the disk's, into the program's buffer or out of
 * it, FS_SECTORS_MAX at a time. Each request says how many the whole call
 * moves, so one that runs past the end is refused before any (Q111VW32
 * across). The answer is a Win32 error, ERROR_NOACCESS for the buffer.
 */
static DWORD move_sectors(uint32_t letter, uint32_t base, const DiskIo *io, bool write)
{
    uint32_t done = 0;

    if (!buffer_usable(io, write)) {
        return ERROR_NOACCESS;
    }
    do {
        uint32_t left = io->count - done;
        uint32_t part = left < FS_SECTORS_MAX ? left : FS_SECTORS_MAX;
        const uint32_t arguments[4] = {base, io->start + done, part, left};
        void *buffer = (void *) (uintptr_t) (io->buffer + done * SECTOR_SIZE);
        FsSlot *slot =
            begin_drive(letter, write ? FS_OP_WRITE_SECTORS : FS_OP_READ_SECTORS, arguments);

        if (slot == NULL) {
            return ERROR_NOT_READY;
        }

        bool copied = !write || process_copy_in(slot->data, buffer, part * SECTOR_SIZE);
        DWORD error = ERROR_SUCCESS;

        if (copied) {
            slot->data_length = write ? part * SECTOR_SIZE : 0;
            error = ask(slot);
            copied = write || error != ERROR_SUCCESS ||
                     process_copy_out(buffer, slot->data, part * SECTOR_SIZE);
        }
        volume_end(slot);
        if (!copied) {
            return ERROR_NOACCESS;
        }
        if (error != ERROR_SUCCESS) {
            return error;
        }
        done += part;
    } while (done < io->count);

    return ERROR_SUCCESS;
}

/*
 * What INT 25h, INT 26h and 7305h share: the drive, then the DISKIO at EBX.
 * The old form, with the sectors in CX and DX for a disk of 32 MB or less, is
 * refused as DOS refuses it on a larger one (PROVISIONAL).
 */
static uint32_t absolute(const Registers *registers, uint32_t drive, bool write)
{
    uint32_t letter = letter_of(drive);
    uint8_t packed[10];
    DiskIo io;

    if (letter == 0 || (registers->ecx & 0xFFFFU) != DISKIO_FORM) {
        return DISK_NO_DRIVE;
    }
    if (!process_copy_in(packed, (const void *) (uintptr_t) registers->ebx, sizeof(packed))) {
        return BAD_POINTER;
    }
    io.start = get_u32(packed);
    io.count = get_u16(packed + 4);
    io.buffer = get_u32(packed + 6);

    DWORD moved = move_sectors(letter, FS_SECTORS_VOLUME, &io, write);

    return moved == ERROR_NOACCESS ? BAD_POINTER : disk_error(moved);
}

/* INT 25h and INT 26h know no FAT32 volume (Q111VW32 int25), and count drives from 0. */
static uint32_t old_absolute(const Registers *registers, bool write)
{
    uint32_t drive = (registers->eax & 0xFFU) + 1U;
    uint32_t letter = letter_of(drive);
    DiskShape shape;

    if (letter != 0 && drive_shape(letter, &shape) && shape.fat32) {
        return DOS_INVALID_FUNCTION;
    }

    return absolute(registers, drive, write);
}

/* 7303h: the free space in 32-bit counts, for a volume of any size (Q111VW32 space). */
static uint32_t free_space(const Registers *registers)
{
    const char *program_root = (const char *) (uintptr_t) registers->edx;
    uint8_t block[FREE_SPACE_SIZE];
    char root[2];
    DWORD error;

    if (!process_copy_in(root, program_root, sizeof(root))) {
        return BAD_POINTER;
    }

    uint32_t capital = (uint8_t) root[0] & ~0x20U;
    uint32_t letter =
        root[1] == ':' && capital >= 'A' && capital <= 'Z' ? letter_of(capital - 'A' + 1U) : 0;

    if (letter == 0) {
        return DOS_INVALID_DRIVE;
    }

    FsSlot *slot = ask_drive(letter, FS_OP_FREE_SPACE, NULL, &error);

    if (slot == NULL) {
        return DOS_INVALID_DRIVE;
    }

    uint32_t cluster = volume_read_once(&slot->results[0]);
    uint32_t bytes = volume_read_once(&slot->results[1]);
    uint32_t available = volume_read_once(&slot->results[2]);
    uint32_t total = volume_read_once(&slot->results[3]);

    volume_end(slot);
    memset(block, 0, sizeof(block));
    block[0] = FREE_SPACE_SIZE;
    put_u32(block + 4, cluster);
    put_u32(block + 8, bytes);
    put_u32(block + 12, available);
    put_u32(block + 16, total);
    /* The same in the disk's own sectors and clusters: no compressed volume here. */
    put_u32(block + 20, available * cluster);
    put_u32(block + 24, total * cluster);
    put_u32(block + 28, available);
    put_u32(block + 32, total);

    /* A buffer too short gets what it holds (PROVISIONAL). */
    uint32_t size = (registers->ecx & 0xFFFFU) < sizeof(block) ? registers->ecx & 0xFFFFU
                                                               : (uint32_t) sizeof(block);

    return process_copy_out((void *) (uintptr_t) registers->edi, block, size) ? DOS_OK
                                                                              : BAD_POINTER;
}

static uint32_t drive_info(const Registers *registers)
{
    switch (registers->eax & 0xFFFFU) {
    case DOS_FREE_SPACE:
        return free_space(registers);
    case DOS_ABSOLUTE:
        return absolute(registers, registers->edx & 0xFFU, (registers->esi & ABSOLUTE_WRITE) != 0);
    default:
        return DOS_INVALID_FUNCTION;
    }
}

/* ---- the disk beneath, which VWIN32 does not reach ------------------------------------------- */

static DWORD disk_information(uint32_t letter, void *program_buffer)
{
    DriveDisk disk;
    DWORD error = drive_disk(letter, &disk);

    if (error != ERROR_SUCCESS) {
        return error;
    }

    const DiskGeometry geometry = disk_geometry(letter, disk.sectors);
    const DiskInformation information = {
        .sectors = disk.sectors,
        .partition_first = disk.first,
        .partition_sectors = disk.length,
        .partition_type = disk.type,
        .mounted = disk.mounted ? 1U : 0U,
        .number = disk_number(letter),
        .heads = geometry.heads,
        .track_sectors = geometry.sectors,
    };

    return process_copy_out(program_buffer, &information, sizeof(information)) ? ERROR_SUCCESS
                                                                               : ERROR_NOACCESS;
}

/*
 * A new partition record leaves nothing of the volume there was, its shape
 * included: 440Dh's 60h gives the new partition's from then on.
 */
static DWORD disk_sectors(const DiskCall *call, uint32_t letter, bool write)
{
    const DiskIo io = {call->first, call->count, call->buffer};

    if (call->count > DISK_CALL_SECTORS_MAX) {
        return ERROR_INVALID_PARAMETER;
    }
    if (write && !volume_held_alone(letter)) {
        return ERROR_WRITE_PROTECT;
    }

    DWORD error = move_sectors(letter, FS_SECTORS_DISK, &io, write);

    if (write && error == ERROR_SUCCESS && call->first == 0 && call->count != 0) {
        shapes[letter - 'A'].known = false;
    }

    return error;
}

uint32_t k32_disk_serve(uint32_t request)
{
    DiskCall call;

    if (!process_copy_in(&call, (const void *) (uintptr_t) request, sizeof(call))) {
        return ERROR_NOACCESS;
    }

    uint32_t letter =
        call.letter >= 'A' && call.letter <= 'Z' ? letter_of(call.letter - 'A' + 1U) : 0;

    if (letter == 0) {
        return ERROR_INVALID_DRIVE;
    }

    switch (call.operation) {
    case DISK_CALL_INFORMATION:
        return disk_information(letter, (void *) (uintptr_t) call.buffer);
    case DISK_CALL_READ:
    case DISK_CALL_WRITE:
        return disk_sectors(&call, letter, call.operation == DISK_CALL_WRITE);
    default:
        return ERROR_INVALID_FUNCTION;
    }
}

/* ---- DeviceIoControl ------------------------------------------------------------------------- */

/* The registers a call goes in with, and comes back with; false when a pointer in them is bad. */
static bool serve(DWORD code, Registers *registers)
{
    uint32_t error;

    switch (code) {
    case VWIN32_DOS_IOCTL:
        error = dos_ioctl(registers);
        break;
    case VWIN32_INT25:
    case VWIN32_INT26:
        error = old_absolute(registers, code == VWIN32_INT26);
        break;
    case VWIN32_INT13:
        /* Q111VW32 int13: a hard disk's calls fail with the registers as they were. */
        registers->flags |= FLAG_CARRY;
        return true;
    default:
        error = drive_info(registers);
        break;
    }
    if (error == BAD_POINTER) {
        return false;
    }
    registers->flags = FLAGS_DONE;
    if (error != DOS_OK) {
        registers->eax = (registers->eax & 0xFFFF0000U) | error;
        registers->flags |= FLAG_CARRY;
    }

    return true;
}

static BOOL refuse(DWORD error)
{
    thread_set_last_error(error);

    return FALSE;
}

static bool has_code(DWORD code)
{
    return (code >= VWIN32_DOS_IOCTL && code <= VWIN32_INT13) || code == VWIN32_DRIVEINFO;
}

/*
 * Q111VW32 args; PROVISIONAL where it asked nothing: the pointers are touched
 * first, the output and the count as writes, each skipped when it is NULL or
 * its size 0; then a code of 0, a handle that names nothing, and one that
 * names no device. The rest is VWIN32's. An OVERLAPPED is not looked at: every
 * call is done when it answers (PROVISIONAL).
 */
BOOL WINAPI k32_DeviceIoControl(DWORD hDevice, DWORD dwIoControlCode, const void *lpInBuffer,
                                DWORD nInBufferSize, void *lpOutBuffer, DWORD nOutBufferSize,
                                DWORD *lpBytesReturned, void *lpOverlapped)
{
    (void) lpOverlapped;

    if ((lpInBuffer != NULL && nInBufferSize != 0 &&
         !process_user_readable(lpInBuffer, nInBufferSize)) ||
        (lpOutBuffer != NULL && nOutBufferSize != 0 &&
         !process_user_writable(lpOutBuffer, nOutBufferSize)) ||
        (lpBytesReturned != NULL &&
         !process_user_writable(lpBytesReturned, sizeof(*lpBytesReturned))) ||
        dwIoControlCode == 0) {
        return refuse(ERROR_INVALID_PARAMETER);
    }

    const Win32HandleEntry *entry = handle_table_find(process_handles(), hDevice);
    bool pseudo = hDevice == K32_PSEUDO_PROCESS || hDevice == K32_PSEUDO_THREAD;

    if (entry == NULL && !pseudo) {
        return refuse(ERROR_INVALID_HANDLE);
    }
    if (pseudo || entry->type != Win32HandleDriver) {
        return refuse(ERROR_INVALID_PARAMETER);
    }
    if (!has_code(dwIoControlCode)) {
        return refuse(ERROR_NOT_SUPPORTED);
    }

    Registers registers;
    const DWORD returned = sizeof(registers);

    if (nInBufferSize < sizeof(registers) || nOutBufferSize < sizeof(registers)) {
        return refuse(ERROR_INSUFFICIENT_BUFFER);
    }
    if (!process_copy_in(&registers, lpInBuffer, sizeof(registers)) ||
        !serve(dwIoControlCode, &registers) ||
        !process_copy_out(lpOutBuffer, &registers, sizeof(registers)) ||
        (lpBytesReturned != NULL &&
         !process_copy_out(lpBytesReturned, &returned, sizeof(returned)))) {
        return refuse(ERROR_INVALID_PARAMETER);
    }

    return TRUE;
}
