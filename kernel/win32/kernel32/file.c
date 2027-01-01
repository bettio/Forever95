/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 *
 * Files on a drive a server offers (ADR-178, ADR-179). Every request is one
 * slot of the drive's ring, asked and waited for by the calling thread; the
 * bytes pass through the slot's data, at most FS_DATA_SIZE a request, and
 * the kernel copies them to and from the program (ADR-065). Whatever the
 * server answers is checked before it is used: a count is never more than
 * was asked.
 */

#include "file.h"

#include "change.h"

#include "calendar.h"
#include "device_names.h"
#include "file_path.h"
#include "frames.h"
#include "handle_table.h"
#include "kernel32.h"
#include "libk.h"
#include "paging.h"
#include "physmap.h"
#include "process.h"
#include "thread.h"
#include "volume.h"

#define GENERIC_READ 0x80000000U
#define GENERIC_WRITE 0x40000000U
#define FILE_SHARE_READ 0x00000001U
#define FILE_SHARE_WRITE 0x00000002U
#define FILE_FLAG_DELETE_ON_CLOSE 0x04000000U
#define FILE_FLAG_NO_BUFFERING 0x20000000U
/* An unbuffered file is written in whole sectors (Q70FIO nobuf3, nobuf512). */
#define UNBUFFERED_SECTOR 512U
/* The access rights a handle's own access is read for (ADR-197). */
#define GENERIC_ALL 0x10000000U
#define FILE_READ_DATA 0x0001U
#define FILE_WRITE_DATA 0x0002U
#define FILE_APPEND_DATA 0x0004U

#define CREATE_NEW 1U
#define CREATE_ALWAYS 2U
#define OPEN_EXISTING 3U
#define OPEN_ALWAYS 4U
#define TRUNCATE_EXISTING 5U

#define FILE_BEGIN 0U
#define FILE_CURRENT 1U
#define FILE_END 2U

#define FILE_ATTRIBUTE_READONLY 0x00000001U
#define FILE_ATTRIBUTE_ARCHIVE 0x00000020U

#define ERROR_FILE_EXISTS 80U
#define ERROR_DISK_FULL 112U
#define ERROR_FILE_EXISTS_ALREADY 183U
#define ERROR_NEGATIVE_SEEK 131U

/* A slot of the drive's ring for a request; NULL when its server has ended. */
static FsSlot *begin(uint32_t letter, uint32_t op)
{
    volume_result_t result;
    FsSlot *slot = volume_begin(letter, &result);

    if (slot == NULL) {
        return NULL;
    }
    slot->op = op;

    return slot;
}

/*
 * A slot for a request on an open file, the server's name for the open in
 * it; NULL when the server has ended, or when an unmount, or a server that
 * ended since, closed the open, whose name may be another's now (ADR-183).
 */
static FsSlot *begin_file(const FileObject *file, uint32_t op)
{
    if (!file_object_current(file)) {
        return NULL;
    }

    FsSlot *slot = begin(file->drive, op);

    if (slot == NULL) {
        return NULL;
    }
    /* An unmount may have come while the slot was waited for. */
    if (!file_object_current(file)) {
        volume_end(slot);
        return NULL;
    }
    slot->arguments[0] = file->open;

    return slot;
}

/* The server's error for a request asked, or ERROR_NOT_READY when it ended first. */
static DWORD ask(FsSlot *slot)
{
    return volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;
}

FileObject *kernel32_file_of(DWORD handle)
{
    const Win32HandleEntry *entry = handle_table_find(process_handles(), handle);

    return entry != NULL && entry->type == Win32HandleFile ? entry->object : NULL;
}

/*
 * Q70FIO dup_read: a handle DuplicateHandle gave less access than its open
 * reads and writes only as its own access says (PROVISIONAL past GENERIC_READ
 * and GENERIC_WRITE: the specific rights and GENERIC_ALL are read as Win32
 * defines them).
 */
bool kernel32_file_handle_allows(DWORD handle, bool write)
{
    const Win32HandleEntry *entry = handle_table_find(process_handles(), handle);
    uint32_t rights = write ? (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA | FILE_APPEND_DATA)
                            : (GENERIC_READ | GENERIC_ALL | FILE_READ_DATA);

    return entry == NULL || !entry->narrowed || (entry->access & rights) != 0;
}

/* Whether a name holds nothing but dots and blanks (Q69NAME edge "....", "   "). */
static bool dots_and_blanks(const char *name)
{
    for (; *name != '\0'; name++) {
        if (*name != '.' && *name != ' ') {
            return false;
        }
    }

    return true;
}

DWORD kernel32_name_error(const char *name)
{
    const char *last = name;

    for (const char *at = name; *at != '\0'; at++) {
        unsigned char c = (unsigned char) *at;

        if (c == '\\' || c == '/') {
            last = at + 1;
        } else if (c == ':' && at == name + 1) {
            continue;
        } else if (c == '*' || c == '?' || c == '"' || c == ':' || c == 0x80) {
            return ERROR_FILE_NOT_FOUND;
        } else if (c == '<' || c == '>' || c == '|' || c < 0x20) {
            return ERROR_BAD_PATHNAME;
        }
    }
    if (*last != '\0' && dots_and_blanks(last)) {
        return ERROR_ACCESS_DENIED;
    }

    return ERROR_SUCCESS;
}

static uint32_t access_bits(DWORD access)
{
    return ((access & GENERIC_READ) != 0 ? FS_ACCESS_READ : 0U) |
           ((access & GENERIC_WRITE) != 0 ? FS_ACCESS_WRITE : 0U);
}

static uint32_t share_bits(DWORD share)
{
    return ((share & FILE_SHARE_READ) != 0 ? FS_SHARE_READ : 0U) |
           ((share & FILE_SHARE_WRITE) != 0 ? FS_SHARE_WRITE : 0U);
}

/*
 * Q55FILE disp: an open that made the file, or found it where it may make
 * one, sets the last error: 183 for a file that was there, 0 for one made;
 * CREATE_NEW, OPEN_EXISTING and TRUNCATE_EXISTING leave it as it was.
 */
static void opened_error(DWORD disposition, bool existed)
{
    if (disposition == CREATE_ALWAYS || disposition == OPEN_ALWAYS) {
        thread_set_last_error(existed ? ERROR_FILE_EXISTS_ALREADY : ERROR_SUCCESS);
    }
}

static bool refused(DWORD error, DWORD *handle_out)
{
    thread_set_last_error(error);
    *handle_out = INVALID_HANDLE_VALUE;

    return true;
}

