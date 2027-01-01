/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOS's files (ADR-277): the system file table, shared by every handle that
 * names an entry, and the program's handle table, read and written where its
 * PSP says it is, as DOS keeps it there. The first three entries are AUX, CON
 * and PRN, which the PSP's first five handles name; files are the system's,
 * through DosOs. Pure, as the rest of the DOS layer.
 */

#include "dos.h"

#include <stddef.h>

#include "dos_calls.h"

#define PIECE 256U
#define CTRL_Z 0x1AU
#define DOS_FILE_AUX 0U
#define DOS_FILE_PRN 2U
#define ATTRIBUTE_DIRECTORY 0x10U
/* 440Dh's category and function: a disk's media ID, 25 bytes. */
#define MEDIA_ID 0x0866U
#define MEDIA_ID_SIZE 25U
#define FILE_NOT_WRITTEN 0x0040U
#define FREE_HANDLE 0xFFU
#define PSP_HANDLES 0x34U
#define PSP_HANDLE_COUNT 0x32U
#define STDERR_HANDLE 2U
/* 42h's origins: the position. */
#define SEEK_CURRENT 1U
/* An open mode's bit for a file a child does not get. */
#define OPEN_PRIVATE 0x80U
/* 4401h's DH: any bit but the lowest is refused. */
#define STATE_REFUSED 0xFE00U

/*
 * What 4400h says of each device just opened: its driver's attributes, bits 7
 * and 6 set in the low byte, as MS-DOS 4 opens one (PROVISIONAL). CON's, AUX's
 * and PRN's are those of a child's handles 0 to 4 on Windows 95 (D2's C6.2);
 * NUL's and CLOCK$'s are MS-DOS's (PROVISIONAL), COMn's are AUX's and LPTn's
 * PRN's.
 */
static const uint16_t device_words[] = {
    [DosDeviceNone] = 0,        [DosDeviceNul] = 0x80C4U,   [DosDeviceCon] = 0x80D3U,
    [DosDeviceAux] = 0x80C0U,   [DosDevicePrn] = 0xA0C0U,   [DosDeviceClock] = 0x80C8U,
    [DosDeviceCom] = 0x80C0U,   [DosDeviceLpt] = 0xA0C0U,
};

static uint8_t first_state(uint8_t device)
{
    return (uint8_t) (device_words[device] & 0xFFU);
}

/* A program's handle table: where its PSP says, and how many. */
static bool table_of(Vm *vm, uint16_t psp, uint16_t *segment_out, uint16_t *offset_out,
                     uint16_t *count_out)
{
    return cpu_low_read16(vm, psp, PSP_HANDLES, offset_out) &&
           cpu_low_read16(vm, psp, PSP_HANDLES + 2U, segment_out) &&
           cpu_low_read16(vm, psp, PSP_HANDLE_COUNT, count_out);
}

/* The current program's. */
static bool handle_table(Vm *vm, const Dos *dos, uint16_t *segment_out, uint16_t *offset_out,
                         uint16_t *count_out)
{
    return table_of(vm, dos->psp, segment_out, offset_out, count_out);
}

/* The file table entry @p handle names, or FREE_HANDLE. */
static uint8_t entry_of(Vm *vm, const Dos *dos, uint16_t handle)
{
    uint16_t segment = 0;
    uint16_t offset = 0;
    uint16_t count = 0;
    uint8_t entry = FREE_HANDLE;

    if (!handle_table(vm, dos, &segment, &offset, &count) || handle >= count ||
        !cpu_low_read(vm, segment, offset + handle, &entry, 1) || entry >= DOS_FILES ||
        dos->files[entry].references == 0) {
        return FREE_HANDLE;
    }

    return entry;
}

static bool set_handle(Vm *vm, const Dos *dos, uint16_t handle, uint8_t entry)
{
    uint16_t segment = 0;
    uint16_t offset = 0;
    uint16_t count = 0;

    return handle_table(vm, dos, &segment, &offset, &count) && handle < count &&
           cpu_low_write(vm, segment, offset + handle, &entry, 1);
}

/* The program's first free handle, or count when it has none. */
static uint16_t free_handle(Vm *vm, const Dos *dos)
{
    uint16_t segment = 0;
    uint16_t offset = 0;
    uint16_t count = 0;
    uint16_t handle = 0;

    if (!handle_table(vm, dos, &segment, &offset, &count)) {
        return FREE_HANDLE;
    }
    for (; handle < count; handle++) {
        uint8_t entry = 0;

        if (cpu_low_read(vm, segment, offset + handle, &entry, 1) && entry == FREE_HANDLE) {
            break;
        }
    }

    return handle == count ? FREE_HANDLE : handle;
}

static bool has_files(const Dos *dos)
{
    return dos->os->file_open != NULL;
}

