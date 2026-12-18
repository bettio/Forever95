/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The watcher of Setup's tests (ADR-459): Forever95's first start runs it as
 * the shell, SETUP.INI's FirstStart, with two checks files on its command
 * line: the one a test put on its machine, and the default its CD carries,
 * read when the first is not there (ADR-462). It starts the graphical Setup
 * the file names and answers each page of its wizard with the default
 * button, as a person pressing Enter would, once per page. At the Finishing
 * page it checks what Setup left on C:
 *   start|<command>|<directory>      the program to start, once
 *   file|<path>|<size or -1>         a file there, of that size
 *   folder|<path>                    a folder there
 *   missing|<path>                   nothing there
 *   contains|<path>|<text>           a file with that text in its bytes
 *   value|<key>|<text>               the current user's key's default value, a string
 *   same|<path>|<reference>          a file with the reference's bytes, all of them
 * With every check right it presses Finish, and Setup restarts the machine;
 * the test then holds the restart and the next start. With one wrong, it
 * writes the wrong lines to C:\F95TEST\FAILED.TXT and ends the session with
 * a shut down, so the test finds no restart (ADR-029: no verdict of its own).
 */

#include "app_support.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall CreateFileA(const char *name, unsigned long access,
                                                  unsigned long share, void *security,
                                                  unsigned long disposition,
                                                  unsigned long attributes, void *template_file);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetFileSize(void *hFile, unsigned long *high);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) long __stdcall SendMessageTimeoutA(void *hWnd, unsigned int Msg,
                                                         unsigned int wParam, long lParam,
                                                         unsigned int fuFlags, unsigned int uTimeout,
                                                         unsigned long *lpdwResult);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall ExitWindowsEx(unsigned int uFlags, unsigned long dwReserved);
__declspec(dllimport) long __stdcall RegOpenKeyExA(void *hKey, const char *lpSubKey,
                                                   unsigned long ulOptions, unsigned long samDesired,
                                                   void **phkResult);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *hKey, const char *lpValueName,
                                                      unsigned long *lpReserved,
                                                      unsigned long *lpType, void *lpData,
                                                      unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define FILE_SHARE_READ 0x00000001UL
#define OPEN_EXISTING 3UL
#define CREATE_ALWAYS 2UL
#define INVALID_HANDLE ((void *) -1)
#define NO_FILE 0xFFFFFFFFUL
#define FILE_ATTRIBUTE_DIRECTORY 0x10UL
#define WAIT_OBJECT_0 0UL
#define WM_COMMAND 0x0111U
#define DM_GETDEFID 0x0400U
#define DC_HASDEFID 0x534BU
#define SMTO_ABORTIFHUNG 0x0002U
#define EWX_SHUTDOWN 0x00000001UL
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define KEY_QUERY_VALUE 0x0001UL
#define REG_SZ 1UL

/* The wizard (programs/setup/f95setup.h): its caption, and its page heading's control. */
#define WIZARD_TITLE "Forever95 Setup Wizard"
#define HEADING_ID 101
#define FINISHING "Finishing Setup"
#define FAILED_PATH "C:\\F95TEST\\FAILED.TXT"

#define CHECKS_ROOM 8192
#define FAILED_ROOM 4096
#define TEXT_ROOM 256
#define READ_ROOM 0x10000
#define POLL 250
/* Let a page settle before it is answered, as a person reads it first. */
#define SETTLE 500
/* Long enough for the copying page under a loaded host; a wizard stuck past it fails. */
#define PATIENCE 300000UL

typedef struct
{
    char *fields[4];
    unsigned long count;
} Line;

static char checks_text[CHECKS_ROOM];
static char failed_text[FAILED_ROOM];
static unsigned long failed_length;
static unsigned char file_bytes[READ_ROOM];
static char start_command[TEXT_ROOM];
static char start_folder[TEXT_ROOM];

/* The command line past this program's own path: the checks files' paths. */
static const char *checks_paths(void)
{
    const char *line = GetCommandLineA();

    if (*line == '"') {
        line++;
        while (*line != '\0' && *line != '"') {
            line++;
        }
        if (*line == '"') {
            line++;
        }
    } else {
        while (*line != '\0' && *line != ' ') {
            line++;
        }
    }
    while (*line == ' ') {
        line++;
    }

    return line;
}

/* One path of the command line into @p word; what follows it, past its blanks. */
static const char *take_path(const char *line, char *word, unsigned long room)
{
    unsigned long length = 0;

    while (*line != '\0' && *line != ' ') {
        if (length + 1 < room) {
            word[length++] = *line;
        }
        line++;
    }
    word[length] = '\0';
    while (*line == ' ') {
        line++;
    }

    return line;
}

