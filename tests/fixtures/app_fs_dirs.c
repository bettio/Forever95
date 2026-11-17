/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The directories program (ADR-179): directories and names on C:, served by
 * the FAT server from the disk tests/disks/mount.txt makes, as Q56DIR's mk,
 * cd, rm and mv lines and Q55FILE's del, getattr and setattr lines answered;
 * the current directory names are resolved against, and a child started in a
 * directory of its own or in its parent's. It reports what it found in its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow, cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput, *hStdOutput, *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) int __stdcall RemoveDirectoryA(const char *lpPathName);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) int __stdcall MoveFileA(const char *lpExistingFileName,
                                              const char *lpNewFileName);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) int __stdcall SetFileAttributesA(const char *lpFileName,
                                                       unsigned long dwFileAttributes);
__declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char *lpPathName);
__declspec(dllimport) unsigned long __stdcall GetCurrentDirectoryA(unsigned long nBufferLength,
                                                                   char *lpBuffer);
__declspec(dllimport) unsigned long __stdcall GetFullPathNameA(const char *lpFileName,
                                                               unsigned long nBufferLength,
                                                               char *lpBuffer, char **lpFilePart);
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
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetShortPathNameA(const char *lpszLongPath,
                                                                char *lpszShortPath,
                                                                unsigned long cchBuffer);
__declspec(dllimport) void *__stdcall FindFirstFileA(const char *lpFileName, void *lpFindFileData);
__declspec(dllimport) int __stdcall FindNextFileA(void *hFindFile, void *lpFindFileData);
__declspec(dllimport) int __stdcall FindClose(void *hFindFile);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFUL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_READONLY 0x01UL
#define FILE_ATTRIBUTE_HIDDEN 0x02UL
#define FILE_ATTRIBUTE_DIRECTORY 0x10UL
#define FILE_ATTRIBUTE_ARCHIVE 0x20UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define FILE_ATTRIBUTE_TEMPORARY 0x100UL
#define INFINITE 0xFFFFFFFFUL

#define ERROR_FILE_NOT_FOUND 2UL
#define ERROR_PATH_NOT_FOUND 3UL
#define ERROR_ACCESS_DENIED 5UL
#define ERROR_CURRENT_DIRECTORY 16UL
#define ERROR_INVALID_PARAMETER 87UL
#define ERROR_BUFFER_OVERFLOW 111UL
#define ERROR_BAD_PATHNAME 161UL
#define ERROR_FILENAME_EXCED_RANGE 206UL
#define ERROR_ALREADY_EXISTS 183UL
#define ERROR_DIRECTORY 267UL

/* A last error no call here sets, to see it kept. */
#define KEPT 0x1234UL

#define WORK "C:\\W95T"
#define D1 "C:\\W95T\\D1"

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

/* A call that answered TRUE with the error kept, or FALSE with the error expected. */
static int done(int result, unsigned long error)
{
    unsigned long got = GetLastError();

    SetLastError(KEPT);
    return error == KEPT ? result && got == KEPT : !result && got == error;
}

static int make(const char *name, unsigned long error)
{
    int result;

    SetLastError(KEPT);
    CALL(result = CreateDirectoryA(name, 0));
    return done(result, error);
}

static int removed(const char *name, unsigned long error)
{
    int result;

    SetLastError(KEPT);
    CALL(result = RemoveDirectoryA(name));
    return done(result, error);
}

static int deleted(const char *name, unsigned long error)
{
    int result;

    SetLastError(KEPT);
    CALL(result = DeleteFileA(name));
    return done(result, error);
}

static int moved(const char *from, const char *to, unsigned long error)
{
    int result;

    SetLastError(KEPT);
    CALL(result = MoveFileA(from, to));
    return done(result, error);
}

static int changed(const char *name, unsigned long error)
{
    int result;

    SetLastError(KEPT);
    CALL(result = SetCurrentDirectoryA(name));
    return done(result, error);
}

