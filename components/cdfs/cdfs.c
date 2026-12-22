/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A CD-ROM drive's disc as a drive of Win32's (ADR-466): ISO 9660, with
 * Joliet's long names when the disc has them (iso9660.c), served read only
 * through the file-system protocol (forever95/fs_protocol.h) as the FAT
 * server serves a disk (ADR-178), over the ATAPI component's block calls
 * (ADR-465). One server is one drive, its letter the start list's
 * (.cdfs_config, as ADR-195's .fat_config), and it offers that letter only
 * when its drive is there.
 *
 * The disc is asked about at each request, and read anew when the drive
 * tells of another: an empty drive answers as Windows 95's did
 * (fs_drive_error.h), and a mount always succeeds, so a boot with no disc in
 * asks nobody anything. A disc's volume and entries answer what Windows
 * 95's CDFS measured (Q77MED); whatever would change a disc answers
 * ERROR_ACCESS_DENIED (PROVISIONAL: measured only with no disc in). A file
 * or a search opened on a disc taken out answers as Windows 95's did once
 * its prompt for the old disc was cancelled, and works again if that disc
 * comes back first.
 */

#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/block.h"
#include "forever95/fs_drive_error.h"
#include "forever95/fs_protocol.h"
#include "forever95/fs_server.h"
#include "iso9660.h"
#include "match.h"
#include "microkit.h"

/* Where the start list maps the drive's block window, and the requests' region. */
uintptr_t block_window;
uintptr_t requests_at;
uintptr_t requests_size;

/*
 * The drive's letter: D, unless the start list patches this section. Not
 * const, so that the compiler reads it.
 */
char cdfs_config[1] __attribute__((section(".cdfs_config"))) = {'D'};

/* The ATAPI component, called; the kernel, whose requests are answered. */
#define CDFS_BLOCK_CHANNEL 0U
#define CDFS_KERNEL_CHANNEL 1U

/* STYLE EXCEPTION: Win32's names for the errors answered, as the programs know them. */
#define ERROR_INVALID_FUNCTION 1U
#define ERROR_FILE_NOT_FOUND 2U
#define ERROR_PATH_NOT_FOUND 3U
#define ERROR_TOO_MANY_OPEN_FILES 4U
#define ERROR_ACCESS_DENIED 5U
#define ERROR_INVALID_HANDLE 6U
#define ERROR_NO_MORE_FILES 18U
#define ERROR_NOT_READY 21U
#define ERROR_READ_FAULT 30U
#define ERROR_GEN_FAILURE 31U
#define ERROR_INVALID_PARAMETER 87U
#define ERROR_INVALID_NAME 123U

/* CreateFileA's dispositions that open what is there. */
#define OPEN_EXISTING 3U
#define OPEN_ALWAYS 4U

/* GetVolumeInformationA's flags and longest name for a disc, as Windows 95's CDFS answered them. */
#define VOLUME_FLAGS 0x00004002U
#define VOLUME_LONGEST_NAME 255U

/* GetDiskFreeSpaceA on a disc, as Windows 95's CDFS answered (Q77MED): clusters of 16 blocks. */
#define CLUSTER_BLOCKS 16U
#define WINDOW_BLOCKS (BLOCK_WINDOW_SIZE / ISO9660_BLOCK_SIZE)

/* As the FAT server's: an open's index is the low byte of its name (PROVISIONAL). */
#define OPENS_MAX 256U
#define SEARCHES_MAX 32U
#define GENERATIONS 0x00FFFFFFU

typedef struct
{
    bool in_use;
    uint32_t generation;
    /* The disc it was opened on, by its serial and its size, and whether it has failed since. */
    uint32_t serial;
    uint32_t blocks;
    bool failed;
    uint32_t extent;
    uint32_t size;
    uint32_t attributes;
    uint16_t dos_date;
    uint16_t dos_time;
} CdfsOpen;

typedef struct
{
    bool in_use;
    uint32_t generation;
    uint32_t serial;
    uint32_t blocks;
    bool failed;
    Iso9660Directory directory;
    uint32_t offset;
    /* The pattern, in ANSI as the program gave it. */
    char pattern[FS_NAME_SIZE];
} CdfsSearch;

static CdfsOpen opens[OPENS_MAX];
static CdfsSearch searches[SEARCHES_MAX];
static uint32_t next_generation = 1;

/* The disc's volume, while one is read. */
static bool have_volume;
static Iso9660Volume volume;
/* The drive told of another disc, or of none, since the volume was read. */
static bool changed = true;

/* The reader's scratch block, and the last block it read, kept. */
static uint8_t scratch[ISO9660_BLOCK_SIZE];
static uint8_t kept_block[ISO9660_BLOCK_SIZE];
static uint32_t kept_number;
static bool kept;

static char directory_path[FS_NAME_SIZE];

static FsRegion *requests(void)
{
    return (FsRegion *) requests_at;
}

static const uint8_t *window(void)
{
    return (const uint8_t *) block_window;
}

static void say_drive(const char *after)
{
    microkit_dbg_putc(cdfs_config[0]);
    microkit_dbg_putc(':');
    microkit_dbg_puts(after);
}

static uint32_t call(uint32_t label, uint32_t first, uint32_t count)
{
    microkit_mr_set(0, first);
    microkit_mr_set(1, count);

    return (uint32_t) microkit_msginfo_get_label(
        microkit_ppcall(CDFS_BLOCK_CHANNEL, microkit_msginfo_new(label, 2)));
}

/* A read that the drive refused: when it told of another disc, or of none, that is kept. */
static void refused(uint32_t answer)
{
    if (answer == BLOCK_ERROR_CHANGED || answer == BLOCK_ERROR_NO_MEDIUM) {
        changed = true;
    }
}

static bool read_block(void *context, uint32_t number, uint8_t *block)
{
    (void) context;
    if (!kept || kept_number != number) {
        uint32_t answer = call(BLOCK_READ, number, 1);

        if (answer != BLOCK_OK) {
            refused(answer);
            return false;
        }
        memcpy(kept_block, window(), ISO9660_BLOCK_SIZE);
        kept_number = number;
        kept = true;
    }
    memcpy(block, kept_block, ISO9660_BLOCK_SIZE);

    return true;
}

/*
 * The disc in the drive now, asked at each request: its volume read anew
 * when the drive tells of a change, at the request or since the last; false
 * for none.
 */
static bool disc_ready(void)
{
    uint32_t answer = call(BLOCK_INFO, 0, 0);

    if (answer == BLOCK_OK && microkit_mr_get(2) != 0) {
        changed = true;
    }
    if (answer == BLOCK_OK && have_volume && !changed) {
        return true;
    }
    changed = false;
    kept = false;
    have_volume = false;
    if (answer != BLOCK_OK || iso9660_mount(read_block, NULL, scratch, &volume) != Iso9660Found) {
        return false;
    }
    have_volume = true;
    say_drive(" holds ");
    microkit_dbg_puts(volume.label);
    microkit_dbg_puts("\n");

    return true;
}

static iso9660_result_t find(const char *path, Iso9660Entry *entry)
{
    return iso9660_find(read_block, NULL, scratch, &volume, path, entry);
}

static bool ends_in_separator(const char *name)
{
    size_t length = strlen(name);

    return length > 1 && name[length - 1] == '\\';
}

/* Where a path's last part starts: past its last '\'. */
static size_t last_part(const char *path)
{
    size_t at = 0;

    for (size_t i = 0; path[i] != '\0'; i++) {
        if (path[i] == '\\') {
            at = i + 1;
        }
    }

    return at;
}

/* The directory a path's last part is in, into directory_path: the root for a part in it. */
static void take_directory(const char *path, size_t part)
{
    size_t length = part > 1 ? part - 1 : 1;

    memcpy(directory_path, path, length);
    directory_path[length] = '\0';
}

/* A name not found: its file, or the directory it would be in (Q55FILE, as FAT answers). */
static uint32_t missing(const char *path)
{
    Iso9660Entry entry;

    take_directory(path, last_part(path));
    if (find(directory_path, &entry) == Iso9660Found &&
        (entry.attributes & ISO9660_ATTRIBUTE_DIRECTORY) != 0) {
        return ERROR_FILE_NOT_FOUND;
    }

    return ERROR_PATH_NOT_FOUND;
}

static uint32_t failed(iso9660_result_t result, const char *path)
{
    return result == Iso9660None ? missing(path) : ERROR_GEN_FAILURE;
}

/* GetFileAttributesA: a directory's alone, a file's read only; a file named with a '\' after it is
 * no file. */
static void answer_attributes(FsSlot *slot)
{
    Iso9660Entry entry;
    iso9660_result_t result = find(slot->name, &entry);

    if (result != Iso9660Found) {
        slot->error = failed(result, slot->name);
        return;
    }
    if (ends_in_separator(slot->name) && (entry.attributes & ISO9660_ATTRIBUTE_DIRECTORY) == 0) {
        slot->error = ERROR_INVALID_PARAMETER;
        return;
    }
    slot->results[0] = entry.attributes;
}

static void answer_free_space(FsSlot *slot)
{
    slot->results[0] = CLUSTER_BLOCKS;
    slot->results[1] = ISO9660_BLOCK_SIZE;
    slot->results[2] = 0;
    slot->results[3] = volume.blocks / CLUSTER_BLOCKS;
}

static void answer_volume(FsSlot *slot)
{
    size_t length = strlen(volume.label);

    memcpy(slot->data, volume.label, length + 1);
    slot->data_length = (uint32_t) length + 1U;
    slot->results[0] = volume.serial;
    slot->results[1] = FS_VOLUME_CDFS;
    slot->results[2] = VOLUME_FLAGS;
    slot->results[3] = VOLUME_LONGEST_NAME;
}

static uint32_t new_generation(void)
{
    uint32_t generation = next_generation;

    next_generation = next_generation == GENERATIONS ? 1 : next_generation + 1;

    return generation;
}

/*
 * CreateFileA on a disc: what is there opens to be read. An open that would
 * write, make, empty or delete a file answers ERROR_ACCESS_DENIED, and so
 * does a directory, as FAT answers one.
 */
static void answer_open(FsSlot *slot)
{
    uint32_t disposition = slot->arguments[2];
    Iso9660Entry entry;
    iso9660_result_t result;
    CdfsOpen *open = NULL;

    if (slot->name[0] == '\0' || ends_in_separator(slot->name)) {
        slot->error = ERROR_PATH_NOT_FOUND;
        return;
    }
    result = find(slot->name, &entry);
    if (result != Iso9660Found) {
        slot->error = result == Iso9660None && disposition != OPEN_EXISTING
                          ? ERROR_ACCESS_DENIED
                          : failed(result, slot->name);
        return;
    }
    if ((slot->arguments[0] & FS_ACCESS_WRITE) != 0 ||
        (slot->arguments[4] & FS_OPEN_DELETE_ON_CLOSE) != 0 ||
        (disposition != OPEN_EXISTING && disposition != OPEN_ALWAYS) ||
        (entry.attributes & ISO9660_ATTRIBUTE_DIRECTORY) != 0) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }
    for (uint32_t i = 0; i < OPENS_MAX && open == NULL; i++) {
        if (!opens[i].in_use) {
            open = &opens[i];
        }
    }
    if (open == NULL) {
        slot->error = ERROR_TOO_MANY_OPEN_FILES;
        return;
    }
    open->in_use = true;
    open->generation = new_generation();
    open->serial = volume.serial;
    open->blocks = volume.blocks;
    open->failed = false;
    open->extent = entry.place.extent;
    open->size = entry.place.size;
    open->attributes = entry.attributes;
    open->dos_date = entry.dos_date;
    open->dos_time = entry.dos_time;
    slot->results[0] = (open->generation << 8) | (uint32_t) (open - opens);
    slot->results[1] = 1;
    slot->results[2] = open->size;
}

