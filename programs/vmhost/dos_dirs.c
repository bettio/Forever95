/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DOS's directories, drives, searches and clock (ADR-277), through the system's
 * calls in DosOs. A search lives in the program's DTA, as DOS keeps one, in
 * its first 21 bytes (dos_searches.c), so 4Fh goes on from whatever DTA the
 * program hands back. Pure.
 */

#include "dos.h"

#include <stddef.h>

#include "dos_calls.h"

#define DRIVES 26U
/* 5Eh and 5Fh with their subfunctions, and what CX says of a name. */
#define MACHINE_NAME 0x5E00U
#define PRINTER_SETUP 0x5E02U
#define REDIRECTED_ONE 0x5F02U
#define REDIRECTION_ENDED 0x5F04U
#define NAME_IS_GIVEN 0x0100U
#define ERROR_INVALID_PARAMETER 87U

/* The DTA's fields after the search's record (W1: Q101DOS's 4Eh and 4Fh). */
#define DTA_ATTRIBUTES 0x15U
#define DTA_TIME 0x16U
#define DTA_DATE 0x18U
#define DTA_SIZE 0x1AU
#define DTA_NAME 0x1EU
#define DTA_BYTES 0x2BU

/* 36h's answer as Windows 95 gives it: no more clusters than FFF6h, up to 64 sectors each. */
/*
 * An FCB, after an extended one's header of FFh, five bytes and the
 * attributes: the drive, the name's 11 bytes, then the current block and the
 * rest, where 11h keeps its search for 12h, as MS-DOS does (dos_searches.c).
 * What a search finds goes to the DTA as such a header, the drive and the
 * directory entry.
 */
#define FCB_EXTENDED 0xFFU
#define FCB_HEADER 7U
#define FCB_ATTRIBUTES 6U
#define FCB_FOUND_BYTES (FCB_HEADER + 1U + 32U)
#define ENTRY_ATTRIBUTES 11U
#define ENTRY_TIME 22U
#define ENTRY_DATE 24U
#define ENTRY_SIZE 28U
#define ATTRIBUTE_LABEL 0x08U
#define FCB_NONE 0xFFU
/* 7303h's answer: its size, a version, then the drive's space in eight double words. */
#define EXTENDED_SPACE_SIZE 0x2CU
#define ERROR_BAD_LENGTH 0x18U
#define CLUSTERS_MAX 0xFFF6U
#define SECTORS_PER_CLUSTER_MAX 64U
/* 4409h's attributes: a disk's (D1MPLX's C:), and the bit of a drive that is no device of DOS's. */
#define DISK_ATTRIBUTES 0x0840U
#define REMOTE_ATTRIBUTE 0x1000U

static bool has(const void *call)
{
    return call != NULL;
}

uint8_t dos_drive_of(const Dos *dos, const char *path)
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

static void put_dword(uint8_t *bytes, uint32_t at, uint32_t value)
{
    put_word(bytes, at, value & DOS_OFFSET_MASK);
    put_word(bytes, at + 2U, value >> 16);
}

/* A drive's volume label as a search finds it, a '.' after its first eight characters. */
static bool find_label(const Dos *dos, uint8_t drive, DosFound *found_out)
{
    DosVolume volume;
    uint16_t error;
    uint32_t n = 0;

    if (!has(dos->os->volume_info) ||
        !dos->os->volume_info(dos->os_context, drive, &volume, &error) || volume.label[0] == '\0') {
        return false;
    }
    *found_out = (DosFound) {.attributes = ATTRIBUTE_LABEL};
    for (uint32_t i = 0; volume.label[i] != '\0' && n + 1U < sizeof(found_out->name); i++) {
        if (i == 8U) {
            found_out->name[n++] = '.';
        }
        found_out->name[n++] = volume.label[i];
    }
    found_out->name[n] = '\0';

    return true;
}