/* The attributes, or INVALID_FILE_ATTRIBUTES with the error expected. */
static int attributes_are(const char *name, unsigned long attributes, unsigned long error)
{
    unsigned long got;
    unsigned long got_error;

    SetLastError(KEPT);
    CALL(got = GetFileAttributesA(name));
    got_error = GetLastError();
    SetLastError(KEPT);
    return got == attributes && got_error == error;
}

static int set_reads(const char *name, unsigned long set, unsigned long read)
{
    int result;

    SetLastError(KEPT);
    CALL(result = SetFileAttributesA(name, set));
    return done(result, KEPT) && attributes_are(name, read, KEPT);
}

static int text_is(const char *text, const char *wanted)
{
    unsigned long length = app_strlen(wanted);

    return app_strlen(text) == length && app_bytes_equal(text, wanted, length);
}

static int current_is(const char *wanted)
{
    char buffer[300];
    unsigned long length;

    CALL(length = GetCurrentDirectoryA(sizeof(buffer), buffer));
    return length == app_strlen(wanted) && text_is(buffer, wanted);
}

static void *open_file(const char *name, unsigned long access, unsigned long disposition)
{
    void *file;

    CALL(file = CreateFileA(name, access, 0, 0, disposition, FILE_ATTRIBUTE_NORMAL, 0));
    return file;
}

static int make_file(const char *name)
{
    void *file = open_file(name, GENERIC_WRITE, CREATE_ALWAYS);
    unsigned long written = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CALL(WriteFile(file, "x", 1, &written, 0));
    CloseHandle(file);
    SetLastError(KEPT);
    return written == 1;
}

/* Q56DIR mk. */
static int check_make(void)
{
    return make(D1, KEPT) && make(D1, ERROR_ALREADY_EXISTS) &&
           make("C:\\NOPE\\D", ERROR_PATH_NOT_FOUND) &&
           make(WORK "\\REV.TXT", ERROR_ALREADY_EXISTS) && make(WORK "\\D2\\", KEPT) &&
           make(WORK "\\A*B", ERROR_PATH_NOT_FOUND) && make("", ERROR_BAD_PATHNAME) &&
           make(WORK "\\Long Directory Name", KEPT) &&
           attributes_are(WORK "\\long directory name", FILE_ATTRIBUTE_DIRECTORY, KEPT);
}

/* Q56DIR cd: relative names, as spelt, and those refused; names resolve against it. */
static int check_current(void)
{
    char full[300];
    char *part = 0;
    unsigned long length;
    void *file;
    int right = current_is("C:\\") && changed(WORK, KEPT) && current_is(WORK) &&
                changed("D1", KEPT) && current_is(D1) && changed("..", KEPT) &&
                current_is(WORK) && changed("long directory name\\", KEPT) &&
                current_is(WORK "\\long directory name") && changed(WORK, KEPT) &&
                changed("NOPE", ERROR_FILE_NOT_FOUND) &&
                changed("NOPE\\DEEPER", ERROR_FILE_NOT_FOUND) &&
                changed("REV.TXT", ERROR_DIRECTORY) && changed("", ERROR_BAD_PATHNAME) &&
                current_is(WORK) && attributes_are("REV.TXT", FILE_ATTRIBUTE_ARCHIVE, KEPT);

    CALL(length = GetFullPathNameA("x.txt", sizeof(full), full, &part));
    right = right && length == 13 && text_is(full, WORK "\\x.txt") && part == full + 8;
    /* Q70FIO c_bare: the drive alone is its directory with a '\' after it, no file part. */
    CALL(length = GetFullPathNameA("C:", sizeof(full), full, &part));
    right = right && length == 8 && text_is(full, WORK "\\") && part == 0;
    file = open_file("REV.TXT", GENERIC_READ, OPEN_EXISTING);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CloseHandle(file);
    SetLastError(KEPT);
    return right;
}

