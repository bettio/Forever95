/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_FS_PROTOCOL_H_
#define _FOREVER95_FS_PROTOCOL_H_

/*
 * What the kernel and a file system's server say to each other (ADR-178).
 * The server offers a drive with 0xE005: a region of its own, laid out as
 * FsRegion, and a channel to the kernel. The kernel writes a request into a
 * free slot, marks it asked and notifies the server; the server answers in
 * the same slot, marks it answered and notifies the kernel. Requests from
 * different threads are in flight at once, one a slot; the server takes them
 * in the order of their sequence numbers. Both sides build from this header,
 * so neither can drift from the other.
 *
 * The protocol speaks Windows: names are ANSI, as a Win32 program gave them,
 * resolved by the kernel to full paths without the drive; times are FAT's
 * local DOS stamps; errors are Win32 error codes, produced by the server
 * where it knows what went wrong.
 */

#include <stdbool.h>
#include <stdint.h>

#define FS_REGION_MAGIC 0x53463539U
#define FS_REGION_VERSION 1U
#define FS_SLOTS 8U
#define FS_NAME_SIZE 260U
#define FS_DATA_SIZE 0x8000U
#define FS_ARGUMENTS 8U

/* A slot's state. */
#define FS_SLOT_FREE 0U
#define FS_SLOT_ASKED 1U
#define FS_SLOT_ANSWERED 2U

