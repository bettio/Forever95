/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOS's long-name calls as Windows 95's DOS box answers them (D1LFN and
 * EDIT's spy trace, one sample each, PROVISIONAL; ADR-314). Each answers in
 * AX what D1LFN saw: mostly its short call's function in AH with AL zero
 * (7139h 3900h, 7141h 4100h, 7156h 5600h, 7160h 6000h), 713Bh 0000h, 7143h
 * 43h and its BL, or the attributes for BL=0. A handle 716Ch opens is one of
 * the shared file table's, as 3Dh's are; a search's handle counts from 1 a
 * program (Windows 95's came from a count of its own, 02DAh and on).
 */
#include "longnames.h"

#include "dos_calls.h"

/* The longest path the calls take, NUL included: 71A0h's DX (D1LFN). */
#define LONG_PATH_SIZE 260U

/* 71A0h's answer for every drive (D1LFN): case kept, Unicode on disk, these calls. */
#define VOLUME_ANSWER 0x0200U
#define VOLUME_FLAGS 0x4006U
#define VOLUME_NAME_MAX 255U
#define VOLUME_NAME_SIZE 32U

/* 714Eh's find data, laid out as Win32's WIN32_FIND_DATA. */
#define FIND_DATA_SIZE 0x13EU
#define FIND_TIMES 0x04U
#define FIND_SIZE_LOW 0x20U
#define FIND_NAME 0x2CU
#define FIND_NAME_SIZE 260U
#define FIND_SHORT_NAME 0x130U
#define FIND_SHORT_NAME_SIZE 14U

/* The attributes a search shows only when its CL asks for them: hidden, system, directory. */
#define SHOWN_IF_ASKED 0x16U
#define DIRECTORY 0x10U

static bool has(const void *call)
{
    return call != NULL;
}

static void put_dword(uint8_t *bytes, uint32_t at, uint32_t value)
{
    bytes[at] = (uint8_t) value;
    bytes[at + 1U] = (uint8_t) (value >> 8);
    bytes[at + 2U] = (uint8_t) (value >> 16);
    bytes[at + 3U] = (uint8_t) (value >> 24);
}

static void put_text(uint8_t *bytes, uint32_t at, uint32_t size, const char *text)
{
    for (uint32_t i = 0; i + 1U < size && text[i] != '\0'; i++) {
        bytes[at + i] = (uint8_t) text[i];
    }
}

static uint32_t length_of(const char *text)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

/* Whether a search asking @p allowed and @p required shows @p found, as DOS's 4Eh matches. */
static bool shown(const DosLongFound *found, uint8_t allowed, uint8_t required)
{
    uint8_t attributes = (uint8_t) (found->attributes & 0xFFU);

    return (attributes & SHOWN_IF_ASKED & ~allowed) == 0 && (attributes & required) == required;
}

/* 714Eh's and 714Fh's find data at ES:DI, the times as SI asks: 1 DOS's, else FILETIMEs. */
static bool put_found(Vm *vm, const GuestRegs *regs, const DosLongFound *found)
{
    uint8_t data[FIND_DATA_SIZE];
    bool dos_times = (regs->esi & DOS_OFFSET_MASK) == 1U;

    for (uint32_t at = 0; at < sizeof(data); at++) {
        data[at] = 0;
    }
    put_dword(data, 0, found->attributes);
    for (uint32_t which = 0; which < 3U; which++) {
        uint32_t at = FIND_TIMES + 8U * which;

        put_dword(data, at, dos_times ? found->dos_times[which] : found->file_times[which][0]);
        put_dword(data, at + 4U, dos_times ? 0U : found->file_times[which][1]);
    }
    put_dword(data, FIND_SIZE_LOW, found->size);
    put_text(data, FIND_NAME, FIND_NAME_SIZE, found->name);
    put_text(data, FIND_SHORT_NAME, FIND_SHORT_NAME_SIZE, found->short_name);

    return cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), data, sizeof(data));
}

/* The next name search @p slot shows, false at its end with DOS's error. */
static bool next_shown(DosLongNames *names, uint32_t slot, DosLongFound *found, uint16_t *error)
{
    while (names->os->find_next(names->os_context, names->searches[slot], found, error)) {
        if (shown(found, names->allowed[slot], names->required[slot])) {
            return true;
        }
    }

    return false;
}

