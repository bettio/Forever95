/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The watcher of gui.acrobat_setup: an installer run from its first box to
 * its last as a person runs it, and what it leaves checked against what it
 * left on Windows 95. Its command line, or else STDIN.TXT, names a checks
 * file, whose lines are
 *
 *   start|<command>|<directory>      the installer to start
 *   close|<title>                    a window to close when it shows (the README)
 *   answer|<title>|<label>           a box whose title is <title> (* any) and that has a
 *                                    control reading <label> (& left out, without case)
 *                                    answered with that control: a question's No
 *   wait|<seconds>                   how long the installer may take (240 by default)
 *   file|<path>|<size or -1>|<attr>  a file or folder there, its size and attributes
 *   key|<root>|<path>                a registry key there
 *   value|<root>|<key>|<name>|<text> a string value there with that text (@ the default),
 *                                    or a DWORD with that value, written dword:XXXXXXXX
 *   link|<path>|<reference>          a shortcut there, its fields as the reference's
 *   same|<path>|<reference>          a file with the reference's bytes
 *   empty|<folder>                   a folder with nothing in it
 *
 * Every box of another process that has a default button is answered with
 * that button, as Enter answers it, unless an answer line names another of
 * its buttons; the window named by close is closed when it shows. The watcher waits for the installer's end, then checks, writing
 * each line that fails to its output; it reports in its exit status
 * (ADR-029). With no start line there is no installer to run: it holds only
 * what is there, a disk as an installer left it (local.game_disk) or a test's
 * own (gui.installer_checks).
 */
#include "app_checks.h"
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

typedef struct
{
    unsigned long dwFileAttributes;
    unsigned long ftCreationTime[2];
    unsigned long ftLastAccessTime[2];
    unsigned long ftLastWriteTime[2];
    unsigned long nFileSizeHigh;
    unsigned long nFileSizeLow;
    unsigned long dwReserved0;
    unsigned long dwReserved1;
    char cFileName[260];
    char cAlternateFileName[14];
} FIND_DATA;

typedef int(__stdcall *WNDENUMPROC)(void *hwnd, long lparam);

__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) void *__stdcall CreateFileA(const char *name, unsigned long access,
                                                  unsigned long share, void *security,
                                                  unsigned long disposition,
                                                  unsigned long attributes, void *template_file);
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
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall FindFirstFileA(const char *lpFileName, FIND_DATA *found);
__declspec(dllimport) int __stdcall FindNextFileA(void *hFindFile, FIND_DATA *found);
__declspec(dllimport) int __stdcall FindClose(void *hFindFile);
__declspec(dllimport) int __stdcall EnumWindows(WNDENUMPROC lpEnumFunc, long lParam);
__declspec(dllimport) int __stdcall EnumChildWindows(void *hWndParent, WNDENUMPROC lpEnumFunc,
                                                    long lParam);
__declspec(dllimport) int __stdcall GetDlgCtrlID(void *hwnd);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *hWnd,
                                                                       unsigned long *lpdwProcessId);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) long __stdcall SendMessageTimeoutA(void *hWnd, unsigned int Msg,
                                                         unsigned int wParam, long lParam,
                                                         unsigned int fuFlags, unsigned int uTimeout,
                                                         unsigned long *lpdwResult);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall RegOpenKeyExA(void *hKey, const char *lpSubKey,
                                                   unsigned long ulOptions, unsigned long samDesired,
                                                   void **phkResult);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *hKey, const char *lpValueName,
                                                      unsigned long *lpReserved,
                                                      unsigned long *lpType, void *lpData,
                                                      unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);

