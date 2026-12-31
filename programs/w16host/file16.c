/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KERNEL's files, directories and profiles (W1: Q101FILE). A 16-bit file
 * handle is a DOS handle of the task's, so KERNEL's calls and INT 21h's
 * share them; OpenFile is KERNEL's own, its search and OFSTRUCT as Windows
 * 95 answered a 16-bit program, not KERNEL32's OpenFile.
 */

#include "w16_handlers.h"

#include <stddef.h>

#include "dos_calls.h"

#define HFILE_ERROR 0xFFFFU
#define PATH_SIZE 128U
#define TEXT_SIZE 256U

/* OpenFile's styles (WINDOWS.H). */
#define OF_ACCESS_SHARE 0x0073U
#define OF_SHARE_MODE 0x0070U
#define OF_PARSE 0x0100U
#define OF_DELETE 0x0200U
#define OF_VERIFY 0x0400U
#define OF_CREATE 0x1000U
#define OF_EXIST 0x4000U
#define OF_REOPEN 0x8000U

/* DOS's error for an open another open's sharing refuses. */
#define DOS_ERROR_SHARING_VIOLATION 32U

/* OpenFile's question for a file in use: ours, in the shape of Windows 95's (W3's x04). */
#define SHARE_TITLE "System Error"
#define SHARE_QUESTION                                                                             \
    "The file cannot be opened:\n"                                                                 \
    "another program is using it.\n"                                                               \
    "Close that program, then click Retry."

/* OFSTRUCT: cBytes, fFixedDisk, nErrCode, reserved[4] (the file's date and time), szPathName. */
#define OFS_FIXED 1U
#define OFS_ERROR 2U
#define OFS_DATE 4U
#define OFS_TIME 6U
#define OFS_PATH 8U
#define OFS_SIZE 136U
#define DRIVE_FIXED 3U

/* A NUL-ended string of the program's, into @p out; false when it cannot be read or is too long. */
static bool string_of(W16Host *host, uint32_t far, char *out, uint32_t size)
{
    uint32_t length = 0;
    const char *text =
        cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length);

    if (text == NULL || length + 1U > size) {
        return false;
    }
    for (uint32_t at = 0; at <= length; at++) {
        out[at] = text[at];
    }

    return true;
}

static uint32_t length_of(const char *text)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static void upper(char *text)
{
    for (; *text != '\0'; text++) {
        if (*text >= 'a' && *text <= 'z') {
            *text = (char) (*text - 'a' + 'A');
        }
    }
}

/* @p a, a backslash unless it ends in one, and @p b, into @p out. */
static bool joined(const char *a, const char *b, char *out, uint32_t size)
{
    uint32_t at = length_of(a);
    uint32_t b_length = length_of(b);

    if (at + 1U + b_length + 1U > size) {
        return false;
    }
    for (uint32_t i = 0; i < at; i++) {
        out[i] = a[i];
    }
    if (at != 0 && out[at - 1U] != '\\') {
        out[at++] = '\\';
    }
    for (uint32_t i = 0; i <= b_length; i++) {
        out[at + i] = b[i];
    }

    return true;
}

static void copy(char *out, const char *text, uint32_t size)
{
    uint32_t at = 0;

    while (text[at] != '\0' && at + 1U < size) {
        out[at] = text[at];
        at++;
    }
    out[at] = '\0';
}

static bool exists(W16Host *host, const char *path)
{
    uint16_t attributes = 0;
    uint16_t error = 0;

    return host->dos.os->path_attributes != NULL &&
           host->dos.os->path_attributes(host->dos.os_context, path, false, &attributes, &error) &&
           (attributes & 0x10U) == 0;
}

/*
 * Where OpenFile finds a name with no directory: the current directory,
 * Windows', the system's, the task's own, then the PATH's (PROVISIONAL: B8
 * measures the order). The first place is the answer when none has it.
 */
