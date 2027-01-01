/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * One FatFs FIL for each open file, however many opens name it, so every
 * open sees the size and the bytes the last write left; a file is told from
 * another by where its directory entry is. Each open keeps the access and
 * sharing it asked for, which decide whether the next open of the same file
 * may be had (Q55FILE share). Reads and writes come with their own offset:
 * the position is the kernel's, shared by every handle to one open.
 */

#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "calendar.h"
#include "ff.h"

#include "entries.h"
#include "fat.h"
#include "files.h"
#include "names.h"
#include "sharing.h"
#include "win32_errors.h"

/* CreateFileA's dispositions. */
#define CREATE_NEW 1U
#define CREATE_ALWAYS 2U
#define OPEN_EXISTING 3U
#define OPEN_ALWAYS 4U
#define TRUNCATE_EXISTING 5U

/* The attributes a program may give a file it makes; FatFs adds the archive bit itself. */
#define CREATED_ATTRIBUTES (AM_RDO | AM_HID | AM_SYS)

/* What Win32 reads for a file with no attribute set. */
#define FILE_ATTRIBUTE_NORMAL 0x80U

/* The attributes a file's entry keeps through a truncation. */
#define KEPT_ATTRIBUTES (AM_RDO | AM_HID | AM_SYS | AM_ARC)

typedef struct
{
    bool in_use;
    FIL file;
    /* Where its directory entry is: what tells it from every other file. */
    LBA_t entry_sector;
    uint32_t entry_offset;
    uint32_t opens;
    /* An open asked for it to go with its last open (FILE_FLAG_DELETE_ON_CLOSE). */
    bool delete_on_close;
    /* Its entry has the archive bit since it was last opened. */
    bool archived;
    /*
     * Times SetFileTime set through one of its opens: an access date its closes
     * keep, and a write stamp later writes and its close keep (Q55FILE wset).
     */
    bool access_set;
    bool write_set;
    DWORD write_stamp;
    /*
     * Made by one of its opens, and changed through them since: written, cut
     * or grown, or emptied when opened (ADR-205). Each stamps its write time.
     */
    bool made;
    bool changed;
    char path[NAMES_UTF8_SIZE];
} FatFile;

typedef struct
{
    bool in_use;
    uint32_t generation;
    FatFile *file;
    uint32_t access;
    uint32_t share;
    /* This open asked for its file's delete on close. */
    bool delete_on_close;
} FatOpen;

static FatFile files[FILES_MAX];
static FatOpen opens[FILES_OPENS_MAX];
static SharingLock lock_table[FILES_LOCKS_MAX];
static const SharingLocks locks = {lock_table, FILES_LOCKS_MAX};

/* The generations an open's name holds, above its slot's 8 bits. */
#define OPEN_GENERATIONS 0x00FFFFFFU

/* An open's name: its slot's index below its generation, so a closed one names nothing again. */
static uint32_t open_id(const FatOpen *open)
{
    return (open->generation << 8) | (uint32_t) (open - opens);
}

static FatOpen *open_named(uint32_t id)
{
    uint32_t index = id & 0xFFU;

    if (index >= FILES_OPENS_MAX || !opens[index].in_use || opens[index].generation != id >> 8) {
        return NULL;
    }

    return &opens[index];
}

static FatOpen *open_of(FsSlot *slot)
{
    FatOpen *open = open_named(slot->arguments[0]);

    if (open == NULL) {
        slot->error = ERROR_INVALID_HANDLE;
    }

    return open;
}

static bool shared_with_all(const FatFile *file, uint32_t access, uint32_t share)
{
    for (uint32_t i = 0; i < FILES_OPENS_MAX; i++) {
        if (opens[i].in_use && opens[i].file == file &&
            !sharing_allows(access, share, opens[i].access, opens[i].share)) {
            return false;
        }
    }

    return true;
}

static FatFile *free_file(void)
{
    for (uint32_t i = 0; i < FILES_MAX; i++) {
        if (!files[i].in_use) {
            return &files[i];
        }
    }

    return NULL;
}

static FatOpen *free_open(void)
{
    for (uint32_t i = 0; i < FILES_OPENS_MAX; i++) {
        if (!opens[i].in_use) {
            return &opens[i];
        }
    }

    return NULL;
}

static void place_of(FatFile *file)
{
    file->entry_sector = file->file.dir_sect;
    file->entry_offset = (uint32_t) (file->file.dir_ptr - file->file.obj.fs->win);
}