/* Q56DIR rm: the current directory 16, one with a file in it 5, a read-only one goes. */
static int check_remove(void)
{
    int right = changed(D1, KEPT) && removed(D1, ERROR_CURRENT_DIRECTORY) &&
                changed(WORK, KEPT) && make_file(D1 "\\F.TXT") && removed(D1, ERROR_ACCESS_DENIED) &&
                deleted(D1 "\\F.TXT", KEPT) && removed(D1 "\\", KEPT) &&
                removed(D1, ERROR_PATH_NOT_FOUND) && removed(WORK "\\NOPE\\X", ERROR_PATH_NOT_FOUND) &&
                removed(WORK "\\REV.TXT", ERROR_ACCESS_DENIED) && removed("", ERROR_BAD_PATHNAME);

    return right && set_reads(WORK "\\D2", FILE_ATTRIBUTE_READONLY,
                              FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_READONLY) &&
           removed(WORK "\\D2", KEPT) &&
           attributes_are(WORK "\\D2", INVALID_FILE_ATTRIBUTES, ERROR_FILE_NOT_FOUND);
}

/* Q55FILE del: open or read-only 5, a directory and a wildcard 2, a hidden file goes. */
static int check_delete(void)
{
    void *file;
    int right = make_file(WORK "\\DEL.TXT") && deleted(WORK "\\DEL.TXT", KEPT) &&
                deleted(WORK "\\DEL.TXT", ERROR_FILE_NOT_FOUND) &&
                deleted(WORK "\\NOPE\\DEL.TXT", ERROR_PATH_NOT_FOUND) &&
                deleted(WORK, ERROR_FILE_NOT_FOUND) && deleted(WORK "\\*.TXT", ERROR_FILE_NOT_FOUND) &&
                deleted("", ERROR_BAD_PATHNAME) && make_file(WORK "\\RO.TXT") &&
                set_reads(WORK "\\RO.TXT", FILE_ATTRIBUTE_READONLY, FILE_ATTRIBUTE_READONLY) &&
                deleted(WORK "\\RO.TXT", ERROR_ACCESS_DENIED) &&
                set_reads(WORK "\\RO.TXT", FILE_ATTRIBUTE_HIDDEN, FILE_ATTRIBUTE_HIDDEN) &&
                deleted(WORK "\\RO.TXT", KEPT) && make_file(WORK "\\OPEN.TXT");

    file = open_file(WORK "\\OPEN.TXT", GENERIC_READ, OPEN_EXISTING);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    right = right && deleted(WORK "\\OPEN.TXT", ERROR_ACCESS_DENIED);
    CloseHandle(file);
    SetLastError(KEPT);
    return right && deleted(WORK "\\OPEN.TXT", KEPT);
}

/* Q56DIR mv: onto a name that is there 183, to itself in another case, an open file 5. */
static int check_move(void)
{
    void *file;
    int right = make_file(WORK "\\A.TXT") && make_file(WORK "\\B.TXT") &&
                moved(WORK "\\A.TXT", WORK "\\C.TXT", KEPT) &&
                attributes_are(WORK "\\A.TXT", INVALID_FILE_ATTRIBUTES, ERROR_FILE_NOT_FOUND) &&
                attributes_are(WORK "\\C.TXT", FILE_ATTRIBUTE_ARCHIVE, KEPT) &&
                moved(WORK "\\C.TXT", WORK "\\B.TXT", ERROR_ALREADY_EXISTS) &&
                moved(WORK "\\C.TXT", WORK "\\c.txt", KEPT) &&
                moved(WORK "\\C.TXT", WORK "\\NOPE\\C.TXT", ERROR_PATH_NOT_FOUND) &&
                moved(WORK "\\long directory name", WORK "\\Moved Directory", KEPT) &&
                attributes_are(WORK "\\Moved Directory", FILE_ATTRIBUTE_DIRECTORY, KEPT);

    file = open_file(WORK "\\B.TXT", GENERIC_READ, OPEN_EXISTING);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    right = right && moved(WORK "\\B.TXT", WORK "\\E.TXT", ERROR_ACCESS_DENIED);
    CloseHandle(file);
    SetLastError(KEPT);
    return right;
}

