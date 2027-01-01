/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What SHFileOperationA deletes by every way to write a name (Q138NAME): into
 * the Recycle Bin, for good, and with its question, answered No. A line for each
 * call says the answer, fAnyOperationsAborted, what is left of a small tree with
 * things beside what was named (app_tree.h), what came into the bin, and the
 * boxes that were shown.
 *
 * Windows 95 prints the same lines for 270 of the 303 calls. The others are:
 * - a name without a drive, by which it deletes for good whatever the call says
 *   of an undo; here it goes into the bin when the call allows one;
 * - names of dots alone, which are refused here before anything is touched, and
 *   "C:SUB\..", by which it deletes the folder's neighbours too;
 * - a drive that is not there, for which it answers 0.
 *
 * Its words: "wild" asks for patterns, "roots" for a drive's root, answered No,
 * and "wipe" with a digit, or "wipe all", for that root in earnest, asked nothing:
 * for a machine that is thrown away after. Windows 95 follows the patterns, and
 * empties the root that is written "C:\" or "\"; here neither is done. "words"
 * says the boxes' texts too, "errors" the last error, "records" the paths the bin
 * has noted.
 */

#include "app_box_watch.h"

typedef struct __attribute__((packed))
{
    void *hwnd;
    UINT wFunc;
    const char *pFrom;
    const char *pTo;
    unsigned short fFlags;
    int fAnyOperationsAborted;
    void *hNameMappings;
    const char *lpszProgressTitle;
} SHFILEOPSTRUCTA;

IMPORTED int __stdcall SHFileOperationA(SHFILEOPSTRUCTA *operation);

#define FO_DELETE 3U
#define FOF_SILENT 0x0004U
#define FOF_NOCONFIRMATION 0x0010U
#define FOF_ALLOWUNDO 0x0040U

typedef struct
{
    const char *from;
    const char *folder;
} NameCase;

static const char root[] = "C:\\";

static const NameCase cases[] = {
    /* Its separators. */
    {"C:\\FO\0", root},
    {"C:\\FO\\\0", root},
    {"C:\\FO\\\\\0", root},
    {"C:\\\\FO\0", root},
    {"C:\\\\\\FO\0", root},
    {"C:\\FO\\\\SUB\0", root},
    {"C:\\FO\\\\\\SUB\0", root},
    {"C:\\FO\\SUB\\\0", root},
    {"C:\\FO\\SUB\\\\TWO.TXT\0", root},
    {"C:/FO\0", root},
    {"C:/FO/\0", root},
    {"C://FO\0", root},
    {"C:\\FO/SUB\0", root},
    {"C:\\FO/\\SUB\0", root},
    {"C:\\ROOT.TXT\0", root},
    {"C:\\ROOT.TXT\\\0", root},
    {"C:\\\\ROOT.TXT\0", root},
    {"C:\\ROOT.TXT\\.\0", root},
    {"C:\\ROOT.TXT\\NONE\0", root},
    /* Its letters, and its short name. */
    {"c:\\fo\0", root},
    {"C:\\fO\\oNE.tXT\0", root},
    {"C:\\LONG FOLDER\0", root},
    {"C:\\LONGFO~1\0", root},
    {"C:\\longfo~1\\alongn~1.txt\0", root},
    {"C:\\Long Folder\\ALONGN~1.TXT\0", root},
    /* From where the program is. */
    {"FO\0", root},
    {"FO\\\0", root},
    {"FO\\SUB\0", root},
    {"ROOT.TXT\0", root},
    {"SUB\0", "C:\\FO"},
    {"\\FO\0", root},
    {"\\FO\0", "C:\\OTHER"},
    {"\\FO\\SUB\0", "C:\\OTHER"},
    {"C:FO\0", root},
    {"C:SUB\0", "C:\\FO"},
    {".\0", "C:\\FO\\SUB"},
    {"..\0", "C:\\FO\\SUB"},
    {".\\TWO.TXT\0", "C:\\FO\\SUB"},
    {"..\\ONE.TXT\0", "C:\\FO\\SUB"},
    {"..\\..\\FO\0", "C:\\FO\\SUB"},
    {"..\\SUB\0", "C:\\FO\\SUB"},
    {"SUB\\..\0", "C:\\FO"},
    {"SUB\\.\0", "C:\\FO"},
    {"..\\.\0", "C:\\FO\\SUB"},
    {"..\\OTHER\0", "C:\\FO"},
    {"\\FO\\SUB\\..\0", root},
    {"\\FO\\.\0", root},
    {"C:SUB\\..\0", "C:\\FO"},
    {"C:..\0", "C:\\FO\\SUB"},
    {"C:\\FO\0", "C:\\FO"},
    {"C:\\FO\0", "C:\\FO\\SUB"},
    {"C:\\FO\\SUB\0", "C:\\FO\\SUB"},
    {"\\FO\0", "C:\\FO\\SUB"},
    {"C:\\FO\\ONE.TXT\0", "C:\\FO\\SUB"},
    {"C:\0", "C:\\FO\\SUB"},
    {"C:.\0", "C:\\FO\\SUB"},
    /* "." and ".." on the way. */
    {"C:\\FO\\.\0", root},
    {"C:\\FO\\SUB\\..\0", root},
    {"C:\\OTHER\\..\\FO\0", root},
    {"C:\\NONE\\..\\FO\0", root},
    {"C:\\.\\FO\0", root},
    {"C:\\..\\FO\0", root},
    {"C:\\FO\\.\\SUB\0", root},
    {"C:\\FO\\SUB\\TWO.TXT\\..\0", root},
    {"C:\\FO\\\\..\\OTHER\0", root},
    /* What a file system leaves out at a name's end, and what it does not. */
    {"C:\\FO.\0", root},
    {"C:\\FO..\0", root},
    {"C:\\FO \0", root},
    {"C:\\FO. \0", root},
    {"C:\\FO .\0", root},
    {"C:\\FO \\SUB\0", root},
    {"C:\\FO.\\SUB\0", root},
    {"C:\\ROOT.TXT.\0", root},
    {"C:\\ROOT.TXT \0", root},
    {" C:\\FO\0", root},
    {"\"C:\\FO\"\0", root},
    /* Nothing there. */
    {"C:\\NONE\0", root},
    {"C:\\NONE\\ONE.TXT\0", root},
    {"C:\\FO\\NONE.TXT\0", root},
    {"Q:\\FO\0", root},
    {"\0", root},
    /* What no name has in it. */
    {"C:\\FO\tSUB\0", root},
    {"C:\\FO\\\tSUB\0", root},
    {"C:\\FO\n\0", root},
    {"C:\\FO\001\0", root},
    {"C:\\ROOT.TXT\n\0", root},
    {"C:\\FO|\0", root},
    {"C:\\FO<\0", root},
    {"C:\\FO:X\0", root},
    /* Several. */
    {"C:\\FO\0C:\\FO\0", root},
    {"C:\\FO\0C:\\FO\\SUB\0", root},
    {"C:\\FO\\SUB\0C:\\FO\0", root},
    {"C:\\ROOT.TXT\0C:\\FO\0", root},
    {"C:\\FO\0C:\\ROOT.TXT\0", root},
    {"C:\\ROOT.TXT\0C:\\ROOT.TXT\0", root},
    {"C:\\NONE\0C:\\ROOT.TXT\0", root},
    {"C:\\FO\\SUB\0C:\\NONE\0C:\\ROOT.TXT\0", root},
    {"C:\\FO\\\0C:\\ROOT.TXT\0", root},
    {"C:\\\\FO\0C:\\ROOT.TXT\0", root},
    {"FO\0C:\\ROOT.TXT\0", root},
    {"C:\\FO\\ONE.TXT\0C:\\FO\\\\SUB\0", root},
};

