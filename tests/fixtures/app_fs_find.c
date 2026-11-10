/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The find program (ADR-179): Q56DIR's names made again, in its order and
 * with its sizes, in a fresh directory of C:, then listed: "*" must list them
 * as Q56DIR's trace did on Windows 95, each name with its alias, attributes
 * and size, "." and ".." first; and its other patterns find what they found,
 * end and close as they did. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long dwLowDateTime;
    unsigned long dwHighDateTime;
} FILETIME;

typedef struct
{
    unsigned long dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    unsigned long nFileSizeHigh;
    unsigned long nFileSizeLow;
    unsigned long dwReserved0;
    unsigned long dwReserved1;
    char cFileName[260];
    char cAlternateFileName[14];
} WIN32_FIND_DATAA;

__declspec(dllimport) void *__stdcall FindFirstFileA(const char *lpFileName,
                                                    WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) int __stdcall FindNextFileA(void *hFindFile,
                                                  WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) int __stdcall FindClose(void *hFindFile);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode,
                                                 void *lpSecurityAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL

#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_PATH_NOT_FOUND 3UL
#define ERROR_INVALID_HANDLE 6UL
#define ERROR_NO_MORE_FILES 18UL
#define ERROR_BAD_PATHNAME 161UL

/* A last error no call here sets, to see it kept. */
#define KEPT 0x1234UL

#define WORK "C:\\W95T\\FIND"

typedef struct
{
    const char *name;
    const char *alias;
    unsigned long attributes;
    unsigned long size;
} Listed;

/* Q56DIR's "star" listing, lines 22 to 42 of its trace, in its order. */
static const Listed listed[] = {
    {".", "", 0x10, 0},
    {"..", "", 0x10, 0},
    {"short.txt", "SHORT.TXT", 0x20, 1},
    {"UPPER.TXT", "", 0x20, 2},
    {"Long File Name.text", "LONGFI~1.TEX", 0x20, 3},
    {"longname1.txt", "LONGNA~1.TXT", 0x20, 4},
    {"longname2.txt", "LONGNA~2.TXT", 0x20, 5},
    {"longname3.txt", "LONGNA~3.TXT", 0x20, 6},
    {"longname4.txt", "LONGNA~4.TXT", 0x20, 7},
    {"longname5.txt", "LONGNA~5.TXT", 0x20, 8},
    {"longname6.txt", "LONGNA~6.TXT", 0x20, 9},
    {"longname7.txt", "LONGNA~7.TXT", 0x20, 10},
    {"MiXeD.Txt", "MIXED.TXT", 0x20, 11},
    {"a b.c d.txt", "ABCD~1.TXT", 0x20, 12},
    {".start", "START~1", 0x20, 13},
    {"trail", "TRAIL", 0x20, 14},
    {"a+b.txt", "A_B~1.TXT", 0x20, 15},
    {"page.html", "PAGE~1.HTM", 0x20, 16},
    {"noext", "NOEXT", 0x20, 17},
    {"sub", "SUB", 0x10, 0},
    {"Sub Directory", "SUBDIR~1", 0x10, 0},
};

#define LISTED (sizeof(listed) / sizeof(listed[0]))

/* What Q56DIR.C made, as it named it ("trail." loses its dot on the way). */
static const char *const made[] = {
    "short.txt", "UPPER.TXT", "Long File Name.text", "longname1.txt", "longname2.txt",
    "longname3.txt", "longname4.txt", "longname5.txt", "longname6.txt", "longname7.txt",
    "MiXeD.Txt", "a b.c d.txt", ".start", "trail.", "a+b.txt", "page.html", "noext",
};

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static char path[300];

/* WORK, '\', and a name, into path. */
static const char *at(const char *name)
{
    unsigned long length = app_strlen(WORK);
    unsigned long i;

    for (i = 0; i < length; i++) {
        path[i] = WORK[i];
    }
    path[length++] = '\\';
    for (i = 0; name[i] != '\0' && length + 1 < sizeof(path); i++) {
        path[length++] = name[i];
    }
    path[length] = '\0';
    return path;
}

static int text_is(const char *text, const char *wanted)
{
    unsigned long length = app_strlen(wanted);

    return app_strlen(text) == length && app_bytes_equal(text, wanted, length);
}

