/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOS's directories, drives, searches and clock (ADR-277), through the system's
 * calls in DosOs. A search lives in the program's DTA, as DOS keeps one:
 * its first 21 bytes hold the drive, the name as a template, the attributes
 * asked, how many names it has given, and which of the host's searches it
 * is, so 4Fh goes on from whatever DTA the program hands back. Pure.
 */

#include "dos.h"

#include <stddef.h>

#include "dos_calls.h"

#define DRIVES 26U

/* The DTA's fields (W1: Q101DOS's 4Eh and 4Fh). */
#define DTA_DRIVE 0x00U
#define DTA_TEMPLATE 0x01U
#define DTA_SEARCH_ATTRIBUTES 0x0CU
#define DTA_ENTRY 0x0DU
#define DTA_SEARCH 0x0FU
#define DTA_ATTRIBUTES 0x15U
#define DTA_TIME 0x16U
#define DTA_DATE 0x18U
#define DTA_SIZE 0x1AU
#define DTA_NAME 0x1EU
#define DTA_BYTES 0x2BU
#define TEMPLATE_SIZE 11U

/* 36h's answer as Windows 95 gives it: no more clusters than FFF6h, up to 64 sectors each. */
#define CLUSTERS_MAX 0xFFF6U
#define SECTORS_PER_CLUSTER_MAX 64U

static bool has(const void *call)
{
    return call != NULL;
}

/* A path's drive, 0 for A:, from its letter or else the current one. */
static uint8_t drive_of(const Dos *dos, const char *path)
{
    char letter = path[0];

    if (letter != '\0' && path[1] == ':') {
        if (letter >= 'a' && letter <= 'z') {
            letter = (char) (letter - 'a' + 'A');
        }
        return (uint8_t) (letter - 'A');
    }

    return has(dos->os->drive_get) ? dos->os->drive_get(dos->os_context) : 2U;
}

/* The pattern's last part as DOS's 11-byte template: blanks padding, '*' as '?'s. */
static void template_of(const char *path, uint8_t *template)
{
    const char *name = path;

    for (const char *at = path; *at != '\0'; at++) {
        if (*at == '\\' || *at == '/' || *at == ':') {
            name = at + 1;
        }
    }
    for (uint32_t at = 0; at < TEMPLATE_SIZE; at++) {
        template[at] = ' ';
    }

    uint32_t at = 0;
    uint32_t limit = 8;

    for (; *name != '\0'; name++) {
        char c = *name;

        if (c == '.') {
            at = 8;
            limit = TEMPLATE_SIZE;
            continue;
        }
        if (c >= 'a' && c <= 'z') {
            c = (char) (c - 'a' + 'A');
        }
        if (c == '*') {
            while (at < limit) {
                template[at++] = '?';
            }
            continue;
        }
        if (at < limit) {
            template[at++] = (uint8_t) c;
        }
    }
}

/* The attribute a find gives a device. */
#define DEVICE_ATTRIBUTE 0x40U

static void put_word(uint8_t *bytes, uint32_t at, uint32_t value)
{
    bytes[at] = (uint8_t) (value & 0xFFU);
    bytes[at + 1U] = (uint8_t) ((value >> 8) & 0xFFU);
}

/* A name found, into the DTA after the search's own fields. */
static bool put_found(Vm *vm, const Dos *dos, uint8_t *dta, const DosFound *found)
{
    dta[DTA_ATTRIBUTES] = found->attributes;
    put_word(dta, DTA_TIME, found->time);
    put_word(dta, DTA_DATE, found->date);
    put_word(dta, DTA_SIZE, found->size & DOS_OFFSET_MASK);
    put_word(dta, DTA_SIZE + 2U, found->size >> 16);
    for (uint32_t at = 0; at < sizeof(found->name); at++) {
        dta[DTA_NAME + at] = (uint8_t) found->name[at];
    }

    return cpu_write(vm, dos->dta_segment, dos->dta_offset, dta, DTA_BYTES);
}

/* A device's name as a find shows it: the path's last part in capitals, no extension. */
static void device_name(const char *path, char *name, uint32_t size)
{
    uint32_t last = 0;
    uint32_t at = 0;

    for (uint32_t i = 0; path[i] != '\0'; i++) {
        if (path[i] == '\\' || path[i] == '/' || path[i] == ':') {
            last = i + 1U;
        }
    }
    while (path[last + at] != '\0' && path[last + at] != '.' && path[last + at] != ':' &&
           at + 1U < size) {
        char c = path[last + at];

        name[at++] = c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
    }
    name[at] = '\0';
}

