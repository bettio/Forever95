/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SearchPathA and OpenFile: a file found by a bare name where Windows 95
 * looks for one, and the 16-bit way of opening, testing, deleting and
 * naming a file through an OFSTRUCT (Q70FIO sp and of).
 */

#include "kernel32.h"

#include <stddef.h>

#include "file.h"
#include "file_path.h"
#include "libk.h"
#include "process.h"
#include "process_env.h"
#include "thread.h"
#include "volume.h"

#define ERROR_BUFFER_OVERFLOW 111U

#define HFILE_ERROR ((DWORD) 0xFFFFFFFF)

/* OpenFile's styles (OF_*): the access and share bits are _lopen's. */
#define OF_OPEN_MASK 0x73U
#define OF_PARSE 0x0100U
#define OF_DELETE 0x0200U
#define OF_CREATE 0x1000U
#define OF_EXIST 0x4000U
#define OF_REOPEN 0x8000U

#define OFS_MAXPATHNAME 128U

/*
 * The structure OpenFile fills, as Windows lays it out: its own size, whether
 * the file is on a fixed disk, the error, two words Win16 kept the file's
 * date in, and the full path.
 */
typedef struct
{
    uint8_t cBytes;
    uint8_t fFixedDisk;
    uint16_t nErrCode;
    uint16_t Reserved1;
    uint16_t Reserved2;
    char szPathName[OFS_MAXPATHNAME];
} OFSTRUCT;

_Static_assert(sizeof(OFSTRUCT) == 136U, "Q70FIO of: cb=136");
_Static_assert(offsetof(OFSTRUCT, szPathName) == 8U, "the path follows the four words");

static bool has_directory(const char *name)
{
    for (const char *c = name; *c != '\0'; c++) {
        if (*c == '\\' || *c == '/' || *c == ':') {
            return true;
        }
    }

    return false;
}

/*
 * @p name in @p directory, resolved against the current directory, when a
 * served drive has an entry of that name there.
 */
static bool found_in(const char *directory, size_t directory_length, const char *name,
                     char full[FILE_PATH_MAX])
{
    char joined[FILE_PATH_MAX];
    size_t name_length = strlen(name);
    uint32_t attributes = 0;
    int32_t part;

    if (directory_length == 0 || directory_length + 1 + name_length >= sizeof(joined)) {
        return false;
    }
    memcpy(joined, directory, directory_length);
    if (joined[directory_length - 1] != '\\') {
        joined[directory_length++] = '\\';
    }
    memcpy(joined + directory_length, name, name_length + 1);

    return process_path_full(joined, full, &part) == FilePathOk &&
           volume_exists((uint8_t) full[0]) &&
           kernel32_served_attributes(full, &attributes) == ERROR_SUCCESS;
}

/* @p name in each directory of a list separated by ';', the first that has it. */
static bool found_in_list(const char *list, const char *name, char full[FILE_PATH_MAX])
{
    while (*list != '\0') {
        size_t length = 0;

        while (list[length] != '\0' && list[length] != ';') {
            length++;
        }
        if (found_in(list, length, name, full)) {
            return true;
        }
        list += list[length] == ';' ? length + 1 : length;
    }

    return false;
}

/*
 * Q70FIO sp and of search: where a bare name is looked for when no path is
 * given, in Windows 95's order. The program's own directory comes first: with
 * a copy beside the program and one in the current directory, app_or_cwd
 * and search_both found the program's. Then the current directory, the
 * system directory and the Windows directory (system found KERNEL32.DLL in
 * the first, windows NOTEPAD.EXE in the second), and PATH's directories.
 */
bool kernel32_search(const char *program, const char *current, const char *path_list,
                     const char *name, char *full)
{
    size_t program_directory = program != NULL ? strlen(program) : 0;

    while (program_directory > 0 && program[program_directory - 1] != '\\') {
        program_directory--;
    }

    return (program != NULL && found_in(program, program_directory, name, full)) ||
           found_in(current, strlen(current), name, full) ||
           found_in(K32_SYSTEM_DIRECTORY, sizeof(K32_SYSTEM_DIRECTORY) - 1, name, full) ||
           found_in(K32_WINDOWS_DIRECTORY, sizeof(K32_WINDOWS_DIRECTORY) - 1, name, full) ||
           (path_list != NULL && found_in_list(path_list, name, full));
}

static bool searched(const char *name, char full[FILE_PATH_MAX])
{
    char path[FILE_PATH_MAX];
    bool has_path = kernel32_environment_value("PATH", path, sizeof(path));

    return kernel32_search(process_env_module_path(process_env()), process_current_directory(),
                           has_path ? path : NULL, name, full);
}

