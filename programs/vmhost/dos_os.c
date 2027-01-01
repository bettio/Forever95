/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "dos_os.h"

#include "dll_stub.h"
#include "dos_calls.h"

#define STDERR_HANDLE 2U
/* The attributes a file can be made with, and those DOS reports (the directory's too). */
#define DOS_MADE_ATTRIBUTES 0x27U
#define DOS_ATTRIBUTES 0x37U
#define SEEK_FAILED 0xFFFFFFFFUL
/* What a search returns only when asked: hidden, system and directory entries. */
#define DOS_SEARCHED_ONLY_AS_ASKED 0x16U
#define DRIVE_LETTERS 26U
#define ROOT_LENGTH 3U

/*
 * DOS keeps a current directory for every drive, and "D:NAME" counts from
 * D:'s. A Win32 process has one, and SetCurrentDirectoryA("D:") goes to D:'s
 * root, on Windows 95 too. So the directory of a drive that is left is kept
 * here until the drive is current again (ADR-277); empty for its root, where
 * every other drive starts (PROVISIONAL: what a DOS box inherits is not
 * measured).
 */
static char left_in[DRIVE_LETTERS][MAX_PATH];

static void copy_path(char to[MAX_PATH], const char *from)
{
    uint32_t at = 0;

    for (; from[at] != '\0' && at + 1U < MAX_PATH; at++) {
        to[at] = from[at];
    }
    to[at] = '\0';
}

/* The drive a path names, 0 for A:; DRIVE_LETTERS when it names none. */
static uint32_t drive_named(const char *path)
{
    char letter = path[0] >= 'a' && path[0] <= 'z' ? (char) (path[0] - 'a' + 'A') : path[0];

    return letter >= 'A' && letter <= 'Z' && path[1] == ':' ? (uint32_t) (letter - 'A')
                                                            : DRIVE_LETTERS;
}

const char *dos_os_whole(const char *path, char whole[DOS_OS_WHOLE_SIZE])
{
    uint32_t drive = drive_named(path);
    uint32_t length = 0;

    if (drive == DRIVE_LETTERS || left_in[drive][0] == '\0' || path[2] == '\\' || path[2] == '/' ||
        drive == dos_os_drive_get(0)) {
        return path;
    }
    for (; left_in[drive][length] != '\0'; length++) {
        whole[length] = left_in[drive][length];
    }
    if (path[2] != '\0') {
        whole[length++] = '\\';
    }
    for (uint32_t at = 2; path[at] != '\0' && length + 1U < DOS_OS_WHOLE_SIZE; at++) {
        whole[length++] = path[at];
    }
    whole[length] = '\0';

    return whole;
}

bool dos_os_write(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                  uint32_t *written_out)
{
    const DosHandles *handles = context;
    DWORD written = 0;
    BOOL ok = WriteFile(handle == STDERR_HANDLE ? handles->error : handles->output, bytes, count,
                        &written, 0);

    *written_out = ok ? (uint32_t) written : 0;

    return ok != FALSE;
}

/* `DLL_STUB: DOS!...`, through the call our DLLs' stubs make (0xF024). */
void dos_os_stub(void *context, const char *name)
{
    unsigned long id = DLL_STUB_CALL;
    const char *argument = name;

    (void) context;
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(argument) : : "edx", "memory");
}

/* Win32's errors past DOS's last, 5Ah, that a DOS call can meet. */
#define DOS_ERROR_LAST 0x5AU
#define DOS_ERROR_NOT_READY 21U
#define WIN32_ERROR_BAD_NETPATH 53U
#define WIN32_ERROR_INVALID_NAME 123U
#define WIN32_ERROR_DIR_NOT_EMPTY 145U
#define WIN32_ERROR_BAD_PATHNAME 161U
#define WIN32_ERROR_ALREADY_EXISTS 183U
#define WIN32_ERROR_FILENAME_EXCED_RANGE 206U