/* 4Eh: the first name DS:DX's pattern matches with CX's attributes. */
static cpu_next_t find_first(Vm *vm, Dos *dos, GuestRegs *regs)
{
    char pattern[DOS_PATH_SIZE];
    uint8_t dta[DTA_BYTES];
    DosFound found;
    uint16_t error = DOS_ERROR_NO_MORE_FILES;
    uint8_t attributes = (uint8_t) (regs->ecx & 0xFFU);

    if (!has(dos->os->find_first) || !dos_name_at(vm, regs->ds, regs->edx, pattern)) {
        return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
    }

    uint8_t drive = dos_drive_of(dos, pattern);

    for (uint32_t at = 0; at < DTA_BYTES; at++) {
        dta[at] = 0;
    }
    dta[DOS_SEARCH_DRIVE] = (uint8_t) (0x80U | (drive + 1U));
    dos_template_of(pattern, &dta[DOS_SEARCH_TEMPLATE]);
    dta[DOS_SEARCH_ATTRIBUTES] = attributes;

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
    /*
     * The label's attribute alone finds the volume's label or nothing, as an
     * FCB's does: FreeCOM's DIR (PROVISIONAL).
     */
    if (attributes == ATTRIBUTE_LABEL && dos_drive_exists(dos, drive)) {
        if (!find_label(dos, drive, &found) || !put_found(vm, dos, dta, &found)) {
            (void) cpu_write(vm, dos->dta_segment, dos->dta_offset, dta, DTA_BYTES);
            return dos_fail(regs, DOS_ERROR_NO_MORE_FILES);
        }
        dos_set_word(&regs->eax, 0);
        return dos_succeed(regs);
    }
    if (!dos_search_first(dos, pattern, attributes, dta, &found, &error)) {
        (void) cpu_write(vm, dos->dta_segment, dos->dta_offset, dta, DTA_BYTES);
        /* A drive that is not there, or holds no disk, is a path not found (D3DOS). */
        return dos_fail(regs, dos_drive_exists(dos, drive) ? error : DOS_ERROR_PATH_NOT_FOUND);
    }
    if (!put_found(vm, dos, dta, &found)) {
        return dos_fail(regs, DOS_ERROR_NO_MORE_FILES);
    }
    dos_set_word(&regs->eax, 0);

    return dos_succeed(regs);
}

/*
 * What an FCB search found, into the DTA: an extended FCB's header when the
 * search's FCB was one, the drive, then the directory entry with the name's
 * 11 bytes, the attributes, the time, the date and the size.
 */
static bool put_fcb_found(Vm *vm, const Dos *dos, bool extended, uint8_t drive, const char *name,
                          const DosFound *found)
{
    uint8_t answer[FCB_FOUND_BYTES] = {0};
    uint32_t at = 0;

    if (extended) {
        answer[0] = FCB_EXTENDED;
        answer[FCB_ATTRIBUTES] = found->attributes;
        at = FCB_HEADER;
    }
    answer[at] = (uint8_t) (drive + 1U);
    dos_template_of(name, &answer[at + 1U]);
    answer[at + 1U + ENTRY_ATTRIBUTES] = found->attributes;
    put_word(answer, at + 1U + ENTRY_TIME, found->time);
    put_word(answer, at + 1U + ENTRY_DATE, found->date);
    put_dword(answer, at + 1U + ENTRY_SIZE, found->size);

    return cpu_write(vm, dos->dta_segment, dos->dta_offset, answer, at + 33U);
}

/*
 * 11h and 12h: the first and the next name an FCB's name matches, AL 00h
 * when there is one and FFh when not. An extended FCB's attributes widen the
 * search as 4Eh's do; the volume label's alone (DIR's, D2's SP5 c119) finds
 * the label, or nothing on a volume with none. A name's '.' and '..' are
 * found as DOS keeps them.
 */