static CdfsOpen *open_of(FsSlot *slot)
{
    uint32_t index = slot->arguments[0] & 0xFFU;

    if (index >= OPENS_MAX || !opens[index].in_use ||
        opens[index].generation != slot->arguments[0] >> 8) {
        slot->error = ERROR_INVALID_HANDLE;
        return NULL;
    }

    return &opens[index];
}

/* Whether the disc in the drive is the one a file or a search was opened on, put back or not. */
static bool on_this_disc(uint32_t serial, uint32_t blocks)
{
    return serial == volume.serial && blocks == volume.blocks;
}

/*
 * An open for a call that reads its disc. One whose disc was taken out answers
 * as Windows 95's did once its prompt for the old disc was cancelled (Q77MED
 * kept): its first read fails with ERROR_READ_FAULT, and every call after it
 * with ERROR_GEN_FAILURE. Windows 95's prompt itself, a blue screen asking for
 * the old disc by its label and serial, is not built.
 */
static CdfsOpen *current_open_of(FsSlot *slot, bool reading)
{
    CdfsOpen *open = open_of(slot);

    if (open == NULL) {
        return NULL;
    }
    if (open->failed) {
        slot->error = ERROR_GEN_FAILURE;
        return NULL;
    }
    if (!on_this_disc(open->serial, open->blocks)) {
        open->failed = true;
        slot->error = reading ? ERROR_READ_FAULT : ERROR_GEN_FAILURE;
        return NULL;
    }

    return open;
}