#define STD_INPUT_HANDLE ((unsigned long) -10)
#define STD_OUTPUT_HANDLE ((unsigned long) -11)
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 0x00000001UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE ((void *) -1)
#define WAIT_OBJECT_0 0UL
#define WM_CLOSE 0x0010U
#define IDCANCEL 2
#define WM_COMMAND 0x0111U
#define DM_GETDEFID 0x0400U
#define DC_HASDEFID 0x534BU
#define SMTO_ABORTIFHUNG 0x0002U
#define KEY_READ 0x00020019UL
#define REG_SZ 1UL
#define REG_DWORD 4UL
#define HKEY_CLASSES_ROOT ((void *) 0x80000000UL)
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define HKEY_LOCAL_MACHINE ((void *) 0x80000002UL)
/* Room for the lines of an installed program's whole folder: a game's take about 110 KB. */
#define CHECKS_ROOM 262144
#define FIELDS 6
#define WATCH_TIME 240000UL
#define POLL 500UL
#define SETTLE 1000UL
#define ANSWERED_MOST 32
#define LINK_ROOM 2048
#define LEAST_BOXES 5
#define ANSWERS_MOST 8

static char checks_text[CHECKS_ROOM];
static char value_text[512];
static unsigned char ours[LINK_ROOM];
static unsigned char theirs[LINK_ROOM];
static void *answered[ANSWERED_MOST];
static unsigned long answered_count;
static const char *close_title;
static int closed;
static unsigned long watch_time = WATCH_TIME;

/* An answer line: the box's title (* any) and what the control to press reads. */
typedef struct
{
    const char *title;
    const char *label;
} Answer;

/* The control an answer line looks for among a box's children, and what it found. */
typedef struct
{
    const char *label;
    void *found;
} Looking;

static Answer answers[ANSWERS_MOST];
static unsigned long answers_count;

/* One line of the checks file, split at its bars. */
typedef struct
{
    char *field[FIELDS];
    int count;
} Line;

static void say(const char *text)
{
    unsigned long written = 0;

    (void) WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, app_strlen(text), &written, 0);
}

static void say_failed(const char *what, const Line *line)
{
    say("WATCH: ");
    say(what);
    for (int index = 1; index < line->count; index++) {
        say(" ");
        say(line->field[index]);
    }
    say("\n");
}

static long number(const char *text)
{
    long value = 0;
    int negative = *text == '-';

    if (negative) {
        text++;
    }
    while (*text >= '0' && *text <= '9') {
        value = value * 10 + (long) (*text++ - '0');
    }

    return negative ? -value : value;
}

static unsigned long hex(const char *text)
{
    unsigned long value = 0;

    for (;; text++) {
        char c = *text;
        unsigned long digit;

        if (c >= '0' && c <= '9') {
            digit = (unsigned long) (c - '0');
        } else if (c >= 'A' && c <= 'F') {
            digit = (unsigned long) (c - 'A' + 10);
        } else if (c >= 'a' && c <= 'f') {
            digit = (unsigned long) (c - 'a' + 10);
        } else {
            return value;
        }
        value = value * 16 + digit;
    }
}

static int same_text_any_case(const char *left, const char *right)
{
    for (;; left++, right++) {
        char a = *left >= 'a' && *left <= 'z' ? (char) (*left - 'a' + 'A') : *left;
        char b = *right >= 'a' && *right <= 'z' ? (char) (*right - 'a' + 'A') : *right;

        if (a != b) {
            return 0;
        }
        if (a == '\0') {
            return 1;
        }
    }
}

/* The next line of the text at @p at, split in place; false at the end. */
static int next_line(char **at, Line *line)
{
    char *start = *at;

    while (*start == '\r' || *start == '\n') {
        start++;
    }
    if (*start == '\0') {
        return 0;
    }
    line->count = 0;
    line->field[line->count++] = start;
    for (char *scan = start;; scan++) {
        if (*scan == '|' && line->count < FIELDS) {
            *scan = '\0';
            line->field[line->count++] = scan + 1;
        } else if (*scan == '\r' || *scan == '\n' || *scan == '\0') {
            int end = *scan == '\0';

            *scan = '\0';
            *at = end ? scan : scan + 1;
            return 1;
        }
    }
}

static unsigned long read_all(const char *name, void *buffer, unsigned long room)
{
    void *file = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    unsigned long got = 0;

    if (file == INVALID_HANDLE) {
        return (unsigned long) -1;
    }
    if (!ReadFile(file, buffer, room, &got, 0)) {
        got = (unsigned long) -1;
    }
    CloseHandle(file);

    return got;
}