static uint32_t slot_of(const DosLongNames *names, const GuestRegs *regs)
{
    uint16_t handle = (uint16_t) (regs->ebx & DOS_OFFSET_MASK);

    for (uint32_t slot = 0; slot < DOS_LONG_SEARCHES; slot++) {
        if (names->searches[slot] != 0 && names->handles[slot] == handle) {
            return slot;
        }
    }

    return DOS_LONG_SEARCHES;
}

static void end_search(DosLongNames *names, uint32_t slot)
{
    names->os->find_close(names->os_context, names->searches[slot]);
    names->searches[slot] = 0;
    names->handles[slot] = 0;
}

/* 714Eh: DS:DX's names, CL what they may have, CH what they must; AX the handle, CX 0. */
static void find_first(DosLongNames *names, Vm *vm, Dos *dos, GuestRegs *regs)
{
    char pattern[LONG_PATH_SIZE];
    DosLongFound found;
    uint16_t error = DOS_ERROR_FILE_NOT_FOUND;
    uint32_t search = 0;
    uint32_t slot = 0;

    while (slot < DOS_LONG_SEARCHES && names->searches[slot] != 0) {
        slot++;
    }
    if (slot == DOS_LONG_SEARCHES) {
        (void) dos_fail(regs, DOS_ERROR_TOO_MANY_FILES);
        return;
    }
    if (!dos_long_name_at(vm, regs->ds, regs->edx, DosNameSearched, pattern, sizeof(pattern),
                          &error)) {
        (void) dos_fail(regs, error);
        return;
    }
    error = DOS_ERROR_FILE_NOT_FOUND;
    /*
     * A device's name is found only in a directory that is there (D2's T04:
     * IF EXIST C:\D2\NODIR\NUL is false); the system finds the device itself.
     */
    bool directory = true;

    (void) dos_device_at(dos, pattern, &directory);
    if (!directory) {
        (void) dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
        return;
    }
    if (!names->os->find_first(names->os_context, pattern, &found, &search, &error)) {
        (void) dos_fail(regs, error);
        return;
    }
    names->searches[slot] = search;
    names->allowed[slot] = (uint8_t) (regs->ecx & 0xFFU);
    names->required[slot] = (uint8_t) ((regs->ecx >> 8) & 0xFFU);
    if (!shown(&found, names->allowed[slot], names->required[slot]) &&
        !next_shown(names, slot, &found, &error)) {
        end_search(names, slot);
        (void) dos_fail(regs, DOS_ERROR_FILE_NOT_FOUND);
        return;
    }
    if (!put_found(vm, regs, &found)) {
        end_search(names, slot);
        (void) dos_fail(regs, DOS_ERROR_INVALID_ACCESS);
        return;
    }
    names->next_handle = (uint16_t) (names->next_handle + 1U);
    if (names->next_handle == 0) {
        names->next_handle = 1;
    }
    names->handles[slot] = names->next_handle;
    dos_set_word(&regs->eax, names->next_handle);
    dos_set_word(&regs->ecx, 0);
    (void) dos_succeed(regs);
}

/* 714Fh: BX's search's next name, error 12h at its end; 71A1h: its end, AX kept. */
static void find_more(DosLongNames *names, Vm *vm, GuestRegs *regs, bool close)
{
    uint32_t slot = slot_of(names, regs);
    DosLongFound found;
    uint16_t error = DOS_ERROR_NO_MORE_FILES;

    if (slot == DOS_LONG_SEARCHES) {
        (void) dos_fail(regs, DOS_ERROR_INVALID_HANDLE);
        return;
    }
    if (close) {
        end_search(names, slot);
        (void) dos_succeed(regs);
        return;
    }
    if (!next_shown(names, slot, &found, &error)) {
        (void) dos_fail(regs, error);
        return;
    }
    if (!put_found(vm, regs, &found)) {
        (void) dos_fail(regs, DOS_ERROR_INVALID_ACCESS);
        return;
    }
    dos_set_word(&regs->ecx, 0);
    (void) dos_succeed(regs);
}