void w16_search(W16Host *host, const char *name, char *found, uint32_t size)
{
    char place[PATH_SIZE];
    char candidate[PATH_SIZE];
    const W16Os *os = host->os;

    (void) os->full_path(host->os_context, name, found, size);
    if (exists(host, found)) {
        return;
    }
    if ((os->windows_directory(host->os_context, place, sizeof(place)) != 0 &&
         joined(place, name, candidate, sizeof(candidate)) && exists(host, candidate)) ||
        (os->system_directory(host->os_context, place, sizeof(place)) != 0 &&
         joined(place, name, candidate, sizeof(candidate)) && exists(host, candidate))) {
        copy(found, candidate, size);
        return;
    }
    if (host->path != NULL) {
        uint32_t end = 0;

        for (uint32_t at = 0; host->path[at] != '\0'; at++) {
            if (host->path[at] == '\\') {
                end = at;
            }
        }
        for (uint32_t at = 0; at < end && at + 1U < sizeof(place); at++) {
            place[at] = host->path[at];
            place[at + 1U] = '\0';
        }
        if (end != 0 && joined(place, name, candidate, sizeof(candidate)) &&
            exists(host, candidate)) {
            copy(found, candidate, size);
        }
    }
}

static bool has_directory(const char *name)
{
    for (; *name != '\0'; name++) {
        if (*name == '\\' || *name == '/' || *name == ':') {
            return true;
        }
    }

    return false;
}

/*
 * An open as 3Dh or 3Ch makes it. A sharing violation in compatibility mode,
 * no sharing mode named, is INT 24h's to answer, as Windows 95 answered
 * OF_READWRITE on a running program's EXE (W3: Q103RUNF): the System Error
 * box asks, system-modal, Cancel or Retry; Retry opens again, and Cancel
 * fails the open with 2, the nErrCode W3 read. An open that names a sharing
 * mode fails with the violation and asks nothing, as DOS answers one: an
 * installer's deleter polls the running engine with OF_WRITE and
 * OF_SHARE_EXCLUSIVE until it ends, and Windows 95 showed no box there (W1,
 * Acrobat's install between d07 and d09; the 32 PROVISIONAL: B8). Other
 * calls' opens fail with the violation (PROVISIONAL: B8).
 */
static bool open_asking(W16Host *host, const char *path, uint16_t style, uint16_t *handle_out,
                        uint16_t *error_out)
{
    static const uint16_t codes[3] = {SEB_CANCEL | SEB_DEFBUTTON, SEB_RETRY, 0};

    for (;;) {
        if (dos_open_path(host->vm, &host->dos, path,
                          (style & OF_CREATE) != 0 ? DosCreate : DosOpenExisting,
                          (uint8_t) (style & OF_ACCESS_SHARE), 0, handle_out, error_out)) {
            return true;
        }
        if (*error_out != DOS_ERROR_SHARING_VIOLATION || (style & OF_SHARE_MODE) != 0) {
            return false;
        }
        if (host->os->white_box(host->os_context, SHARE_TITLE, SHARE_QUESTION, codes) != 2) {
            *error_out = DOS_ERROR_FILE_NOT_FOUND;
            return false;
        }
    }
}

/*
 * OF_REOPEN: the file whose path the OFSTRUCT at @p report holds, whatever
 * the name says. Its date is written there anew; with OF_VERIFY it must be the
 * one that is there, and nothing else tells of a refusal (gui.w16_reopen).
 */
static uint16_t open_again(W16Host *host, uint32_t report, uint16_t style)
{
    uint8_t block[OFS_SIZE];
    char path[OFS_SIZE - OFS_PATH + 1U];
    uint16_t handle = HFILE_ERROR;
    uint16_t error = 0;
    uint16_t date = 0;
    uint16_t time = 0;

    if (!cpu_read(host->vm, (uint16_t) (report >> 16), report & DOS_OFFSET_MASK, block,
                  sizeof(block))) {
        return HFILE_ERROR;
    }
    for (uint32_t at = 0; at < sizeof(path) - 1U; at++) {
        path[at] = (char) block[OFS_PATH + at];
    }
    path[sizeof(path) - 1U] = '\0';
    if (open_asking(host, path, style, &handle, &error)) {
        (void) dos_handle_time(host->vm, &host->dos, handle, &date, &time);

        const uint8_t stamp[4] = {(uint8_t) (date & 0xFFU), (uint8_t) (date >> 8),
                                  (uint8_t) (time & 0xFFU), (uint8_t) (time >> 8)};
        bool same = true;

        for (uint32_t at = 0; at < sizeof(stamp); at++) {
            same = same && block[OFS_DATE + at] == stamp[at];
            block[OFS_DATE + at] = (style & OF_VERIFY) != 0 ? block[OFS_DATE + at] : stamp[at];
        }
        if ((style & (OF_EXIST | OF_DELETE)) != 0 || ((style & OF_VERIFY) != 0 && !same)) {
            (void) dos_close_handle(host->vm, &host->dos, handle);
        }
        if (((style & OF_VERIFY) != 0 && !same) ||
            ((style & OF_DELETE) != 0 &&
             !host->dos.os->path_delete(host->dos.os_context, path, &error))) {
            handle = HFILE_ERROR;
        }
    } else {
        handle = HFILE_ERROR;
        block[OFS_ERROR] = (uint8_t) error;
        block[OFS_ERROR + 1U] = (uint8_t) (error >> 8);
    }
    (void) cpu_write(host->vm, (uint16_t) (report >> 16), report & DOS_OFFSET_MASK, block,
                     sizeof(block));

    return handle;
}