static int was_answered(void *hwnd)
{
    for (unsigned long index = 0; index < answered_count; index++) {
        if (answered[index] == hwnd) {
            return 1;
        }
    }

    return 0;
}

/* Whether a control's @p label reads @p text, its mnemonic's & left out, without case. */
static int label_is(const char *label, const char *text)
{
    for (;; label++) {
        char one;
        char other;

        if (*label == '&') {
            continue;
        }
        one = *label >= 'a' && *label <= 'z' ? (char) (*label - 'a' + 'A') : *label;
        other = *text >= 'a' && *text <= 'z' ? (char) (*text - 'a' + 'A') : *text;
        if (one != other) {
            return 0;
        }
        if (one == '\0') {
            return 1;
        }
        text++;
    }
}

static int __stdcall labelled(void *child, long lparam)
{
    static char text[256];
    Looking *looking = (Looking *) lparam;

    if (GetWindowTextA(child, text, sizeof(text)) > 0 && label_is(text, looking->label)) {
        looking->found = child;
        return 0;
    }

    return 1;
}

/* The control an answer line presses in box @p hwnd, or NULL when the line is not for it. */
static void *answer_control(void *hwnd, const Answer *line)
{
    static char text[256];
    Looking looking;

    if (!app_text_equal(line->title, "*") &&
        (GetWindowTextA(hwnd, text, sizeof(text)) <= 0 || !app_text_equal(text, line->title))) {
        return 0;
    }
    looking.label = line->label;
    looking.found = 0;
    (void) EnumChildWindows(hwnd, labelled, (long) &looking);

    return looking.found;
}

/*
 * A box of another process answered with its default button, once, or with
 * the control an answer line names; the window close names closed. A box
 * with no default and no answer line, as a progress box, is left alone.
 */
static int __stdcall answer(void *hwnd, long lparam)
{
    static char text[256];
    unsigned long process = 0;
    unsigned long id = 0;

    (void) lparam;
    (void) GetWindowThreadProcessId(hwnd, &process);
    if (process == GetCurrentProcessId() || !IsWindowVisible(hwnd) || was_answered(hwnd)) {
        return 1;
    }
    if (close_title != 0 && GetWindowTextA(hwnd, text, sizeof(text)) > 0 &&
        app_text_equal(text, close_title)) {
        if (PostMessageA(hwnd, WM_CLOSE, 0, 0)) {
            closed = 1;
        }
        if (answered_count < ANSWERED_MOST) {
            answered[answered_count++] = hwnd;
        }
        return 1;
    }
    if (GetClassNameA(hwnd, text, sizeof(text)) == 0 || !app_text_equal(text, "#32770")) {
        return 1;
    }
    for (unsigned long index = 0; index < answers_count; index++) {
        void *control = answer_control(hwnd, &answers[index]);

        if (control != 0) {
            Sleep(SETTLE);
            if (PostMessageA(hwnd, WM_COMMAND, (unsigned long) GetDlgCtrlID(control),
                             (long) control) &&
                answered_count < ANSWERED_MOST) {
                answered[answered_count++] = hwnd;
            }
            return 1;
        }
    }
    if (SendMessageTimeoutA(hwnd, DM_GETDEFID, 0, 0, SMTO_ABORTIFHUNG, 5000, &id) == 0 ||
        ((id >> 16) & 0xFFFFUL) != DC_HASDEFID) {
        return 1;
    }
    /* Let it settle, as a person reads a box before answering it. */
    Sleep(SETTLE);
    id &= 0xFFFFUL;
    /* A lone OK is numbered IDCANCEL, though its box names IDOK as its default. */
    if (GetDlgItem(hwnd, (int) id) == 0) {
        id = IDCANCEL;
    }
    if (PostMessageA(hwnd, WM_COMMAND, id, (long) GetDlgItem(hwnd, (int) id)) &&
        answered_count < ANSWERED_MOST) {
        answered[answered_count++] = hwnd;
    }

    return 1;
}