/* 3Ch, 3Dh and 5Bh: a file opened or made, a handle and a table entry for it. */
bool dos_open_path(Vm *vm, Dos *dos, const char *path, uint8_t how, uint8_t mode,
                   uint16_t attributes, uint16_t *handle_out, uint16_t *error_out)
{
    uint16_t handle = free_handle(vm, dos);
    uint8_t entry = DOS_FILE_FIRST;
    uint8_t access = (uint8_t) (mode & 0x07U);

    *error_out = DOS_ERROR_FILE_NOT_FOUND;
    if (!has_files(dos)) {
        return false;
    }
    if (how == DosOpenExisting && access > DOS_ACCESS_READ_WRITE) {
        *error_out = DOS_ERROR_INVALID_ACCESS;
        return false;
    }
    while (entry < DOS_FILES && dos->files[entry].references != 0) {
        entry++;
    }
    if (handle == FREE_HANDLE || entry == DOS_FILES) {
        *error_out = DOS_ERROR_TOO_MANY_FILES;
        return false;
    }
    if (how != DosOpenExisting) {
        access = DOS_ACCESS_READ_WRITE;
    }

    /*
     * A device's name, in a directory that is there, is the device, made or
     * opened alike; in one that is not, the path is not found (D2's T04).
     */
    bool directory = true;
    dos_device_t device = dos_device_at(dos, path, &directory);

    if (!directory) {
        *error_out = DOS_ERROR_PATH_NOT_FOUND;
        return false;
    }
    if (device != DosDeviceNone) {
        if (!set_handle(vm, dos, handle, entry)) {
            *error_out = DOS_ERROR_TOO_MANY_FILES;
            return false;
        }
        dos->files[entry].file = 0;
        dos->files[entry].device = (uint8_t) device;
        dos->files[entry].state = first_state((uint8_t) device);
        dos->files[entry].drive = 0;
        dos->files[entry].references = 1;
        dos->files[entry].access = access;
        dos->files[entry].written = false;
        dos->files[entry].not_inherited = (mode & OPEN_PRIVATE) != 0;
        *handle_out = handle;
        return true;
    }

    uint32_t file = dos->os->file_open(
        dos->os_context, path, how, how == DosOpenExisting ? mode : access, attributes, error_out);

    if (file == 0) {
        return false;
    }
    if (!set_handle(vm, dos, handle, entry)) {
        dos->os->file_close(dos->os_context, file);
        *error_out = DOS_ERROR_TOO_MANY_FILES;
        return false;
    }
    dos->files[entry].drive =
        path[0] != '\0' && path[1] == ':'
            ? (uint8_t) ((path[0] | 0x20) - 'a')
            : (dos->os->drive_get != NULL ? dos->os->drive_get(dos->os_context) : 2U);
    dos->files[entry].file = file;
    dos->files[entry].device = DosDeviceNone;
    dos->files[entry].state = 0;
    dos->files[entry].references = 1;
    dos->files[entry].access = access;
    dos->files[entry].written = false;
    dos->files[entry].not_inherited = (mode & OPEN_PRIVATE) != 0;
    *handle_out = handle;

    return true;
}

/* 3Ch, 3Dh and 5Bh: a file opened or made, a handle and a table entry for it. */
static cpu_next_t open_file(Vm *vm, Dos *dos, GuestRegs *regs, uint8_t kind)
{
    char path[DOS_PATH_SIZE];
    uint16_t handle = 0;
    uint16_t error = DOS_ERROR_FILE_NOT_FOUND;

    uint8_t mode = kind == DosOpenExisting ? (uint8_t) (regs->eax & 0xFFU) : 0U;

    if (!dos_name_at(vm, regs->ds, regs->edx, DosNameOpened, path, &error) ||
        !dos_open_path(vm, dos, path, kind, mode, (uint16_t) (regs->ecx & DOS_OFFSET_MASK), &handle,
                       &error)) {
        return dos_fail(regs, error);
    }
    dos_set_word(&regs->eax, handle);

    return dos_succeed(regs);
}

/* 6C00h's actions in DX, and what it did, in CX. */
#define OPEN_IF_THERE 0x01U
#define REPLACE_IF_THERE 0x02U
#define CREATE_IF_NOT 0x10U
#define DID_OPEN 1U
#define DID_CREATE 2U
#define DID_REPLACE 3U

#define ERROR_FILE_EXISTS 80U

cpu_next_t dos_open_extended(Vm *vm, Dos *dos, GuestRegs *regs, const char *path)
{
    uint16_t error = DOS_ERROR_FILE_NOT_FOUND;
    uint16_t attributes = 0;
    uint16_t handle = 0;
    uint8_t action = (uint8_t) (regs->edx & 0xFFU);
    bool directory = true;
    uint8_t how;
    uint16_t did;

    if (dos->os->path_attributes == NULL) {
        return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
    }
    if (dos_device_at(dos, path, &directory) != DosDeviceNone ||
        dos->os->path_attributes(dos->os_context, path, false, &attributes, &error)) {
        if ((action & REPLACE_IF_THERE) != 0) {
            how = DosCreate;
            did = DID_REPLACE;
        } else if ((action & OPEN_IF_THERE) != 0) {
            how = DosOpenExisting;
            did = DID_OPEN;
        } else {
            return dos_fail(regs, ERROR_FILE_EXISTS);
        }
    } else if ((action & CREATE_IF_NOT) != 0 && error == DOS_ERROR_FILE_NOT_FOUND) {
        how = DosCreateNew;
        did = DID_CREATE;
    } else {
        return dos_fail(regs, error);
    }
    if (!dos_open_path(vm, dos, path, how, (uint8_t) (regs->ebx & 0xFFU),
                       (uint16_t) (regs->ecx & DOS_OFFSET_MASK), &handle, &error)) {
        return dos_fail(regs, error);
    }
    dos_set_word(&regs->eax, handle);
    dos_set_word(&regs->ecx, did);

    return dos_succeed(regs);
}