/*
 * The requests. Each names what it reads from arguments[] and answers in
 * results[]; a name is in name, a second one in name2.
 *
 * FS_OP_ATTRIBUTES: name. Out: results[0] the attributes.
 * FS_OP_FREE_SPACE: nothing. Out: results[0] sectors a cluster, [1] bytes a
 *   sector, [2] free clusters, [3] clusters: the volume's own numbers.
 * FS_OP_OPEN: name; arguments[0] the access (FS_ACCESS_*), [1] the sharing
 *   (FS_SHARE_*), [2] CreateFileA's disposition, [3] the attributes a file
 *   it makes gets, [4] FS_OPEN_* flags. Out: results[0] the open, the
 *   server's name for it until it is closed, [1] 1 when the file was there
 *   before, [2] its size.
 * FS_OP_CLOSE: arguments[0] an open. Its answer says nothing: the kernel
 *   tells it without waiting (volume_tell).
 * FS_OP_READ: arguments[0] an open, [1] where, [2] how many bytes, at most
 *   FS_DATA_SIZE. Out: the bytes in data, data_length how many.
 * FS_OP_WRITE: arguments[0] an open, [1] where, [2] how many bytes the
 *   whole write has left from there, the larger of it and data_length
 *   counting; the bytes in data, data_length how many. Out: results[0] how
 *   many were written.
 * FS_OP_SIZE: arguments[0] an open. Out: results[0] its file's size.
 * FS_OP_SET_END: arguments[0] an open, [1] the size its file gets.
 * FS_OP_FLUSH: arguments[0] an open.
 * FS_OP_MAKE_DIRECTORY, FS_OP_REMOVE_DIRECTORY, FS_OP_DELETE: name.
 * FS_OP_MOVE: name, and the name it gets in name2; arguments[0]
 *   FS_MOVE_REPLACES for a file that is to take the place of one that is
 *   there, which goes only once the other has its name, so that whatever
 *   fails leaves both; one that is open is ERROR_SHARING_VIOLATION then. With
 *   FS_MOVE_CONTENTS as well the one that is there keeps its entry, its names
 *   and its place in the folder, and gets all else of the file that comes:
 *   for a copy that was made beside it.
 * FS_OP_SET_ATTRIBUTES: name; arguments[0] the attributes, as
 *   SetFileAttributesA was given them.
 * FS_OP_FIND_FIRST: name, a directory's path and, after its last '\', a
 *   pattern. Out: results[0] the search, the server's name for it until it
 *   is closed; the first entry that matches in data, as FsFindEntry.
 * FS_OP_FIND_NEXT: arguments[0] a search. Out: the next entry in data;
 *   ERROR_NO_MORE_FILES past the last.
 * FS_OP_FIND_CLOSE: arguments[0] a search. Told without waiting, as a close.
 * FS_OP_INFORMATION: arguments[0] an open. Out: results[0] its file's
 *   attributes, [1] its size, [2] its creation stamp (FAT's date above its
 *   time), [3] the hundredths past that stamp's even second, with the access
 *   date above them, [4] its write stamp, [5] the volume's serial, [6] and [7]
 *   what tells the file from every other on the volume.
 * FS_OP_SET_TIMES: arguments[0] an open, [1] which times it sets
 *   (FS_TIMES_*), [2] the creation stamp, [3] its hundredths, [4] the access
 *   date, [5] the write stamp. A write stamp set stays through later writes
 *   and the file's close.
 * FS_OP_VOLUME: nothing. Out: results[0] the volume's serial, [1] its FAT
 *   (12, 16 or 32), or FS_VOLUME_CDFS for a disc's ISO 9660 (ADR-467), [2]
 *   its flags and [3] its longest name, each 0 for FAT's; its label in data,
 *   ANSI and ended by a NUL, empty when it has none.
 * FS_OP_LOCK, FS_OP_UNLOCK: arguments[0] an open, [1] where a range of its
 *   file starts, [2] its length. A lock belongs to the open, which reads and
 *   writes it alone, and goes with the open's close.
 * FS_OP_COPY: name, the file copied, and the copy's name in name2;
 *   arguments[0] FS_COPY_* for a copy's name that is there.
 * FS_OP_MOUNT: nothing. The volume is mounted, or was already: until a mount
 *   answers 0, every request but those of the disk below is refused, as
 *   fs_drive_error.h says: for a drive with no medium, or, once a mount has
 *   found no FAT on the disk, for one with no file system. A mount that fails
 *   says why: ERROR_NOT_READY for a disk with no medium, ERROR_NOT_DOS_DISK
 *   for one with no FAT on it, ERROR_GEN_FAILURE for anything else
 *   (ADR-183).
 * FS_OP_UNMOUNT: nothing. Every open and every search is closed, what FatFs
 *   held of a file written to the disk first, and the volume unmounted, or
 *   it was already: until the next mount, the drive answers as one with no
 *   medium. The kernel's names for those opens and searches name nothing from
 *   then on (ADR-183).
 * FS_OP_ACCESSED: arguments[0] an open. Its file's access is dated today, as
 *   a close dates it, for a handle closed while another handle names the
 *   same open (ADR-205). Told without waiting, as a close.
 * FS_OP_DISK: nothing. Out: results[0] the disk's sectors, [1] the first
 *   sector of the volume's partition and [2] its sectors, both 0 for a disk
 *   with no FAT partition, [3] the partition's type byte, [4] 1 while the
 *   volume is mounted (ADR-601).
 * FS_OP_READ_SECTORS: arguments[0] what the first is counted from, the
 *   volume's start or the disk's (FS_SECTORS_*), [1] the first, [2] how many,
 *   at most FS_SECTORS_MAX, [3] how many the call this is a part of still
 *   moves from there. Out: the sectors in data, data_length their bytes.
 *   ERROR_SECTOR_NOT_FOUND when any of those [3] lies past the volume's end,
 *   or the disk's; ERROR_ACCESS_DENIED when one asked for by the disk's own
 *   numbers lies in a partition, whatever its type.
 * FS_OP_WRITE_SECTORS: arguments as FS_OP_READ_SECTORS's; the sectors in
 *   data, data_length their bytes. They are on the disk itself when it
 *   answers, and the volume's files are read from the disk again. A new
 *   partition record, the disk's sector 0, unmounts the volume.
 * FS_OP_REMOUNT: nothing. FS_OP_UNMOUNT and FS_OP_MOUNT in one, for a volume
 *   whose sectors were written past its files (ADR-602). It answers as the
 *   mount does, and may be told without waiting, as a close.
 * These four are answered whether the volume is mounted or not, by a server
 * of a disk: a partition that is not formatted yet has no volume to mount.
 */
#define FS_OP_ATTRIBUTES 1U
#define FS_OP_FREE_SPACE 2U
#define FS_OP_OPEN 3U
#define FS_OP_CLOSE 4U
#define FS_OP_READ 5U
#define FS_OP_WRITE 6U
#define FS_OP_SIZE 7U
#define FS_OP_SET_END 8U
#define FS_OP_FLUSH 9U
#define FS_OP_MAKE_DIRECTORY 10U
#define FS_OP_REMOVE_DIRECTORY 11U
#define FS_OP_DELETE 12U
#define FS_OP_MOVE 13U
#define FS_OP_SET_ATTRIBUTES 14U
#define FS_OP_FIND_FIRST 15U
#define FS_OP_FIND_NEXT 16U
#define FS_OP_FIND_CLOSE 17U
#define FS_OP_INFORMATION 18U
#define FS_OP_SET_TIMES 19U
#define FS_OP_VOLUME 20U
#define FS_OP_LOCK 21U
#define FS_OP_UNLOCK 22U
#define FS_OP_COPY 23U
#define FS_OP_MOUNT 24U
#define FS_OP_UNMOUNT 25U
#define FS_OP_ACCESSED 26U
#define FS_OP_DISK 27U
#define FS_OP_READ_SECTORS 28U
#define FS_OP_WRITE_SECTORS 29U
#define FS_OP_REMOUNT 30U