/*
 * DOS's error for a Win32 one. Win32 keeps DOS's numbers up to 5Ah, the last
 * DOS has; past them a DOS program gets the error DOS gives for the case: a
 * name that is empty or cannot be one is not found (2: Windows 95's
 * COMMAND.COM said "File not found" at "echo y <", D2's T10), a directory
 * that is there already or not empty is refused (5), a name too long is a
 * path not found; any other is refused (PROVISIONAL but for T10's), and so is
 * one on another computer, 53 though that number is DOS's too (Q138ODD).
 */
uint16_t dos_os_error(DWORD error)
{
    switch (error) {
    case WIN32_ERROR_INVALID_NAME:
    case WIN32_ERROR_BAD_PATHNAME:
        return DOS_ERROR_FILE_NOT_FOUND;
    case WIN32_ERROR_FILENAME_EXCED_RANGE:
        return DOS_ERROR_PATH_NOT_FOUND;
    case WIN32_ERROR_BAD_NETPATH:
    case WIN32_ERROR_DIR_NOT_EMPTY:
    case WIN32_ERROR_ALREADY_EXISTS:
        return DOS_ERROR_ACCESS_DENIED;
    default:
        return error != 0 && error <= DOS_ERROR_LAST ? (uint16_t) error : DOS_ERROR_ACCESS_DENIED;
    }
}

static uint16_t last_error(void)
{
    return dos_os_error(GetLastError());
}

/* 3Dh's sharing modes: compatibility and deny-none share all, the others what they leave. */
static DWORD sharing_of(uint8_t mode)
{
    switch ((mode >> 4) & 0x07U) {
    case 1:
        return 0;
    case 2:
        return FILE_SHARE_READ;
    case 3:
        return FILE_SHARE_WRITE;
    default:
        return FILE_SHARE_READ | FILE_SHARE_WRITE;
    }
}

/* DOS tells a missing file (2) from a missing directory or drive (3), which Win32 may not. */
static uint16_t open_error(const char *path)
{
    char parent[DOS_PATH_SIZE];
    uint32_t end = 0;
    uint16_t error = last_error();

    if (error != ERROR_FILE_NOT_FOUND) {
        return error;
    }
    for (uint32_t at = 0; path[at] != '\0' && at + 2U < sizeof(parent); at++) {
        parent[at] = path[at];
        if (path[at] == '\\') {
            end = at;
        }
    }
    if (end == 0) {
        return error;
    }
    parent[end] = '\0';
    if (end == 2 && parent[1] == ':') {
        parent[2] = '\\';
        parent[3] = '\0';
    }

    DWORD attributes = GetFileAttributesA(parent);

    return attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0
               ? DOS_ERROR_PATH_NOT_FOUND
               : error;
}

uint32_t dos_os_file_open(void *context, const char *path, uint8_t how, uint8_t mode,
                          uint16_t attributes, uint16_t *error_out)
{
    static const DWORD accesses[3] = {GENERIC_READ, GENERIC_WRITE, GENERIC_READ | GENERIC_WRITE};
    DWORD creation = how == DosCreate      ? CREATE_ALWAYS
                     : how == DosCreateNew ? CREATE_NEW
                                           : OPEN_EXISTING;
    DWORD made = attributes & DOS_MADE_ATTRIBUTES;
    char whole[DOS_OS_WHOLE_SIZE];

    path = dos_os_whole(path, whole);

    HANDLE file =
        CreateFileA(path, accesses[(mode & 0x07U) < 3U ? (mode & 0x07U) : 2U], sharing_of(mode), 0,
                    creation, made != 0 ? made : FILE_ATTRIBUTE_NORMAL, 0);

    (void) context;
    if (file == INVALID_HANDLE_VALUE) {
        *error_out = open_error(path);
        return 0;
    }

    return (uint32_t) file;
}

bool dos_os_file_read(void *context, uint32_t file, uint8_t *bytes, uint32_t count,
                      uint32_t *done_out, uint16_t *error_out)
{
    DWORD done = 0;

    (void) context;
    if (!ReadFile((HANDLE) file, bytes, count, &done, 0)) {
        *error_out = last_error();
        return false;
    }
    *done_out = done;

    return true;
}

