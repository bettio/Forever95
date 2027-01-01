/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The FAT server (ADR-178, ADR-181): FatFs over a block driver's disk,
 * answering the kernel's requests for its drive, C: unless its start list
 * gives it another letter (ADR-195). It offers the drive in init() and mounts
 * the volume when it is asked to (ADR-183): by init, or by the kernel itself
 * in a boot without one. Until a mount works, the drive is not ready, and a
 * disk it cannot mount it says so on its debug line.
 *
 * Every Win32 error is produced here, by the request that meets it, from
 * what FatFs said and what the request was: FatFs's results are not Win32's,
 * and the same result means different errors to different calls.
 */

#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "ff.h"

#include "diskio.h"
#include "entries.h"
#include "fat.h"
#include "files.h"
#include "forever95/block.h"
#include "forever95/fs_drive_error.h"
#include "forever95/fs_server.h"
#include "microkit.h"
#include "names.h"
#include "search.h"
#include "sectors.h"
#include "win32_errors.h"

/* What a file with no attribute set reads as. */
#define ATTRIBUTE_NORMAL 0x80U

/* Where the start list maps the region the drive is offered with, and its size. */
uintptr_t requests_at;
uintptr_t requests_size;

/*
 * The drive's letter: C, unless the start list patches this section for one
 * server of several (ADR-195). Not const, so that the compiler reads it.
 */
char fat_config[1] __attribute__((section(".fat_config"))) = {'C'};

static FATFS volume;
static bool mounted;
/* Why, while it is not: a disk with no file system answers other errors than one never mounted. */
static uint32_t unmounted_reason = FS_DRIVE_NO_MEDIUM;
/*
 * The moment of the request being answered, which FatFs stamps every change
 * with, and the hundredths past its even second, which a creation keeps.
 */
static DWORD request_stamp;
static BYTE request_hundredths;
static char path[NAMES_UTF8_SIZE];
static char path2[NAMES_UTF8_SIZE];

static FsRegion *requests(void)
{
    return (FsRegion *) requests_at;
}

DWORD get_fattime(void)
{
    return request_stamp;
}

BYTE get_fattime10(void)
{
    return request_hundredths;
}