/* 6C00h, whose name is at DS:SI, not DX; it has no other subfunction (PROVISIONAL). */
static cpu_next_t open_chosen(Vm *vm, Dos *dos, GuestRegs *regs)
{
    char path[DOS_PATH_SIZE];
    uint16_t error;

    if ((regs->eax & 0xFFU) != 0) {
        return dos_fail(regs, DOS_ERROR_INVALID_FUNCTION);
    }
    if (!dos_name_at(vm, regs->ds, regs->esi, DosNameOpened, path, &error)) {
        return dos_fail(regs, error);
    }

    return dos_open_extended(vm, dos, regs, path);
}

/* Whether a system file is behind the entry: none is behind AUX, CON, PRN or a named device. */
static bool has_file(const Dos *dos, uint8_t entry)
{
    return dos->files[entry].device == DosDeviceNone;
}

/* Whether the entry is the console's: the one handles 0 to 2 start with, or CON opened by name. */
static bool is_con(const Dos *dos, uint8_t entry)
{
    return dos->files[entry].device == DosDeviceCon;
}

/* An entry one fewer handle names: the file closed with its last one; AUX, CON and PRN stay. */
static void release(Dos *dos, uint8_t entry)
{
    DosFile *file = &dos->files[entry];

    if (entry < DOS_FILE_FIRST) {
        return;
    }
    if (--file->references == 0) {
        if (file->device == DosDeviceNone) {
            dos->os->file_close(dos->os_context, file->file);
        }
        file->file = 0;
        file->device = DosDeviceNone;
    }
}

bool dos_handle_is_con(Vm *vm, const Dos *dos, uint16_t handle)
{
    uint8_t entry = entry_of(vm, dos, handle);

    return entry != FREE_HANDLE && is_con(dos, entry);
}

uint8_t *dos_device_state(Vm *vm, Dos *dos, uint16_t handle)
{
    uint8_t entry = entry_of(vm, dos, handle);

    if (entry == FREE_HANDLE || has_file(dos, entry)) {
        return NULL;
    }

    return &dos->files[entry].state;
}

dos_device_t dos_device_at(Dos *dos, const char *path, bool *directory_out)
{
    static const struct
    {
        const char *name;
        dos_device_t device;
    } devices[] = {
        {"NUL", DosDeviceNul},  {"CON", DosDeviceCon},      {"AUX", DosDeviceAux},
        {"PRN", DosDevicePrn},  {"CLOCK$", DosDeviceClock}, {"COM1", DosDeviceCom},
        {"COM2", DosDeviceCom}, {"COM3", DosDeviceCom},     {"COM4", DosDeviceCom},
        {"LPT1", DosDeviceLpt}, {"LPT2", DosDeviceLpt},     {"LPT3", DosDeviceLpt},
    };
    uint32_t last = 0;
    uint32_t end;
    dos_device_t found = DosDeviceNone;

    *directory_out = true;
    for (uint32_t at = 0; path[at] != '\0'; at++) {
        if (path[at] == '\\' || path[at] == '/' || (at == 1 && path[at] == ':')) {
            last = at + 1U;
        }
    }
    end = last;
    while (path[end] != '\0' && path[end] != '.' && path[end] != ':') {
        end++;
    }
    if (path[end] == ':' && path[end + 1U] != '\0') {
        return DosDeviceNone;
    }
    for (uint32_t which = 0; which < sizeof(devices) / sizeof(devices[0]); which++) {
        const char *name = devices[which].name;
        uint32_t at = 0;

        while (last + at < end && name[at] != '\0' &&
               (path[last + at] == name[at] || path[last + at] == (name[at] | 0x20))) {
            at++;
        }
        if (last + at == end && name[at] == '\0') {
            found = devices[which].device;
            break;
        }
    }

    /* The directory before the name, unless there is none or it is a drive's root or current. */
    if (found != DosDeviceNone && last > 0 && !(last == 2U && path[1] == ':') &&
        !(last == 3U && path[1] == ':') && last != 1U && dos->os->path_attributes != NULL) {
        char directory[DOS_PATH_SIZE];
        uint16_t attributes = 0;
        uint16_t error = 0;
        uint32_t length = last - 1U < DOS_PATH_SIZE ? last - 1U : DOS_PATH_SIZE - 1U;

        for (uint32_t at = 0; at < length; at++) {
            directory[at] = path[at];
        }
        directory[length] = '\0';
        *directory_out =
            dos->os->path_attributes(dos->os_context, directory, false, &attributes, &error) &&
            (attributes & ATTRIBUTE_DIRECTORY) != 0;
    }

    return *directory_out ? found : DosDeviceNone;
}