/* A slot taken for a file just opened: its place, and nothing asked of it yet. */
static void begin_file(FatFile *file, const char *path)
{
    place_of(file);
    file->in_use = true;
    file->opens = 0;
    file->delete_on_close = false;
    file->archived = false;
    file->access_set = false;
    file->write_set = false;
    file->write_stamp = 0;
    file->made = false;
    file->changed = false;
    memcpy(file->path, path, strlen(path) + 1);
}

/* The file already open where the entry just found lies, or NULL. */
static FatFile *open_file_at(LBA_t sector, uint32_t offset)
{
    for (uint32_t i = 0; i < FILES_MAX; i++) {
        if (files[i].in_use && files[i].entry_sector == sector && files[i].entry_offset == offset) {
            return &files[i];
        }
    }

    return NULL;
}

/*
 * The file a name that exists names: one already open, or a slot opened for
 * it now. A read-only file is opened for reading only, as no open may write
 * it; any other, for both, whatever this open asked, as later opens may.
 */
static FatFile *file_named(const char *path, BYTE attributes, uint32_t *error_out)
{
    FatFile *file = free_file();

    if (file == NULL) {
        *error_out = ERROR_TOO_MANY_OPEN_FILES;
        return NULL;
    }

    BYTE mode = FA_OPEN_EXISTING | FA_READ | ((attributes & AM_RDO) != 0 ? 0 : FA_WRITE);
    FRESULT result = f_open(&file->file, path, mode);

    if (result != FR_OK) {
        *error_out = fat_name_error(result);
        return NULL;
    }

    FatFile *open =
        open_file_at(file->file.dir_sect, (uint32_t) (file->file.dir_ptr - file->file.obj.fs->win));

    if (open != NULL) {
        /* Nothing was written through it, so closing writes nothing either. */
        f_close(&file->file);
        return open;
    }
    begin_file(file, path);

    return file;
}

bool files_is_open(const char *path)
{
    static FIL probe;

    if (f_open(&probe, path, FA_OPEN_EXISTING | FA_READ) != FR_OK) {
        return false;
    }

    bool open =
        open_file_at(probe.dir_sect, (uint32_t) (probe.dir_ptr - probe.obj.fs->win)) != NULL;

    f_close(&probe);

    return open;
}

/* A file made for an open, with the attributes asked for and the archive bit. */
static FatFile *file_made(const char *path, uint32_t attributes, uint32_t *error_out)
{
    FatFile *file = free_file();

    if (file == NULL) {
        *error_out = ERROR_TOO_MANY_OPEN_FILES;
        return NULL;
    }

    FRESULT result = f_open(&file->file, path, FA_CREATE_NEW | FA_READ | FA_WRITE);

    /* Q72FLOP fill and mk_one: a directory with no room for the name's entries is 82. */
    if (result != FR_OK) {
        *error_out = result == FR_DENIED ? ERROR_CANNOT_MAKE : fat_name_error(result);
        return NULL;
    }
    if ((attributes & CREATED_ATTRIBUTES) != 0) {
        f_chmod(path, (BYTE) ((attributes & CREATED_ATTRIBUTES) | AM_ARC),
                CREATED_ATTRIBUTES | AM_ARC);
    }
    begin_file(file, path);
    file->made = true;
    file->changed = true;

    return file;
}

/*
 * Q55FILE written: a write sets the archive bit in the file's entry at once,
 * though its size and time wait for the file's close.
 */
static void mark_archived(FatFile *file)
{
    if (!file->archived) {
        f_chmod(file->path, AM_ARC, AM_ARC);
        file->archived = true;
    }
}

/*
 * Times into a file's entry, those FU_* names, whatever their date: FatFs's
 * f_utime as patch 04 makes it, which takes a date of 0 when asked.
 */
static FRESULT put_times(const char *path, BYTE which, DWORD write, DWORD creation, BYTE hundredths,
                         WORD accessed)
{
    FILINFO times;

    memset(&times, 0, sizeof(times));
    times.utime = which;
    times.fdate = (WORD) (write >> 16);
    times.ftime = (WORD) write;
    times.crdate = (WORD) (creation >> 16);
    times.crtime = (WORD) creation;
    times.crtime10 = hundredths;
    times.acdate = accessed;

    return f_utime(path, &times);
}