/* 71A0h: the file system of DS:DX's root into ES:DI, CX bytes at most. */
static void volume(DosLongNames *names, Vm *vm, GuestRegs *regs)
{
    char root[LONG_PATH_SIZE];
    char name[VOLUME_NAME_SIZE];
    uint16_t error = DOS_ERROR_INVALID_DRIVE;
    uint32_t size = regs->ecx & DOS_OFFSET_MASK;
    uint32_t length;

    if (!dos_text_at(vm, regs->ds, regs->edx, root, sizeof(root)) ||
        !names->os->volume_name(names->os_context, root, name, sizeof(name), &error)) {
        (void) dos_fail(regs, error);
        return;
    }
    length = length_of(name) + 1U;
    if (size != 0 &&
        !cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), name, length < size ? length : size)) {
        (void) dos_fail(regs, DOS_ERROR_INVALID_ACCESS);
        return;
    }
    dos_set_word(&regs->eax, VOLUME_ANSWER);
    dos_set_word(&regs->ebx, VOLUME_FLAGS);
    dos_set_word(&regs->ecx, VOLUME_NAME_MAX);
    dos_set_word(&regs->edx, LONG_PATH_SIZE);
    (void) dos_succeed(regs);
}

/* 7139h, 713Ah and 713Bh on DS:DX's path. */
static void directory(Vm *vm, Dos *dos, GuestRegs *regs, uint8_t function)
{
    char path[LONG_PATH_SIZE];
    uint16_t error = DOS_ERROR_PATH_NOT_FOUND;
    bool (*call)(void *, const char *, uint16_t *) = function == 0x39   ? dos->os->dir_make
                                                     : function == 0x3A ? dos->os->dir_remove
                                                                        : dos->os->dir_set;

    if (!has(call) || !dos_long_name_at(vm, regs->ds, regs->edx,
                                        function == 0x3B ? DosNameEntered : DosNameFolder, path,
                                        sizeof(path), &error)) {
        (void) dos_fail(regs, error);
        return;
    }
    if (!call(dos->os_context, path, &error)) {
        (void) dos_fail(regs, error);
        return;
    }
    dos_set_word(&regs->eax, function == 0x3B ? 0U : (uint16_t) (function << 8));
    (void) dos_succeed(regs);
}

/*
 * 7141h: DS:DX's file deleted; with SI=1 every file its wildcards name
 * that CL lets through and that has CH's attributes.
 */
static void remove_files(DosLongNames *names, Vm *vm, Dos *dos, GuestRegs *regs)
{
    char path[LONG_PATH_SIZE];
    uint16_t error = DOS_ERROR_FILE_NOT_FOUND;
    uint32_t search = 0;
    uint32_t folder = 0;
    uint32_t removed = 0;
    DosLongFound found;
    uint8_t allowed = (uint8_t) (regs->ecx & 0xFFU);
    uint8_t required = (uint8_t) ((regs->ecx >> 8) & 0xFFU);
    bool many = (regs->esi & DOS_OFFSET_MASK) == 1U;

    if (!has(dos->os->path_delete)) {
        (void) dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
        return;
    }
    if (!dos_long_name_at(vm, regs->ds, regs->edx, many ? DosNameSearched : DosNameDeleted, path,
                          sizeof(path), &error)) {
        (void) dos_fail(regs, error);
        return;
    }
    error = DOS_ERROR_FILE_NOT_FOUND;
    if (!many) {
        if (!dos->os->path_delete(dos->os_context, path, &error)) {
            (void) dos_fail(regs, error);
            return;
        }
        dos_set_word(&regs->eax, 0x4100);
        (void) dos_succeed(regs);
        return;
    }
    for (uint32_t at = 0; path[at] != '\0'; at++) {
        if (path[at] == '\\' || path[at] == ':') {
            folder = at + 1U;
        }
    }
    if (!names->os->find_first(names->os_context, path, &found, &search, &error)) {
        (void) dos_fail(regs, error);
        return;
    }
    do {
        uint32_t length = length_of(found.name);

        if ((found.attributes & DIRECTORY) != 0 || !shown(&found, allowed, required) ||
            folder + length >= sizeof(path)) {
            continue;
        }
        for (uint32_t at = 0; at <= length; at++) {
            path[folder + at] = found.name[at];
        }
        if (dos->os->path_delete(dos->os_context, path, &error)) {
            removed++;
        }
    } while (names->os->find_next(names->os_context, search, &found, &error));
    names->os->find_close(names->os_context, search);
    if (removed == 0) {
        (void) dos_fail(regs, DOS_ERROR_FILE_NOT_FOUND);
        return;
    }
    dos_set_word(&regs->eax, 0x4100);
    (void) dos_succeed(regs);
}