bool dos_handle_write(Vm *vm, Dos *dos, uint16_t handle, const uint8_t *bytes, uint32_t count,
                      uint32_t *written_out, uint16_t *error_out)
{
    uint8_t entry = entry_of(vm, dos, handle);

    *written_out = 0;
    *error_out = 0;
    if (entry == FREE_HANDLE) {
        *error_out = DOS_ERROR_INVALID_HANDLE;
        return false;
    }
    if (count == 0) {
        return true;
    }
    if (is_con(dos, entry)) {
        return dos->os->write(dos->os_context, handle == STDERR_HANDLE ? STDERR_HANDLE : 1U, bytes,
                              count, written_out);
    }
    if (!has_file(dos, entry)) {
        *written_out = count;
        return true;
    }

    DosFile *file = &dos->files[entry];

    if (file->access == DOS_ACCESS_READ) {
        *error_out = DOS_ERROR_ACCESS_DENIED;
        return false;
    }
    if (!dos->os->file_write(dos->os_context, file->file, bytes, count, written_out, error_out)) {
        return false;
    }
    file->written = true;

    return true;
}

uint32_t dos_handle_host(Vm *vm, const Dos *dos, uint16_t handle)
{
    uint8_t entry = entry_of(vm, dos, handle);

    if (entry == FREE_HANDLE || is_con(dos, entry)) {
        return DOS_HOST_CON;
    }

    return has_file(dos, entry) ? dos->files[entry].file : DOS_HOST_NUL;
}

bool dos_handle_read(Vm *vm, Dos *dos, uint16_t handle, uint8_t *bytes, uint32_t count,
                     uint32_t *read_out, uint16_t *error_out)
{
    uint8_t entry = entry_of(vm, dos, handle);

    *read_out = 0;
    *error_out = 0;
    if (entry == FREE_HANDLE) {
        *error_out = DOS_ERROR_INVALID_HANDLE;
        return false;
    }
    if (!has_file(dos, entry) || count == 0) {
        return true;
    }

    DosFile *file = &dos->files[entry];

    if (file->access == DOS_ACCESS_WRITE) {
        *error_out = DOS_ERROR_ACCESS_DENIED;
        return false;
    }

    return dos->os->file_read(dos->os_context, file->file, bytes, count, read_out, error_out);
}

void dos_handle_unread(Vm *vm, Dos *dos, uint16_t handle, uint32_t count)
{
    uint8_t entry = entry_of(vm, dos, handle);
    uint32_t position = 0;
    uint16_t error = 0;

    if (entry != FREE_HANDLE && has_file(dos, entry) && count != 0) {
        (void) dos->os->file_seek(dos->os_context, dos->files[entry].file, -(int32_t) count,
                                  SEEK_CURRENT, &position, &error);
    }
}

bool dos_close_handle(Vm *vm, Dos *dos, uint16_t handle)
{
    uint8_t entry = entry_of(vm, dos, handle);

    if (entry == FREE_HANDLE || !set_handle(vm, dos, handle, FREE_HANDLE)) {
        return false;
    }
    release(dos, entry);

    return true;
}

bool dos_handle_time(Vm *vm, Dos *dos, uint16_t handle, uint16_t *date_out, uint16_t *time_out)
{
    uint8_t entry = entry_of(vm, dos, handle);
    uint16_t error = 0;

    *date_out = 0;
    *time_out = 0;

    return entry >= DOS_FILE_FIRST && entry != FREE_HANDLE &&
           dos->os->file_time(dos->os_context, dos->files[entry].file, false, date_out, time_out,
                              &error);
}

/* 3Eh. */
static cpu_next_t close_handle(Vm *vm, Dos *dos, GuestRegs *regs)
{
    return dos_close_handle(vm, dos, (uint16_t) (regs->ebx & DOS_OFFSET_MASK))
               ? dos_succeed(regs)
               : dos_fail(regs, DOS_ERROR_INVALID_HANDLE);
}

/* 45h: a second handle for the same entry. */
static cpu_next_t duplicate(Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint8_t entry = entry_of(vm, dos, (uint16_t) (regs->ebx & DOS_OFFSET_MASK));
    uint16_t handle = free_handle(vm, dos);

    if (entry == FREE_HANDLE) {
        return dos_fail(regs, DOS_ERROR_INVALID_HANDLE);
    }
    if (handle == FREE_HANDLE || !set_handle(vm, dos, handle, entry)) {
        return dos_fail(regs, DOS_ERROR_TOO_MANY_FILES);
    }
    if (entry >= DOS_FILE_FIRST) {
        dos->files[entry].references++;
    }
    dos_set_word(&regs->eax, handle);

    return dos_succeed(regs);
}

/* A piece of 40h's bytes to where @p handle goes, CON's as they are when it is binary. */
static bool write_piece(Vm *vm, Dos *dos, uint16_t handle, uint8_t entry, const uint8_t *piece,
                        uint32_t size, uint32_t *moved_out, uint16_t *error_out)
{
    if (is_con(dos, entry) && (dos->files[entry].state & DOS_DEVICE_BINARY) != 0 &&
        dos->os->write_binary != NULL) {
        return dos->os->write_binary(dos->os_context, handle == STDERR_HANDLE ? STDERR_HANDLE : 1U,
                                     piece, size, moved_out);
    }

    return dos_handle_write(vm, dos, handle, piece, size, moved_out, error_out);
}