/*
 * A sync stamps a file changed since it was opened with the moment it lands,
 * every time, so a close after a flush stamps again (Q76STAMP flushstamp); a
 * file made gets the even second after that moment (Q76STAMP now). A write
 * stamp SetFileTime gave stays, as it did through later writes and the close
 * on Windows 95 (Q55FILE wset).
 */
static FRESULT sync_kept(FatFile *file)
{
    FRESULT result = f_sync(&file->file);

    if (result != FR_OK) {
        return result;
    }
    if (file->write_set) {
        return put_times(file->path, FU_WRITE, file->write_stamp, 0, 0, 0);
    }
    if (file->changed) {
        DWORD stamp = get_fattime();

        return put_times(file->path, FU_WRITE, file->made ? calendar_dos_after(stamp) : stamp, 0, 0,
                         0);
    }

    return result;
}

/* A file no open names any more is closed, and deleted if an open asked for that. */
static void settle(FatFile *file)
{
    if (file->opens != 0) {
        return;
    }
    if (file->delete_on_close) {
        f_close(&file->file);
        f_unlink(file->path);
    } else {
        sync_kept(file);
        f_close(&file->file);
    }
    file->in_use = false;
}

/*
 * Q55FILE disp and open: what each disposition does with a file that is
 * there and one that is not, a directory refused, a read-only file never
 * opened for writing nor made anew, and a truncation only through an open
 * that writes; then the sharing, before anything is changed.
 */
void files_open(FsSlot *slot, const char *path)
{
    uint32_t access = slot->arguments[0] & (FS_ACCESS_READ | FS_ACCESS_WRITE);
    uint32_t share = slot->arguments[1] & (FS_SHARE_READ | FS_SHARE_WRITE);
    uint32_t disposition = slot->arguments[2];
    FILINFO info;
    FRESULT found = f_stat(path, &info);
    bool exists = found == FR_OK;
    uint32_t error = 0;

    /*
     * Q72FLOP lname: a name of 256 characters, one past the longest a long
     * name may be, is 5, where FatFs finds it invalid as it finds a character
     * no name may hold (PROVISIONAL: only a file made in the root was
     * measured).
     */
    if (!exists && found != FR_NO_FILE) {
        slot->error = found == FR_INVALID_NAME && names_too_long(path) ? ERROR_ACCESS_DENIED
                                                                       : fat_name_error(found);
        return;
    }
    if (exists && (info.fattrib & AM_DIR) != 0) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }
    if (disposition < CREATE_NEW || disposition > TRUNCATE_EXISTING) {
        slot->error = ERROR_INVALID_PARAMETER;
        return;
    }
    if (exists && disposition == CREATE_NEW) {
        slot->error = ERROR_FILE_EXISTS;
        return;
    }
    if (!exists && (disposition == OPEN_EXISTING || disposition == TRUNCATE_EXISTING)) {
        slot->error = ERROR_FILE_NOT_FOUND;
        return;
    }

    bool truncating = exists && (disposition == CREATE_ALWAYS || disposition == TRUNCATE_EXISTING);

    if (exists && (info.fattrib & AM_RDO) != 0 &&
        ((access & FS_ACCESS_WRITE) != 0 || disposition == CREATE_ALWAYS)) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }
    if (disposition == TRUNCATE_EXISTING && (access & FS_ACCESS_WRITE) == 0) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }

    FatOpen *open = free_open();

    if (open == NULL) {
        slot->error = ERROR_TOO_MANY_OPEN_FILES;
        return;
    }

    FatFile *file = exists ? file_named(path, info.fattrib, &error)
                           : file_made(path, slot->arguments[3], &error);

    if (file == NULL) {
        slot->error = error;
        return;
    }
    if (!shared_with_all(file, access, share)) {
        settle(file);
        slot->error = ERROR_SHARING_VIOLATION;
        return;
    }
    if (truncating) {
        /*
         * Q55FILE hidden and always_attr: the file keeps the attributes it had,
         * those asked for ignored, and gains no archive bit, which FatFs's sync
         * sets. Q76STAMP always: it keeps its times too, through the entry and
         * the handle, until a close stamps the write time, which an emptied
         * file's does (nowrite) and an empty one's does not (Q70FIO truncate).
         */
        f_lseek(&file->file, 0);
        f_truncate(&file->file);
        f_sync(&file->file);
        f_chmod(path, info.fattrib & KEPT_ATTRIBUTES, KEPT_ATTRIBUTES);
        put_times(path, FU_WRITE | FU_ACCESS, (DWORD) info.fdate << 16 | info.ftime, 0, 0,
                  info.acdate);
        if (info.fsize != 0) {
            file->changed = true;
        }
    }

    open->in_use = true;
    open->generation = (open->generation + 1) & OPEN_GENERATIONS;
    open->file = file;
    open->access = access;
    open->share = share;
    open->delete_on_close = (slot->arguments[4] & FS_OPEN_DELETE_ON_CLOSE) != 0;
    file->opens++;
    if (open->delete_on_close) {
        file->delete_on_close = true;
    }

    slot->results[0] = open_id(open);
    slot->results[1] = exists ? 1U : 0U;
    slot->results[2] = (uint32_t) f_size(&file->file);
}