/*
 * OpenFile(lpFileName, lpReOpenBuff, wStyle): KERNEL's open, search and
 * report. A file found is opened as 3Dh or 3Ch would open it, one in use
 * asking first in the System Error box; OF_EXIST and
 * OF_DELETE close it again, as KERNEL does, and answer the handle it had;
 * OF_PARSE opens nothing and answers 0. The OFSTRUCT holds 8 plus the full
 * path's bytes, the path in capitals, the disk's kind and the file's date
 * and time, or on failure only DOS's error and the path looked at.
 */
uint16_t w16_open_file(W16Host *host, const char *name, uint32_t report, uint16_t style)
{
    uint8_t block[OFS_SIZE];
    char path[PATH_SIZE];
    uint16_t handle = HFILE_ERROR;
    uint16_t error = 2;
    uint16_t date = 0;
    uint16_t time = 0;

    if ((style & OF_REOPEN) != 0) {
        return open_again(host, report, style);
    }
    for (uint32_t at = 0; at < sizeof(block); at++) {
        block[at] = 0;
    }
    if (has_directory(name) || (style & (OF_CREATE | OF_PARSE)) != 0) {
        if (host->os->full_path(host->os_context, name, path, sizeof(path)) == 0) {
            copy(path, name, sizeof(path));
        }
    } else {
        w16_search(host, name, path, sizeof(path));
    }
    upper(path);
    if ((style & OF_PARSE) != 0) {
        DosTime now = {0};

        if (host->dos.os->local_time != NULL) {
            host->dos.os->local_time(host->dos.os_context, &now);
        }
        date = (uint16_t) (((now.year - 1980U) << 9) | (now.month << 5) | now.day);
        time = (uint16_t) ((now.hour << 11) | (now.minute << 5) | (now.second / 2U));
        handle = 0;
    } else if (open_asking(host, path, style, &handle, &error)) {
        (void) dos_handle_time(host->vm, &host->dos, handle, &date, &time);
        if ((style & (OF_EXIST | OF_DELETE)) != 0) {
            (void) dos_close_handle(host->vm, &host->dos, handle);
        }
        if ((style & OF_DELETE) != 0 &&
            !host->dos.os->path_delete(host->dos.os_context, path, &error)) {
            handle = HFILE_ERROR;
        }
    } else {
        handle = HFILE_ERROR;
    }
    if (handle != HFILE_ERROR) {
        uint32_t length = length_of(path);

        block[0] = (uint8_t) (OFS_PATH + length);
        block[OFS_FIXED] =
            host->os->drive_type(host->os_context, (uint8_t) (path[0] - 'A')) == DRIVE_FIXED;
        block[OFS_DATE] = (uint8_t) (date & 0xFFU);
        block[OFS_DATE + 1U] = (uint8_t) (date >> 8);
        block[OFS_TIME] = (uint8_t) (time & 0xFFU);
        block[OFS_TIME + 1U] = (uint8_t) (time >> 8);
    } else {
        block[OFS_ERROR] = (uint8_t) error;
    }
    for (uint32_t at = 0; path[at] != '\0' && OFS_PATH + at + 1U < sizeof(block); at++) {
        block[OFS_PATH + at] = (uint8_t) path[at];
    }
    (void) cpu_write(host->vm, (uint16_t) (report >> 16), report & DOS_OFFSET_MASK, block,
                     sizeof(block));

    return handle;
}