/*
 * A name with wildcards is no file's, and the call fails as for one that is
 * not there (PROVISIONAL). The system's own calls look a name up by a search,
 * which takes the first that fits: FreeDOS's COPY asks for a pattern's short
 * name, and took the "." it was given for a folder to copy.
 */
static bool is_pattern(const char *path, GuestRegs *regs)
{
    if (!dos_wildcards(path)) {
        return false;
    }
    (void) dos_fail(regs, DOS_ERROR_FILE_NOT_FOUND);

    return true;
}

/* 7143h's times, BL 3 to 8: which of the three, and whether it is written. */
static bool time_call(DosLongNames *names, const char *path, GuestRegs *regs, uint8_t bl,
                      uint16_t *error)
{
    static const uint8_t which_of[] = {DOS_LONG_WRITTEN, DOS_LONG_ACCESSED, DOS_LONG_CREATED};
    uint8_t which = which_of[(bl - 3U) / 2U];
    bool set = (bl & 1U) != 0;
    DosStamp stamp = {(uint16_t) (regs->edi & DOS_OFFSET_MASK),
                      which == DOS_LONG_ACCESSED ? 0U : (uint16_t) (regs->ecx & DOS_OFFSET_MASK),
                      which == DOS_LONG_CREATED ? (uint16_t) (regs->esi & DOS_OFFSET_MASK) : 0U};

    if (!names->os->path_time(names->os_context, path, which, set, &stamp, error)) {
        return false;
    }
    if (!set) {
        dos_set_word(&regs->edi, stamp.date);
        dos_set_word(&regs->ecx, stamp.time);
        if (which == DOS_LONG_CREATED) {
            dos_set_word(&regs->esi, stamp.hundredths);
        }
    }

    return true;
}

/* 7143h: DS:DX's attributes (BL 0, 1), its space (2) and its three times (3 to 8). */
static bool attributes(DosLongNames *names, Vm *vm, Dos *dos, GuestRegs *regs)
{
    char path[LONG_PATH_SIZE];
    uint8_t bl = (uint8_t) (regs->ebx & 0xFFU);
    uint16_t error = DOS_ERROR_FILE_NOT_FOUND;
    uint16_t value = (uint16_t) (regs->ecx & DOS_OFFSET_MASK);
    uint32_t bytes = 0;
    bool ok;

    if (bl > 8U) {
        return false;
    }
    if (!dos_long_name_at(vm, regs->ds, regs->edx, DosNameMarked, path, sizeof(path), &error)) {
        (void) dos_fail(regs, error);
        return true;
    }
    error = DOS_ERROR_FILE_NOT_FOUND;
    switch (bl) {
    case 0:
    case 1:
        ok = has(dos->os->path_attributes) &&
             dos->os->path_attributes(dos->os_context, path, bl == 1U, &value, &error);
        break;
    case 2:
        ok = names->os->path_allocated(names->os_context, path, &bytes, &error);
        break;
    default:
        ok = time_call(names, path, regs, bl, &error);
        break;
    }
    if (!ok) {
        (void) dos_fail(regs, error);
        return true;
    }
    if (bl == 0) {
        dos_set_word(&regs->ecx, value);
        dos_set_word(&regs->eax, value);
    } else if (bl == 2) {
        dos_set_word(&regs->eax, (uint16_t) bytes);
        dos_set_word(&regs->edx, (uint16_t) (bytes >> 16));
    } else {
        dos_set_word(&regs->eax, (uint16_t) (0x4300U | bl));
    }
    (void) dos_succeed(regs);

    return true;
}