static void *root_of(const char *name)
{
    if (app_text_equal(name, "HKCR")) {
        return HKEY_CLASSES_ROOT;
    }
    if (app_text_equal(name, "HKCU")) {
        return HKEY_CURRENT_USER;
    }

    return HKEY_LOCAL_MACHINE;
}

static int file_right(const Line *line)
{
    FIND_DATA found;
    void *search = FindFirstFileA(line->field[1], &found);
    long size = number(line->field[2]);
    unsigned long attributes = hex(line->field[3]);
    int right;

    if (search == INVALID_HANDLE) {
        return 0;
    }
    FindClose(search);
    right = (found.dwFileAttributes & 0x37UL) == attributes;
    if (size >= 0 && (attributes & 0x10UL) == 0) {
        right = right && found.nFileSizeLow == (unsigned long) size;
    }

    return right;
}

static int key_right(const Line *line)
{
    void *key = 0;

    if (RegOpenKeyExA(root_of(line->field[1]), line->field[2], 0, KEY_READ, &key) != 0) {
        return 0;
    }
    RegCloseKey(key);

    return 1;
}

static int value_right(const Line *line)
{
    void *key = 0;
    unsigned long type = 0;
    unsigned long size = sizeof(value_text);
    const char *name = app_text_equal(line->field[3], "@") ? 0 : line->field[3];
    long answer;

    if (line->count < 5 ||
        RegOpenKeyExA(root_of(line->field[1]), line->field[2], 0, KEY_READ, &key) != 0) {
        return 0;
    }
    app_fill(value_text, 0, sizeof(value_text));
    answer = RegQueryValueExA(key, name, 0, &type, value_text, &size);
    RegCloseKey(key);
    if (answer != 0) {
        return 0;
    }
    if (line->field[4][0] == 'd' && line->field[4][1] == 'w' && line->field[4][2] == 'o' &&
        line->field[4][3] == 'r' && line->field[4][4] == 'd' && line->field[4][5] == ':') {
        const unsigned char *bytes = (const unsigned char *) value_text;

        return type == REG_DWORD && size == 4 &&
               ((unsigned long) bytes[0] | (unsigned long) bytes[1] << 8 |
                (unsigned long) bytes[2] << 16 | (unsigned long) bytes[3] << 24) ==
                   hex(line->field[4] + 6);
    }

    return type == REG_SZ && app_text_equal(value_text, line->field[4]);
}

/* A counted string of a link's at @p at, against the reference's at its place. */
static unsigned long word_at(const unsigned char *bytes, unsigned long at)
{
    return (unsigned long) bytes[at] | ((unsigned long) bytes[at + 1] << 8);
}

static unsigned long dword_at(const unsigned char *bytes, unsigned long at)
{
    return word_at(bytes, at) | (word_at(bytes, at + 2) << 16);
}

/*
 * The fields a link's maker gives it: flags, the target's attributes and
 * size, icon, show and hot key, the local path (in any case, as names
 * compare), and the counted strings in their order. Times and the item ID
 * list are this machine's own.
 */