/*
 * Every open given up and every file written and closed, for an unmount
 * (ADR-183). A delete on close asked for is not done, and no access date is
 * stamped: nobody closed the files (PROVISIONAL).
 */
void files_close_all(void)
{
    for (uint32_t i = 0; i < FILES_OPENS_MAX; i++) {
        if (opens[i].in_use) {
            sharing_unlock_all(&locks, &opens[i]);
            opens[i].in_use = false;
        }
    }
    for (uint32_t i = 0; i < FILES_MAX; i++) {
        if (files[i].in_use) {
            sync_kept(&files[i]);
            f_close(&files[i].file);
            files[i].in_use = false;
        }
    }
}

bool files_sync_all(void)
{
    bool synced = true;

    for (uint32_t i = 0; i < FILES_MAX; i++) {
        if (files[i].in_use && f_sync(&files[i].file) != FR_OK) {
            synced = false;
        }
    }

    return synced;
}

/* FatFs reads a file's sector again when its buffer holds none: 0 is none. */
void files_forget_sectors(void)
{
    for (uint32_t i = 0; i < FILES_MAX; i++) {
        if (files[i].in_use) {
            files[i].file.sect = 0;
        }
    }
}

/*
 * Q70FIO stamp: a close dates the file's last access today, a write or not
 * (open_only, write_closed; the date stays while it is open, write_open),
 * unless SetFileTime set the access date through one of its opens, which
 * the close keeps (Q55FILE all, access_only; Q70FIO's set times). Q76STAMP
 * access: so does a handle's close while another handle names the open.
 */
static void date_access(FatFile *file)
{
    if (!file->access_set) {
        put_times(file->path, FU_ACCESS, 0, 0, 0, (WORD) (get_fattime() >> 16));
    }
}

/*
 * Q70FIO doc2: a delete on close an open asked for is lost when that open
 * closes while another is still open; doc: another open closing first
 * leaves it asked (PROVISIONAL past those cases).
 */
void files_close(FsSlot *slot)
{
    FatOpen *open = open_of(slot);

    if (open == NULL) {
        return;
    }

    FatFile *file = open->file;

    sharing_unlock_all(&locks, open);
    open->in_use = false;
    file->opens--;
    if (open->delete_on_close && file->opens != 0) {
        file->delete_on_close = false;
    }
    if (!file->delete_on_close) {
        date_access(file);
    }
    settle(file);
}

void files_accessed(FsSlot *slot)
{
    FatOpen *open = open_of(slot);

    if (open != NULL) {
        date_access(open->file);
    }
}

void files_read(FsSlot *slot)
{
    FatOpen *open = open_of(slot);
    uint32_t offset = slot->arguments[1];
    uint32_t count = slot->arguments[2] < FS_DATA_SIZE ? slot->arguments[2] : FS_DATA_SIZE;
    UINT got = 0;

    if (open == NULL) {
        return;
    }
    if ((open->access & FS_ACCESS_READ) == 0) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }

    if (sharing_locked_by_other(&locks, open, open->file, offset, count)) {
        slot->error = ERROR_LOCK_VIOLATION;
        return;
    }

    FIL *file = &open->file->file;

    /* A seek past the end of a file open for writing would make it longer. */
    if (offset < f_size(file) &&
        (f_lseek(file, offset) != FR_OK || f_read(file, slot->data, count, &got) != FR_OK)) {
        slot->error = ERROR_GEN_FAILURE;
        return;
    }
    slot->data_length = got;
}

/*
 * Whether the free clusters hold what @p length bytes written at @p offset add
 * to the file; when FatFs cannot count them, its own write decides.
 */