/* 7156h: DS:DX's file renamed ES:DI. */
static void rename_file(Vm *vm, Dos *dos, GuestRegs *regs)
{
    char from[LONG_PATH_SIZE];
    char to[LONG_PATH_SIZE];
    uint16_t error = DOS_ERROR_FILE_NOT_FOUND;

    if (!has(dos->os->path_rename)) {
        (void) dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
        return;
    }
    if (!dos_long_name_at(vm, regs->ds, regs->edx, DosNameRenamed, from, sizeof(from), &error) ||
        !dos_long_name_at(vm, regs->es, regs->edi, DosNameRenamed, to, sizeof(to), &error)) {
        (void) dos_fail(regs, error);
        return;
    }
    error = DOS_ERROR_FILE_NOT_FOUND;
    if (!dos->os->path_rename(dos->os_context, from, to, &error)) {
        (void) dos_fail(regs, error);
        return;
    }
    dos_set_word(&regs->eax, 0x5600);
    (void) dos_succeed(regs);
}

/* 7160h: DS:SI's path in CL's form into ES:DI, LONG_PATH_SIZE bytes at most. */
static bool true_name(DosLongNames *names, Vm *vm, GuestRegs *regs)
{
    char path[LONG_PATH_SIZE];
    char out[LONG_PATH_SIZE];
    uint8_t form = (uint8_t) (regs->ecx & 0xFFU);
    uint16_t error = DOS_ERROR_PATH_NOT_FOUND;

    if (form > (uint8_t) DosNameLong) {
        return false;
    }
    if (!dos_long_name_at(vm, regs->ds, regs->esi, DosNameWhole, path, sizeof(path), &error)) {
        (void) dos_fail(regs, error);
        return true;
    }
    error = DOS_ERROR_PATH_NOT_FOUND;
    if (form != (uint8_t) DosNameFull && is_pattern(path, regs)) {
        return true;
    }
    if (!names->os->path_name(names->os_context, path, (dos_name_form_t) form, out, sizeof(out),
                              &error)) {
        (void) dos_fail(regs, error);
        return true;
    }
    if (!cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), out, length_of(out) + 1U)) {
        (void) dos_fail(regs, DOS_ERROR_INVALID_ACCESS);
        return true;
    }
    dos_set_word(&regs->eax, 0x6000);
    (void) dos_succeed(regs);

    return true;
}

/*
 * 71A6h: at DS:DX, what the system knows of the open file BX names, its
 * times as 714Eh gives them. Nothing is known of a device (PROVISIONAL, its
 * error too).
 */
static void information(DosLongNames *names, Vm *vm, const Dos *dos, GuestRegs *regs)
{
    uint32_t file = dos_handle_host(vm, dos, (uint16_t) (regs->ebx & DOS_OFFSET_MASK));
    uint16_t error = DOS_ERROR_INVALID_HANDLE;
    uint32_t known[DOS_LONG_INFORMATION];
    uint8_t data[4U * DOS_LONG_INFORMATION];

    if (file == DOS_HOST_CON || file == DOS_HOST_NUL || !has(names->os->file_information) ||
        !names->os->file_information(names->os_context, file, known, &error)) {
        (void) dos_fail(regs, error);
        return;
    }
    for (uint32_t at = 0; at < DOS_LONG_INFORMATION; at++) {
        put_dword(data, 4U * at, known[at]);
    }
    if (!cpu_write(vm, regs->ds, cpu_offset(vm, regs->edx), data, sizeof(data))) {
        (void) dos_fail(regs, DOS_ERROR_INVALID_ACCESS);
        return;
    }
    (void) dos_succeed(regs);
}

/* 716Ch: 6C00h with a long name. */
static void open_long(Vm *vm, Dos *dos, GuestRegs *regs)
{
    char path[LONG_PATH_SIZE];
    uint16_t error;

    if (dos_long_name_at(vm, regs->ds, regs->esi, DosNameOpened, path, sizeof(path), &error)) {
        (void) dos_open_extended(vm, dos, regs, path);
    } else {
        (void) dos_fail(regs, error);
    }
}

void long_names_start(DosLongNames *names, const DosLongOs *os, void *os_context)
{
    names->os = os;
    names->os_context = os_context;
    for (uint32_t slot = 0; slot < DOS_LONG_SEARCHES; slot++) {
        names->searches[slot] = 0;
        names->handles[slot] = 0;
    }
    names->next_handle = 0;
}