/*
 * A device opened: CREATE_ALWAYS and OPEN_ALWAYS find it there, as Q69NAME
 * nulmk did (183); the others keep the error (PROVISIONAL for CREATE_NEW).
 */
static bool open_device(uint32_t device, DWORD dwDesiredAccess, void *lpSecurityAttributes,
                        DWORD dwCreationDisposition, DWORD *handle_out)
{
    uint32_t access = access_bits(dwDesiredAccess);
    FileObject *file = file_object_create_device(device, (access & FS_ACCESS_READ) != 0,
                                                 (access & FS_ACCESS_WRITE) != 0);

    if (file == NULL) {
        return refused(ERROR_TOO_MANY_OPEN_FILES, handle_out);
    }

    uint32_t handle = handle_table_add(process_handles(), Win32HandleFile, file);

    if (handle == WIN32_HANDLE_NONE) {
        file_object_release(file);
        return refused(ERROR_TOO_MANY_OPEN_FILES, handle_out);
    }
    handle_table_set_inheritable(process_handles(), handle,
                                 k32_inherit_requested(lpSecurityAttributes));
    opened_error(dwCreationDisposition, true);
    *handle_out = handle;

    return true;
}

/*
 * Windows 95's checks before the disk, in the order they show: a
 * disposition it has not (Q55FILE bad0, bad6), a template (Q70FIO, which no
 * FAT file takes; INVALID_HANDLE_VALUE is as good as none, Q113KRN tpl), then
 * the name (Q55FILE empty, path259/260/280, star, lt).
 * The disk decides the rest.
 */
bool kernel32_file_create(const char *lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                          void *lpSecurityAttributes, DWORD dwCreationDisposition,
                          DWORD dwFlagsAndAttributes, DWORD hTemplateFile, DWORD *handle_out)
{
    char name[FILE_PATH_MAX];
    char full[FILE_PATH_MAX];
    int32_t part;
    user_access_result_t copied = process_user_string(name, sizeof(name), lpFileName);
    file_path_error_t resolved = FilePathTooLong;
    uint32_t letter = (uint8_t) process_current_directory()[0];

    if (copied == UserAccessFault || lpFileName == NULL) {
        return false;
    }
    if (copied == UserAccessOk) {
        resolved = process_path_full(name, full, &part);
        if (resolved == FilePathOk) {
            letter = (uint8_t) full[0];
        } else if (name[0] != '\0' && name[1] == ':') {
            letter = (uint8_t) name[0];
        }
    } else if (process_copy_in(&name[0], lpFileName, 2) && name[1] == ':') {
        letter = (uint8_t) name[0];
    }
    /* A device is there on every drive, served or not (Q55FILE nul, Q69NAME dv). */
    device_form_t form = DeviceFormBare;
    char device_text[DEVICE_NAME_SIZE];
    device_name_t device =
        copied == UserAccessOk ? device_name_of(name, &form, device_text) : DeviceNameNone;

    if (device == DeviceNameNone && !volume_exists(letter)) {
        return false;
    }

    if (dwCreationDisposition < CREATE_NEW || dwCreationDisposition > TRUNCATE_EXISTING) {
        return refused(ERROR_INVALID_PARAMETER, handle_out);
    }
    if (hTemplateFile != 0 && hTemplateFile != INVALID_HANDLE_VALUE) {
        return refused(ERROR_NOT_SUPPORTED, handle_out);
    }
    if (device != DeviceNameNone) {
        /* NUL opens whatever it is asked (Q55FILE nul); the others as their names say. */
        DeviceAnswers answers = device_name_answers(
            device, form, (dwDesiredAccess & (GENERIC_READ | GENERIC_WRITE)) != 0);

        if (device != DeviceNameNul && !answers.opens) {
            return refused(answers.open_error, handle_out);
        }
        if (!open_device(device, dwDesiredAccess, lpSecurityAttributes, dwCreationDisposition,
                         handle_out)) {
            return false;
        }
        if (answers.opened_error != 0 && *handle_out != INVALID_HANDLE_VALUE) {
            thread_set_last_error(answers.opened_error);
        }
        return true;
    }
    if (copied == UserAccessOk && name[0] == '\0') {
        return refused(ERROR_BAD_PATHNAME, handle_out);
    }
    if (copied == UserAccessTooLong || resolved == FilePathTooLong) {
        return refused(ERROR_FILENAME_EXCED_RANGE, handle_out);
    }

    DWORD error = kernel32_name_error(name);

    if (error == ERROR_SUCCESS && resolved == FilePathBad) {
        error = ERROR_BAD_PATHNAME;
    } else if (error == ERROR_SUCCESS &&
               (resolved == FilePathRemote || file_path_elsewhere(full))) {
        error = ERROR_BAD_NETPATH;
    }
    if (error != ERROR_SUCCESS) {
        return refused(error, handle_out);
    }

    uint32_t epoch = volume_epoch(letter);
    FsSlot *slot = begin(letter, FS_OP_OPEN);

    if (slot == NULL) {
        return refused(ERROR_NOT_READY, handle_out);
    }

    uint32_t access = access_bits(dwDesiredAccess);

    memcpy(slot->name, full + 2, strlen(full + 2) + 1);
    slot->arguments[0] = access;
    slot->arguments[1] = share_bits(dwShareMode);
    slot->arguments[2] = dwCreationDisposition;
    slot->arguments[3] = dwFlagsAndAttributes & 0xFFFFU;
    slot->arguments[4] =
        (dwFlagsAndAttributes & FILE_FLAG_DELETE_ON_CLOSE) != 0 ? FS_OPEN_DELETE_ON_CLOSE : 0U;

    error = ask(slot);

    uint32_t open = slot->results[0];
    bool existed = slot->results[1] != 0;

    volume_end(slot);
    if (error != ERROR_SUCCESS) {
        return refused(error, handle_out);
    }

    FileObject *file = file_object_create(letter, open, epoch, (access & FS_ACCESS_READ) != 0,
                                          (access & FS_ACCESS_WRITE) != 0);

    if (file != NULL) {
        file->unbuffered = (dwFlagsAndAttributes & FILE_FLAG_NO_BUFFERING) != 0;
    }

    if (file == NULL) {
        volume_tell(letter, FS_OP_CLOSE, open);
        return refused(ERROR_TOO_MANY_OPEN_FILES, handle_out);
    }

    uint32_t handle = handle_table_add(process_handles(), Win32HandleFile, file);

    if (handle == WIN32_HANDLE_NONE) {
        file_object_release(file);
        return refused(ERROR_TOO_MANY_OPEN_FILES, handle_out);
    }
    handle_table_set_inheritable(process_handles(), handle,
                                 k32_inherit_requested(lpSecurityAttributes));
    opened_error(dwCreationDisposition, existed);
    *handle_out = handle;
    if (kernel32_changes_watched()) {
        if (!existed) {
            ChangePlace place;

            kernel32_change_place(full, &place);
            kernel32_change_signal(&place, CHANGE_FILE_NAME);
        }
        if (file->writable) {
            kernel32_change_track(file, full);
        }
    }

    return true;
}