cpu_next_t k16_OpenFile(W16Host *host, GuestRegs *regs)
{
    uint16_t style = w16_arg16(host, regs, 0);
    char name[PATH_SIZE] = "";
    bool named = string_of(host, w16_arg32(host, regs, 6), name, sizeof(name));

    w16_set_ax(regs, named || (style & OF_REOPEN) != 0
                         ? w16_open_file(host, name, w16_arg32(host, regs, 2), style)
                         : HFILE_ERROR);

    return CpuGoOn;
}

/* A DOS call for KERNEL's own, its registers made here; false when DOS set the carry. */
static bool dos_call(W16Host *host, GuestRegs *regs, uint16_t ax, uint16_t bx, uint32_t cx,
                     uint32_t dx_far, uint16_t *ax_out, uint16_t *dx_out)
{
    GuestRegs call = *regs;
    cpu_next_t next;

    call.eax = ax;
    call.ebx = bx;
    call.ecx = cx & DOS_OFFSET_MASK;
    call.edx = dx_far & DOS_OFFSET_MASK;
    call.ds = (uint16_t) (dx_far >> 16);
    call.eflags &= ~(uint32_t) DOS_CARRY;
    if (!dos_files_call(host->vm, &host->dos, &call, &next) || (call.eflags & DOS_CARRY) != 0) {
        return false;
    }
    *ax_out = (uint16_t) (call.eax & DOS_OFFSET_MASK);
    if (dx_out != NULL) {
        *dx_out = (uint16_t) (call.edx & DOS_OFFSET_MASK);
    }

    return true;
}

uint16_t w16_open_at(W16Host *host, GuestRegs *regs, const char *path, uint32_t offset)
{
    uint16_t handle = HFILE_ERROR;
    uint16_t error = 0;
    uint16_t low = 0;

    if (!dos_open_path(host->vm, &host->dos, path, DosOpenExisting, 0, 0, &handle, &error)) {
        return HFILE_ERROR;
    }
    (void) dos_call(host, regs, 0x4200U, handle, offset >> 16, offset & DOS_OFFSET_MASK, &low,
                    NULL);

    return handle;
}

/* _lopen(lpPathName, iReadWrite) and _lcreat(lpPathName, iAttribute): a handle, or -1. */
cpu_next_t k16__lopen(W16Host *host, GuestRegs *regs)
{
    char path[PATH_SIZE];
    uint16_t handle = HFILE_ERROR;
    uint16_t error = 0;

    if (!string_of(host, w16_arg32(host, regs, 2), path, sizeof(path)) ||
        !dos_open_path(host->vm, &host->dos, path, DosOpenExisting,
                       (uint8_t) (w16_arg16(host, regs, 0) & OF_ACCESS_SHARE), 0, &handle,
                       &error)) {
        handle = HFILE_ERROR;
    }
    w16_set_ax(regs, handle);

    return CpuGoOn;
}

cpu_next_t k16__lcreat(W16Host *host, GuestRegs *regs)
{
    char path[PATH_SIZE];
    uint16_t handle = HFILE_ERROR;
    uint16_t error = 0;

    if (!string_of(host, w16_arg32(host, regs, 2), path, sizeof(path)) ||
        !dos_open_path(host->vm, &host->dos, path, DosCreate, DOS_ACCESS_READ_WRITE,
                       w16_arg16(host, regs, 0), &handle, &error)) {
        handle = HFILE_ERROR;
    }
    w16_set_ax(regs, handle);

    return CpuGoOn;
}

/* _lclose(hFile): 0, or -1 for a handle that names nothing. */
cpu_next_t k16__lclose(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               dos_close_handle(host->vm, &host->dos, w16_arg16(host, regs, 0)) ? 0U : HFILE_ERROR);

    return CpuGoOn;
}

/* _lread and _lwrite (hFile, lpBuffer, wBytes): the bytes moved, or -1. */
static cpu_next_t transfer(W16Host *host, GuestRegs *regs, uint16_t function)
{
    uint16_t done = HFILE_ERROR;

    if (!dos_call(host, regs, function, w16_arg16(host, regs, 6), w16_arg16(host, regs, 0),
                  w16_arg32(host, regs, 2), &done, NULL)) {
        done = HFILE_ERROR;
    }
    w16_set_ax(regs, done);

    return CpuGoOn;
}

cpu_next_t k16__lread(W16Host *host, GuestRegs *regs)
{
    return transfer(host, regs, 0x3F00U);
}