static bool room_for(FatFile *file, uint32_t offset, uint32_t length)
{
    uint32_t size = (uint32_t) f_size(&file->file);
    uint32_t end = offset + length;
    DWORD free_clusters;
    FATFS *fs;

    if (end < offset) {
        return false;
    }
    if (end <= size || f_getfree("", &free_clusters, &fs) != FR_OK) {
        return true;
    }

    uint32_t cluster = (uint32_t) fs->csize * FF_MAX_SS;
    uint32_t had = size / cluster + (size % cluster != 0 ? 1U : 0U);
    uint32_t needed = end / cluster + (end % cluster != 0 ? 1U : 0U);

    return needed - had <= free_clusters;
}

/*
 * Past the end, the file grows to the offset first (PROVISIONAL: what the gap
 * holds). Q72FLOP wf and lw: a write the free space cannot hold is refused
 * whole, 112, and writes nothing; the whole write counts, not this request's
 * part of it, so a write the kernel sends in parts is refused before its
 * first.
 */
void files_write(FsSlot *slot)
{
    FatOpen *open = open_of(slot);
    uint32_t offset = slot->arguments[1];
    uint32_t count = slot->data_length < FS_DATA_SIZE ? slot->data_length : FS_DATA_SIZE;
    uint32_t whole = slot->arguments[2] > count ? slot->arguments[2] : count;
    UINT put = 0;

    if (open == NULL) {
        return;
    }
    if ((open->access & FS_ACCESS_WRITE) == 0) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }

    if (sharing_locked_by_other(&locks, open, open->file, offset, count)) {
        slot->error = ERROR_LOCK_VIOLATION;
        return;
    }
    if (!room_for(open->file, offset, whole)) {
        slot->error = ERROR_DISK_FULL;
        return;
    }

    FIL *file = &open->file->file;

    if (f_lseek(file, offset) != FR_OK || f_tell(file) != offset ||
        f_write(file, slot->data, count, &put) != FR_OK) {
        slot->error = ERROR_DISK_FULL;
        return;
    }
    slot->results[0] = put;
    if (put != 0) {
        mark_archived(open->file);
        open->file->changed = true;
    }
    if (put < count) {
        slot->error = ERROR_DISK_FULL;
    }
}

void files_size(FsSlot *slot)
{
    FatOpen *open = open_of(slot);

    if (open != NULL) {
        slot->results[0] = (uint32_t) f_size(&open->file->file);
    }
}

void files_set_end(FsSlot *slot)
{
    FatOpen *open = open_of(slot);
    uint32_t end = slot->arguments[1];

    if (open == NULL) {
        return;
    }
    if ((open->access & FS_ACCESS_WRITE) == 0) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }

    FIL *file = &open->file->file;
    FSIZE_t size = f_size(file);
    FRESULT result = f_lseek(file, end);

    if (result == FR_OK && f_tell(file) != end) {
        result = FR_DENIED;
    }
    if (result == FR_OK && end < f_size(file)) {
        result = f_truncate(file);
    }
    if (result == FR_OK && f_size(file) != size) {
        open->file->changed = true;
    }
    if (result == FR_OK) {
        result = f_sync(file);
    }
    if (result != FR_OK) {
        slot->error = ERROR_DISK_FULL;
    }
}

void files_flush(FsSlot *slot)
{
    FatOpen *open = open_of(slot);

    if (open == NULL) {
        return;
    }
    if ((open->access & FS_ACCESS_WRITE) == 0) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }
    if (sync_kept(open->file) != FR_OK) {
        slot->error = ERROR_GEN_FAILURE;
    }
}

/*
 * Q55FILE info: the file's entry as GetFileInformationByHandle reads it, the
 * size what its writes have made it. A file is told from another by where
 * its entry lies (PROVISIONAL: Windows 95's own index differs, and only its
 * sameness was measured, bsame).
 */
void files_information(FsSlot *slot)
{
    FatOpen *open = open_of(slot);
    FILINFO info;
    DWORD serial = 0;

    if (open == NULL) {
        return;
    }

    FatFile *file = open->file;

    if (f_stat(file->path, &info) != FR_OK || f_getlabel("", NULL, &serial) != FR_OK) {
        slot->error = ERROR_GEN_FAILURE;
        return;
    }
    slot->results[0] = info.fattrib != 0 ? info.fattrib : FILE_ATTRIBUTE_NORMAL;
    slot->results[1] = (uint32_t) f_size(&file->file);
    slot->results[2] = ((uint32_t) info.crdate << 16) | info.crtime;
    slot->results[3] = ((uint32_t) info.acdate << 16) | info.crtime10;
    slot->results[4] = ((uint32_t) info.fdate << 16) | info.ftime;
    slot->results[5] = serial;
    slot->results[6] = (uint32_t) file->entry_sector;
    slot->results[7] = file->entry_offset;
}