/* Why a name with a directory in it names nothing that is there; ERROR_SUCCESS where it does. */
static DWORD named_error(file_path_error_t made, const char *full)
{
    uint32_t attributes = 0;
    size_t length = strlen(full);

    if (made == FilePathRemote || file_path_elsewhere(full)) {
        return ERROR_ACCESS_DENIED;
    }

    DWORD error = volume_exists((uint8_t) full[0]) ? kernel32_served_attributes(full, &attributes)
                                                   : ERROR_FILE_NOT_FOUND;

    if (error == ERROR_SUCCESS) {
        return error;
    }

    /* With a '\' at its end it is a directory's. */
    return error == ERROR_PATH_NOT_FOUND || (length > 3 && full[length - 1] == '\\')
               ? ERROR_PATH_NOT_FOUND
               : ERROR_FILE_NOT_FOUND;
}

/*
 * Q70FIO sp: a name with a directory in it is resolved where it says; a bare
 * one is looked for in the path given (given, given_dot; given_none found
 * NOTEPAD.EXE nowhere else), or where searched() looks. The extension is
 * added only to a name without one (ext_ignored), and one not starting with
 * a dot is refused, 87 (ext_nodot). A buffer too small for the path gets the
 * size that would do, with 111, and neither it nor the file part is written
 * (short5, exact). A name not found is 2, or 3 where the directory it has is not
 * there; one that no file can have is 161, and one on another computer 5
 * (Q138ODD).
 */
DWORD WINAPI k32_SearchPathA(const char *lpPath, const char *lpFileName, const char *lpExtension,
                             DWORD nBufferLength, char *lpBuffer, DWORD *lpFilePart)
{
    char name[FILE_PATH_MAX];
    char extension[FILE_PATH_MAX];
    char path[FILE_PATH_MAX];
    char full[FILE_PATH_MAX];
    int32_t part;
    DWORD error = ERROR_SUCCESS;

    if (lpFileName == NULL || process_user_string(name, sizeof(name), lpFileName) != UserAccessOk ||
        (lpPath != NULL && process_user_string(path, sizeof(path), lpPath) != UserAccessOk) ||
        (lpExtension != NULL &&
         process_user_string(extension, sizeof(extension), lpExtension) != UserAccessOk)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    size_t name_length = strlen(name);
    size_t last = name_length;

    while (last > 0 && name[last - 1] != '\\' && name[last - 1] != '/' && name[last - 1] != ':' &&
           name[last - 1] != '.') {
        last--;
    }
    if (lpExtension != NULL && (last == 0 || name[last - 1] != '.')) {
        size_t extension_length = strlen(extension);

        if (extension[0] != '.') {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return 0;
        }
        if (name_length + extension_length >= sizeof(name)) {
            thread_set_last_error(ERROR_FILE_NOT_FOUND);
            return 0;
        }
        memcpy(name + name_length, extension, extension_length + 1);
    }

    file_path_error_t made = process_path_full(name, full, &part);

    if (made == FilePathBad) {
        error = ERROR_BAD_PATHNAME;
    } else if (has_directory(name)) {
        error = made != FilePathTooLong ? named_error(made, full) : ERROR_FILE_NOT_FOUND;
    } else if (lpPath != NULL ? !found_in_list(path, name, full) : !searched(name, full)) {
        error = ERROR_FILE_NOT_FOUND;
    }
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return 0;
    }

    size_t length = strlen(full);

    if (length >= nBufferLength) {
        thread_set_last_error(ERROR_BUFFER_OVERFLOW);
        return (DWORD) length + 1;
    }

    size_t file_part = length;

    while (file_part > 0 && full[file_part - 1] != '\\') {
        file_part--;
    }

    DWORD part_address = (DWORD) (uintptr_t) (lpBuffer + file_part);

    if (!process_copy_out(lpBuffer, full, (uint32_t) length + 1) ||
        (lpFilePart != NULL &&
         !process_copy_out(lpFilePart, &part_address, sizeof(part_address)))) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }

    return (DWORD) length;
}

/* A failed OpenFile writes only nErrCode: Q70FIO's zeroed struct kept cb=0, fixed=0, no path. */
static DWORD open_failed(OFSTRUCT *info, DWORD error)
{
    uint16_t code = (uint16_t) error;

    (void) process_copy_out(&info->nErrCode, &code, sizeof(code));
    thread_set_last_error(error);

    return HFILE_ERROR;
}