cpu_next_t k16__lwrite(W16Host *host, GuestRegs *regs)
{
    return transfer(host, regs, 0x4000U);
}

/*
 * _hread and _hwrite (hFile, lpBuffer, lBytes): like _lread and _lwrite,
 * past 64 KiB through the block's next tiles, 8 selectors on.
 */
static cpu_next_t huge_transfer(W16Host *host, GuestRegs *regs, uint16_t function)
{
    uint32_t far = w16_arg32(host, regs, 4);
    uint32_t count = w16_arg32(host, regs, 0);
    uint16_t file = w16_arg16(host, regs, 8);
    uint32_t done = 0;

    while (done < count) {
        uint32_t offset = far & DOS_OFFSET_MASK;
        uint32_t room = 0x10000U - offset;
        uint32_t piece = count - done < room ? count - done : room;
        uint16_t moved = 0;

        if (piece > 0x8000U) {
            piece = 0x8000U;
        }
        if (!dos_call(host, regs, function, file, piece, far, &moved, NULL)) {
            if (done == 0) {
                w16_set_dx_ax(regs, 0xFFFFFFFFUL);
                return CpuGoOn;
            }
            break;
        }
        done += moved;
        offset += moved;
        far = offset >= 0x10000U ? ((far & 0xFFFF0000UL) + (8UL << 16)) | (offset & 0xFFFFU)
                                 : (far & 0xFFFF0000UL) | offset;
        if (moved < piece) {
            break;
        }
    }
    w16_set_dx_ax(regs, done);

    return CpuGoOn;
}

cpu_next_t k16__hread(W16Host *host, GuestRegs *regs)
{
    return huge_transfer(host, regs, 0x3F00U);
}

cpu_next_t k16__hwrite(W16Host *host, GuestRegs *regs)
{
    return huge_transfer(host, regs, 0x4000U);
}

/* _llseek(hFile, lOffset, iOrigin): the new position, DX:AX, or -1. */
cpu_next_t k16__llseek(W16Host *host, GuestRegs *regs)
{
    uint32_t offset = w16_arg32(host, regs, 2);
    uint16_t low = 0;
    uint16_t high = 0;
    GuestRegs call = *regs;
    cpu_next_t next;

    call.eax = 0x4200U | (w16_arg16(host, regs, 0) & 0xFFU);
    call.ebx = w16_arg16(host, regs, 6);
    call.ecx = offset >> 16;
    call.edx = offset & DOS_OFFSET_MASK;
    call.eflags &= ~(uint32_t) DOS_CARRY;
    if (!dos_files_call(host->vm, &host->dos, &call, &next) || (call.eflags & DOS_CARRY) != 0) {
        w16_set_dx_ax(regs, 0xFFFFFFFFUL);
        return CpuGoOn;
    }
    low = (uint16_t) (call.eax & DOS_OFFSET_MASK);
    high = (uint16_t) (call.edx & DOS_OFFSET_MASK);
    w16_set_dx_ax(regs, ((uint32_t) high << 16) | low);

    return CpuGoOn;
}