/* A kernel open's request: NULL when the drive is not served, as ask's ERROR_NOT_READY. */
static FsSlot *begin_kernel(const KernelFile *file, uint32_t op)
{
    FsSlot *slot = begin(file->letter, op);

    if (slot != NULL) {
        slot->arguments[0] = file->open;
    }

    return slot;
}

/* The open of a full path, shared as @p share says. */
static DWORD open_shared(const char *full, uint32_t access, uint32_t share, DWORD disposition,
                         KernelFile *file, bool *existed_out, uint32_t *size_out)
{
    FsSlot *slot;

    file->letter = (uint8_t) full[0];
    file->live = false;
    slot = begin(file->letter, FS_OP_OPEN);
    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    memcpy(slot->name, full + 2, strlen(full + 2) + 1);
    slot->arguments[0] = access;
    slot->arguments[1] = share;
    slot->arguments[2] = disposition;
    slot->arguments[3] = 0;
    slot->arguments[4] = 0;

    DWORD error = ask(slot);

    file->open = slot->results[0];
    *existed_out = slot->results[1] != 0;
    *size_out = slot->results[2];
    volume_end(slot);
    if (error == ERROR_SUCCESS) {
        file->live = true;
    }

    return error;
}

/* Read and write shared, as the profile calls make it (PROVISIONAL). */
static DWORD open_kernel(const char *full, uint32_t access, DWORD disposition, KernelFile *file,
                         bool *existed_out, uint32_t *size_out)
{
    return open_shared(full, access, FS_SHARE_READ | FS_SHARE_WRITE, disposition, file, existed_out,
                       size_out);
}

void kernel32_file_forget(KernelFile *file)
{
    if (file->live) {
        file->live = false;
        volume_tell(file->letter, FS_OP_CLOSE, file->open);
    }
}

/*
 * A copy across drives in flight: its two opens and the frame its bytes go
 * through, all a thread destroyed in its waits gives back
 * (kernel32_file_copy_abandon).
 */
typedef struct
{
    KernelFile source;
    KernelFile target;
    uint32_t frame;
    bool framed;
} FileCopy;

/* The target closed before the source, so that the source's access is dated last. */
static void copy_release(FileCopy *copy)
{
    kernel32_file_forget(&copy->target);
    kernel32_file_forget(&copy->source);
    if (copy->framed) {
        copy->framed = false;
        frame_free(paging_kernel_space()->allocator, copy->frame);
    }
}

void kernel32_file_copy_abandon(void *copy)
{
    copy_release(copy);
}

/*
 * One page of the source read into the frame, then written from it at the
 * same place, one slot at a time: no thread holds two drives' slots, so no
 * two copies going opposite ways can wait for each other.
 */
static DWORD copy_page(FileCopy *copy, uint32_t done, uint32_t size)
{
    uint8_t *page = phys_to_virt(copy->frame);
    uint32_t count = size - done < VM_PAGE_SIZE ? size - done : VM_PAGE_SIZE;
    FsSlot *slot = begin_kernel(&copy->source, FS_OP_READ);

    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    slot->arguments[1] = done;
    slot->arguments[2] = count;

    DWORD error = ask(slot);

    if (error == ERROR_SUCCESS && slot->data_length != count) {
        error = ERROR_GEN_FAILURE;
    }
    if (error == ERROR_SUCCESS) {
        memcpy(page, slot->data, count);
    }
    volume_end(slot);
    if (error != ERROR_SUCCESS) {
        return error;
    }
    slot = begin_kernel(&copy->target, FS_OP_WRITE);
    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    memcpy(slot->data, page, count);
    slot->arguments[1] = done;
    slot->arguments[2] = size - done;
    slot->data_length = count;
    error = ask(slot);
    if (error == ERROR_SUCCESS && slot->results[0] != count) {
        error = ERROR_GEN_FAILURE;
    }
    volume_end(slot);

    return error;
}

/* The source's attributes and write stamp, as its server answers for its open. */
static DWORD copy_source_information(FileCopy *copy, uint32_t *attributes_out,
                                     uint32_t *written_out)
{
    FsSlot *slot = begin_kernel(&copy->source, FS_OP_INFORMATION);

    if (slot == NULL) {
        return ERROR_NOT_READY;
    }

    DWORD error = ask(slot);

    *attributes_out = slot->results[0];
    *written_out = slot->results[4];
    volume_end(slot);

    return error;
}

/* The copy given the source's write stamp, which stays through its close. */
static DWORD copy_stamp(FileCopy *copy, uint32_t written)
{
    FsSlot *slot = begin_kernel(&copy->target, FS_OP_SET_TIMES);

    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    slot->arguments[1] = FS_TIMES_WRITE;
    slot->arguments[5] = written;

    DWORD error = ask(slot);

    volume_end(slot);

    return error;
}

/* The copy's bytes, write stamp and, once it is closed, attributes. */
static DWORD copy_whole(FileCopy *copy, const char *to, uint32_t size)
{
    uint32_t attributes;
    uint32_t written;
    DWORD error = copy_source_information(copy, &attributes, &written);

    if (error != ERROR_SUCCESS) {
        return error;
    }
    if (frame_alloc(paging_kernel_space()->allocator, &copy->frame) != PhysOk) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    copy->framed = true;
    for (uint32_t done = 0; error == ERROR_SUCCESS && done < size; done += VM_PAGE_SIZE) {
        error = copy_page(copy, done, size);
    }
    if (error == ERROR_SUCCESS) {
        error = copy_stamp(copy, written);
    }
    kernel32_file_forget(&copy->target);
    if (error != ERROR_SUCCESS) {
        return error;
    }

    FsSlot *slot = begin(copy->target.letter, FS_OP_SET_ATTRIBUTES);

    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    memcpy(slot->name, to + 2, strlen(to + 2) + 1);
    slot->arguments[0] = attributes;
    error = ask(slot);
    volume_end(slot);

    return error;
}

static uint32_t clusters_of(uint32_t size, uint32_t cluster)
{
    return size / cluster + (size % cluster != 0 ? 1U : 0U);
}

/* Where a copy over a file fits: beside it, in its place, its own clusters counted, or nowhere. */
typedef enum
{
    RoomNone,
    RoomInPlace,
    RoomBeside
} room_t;