/*
 * SetFileTime's times, already FAT's stamps: what was written lands first,
 * with its own stamp, which the one given then replaces.
 */
void files_set_times(FsSlot *slot)
{
    FatOpen *open = open_of(slot);
    uint32_t which = slot->arguments[1];
    BYTE times = 0;

    if (open == NULL) {
        return;
    }

    FatFile *file = open->file;

    if ((which & FS_TIMES_CREATION) != 0) {
        times |= FU_CREATION;
    }
    if ((which & FS_TIMES_ACCESS) != 0) {
        times |= FU_ACCESS;
        file->access_set = true;
    }
    if ((which & FS_TIMES_WRITE) != 0) {
        times |= FU_WRITE;
        file->write_set = true;
        file->write_stamp = slot->arguments[5];
        if (f_sync(&file->file) != FR_OK) {
            slot->error = ERROR_GEN_FAILURE;
            return;
        }
    }
    if (times != 0 && put_times(file->path, times, slot->arguments[5], slot->arguments[2],
                                (BYTE) slot->arguments[3], (WORD) slot->arguments[4]) != FR_OK) {
        slot->error = ERROR_GEN_FAILURE;
    }
}

void files_lock(FsSlot *slot)
{
    FatOpen *open = open_of(slot);

    if (open != NULL &&
        !sharing_lock(&locks, open, open->file, slot->arguments[1], slot->arguments[2])) {
        slot->error = ERROR_LOCK_VIOLATION;
    }
}

void files_unlock(FsSlot *slot)
{
    FatOpen *open = open_of(slot);

    if (open != NULL && !sharing_unlock(&locks, open, slot->arguments[1], slot->arguments[2])) {
        slot->error = ERROR_LOCK_VIOLATION;
    }
}

/* Where a file's entry lies, from a FIL opened on it for that; false when it is no file. */
static bool entry_of(const char *path, LBA_t *sector, uint32_t *offset)
{
    static FIL probe;

    if (f_open(&probe, path, FA_OPEN_EXISTING | FA_READ) != FR_OK) {
        return false;
    }
    *sector = probe.dir_sect;
    *offset = (uint32_t) (probe.dir_ptr - probe.obj.fs->win);
    f_close(&probe);

    return true;
}

bool files_are_one(const char *path, const char *other)
{
    LBA_t sector = 0;
    LBA_t other_sector = 0;
    uint32_t offset = 0;
    uint32_t other_offset = 0;

    return entry_of(path, &sector, &offset) && entry_of(other, &other_sector, &other_offset) &&
           sector == other_sector && offset == other_offset;
}

const char *files_open_path(uint32_t number)
{
    return files[number].in_use ? files[number].path : NULL;
}

void files_folder_moved(uint32_t number, uint32_t way, const char *to)
{
    static char moved[sizeof(files[0].path)];
    FatFile *file = &files[number];
    size_t folder = strlen(to);
    size_t rest = strlen(file->path + way);

    /* One that no name of ours reaches any more has none: what goes by it then does nothing. */
    moved[0] = '\0';
    if (folder + rest < sizeof(moved)) {
        memcpy(moved, to, folder);
        memcpy(moved + folder, file->path + way, rest + 1);
    }
    memcpy(file->path, moved, strlen(moved) + 1);
}

static uint32_t clusters_of(FSIZE_t size)
{
    uint32_t bytes = (uint32_t) fat_volume()->csize * FF_MAX_SS;

    return (uint32_t) (size / bytes) + (size % bytes != 0 ? 1U : 0U);
}

/* Where a copy over a file fits: beside it, in its place, its own clusters counted, or nowhere. */
typedef enum
{
    RoomNone,
    RoomInPlace,
    RoomBeside
} room_t;

static room_t room_over(FSIZE_t size, FSIZE_t size_there)
{
    DWORD free_clusters;
    FATFS *fs;

    if (f_getfree("", &free_clusters, &fs) != FR_OK) {
        return RoomInPlace;
    }
    /* Beside it, the folder may have to grow for one name more. */
    if (clusters_of(size) < free_clusters) {
        return RoomBeside;
    }

    return clusters_of(size) <= free_clusters + clusters_of(size_there) ? RoomInPlace : RoomNone;
}