static int make_all(void)
{
    char data[32];
    unsigned long i;
    int right;

    for (i = 0; i < sizeof(data); i++) {
        data[i] = (char) ('0' + i % 10);
    }
    CALL(right = CreateDirectoryA(WORK, 0));
    for (i = 0; right && i < sizeof(made) / sizeof(made[0]); i++) {
        void *file;
        unsigned long written = 0;

        CALL(file = CreateFileA(at(made[i]), GENERIC_WRITE, 0, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL,
                                0));
        right = file != INVALID_HANDLE_VALUE;
        if (right) {
            CALL(WriteFile(file, data, i + 1, &written, 0));
            CloseHandle(file);
            right = written == i + 1;
        }
    }
    CALL(right = right && CreateDirectoryA(at("sub"), 0) && CreateDirectoryA(at("Sub Directory"), 0));
    SetLastError(KEPT);
    return right;
}

static int entry_is(const WIN32_FIND_DATAA *data, const Listed *wanted)
{
    return text_is(data->cFileName, wanted->name) && text_is(data->cAlternateFileName, wanted->alias) &&
           data->dwFileAttributes == wanted->attributes && data->nFileSizeLow == wanted->size &&
           data->nFileSizeHigh == 0;
}

/* Q56DIR star: every entry as Windows 95 listed it, in its order; then 18, twice; then closed. */
static int check_listing(void)
{
    WIN32_FIND_DATAA data;
    void *find;
    unsigned long i;
    int more;
    int right;
    int closed;

    SetLastError(KEPT);
    CALL(find = FindFirstFileA(at("*"), &data));
    if (find == INVALID_HANDLE_VALUE) {
        return 0;
    }
    right = GetLastError() == KEPT && entry_is(&data, &listed[0]);
    for (i = 1; right && i < LISTED; i++) {
        CALL(more = FindNextFileA(find, &data));
        right = more && entry_is(&data, &listed[i]);
    }
    CALL(more = FindNextFileA(find, &data));
    right = right && !more && GetLastError() == ERROR_NO_MORE_FILES;
    SetLastError(KEPT);
    CALL(more = FindNextFileA(find, &data));
    right = right && !more && GetLastError() == ERROR_NO_MORE_FILES;
    SetLastError(KEPT);
    CALL(closed = FindClose(find));
    right = right && closed && GetLastError() == KEPT;
    CALL(closed = FindClose(find));
    right = right && !closed && GetLastError() == ERROR_INVALID_HANDLE;
    SetLastError(KEPT);
    return right;
}

/* How many entries a pattern finds, or 0 with the error FindFirstFileA left. */
static unsigned long count(const char *pattern, unsigned long *error)
{
    WIN32_FIND_DATAA data;
    void *find;
    unsigned long found = 0;
    int more = 1;

    SetLastError(KEPT);
    CALL(find = FindFirstFileA(pattern, &data));
    *error = GetLastError();
    if (find == INVALID_HANDLE_VALUE) {
        return 0;
    }
    while (more) {
        found++;
        CALL(more = FindNextFileA(find, &data));
    }
    FindClose(find);
    SetLastError(KEPT);
    return found;
}

static int finds(const char *pattern, unsigned long wanted, unsigned long error)
{
    unsigned long got_error;
    unsigned long found = count(pattern, &got_error);

    return found == wanted && got_error == error;
}

/* Q56DIR find: its other patterns, as many as each found, and its refusals. */
static int check_patterns(void)
{
    static char empty[] = "";

    return finds(at("*.*"), 21, KEPT) && finds(at("*.txt"), 12, KEPT) &&
           finds(at("*.TXT"), 12, KEPT) && finds(at("*.tex"), 1, KEPT) &&
           finds(at("long?ame1.*"), 1, KEPT) && finds(at("LONGNA~1.TXT"), 1, KEPT) &&
           finds(at("LONGNA~?.TXT"), 7, KEPT) && finds(at("long file name.text"), 1, KEPT) &&
           finds(at("*."), 21, KEPT) && finds(at("trail."), 1, KEPT) && finds(at(".*"), 3, KEPT) &&
           finds(at("nomatch*.zzz"), 0, ERROR_FILE_NOT_FOUND) &&
           finds(at("sub\\*.*"), 2, KEPT) && finds(at("sub"), 1, KEPT) &&
           finds(at("sub\\"), 0, ERROR_PATH_NOT_FOUND) && finds(WORK, 1, KEPT) &&
           finds(at("nodir\\*.*"), 0, ERROR_PATH_NOT_FOUND) &&
           finds("C:\\", 0, ERROR_FILE_NOT_FOUND) && finds(empty, 0, ERROR_BAD_PATHNAME) &&
           finds("C:\\*", 1, KEPT);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    SetLastError(KEPT);
    if (make_all()) {
        checks |= APP_FS_FIND_MADE;
        if (check_listing()) {
            checks |= APP_FS_FIND_LISTING;
        }
        if (check_patterns()) {
            checks |= APP_FS_FIND_PATTERNS;
        }
    }
    if (stack_balanced) {
        checks |= APP_FS_FIND_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