/* Q55FILE setattr and getattr; a write sets the archive bit at once. */
static int check_attributes(void)
{
    void *file;
    unsigned long written = 0;
    int right = set_reads(WORK "\\B.TXT", 0, FILE_ATTRIBUTE_NORMAL) &&
                set_reads(WORK "\\B.TXT", 0x27, 0x27) &&
                set_reads(WORK "\\B.TXT", FILE_ATTRIBUTE_NORMAL | FILE_ATTRIBUTE_READONLY,
                          FILE_ATTRIBUTE_READONLY) &&
                set_reads(WORK "\\B.TXT", FILE_ATTRIBUTE_TEMPORARY, FILE_ATTRIBUTE_NORMAL) &&
                set_reads(WORK "\\Moved Directory", FILE_ATTRIBUTE_HIDDEN,
                          FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN) &&
                set_reads(WORK "\\Moved Directory", FILE_ATTRIBUTE_NORMAL, FILE_ATTRIBUTE_DIRECTORY) &&
                attributes_are(WORK "\\Moved Directory\\", FILE_ATTRIBUTE_DIRECTORY, KEPT) &&
                attributes_are(WORK "\\B.TXT\\", INVALID_FILE_ATTRIBUTES, ERROR_INVALID_PARAMETER) &&
                attributes_are(WORK "\\*.TXT", INVALID_FILE_ATTRIBUTES, ERROR_FILE_NOT_FOUND);

    file = open_file(WORK "\\B.TXT", GENERIC_WRITE, OPEN_EXISTING);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    right = right && attributes_are(WORK "\\B.TXT", FILE_ATTRIBUTE_NORMAL, KEPT);
    CALL(WriteFile(file, "y", 1, &written, 0));
    right = right && written == 1 && attributes_are(WORK "\\B.TXT", FILE_ATTRIBUTE_ARCHIVE, KEPT);
    CloseHandle(file);
    SetLastError(KEPT);
    return right;
}

/* A child's exit code: 7 when it found its current directory as told on its command line. */
static unsigned long run_child(char *command, const char *directory)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    unsigned long code = 0;
    unsigned int i;
    int right;

    for (i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    CALL(right = CreateProcessA(0, command, 0, 0, 0, 0, 0, directory, &startup, &started));
    if (!right) {
        return GetLastError() << 8;
    }
    CALL(WaitForSingleObject(started.hProcess, INFINITE));
    CALL(GetExitCodeProcess(started.hProcess, &code));
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
    return code;
}

/* Started in a directory it is given, in its parent's, and refused one that is not there. */
static int check_children(void)
{
    char in_given[] = "APP.EXE /given";
    char in_parent[] = "APP.EXE /parent";
    char refused[] = "APP.EXE /parent";

    return changed(WORK, KEPT) && make(D1, KEPT) && run_child(in_given, "D1\\") == 7 &&
           run_child(in_parent, 0) == 7 &&
           run_child(refused, WORK "\\NOPE") == (ERROR_DIRECTORY << 8) && removed(D1, KEPT) &&
           changed("C:\\", KEPT);
}

/* The child: 7 when its current directory is the one its role says. */
static void child(char role)
{
    ExitProcess(current_is(role == 'g' ? D1 : WORK) ? 7 : 8);
}

static char role(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (line[0] == '/' && line[1] != '\0') {
            return line[1];
        }
    }
    return 0;
}

/* What FindFirstFileA and FindNextFileA fill in. */
typedef struct
{
    unsigned long dwFileAttributes;
    unsigned long times[6];
    unsigned long nFileSizeHigh;
    unsigned long nFileSizeLow;
    unsigned long dwReserved0;
    unsigned long dwReserved1;
    char cFileName[260];
    char cAlternateFileName[14];
} FIND_DATA;