/* How many of a piece's bytes come before a ^Z. */
static uint32_t before_end(const uint8_t *piece, uint32_t size)
{
    uint32_t at = 0;

    while (at < size && piece[at] != CTRL_Z) {
        at++;
    }

    return at;
}

/*
 * 40h: CX bytes at DS:DX, in pieces, wherever the handle goes; none ends a
 * file there. A write to a device starts its input again, and one that is not
 * binary, but NUL, takes the bytes before a ^Z alone (as MS-DOS 4;
 * PROVISIONAL).
 */
static cpu_next_t write_handle(Vm *vm, Dos *dos, GuestRegs *regs, uint16_t handle, uint8_t entry)
{
    uint8_t *state = has_file(dos, entry) ? NULL : &dos->files[entry].state;
    uint32_t count = cpu_offset(vm, regs->ecx);
    uint32_t offset = cpu_offset(vm, regs->edx);
    uint32_t done = 0;
    uint16_t error = 0;
    uint8_t piece[PIECE];

    if (count == 0 && has_file(dos, entry)) {
        DosFile *file = &dos->files[entry];
        uint32_t none = 0;

        if (file->access == DOS_ACCESS_READ) {
            return dos_fail(regs, DOS_ERROR_ACCESS_DENIED);
        }
        if (!dos->os->file_write(dos->os_context, file->file, piece, 0, &none, &error)) {
            return dos_fail(regs, error);
        }
        file->written = true;
        cpu_answer(vm, &regs->eax, 0);
        return dos_succeed(regs);
    }
    if (state != NULL) {
        *state |= DOS_DEVICE_MORE;
    }
    while (done < count) {
        uint32_t size = count - done < PIECE ? count - done : PIECE;
        uint32_t moved = 0;

        if (!cpu_read(vm, regs->ds, offset + done, piece, size) ||
            !write_piece(vm, dos, handle, entry, piece,
                         state != NULL && (*state & (DOS_DEVICE_BINARY | DOS_DEVICE_NUL)) == 0
                             ? before_end(piece, size)
                             : size,
                         &moved, &error)) {
            if (done == 0 && has_file(dos, entry)) {
                return dos_fail(regs, error != 0 ? error : DOS_ERROR_ACCESS_DENIED);
            }
            break;
        }
        done += moved;
        if (moved < size) {
            break;
        }
    }
    cpu_answer(vm, &regs->eax, done);

    return dos_succeed(regs);
}

/*
 * 46h: handle CX made to name what BX names, CX's own file closed first.
 * BX and CX the same leaves both as they are (PROVISIONAL).
 */
static cpu_next_t force_duplicate(Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint16_t source = (uint16_t) (regs->ebx & DOS_OFFSET_MASK);
    uint16_t target = (uint16_t) (regs->ecx & DOS_OFFSET_MASK);
    uint8_t entry = entry_of(vm, dos, source);
    uint16_t segment = 0;
    uint16_t offset = 0;
    uint16_t count = 0;

    if (entry == FREE_HANDLE || !handle_table(vm, dos, &segment, &offset, &count) ||
        target >= count) {
        return dos_fail(regs, DOS_ERROR_INVALID_HANDLE);
    }
    if (target == source) {
        return dos_succeed(regs);
    }
    if (entry_of(vm, dos, target) != FREE_HANDLE) {
        (void) dos_close_handle(vm, dos, target);
    }
    if (!set_handle(vm, dos, target, entry)) {
        return dos_fail(regs, DOS_ERROR_INVALID_HANDLE);
    }
    if (entry >= DOS_FILE_FIRST) {
        dos->files[entry].references++;
    }

    return dos_succeed(regs);
}

/* 3Fh and 40h: CX bytes at DS:DX, through the file in pieces. CON reads nothing (PROVISIONAL). */
static cpu_next_t transfer(Vm *vm, Dos *dos, GuestRegs *regs, bool write)
{
    uint16_t handle = (uint16_t) (regs->ebx & DOS_OFFSET_MASK);
    uint8_t entry = entry_of(vm, dos, handle);
    uint32_t count = cpu_offset(vm, regs->ecx);
    uint32_t offset = cpu_offset(vm, regs->edx);
    uint32_t done = 0;
    uint16_t error = 0;
    uint8_t piece[PIECE];

    if (entry == FREE_HANDLE) {
        return dos_fail(regs, DOS_ERROR_INVALID_HANDLE);
    }
    if (write) {
        return write_handle(vm, dos, regs, handle, entry);
    }

    DosFile *file = &dos->files[entry];

    if (!has_file(dos, entry)) {
        if (file->device == DosDeviceNul) {
            file->state &= (uint8_t) ~DOS_DEVICE_MORE;
        }
        cpu_answer(vm, &regs->eax, 0);
        return dos_succeed(regs);
    }
    if (file->access == DOS_ACCESS_WRITE) {
        return dos_fail(regs, DOS_ERROR_ACCESS_DENIED);
    }
    while (done < count) {
        uint32_t size = count - done < PIECE ? count - done : PIECE;
        uint32_t moved = 0;

        if (!dos->os->file_read(dos->os_context, file->file, piece, size, &moved, &error) ||
            !cpu_write(vm, regs->ds, offset + done, piece, moved)) {
            if (done == 0) {
                return dos_fail(regs, error != 0 ? error : DOS_ERROR_ACCESS_DENIED);
            }
            break;
        }
        done += moved;
        if (moved < size) {
            break;
        }
    }
    cpu_answer(vm, &regs->eax, done);

    return dos_succeed(regs);
}