static int link_right(const Line *line)
{
    unsigned long got_ours = read_all(line->field[1], ours, sizeof(ours));
    unsigned long got_theirs = read_all(line->field[2], theirs, sizeof(theirs));
    unsigned long at_ours = 0x4C;
    unsigned long at_theirs = 0x4C;
    unsigned long flags;

    if (got_ours == (unsigned long) -1 || got_theirs == (unsigned long) -1 || got_ours < 0x4E ||
        got_theirs < 0x4E) {
        return 0;
    }
    flags = dword_at(theirs, 0x14);
    if (dword_at(ours, 0x14) != flags || dword_at(ours, 0x18) != dword_at(theirs, 0x18) ||
        dword_at(ours, 0x34) != dword_at(theirs, 0x34) ||
        dword_at(ours, 0x38) != dword_at(theirs, 0x38) ||
        dword_at(ours, 0x3C) != dword_at(theirs, 0x3C) ||
        word_at(ours, 0x40) != word_at(theirs, 0x40)) {
        return 0;
    }
    if ((flags & 1UL) != 0) {
        at_ours += 2 + word_at(ours, at_ours);
        at_theirs += 2 + word_at(theirs, at_theirs);
    }
    if ((flags & 2UL) != 0) {
        if (at_ours + 0x1C > got_ours || at_theirs + 0x1C > got_theirs ||
            !same_text_any_case((const char *) ours + at_ours + dword_at(ours, at_ours + 0x10),
                                (const char *) theirs + at_theirs +
                                    dword_at(theirs, at_theirs + 0x10))) {
            return 0;
        }
        at_ours += dword_at(ours, at_ours);
        at_theirs += dword_at(theirs, at_theirs);
    }
    for (unsigned long bit = 4; bit <= 0x40; bit <<= 1) {
        unsigned long length;

        if ((flags & bit) == 0) {
            continue;
        }
        length = word_at(theirs, at_theirs);
        if (at_ours + 2 + length > got_ours || at_theirs + 2 + length > got_theirs ||
            word_at(ours, at_ours) != length ||
            !app_bytes_equal(ours + at_ours + 2, theirs + at_theirs + 2, length)) {
            return 0;
        }
        at_ours += 2 + length;
        at_theirs += 2 + length;
    }

    return at_ours == got_ours && at_theirs == got_theirs;
}

static int same_right(const Line *line)
{
    unsigned long got_ours = read_all(line->field[1], ours, sizeof(ours));
    unsigned long got_theirs = read_all(line->field[2], theirs, sizeof(theirs));

    return got_ours != (unsigned long) -1 && got_ours == got_theirs &&
           app_bytes_equal(ours, theirs, got_ours);
}

static int empty_right(const Line *line)
{
    static char pattern[300];
    FIND_DATA found;
    unsigned long length = app_strlen(line->field[1]);
    void *search;
    int empty = 1;

    if (length + 3 > sizeof(pattern)) {
        return 0;
    }
    app_fill(pattern, 0, sizeof(pattern));
    for (unsigned long index = 0; index < length; index++) {
        pattern[index] = line->field[1][index];
    }
    pattern[length] = '\\';
    pattern[length + 1] = '*';
    search = FindFirstFileA(pattern, &found);
    if (search == INVALID_HANDLE) {
        return 1;
    }
    do {
        if (!app_text_equal(found.cFileName, ".") && !app_text_equal(found.cFileName, "..")) {
            empty = 0;
        }
    } while (empty && FindNextFileA(search, &found));
    FindClose(search);

    return empty;
}

/* What the checks file asks once the install has ended: the APP_INSTALL_ bits that hold. */
static unsigned long checked(char *text)
{
    unsigned long bits = APP_INSTALL_FILES | APP_INSTALL_KEYS | APP_INSTALL_VALUES |
                         APP_INSTALL_LINKS | APP_INSTALL_SAME | APP_INSTALL_EMPTY;
    Line line;

    while (next_line(&text, &line)) {
        const char *kind = line.field[0];

        if (app_text_equal(kind, "file") && line.count >= 4 && !file_right(&line)) {
            say_failed("file", &line);
            bits &= ~APP_INSTALL_FILES;
        } else if (app_text_equal(kind, "key") && line.count >= 3 && !key_right(&line)) {
            say_failed("key", &line);
            bits &= ~APP_INSTALL_KEYS;
        } else if (app_text_equal(kind, "value") && line.count >= 5 && !value_right(&line)) {
            say_failed("value", &line);
            bits &= ~APP_INSTALL_VALUES;
        } else if (app_text_equal(kind, "link") && line.count >= 3 && !link_right(&line)) {
            say_failed("link", &line);
            bits &= ~APP_INSTALL_LINKS;
        } else if (app_text_equal(kind, "same") && line.count >= 3 && !same_right(&line)) {
            say_failed("same", &line);
            bits &= ~APP_INSTALL_SAME;
        } else if (app_text_equal(kind, "empty") && line.count >= 2 && !empty_right(&line)) {
            say_failed("empty", &line);
            bits &= ~APP_INSTALL_EMPTY;
        }
    }

    return bits;
}