/* ReadFile: the file's bytes from where it asks, up to its end, the blocks read as one. */
static void answer_read(FsSlot *slot)
{
    CdfsOpen *open = current_open_of(slot, true);
    uint32_t where = slot->arguments[1];
    uint32_t count = slot->arguments[2] < FS_DATA_SIZE ? slot->arguments[2] : FS_DATA_SIZE;
    uint32_t done = 0;

    if (open == NULL) {
        return;
    }
    if (where >= open->size) {
        return;
    }
    if (count > open->size - where) {
        count = open->size - where;
    }
    while (done < count) {
        uint32_t position = where + done;
        uint32_t skip = position % ISO9660_BLOCK_SIZE;
        uint32_t blocks = (skip + count - done + ISO9660_BLOCK_SIZE - 1U) / ISO9660_BLOCK_SIZE;
        uint32_t piece;
        uint32_t answer;

        if (blocks > WINDOW_BLOCKS) {
            blocks = WINDOW_BLOCKS;
        }
        answer = call(BLOCK_READ, open->extent + position / ISO9660_BLOCK_SIZE, blocks);
        if (answer != BLOCK_OK) {
            refused(answer);
            slot->error = ERROR_GEN_FAILURE;
            return;
        }
        piece = blocks * ISO9660_BLOCK_SIZE - skip;
        if (piece > count - done) {
            piece = count - done;
        }
        memcpy(&slot->data[done], &window()[skip], piece);
        done += piece;
    }
    slot->data_length = done;
}