#define NAMES WORK "\\NAMES"

/* A search's first entry: its long name and its alias as found. */
static int found_as(const char *name, const char *long_name, const char *alias)
{
    FIND_DATA data;
    void *search;
    int right;

    CALL(search = FindFirstFileA(name, &data));
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    right = text_is(data.cFileName, long_name) && text_is(data.cAlternateFileName, alias);
    CALL(FindClose(search));
    SetLastError(KEPT);
    return right;
}

/* A directory's entries in the order a search lists them, "." and ".." first, as one string. */
static int listed_in_order(const char *pattern, const char *const *names, unsigned long count)
{
    FIND_DATA data;
    void *search;
    unsigned long index = 0;
    int right = 1;

    CALL(search = FindFirstFileA(pattern, &data));
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    do {
        right = right && index < count && text_is(data.cFileName, names[index]);
        index++;
    } while (FindNextFileA(search, &data));
    CALL(FindClose(search));
    SetLastError(KEPT);
    return right && index == count;
}

/* A short path, and the answer GetShortPathNameA gives, or 0 with the error expected. */
static int short_is(const char *name, unsigned long size, const char *wanted, unsigned long answer,
                    unsigned long error)
{
    char buffer[300];
    unsigned long got;

    app_fill(buffer, 0xEE, sizeof(buffer));
    SetLastError(KEPT);
    CALL(got = GetShortPathNameA(name, buffer, size));
    if (got != answer || GetLastError() != error) {
        return 0;
    }
    SetLastError(KEPT);
    if (wanted == 0) {
        return app_all_bytes_are(buffer, 0xEE, sizeof(buffer));
    }
    return text_is(buffer, wanted);
}

/*
 * A name of the length asked for in WORK: WORK, '\\', and enough of 'n' with
 * ".txt" after it, so the whole path is length characters.
 */
static char long_path[300];

static const char *path_of_length(unsigned long length)
{
    unsigned long prefix = app_strlen(WORK "\\");
    unsigned long index;

    for (index = 0; index < length; index++) {
        long_path[index] = index < prefix ? (WORK "\\")[index] : 'n';
    }
    long_path[length - 4] = '.';
    long_path[length - 3] = 't';
    long_path[length - 2] = 'x';
    long_path[length - 1] = 't';
    long_path[length] = '\0';
    return long_path;
}

/*
 * Q69NAME cased and mv_case: a rename to the same name in another case keeps
 * the entry where it is and its alias, the long name taking the new case; a
 * file with no long name gets one. Q56DIR mv_ro and mv_star_to: a rename sets
 * no archive bit, and a wildcard in the new name is 2. Q56DIR short: short
 * paths. Q55FILE hidden and path259: CREATE_ALWAYS keeps a file's attributes;
 * 259 characters make a path, 260 do not.
 */