/* A drive's cluster in bytes, and how many are free; both 0 when its server cannot say. */
static uint32_t cluster_of(char letter, uint32_t *free_out)
{
    FsSlot *slot = begin((uint8_t) letter, FS_OP_FREE_SPACE);
    uint32_t cluster = 0;

    *free_out = 0;
    if (slot == NULL) {
        return 0;
    }
    if (ask(slot) == ERROR_SUCCESS) {
        cluster = slot->results[0] * slot->results[1];
        *free_out = slot->results[2];
    }
    volume_end(slot);

    return cluster;
}

uint32_t kernel32_disk_cluster(char letter)
{
    uint32_t free_clusters;

    return cluster_of(letter, &free_clusters);
}

/* When the server cannot say, the copy itself finds out; and a disc answers 5, room or not. */
static room_t room_over(char letter, uint32_t size, uint32_t size_there)
{
    uint32_t free_clusters;
    uint32_t cluster = cluster_of(letter, &free_clusters);

    if (cluster == 0 || volume_is_cd_rom((uint8_t) letter)) {
        return RoomInPlace;
    }
    /* Beside it, the folder may have to grow for one name more. */
    if (clusters_of(size, cluster) < free_clusters) {
        return RoomBeside;
    }

    return size <= size_there ||
                   clusters_of(size, cluster) - clusters_of(size_there, cluster) <= free_clusters
               ? RoomInPlace
               : RoomNone;
}

/* PROVISIONAL: an open copy's name is refused as on one drive (Q56DIR dst_shared). */
static DWORD over_error(DWORD error)
{
    return error == ERROR_SHARING_VIOLATION ? ERROR_ACCESS_DENIED : error;
}

/* What keeps a file from being written over, before anything is copied. */
static DWORD over_refused(const char *to, const FsFindEntry *there, uint32_t how)
{
    KernelFile file = {0};
    bool existed;
    uint32_t size;

    if ((there->attributes & FILE_ATTRIBUTE_READONLY) != 0 && how != FS_COPY_REPLACES_ANY) {
        return ERROR_ACCESS_DENIED;
    }

    /* Open to nobody else: whoever has it open now is in the way. */
    DWORD error = open_shared(to, FS_ACCESS_READ, 0, OPEN_EXISTING, &file, &existed, &size);

    kernel32_file_forget(&file);

    return over_error(error);
}

/* A file made in another one's folder, by a name that nothing has there. */
static DWORD make_beside(const char *to, char aside[FILE_PATH_MAX], KernelFile *file)
{
    static const char name[] = "~REP000.TMP";
    size_t folder = strlen(to);
    DWORD error = ERROR_FILE_EXISTS;
    bool existed;
    uint32_t size;

    while (to[folder - 1] != '\\') {
        folder--;
    }
    if (folder + sizeof(name) > FILE_PATH_MAX) {
        return ERROR_PATH_NOT_FOUND;
    }
    memcpy(aside, to, folder);
    memcpy(aside + folder, name, sizeof(name));
    for (uint32_t number = 0; error == ERROR_FILE_EXISTS && number < 1000; number++) {
        aside[folder + 4] = (char) ('0' + number / 100);
        aside[folder + 5] = (char) ('0' + number / 10 % 10);
        aside[folder + 6] = (char) ('0' + number % 10);
        error =
            open_kernel(aside, FS_ACCESS_READ | FS_ACCESS_WRITE, CREATE_NEW, file, &existed, &size);
    }

    return error;
}

/* What is left of a copy that failed: nothing. */
static void take_away(const char *made)
{
    (void) kernel32_named(FS_OP_SET_ATTRIBUTES, made, NULL, FILE_ATTRIBUTE_ARCHIVE);
    (void) kernel32_named(FS_OP_DELETE, made, NULL, 0);
}

DWORD kernel32_file_copy_across(const char *from, const char *to, uint32_t how)
{
    Thread *thread = thread_current();
    FileCopy copy;
    FsFindEntry there;
    char aside[FILE_PATH_MAX];
    const char *made = NULL;
    bool over = how != FS_COPY_REFUSES && kernel32_entry_of(to, &there) == ERROR_SUCCESS;
    bool beside = false;
    bool unlocked = false;
    bool existed;
    uint32_t size;
    uint32_t target_size;

    memset(&copy, 0, sizeof(copy));
    thread->wait.file_copy = &copy;

    DWORD error = open_kernel(from, FS_ACCESS_READ, OPEN_EXISTING, &copy.source, &existed, &size);

    if (error == ERROR_SUCCESS && over) {
        error = over_refused(to, &there, how);
    }
    if (error == ERROR_SUCCESS && over) {
        room_t room = room_over(to[0], size, there.size);

        error = room == RoomNone ? ERROR_DISK_FULL : ERROR_SUCCESS;
        beside = room == RoomBeside && make_beside(to, aside, &copy.target) == ERROR_SUCCESS;
        made = beside ? aside : NULL;
    }
    /* In the place of the other, which may go now: the one that comes is there and has room. */
    if (error == ERROR_SUCCESS && over && !beside &&
        (there.attributes & FILE_ATTRIBUTE_READONLY) != 0) {
        unlocked =
            kernel32_named(FS_OP_SET_ATTRIBUTES, to, NULL, FILE_ATTRIBUTE_ARCHIVE) == ERROR_SUCCESS;
    }
    if (error == ERROR_SUCCESS && !beside) {
        error = open_kernel(to, FS_ACCESS_READ | FS_ACCESS_WRITE,
                            how == FS_COPY_REFUSES ? CREATE_NEW : CREATE_ALWAYS, &copy.target,
                            &existed, &target_size);
        made = error == ERROR_SUCCESS ? to : NULL;
        error = over_error(error);
    }
    if (error == ERROR_SUCCESS) {
        error = copy_whole(&copy, made, size);
    }
    copy_release(&copy);
    thread->wait.file_copy = NULL;
    if (error == ERROR_SUCCESS && beside) {
        error =
            over_error(kernel32_named(FS_OP_MOVE, aside, to, FS_MOVE_REPLACES | FS_MOVE_CONTENTS));
    }
    if (made != NULL && error != ERROR_SUCCESS) {
        take_away(made);
    } else if (unlocked && made == NULL) {
        (void) kernel32_named(FS_OP_SET_ATTRIBUTES, to, NULL, there.attributes);
    }

    return error;
}