bool dos_os_file_write(void *context, uint32_t file, const uint8_t *bytes, uint32_t count,
                       uint32_t *done_out, uint16_t *error_out)
{
    DWORD done = 0;

    (void) context;
    if (count == 0 ? !SetEndOfFile((HANDLE) file)
                   : !WriteFile((HANDLE) file, bytes, count, &done, 0)) {
        *error_out = last_error();
        return false;
    }
    *done_out = done;

    return true;
}

bool dos_os_file_seek(void *context, uint32_t file, int32_t distance, uint8_t origin,
                      uint32_t *position_out, uint16_t *error_out)
{
    DWORD position = SetFilePointer((HANDLE) file, distance, 0, origin);

    (void) context;
    if (position == SEEK_FAILED) {
        *error_out = last_error();
        return false;
    }
    *position_out = position;

    return true;
}

void dos_os_file_close(void *context, uint32_t file)
{
    (void) context;
    CloseHandle((HANDLE) file);
}

/* The last write's time, in local time as DOS keeps it. */
bool dos_os_file_time(void *context, uint32_t file, bool set, uint16_t *date, uint16_t *time,
                      uint16_t *error_out)
{
    FILETIME local;
    FILETIME written;
    WORD dos_date = *date;
    WORD dos_time = *time;
    BOOL ok;

    (void) context;
    if (set) {
        ok = DosDateTimeToFileTime(dos_date, dos_time, &local) &&
             LocalFileTimeToFileTime(&local, &written) &&
             SetFileTime((HANDLE) file, 0, 0, &written);
    } else {
        ok = GetFileTime((HANDLE) file, 0, 0, &written) &&
             FileTimeToLocalFileTime(&written, &local) &&
             FileTimeToDosDateTime(&local, &dos_date, &dos_time);
        *date = dos_date;
        *time = dos_time;
    }
    if (!ok) {
        *error_out = last_error();
    }

    return ok != FALSE;
}

void dos_os_file_commit(void *context, uint32_t file)
{
    (void) context;
    (void) FlushFileBuffers((HANDLE) file);
}

bool dos_os_path_delete(void *context, const char *path, uint16_t *error_out)
{
    char whole[DOS_OS_WHOLE_SIZE];

    (void) context;
    if (!DeleteFileA(dos_os_whole(path, whole))) {
        *error_out = last_error();
        return false;
    }

    return true;
}

bool dos_os_path_rename(void *context, const char *from, const char *to, uint16_t *error_out)
{
    char whole_from[DOS_OS_WHOLE_SIZE];
    char whole_to[DOS_OS_WHOLE_SIZE];

    (void) context;
    if (!MoveFileA(dos_os_whole(from, whole_from), dos_os_whole(to, whole_to))) {
        *error_out = last_error();
        return false;
    }

    return true;
}

bool dos_os_path_attributes(void *context, const char *path, bool set, uint16_t *attributes,
                            uint16_t *error_out)
{
    char whole[DOS_OS_WHOLE_SIZE];
    DWORD found;

    (void) context;
    path = dos_os_whole(path, whole);
    if (set) {
        DWORD wanted = *attributes & DOS_MADE_ATTRIBUTES;

        if (!SetFileAttributesA(path, wanted != 0 ? wanted : FILE_ATTRIBUTE_NORMAL)) {
            *error_out = last_error();
            return false;
        }
        return true;
    }
    found = GetFileAttributesA(path);
    if (found == INVALID_FILE_ATTRIBUTES) {
        *error_out = last_error();
        return false;
    }
    *attributes = (uint16_t) (found & DOS_ATTRIBUTES);

    return true;
}

/* A directory call's error: DOS's directory functions call a missing one a path not found. */
static uint16_t directory_error(void)
{
    uint16_t error = last_error();

    return error == ERROR_FILE_NOT_FOUND ? DOS_ERROR_PATH_NOT_FOUND : error;
}