/* A file's size, told from its open whatever disc is in now (Q77MED kept size). */
static void answer_size(FsSlot *slot)
{
    CdfsOpen *open = open_of(slot);

    if (open != NULL) {
        slot->results[0] = open->size;
    }
}

/* An open's file as it was opened, whatever disc is in now (PROVISIONAL). */
static void answer_information(FsSlot *slot)
{
    CdfsOpen *open = open_of(slot);

    if (open == NULL) {
        return;
    }
    slot->results[0] = open->attributes;
    slot->results[1] = open->size;
    slot->results[2] = ((uint32_t) open->dos_date << 16) | open->dos_time;
    slot->results[3] = (uint32_t) open->dos_date << 16;
    slot->results[4] = ((uint32_t) open->dos_date << 16) | open->dos_time;
    slot->results[5] = open->serial;
    slot->results[6] = open->extent;
    slot->results[7] = 0;
}

/* The search's next entry its pattern matches, into the slot's data. */
static void next_match(CdfsSearch *search, FsSlot *slot)
{
    Iso9660Entry entry;

    for (;;) {
        iso9660_result_t result =
            iso9660_next(read_block, NULL, scratch, &search->directory, &search->offset, &entry);

        if (result == Iso9660None) {
            slot->error = ERROR_NO_MORE_FILES;
            return;
        }
        if (result != Iso9660Found) {
            slot->error = ERROR_GEN_FAILURE;
            return;
        }
        if (match_entry(search->pattern, entry.name, "")) {
            break;
        }
    }

    FsFindEntry *found = (FsFindEntry *) slot->data;

    memset(found, 0, sizeof(*found));
    found->attributes = entry.attributes;
    found->created_date = entry.dos_date;
    found->created_time = entry.dos_time;
    found->accessed_date = entry.dos_date;
    found->written_date = entry.dos_date;
    found->written_time = entry.dos_time;
    found->size = entry.place.size;
    memcpy(found->name, entry.name, strlen(entry.name) + 1);
    slot->data_length = sizeof(*found);
}