DWORD kernel32_file_load(const char *full, uint8_t *bytes, uint32_t capacity, uint32_t *length_out,
                         uint32_t *size_out, KernelFile *file)
{
    bool existed;
    DWORD error = open_kernel(full, FS_ACCESS_READ, OPEN_EXISTING, file, &existed, size_out);
    uint32_t done = 0;
    uint32_t want = *size_out < capacity ? *size_out : capacity;

    *length_out = 0;
    if (error != ERROR_SUCCESS) {
        return error;
    }
    while (error == ERROR_SUCCESS && done < want) {
        uint32_t asked = want - done < FS_DATA_SIZE ? want - done : FS_DATA_SIZE;
        FsSlot *slot = begin_kernel(file, FS_OP_READ);

        if (slot == NULL) {
            error = ERROR_NOT_READY;
            break;
        }
        slot->arguments[1] = done;
        slot->arguments[2] = asked;
        error = ask(slot);

        uint32_t got = volume_read_once(&slot->data_length);

        if (error == ERROR_SUCCESS && got <= asked) {
            memcpy(bytes + done, slot->data, got);
            done += got;
        }
        volume_end(slot);
        if (got < asked) {
            break;
        }
    }
    kernel32_file_forget(file);
    *length_out = done;

    return error;
}

/* Whether a file may be written over with so many bytes: what it has is given up first. */
static bool has_room_for(const char *full, uint32_t length)
{
    FsFindEntry there;
    uint32_t size_there = kernel32_entry_of(full, &there) == ERROR_SUCCESS ? there.size : 0;

    return length <= size_there || room_over(full[0], length, size_there) != RoomNone;
}

/* And everything written so far goes down to the disk. */
static DWORD set_end(const KernelFile *file, uint32_t end)
{
    FsSlot *slot = begin_kernel(file, FS_OP_SET_END);

    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    slot->arguments[1] = end;

    DWORD error = ask(slot);

    volume_end(slot);

    return error;
}

/* What the file is to have from one place to another. */
static DWORD put_part(const KernelFile *file, const uint8_t *bytes, uint32_t from, uint32_t to)
{
    DWORD error = ERROR_SUCCESS;

    while (error == ERROR_SUCCESS && from < to) {
        uint32_t count = to - from < FS_DATA_SIZE ? to - from : FS_DATA_SIZE;
        FsSlot *slot = begin_kernel(file, FS_OP_WRITE);

        if (slot == NULL) {
            return ERROR_NOT_READY;
        }
        memcpy(slot->data, bytes + from, count);
        slot->arguments[1] = from;
        slot->arguments[2] = to - from;
        slot->data_length = count;
        error = ask(slot);
        if (error == ERROR_SUCCESS && slot->results[0] != count) {
            error = ERROR_GEN_FAILURE;
        }
        volume_end(slot);
        from += count;
    }

    return error;
}

/* Through an opening of its own: one whose write has failed takes nothing any more. */
static void cut_back(const char *full, uint32_t size)
{
    KernelFile file;
    bool existed;
    uint32_t size_there;

    if (open_kernel(full, FS_ACCESS_READ | FS_ACCESS_WRITE, OPEN_EXISTING, &file, &existed,
                    &size_there) == ERROR_SUCCESS) {
        (void) set_end(&file, size);
        kernel32_file_forget(&file);
    }
}

/*
 * The file is not emptied first: on a disk that is full, or one in memory that is
 * used up and does not say so, what it had would be gone and nothing would come
 * in its place. What needs more room than it had goes first, down to the disk,
 * and when that fails the rest is as it was; of one that was not there nothing
 * stays.
 */
DWORD kernel32_file_store(const char *full, const uint8_t *bytes, uint32_t length,
                          bool *existed_out, KernelFile *file)
{
    uint32_t size;

    if (!has_room_for(full, length)) {
        return ERROR_DISK_FULL;
    }

    DWORD error =
        open_kernel(full, FS_ACCESS_READ | FS_ACCESS_WRITE, OPEN_ALWAYS, file, existed_out, &size);

    if (error != ERROR_SUCCESS) {
        return error;
    }
    if (length > size) {
        error = set_end(file, length);
        if (error == ERROR_SUCCESS) {
            error = put_part(file, bytes, size, length);
        }
        if (error == ERROR_SUCCESS) {
            error = set_end(file, length);
        }
    }
    if (error == ERROR_SUCCESS) {
        error = put_part(file, bytes, 0, size < length ? size : length);
    }
    if (error == ERROR_SUCCESS) {
        error = set_end(file, length);
    }
    kernel32_file_forget(file);
    if (error != ERROR_SUCCESS && !*existed_out) {
        (void) kernel32_named(FS_OP_DELETE, full, NULL, 0);
    } else if (error != ERROR_SUCCESS && length > size) {
        cut_back(full, size);
    }

    /*
     * Watches hear what the system writes as they hear a program's writes
     * (ADR-224): a new name, then the size and the time (a shortcut AddItem
     * or SHAddToRecentDocs writes into an open folder window's folder).
     */
    if (kernel32_changes_watched()) {
        ChangePlace place;

        kernel32_change_place(full, &place);
        kernel32_change_signal(&place,
                               (existed_out != NULL && *existed_out ? 0U : CHANGE_FILE_NAME) |
                                   CHANGE_SIZE | CHANGE_LAST_WRITE);
    }

    return error;
}

/* Up to FS_DATA_SIZE bytes a request, until the file ends. */
bool kernel32_file_read(FileObject *file, void *buffer, DWORD count, DWORD *read_out)
{
    DWORD done = 0;

    if (!file->readable) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
        return false;
    }
    /* Q70FIO nul10, nul0; Q75FIO2 nul_r4: NUL has nothing to read, at the position it is at. */
    if (file->device != FILE_DEVICE_NONE) {
        *read_out = 0;
        return true;
    }
    while (done < count) {
        uint32_t asked = count - done < FS_DATA_SIZE ? count - done : FS_DATA_SIZE;
        FsSlot *slot = begin_file(file, FS_OP_READ);

        if (slot == NULL) {
            thread_set_last_error(ERROR_NOT_READY);
            return false;
        }
        slot->arguments[1] = file->position;
        slot->arguments[2] = asked;

        DWORD error = ask(slot);
        uint32_t got = volume_read_once(&slot->data_length);
        bool copied = error != ERROR_SUCCESS || got > asked ||
                      process_copy_out((uint8_t *) buffer + done, slot->data, got);

        volume_end(slot);
        if (error != ERROR_SUCCESS || got > asked) {
            thread_set_last_error(error != ERROR_SUCCESS ? error : ERROR_GEN_FAILURE);
            return false;
        }
        if (!copied) {
            thread_set_last_error(ERROR_NOACCESS);
            return false;
        }
        file->position += got;
        done += got;
        if (got < asked) {
            break;
        }
    }
    *read_out = done;

    return true;
}