/* A line of the debug output with a number in it. */
static void say(const char *before, uint32_t value, const char *after)
{
    char digits[11];
    uint32_t length = 0;

    do {
        digits[length++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);

    microkit_dbg_puts(before);
    while (length != 0) {
        microkit_dbg_putc(digits[--length]);
    }
    microkit_dbg_puts(after);
}

FATFS *fat_volume(void)
{
    return mounted ? &volume : NULL;
}

void fat_say_drive(const char *after)
{
    microkit_dbg_putc(fat_config[0]);
    microkit_dbg_putc(':');
    microkit_dbg_puts(after);
}

void init(void)
{
    FsRegion *region = requests();

    if (requests_size < sizeof(FsRegion)) {
        fat_say_drive(" has no room for its requests\n");
        return;
    }
    /*
     * A letter past C: is a disk's only while the disk is there, as Windows 95
     * gives a second disk a letter only when it finds the disk; C: is always
     * offered, and init asks about it when it cannot be mounted (ADR-195's
     * amendment, ADR-183).
     */
    if (fat_config[0] != 'C' && !fat_disk_there()) {
        fat_say_drive(" has no disk\n");
        return;
    }
    region->magic = FS_REGION_MAGIC;
    region->version = FS_REGION_VERSION;
    region->slots = FS_SLOTS;

    if (forever95_offer_drive(fat_config[0], region, FAT_KERNEL_CHANNEL) != 1) {
        fat_say_drive(" has a server already\n");
    }
}

/*
 * Why a mount failed, for init to say (PROVISIONAL: what Windows 95 tells a
 * program of a drive it cannot mount is unmeasured).
 */
static uint32_t mount_error(FRESULT result)
{
    switch (result) {
    case FR_NOT_READY:
        return ERROR_NOT_READY;
    case FR_NO_FILESYSTEM:
        return ERROR_NOT_DOS_DISK;
    default:
        return ERROR_GEN_FAILURE;
    }
}

static void answer_mount(FsSlot *slot)
{
    if (mounted) {
        return;
    }

    FRESULT result = f_mount(&volume, "", 1);

    unmounted_reason = result == FR_NO_FILESYSTEM ? FS_DRIVE_NO_FILE_SYSTEM : FS_DRIVE_NO_MEDIUM;
    if (result != FR_OK) {
        fat_say_drive(" cannot be mounted: ");
        say("FatFs says ", result, "\n");
        slot->error = mount_error(result);
        return;
    }
    mounted = true;
    fat_say_drive(" mounted, ");
    say("", volume.csize, " sectors a cluster\n");
}

/*
 * FatFs writes the sector of the FAT or of a folder that it has changed as its
 * calls end, but for one that fails on the way: that one keeps it, to be
 * dropped by an unmount or a write past the files. It is written here, the
 * FAT's in both of its copies.
 */
static void put_down_window(void)
{
    if (volume.wflag == 0 || disk_write(0, volume.win, volume.winsect, 1) != RES_OK) {
        return;
    }
    volume.wflag = 0;
    if (volume.winsect - volume.fatbase < volume.fsize && volume.n_fats == 2) {
        (void) disk_write(0, volume.win, volume.winsect + volume.fsize, 1);
    }
}

/* Init's unmount at shut down: nothing FatFs holds is lost with the machine. */
void fat_unmount(void)
{
    if (!mounted) {
        return;
    }
    search_close_all();
    files_close_all();
    /* Once more, where the disk would not take it when it was to be written. */
    put_down_window();
    f_mount(NULL, "", 0);
    mounted = false;
    unmounted_reason = FS_DRIVE_NO_MEDIUM;
    fat_say_drive(" unmounted\n");
}

/* PROVISIONAL past 2 and 3. */
uint32_t fat_name_error(FRESULT result)
{
    switch (result) {
    case FR_NO_FILE:
        return ERROR_FILE_NOT_FOUND;
    case FR_NO_PATH:
        return ERROR_PATH_NOT_FOUND;
    case FR_INVALID_NAME:
        return ERROR_INVALID_NAME;
    default:
        return ERROR_GEN_FAILURE;
    }
}

/* The name a request carries, as FatFs takes it; false when it cannot be one. */
static bool take_name(FsSlot *slot)
{
    slot->name[FS_NAME_SIZE - 1] = '\0';

    return names_to_utf8(slot->name, path, sizeof(path));
}

/* The root, however many '\\' it is written with (Q138ODD attributes). */
static bool is_root(const char *name)
{
    size_t at = 0;

    while (name[at] == '\\') {
        at++;
    }

    return at != 0 && name[at] == '\0';
}

static bool ends_in_separator(const char *name)
{
    size_t length = strlen(name);

    return length != 0 && name[length - 1] == '\\';
}

/* A '\\' at the end of a name, dropped; two are no path (Q138ODD). */
static bool drop_separator(FsSlot *slot)
{
    if (ends_in_separator(path)) {
        path[strlen(path) - 1] = '\0';
    }
    if (ends_in_separator(path)) {
        slot->error = ERROR_PATH_NOT_FOUND;
        return false;
    }

    return true;
}

/* The second name a request carries, as FatFs takes it, into path2. */
static bool take_name2(FsSlot *slot)
{
    slot->name2[FS_NAME_SIZE - 1] = '\0';

    return names_to_utf8(slot->name2, path2, sizeof(path2));
}

/*
 * FatFs keeps no entry for the root, so its attributes are a directory's and
 * nothing else. A file with no attribute reads as FILE_ATTRIBUTE_NORMAL, and
 * a file's name ending in '\\' is a bad parameter (Q55FILE getattr).
 */
static void answer_attributes(FsSlot *slot)
{
    FILINFO info;

    if (!take_name(slot)) {
        slot->error = ERROR_INVALID_NAME;
        return;
    }
    if (is_root(slot->name)) {
        slot->results[0] = AM_DIR;
        return;
    }

    bool separator = ends_in_separator(path);

    if (!drop_separator(slot)) {
        return;
    }

    FRESULT result = f_stat(path, &info);

    /* Q77DRV lat: a name longer than a long name may be is 5, as an open's is. */
    if (result != FR_OK) {
        slot->error = result == FR_INVALID_NAME && names_too_long(path) ? ERROR_ACCESS_DENIED
                                                                        : fat_name_error(result);
        return;
    }
    if (separator && (info.fattrib & AM_DIR) == 0) {
        slot->error = ERROR_INVALID_PARAMETER;
        return;
    }
    slot->results[0] = info.fattrib != 0 ? info.fattrib : ATTRIBUTE_NORMAL;
}

/*
 * A request naming an entry: its name taken. A '\\' at its end is dropped by
 * the calls that make and remove a folder or set its attributes (Q56DIR
 * mk_slash, rm_slash); the others take a name that ends in one for no file's,
 * and answer @p separator_error (Q138ODD).
 */
static bool take_entry(FsSlot *slot, uint32_t separator_error)
{
    if (!take_name(slot) || path[0] == '\0' || is_root(slot->name)) {
        slot->error = is_root(slot->name) ? ERROR_ACCESS_DENIED : ERROR_INVALID_NAME;
        return false;
    }
    if (separator_error != 0 && ends_in_separator(path)) {
        slot->error = separator_error;
        return false;
    }

    return drop_separator(slot);
}

/* The volume's own numbers; KERNEL32 decides what a program is told of them. */
static void answer_free_space(FsSlot *slot)
{
    DWORD free_clusters;
    FATFS *fs;
    FRESULT result = f_getfree("", &free_clusters, &fs);

    if (result != FR_OK) {
        slot->error = ERROR_GEN_FAILURE;
        return;
    }
    slot->results[0] = fs->csize;
    slot->results[1] = BLOCK_SECTOR_SIZE;
    slot->results[2] = free_clusters;
    slot->results[3] = fs->n_fatent - 2;
}

/* FS_OP_VOLUME: the label FatFs reads from the root's label entry, and the serial. */
static void answer_volume(FsSlot *slot)
{
    /* Eleven characters, each at most three bytes of UTF-8. */
    static char label[34];
    DWORD serial = 0;

    if (f_getlabel("", label, &serial) != FR_OK) {
        slot->error = ERROR_GEN_FAILURE;
        return;
    }
    names_from_utf8(label, (char *) slot->data, FS_DATA_SIZE);
    slot->data_length = (uint32_t) strlen((const char *) slot->data) + 1U;
    slot->results[0] = serial;
    slot->results[1] = volume.fs_type == FS_FAT12 ? 12U : volume.fs_type == FS_FAT16 ? 16U : 32U;
}

#ifdef FAT_ENDS_ON_DIE
/* A refused call ends a component without a word from it. */
static void end_now(void)
{
    unsigned int id = 0;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory");
}
#endif

/* The requests answered with nothing mounted: to mount, and those of the disk itself (ADR-601). */
static bool answered_unmounted(uint32_t op)
{
    switch (op) {
    case FS_OP_MOUNT:
    case FS_OP_UNMOUNT:
    case FS_OP_DISK:
    case FS_OP_READ_SECTORS:
    case FS_OP_WRITE_SECTORS:
    case FS_OP_REMOUNT:
        return true;
    default:
        return false;
    }
}

static uint32_t unmounted_error(const FsSlot *slot)
{
    return fs_drive_error(slot->op, is_root(slot->name), unmounted_reason);
}

static void answer(FsSlot *slot)
{
    request_stamp = ((DWORD) slot->dos_date << 16) | slot->dos_time;
    request_hundredths = (BYTE) (slot->hundredths < 200U ? slot->hundredths : 0U);
    slot->error = 0;
    if (slot->op != FS_OP_WRITE && slot->op != FS_OP_WRITE_SECTORS) {
        slot->data_length = 0;
    }
#ifdef FAT_ENDS_ON_DIE
    /* The test's server: a request naming \DIE ends it unanswered, as a crash would (ADR-184). */
    if (strcmp(slot->name, "\\DIE") == 0) {
        end_now();
    }
#endif
    if (!mounted && !answered_unmounted(slot->op)) {
        slot->error = unmounted_error(slot);
        slot->state = FS_SLOT_ANSWERED;
        return;
    }

    switch (slot->op) {
    case FS_OP_MOUNT:
        answer_mount(slot);
        break;
    case FS_OP_UNMOUNT:
        fat_unmount();
        break;
    case FS_OP_ATTRIBUTES:
        answer_attributes(slot);
        break;
    case FS_OP_FREE_SPACE:
        answer_free_space(slot);
        break;
    case FS_OP_OPEN:
        if (!take_name(slot) || path[0] == '\0') {
            slot->error = ERROR_INVALID_NAME;
        } else if (path[strlen(path) - 1] == '\\') {
            /* Q55FILE dir_slash: a name ending in '\\' names no file. */
            slot->error = ERROR_PATH_NOT_FOUND;
        } else {
            files_open(slot, path);
        }
        break;
    case FS_OP_CLOSE:
        files_close(slot);
        break;
    case FS_OP_ACCESSED:
        files_accessed(slot);
        break;
    case FS_OP_READ:
        files_read(slot);
        break;
    case FS_OP_WRITE:
        files_write(slot);
        break;
    case FS_OP_SIZE:
        files_size(slot);
        break;
    case FS_OP_SET_END:
        files_set_end(slot);
        break;
    case FS_OP_FLUSH:
        files_flush(slot);
        break;
    case FS_OP_INFORMATION:
        files_information(slot);
        break;
    case FS_OP_SET_TIMES:
        files_set_times(slot);
        break;
    case FS_OP_VOLUME:
        answer_volume(slot);
        break;
    case FS_OP_LOCK:
        files_lock(slot);
        break;
    case FS_OP_UNLOCK:
        files_unlock(slot);
        break;
    case FS_OP_COPY:
        if (!take_entry(slot, ERROR_INVALID_PARAMETER)) {
            break;
        }
        if (!take_name2(slot) || path2[0] == '\0' || ends_in_separator(path2)) {
            slot->error = ERROR_PATH_NOT_FOUND;
            break;
        }
        files_copy(slot, path, path2);
        break;
    case FS_OP_MAKE_DIRECTORY:
        if (take_entry(slot, 0)) {
            entries_make_directory(slot, path);
        }
        break;
    case FS_OP_REMOVE_DIRECTORY:
        if (take_entry(slot, 0)) {
            entries_remove_directory(slot, path);
        }
        break;
    case FS_OP_DELETE:
        if (take_entry(slot, ERROR_PATH_NOT_FOUND)) {
            entries_delete(slot, path);
        }
        break;
    case FS_OP_MOVE:
        if (!take_entry(slot, ERROR_PATH_NOT_FOUND)) {
            break;
        }
        if (!take_name2(slot) || path2[0] == '\0' || ends_in_separator(path2)) {
            slot->error = ERROR_PATH_NOT_FOUND;
            break;
        }
        entries_move(slot, path, path2);
        break;
    case FS_OP_SET_ATTRIBUTES:
        if (take_entry(slot, 0)) {
            entries_set_attributes(slot, path, ends_in_separator(slot->name));
        }
        break;
    case FS_OP_FIND_FIRST:
        search_first(slot);
        break;
    case FS_OP_FIND_NEXT:
        search_next(slot);
        break;
    case FS_OP_FIND_CLOSE:
        search_close(slot);
        break;
    case FS_OP_DISK:
        sectors_disk(slot);
        break;
    case FS_OP_READ_SECTORS:
        sectors_read(slot);
        break;
    case FS_OP_WRITE_SECTORS:
        sectors_write(slot);
        break;
    case FS_OP_REMOUNT:
        fat_unmount();
        answer_mount(slot);
        break;
    default:
        slot->error = ERROR_INVALID_FUNCTION;
        break;
    }
    if (mounted && slot->error != 0) {
        put_down_window();
    }
    slot->state = FS_SLOT_ANSWERED;
}

/* The asked slot with the lowest sequence number, or NULL: requests are answered as asked. */
static FsSlot *next_asked(void)
{
    FsSlot *next = NULL;

    for (uint32_t i = 0; i < FS_SLOTS; i++) {
        FsSlot *slot = &requests()->slot[i];

        if (slot->state == FS_SLOT_ASKED &&
            (next == NULL || (int32_t) (slot->sequence - next->sequence) < 0)) {
            next = slot;
        }
    }

    return next;
}

void notified(microkit_channel ch)
{
    FsSlot *slot;
    bool answered = false;

    if (ch != FAT_KERNEL_CHANNEL) {
        return;
    }
    while ((slot = next_asked()) != NULL) {
        answer(slot);
        answered = true;
    }
    if (answered) {
        microkit_notify(FAT_KERNEL_CHANNEL);
    }
}