/* The command line past the program's own name, or NULL when nothing follows it. */
static const char *argument_of(const char *line)
{
    if (*line == '"') {
        for (line++; *line != '\0' && *line != '"'; line++) {
        }
        if (*line == '"') {
            line++;
        }
    } else {
        for (; *line != '\0' && *line != ' '; line++) {
        }
    }
    while (*line == ' ') {
        line++;
    }

    return *line != '\0' ? line : 0;
}

void mainCRTStartup(void)
{
    static char name[300];
    static char copy[CHECKS_ROOM];
    static char command[300];
    STARTUPINFOA startup;
    PROCESS_INFORMATION installer;
    unsigned long checks = 0;
    unsigned long got = 0;
    char *at = copy;
    Line line;
    const char *directory = 0;
    unsigned long start;
    const char *argument = argument_of(GetCommandLineA());

    app_fill(name, 0, sizeof(name));
    if (argument != 0) {
        for (got = 0; argument[got] != '\0' && got + 1 < sizeof(name); got++) {
            name[got] = argument[got];
        }
    } else if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), name, sizeof(name) - 1, &got, 0)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    for (unsigned long index = 0; index < got; index++) {
        if (name[index] == '\r' || name[index] == '\n') {
            name[index] = '\0';
        }
    }
    got = read_all(name, checks_text, sizeof(checks_text) - 1);
    if (got == (unsigned long) -1) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    /* A file that fills the room may go on past it, and the lines past it would pass unread. */
    if (got == sizeof(checks_text) - 1) {
        say("WATCH: no room for all of ");
        say(name);
        say("\n");
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    checks_text[got] = '\0';
    app_fill(copy, 0, sizeof(copy));
    for (unsigned long index = 0; index <= got; index++) {
        copy[index] = checks_text[index];
    }
    app_fill(command, 0, sizeof(command));
    while (next_line(&at, &line)) {
        if (app_text_equal(line.field[0], "start") && line.count >= 3) {
            for (unsigned long index = 0;
                 line.field[1][index] != '\0' && index + 1 < sizeof(command); index++) {
                command[index] = line.field[1][index];
            }
            directory = line.field[2];
        } else if (app_text_equal(line.field[0], "close") && line.count >= 2) {
            close_title = line.field[1];
        } else if (app_text_equal(line.field[0], "answer") && line.count >= 3 &&
                   answers_count < ANSWERS_MOST) {
            answers[answers_count].title = line.field[1];
            answers[answers_count].label = line.field[2];
            answers_count++;
        } else if (app_text_equal(line.field[0], "wait") && line.count >= 2) {
            watch_time = (unsigned long) number(line.field[1]) * 1000UL;
        }
    }

    if (command[0] == '\0') {
        ExitProcess(APP_CHECKS_STATUS(checked(checks_text)));
    }
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, directory, &startup, &installer)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    checks |= APP_INSTALL_STARTED;

    /*
     * The installer may end before the window to close shows: its last box
     * sits behind WordPad on Windows 95, and here it can be answered while
     * WordPad is still converting the README.
     */
    start = GetTickCount();
    while (GetTickCount() - start < watch_time) {
        int ended = WaitForSingleObject(installer.hProcess, POLL) == WAIT_OBJECT_0;

        if (ended && (close_title == 0 || closed)) {
            break;
        }
        if (ended) {
            Sleep(POLL);
        }
        (void) EnumWindows(answer, 0);
    }
    if (WaitForSingleObject(installer.hProcess, 0) == WAIT_OBJECT_0) {
        checks |= APP_INSTALL_ENDED;
    }
    CloseHandle(installer.hThread);
    CloseHandle(installer.hProcess);
    if (answered_count >= LEAST_BOXES) {
        checks |= APP_INSTALL_BOXES;
    }
    if (closed) {
        checks |= APP_INSTALL_README;
    }
    /* What is left once every window it opened is gone. */
    Sleep(2000);
    checks |= checked(checks_text);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