static cpu_next_t fcb_find(Vm *vm, Dos *dos, GuestRegs *regs, bool first)
{
    uint32_t at = cpu_offset(vm, regs->edx);
    uint8_t fcb[FCB_HEADER + DOS_SEARCH_BYTES];
    bool extended;
    uint16_t inner;
    uint8_t attributes = 0;
    uint8_t drive;
    char pattern[16];
    uint32_t length = 0;
    DosFound found;
    uint16_t error = DOS_ERROR_NO_MORE_FILES;

    if (!cpu_read(vm, regs->ds, at, fcb, sizeof(fcb))) {
        regs->eax = (regs->eax & ~0xFFU) | FCB_NONE;
        return CpuGoOn;
    }
    extended = fcb[0] == FCB_EXTENDED;
    inner = extended ? FCB_HEADER : 0U;
    if (extended) {
        attributes = fcb[FCB_ATTRIBUTES];
    }
    drive = fcb[inner] != 0 ? (uint8_t) (fcb[inner] - 1U) : dos_drive_of(dos, "");
    regs->eax = (regs->eax & ~0xFFU) | FCB_NONE;
    if (attributes == ATTRIBUTE_LABEL) {
        if (first && find_label(dos, drive, &found) &&
            put_fcb_found(vm, dos, extended, drive, found.name, &found)) {
            regs->eax &= ~0xFFU;
        }
        return CpuGoOn;
    }
    if (!has(dos->os->find_first)) {
        return CpuGoOn;
    }

    if (first) {
        pattern[length++] = (char) ('A' + drive);
        pattern[length++] = ':';
        for (uint32_t i = 0; i < 8U && fcb[inner + 1U + i] != ' '; i++) {
            pattern[length++] = (char) fcb[inner + 1U + i];
        }
        pattern[length++] = '.';
        for (uint32_t i = 0; i < 3U && fcb[inner + 9U + i] != ' '; i++) {
            pattern[length++] = (char) fcb[inner + 9U + i];
        }
        pattern[length] = '\0';
        if (!dos_search_first(dos, pattern, attributes, &fcb[inner], &found, &error)) {
            return CpuGoOn;
        }
    } else if (!dos_search_next(dos, &fcb[inner], &found, &error)) {
        return CpuGoOn;
    }
    (void) cpu_write(vm, regs->ds, cpu_offset(vm, at + inner + DOS_SEARCH_TEMPLATE),
                     &fcb[inner + DOS_SEARCH_TEMPLATE], DOS_SEARCH_BYTES - DOS_SEARCH_TEMPLATE);
    if (put_fcb_found(vm, dos, extended, drive, found.name, &found)) {
        regs->eax &= ~0xFFU;
    }

    return CpuGoOn;
}

/*
 * 7303h: the free space of DS:DX's drive as FAT32's call gives it, into
 * ES:DI's CX bytes: its size, a version, then sectors a cluster, bytes a
 * sector, free and all clusters, free and all sectors, free and all clusters
 * again, none of them fitted to 36h's words (DIR's "bytes free", D2's SP5
 * c271), and none of them capped at 2 GB as 36h's are: the volume's own,
 * where the host can say them (DIR /V's "Allocated" counts its clusters,
 * D2's T12). A buffer under 2Ch bytes is refused (PROVISIONAL: its error).
 */