/*
 * Q70FIO of: OF_PARSE only names the file, touching no disk and keeping the
 * name's case (parse_lower); OF_EXIST opens it and closes it again; OF_DELETE
 * deletes it; OF_CREATE makes it, or empties the one there, open for reading
 * and writing whatever access the style asks (create, create_rw, as _lcreat
 * does); anything else opens it as _lopen would with the style's access and
 * share bits. OF_REOPEN takes the name from the struct (reopen). A bare name
 * is looked for as SearchPathA looks for one, except to be made or named; one
 * that no file can have is 161, only to be named too (Q138ODD).
 * Success fills the struct, cBytes 136, fFixedDisk 1 on the fixed disks every
 * drive here is, the full path, and the file's write time as FAT stamps it,
 * the date in Reserved1 and the time in Reserved2 (Q75FIO2 ofr), and keeps
 * the last error, which _lcreat and a close would have set. What Windows 95
 * left in nErrCode after some successes (2, 32, 30655 and 28416 among them),
 * and in fFixedDisk and the Reserved words after OF_DELETE (247, or 0 with
 * bytes of the name), is its own state: it is 0 here.
 */
DWORD WINAPI k32_OpenFile(const char *lpFileName, void *lpReOpenBuff, UINT uStyle)
{
    OFSTRUCT *info = (OFSTRUCT *) lpReOpenBuff;
    char name[FILE_PATH_MAX];
    char full[FILE_PATH_MAX];
    DWORD kept = thread_last_error();
    const char *given = (uStyle & OF_REOPEN) != 0 ? info->szPathName : lpFileName;
    int32_t part;

    if (given == NULL || process_user_string(name, sizeof(name), given) != UserAccessOk) {
        return open_failed(info, ERROR_INVALID_PARAMETER);
    }

    DWORD refused = kernel32_path_error(process_path_full(name, full, &part));

    if (refused == ERROR_BAD_PATHNAME) {
        return open_failed(info, refused);
    }
    if (!has_directory(name) && (uStyle & (OF_PARSE | OF_CREATE)) == 0) {
        if (!searched(name, full)) {
            return open_failed(info, ERROR_FILE_NOT_FOUND);
        }
    } else if (refused == ERROR_FILENAME_EXCED_RANGE) {
        return open_failed(info, refused);
    }

    size_t length = strlen(full);

    /* PROVISIONAL: a path the struct cannot hold is refused as a name too long. */
    if (length >= OFS_MAXPATHNAME) {
        return open_failed(info, ERROR_FILENAME_EXCED_RANGE);
    }

    OFSTRUCT filled = {
        .cBytes = (uint8_t) sizeof(OFSTRUCT),
        .fFixedDisk = 1,
    };

    memcpy(filled.szPathName, full, length + 1);
    if ((uStyle & OF_PARSE) != 0) {
        return process_copy_out(info, &filled, sizeof(filled)) ? 0
                                                               : open_failed(info, ERROR_NOACCESS);
    }

    /*
     * The calls below read their name from the program's memory, as a program
     * gives it: the struct's own path is that name. It is taken back if the
     * call fails, since a failure leaves the path as it was.
     */
    const char *path = info->szPathName;
    DWORD result;

    if (!process_copy_out(info->szPathName, full, (uint32_t) length + 1)) {
        return open_failed(info, ERROR_NOACCESS);
    }
    if ((uStyle & OF_DELETE) != 0) {
        result = k32_DeleteFileA(path) ? 1U : HFILE_ERROR;
    } else if ((uStyle & OF_CREATE) != 0) {
        result = k32__lcreat(path, 0);
    } else {
        result = k32__lopen(path, (LONG) (uStyle & OF_OPEN_MASK));
    }
    if (result == HFILE_ERROR) {
        static const char nothing = '\0';

        (void) process_copy_out(info->szPathName, &nothing, sizeof(nothing));
        return open_failed(info, (uStyle & OF_CREATE) != 0
                                     ? thread_last_error()
                                     : kernel32_asked_first(thread_last_error()));
    }

    FileObject *file = (uStyle & OF_DELETE) != 0 ? NULL : kernel32_file_of(result);
    uint32_t results[FS_ARGUMENTS];

    if (file != NULL && kernel32_file_information_of(file, results)) {
        filled.Reserved1 = (uint16_t) (results[4] >> 16);
        filled.Reserved2 = (uint16_t) results[4];
    }
    if ((uStyle & OF_EXIST) != 0) {
        k32_CloseHandle(result);
    }
    if (!process_copy_out(info, &filled, sizeof(filled))) {
        return open_failed(info, ERROR_NOACCESS);
    }
    thread_set_last_error(kept);

    return result;
}