static CdfsSearch *search_of(FsSlot *slot)
{
    uint32_t index = slot->arguments[0] & 0xFFU;

    if (index >= SEARCHES_MAX || !searches[index].in_use ||
        searches[index].generation != slot->arguments[0] >> 8) {
        slot->error = ERROR_INVALID_HANDLE;
        return NULL;
    }

    return &searches[index];
}

/* FindFirstFileA: a directory's entries the pattern after its last '\' matches, "." and ".." among
 * them. */
static void answer_find_first(FsSlot *slot)
{
    size_t part = last_part(slot->name);
    Iso9660Entry entry;
    CdfsSearch *search = NULL;

    if (part == 0 || slot->name[part] == '\0' || strlen(&slot->name[part]) >= FS_NAME_SIZE) {
        slot->error = ERROR_FILE_NOT_FOUND;
        return;
    }
    take_directory(slot->name, part);
    if (find(directory_path, &entry) != Iso9660Found ||
        (entry.attributes & ISO9660_ATTRIBUTE_DIRECTORY) == 0) {
        slot->error = ERROR_PATH_NOT_FOUND;
        return;
    }
    for (uint32_t i = 0; i < SEARCHES_MAX && search == NULL; i++) {
        if (!searches[i].in_use) {
            search = &searches[i];
        }
    }
    if (search == NULL) {
        slot->error = ERROR_TOO_MANY_OPEN_FILES;
        return;
    }
    search->generation = new_generation();
    search->serial = volume.serial;
    search->blocks = volume.blocks;
    search->failed = false;
    search->directory = entry.place;
    search->offset = 0;
    memcpy(search->pattern, &slot->name[part], strlen(&slot->name[part]) + 1);
    next_match(search, slot);
    if (slot->error == ERROR_NO_MORE_FILES) {
        slot->error = ERROR_FILE_NOT_FOUND;
    }
    if (slot->error != 0) {
        return;
    }
    search->in_use = true;
    slot->results[0] = (search->generation << 8) | (uint32_t) (search - searches);
}

static void answer_find_next(FsSlot *slot)
{
    CdfsSearch *search = search_of(slot);

    if (search == NULL) {
        return;
    }
    /* Q77MED knext: a search on a disc taken out goes on with 31. */
    if (search->failed || !on_this_disc(search->serial, search->blocks)) {
        search->failed = true;
        slot->error = ERROR_GEN_FAILURE;
        return;
    }
    next_match(search, slot);
}

static void close_all(void)
{
    memset(opens, 0, sizeof(opens));
    memset(searches, 0, sizeof(searches));
}

/* The requests answered whatever the drive holds: none reads the disc. */
static bool answered_without_disc(FsSlot *slot)
{
    CdfsOpen *open;
    CdfsSearch *search;

    switch (slot->op) {
    case FS_OP_MOUNT:
        return true;
    case FS_OP_UNMOUNT:
        close_all();
        have_volume = false;
        changed = true;
        return true;
    case FS_OP_CLOSE:
        open = open_of(slot);
        if (open != NULL) {
            open->in_use = false;
        }
        return true;
    case FS_OP_FIND_CLOSE:
        search = search_of(slot);
        if (search != NULL) {
            search->in_use = false;
        }
        return true;
    case FS_OP_ACCESSED:
        return true;
    default:
        return false;
    }
}