/* Wildcards, which Windows 95 follows. */
static const NameCase wild[] = {
    {"C:\\FO\\*.*\0", root},
    {"C:\\FO\\*\0", root},
    {"C:\\FO\\*.TXT\0", root},
    {"C:\\FO\\S*\0", root},
    {"C:\\FO\\*.\0", root},
    {"C:\\FO\\O?E.TXT\0", root},
    {"C:\\F?\0", root},
    {"C:\\F?\\ONE.TXT\0", root},
    {"C:\\FO\\N*\0", root},
    {"*.*\0", "C:\\FO"},
    {"C:\\FO\\*.*\\\0", root},
};

/* A drive's root, which is never deleted here but with "wipe". */
static const NameCase roots[] = {
    {"C:\\\0", root},
    {"C:\\\\\0", root},
    {"C:\0", root},
    {"\\\0", root},
    {".\0", root},
    {"..\0", "C:\\FO"},
    {"C:\\.\0", root},
    {"C:\\..\0", root},
    {"C:\\FO\\..\0", root},
    {"C:\\FO\\..\\\0", root},
};

#define COUNT(table) (sizeof(table) / sizeof((table)[0]))

static int says_records;

/* The number in a name the bin gives on C:, one more than it: 0 for any other name. */
static DWORD bin_number(const char *name)
{
    DWORD number = 0;
    DWORD at = 2;

    if ((name[0] | 0x20) != 'd' || (name[1] | 0x20) != 'c') {
        return 0;
    }
    for (; name[at] >= '0' && name[at] <= '9'; at++) {
        number = number * 10 + (DWORD) (name[at] - '0');
    }

    return at > 2 && (name[at] == '\0' || name[at] == '.') ? number + 1 : 0;
}