/* Up to FS_DATA_SIZE bytes a request; writing nothing changes nothing (Q70FIO). */
bool kernel32_file_write(FileObject *file, const void *buffer, DWORD count, DWORD *written_out)
{
    DWORD done = 0;

    /*
     * Q70FIO nobuf, Q75FIO2 nobuf: an unbuffered write is whole sectors, at a
     * sector's start; else 5, the position kept.
     */
    if (!file->writable || (file->unbuffered && (count % UNBUFFERED_SECTOR != 0 ||
                                                 file->position % UNBUFFERED_SECTOR != 0))) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
        return false;
    }
    /*
     * Q55FILE nul; Q75FIO2 nul_w5, nul_w3: NUL takes every byte and keeps none,
     * its position moving past them. A port is never written: COM1 is the
     * kernel's log (PROVISIONAL: as NUL).
     */
    if (file->device != FILE_DEVICE_NONE) {
        (void) buffer;
        file->position += count;
        *written_out = count;
        return true;
    }
    kernel32_change_mark(file, CHANGE_SIZE | CHANGE_LAST_WRITE);
    while (done < count) {
        uint32_t asked = count - done < FS_DATA_SIZE ? count - done : FS_DATA_SIZE;
        FsSlot *slot = begin_file(file, FS_OP_WRITE);

        if (slot == NULL) {
            thread_set_last_error(ERROR_NOT_READY);
            return false;
        }
        if (!process_copy_in(slot->data, (const uint8_t *) buffer + done, asked)) {
            volume_end(slot);
            thread_set_last_error(ERROR_NOACCESS);
            return false;
        }
        /* Q72FLOP wf: the server refuses a write the disk cannot hold whole. */
        slot->arguments[1] = file->position;
        slot->arguments[2] = count - done;
        slot->data_length = asked;

        DWORD error = ask(slot);
        uint32_t put = volume_read_once(&slot->results[0]);

        /* A mapping of the file takes the bytes into the pages nothing has touched (ADR-201). */
        if (put <= asked) {
            kernel32_mappings_patch(file, file->position, slot->data, put, NULL);
        }
        volume_end(slot);
        if (put > asked) {
            thread_set_last_error(ERROR_GEN_FAILURE);
            return false;
        }
        file->position += put;
        done += put;
        if (error != ERROR_SUCCESS) {
            thread_set_last_error(error);
            if (done == 0) {
                return false;
            }
            break;
        }
    }
    *written_out = done;

    return true;
}

DWORD kernel32_file_read_at(FileObject *file, uint32_t where, void *bytes, uint32_t count,
                            uint32_t *got_out)
{
    DWORD error = ERROR_SUCCESS;
    uint32_t done = 0;

    while (error == ERROR_SUCCESS && done < count) {
        uint32_t asked = count - done < FS_DATA_SIZE ? count - done : FS_DATA_SIZE;
        FsSlot *slot = begin_file(file, FS_OP_READ);

        if (slot == NULL) {
            error = ERROR_NOT_READY;
            break;
        }
        slot->arguments[1] = where + done;
        slot->arguments[2] = asked;
        error = ask(slot);

        uint32_t got = volume_read_once(&slot->data_length);

        if (error == ERROR_SUCCESS && got > asked) {
            error = ERROR_GEN_FAILURE;
        }
        if (error == ERROR_SUCCESS) {
            memcpy((uint8_t *) bytes + done, slot->data, got);
            done += got;
        }
        volume_end(slot);
        if (error == ERROR_SUCCESS && got < asked) {
            break;
        }
    }
    *got_out = done;

    return error;
}

DWORD kernel32_file_write_at(FileObject *file, uint32_t where, const void *bytes, uint32_t count)
{
    uint32_t done = 0;

    while (done < count) {
        uint32_t asked = count - done < FS_DATA_SIZE ? count - done : FS_DATA_SIZE;
        FsSlot *slot = begin_file(file, FS_OP_WRITE);

        if (slot == NULL) {
            return ERROR_NOT_READY;
        }
        memcpy(slot->data, (const uint8_t *) bytes + done, asked);
        slot->arguments[1] = where + done;
        slot->arguments[2] = count - done;
        slot->data_length = asked;

        DWORD error = ask(slot);
        uint32_t put = slot->results[0];

        volume_end(slot);
        if (error != ERROR_SUCCESS) {
            return error;
        }
        if (put != asked) {
            return ERROR_GEN_FAILURE;
        }
        done += put;
    }

    return ERROR_SUCCESS;
}

DWORD kernel32_file_hold(const char *full, FileObject **file_out, uint32_t *size_out)
{
    uint32_t letter = (uint8_t) full[0];
    uint32_t epoch = volume_epoch(letter);
    FsSlot *slot = begin(letter, FS_OP_OPEN);

    *file_out = NULL;
    *size_out = 0;
    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    memcpy(slot->name, full + 2, strlen(full + 2) + 1);
    slot->arguments[0] = FS_ACCESS_READ;
    slot->arguments[1] = FS_SHARE_READ;
    slot->arguments[2] = OPEN_EXISTING;
    slot->arguments[3] = 0;
    slot->arguments[4] = 0;

    DWORD error = ask(slot);
    uint32_t open = slot->results[0];

    volume_end(slot);
    if (error != ERROR_SUCCESS) {
        return error;
    }

    FileObject *file = file_object_create(letter, open, epoch, true, false);

    if (file == NULL) {
        volume_tell(letter, FS_OP_CLOSE, open);
        return ERROR_TOO_MANY_OPEN_FILES;
    }
    error = kernel32_file_length(file, size_out);
    if (error != ERROR_SUCCESS) {
        file_object_release(file);
        return error;
    }
    *file_out = file;

    return ERROR_SUCCESS;
}

DWORD kernel32_file_length(FileObject *file, uint32_t *size_out)
{
    FsSlot *slot = begin_file(file, FS_OP_SIZE);

    *size_out = 0;
    if (slot == NULL) {
        return ERROR_NOT_READY;
    }

    DWORD error = ask(slot);

    *size_out = slot->results[0];
    volume_end(slot);

    return error;
}

DWORD kernel32_file_resize(FileObject *file, uint32_t size)
{
    FsSlot *slot = begin_file(file, FS_OP_SET_END);

    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    slot->arguments[1] = size;

    DWORD error = ask(slot);

    volume_end(slot);

    return error;
}