/* The bytes of a file, through the FIL a copy reads, into a file made for it. */
static uint32_t copy_bytes(FIL *from, FIL *to, FSIZE_t size)
{
    static BYTE buffer[4096];

    if (f_lseek(from, 0) != FR_OK) {
        return ERROR_GEN_FAILURE;
    }
    for (FSIZE_t done = 0; done < size;) {
        UINT want = size - done < sizeof(buffer) ? (UINT) (size - done) : (UINT) sizeof(buffer);
        UINT got = 0;
        UINT put = 0;

        if (f_read(from, buffer, want, &got) != FR_OK || got != want) {
            return ERROR_GEN_FAILURE;
        }
        if (f_write(to, buffer, got, &put) != FR_OK || put != got) {
            return ERROR_DISK_FULL;
        }
        done += got;
    }

    return 0;
}

/* A file's entry as it is to be from now on: a write of nothing marks it changed. */
static bool put_entry(FIL *file, DWORD cluster, FSIZE_t size)
{
    UINT nothing;

    file->obj.sclust = cluster;
    file->obj.objsize = size;

    return f_write(file, "", 0, &nothing) == FR_OK && f_sync(file) == FR_OK;
}

/*
 * Both are whole on the disk before. The one that gives lets go of its chain
 * first and the other takes it, so that at no write in between two entries have
 * one chain; then it gets the other's, which is freed with it.
 */
FRESULT files_give(const char *from, const char *to)
{
    static FIL giver;
    static FIL taker;
    FILINFO info;
    FILINFO there;
    FRESULT result = f_stat(from, &info);

    if (result == FR_OK) {
        result = f_stat(to, &there);
    }
    if (result == FR_OK) {
        f_chmod(from, 0, AM_RDO);
        result = f_open(&giver, from, FA_OPEN_EXISTING | FA_READ | FA_WRITE);
    }
    if (result != FR_OK) {
        return result;
    }
    f_chmod(to, 0, AM_RDO);
    result = f_open(&taker, to, FA_OPEN_EXISTING | FA_READ | FA_WRITE);
    if (result == FR_OK) {
        DWORD comes = giver.obj.sclust;
        DWORD goes = taker.obj.sclust;
        FSIZE_t size = giver.obj.objsize;
        FSIZE_t size_there = taker.obj.objsize;

        if (put_entry(&giver, 0, 0) && put_entry(&taker, comes, size)) {
            (void) put_entry(&giver, goes, size_there);
        } else {
            /* Only once the other has let go of it, or both would have it. */
            (void) (put_entry(&taker, goes, size_there) && put_entry(&giver, comes, size));
            result = FR_DISK_ERR;
        }
        f_close(&taker);
    }
    f_close(&giver);
    if (result != FR_OK) {
        f_chmod(to, there.fattrib & KEPT_ATTRIBUTES, KEPT_ATTRIBUTES);
        return result;
    }
    f_unlink(from);
    f_chmod(to, info.fattrib & KEPT_ATTRIBUTES, KEPT_ATTRIBUTES);
    put_times(to, FU_WRITE | FU_CREATION | FU_ACCESS, ((DWORD) info.fdate << 16) | info.ftime,
              ((DWORD) info.crdate << 16) | info.crtime, info.crtime10, info.acdate);

    return FR_OK;
}

/*
 * Q56DIR copy: a copy has the file's bytes, attributes and write stamp, and a
 * creation time of its own (copy_new, copy_ro, cmp). A directory on either
 * side, a read-only or open copy's name are refused (copy_dir,
 * copy_onto_dir, copy_onto_ro, dst_excl, dst_shared); a file onto itself is
 * 80 whatever was asked (copy_self), and so is a name that is there when
 * asked to refuse it (copy_exists). The file is read as an open sharing
 * reads and writes would read it (src_excl 32, src_shr, src_w); a copy's name
 * that is there keeps its entry's place.
 *
 * A copy over a file is made beside it where the disk has room for both, and
 * then given to it (files_give), so that one that cannot be read to its end
 * costs nothing. Without that room it is written in the other's place, and the
 * other is lost if it fails; but one that would not fit there either leaves it
 * as it was. On Windows 95 it is gone by then (Q138OVER full), and when bytes of
 * the file that is copied are locked, too, which is 33 (Q138LOCK).
 */