/* GetDriveType(nDrive), 0 for A:: 0 for none, 2 removable, 3 fixed, 4 remote or a CD-ROM (W1). */
cpu_next_t k16_GetDriveType(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, host->os->drive_type(host->os_context, (uint8_t) w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* GetWindowsDirectory and GetSystemDirectory (lpBuffer, cbSysPath): the length, or the size needed.
 */
static cpu_next_t directory(W16Host *host, GuestRegs *regs, bool windows)
{
    char path[PATH_SIZE];
    uint32_t far = w16_arg32(host, regs, 2);
    uint16_t size = w16_arg16(host, regs, 0);
    uint32_t length = windows ? host->os->windows_directory(host->os_context, path, sizeof(path))
                              : host->os->system_directory(host->os_context, path, sizeof(path));

    if (length != 0 && length < size) {
        (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, path,
                         length + 1U);
    } else if (length != 0) {
        length++;
    }
    w16_set_ax(regs, (uint16_t) length);

    return CpuGoOn;
}

cpu_next_t k16_GetWindowsDirectory(W16Host *host, GuestRegs *regs)
{
    return directory(host, regs, true);
}

cpu_next_t k16_GetSystemDirectory(W16Host *host, GuestRegs *regs)
{
    return directory(host, regs, false);
}

/*
 * A profile call's strings: a NULL far pointer stays NULL (a section's keys,
 * or a key's removal), as Win32's own calls take it.
 */
static const char *maybe_string(W16Host *host, uint32_t far, char *out, uint32_t size)
{
    if (far == 0) {
        return NULL;
    }

    return string_of(host, far, out, size) ? out : "";
}

/* The profile string calls, WIN.INI's for file NULL: the bytes copied, the NULs between keys too.
 */
static cpu_next_t profile_string(W16Host *host, GuestRegs *regs, bool private_file)
{
    uint32_t at = private_file ? 4U : 0U;
    char file[PATH_SIZE];
    char section[TEXT_SIZE];
    char key[TEXT_SIZE];
    char fallback[TEXT_SIZE];
    char text[TEXT_SIZE];
    uint16_t size = w16_arg16(host, regs, at);

    for (uint32_t i = 0; i < sizeof(text); i++) {
        text[i] = '\0';
    }
    uint32_t out = w16_arg32(host, regs, at + 2U);
    const char *file_name =
        private_file ? maybe_string(host, w16_arg32(host, regs, 0), file, sizeof(file)) : NULL;
    uint32_t length = host->os->profile_string(
        host->os_context,
        maybe_string(host, w16_arg32(host, regs, at + 14U), section, sizeof(section)),
        maybe_string(host, w16_arg32(host, regs, at + 10U), key, sizeof(key)),
        maybe_string(host, w16_arg32(host, regs, at + 6U), fallback, sizeof(fallback)), text,
        size < sizeof(text) ? size : sizeof(text), file_name);

    if (size != 0) {
        (void) cpu_write(host->vm, (uint16_t) (out >> 16), out & DOS_OFFSET_MASK, text,
                         length + 1U < size ? length + 2U : size);
    }
    w16_set_ax(regs, (uint16_t) length);

    return CpuGoOn;
}

cpu_next_t k16_GetProfileString(W16Host *host, GuestRegs *regs)
{
    return profile_string(host, regs, false);
}

cpu_next_t k16_GetPrivateProfileString(W16Host *host, GuestRegs *regs)
{
    return profile_string(host, regs, true);
}

static cpu_next_t profile_int(W16Host *host, GuestRegs *regs, bool private_file)
{
    uint32_t at = private_file ? 4U : 0U;
    char file[PATH_SIZE];
    char section[TEXT_SIZE];
    char key[TEXT_SIZE];
    const char *file_name =
        private_file ? maybe_string(host, w16_arg32(host, regs, 0), file, sizeof(file)) : NULL;

    w16_set_ax(regs,
               (uint16_t) host->os->profile_int(
                   host->os_context,
                   maybe_string(host, w16_arg32(host, regs, at + 6U), section, sizeof(section)),
                   maybe_string(host, w16_arg32(host, regs, at + 2U), key, sizeof(key)),
                   (int16_t) w16_arg16(host, regs, at), file_name));

    return CpuGoOn;
}

cpu_next_t k16_GetProfileInt(W16Host *host, GuestRegs *regs)
{
    return profile_int(host, regs, false);
}

cpu_next_t k16_GetPrivateProfileInt(W16Host *host, GuestRegs *regs)
{
    return profile_int(host, regs, true);
}

static cpu_next_t profile_write(W16Host *host, GuestRegs *regs, bool private_file)
{
    uint32_t at = private_file ? 4U : 0U;
    char file[PATH_SIZE];
    char section[TEXT_SIZE];
    char key[TEXT_SIZE];
    char value[TEXT_SIZE];
    const char *file_name =
        private_file ? maybe_string(host, w16_arg32(host, regs, 0), file, sizeof(file)) : NULL;

    w16_set_ax(regs,
               host->os->profile_write(
                   host->os_context,
                   maybe_string(host, w16_arg32(host, regs, at + 8U), section, sizeof(section)),
                   maybe_string(host, w16_arg32(host, regs, at + 4U), key, sizeof(key)),
                   maybe_string(host, w16_arg32(host, regs, at), value, sizeof(value)), file_name)
                   ? 1U
                   : 0U);

    return CpuGoOn;
}

cpu_next_t k16_WriteProfileString(W16Host *host, GuestRegs *regs)
{
    return profile_write(host, regs, false);
}

cpu_next_t k16_WritePrivateProfileString(W16Host *host, GuestRegs *regs)
{
    return profile_write(host, regs, true);
}