/* The DTA's search slot, from 1; the host's search is dos->searches[slot - 1]. */
static uint16_t slot_of(const uint8_t *dta)
{
    return (uint16_t) (dta[DTA_SEARCH] | (dta[DTA_SEARCH + 1U] << 8));
}

static void end_search(Dos *dos, uint16_t slot)
{
    if (slot != 0 && slot <= DOS_SEARCHES && dos->searches[slot - 1U] != 0) {
        dos->os->find_close(dos->os_context, dos->searches[slot - 1U]);
        dos->searches[slot - 1U] = 0;
    }
}

/*
 * 4Eh: the first name DS:DX's pattern matches with CX's attributes. Searches
 * DOS programs leave are ended when their slot is needed again, the oldest
 * first (PROVISIONAL).
 */
static cpu_next_t find_first(Vm *vm, Dos *dos, GuestRegs *regs)
{
    char pattern[DOS_PATH_SIZE];
    uint8_t dta[DTA_BYTES];
    DosFound found;
    uint32_t search = 0;
    uint16_t error = DOS_ERROR_NO_MORE_FILES;
    uint8_t attributes = (uint8_t) (regs->ecx & 0xFFU);

    if (!has(dos->os->find_first) ||
        !dos_path_at(vm, regs->ds, regs->edx & DOS_OFFSET_MASK, pattern)) {
        return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
    }

    uint16_t slot = (uint16_t) (dos->next_search % DOS_SEARCHES + 1U);

    dos->next_search++;
    end_search(dos, slot);
    for (uint32_t at = 0; at < DTA_BYTES; at++) {
        dta[at] = 0;
    }
    dta[DTA_DRIVE] = (uint8_t) (0x80U | (drive_of(dos, pattern) + 1U));
    template_of(pattern, &dta[DTA_TEMPLATE]);
    dta[DTA_SEARCH_ATTRIBUTES] = attributes;

    /*
     * A device's name in a directory that is there is found as the device,
     * with nothing after it (D2's T04: IF EXIST DIR\NUL). Its stamp is none
     * (PROVISIONAL).
     */
    bool directory = true;
    dos_device_t device = dos_device_at(dos, pattern, &directory);

    if (!directory) {
        (void) cpu_write(vm, dos->dta_segment, dos->dta_offset, dta, DTA_BYTES);
        return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
    }
    if (device != DosDeviceNone) {
        DosFound named = {0};

        named.attributes = DEVICE_ATTRIBUTE;
        device_name(pattern, named.name, sizeof(named.name));
        if (!put_found(vm, dos, dta, &named)) {
            return dos_fail(regs, DOS_ERROR_NO_MORE_FILES);
        }
        dos_set_word(&regs->eax, 0);
        return dos_succeed(regs);
    }
    if (!dos->os->find_first(dos->os_context, pattern, attributes, &found, &search, &error)) {
        (void) cpu_write(vm, dos->dta_segment, dos->dta_offset, dta, DTA_BYTES);
        return dos_fail(regs, error);
    }
    dos->searches[slot - 1U] = search;
    put_word(dta, DTA_SEARCH, slot);
    if (!put_found(vm, dos, dta, &found)) {
        end_search(dos, slot);
        return dos_fail(regs, DOS_ERROR_NO_MORE_FILES);
    }
    dos_set_word(&regs->eax, 0);

    return dos_succeed(regs);
}

/* 4Fh: the next name of the search in the DTA; 18 when there is none, and the search ends. */
static cpu_next_t find_next(Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint8_t dta[DTA_BYTES];
    DosFound found;
    uint16_t error = DOS_ERROR_NO_MORE_FILES;

    if (!cpu_read(vm, dos->dta_segment, dos->dta_offset, dta, DTA_BYTES)) {
        return dos_fail(regs, DOS_ERROR_NO_MORE_FILES);
    }

    uint16_t slot = slot_of(dta);

    if (slot == 0 || slot > DOS_SEARCHES || dos->searches[slot - 1U] == 0) {
        return dos_fail(regs, DOS_ERROR_NO_MORE_FILES);
    }
    if (!dos->os->find_next(dos->os_context, dos->searches[slot - 1U], &found, &error)) {
        end_search(dos, slot);
        return dos_fail(regs, error);
    }
    put_word(dta, DTA_ENTRY, (uint32_t) (dta[DTA_ENTRY] | (dta[DTA_ENTRY + 1U] << 8)) + 1U);
    (void) put_found(vm, dos, dta, &found);
    dos_set_word(&regs->eax, 0);

    return dos_succeed(regs);
}