static unsigned long read_all(const char *name, void *buffer, unsigned long room)
{
    unsigned long got = 0;
    void *file = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);

    if (file == INVALID_HANDLE) {
        return 0;
    }
    if (!ReadFile(file, buffer, room, &got, 0)) {
        got = 0;
    }
    CloseHandle(file);

    return got;
}

/* The next line's fields, split at '|' in place; 0 past the last line. */
static int next_line(char **at, Line *line)
{
    char *text = *at;

    while (*text == '\r' || *text == '\n') {
        text++;
    }
    if (*text == '\0') {
        return 0;
    }
    line->count = 0;
    line->fields[line->count++] = text;
    while (*text != '\0' && *text != '\r' && *text != '\n') {
        if (*text == '|' && line->count < 4) {
            *text = '\0';
            line->fields[line->count++] = text + 1;
        }
        text++;
    }
    if (*text != '\0') {
        *text++ = '\0';
    }
    *at = text;

    return 1;
}

static void note_failed(const Line *line)
{
    for (unsigned long field = 0; field < line->count; field++) {
        const char *text = line->fields[field];

        if (field > 0 && failed_length + 1 < FAILED_ROOM) {
            failed_text[failed_length++] = '|';
        }
        while (*text != '\0' && failed_length + 2 < FAILED_ROOM) {
            failed_text[failed_length++] = *text++;
        }
    }
    if (failed_length + 2 < FAILED_ROOM) {
        failed_text[failed_length++] = '\r';
        failed_text[failed_length++] = '\n';
    }
}

static long number(const char *text)
{
    long value = 0;

    if (*text == '-') {
        return -1;
    }
    while (*text >= '0' && *text <= '9') {
        value = value * 10 + (*text++ - '0');
    }

    return value;
}

static int contains(const unsigned char *bytes, unsigned long length, const char *text)
{
    unsigned long wanted = app_strlen(text);

    for (unsigned long at = 0; wanted > 0 && at + wanted <= length; at++) {
        if (app_bytes_equal(bytes + at, text, wanted)) {
            return 1;
        }
    }

    return 0;
}