bool dos_os_dir_make(void *context, const char *path, uint16_t *error_out)
{
    char whole[DOS_OS_WHOLE_SIZE];

    (void) context;
    if (!CreateDirectoryA(dos_os_whole(path, whole), 0)) {
        *error_out = directory_error();
        return false;
    }

    return true;
}

bool dos_os_dir_remove(void *context, const char *path, uint16_t *error_out)
{
    char whole[DOS_OS_WHOLE_SIZE];

    (void) context;
    if (!RemoveDirectoryA(dos_os_whole(path, whole))) {
        *error_out = directory_error();
        return false;
    }

    return true;
}

/*
 * Another drive's directory is moved beside the current one: DOS stays on its
 * drive. A letter alone moves nothing (PROVISIONAL).
 */
bool dos_os_dir_set(void *context, const char *path, uint16_t *error_out)
{
    uint8_t current = dos_os_drive_get(context);
    uint32_t named = drive_named(path);
    bool beside = named != DRIVE_LETTERS && named != current;
    bool done = beside ? dos_os_drive_set(context, (uint8_t) named) &&
                             (path[2] == '\0' || SetCurrentDirectoryA(path))
                       : SetCurrentDirectoryA(path) != FALSE;

    if (!done) {
        uint16_t error = directory_error();

        /* A file, too, is a path not found here (Q138ODD). */
        *error_out = error == DOS_ERROR_NOT_READY ? error : DOS_ERROR_PATH_NOT_FOUND;
    }
    if (beside) {
        (void) dos_os_drive_set(context, current);
    }

    return done;
}

/* @p drive's directory (0 the current drive's, 1 A:), short or long, from the root's backslash on.
 */
bool dos_os_dir_get(void *context, uint8_t drive, bool long_names, char *path_out, uint32_t size,
                    uint16_t *error_out)
{
    char asked[4] = {'A', ':', '.', '\0'};
    char full[MAX_PATH];
    char shorter[MAX_PATH];
    char whole[DOS_OS_WHOLE_SIZE];
    const char *path = full;
    char *part = 0;
    uint32_t at = 0;
    DWORD length;

    (void) context;
    asked[0] = (char) (drive != 0 ? 'A' + drive - 1 : 0);
    length = drive == 0 ? GetCurrentDirectoryA(sizeof(full), full)
                        : GetFullPathNameA(dos_os_whole(asked, whole), sizeof(full), full, &part);
    if (length == 0 || full[1] != ':') {
        *error_out = DOS_ERROR_INVALID_DRIVE;
        return false;
    }
    if (!long_names && GetShortPathNameA(full, shorter, sizeof(shorter)) != 0) {
        path = shorter;
    }
    path += path[2] == '\\' ? 3 : 2;
    while (path[at] != '\0' && at + 1U < size) {
        char c = path[at];

        path_out[at++] = !long_names && c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
    }
    path_out[at] = '\0';

    return true;
}

uint8_t dos_os_drive_get(void *context)
{
    char full[MAX_PATH];
    char letter;

    (void) context;
    if (GetCurrentDirectoryA(sizeof(full), full) == 0 || full[1] != ':') {
        return 2;
    }
    letter = full[0] >= 'a' && full[0] <= 'z' ? (char) (full[0] - 'a' + 'A') : full[0];

    return (uint8_t) (letter - 'A');
}

/* @p drive made current where it was left, or at its root when that directory has gone. */
bool dos_os_drive_set(void *context, uint8_t drive)
{
    char root[ROOT_LENGTH + 1U] = {(char) ('A' + drive), ':', '\\', '\0'};
    char left[MAX_PATH];
    uint8_t current = dos_os_drive_get(context);

    if (drive >= DRIVE_LETTERS) {
        return false;
    }
    if (drive == current) {
        return true;
    }
    if (GetCurrentDirectoryA(sizeof(left), left) == 0 || left[ROOT_LENGTH] == '\0') {
        left[0] = '\0';
    }
    if ((left_in[drive][0] == '\0' || !SetCurrentDirectoryA(left_in[drive])) &&
        !SetCurrentDirectoryA(root)) {
        return false;
    }
    copy_path(left_in[current], left);

    return true;
}