/* 47h and 7147h: DL's drive's directory at DS:SI, without the drive or the first backslash. */
static cpu_next_t current_directory(Vm *vm, Dos *dos, GuestRegs *regs, bool long_names)
{
    char path[DOS_PATH_SIZE];
    uint16_t error = DOS_ERROR_INVALID_DRIVE;
    uint32_t length = 0;

    if (!has(dos->os->dir_get) || !dos->os->dir_get(dos->os_context, (uint8_t) (regs->edx & 0xFFU),
                                                    long_names, path, sizeof(path), &error)) {
        return dos_fail(regs, error);
    }
    while (path[length] != '\0') {
        length++;
    }
    if (!cpu_write(vm, regs->ds, regs->esi & DOS_OFFSET_MASK, path, length + 1U)) {
        return dos_fail(regs, DOS_ERROR_INVALID_DRIVE);
    }
    dos_set_word(&regs->eax, 0);

    return dos_succeed(regs);
}

/* 39h, 3Ah and 3Bh on DS:DX's path. */
static cpu_next_t on_directory(Vm *vm, Dos *dos, GuestRegs *regs, uint8_t function)
{
    char path[DOS_PATH_SIZE];
    uint16_t error = DOS_ERROR_PATH_NOT_FOUND;
    bool (*call)(void *, const char *, uint16_t *) = function == 0x39   ? dos->os->dir_make
                                                     : function == 0x3A ? dos->os->dir_remove
                                                                        : dos->os->dir_set;

    if (!has(call) || !dos_path_at(vm, regs->ds, regs->edx & DOS_OFFSET_MASK, path)) {
        return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
    }

    return call(dos->os_context, path, &error) ? dos_succeed(regs) : dos_fail(regs, error);
}

bool dos_drive_exists(Dos *dos, uint8_t drive)
{
    DosSpace space;

    return has(dos->os->drive_space) && dos->os->drive_space(dos->os_context, drive, &space);
}

/* 36h: DL's drive's clusters, sectors and free space; AX FFFFh for no drive. */
static cpu_next_t free_space(Dos *dos, GuestRegs *regs)
{
    uint8_t asked = (uint8_t) (regs->edx & 0xFFU);
    uint8_t drive = asked != 0 ? (uint8_t) (asked - 1U) : drive_of(dos, "");
    DosSpace space;

    if (!has(dos->os->drive_space) || !dos->os->drive_space(dos->os_context, drive, &space)) {
        dos_set_word(&regs->eax, 0xFFFF);
        return CpuGoOn;
    }
    while (space.total_clusters > CLUSTERS_MAX &&
           space.sectors_per_cluster < SECTORS_PER_CLUSTER_MAX) {
        space.sectors_per_cluster *= 2U;
        space.total_clusters /= 2U;
        space.free_clusters /= 2U;
    }
    dos_set_word(&regs->eax, (uint16_t) space.sectors_per_cluster);
    dos_set_word(&regs->ebx, (uint16_t) (space.free_clusters < CLUSTERS_MAX ? space.free_clusters
                                                                            : CLUSTERS_MAX));
    dos_set_word(&regs->ecx, (uint16_t) space.bytes_per_sector);
    dos_set_word(&regs->edx, (uint16_t) (space.total_clusters < CLUSTERS_MAX ? space.total_clusters
                                                                             : CLUSTERS_MAX));

    return CpuGoOn;
}

/* The fields counted on by one, as the four bytes of one number: the next name after a clash. */
static void next_hundredth(uint8_t *fields)
{
    for (uint32_t at = 4; at-- > 0;) {
        fields[at] = (uint8_t) (fields[at] + 1U);
        if (fields[at] != 0) {
            return;
        }
    }
}

/*
 * 5Ah: a new file in DS:DX's directory, its name appended there: 'A' and
 * each hex digit of the time 2Ch would give, CX then DX, the next
 * hundredth on a clash (D1LFN: AIABCCAK at 08:01:34.10; PROVISIONAL, one
 * sample, where Windows 95 read its clock again).
 */