/* Two files of the same bytes, read a piece of each at a time. */
static int same_files(const char *path, const char *reference)
{
    static unsigned char theirs[READ_ROOM];
    void *ours_file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    void *their_file =
        CreateFileA(reference, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    int same = ours_file != INVALID_HANDLE && their_file != INVALID_HANDLE &&
               GetFileSize(ours_file, 0) == GetFileSize(their_file, 0);

    while (same) {
        unsigned long ours_got = 0;
        unsigned long theirs_got = 0;

        if (!ReadFile(ours_file, file_bytes, READ_ROOM, &ours_got, 0) ||
            !ReadFile(their_file, theirs, READ_ROOM, &theirs_got, 0) || ours_got != theirs_got) {
            same = 0;
            break;
        }
        if (ours_got == 0) {
            break;
        }
        same = app_bytes_equal(file_bytes, theirs, ours_got);
    }
    if (ours_file != INVALID_HANDLE) {
        CloseHandle(ours_file);
    }
    if (their_file != INVALID_HANDLE) {
        CloseHandle(their_file);
    }

    return same;
}

static int line_right(const Line *line)
{
    const char *verb = line->fields[0];
    unsigned long attributes = line->count > 1 ? GetFileAttributesA(line->fields[1]) : NO_FILE;

    if (app_text_equal(verb, "start")) {
        return 1;
    }
    if (app_text_equal(verb, "folder") && line->count == 2) {
        return attributes != NO_FILE && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    }
    if (app_text_equal(verb, "missing") && line->count == 2) {
        return attributes == NO_FILE;
    }
    if (app_text_equal(verb, "file") && line->count == 3) {
        long size = number(line->fields[2]);
        void *file;
        unsigned long got;

        if (attributes == NO_FILE || (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            return 0;
        }
        if (size < 0) {
            return 1;
        }
        file = CreateFileA(line->fields[1], GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
        if (file == INVALID_HANDLE) {
            return 0;
        }
        got = GetFileSize(file, 0);
        CloseHandle(file);
        return got == (unsigned long) size;
    }
    if (app_text_equal(verb, "value") && line->count == 3) {
        static char value[TEXT_ROOM];
        unsigned long size = sizeof(value);
        unsigned long type = 0;
        void *key;
        long read;

        if (RegOpenKeyExA(HKEY_CURRENT_USER, line->fields[1], 0, KEY_QUERY_VALUE, &key) != 0) {
            return 0;
        }
        read = RegQueryValueExA(key, "", 0, &type, value, &size);
        RegCloseKey(key);
        return read == 0 && type == REG_SZ && app_text_equal(value, line->fields[2]);
    }
    if (app_text_equal(verb, "same") && line->count == 3) {
        return same_files(line->fields[1], line->fields[2]);
    }
    if (app_text_equal(verb, "contains") && line->count == 3) {
        unsigned long length = read_all(line->fields[1], file_bytes, READ_ROOM);

        return contains(file_bytes, length, line->fields[2]);
    }

    return 0;
}

/* Every check, the wrong ones noted; the start line is read here too. */
static int all_right(int checking)
{
    static char copy[CHECKS_ROOM];
    char *at = copy;
    Line line;
    int right = 1;

    app_fill(copy, 0, sizeof(copy));
    for (unsigned long i = 0; i + 1 < CHECKS_ROOM && checks_text[i] != '\0'; i++) {
        copy[i] = checks_text[i];
    }
    while (next_line(&at, &line)) {
        if (!checking) {
            if (app_text_equal(line.fields[0], "start") && line.count == 3) {
                for (unsigned long i = 0; i + 1 < TEXT_ROOM && line.fields[1][i] != '\0'; i++) {
                    start_command[i] = line.fields[1][i];
                }
                for (unsigned long i = 0; i + 1 < TEXT_ROOM && line.fields[2][i] != '\0'; i++) {
                    start_folder[i] = line.fields[2][i];
                }
            }
            continue;
        }
        if (!line_right(&line)) {
            note_failed(&line);
            right = 0;
        }
    }

    return right;
}

static void fail_and_shut_down(void)
{
    unsigned long written = 0;
    void *file = CreateFileA(FAILED_PATH, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);

    if (file != INVALID_HANDLE) {
        (void) WriteFile(file, failed_text, failed_length, &written, 0);
        CloseHandle(file);
    }
    ExitWindowsEx(EWX_SHUTDOWN, 0);
    ExitProcess(1);
}

static void note_text(const char *text)
{
    Line line = {{(char *) text}, 1};

    note_failed(&line);
}

void mainCRTStartup(void)
{
    static STARTUPINFOA startup;
    static char heading[TEXT_ROOM];
    static char answered[TEXT_ROOM];
    PROCESS_INFORMATION started;
    unsigned long since;

    static char path[TEXT_ROOM];
    const char *rest = take_path(checks_paths(), path, TEXT_ROOM);

    if (read_all(path, checks_text, CHECKS_ROOM - 1) == 0) {
        /* No checks file of the test's own: the default its CD carries. */
        (void) take_path(rest, path, TEXT_ROOM);
        if (read_all(path, checks_text, CHECKS_ROOM - 1) == 0) {
            note_text("no checks file on the command line");
            fail_and_shut_down();
        }
    }
    (void) all_right(0);
    startup.cb = sizeof(startup);
    if (start_command[0] == '\0' ||
        !CreateProcessA(0, start_command, 0, 0, 0, 0, 0, start_folder[0] != '\0' ? start_folder : 0,
                        &startup, &started)) {
        note_text("the start line's program did not start");
        fail_and_shut_down();
    }
    since = GetTickCount();
    for (;;) {
        void *wizard = FindWindowA(0, WIZARD_TITLE);
        unsigned long id = 0;
        void *button;

        if (WaitForSingleObject(started.hProcess, 0) == WAIT_OBJECT_0) {
            note_text("Setup ended before its Finishing page");
            fail_and_shut_down();
        }
        if (GetTickCount() - since > PATIENCE) {
            note_text("Setup's wizard stood still");
            fail_and_shut_down();
        }
        Sleep(POLL);
        if (wizard == 0 || !IsWindowVisible(wizard) ||
            GetWindowTextA(GetDlgItem(wizard, HEADING_ID), heading, sizeof(heading)) <= 0 ||
            app_text_equal(heading, answered) ||
            SendMessageTimeoutA(wizard, DM_GETDEFID, 0, 0, SMTO_ABORTIFHUNG, 5000, &id) == 0 ||
            ((id >> 16) & 0xFFFFUL) != DC_HASDEFID) {
            continue;
        }
        id &= 0xFFFFUL;
        button = GetDlgItem(wizard, (int) id);
        if (button == 0 || !IsWindowEnabled(button)) {
            continue;
        }
        Sleep(SETTLE);
        if (app_text_equal(heading, FINISHING) && !all_right(1)) {
            fail_and_shut_down();
        }
        if (PostMessageA(wizard, WM_COMMAND, id, (long) button)) {
            for (unsigned long i = 0; i < TEXT_ROOM; i++) {
                answered[i] = heading[i];
            }
            since = GetTickCount();
        }
    }
}