/* The file's size from its server; false with the last error set. */
static bool size_of(FileObject *file, uint32_t *size_out)
{
    /* Q55FILE nul, Q70FIO nultype: NUL is always empty; Q75FIO2 dop: COM1 has no size. */
    if (file->device != FILE_DEVICE_NONE) {
        uint32_t error = device_name_call((device_name_t) file->device, DeviceCallSize);

        if (error != 0) {
            thread_set_last_error(error);
            return false;
        }
        *size_out = 0;
        return true;
    }

    FsSlot *slot = begin_file(file, FS_OP_SIZE);

    if (slot == NULL) {
        thread_set_last_error(ERROR_NOT_READY);
        return false;
    }

    DWORD error = ask(slot);

    *size_out = slot->results[0];
    volume_end(slot);
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return false;
    }

    return true;
}

/* A failed seek with a high word sets it to -1 (Q55FILE seekhi hi1, minus1). */
static DWORD seek_failed(DWORD error, LONG *distance_high)
{
    LONG high = -1;

    thread_set_last_error(error);
    if (distance_high != NULL) {
        process_copy_out(distance_high, &high, sizeof(high));
    }

    return INVALID_SET_FILE_POINTER;
}

/*
 * Q55FILE seek and seekhi: a method Win32 has not is 87; a move from the
 * start to before it is 87, and from anywhere else 131 (PROVISIONAL from
 * the end); a position past 4 GiB, which FAT cannot hold, is 87. A failure
 * keeps the position. An answer leaves the last error as it was.
 */
DWORD kernel32_file_seek(FileObject *file, LONG distance, LONG *distance_high, DWORD method)
{
    int64_t move = distance;
    int64_t base;
    uint32_t size;

    if (distance_high != NULL) {
        LONG high;

        if (!process_copy_in(&high, distance_high, sizeof(high))) {
            thread_set_last_error(ERROR_NOACCESS);
            return INVALID_SET_FILE_POINTER;
        }
        move = (int64_t) (((uint64_t) (uint32_t) high << 32) | (uint32_t) distance);
    }
    switch (method) {
    case FILE_BEGIN:
        base = 0;
        break;
    case FILE_CURRENT:
        base = file->position;
        break;
    case FILE_END:
        if (!size_of(file, &size)) {
            return seek_failed(thread_last_error(), distance_high);
        }
        base = size;
        break;
    default:
        return seek_failed(ERROR_INVALID_PARAMETER, distance_high);
    }

    int64_t position = base + move;

    if (position < 0) {
        return seek_failed(method == FILE_BEGIN ? ERROR_INVALID_PARAMETER : ERROR_NEGATIVE_SEEK,
                           distance_high);
    }
    if (position > (int64_t) UINT32_MAX) {
        return seek_failed(ERROR_INVALID_PARAMETER, distance_high);
    }
    file->position = (uint32_t) position;
    if (distance_high != NULL) {
        LONG high = 0;

        if (!process_copy_out(distance_high, &high, sizeof(high))) {
            thread_set_last_error(ERROR_NOACCESS);
            return INVALID_SET_FILE_POINTER;
        }
    }

    return file->position;
}

DWORD kernel32_file_size(FileObject *file, DWORD *size_high)
{
    uint32_t size;

    if (!size_of(file, &size)) {
        return INVALID_FILE_SIZE;
    }
    if (size_high != NULL) {
        DWORD high = 0;

        if (!process_copy_out(size_high, &high, sizeof(high))) {
            thread_set_last_error(ERROR_NOACCESS);
            return INVALID_FILE_SIZE;
        }
    }

    return size;
}

/*
 * Whether a device answers the call without a file behind it, *answer_out
 * then saying how (Q75FIO2 dop). A call it does leaves the last error alone.
 */
static bool device_answers(const FileObject *file, device_call_t call, BOOL *answer_out)
{
    if (file->device == FILE_DEVICE_NONE) {
        return false;
    }

    uint32_t error = device_name_call((device_name_t) file->device, call);

    if (error != 0) {
        thread_set_last_error(error);
    }
    *answer_out = error == 0;

    return true;
}

/* The file ends where the position is: cut there, or grown to it. */
BOOL kernel32_file_set_end(FileObject *file)
{
    BOOL device_answer;

    if (device_answers(file, DeviceCallSetEnd, &device_answer)) {
        return device_answer;
    }
    if (!file->writable) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    kernel32_change_mark(file, CHANGE_SIZE | CHANGE_LAST_WRITE);

    FsSlot *slot = begin_file(file, FS_OP_SET_END);

    if (slot == NULL) {
        thread_set_last_error(ERROR_NOT_READY);
        return FALSE;
    }
    slot->arguments[1] = file->position;

    DWORD error = ask(slot);

    volume_end(slot);
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return FALSE;
    }

    return TRUE;
}

/* Q55FILE: a file open for reading only has nothing to flush, and says so with 5. */
BOOL kernel32_file_flush(FileObject *file)
{
    BOOL device_answer;

    if (device_answers(file, DeviceCallFlush, &device_answer)) {
        return device_answer;
    }
    if (!file->writable) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
        return FALSE;
    }

    FsSlot *slot = begin_file(file, FS_OP_FLUSH);

    if (slot == NULL) {
        thread_set_last_error(ERROR_NOT_READY);
        return FALSE;
    }

    DWORD error = ask(slot);

    volume_end(slot);
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return FALSE;
    }

    return TRUE;
}

FILETIME kernel32_filetime_of(uint16_t date, uint16_t time, uint32_t hundredths)
{
    CalendarDosStamp stamp = {date, time, hundredths};
    CalendarTime moment;
    uint64_t ticks = 0;
    FILETIME filetime = {0, 0};

    /* The zone has no bias, so local time is the system's (time.c, PROVISIONAL). */
    if (calendar_from_dos(&stamp, &moment) && calendar_to_filetime(&moment, &ticks)) {
        filetime.dwLowDateTime = (DWORD) ticks;
        filetime.dwHighDateTime = (DWORD) (ticks >> 32);
    }

    return filetime;
}

bool kernel32_file_information_of(FileObject *file, uint32_t results_out[FS_ARGUMENTS])
{
    FsSlot *slot = begin_file(file, FS_OP_INFORMATION);

    if (slot == NULL) {
        thread_set_last_error(ERROR_NOT_READY);
        return false;
    }

    DWORD error = ask(slot);

    if (error == ERROR_SUCCESS) {
        memcpy(results_out, slot->results, sizeof(slot->results));
    }
    volume_end(slot);
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return false;
    }

    return true;
}

/* The three times FS_OP_INFORMATION answers, as Win32 counts them. */
static void times_of(const uint32_t results[FS_ARGUMENTS], FILETIME *created, FILETIME *accessed,
                     FILETIME *written)
{
    *created = kernel32_filetime_of((uint16_t) (results[2] >> 16), (uint16_t) results[2],
                                    results[3] & 0xFFU);
    *accessed = kernel32_filetime_of((uint16_t) (results[3] >> 16), 0, 0);
    *written = kernel32_filetime_of((uint16_t) (results[4] >> 16), (uint16_t) results[4], 0);
}