static cpu_next_t temporary_file(Vm *vm, Dos *dos, GuestRegs *regs)
{
    char path[DOS_PATH_SIZE];
    DosTime now = {0};
    uint32_t length = 0;

    if (!has(dos->os->file_open) || !dos_path_at(vm, regs->ds, regs->edx & DOS_OFFSET_MASK, path)) {
        return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
    }
    while (path[length] != '\0') {
        length++;
    }
    if (length + 9U > DOS_PATH_SIZE) {
        return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
    }
    if (has(dos->os->local_time)) {
        dos->os->local_time(dos->os_context, &now);
    }

    /*
     * The time's fields one by one, never packed into a word: clang reads
     * four bytes packed high first as a load and a BSWAP, which the 386
     * lacks (check-i386).
     */
    uint8_t fields[4] = {now.hour, now.minute, now.second, now.hundredths};

    for (uint32_t tries = 0; tries < 16U; tries++, next_hundredth(fields)) {
        GuestRegs attempt = *regs;
        cpu_next_t ignored;

        for (uint32_t at = 0; at < 8U; at++) {
            uint8_t field = fields[at / 2U];

            path[length + at] = (char) ('A' + ((at & 1U) != 0 ? field & 0x0FU : field >> 4));
        }
        path[length + 8U] = '\0';
        if (!cpu_write(vm, regs->ds, (regs->edx + length) & DOS_OFFSET_MASK, &path[length], 9U)) {
            return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
        }
        attempt.eax = (regs->eax & DOS_HIGH_WORDS) | 0x5B00U;
        (void) dos_files_call(vm, dos, &attempt, &ignored);
        if ((attempt.eflags & DOS_CARRY) == 0 || (attempt.eax & DOS_OFFSET_MASK) != 80U) {
            regs->eax = attempt.eax;
            regs->eflags = attempt.eflags;
            return CpuGoOn;
        }
    }

    return dos_fail(regs, 80U);
}

/* 2Ah's date (CX year, DH month, DL day, AL the weekday) and 2Ch's time (CH, CL, DH, DL). */
static cpu_next_t clock(Dos *dos, GuestRegs *regs, bool date)
{
    DosTime now = {0};

    if (has(dos->os->local_time)) {
        dos->os->local_time(dos->os_context, &now);
    }
    if (date) {
        dos_set_word(&regs->ecx, now.year);
        dos_set_word(&regs->edx, (uint16_t) ((now.month << 8) | now.day));
        regs->eax = (regs->eax & ~0xFFU) | now.weekday;
    } else {
        dos_set_word(&regs->ecx, (uint16_t) ((now.hour << 8) | now.minute));
        dos_set_word(&regs->edx, (uint16_t) ((now.second << 8) | now.hundredths));
    }

    return CpuGoOn;
}

bool dos_dirs_call(Vm *vm, Dos *dos, GuestRegs *regs, cpu_next_t *next_out)
{
    uint8_t function = (uint8_t) ((regs->eax >> 8) & 0xFFU);
    uint8_t al = (uint8_t) (regs->eax & 0xFFU);

    switch (function) {
    /* Select a drive: AL the drives there can be (PROVISIONAL: Windows 95's LASTDRIVE, Z:). */
    case 0x0E:
        if (has(dos->os->drive_set)) {
            (void) dos->os->drive_set(dos->os_context, (uint8_t) (regs->edx & 0xFFU));
        }
        regs->eax = (regs->eax & ~0xFFU) | DRIVES;
        *next_out = CpuGoOn;
        return true;
    case 0x19:
        regs->eax = (regs->eax & ~0xFFU) | drive_of(dos, "");
        *next_out = CpuGoOn;
        return true;
    case 0x1A:
        dos->dta_segment = regs->ds;
        dos->dta_offset = (uint16_t) (regs->edx & DOS_OFFSET_MASK);
        *next_out = CpuGoOn;
        return true;
    case 0x2F:
        regs->es = dos->dta_segment;
        dos_set_word(&regs->ebx, dos->dta_offset);
        *next_out = CpuGoOn;
        return true;
    case 0x2A:
    case 0x2C:
        *next_out = clock(dos, regs, function == 0x2A);
        return true;
    case 0x36:
        *next_out = free_space(dos, regs);
        return true;
    case 0x39:
    case 0x3A:
    case 0x3B:
        *next_out = on_directory(vm, dos, regs, function);
        return true;
    case 0x47:
        *next_out = current_directory(vm, dos, regs, false);
        return true;
    case 0x4E:
        *next_out = find_first(vm, dos, regs);
        return true;
    case 0x4F:
        *next_out = find_next(vm, dos, regs);
        return true;
    case 0x5A:
        *next_out = temporary_file(vm, dos, regs);
        return true;
    case 0x71:
        if (al != 0x47) {
            return false;
        }
        *next_out = current_directory(vm, dos, regs, true);
        return true;
    default:
        return false;
    }
}