dos_drive_t dos_os_drive_kind(void *context, uint8_t drive)
{
    char root[4] = {(char) ('A' + drive), ':', '\\', '\0'};

    (void) context;
    if (drive >= 26U) {
        return DosDriveNone;
    }
    switch (GetDriveTypeA(root)) {
    case DRIVE_REMOVABLE:
        return DosDriveRemovable;
    case DRIVE_FIXED:
    case DRIVE_RAMDISK:
        return DosDriveFixed;
    case DRIVE_REMOTE:
    case DRIVE_CDROM:
        return DosDriveForeign;
    default:
        return DosDriveNone;
    }
}

bool dos_os_drive_space(void *context, uint8_t drive, DosSpace *space_out)
{
    char root[4] = {(char) ('A' + drive), ':', '\\', '\0'};
    DWORD sectors_per_cluster = 0;
    DWORD bytes_per_sector = 0;
    DWORD free_clusters = 0;
    DWORD total_clusters = 0;

    (void) context;
    if (drive >= 26U || !GetDiskFreeSpaceA(root, &sectors_per_cluster, &bytes_per_sector,
                                           &free_clusters, &total_clusters)) {
        return false;
    }
    space_out->sectors_per_cluster = sectors_per_cluster;
    space_out->bytes_per_sector = bytes_per_sector;
    space_out->free_clusters = free_clusters;
    space_out->total_clusters = total_clusters;

    return true;
}

/*
 * What DOS's searches show of a name: its short form in capitals, and only
 * the hidden, system and directory entries the search asked for, as DOS
 * matches them.
 */
static bool found_of(const WIN32_FIND_DATAA *data, uint8_t attributes, DosFound *found_out)
{
    FILETIME local;
    WORD date = 0;
    WORD time = 0;
    const char *name =
        data->cAlternateFileName[0] != '\0' ? data->cAlternateFileName : data->cFileName;
    uint32_t at = 0;
    uint8_t has = (uint8_t) (data->dwFileAttributes & DOS_ATTRIBUTES);

    if ((has & DOS_SEARCHED_ONLY_AS_ASKED & ~attributes) != 0) {
        return false;
    }
    (void) (FileTimeToLocalFileTime(&data->ftLastWriteTime, &local) &&
            FileTimeToDosDateTime(&local, &date, &time));
    found_out->attributes = has;
    found_out->date = date;
    found_out->time = time;
    found_out->size = data->nFileSizeLow;
    while (name[at] != '\0' && at + 1U < sizeof(found_out->name)) {
        char c = name[at];

        found_out->name[at++] = c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
    }
    while (at < sizeof(found_out->name)) {
        found_out->name[at++] = '\0';
    }

    return true;
}

/* A search keeps the attributes it asked for beside the system's handle. */
typedef struct
{
    HANDLE handle;
    uint8_t attributes;
} DosOsSearch;

/* One more than are lent, for a whole name's search, which ends at once (dos_searches.c). */
#define SEARCHES (DOS_SEARCHES + 1U)

static DosOsSearch searches[SEARCHES];

static bool next_found(DosOsSearch *search, WIN32_FIND_DATAA *data, DosFound *found_out)
{
    while (FindNextFileA(search->handle, data)) {
        if (found_of(data, search->attributes, found_out)) {
            return true;
        }
    }

    return false;
}

bool dos_os_find_first(void *context, const char *pattern, uint8_t attributes, DosFound *found_out,
                       uint32_t *search_out, uint16_t *error_out)
{
    WIN32_FIND_DATAA data;
    char whole[DOS_OS_WHOLE_SIZE];
    uint32_t slot = 0;

    (void) context;
    while (slot < SEARCHES && searches[slot].handle != 0) {
        slot++;
    }
    if (slot == SEARCHES) {
        *error_out = DOS_ERROR_NO_MORE_FILES;
        return false;
    }

    HANDLE handle = FindFirstFileA(dos_os_whole(pattern, whole), &data);

    if (handle == INVALID_HANDLE_VALUE) {
        DWORD error = GetLastError();

        *error_out = error == ERROR_FILE_NOT_FOUND ? DOS_ERROR_NO_MORE_FILES : last_error();
        return false;
    }
    searches[slot].handle = handle;
    searches[slot].attributes = attributes;
    if (!found_of(&data, attributes, found_out) && !next_found(&searches[slot], &data, found_out)) {
        FindClose(handle);
        searches[slot].handle = 0;
        *error_out = DOS_ERROR_NO_MORE_FILES;
        return false;
    }
    *search_out = slot + 1U;

    return true;
}