static cpu_next_t extended_space(Vm *vm, Dos *dos, GuestRegs *regs)
{
    char root[DOS_PATH_SIZE];
    uint8_t answer[EXTENDED_SPACE_SIZE] = {0};
    DosSpace space;

    if ((regs->ecx & DOS_OFFSET_MASK) < EXTENDED_SPACE_SIZE) {
        return dos_fail(regs, ERROR_BAD_LENGTH);
    }
    if (!dos_path_at(vm, regs->ds, regs->edx, root)) {
        return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
    }
    bool (*space_of)(void *, uint8_t, DosSpace *) =
        has(dos->os->exact_space) ? dos->os->exact_space : dos->os->drive_space;

    if (!has(space_of) || !space_of(dos->os_context, dos_drive_of(dos, root), &space)) {
        return dos_fail(regs, DOS_ERROR_INVALID_DRIVE);
    }
    put_word(answer, 0, EXTENDED_SPACE_SIZE);
    put_dword(answer, 4, space.sectors_per_cluster);
    put_dword(answer, 8, space.bytes_per_sector);
    put_dword(answer, 12, space.free_clusters);
    put_dword(answer, 16, space.total_clusters);
    put_dword(answer, 20, space.free_clusters * space.sectors_per_cluster);
    put_dword(answer, 24, space.total_clusters * space.sectors_per_cluster);
    put_dword(answer, 28, space.free_clusters);
    put_dword(answer, 32, space.total_clusters);
    if (!cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), answer, sizeof(answer))) {
        return dos_fail(regs, DOS_ERROR_INVALID_ACCESS);
    }

    return dos_succeed(regs);
}

/* 4Fh: the next name of the search in the DTA; 18 when there is none. */
static cpu_next_t find_next(Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint8_t dta[DTA_BYTES];
    DosFound found;
    uint16_t error = DOS_ERROR_NO_MORE_FILES;

    if (!cpu_read(vm, dos->dta_segment, dos->dta_offset, dta, DTA_BYTES)) {
        return dos_fail(regs, DOS_ERROR_NO_MORE_FILES);
    }
    if (!dos_search_next(dos, dta, &found, &error)) {
        return dos_fail(regs, error);
    }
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
    if (!cpu_write(vm, regs->ds, cpu_offset(vm, regs->esi), path, length + 1U)) {
        return dos_fail(regs, DOS_ERROR_INVALID_DRIVE);
    }
    dos_set_word(&regs->eax, 0);

    return dos_succeed(regs);
}

/* The classic 60h's answer, its NUL included. */
#define TRUENAME_SIZE 128U
/* "X:\\", which no ".." goes past. */
#define TRUENAME_ROOT 3U
#define NAME_SIZE 8U
#define EXTENSION_SIZE 3U

static bool is_separator(char c)
{
    return c == '\\' || c == '/';
}

/*
 * A path's part of @p size characters as a DOS from before long names knows
 * it, after @p length bytes of @p result, which may be the part's own path: in
 * capitals, cut to eight characters and to three after its dot. A '*' stands
 * for the rest of its half, as in a search's template, and nothing counts from a
 * second dot on (both PROVISIONAL). The new length, @p limit at most.
 */
static uint32_t add_name(char *result, uint32_t length, uint32_t limit, const char *part,
                         uint32_t size)
{
    uint32_t room = NAME_SIZE;
    bool dotted = false;

    for (uint32_t i = 0; i < size && length < limit; i++) {
        char c = part[i];

        if (c == '.') {
            if (dotted) {
                break;
            }
            dotted = true;
            room = EXTENSION_SIZE;
            result[length++] = c;
        } else if (room != 0) {
            result[length++] = c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
            room = c == '*' ? 0U : room - 1U;
        }
    }

    return length;
}

/*
 * The calls from before long names (3Ch, 3Dh, 41h, 4Bh, 4Eh and their like)
 * look for a long name's first eight and three characters, and make a file
 * under them: GNU Chess opens "misc/gnuchess.lang" and its disk has
 * GNUCHESS.LAN. Windows 95's 60h was seen to cut so (D2's C3.1); that these
 * cut as it does is PROVISIONAL. Parts that are all dots stay.
 */