/* A time copied out to the program where it gave a place for it. */
static bool put_time(FILETIME *destination, const FILETIME *time)
{
    return destination == NULL || process_copy_out(destination, time, sizeof(*time));
}

/*
 * Q55FILE times: a file's times as FAT keeps them, the creation time to the
 * hundredth, the access time a date alone and the write time to the even
 * second; a stamp that names no moment reads as 0 (y2107).
 */
BOOL kernel32_file_times(FileObject *file, FILETIME *lpCreationTime, FILETIME *lpLastAccessTime,
                         FILETIME *lpLastWriteTime)
{
    uint32_t results[FS_ARGUMENTS];
    FILETIME created;
    FILETIME accessed;
    FILETIME written;

    BOOL device_answer;

    if (device_answers(file, DeviceCallTimes, &device_answer)) {
        return device_answer;
    }

    if (!kernel32_file_information_of(file, results)) {
        return FALSE;
    }
    times_of(results, &created, &accessed, &written);
    if (!put_time(lpCreationTime, &created) || !put_time(lpLastAccessTime, &accessed) ||
        !put_time(lpLastWriteTime, &written)) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/* A time the program gave as a FAT stamp; false for one FAT cannot hold, before 1980. */
static bool stamp_of(const FILETIME *pointer, CalendarDosStamp *stamp_out, bool *bad_block)
{
    FILETIME time;

    if (!process_copy_in(&time, pointer, sizeof(time))) {
        *bad_block = true;
        return false;
    }

    return calendar_filetime_to_dos(((uint64_t) time.dwHighDateTime << 32) | time.dwLowDateTime,
                                    stamp_out);
}

/*
 * Q55FILE times: only the times given are set, each as FAT holds it, through
 * a handle that may write (set_on_r 5); a time before 1980 sets nothing and
 * is ERROR_INVALID_DATA (y1970, y1979), one in 2107 is a stamp of 0 (y2107).
 */
BOOL kernel32_file_set_times(FileObject *file, const FILETIME *lpCreationTime,
                             const FILETIME *lpLastAccessTime, const FILETIME *lpLastWriteTime)
{
    kernel32_change_mark(file, CHANGE_LAST_WRITE);
    CalendarDosStamp created = {0, 0, 0};
    CalendarDosStamp accessed = {0, 0, 0};
    CalendarDosStamp written = {0, 0, 0};
    bool bad_block = false;
    uint32_t which = 0;

    BOOL device_answer;

    if (device_answers(file, DeviceCallSetTimes, &device_answer)) {
        return device_answer;
    }

    if (!file->writable) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
        return FALSE;
    }
    if ((lpCreationTime != NULL && !stamp_of(lpCreationTime, &created, &bad_block)) ||
        (lpLastAccessTime != NULL && !stamp_of(lpLastAccessTime, &accessed, &bad_block)) ||
        (lpLastWriteTime != NULL && !stamp_of(lpLastWriteTime, &written, &bad_block))) {
        thread_set_last_error(bad_block ? ERROR_NOACCESS : ERROR_INVALID_DATA);
        return FALSE;
    }
    which |= lpCreationTime != NULL ? FS_TIMES_CREATION : 0U;
    which |= lpLastAccessTime != NULL ? FS_TIMES_ACCESS : 0U;
    which |= lpLastWriteTime != NULL ? FS_TIMES_WRITE : 0U;
    if (which == 0) {
        return TRUE;
    }

    FsSlot *slot = begin_file(file, FS_OP_SET_TIMES);

    if (slot == NULL) {
        thread_set_last_error(ERROR_NOT_READY);
        return FALSE;
    }
    slot->arguments[1] = which;
    slot->arguments[2] = ((uint32_t) created.date << 16) | created.time;
    slot->arguments[3] = created.hundredths;
    slot->arguments[4] = accessed.date;
    slot->arguments[5] = ((uint32_t) written.date << 16) | written.time;

    DWORD error = ask(slot);

    volume_end(slot);
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return FALSE;
    }

    return TRUE;
}

/*
 * Q55FILE info: the file's attributes, times and size, the volume's serial,
 * one link, and an index the same for every handle to the file and another
 * for any other file (bsame).
 */
BOOL kernel32_file_information(FileObject *file, BY_HANDLE_FILE_INFORMATION *lpFileInformation)
{
    uint32_t results[FS_ARGUMENTS];
    BY_HANDLE_FILE_INFORMATION information;

    BOOL device_answer;

    if (device_answers(file, DeviceCallInformation, &device_answer)) {
        return device_answer;
    }

    if (!kernel32_file_information_of(file, results)) {
        return FALSE;
    }
    memset(&information, 0, sizeof(information));
    information.dwFileAttributes = results[0];
    times_of(results, &information.ftCreationTime, &information.ftLastAccessTime,
             &information.ftLastWriteTime);
    information.dwVolumeSerialNumber = results[5];
    information.nFileSizeLow = results[1];
    information.nNumberOfLinks = 1;
    information.nFileIndexHigh = results[6];
    information.nFileIndexLow = results[7];
    if (!process_copy_out(lpFileInformation, &information, sizeof(information))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/*
 * Q55FILE lock and unlock: a range of the file for this handle's open alone,
 * which its duplicates share (Q70FIO); a range starting at 4 GiB or more is
 * 87 (lock_4g), as is one 4 GiB long or more (Q75FIO2 len_hi1).
 */
BOOL kernel32_file_lock(FileObject *file, DWORD offset_low, DWORD offset_high, DWORD length_low,
                        DWORD length_high, bool lock)
{
    BOOL device_answer;

    if (device_answers(file, DeviceCallLock, &device_answer)) {
        return device_answer;
    }
    if (offset_high != 0 || length_high != 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    /* Q75FIO2 len_wrap: a range ending past 4 GiB is locked by no one, nor unlocked. */
    if ((uint64_t) offset_low + length_low > 0x100000000ULL) {
        thread_set_last_error(ERROR_LOCK_VIOLATION);
        return FALSE;
    }

    FsSlot *slot = begin_file(file, lock ? FS_OP_LOCK : FS_OP_UNLOCK);

    if (slot == NULL) {
        thread_set_last_error(ERROR_NOT_READY);
        return FALSE;
    }
    slot->arguments[1] = offset_low;
    slot->arguments[2] = length_low;

    DWORD error = ask(slot);

    volume_end(slot);
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return FALSE;
    }

    return TRUE;
}