bool dos_os_find_next(void *context, uint32_t search, DosFound *found_out, uint16_t *error_out)
{
    WIN32_FIND_DATAA data;

    (void) context;
    if (search == 0 || search > SEARCHES || searches[search - 1U].handle == 0 ||
        !next_found(&searches[search - 1U], &data, found_out)) {
        *error_out = DOS_ERROR_NO_MORE_FILES;
        return false;
    }

    return true;
}

void dos_os_find_close(void *context, uint32_t search)
{
    (void) context;
    if (search != 0 && search <= SEARCHES && searches[search - 1U].handle != 0) {
        FindClose(searches[search - 1U].handle);
        searches[search - 1U].handle = 0;
    }
}

void *dos_os_memory(void *context, uint32_t bytes)
{
    (void) context;

    return VirtualAlloc(0, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
}

void dos_os_local_time(void *context, DosTime *time_out)
{
    SYSTEMTIME now;

    (void) context;
    GetLocalTime(&now);
    time_out->year = now.wYear;
    time_out->month = (uint8_t) now.wMonth;
    time_out->day = (uint8_t) now.wDay;
    time_out->weekday = (uint8_t) now.wDayOfWeek;
    time_out->hour = (uint8_t) now.wHour;
    time_out->minute = (uint8_t) now.wMinute;
    time_out->second = (uint8_t) now.wSecond;
    time_out->hundredths = (uint8_t) (now.wMilliseconds / 10U);
}

bool dos_os_time_set(void *context, const DosTime *time)
{
    SYSTEMTIME given = {0};

    (void) context;
    given.wYear = time->year;
    given.wMonth = time->month;
    given.wDay = time->day;
    given.wHour = time->hour;
    given.wMinute = time->minute;
    given.wSecond = time->second;
    given.wMilliseconds = (WORD) (time->hundredths * 10U);

    return SetLocalTime(&given) != 0;
}

bool dos_os_machine_name(void *context, char *name_out)
{
    DWORD size = DOS_MACHINE_NAME;

    (void) context;
    if (!GetComputerNameA(name_out, &size)) {
        return false;
    }
    while (size < DOS_MACHINE_NAME - 1U) {
        name_out[size++] = ' ';
    }
    name_out[size] = '\0';

    return true;
}

const DosOs dos_os = {
    .write = dos_os_write,
    .stub = dos_os_stub,
    .file_open = dos_os_file_open,
    .file_read = dos_os_file_read,
    .file_write = dos_os_file_write,
    .file_seek = dos_os_file_seek,
    .file_close = dos_os_file_close,
    .file_time = dos_os_file_time,
    .file_commit = dos_os_file_commit,
    .path_delete = dos_os_path_delete,
    .path_rename = dos_os_path_rename,
    .path_attributes = dos_os_path_attributes,
    .dir_make = dos_os_dir_make,
    .dir_remove = dos_os_dir_remove,
    .dir_set = dos_os_dir_set,
    .dir_get = dos_os_dir_get,
    .drive_get = dos_os_drive_get,
    .drive_set = dos_os_drive_set,
    .drive_kind = dos_os_drive_kind,
    .drive_space = dos_os_drive_space,
    .find_first = dos_os_find_first,
    .find_next = dos_os_find_next,
    .find_close = dos_os_find_close,
    .memory = dos_os_memory,
    .local_time = dos_os_local_time,
    .time_set = dos_os_time_set,
    .machine_name = dos_os_machine_name,
};