bool dos_name_at(Vm *vm, uint16_t segment, uint32_t offset, char *path)
{
    uint32_t from = 0;
    uint32_t to = 0;

    if (!dos_path_at(vm, segment, offset, path)) {
        return false;
    }
    if (path[0] != '\0' && path[1] == ':') {
        from = 2;
        to = 2;
    }
    while (path[from] != '\0') {
        uint32_t size = 0;
        bool dots = true;

        while (path[from + size] != '\0' && !is_separator(path[from + size])) {
            dots = dots && path[from + size] == '.';
            size++;
        }
        if (dots) {
            /* The separator goes with them, or alone when no part is before it. */
            size += path[from + size] != '\0' ? 1U : 0U;
            for (uint32_t i = 0; i < size; i++) {
                path[to++] = path[from + i];
            }
        } else {
            to = add_name(path, to, DOS_PATH_SIZE, &path[from], size);
        }
        from += size;
    }
    path[to] = '\0';

    return true;
}

/*
 * @p text's parts after @p length bytes of @p result: "." left out, ".."
 * taking the last part away, every other part as add_name cuts it. The new
 * length.
 */
static uint32_t add_parts(char *result, uint32_t length, const char *text)
{
    while (*text != '\0') {
        char part[DOS_PATH_SIZE];
        uint32_t size = 0;

        while (*text == '\\' || *text == '/') {
            text++;
        }
        while (*text != '\0' && *text != '\\' && *text != '/' && size + 1U < sizeof(part)) {
            part[size++] = *text++;
        }
        part[size] = '\0';
        if (size == 0 || (size == 1U && part[0] == '.')) {
            continue;
        }
        if (size == 2U && part[0] == '.' && part[1] == '.') {
            while (length > TRUENAME_ROOT && result[length - 1U] != '\\') {
                length--;
            }
            if (length > TRUENAME_ROOT) {
                length--;
            }
            continue;
        }
        if (length > TRUENAME_ROOT && length + 1U < TRUENAME_SIZE) {
            result[length++] = '\\';
        }
        length = add_name(result, length, TRUENAME_SIZE - 1U, part, size);
    }

    return length;
}

/*
 * 60h, the classic call: DS:SI's path as DOS names it, into ES:DI: its drive,
 * the drive's current directory before a path that does not start at its
 * root, then the path's parts as add_parts leaves them. Windows 95's TRUENAME
 * so showed "Long Folder Name" as LONG FOL, not its short name (D2's C3.1);
 * the parts are not looked up.
 */
static cpu_next_t true_name(Vm *vm, Dos *dos, GuestRegs *regs)
{
    char path[DOS_PATH_SIZE];
    char current[DOS_PATH_SIZE];
    char result[TRUENAME_SIZE];
    uint32_t length = TRUENAME_ROOT;
    uint16_t error = DOS_ERROR_INVALID_DRIVE;
    const char *rest;
    uint8_t drive;

    if (!dos_path_at(vm, regs->ds, regs->esi, path)) {
        return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
    }
    drive = dos_drive_of(dos, path);
    rest = path[0] != '\0' && path[1] == ':' ? path + 2 : path;
    result[0] = (char) ('A' + drive);
    result[1] = ':';
    result[2] = '\\';
    if (*rest != '\\' && *rest != '/') {
        if (!has(dos->os->dir_get) || !dos->os->dir_get(dos->os_context, (uint8_t) (drive + 1U),
                                                        false, current, sizeof(current), &error)) {
            return dos_fail(regs, error);
        }
        length = add_parts(result, length, current);
    }
    length = add_parts(result, length, rest);
    result[length] = '\0';
    if (!cpu_write(vm, regs->es, cpu_offset(vm, regs->edi), result, length + 1U)) {
        return dos_fail(regs, DOS_ERROR_INVALID_ACCESS);
    }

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

    if (!has(call) || !dos_name_at(vm, regs->ds, regs->edx, path)) {
        return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
    }

    return call(dos->os_context, path, &error) ? dos_succeed(regs) : dos_fail(regs, error);
}

bool dos_drive_exists(Dos *dos, uint8_t drive)
{
    DosSpace space;

    return has(dos->os->drive_space) && dos->os->drive_space(dos->os_context, drive, &space);
}