void files_copy(FsSlot *slot, const char *from, const char *to)
{
    static FIL reader;
    static FIL writer;
    static char aside[ENTRIES_BESIDE_SIZE];
    const char *made_at = to;
    FILINFO source;
    FILINFO target;
    FRESULT found = f_stat(from, &source);
    LBA_t from_sector = 0;
    LBA_t to_sector = 0;
    uint32_t from_offset = 0;
    uint32_t to_offset = 0;

    if (found != FR_OK) {
        slot->error = fat_name_error(found);
        return;
    }
    if ((source.fattrib & AM_DIR) != 0 || !entry_of(from, &from_sector, &from_offset)) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }

    FRESULT there = f_stat(to, &target);
    FatFile *open = open_file_at(from_sector, from_offset);
    /* The entry of one that is open may not know yet what was written to it. */
    FSIZE_t size = open != NULL ? f_size(&open->file) : source.fsize;

    if (there == FR_OK) {
        if ((target.fattrib & AM_DIR) != 0) {
            slot->error = ERROR_ACCESS_DENIED;
            return;
        }
        if ((entry_of(to, &to_sector, &to_offset) && to_sector == from_sector &&
             to_offset == from_offset) ||
            slot->arguments[0] == FS_COPY_REFUSES) {
            slot->error = ERROR_FILE_EXISTS;
            return;
        }
        if (((target.fattrib & AM_RDO) != 0 && slot->arguments[0] != FS_COPY_REPLACES_ANY) ||
            files_is_open(to)) {
            slot->error = ERROR_ACCESS_DENIED;
            return;
        }

        room_t room = room_over(size, target.fsize);

        if (room == RoomNone) {
            slot->error = ERROR_DISK_FULL;
            return;
        }
        if (room == RoomBeside && entries_name_aside(to, aside) == FR_OK) {
            made_at = aside;
        }
    }

    FIL *input = &reader;

    if (open != NULL) {
        if (!shared_with_all(open, FS_ACCESS_READ, FS_SHARE_READ | FS_SHARE_WRITE)) {
            slot->error = ERROR_SHARING_VIOLATION;
            return;
        }
        if (sharing_locked_by_other(&locks, NULL, open, 0, size)) {
            slot->error = ERROR_LOCK_VIOLATION;
            return;
        }
        input = &open->file;
    } else if (f_open(&reader, from, FA_OPEN_EXISTING | FA_READ) != FR_OK) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }

    FRESULT made = made_at == aside ? f_open(&writer, aside, FA_CREATE_NEW | FA_WRITE) : FR_DENIED;

    /* A drive's own folder has room for so many names, and not always for one more. */
    if (made == FR_DENIED) {
        made_at = to;
        if (there == FR_OK && (target.fattrib & AM_RDO) != 0) {
            f_chmod(to, 0, AM_RDO);
        }
        made = f_open(&writer, to, FA_CREATE_ALWAYS | FA_WRITE);
    }
    uint32_t error = made == FR_OK       ? 0U
                     : made == FR_DENIED ? ERROR_ACCESS_DENIED
                                         : fat_name_error(made);

    if (made == FR_OK) {
        error = copy_bytes(input, &writer, size);
        if (f_close(&writer) != FR_OK && error == 0) {
            error = ERROR_GEN_FAILURE;
        }
        /* Nothing is left of a copy that did not fit (Q138OVER full). */
        if (error != 0) {
            f_unlink(made_at);
        }
    }
    if (input == &reader) {
        f_close(&reader);
    }
    if (error == 0) {
        f_chmod(made_at, source.fattrib & KEPT_ATTRIBUTES, KEPT_ATTRIBUTES);
        put_times(made_at, FU_WRITE, ((DWORD) source.fdate << 16) | source.ftime, 0, 0, 0);
        if (made_at == aside && files_give(aside, to) != FR_OK) {
            f_chmod(aside, 0, AM_RDO);
            f_unlink(aside);
            slot->error = ERROR_GEN_FAILURE;
            return;
        }
        /* The copy's own read of the file is closed, which dates its access (Q56DIR cmp dst1). */
        if (open == NULL || !open->access_set) {
            put_times(from, FU_ACCESS, 0, 0, 0, (WORD) (get_fattime() >> 16));
        }
    }
    slot->error = error;
}