/*
 * Whether a request carries the moment it was asked, for the server to date an
 * entry by. The clock chip is slow to read, so one that changes no entry goes
 * without it, and so does a write, whose file is dated when what it wrote
 * lands: at the close, a flush, or a read of the disk's own sectors.
 */
static inline bool fs_op_carries_moment(uint32_t op)
{
    switch (op) {
    case FS_OP_ATTRIBUTES:
    case FS_OP_FREE_SPACE:
    case FS_OP_READ:
    case FS_OP_WRITE:
    case FS_OP_SIZE:
    case FS_OP_FIND_FIRST:
    case FS_OP_FIND_NEXT:
    case FS_OP_FIND_CLOSE:
    case FS_OP_INFORMATION:
    case FS_OP_VOLUME:
    case FS_OP_LOCK:
    case FS_OP_UNLOCK:
    case FS_OP_DISK:
        return false;
    default:
        return true;
    }
}

/* FS_OP_VOLUME's file system for a disc's ISO 9660, which a program is told is CDFS. */
#define FS_VOLUME_CDFS 9660U

/* What FS_OP_READ_SECTORS and FS_OP_WRITE_SECTORS count from, and the most they move. */
#define FS_SECTORS_VOLUME 0U
#define FS_SECTORS_DISK 1U
#define FS_SECTOR_SIZE 512U
#define FS_SECTORS_MAX (FS_DATA_SIZE / FS_SECTOR_SIZE)

/* The times FS_OP_SET_TIMES sets. */
#define FS_TIMES_CREATION 1U
#define FS_TIMES_ACCESS 2U
#define FS_TIMES_WRITE 4U

/* An open's access and sharing, Win32's GENERIC_* and FILE_SHARE_* made bits. */
#define FS_ACCESS_READ 1U
#define FS_ACCESS_WRITE 2U
#define FS_SHARE_READ 1U
#define FS_SHARE_WRITE 2U

/* Onto a name that is there: a file is written over, but not a read-only one; refused; any is. */
#define FS_COPY_REPLACES 0U
#define FS_COPY_REFUSES 1U
#define FS_COPY_REPLACES_ANY 2U

/* What a move may do besides (bits). */
#define FS_MOVE_REPLACES 1U
#define FS_MOVE_CONTENTS 4U

/* The file goes when its last open is closed. */
#define FS_OPEN_DELETE_ON_CLOSE 1U

typedef struct
{
    uint32_t state;
    uint32_t sequence;
    uint32_t op;
    /*
     * When it was asked, or zeros (fs_op_carries_moment): FAT's local date and
     * time, and the hundredths of a second past it.
     */
    uint16_t dos_date;
    uint16_t dos_time;
    uint32_t hundredths;
    uint32_t arguments[FS_ARGUMENTS];
    char name[FS_NAME_SIZE];
    char name2[FS_NAME_SIZE];
    /* The Win32 error, 0 for success. */
    uint32_t error;
    uint32_t results[FS_ARGUMENTS];
    uint32_t data_length;
    uint8_t data[FS_DATA_SIZE];
} FsSlot;

/*
 * What drive a server's region offers (ADR-467): a fixed disk unless it says
 * a CD-ROM drive, which a program is told it is whether a disc is in or not.
 */
#define FS_DRIVE_FIXED 0U
#define FS_DRIVE_CD_ROM 1U

typedef struct
{
    uint32_t magic;
    uint32_t version;
    uint32_t slots;
    uint32_t kind;
    FsSlot slot[FS_SLOTS];
} FsRegion;

/*
 * An entry a search found: its attributes, its times as FAT keeps them (the
 * creation time to the hundredth, the access time a date alone), its size,
 * and its names in ANSI: the long name, and the alias, empty when the long
 * name is the entry's only one.
 */
#define FS_ALIAS_SIZE 14U

typedef struct
{
    uint32_t attributes;
    uint16_t created_date;
    uint16_t created_time;
    uint32_t created_hundredths;
    uint16_t accessed_date;
    uint16_t written_date;
    uint16_t written_time;
    uint16_t reserved;
    uint32_t size;
    char name[FS_NAME_SIZE];
    char alias[FS_ALIAS_SIZE];
} FsFindEntry;

_Static_assert(sizeof(FsFindEntry) <= FS_DATA_SIZE, "an entry fits a slot's data");

#endif /* _FOREVER95_FS_PROTOCOL_H_ */