static int check_names(void)
{
    static const char *const ordered[] = {".", "..", "a1.txt", "MID NAME.TXT", "z9.txt"};
    void *file;
    int right = make(NAMES, KEPT) && make_file(NAMES "\\a1.txt") &&
                make_file(NAMES "\\Mid Name.txt") && make_file(NAMES "\\z9.txt") &&
                moved(NAMES "\\Mid Name.txt", NAMES "\\MID NAME.TXT", KEPT) &&
                listed_in_order(NAMES "\\*", ordered, 5) &&
                found_as(NAMES "\\mid name.txt", "MID NAME.TXT", "MIDNAM~1.TXT") &&
                make_file(NAMES "\\UPPER.TXT") &&
                moved(NAMES "\\UPPER.TXT", NAMES "\\upper.txt", KEPT) &&
                found_as(NAMES "\\UPPER.TXT", "upper.txt", "UPPER.TXT") &&
                set_reads(NAMES "\\z9.txt", FILE_ATTRIBUTE_READONLY, FILE_ATTRIBUTE_READONLY) &&
                moved(NAMES "\\z9.txt", NAMES "\\RO.TXT", KEPT) &&
                attributes_are(NAMES "\\RO.TXT", FILE_ATTRIBUTE_READONLY, KEPT) &&
                moved(NAMES "\\a1.txt", NAMES "\\b*.txt", ERROR_FILE_NOT_FOUND);

    right = right && short_is(NAMES "\\Mid Name.txt", 260, NAMES "\\MIDNAM~1.TXT", 26, KEPT) &&
            changed(NAMES, KEPT) && short_is("Mid Name.txt", 260, "MIDNAM~1.TXT", 12, KEPT) &&
            changed(WORK, KEPT) && short_is("C:\\", 260, "C:\\", 3, KEPT) &&
            short_is(NAMES "\\", 260, NAMES "\\", 14, KEPT) &&
            short_is(NAMES "\\Mid Name.txt", 5, 0, 27, KEPT) &&
            short_is(NAMES "\\Missing.txt", 260, 0, 0, ERROR_PATH_NOT_FOUND) &&
            short_is("", 260, 0, 0, ERROR_BAD_PATHNAME);

    file = open_file(NAMES "\\hid.dat", GENERIC_WRITE, CREATE_ALWAYS);
    right = right && file != INVALID_HANDLE_VALUE && CloseHandle(file) &&
            set_reads(NAMES "\\hid.dat", FILE_ATTRIBUTE_HIDDEN, FILE_ATTRIBUTE_HIDDEN);
    file = open_file(NAMES "\\hid.dat", GENERIC_WRITE, CREATE_ALWAYS);
    right = right && file != INVALID_HANDLE_VALUE && CloseHandle(file) &&
            attributes_are(NAMES "\\hid.dat", FILE_ATTRIBUTE_HIDDEN, KEPT);
    SetLastError(KEPT);

    file = open_file(path_of_length(259), GENERIC_WRITE, CREATE_NEW);
    right = right && file != INVALID_HANDLE_VALUE && CloseHandle(file) &&
            deleted(path_of_length(259), KEPT);
    file = open_file(path_of_length(260), GENERIC_WRITE, CREATE_NEW);
    right = right && file == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILENAME_EXCED_RANGE;
    SetLastError(KEPT);

    return right && deleted(NAMES "\\MID NAME.TXT", KEPT) && deleted(NAMES "\\upper.txt", KEPT) &&
           set_reads(NAMES "\\RO.TXT", FILE_ATTRIBUTE_NORMAL, FILE_ATTRIBUTE_NORMAL) &&
           deleted(NAMES "\\RO.TXT", KEPT) && deleted(NAMES "\\a1.txt", KEPT) &&
           set_reads(NAMES "\\hid.dat", FILE_ATTRIBUTE_NORMAL, FILE_ATTRIBUTE_NORMAL) &&
           deleted(NAMES "\\hid.dat", KEPT) && removed(NAMES, KEPT);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    char asked = role();

    if (asked != 0) {
        child(asked);
    }
    SetLastError(KEPT);
    if (check_make()) {
        checks |= APP_FS_DIRS_MAKE;
    }
    if (check_current()) {
        checks |= APP_FS_DIRS_CURRENT;
    }
    if (check_remove()) {
        checks |= APP_FS_DIRS_REMOVE;
    }
    if (check_delete()) {
        checks |= APP_FS_DIRS_DELETE;
    }
    if (check_move()) {
        checks |= APP_FS_DIRS_MOVE;
    }
    if (check_attributes()) {
        checks |= APP_FS_DIRS_ATTRIBUTES;
    }
    if (check_children()) {
        checks |= APP_FS_DIRS_CHILDREN;
    }
    if (check_names()) {
        checks |= APP_FS_DIRS_NAMES;
    }
    if (stack_balanced) {
        checks |= APP_FS_DIRS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