/* 42h: CX:DX from the start, the position or the end; DX:AX the new position. */
static cpu_next_t seek(Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint8_t entry = entry_of(vm, dos, (uint16_t) (regs->ebx & DOS_OFFSET_MASK));
    uint8_t origin = (uint8_t) (regs->eax & 0xFFU);
    int32_t distance =
        (int32_t) (((regs->ecx & DOS_OFFSET_MASK) << 16) | (regs->edx & DOS_OFFSET_MASK));
    uint32_t position = 0;
    uint16_t error = 0;

    if (entry == FREE_HANDLE) {
        return dos_fail(regs, DOS_ERROR_INVALID_HANDLE);
    }
    if (origin > 2) {
        return dos_fail(regs, DOS_ERROR_INVALID_FUNCTION);
    }
    if (has_file(dos, entry) && !dos->os->file_seek(dos->os_context, dos->files[entry].file,
                                                    distance, origin, &position, &error)) {
        return dos_fail(regs, error);
    }
    dos_set_word(&regs->eax, (uint16_t) (position & DOS_OFFSET_MASK));
    dos_set_word(&regs->edx, (uint16_t) (position >> 16));

    return dos_succeed(regs);
}

/*
 * 68h: what was written to the file is on its disk when the call answers, as
 * a second handle's 3Eh would have put it there. A device has nothing kept.
 */
static cpu_next_t commit(Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint8_t entry = entry_of(vm, dos, (uint16_t) (regs->ebx & DOS_OFFSET_MASK));

    if (entry == FREE_HANDLE) {
        return dos_fail(regs, DOS_ERROR_INVALID_HANDLE);
    }
    if (has_file(dos, entry) && dos->files[entry].written && dos->os->file_commit != NULL) {
        dos->os->file_commit(dos->os_context, dos->files[entry].file);
    }

    return dos_succeed(regs);
}

/* 57h: the file's time in CX and date in DX, read (AL 0) or set (AL 1). */
static cpu_next_t file_time(Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint8_t entry = entry_of(vm, dos, (uint16_t) (regs->ebx & DOS_OFFSET_MASK));
    uint8_t how = (uint8_t) (regs->eax & 0xFFU);
    uint16_t date = (uint16_t) (regs->edx & DOS_OFFSET_MASK);
    uint16_t time = (uint16_t) (regs->ecx & DOS_OFFSET_MASK);
    uint16_t error = 0;

    if (how > 1) {
        return dos_fail(regs, DOS_ERROR_INVALID_FUNCTION);
    }
    if (entry == FREE_HANDLE) {
        return dos_fail(regs, DOS_ERROR_INVALID_HANDLE);
    }
    if (has_file(dos, entry) && !dos->os->file_time(dos->os_context, dos->files[entry].file,
                                                    how == 1, &date, &time, &error)) {
        return dos_fail(regs, error);
    }
    if (how == 0) {
        dos_set_word(&regs->ecx, time);
        dos_set_word(&regs->edx, date);
    }

    return dos_succeed(regs);
}