/* What would change the disc: refused (PROVISIONAL: measured only with no disc in). */
static bool refused_write(FsSlot *slot)
{
    switch (slot->op) {
    case FS_OP_WRITE:
    case FS_OP_SET_END:
    case FS_OP_SET_TIMES:
        if (open_of(slot) != NULL) {
            slot->error = ERROR_ACCESS_DENIED;
        }
        return true;
    case FS_OP_MAKE_DIRECTORY:
    case FS_OP_REMOVE_DIRECTORY:
    case FS_OP_DELETE:
    case FS_OP_MOVE:
    case FS_OP_SET_ATTRIBUTES:
    case FS_OP_COPY:
        slot->error = ERROR_ACCESS_DENIED;
        return true;
    default:
        return false;
    }
}

static void serve(FsSlot *slot)
{
    switch (slot->op) {
    case FS_OP_ATTRIBUTES:
        answer_attributes(slot);
        break;
    case FS_OP_FREE_SPACE:
        answer_free_space(slot);
        break;
    case FS_OP_VOLUME:
        answer_volume(slot);
        break;
    case FS_OP_OPEN:
        answer_open(slot);
        break;
    case FS_OP_READ:
        answer_read(slot);
        break;
    case FS_OP_SIZE:
        answer_size(slot);
        break;
    case FS_OP_INFORMATION:
        answer_information(slot);
        break;
    case FS_OP_FLUSH:
    case FS_OP_LOCK:
    case FS_OP_UNLOCK:
        (void) current_open_of(slot, false);
        break;
    case FS_OP_FIND_FIRST:
        answer_find_first(slot);
        break;
    case FS_OP_FIND_NEXT:
        answer_find_next(slot);
        break;
    default:
        if (!refused_write(slot)) {
            slot->error = ERROR_INVALID_FUNCTION;
        }
        break;
    }
}

/*
 * A request answered from the disc in the drive. When the drive tells of
 * another disc while it is answered, the new disc is read and the request
 * answered again from it, once.
 */
static void answer(FsSlot *slot)
{
    slot->error = 0;
    slot->data_length = 0;
    slot->name[FS_NAME_SIZE - 1] = '\0';
    if (answered_without_disc(slot)) {
        slot->state = FS_SLOT_ANSWERED;
        return;
    }
    for (int tries = 0; tries < 2; tries++) {
        if (!disc_ready()) {
            slot->error =
                fs_drive_error(slot->op, strcmp(slot->name, "\\") == 0, FS_DRIVE_NO_MEDIUM);
            break;
        }
        slot->error = 0;
        slot->data_length = 0;
        serve(slot);
        if (!changed) {
            break;
        }
    }
    slot->state = FS_SLOT_ANSWERED;
}

void init(void)
{
    FsRegion *region = requests();

    if (requests_size < sizeof(FsRegion)) {
        say_drive(" has no room for its requests\n");
        return;
    }
    if (call(BLOCK_INFO, 0, 0) == BLOCK_ERROR_NO_DISK) {
        say_drive(" has no CD-ROM drive\n");
        return;
    }
    region->magic = FS_REGION_MAGIC;
    region->version = FS_REGION_VERSION;
    region->slots = FS_SLOTS;
    region->kind = FS_DRIVE_CD_ROM;
    if (forever95_offer_drive(cdfs_config[0], region, CDFS_KERNEL_CHANNEL) != 1) {
        say_drive(" has a server already\n");
    }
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

    if (ch != CDFS_KERNEL_CHANNEL) {
        return;
    }
    while ((slot = next_asked()) != NULL) {
        answer(slot);
        answered = true;
    }
    if (answered) {
        microkit_notify(CDFS_KERNEL_CHANNEL);
    }
}
