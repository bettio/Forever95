/*
 * Copyright 2027 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A file copied over another that it cannot be read to the end of: some of its
 * bytes are locked by who has it open. The file that is there stays what it was,
 * which is all that this is about; on Windows 95 it is gone (Q138LOCK). A line
 * for each call says its answer, the last error, and the folder afterwards, in
 * its order: each file's name, its short name, what letter it holds and how many
 * of them. The word it is given is the drive of the folder, C: or D:.
 */

#include "app_support.h"

typedef unsigned long DWORD;

#define IMPORTED __declspec(dllimport)

typedef struct
{
    DWORD dwFileAttributes;
    DWORD times[6];
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD dwReserved[2];
    char cFileName[260];
    char cAlternateFileName[14];
} WIN32_FIND_DATAA;

IMPORTED void *__stdcall CreateFileA(const char *name, DWORD access, DWORD share, void *security,
                                     DWORD disposition, DWORD flags, void *template_file);
IMPORTED int __stdcall ReadFile(void *file, void *bytes, DWORD count, DWORD *done,
                                void *overlapped);
IMPORTED int __stdcall CloseHandle(void *handle);
IMPORTED int __stdcall LockFile(void *file, DWORD at, DWORD at_high, DWORD count,
                                DWORD count_high);
IMPORTED int __stdcall CreateDirectoryA(const char *name, void *security);
IMPORTED int __stdcall RemoveDirectoryA(const char *name);
IMPORTED int __stdcall DeleteFileA(const char *name);
IMPORTED int __stdcall SetFileAttributesA(const char *name, DWORD attributes);
IMPORTED int __stdcall SetCurrentDirectoryA(const char *name);
IMPORTED void *__stdcall FindFirstFileA(const char *name, WIN32_FIND_DATAA *data);
IMPORTED int __stdcall FindNextFileA(void *search, WIN32_FIND_DATAA *data);
IMPORTED int __stdcall FindClose(void *search);
IMPORTED DWORD __stdcall GetLastError(void);
IMPORTED void __stdcall SetLastError(DWORD error);
IMPORTED const char *__stdcall GetCommandLineA(void);
IMPORTED int __stdcall CopyFileA(const char *from, const char *to, int only_new);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define SHARE_ALL 3UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_READONLY 0x01UL
#define FILE_ATTRIBUTE_ARCHIVE 0x20UL
#define NO_HANDLE ((void *) (-1L))

#define COMES_SIZE 20000UL
#define THERE_SIZE 5000UL

static const char comes[] = "C:\\COMES.TXT";
static const char there[] = "There it is.txt";
static char folder[] = "C:\\OVER";

static char line[512];
static DWORD length;
static char bytes[COMES_SIZE];

static void put(const char *text)
{
    while (*text != '\0' && length + 1 < sizeof(line)) {
        line[length++] = *text++;
    }
}

static void put_number(DWORD number)
{
    char digits[11];

    app_dec(number, digits);
    put(digits);
}

static void say(void)
{
    put("\n");
    line[length] = '\0';
    app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), line);
    length = 0;
}

static void make(const char *path, char letter, DWORD size)
{
    void *file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_ARCHIVE, 0);
    DWORD done = 0;

    for (DWORD at = 0; at < size; at++) {
        bytes[at] = letter;
    }
    if (file != NO_HANDLE) {
        WriteFile(file, bytes, size, &done, 0);
        CloseHandle(file);
    }
}

/* What a file holds: its letter, or '?' for more than one or none, and how many. */
static void put_contents(const char *path)
{
    void *file = CreateFileA(path, GENERIC_READ, SHARE_ALL, 0, OPEN_EXISTING, 0, 0);
    char letter[2] = {'?', '\0'};
    DWORD done = 0;

    if (file != NO_HANDLE) {
        ReadFile(file, bytes, sizeof(bytes), &done, 0);
        CloseHandle(file);
    }
    for (DWORD at = 0; at < done; at++) {
        letter[0] = at == 0 || bytes[at] == letter[0] ? bytes[at] : '?';
        if (letter[0] == '?') {
            break;
        }
    }
    put(letter);
    put_number(done);
}