/*
 * 71A7h: BL=0 the FILETIME at DS:SI as DOS's date in DX, time in CX and
 * hundredths past its even second in BH, as DIR shows what 714Eh found (D2's
 * SP5 c152); BL=1 CX, DX and BH back into a FILETIME at ES:DI.
 */
static void time_convert(DosLongNames *names, Vm *vm, GuestRegs *regs)
{
    uint8_t way = (uint8_t) (regs->ebx & 0xFFU);
    uint32_t file_time[2];
    uint16_t date = 0;
    uint16_t time = 0;
    uint8_t hundredths = 0;
    uint8_t bytes[8];

    if (way == 0) {
        if (names->os->time_to_dos == NULL ||
            !cpu_read(vm, regs->ds, cpu_offset(vm, regs->esi), bytes, sizeof(bytes))) {
            (void) dos_fail(regs, DOS_ERROR_INVALID_ACCESS);
            return;
        }
        file_time[0] = (uint32_t) (bytes[0] | (bytes[1] << 8) | (bytes[2] << 16)) |
                       ((uint32_t) bytes[3] << 24);
        file_time[1] = (uint32_t) (bytes[4] | (bytes[5] << 8) | (bytes[6] << 16)) |
                       ((uint32_t) bytes[7] << 24);
        if (!names->os->time_to_dos(names->os_context, file_time, &date, &time, &hundredths)) {
            (void) dos_fail(regs, DOS_ERROR_INVALID_FUNCTION);
            return;
        }
        dos_set_word(&regs->ecx, time);
        dos_set_word(&regs->edx, date);
        regs->ebx = (regs->ebx & 0xFFFF00FFU) | ((uint32_t) hundredths << 8);
        (void) dos_succeed(regs);
        return;
    }
    if (way != 1 || names->os->time_from_dos == NULL ||
        !names->os->time_from_dos(names->os_context, (uint16_t) (regs->edx & DOS_OFFSET_MASK),
                                  (uint16_t) (regs->ecx & DOS_OFFSET_MASK),
                                  (uint8_t) ((regs->ebx >> 8) & 0xFFU), file_time)) {
        (void) dos_fail(regs, DOS_ERROR_INVALID_FUNCTION);
        return;
    }
    for (uint32_t at = 0; at < 4U; at++) {
        bytes[at] = (uint8_t) ((file_time[0] >> (8U * at)) & 0xFFU);
        bytes[4U + at] = (uint8_t) ((file_time[1] >> (8U * at)) & 0xFFU);
    }
    if (!cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), bytes, sizeof(bytes))) {
        (void) dos_fail(regs, DOS_ERROR_INVALID_ACCESS);
        return;
    }
    (void) dos_succeed(regs);
}

bool long_names_call(DosLongNames *names, Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint8_t function = (uint8_t) (regs->eax & 0xFFU);

    if (((regs->eax >> 8) & 0xFFU) != 0x71U || names->os == NULL) {
        return false;
    }
    switch (function) {
    case 0xA0:
        volume(names, vm, regs);
        return true;
    case 0xA6:
        information(names, vm, dos, regs);
        return true;
    case 0xA7:
        time_convert(names, vm, regs);
        return true;
    case 0x39:
    case 0x3A:
    case 0x3B:
        directory(vm, dos, regs, function);
        return true;
    case 0x41:
        remove_files(names, vm, dos, regs);
        return true;
    case 0x43:
        return attributes(names, vm, dos, regs);
    case 0x4E:
        find_first(names, vm, dos, regs);
        return true;
    case 0x4F:
        find_more(names, vm, regs, false);
        return true;
    case 0xA1:
        find_more(names, vm, regs, true);
        return true;
    case 0x56:
        rename_file(vm, dos, regs);
        return true;
    case 0x60:
        return true_name(names, vm, regs);
    case 0x6C:
        open_long(vm, dos, regs);
        return true;
    default:
        return false;
    }
}

void long_names_end(DosLongNames *names)
{
    for (uint32_t slot = 0; slot < DOS_LONG_SEARCHES; slot++) {
        if (names->searches[slot] != 0) {
            end_search(names, slot);
        }
    }
}