static bool same_text(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

/*
 * 41h and 43h on DS:DX's path, 4300h's attributes in AX too (D3DOS); 56h renames
 * it to ES:DI's, but not to the name it has, whatever its letters' case (Q138ODD).
 */
static cpu_next_t on_path(Vm *vm, Dos *dos, GuestRegs *regs, uint8_t function)
{
    char path[DOS_PATH_SIZE];
    char to[DOS_PATH_SIZE];
    uint16_t error = DOS_ERROR_FILE_NOT_FOUND;
    uint16_t attributes = (uint16_t) (regs->ecx & DOS_OFFSET_MASK);
    bool directory = true;
    bool ok;

    if (!has_files(dos) || !dos_name_at(vm, regs->ds, regs->edx,
                                        function == 0x41   ? DosNameDeleted
                                        : function == 0x43 ? DosNameMarked
                                                           : DosNameRenamed,
                                        path, &error)) {
        return dos_fail(regs, error);
    }
    /* A device has no entry to delete or to mark (Q138ODD). */
    if ((function == 0x41 || (function == 0x43 && (regs->eax & 0xFFU) == 1)) &&
        dos_device_at(dos, path, &directory) != DosDeviceNone) {
        return dos_fail(regs, DOS_ERROR_ACCESS_DENIED);
    }
    switch (function) {
    case 0x41:
        ok = dos->os->path_delete(dos->os_context, path, &error);
        break;
    case 0x43:
        if ((regs->eax & 0xFFU) > 1) {
            return dos_fail(regs, DOS_ERROR_INVALID_FUNCTION);
        }
        ok = dos->os->path_attributes(dos->os_context, path, (regs->eax & 0xFFU) == 1, &attributes,
                                      &error);
        if (ok && (regs->eax & 0xFFU) == 0) {
            dos_set_word(&regs->eax, attributes);
            dos_set_word(&regs->ecx, attributes);
        }
        break;
    default:
        ok = dos_name_at(vm, regs->es, regs->edi, DosNameRenamed, to, &error);
        if (ok && same_text(path, to)) {
            return dos_fail(regs, DOS_ERROR_ACCESS_DENIED);
        }
        ok = ok && dos->os->path_rename(dos->os_context, path, to, &error);
        break;
    }

    return ok ? dos_succeed(regs) : dos_fail(regs, error);
}

/*
 * 4400h: what a handle is, in DX. A device is its driver's word with its
 * state in the low byte, in AX too; but where the box was given the
 * program's streams, their CON is a plain device, which Windows 95's
 * COMMAND.COM took for no screen, clearing with ESC [2J at CLS (D2's T11;
 * PROVISIONAL, B8: the word itself). A file is its drive, with bit 6 until a
 * write reaches it, and AX is kept (D1LFN: 0042h on a file 5Ah made, 0002h
 * once written, AX=4400h; PROVISIONAL, one sample).
 */
static cpu_next_t device_information(Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint8_t entry = entry_of(vm, dos, (uint16_t) (regs->ebx & DOS_OFFSET_MASK));

    if (entry == FREE_HANDLE) {
        return dos_fail(regs, DOS_ERROR_INVALID_HANDLE);
    }

    const DosFile *file = &dos->files[entry];

    if (has_file(dos, entry)) {
        dos_set_word(&regs->edx,
                     (uint16_t) ((file->written ? 0U : FILE_NOT_WRITTEN) | file->drive));
        return dos_succeed(regs);
    }

    uint32_t information = (device_words[file->device] & 0xFF00U) | file->state;

    if (entry == DOS_FILE_CON && dos->streams_given) {
        information &= ~(DOS_DEVICE_INPUT | DOS_DEVICE_OUTPUT | DOS_DEVICE_FAST);
    }
    dos_set_word(&regs->edx, (uint16_t) information);
    dos_set_word(&regs->eax, (uint16_t) information);

    return dos_succeed(regs);
}

/*
 * 4401h: DL is the state of the device BX names, its own bit always on; a file
 * takes it and nothing changes. DH may have its lowest bit alone. AL is the
 * state before, AH as it was. All as on MS-DOS 4 (PROVISIONAL; a file is not
 * DOS's own on Windows 95, so its AX is left alone).
 */
static cpu_next_t set_device_state(Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint8_t entry = entry_of(vm, dos, (uint16_t) (regs->ebx & DOS_OFFSET_MASK));

    if (entry == FREE_HANDLE) {
        return dos_fail(regs, DOS_ERROR_INVALID_HANDLE);
    }
    if ((regs->edx & STATE_REFUSED) != 0) {
        return dos_fail(regs, DOS_ERROR_INVALID_DATA);
    }
    if (!has_file(dos, entry)) {
        DosFile *file = &dos->files[entry];

        dos_set_word(&regs->eax, (uint16_t) ((regs->eax & 0xFF00U) | file->state));
        file->state = (uint8_t) ((regs->edx & 0xFFU) | DOS_DEVICE_ITSELF);
    }

    return dos_succeed(regs);
}

/*
 * 440Dh 0866h: BL's drive's media ID into DS:DX: a word 0, the volume's
 * serial number, its label ("NO NAME" with none) and its file system's name,
 * each padded with blanks, as DIR and VOL read them (D2's SP5 c121). The
 * name is the volume's as Win32 gives it, not its boot sector's
 * (PROVISIONAL: neither DIR nor VOL shows it). 6900h, DOS 4's older call,
 * which FreeDOS's COMMAND.COM makes, gives the same (PROVISIONAL).
 */
static cpu_next_t media_id(Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint8_t asked = (uint8_t) (regs->ebx & 0xFFU);
    uint8_t drive = asked != 0
                        ? (uint8_t) (asked - 1U)
                        : (dos->os->drive_get != NULL ? dos->os->drive_get(dos->os_context) : 2U);
    DosVolume volume;
    uint16_t error = DOS_ERROR_INVALID_DRIVE;
    uint8_t id[MEDIA_ID_SIZE] = {0};
    const char *label;

    if (dos->os->volume_info == NULL ||
        !dos->os->volume_info(dos->os_context, drive, &volume, &error)) {
        return dos_fail(regs, error);
    }
    id[2] = (uint8_t) (volume.serial & 0xFFU);
    id[3] = (uint8_t) ((volume.serial >> 8) & 0xFFU);
    id[4] = (uint8_t) ((volume.serial >> 16) & 0xFFU);
    id[5] = (uint8_t) (volume.serial >> 24);
    label = volume.label[0] != '\0' ? volume.label : "NO NAME";
    for (uint32_t at = 0; at < 11U; at++) {
        id[6U + at] = ' ';
    }
    for (uint32_t at = 0; at < 11U && label[at] != '\0'; at++) {
        id[6U + at] = (uint8_t) label[at];
    }
    for (uint32_t at = 0; at < 8U; at++) {
        id[17U + at] = ' ';
    }
    for (uint32_t at = 0; at < 8U && volume.file_system[at] != '\0'; at++) {
        id[17U + at] = (uint8_t) volume.file_system[at];
    }
    if (!cpu_write(vm, regs->ds, cpu_offset(vm, regs->edx), id, sizeof(id))) {
        return dos_fail(regs, DOS_ERROR_INVALID_ACCESS);
    }

    return dos_succeed(regs);
}

bool dos_files_call(Vm *vm, Dos *dos, GuestRegs *regs, cpu_next_t *next_out)
{
    uint8_t function = (uint8_t) ((regs->eax >> 8) & 0xFFU);

    switch (function) {
    case 0x3C:
        *next_out = open_file(vm, dos, regs, DosCreate);
        return true;
    case 0x3D:
        *next_out = open_file(vm, dos, regs, DosOpenExisting);
        return true;
    case 0x5B:
        *next_out = open_file(vm, dos, regs, DosCreateNew);
        return true;
    case 0x3E:
        *next_out = close_handle(vm, dos, regs);
        return true;
    case 0x3F:
        *next_out = transfer(vm, dos, regs, false);
        return true;
    case 0x40:
        *next_out = transfer(vm, dos, regs, true);
        return true;
    case 0x42:
        *next_out = seek(vm, dos, regs);
        return true;
    case 0x45:
        *next_out = duplicate(vm, dos, regs);
        return true;
    case 0x46:
        *next_out = force_duplicate(vm, dos, regs);
        return true;
    case 0x57:
        *next_out = file_time(vm, dos, regs);
        return true;
    case 0x68:
        *next_out = commit(vm, dos, regs);
        return true;
    case 0x6C:
        *next_out = open_chosen(vm, dos, regs);
        return true;
    case 0x44:
        if ((regs->eax & 0xFFU) == 0x0DU && (regs->ecx & DOS_OFFSET_MASK) == MEDIA_ID) {
            *next_out = media_id(vm, dos, regs);
            return true;
        }
        if ((regs->eax & 0xFFU) > 1) {
            return false;
        }
        *next_out = (regs->eax & 0xFFU) == 0 ? device_information(vm, dos, regs)
                                             : set_device_state(vm, dos, regs);
        return true;
    /* Reads it; 6901h, which writes it, is not built. */
    case 0x69:
        if ((regs->eax & 0xFFU) != 0) {
            return false;
        }
        *next_out = media_id(vm, dos, regs);
        return true;
    case 0x41:
    case 0x43:
    case 0x56:
        *next_out = on_path(vm, dos, regs, function);
        return true;
    /* Locks, which no other process could meet: granted (PROVISIONAL). */
    case 0x5C:
        *next_out = (regs->eax & 0xFFU) > 1 ? dos_fail(regs, DOS_ERROR_INVALID_FUNCTION)
                                            : dos_succeed(regs);
        return true;
    default:
        return false;
    }
}

void dos_files_start(Dos *dos)
{
    for (uint32_t entry = 0; entry < DOS_FILES; entry++) {
        dos->files[entry].file = 0;
        dos->files[entry].references = entry < DOS_FILE_FIRST ? 1U : 0U;
        dos->files[entry].access = DOS_ACCESS_READ_WRITE;
        dos->files[entry].not_inherited = false;
        dos->files[entry].device = DosDeviceNone;
        dos->files[entry].state = 0;
    }
    dos->files[DOS_FILE_AUX].device = DosDeviceAux;
    dos->files[DOS_FILE_CON].device = DosDeviceCon;
    dos->files[DOS_FILE_PRN].device = DosDevicePrn;
    for (uint32_t entry = 0; entry < DOS_FILE_FIRST; entry++) {
        dos->files[entry].state = first_state(dos->files[entry].device);
    }
}

void dos_files_inherit(Vm *vm, Dos *dos, uint16_t parent, uint8_t handles_out[DOS_HANDLES])
{
    uint16_t segment = 0;
    uint16_t offset = 0;
    uint16_t count = 0;

    for (uint32_t handle = 0; handle < DOS_HANDLES; handle++) {
        handles_out[handle] = FREE_HANDLE;
    }
    if (!table_of(vm, parent, &segment, &offset, &count)) {
        return;
    }
    for (uint16_t handle = 0; handle < count && handle < DOS_HANDLES; handle++) {
        uint8_t entry = FREE_HANDLE;

        if (!cpu_low_read(vm, segment, offset + handle, &entry, 1) || entry >= DOS_FILES ||
            dos->files[entry].references == 0 || dos->files[entry].not_inherited) {
            continue;
        }
        handles_out[handle] = entry;
        if (entry >= DOS_FILE_FIRST) {
            dos->files[entry].references++;
        }
    }
}

void dos_files_close_all(Vm *vm, Dos *dos, uint16_t psp)
{
    uint16_t segment = 0;
    uint16_t offset = 0;
    uint16_t count = 0;
    uint8_t none = FREE_HANDLE;

    if (!table_of(vm, psp, &segment, &offset, &count)) {
        return;
    }
    for (uint16_t handle = 0; handle < count; handle++) {
        uint8_t entry = FREE_HANDLE;

        if (!cpu_low_read(vm, segment, offset + handle, &entry, 1) || entry >= DOS_FILES ||
            dos->files[entry].references == 0) {
            continue;
        }
        (void) cpu_low_write(vm, segment, offset + handle, &none, 1);
        release(dos, entry);
    }
}