static void put_folder(void)
{
    static WIN32_FIND_DATAA found;
    void *search = FindFirstFileA("*.*", &found);
    int more = search != NO_HANDLE;

    while (more) {
        if (found.cFileName[0] != '.') {
            put(" ");
            put(found.cFileName);
            if (found.cAlternateFileName[0] != '\0') {
                put(" (");
                put(found.cAlternateFileName);
                put(")");
            }
            put("=");
            put_contents(found.cFileName);
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_READONLY) != 0) {
                put("r");
            }
        }
        more = FindNextFileA(search, &found);
    }
    if (search != NO_HANDLE) {
        FindClose(search);
    }
}

typedef struct
{
    const char *said;
    const char *to;
    /* The locked bytes of the file that is copied; none with a count of 0. */
    DWORD at;
    DWORD count;
    int only_new;
    int read_only;
} OverCase;

static const OverCase cases[] = {
    {"over", there, 0, 0, 0, 0},
    {"over by its short name", "THEREI~1.TXT", 0, 0, 0, 0},
    {"over, the last byte locked", there, COMES_SIZE - 1, 1, 0, 0},
    {"over, a byte in the middle locked", there, 9000, 1, 0, 0},
    {"over, the first byte locked", there, 0, 1, 0, 0},
    {"over by its short name, the last byte locked", "THEREI~1.TXT", COMES_SIZE - 1, 1, 0, 0},
    {"over one that is read-only, the last byte locked", there, COMES_SIZE - 1, 1, 0, 1},
    {"to a new name, the last byte locked", "NEW.TXT", COMES_SIZE - 1, 1, 0, 0},
    {"over when it may not, the last byte locked", there, COMES_SIZE - 1, 1, 1, 0},
};

static void clear(void)
{
    SetFileAttributesA(there, FILE_ATTRIBUTE_ARCHIVE);
    DeleteFileA("A.TXT");
    DeleteFileA(there);
    DeleteFileA("Z.TXT");
    DeleteFileA("NEW.TXT");
}

static void ask(const OverCase *asked)
{
    void *held = NO_HANDLE;
    int answer;
    DWORD error;

    make("A.TXT", 'A', 4);
    make(there, 'T', THERE_SIZE);
    make("Z.TXT", 'Z', 4);
    make(comes, 'C', COMES_SIZE);
    if (asked->read_only) {
        SetFileAttributesA(there, FILE_ATTRIBUTE_READONLY);
    }
    if (asked->count != 0) {
        held = CreateFileA(comes, GENERIC_READ | GENERIC_WRITE, SHARE_ALL, 0, OPEN_EXISTING, 0, 0);
        LockFile(held, asked->at, 0, asked->count, 0);
    }
    SetLastError(77);
    answer = CopyFileA(comes, asked->to, asked->only_new);
    error = GetLastError();
    if (held != NO_HANDLE) {
        CloseHandle(held);
    }
    put("=");
    put(asked->said);
    put(": ");
    put_number((DWORD) answer);
    put(" ");
    put_number(error);
    put(",");
    put_folder();
    say();
    clear();
}

void mainCRTStartup(void)
{
    const char *at = GetCommandLineA();

    while (*at != '\0') {
        at++;
    }
    if (at[-1] == ':') {
        folder[0] = at[-2];
    }
    CreateDirectoryA(folder, 0);
    SetCurrentDirectoryA(folder);
    clear();
    for (DWORD number = 0; number < sizeof(cases) / sizeof(cases[0]); number++) {
        ask(&cases[number]);
    }
    SetCurrentDirectoryA("C:\\");
    RemoveDirectoryA(folder);
    DeleteFileA(comes);

    ExitProcess(0);
}