/*
 * 4408h, whether BL's drive keeps its disk, and 4409h, its device's
 * attributes. DOS has no device for a drive that another file system serves:
 * it refuses 4408h there, and 4409h's bit 12 says so (PROVISIONAL: MS-DOS's
 * rule; D1MPLX asked Windows 95 about C: and about a drive there is not).
 */
static cpu_next_t kind_of_drive(Dos *dos, GuestRegs *regs, bool attributes)
{
    uint8_t asked = (uint8_t) (regs->ebx & 0xFFU);
    uint8_t drive = asked != 0 ? (uint8_t) (asked - 1U) : dos_drive_of(dos, "");
    dos_drive_t kind = has(dos->os->drive_kind) ? dos->os->drive_kind(dos->os_context, drive)
                                                : DosDriveNone;

    if (kind == DosDriveNone) {
        return dos_fail(regs, DOS_ERROR_INVALID_DRIVE);
    }
    if (kind == DosDriveForeign && !attributes) {
        return dos_fail(regs, DOS_ERROR_INVALID_FUNCTION);
    }
    if (attributes) {
        dos_set_word(&regs->edx, kind == DosDriveForeign ? REMOTE_ATTRIBUTE : DISK_ATTRIBUTES);
    }
    dos_set_word(&regs->eax, kind == DosDriveFixed && !attributes ? 1U : 0U);

    return dos_succeed(regs);
}