/* The first number in the bin past @p after, its file's letter at @p letter; 0 past the last. */
static DWORD bin_next(DWORD after, char *letter)
{
    static WIN32_FIND_DATAA found;
    void *search = FindFirstFileA("C:\\RECYCLED\\D*.*", &found);
    DWORD next = 0;
    char path[300];

    if (search == NO_HANDLE) {
        return 0;
    }
    do {
        DWORD number = bin_number(found.cFileName);

        if (number > after && (next == 0 || number < next)) {
            next = number;
            join(path, "C:\\RECYCLED", found.cFileName);
        }
    } while (FindNextFileA(search, &found));
    FindClose(search);
    *letter = next != 0 ? letter_in(path) : '-';

    return next;
}

/* The last number in the bin. */
static DWORD bin_last(void)
{
    static WIN32_FIND_DATAA found;
    void *search = FindFirstFileA("C:\\RECYCLED\\D*.*", &found);
    DWORD last = 0;

    if (search == NO_HANDLE) {
        return 0;
    }
    do {
        DWORD number = bin_number(found.cFileName);

        last = number > last ? number : last;
    } while (FindNextFileA(search, &found));
    FindClose(search);

    return last;
}

static DWORD records_there(void)
{
    static WIN32_FIND_DATAA found;
    void *search = FindFirstFileA("C:\\RECYCLED\\INFO", &found);

    if (search == NO_HANDLE) {
        return 0;
    }
    FindClose(search);

    return (found.nFileSizeLow - 20) / 280;
}

/* The paths of the last @p count records, waited for: Windows 95 writes them a while later. */
static void say_records(DWORD before, DWORD count)
{
    static char record[280];
    DWORD wanted = before + count;
    DWORD done;
    void *file;

    for (int tries = 0; tries < 60 && records_there() < wanted; tries++) {
        Sleep(50);
    }
    file = CreateFileA("C:\\RECYCLED\\INFO", GENERIC_READ, SHARE_ALL, 0, OPEN_EXISTING, 0, 0);
    if (file == NO_HANDLE) {
        put("=  no record");
        say_line();
        return;
    }
    ReadFile(file, record, 20, &done, 0);
    for (DWORD number = 0;
         ReadFile(file, record, sizeof(record), &done, 0) && done == sizeof(record); number++) {
        if (number >= before) {
            put("=  noted ");
            put_name(record);
            say_line();
        }
    }
    CloseHandle(file);
}

static void ask(const NameCase *one, const char *way, UINT flags)
{
    SHFILEOPSTRUCTA operation;
    DWORD last;
    DWORD error;
    DWORD number;
    DWORD came = 0;
    DWORD records;
    char letter;
    int answer;

    make_tree();
    last = bin_last();
    records = records_there();
    SetCurrentDirectoryA(one->folder);
    operation.hwnd = 0;
    operation.wFunc = FO_DELETE;
    operation.pFrom = one->from;
    operation.pTo = 0;
    operation.fFlags = (unsigned short) flags;
    operation.fAnyOperationsAborted = 7;
    operation.hNameMappings = 0;
    operation.lpszProgressTitle = 0;
    watch_begin();
    SetLastError(77);
    answer = SHFileOperationA(&operation);
    error = GetLastError();
    watch_end();
    SetCurrentDirectoryA(root);

    put("=");
    put(way);
    put(" ");
    put_names(one->from);
    if (!app_text_equal(one->folder, root)) {
        put(" in ");
        put(one->folder);
    }
    put(": ");
    put_number((DWORD) answer);
    put(" ");
    put_number((DWORD) operation.fAnyOperationsAborted);
    if (is_told("errors")) {
        put(" error ");
        put_number(error);
    }
    put_tree();
    number = last;
    while ((number = bin_next(number, &letter)) != 0) {
        if (came++ == 0) {
            put(" bin ");
        }
        put_letter(letter);
    }
    put(watched.boxes);
    say_line();
    if (says_records && came != 0) {
        say_records(records, came);
    }
}

static void ask_all(const NameCase *table, DWORD count)
{
    for (DWORD number = 0; number < count; number++) {
        ask(&table[number], "bin", FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT);
        ask(&table[number], "good", FOF_NOCONFIRMATION | FOF_SILENT);
        ask(&table[number], "asked", FOF_ALLOWUNDO);
    }
}

void mainCRTStartup(void)
{
    char wipe[] = "wipe0";

    says_records = is_told("records");
    watch_start(IDNO);
    for (DWORD number = 0; number < COUNT(roots); number++) {
        wipe[4] = (char) ('0' + number);
        if (is_told(wipe) || is_told("wipe all")) {
            ask(&roots[number], "good", FOF_NOCONFIRMATION | FOF_SILENT);
        }
        if (is_told("roots")) {
            ask(&roots[number], "asked", FOF_ALLOWUNDO);
            ask(&roots[number], "asked good", 0);
        }
    }
    if (is_told("wild")) {
        ask_all(wild, COUNT(wild));
    }
    if (!is_told("wipe") && !is_told("roots") && !is_told("wild")) {
        ask_all(cases, COUNT(cases));
    }

    ExitProcess(0);
}