/* 36h: DL's drive's clusters, sectors and free space; AX FFFFh for no drive. */
static cpu_next_t free_space(Dos *dos, GuestRegs *regs)
{
    uint8_t asked = (uint8_t) (regs->edx & 0xFFU);
    uint8_t drive = asked != 0 ? (uint8_t) (asked - 1U) : dos_drive_of(dos, "");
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

/* The time of day a hundredth later, midnight after the last: the next name after a clash. */
static void next_hundredth(uint8_t *fields)
{
    static const uint8_t ends[4] = {24, 60, 60, 100};

    for (uint32_t at = 4; at-- > 0;) {
        fields[at] = (uint8_t) (fields[at] + 1U);
        if (fields[at] < ends[at]) {
            return;
        }
        fields[at] = 0;
    }
}

/*
 * 5Ah: a new file in DS:DX's directory, its name appended there: 'A' and
 * each hex digit of the time 2Ch would give, CX then DX, the next
 * hundredth on a clash (D1LFN: AIABCCAK at 08:01:34.10; PROVISIONAL, one
 * sample, where Windows 95 read its clock again). A directory given with no
 * backslash after it gets one first, as "C:\WINDOWS\TEMP" did for the files
 * of COMMAND.COM's pipes (D2's SP2); a drive's letter alone gets none
 * (PROVISIONAL).
 */
static cpu_next_t temporary_file(Vm *vm, Dos *dos, GuestRegs *regs)
{
    char path[DOS_PATH_SIZE];
    DosTime now = {0};
    uint32_t length = 0;
    uint32_t given;

    if (!has(dos->os->file_open) || !dos_path_at(vm, regs->ds, regs->edx, path)) {
        return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
    }
    while (path[length] != '\0') {
        length++;
    }
    if (length + 10U > DOS_PATH_SIZE) {
        return dos_fail(regs, DOS_ERROR_PATH_NOT_FOUND);
    }
    given = length;
    if (length != 0 && !is_separator(path[length - 1U]) && path[length - 1U] != ':') {
        path[length++] = '\\';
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
        if (!cpu_write(vm, regs->ds, cpu_offset(vm, regs->edx + given), &path[given],
                       length - given + 9U)) {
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

/*
 * 2Bh sets the date and 2Dh the time, given as 2Ah and 2Ch answer them, the
 * other staying as it is: AL 0, or FFh for one there is not, and then nothing
 * is set (run.w16_clocks).
 */
static cpu_next_t set_clock(Dos *dos, GuestRegs *regs, bool date)
{
    DosTime now = {0};
    uint8_t ch = (uint8_t) (regs->ecx >> 8);
    uint8_t cl = (uint8_t) regs->ecx;
    uint8_t dh = (uint8_t) (regs->edx >> 8);
    uint8_t dl = (uint8_t) regs->edx;
    bool set = false;

    if (has(dos->os->local_time) && has(dos->os->time_set)) {
        dos->os->local_time(dos->os_context, &now);
        if (date) {
            now.year = (uint16_t) regs->ecx;
            now.month = dh;
            now.day = dl;
        } else {
            now.hour = ch;
            now.minute = cl;
            now.second = dh;
            now.hundredths = dl;
        }
        set = dos->os->time_set(dos->os_context, &now);
    }
    regs->eax = (regs->eax & ~0xFFU) | (set ? 0U : 0xFFU);

    return CpuGoOn;
}

/*
 * 5Eh and 5Fh, a network's: the PC has a name, and no printer and no drive of
 * it is a network's (run.w16_machine; PROVISIONAL for a DOS program, and for
 * the subfunctions not asked about there, which fail as 5F00h does).
 */
static cpu_next_t network(Vm *vm, Dos *dos, GuestRegs *regs)
{
    char name[DOS_MACHINE_NAME];

    switch (regs->eax & DOS_OFFSET_MASK) {
    case MACHINE_NAME:
        if (!has(dos->os->machine_name) || !dos->os->machine_name(dos->os_context, name) ||
            !cpu_write(vm, regs->ds, regs->edx & DOS_OFFSET_MASK, name, sizeof(name))) {
            return dos_fail(regs, DOS_ERROR_INVALID_FUNCTION);
        }
        dos_set_word(&regs->eax, 0);
        dos_set_word(&regs->ecx, NAME_IS_GIVEN);
        return dos_succeed(regs);

    case PRINTER_SETUP:
        return dos_fail(regs, ERROR_INVALID_PARAMETER);

    case REDIRECTED_ONE:
        return dos_fail(regs, DOS_ERROR_NO_MORE_FILES);

    case REDIRECTION_ENDED:
        return dos_fail(regs, DOS_ERROR_INVALID_DRIVE);

    default:
        return dos_fail(regs, DOS_ERROR_INVALID_FUNCTION);
    }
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
        regs->eax = (regs->eax & ~0xFFU) | dos_drive_of(dos, "");
        *next_out = CpuGoOn;
        return true;
    case 0x1A:
        dos->dta_segment = regs->ds;
        dos->dta_offset = cpu_offset(vm, regs->edx);
        *next_out = CpuGoOn;
        return true;
    case 0x2F:
        regs->es = dos->dta_segment;
        cpu_answer(vm, &regs->ebx, dos->dta_offset);
        *next_out = CpuGoOn;
        return true;
    case 0x2B:
    case 0x2D:
        *next_out = set_clock(dos, regs, function == 0x2B);
        return true;
    case 0x2A:
    case 0x2C:
        *next_out = clock(dos, regs, function == 0x2A);
        return true;
    case 0x36:
        *next_out = free_space(dos, regs);
        return true;
    case 0x44:
        if (al != 0x08 && al != 0x09) {
            return false;
        }
        *next_out = kind_of_drive(dos, regs, al == 0x09);
        return true;
    case 0x11:
    case 0x12:
        *next_out = fcb_find(vm, dos, regs, function == 0x11);
        return true;
    case 0x73:
        if (al != 0x03) {
            return false;
        }
        *next_out = extended_space(vm, dos, regs);
        return true;
    case 0x39:
    case 0x3A:
    case 0x3B:
        *next_out = on_directory(vm, dos, regs, function);
        return true;
    case 0x47:
        *next_out = current_directory(vm, dos, regs, false);
        return true;
    case 0x60:
        *next_out = true_name(vm, dos, regs);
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
    case 0x5E:
    case 0x5F:
        *next_out = network(vm, dos, regs);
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
