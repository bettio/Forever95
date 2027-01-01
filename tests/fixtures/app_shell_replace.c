/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What SHFileOperationA does to a file that is in the way of a copy, a move or a
 * rename (Q138OVER), and to the one that comes: when it is not there, or in use;
 * when both are one file, written in two ways; a folder onto a file, and into
 * itself; several at once; into folders that are there and into some that are to
 * be made; with no question, and the first of them with one that is answered Yes.
 * A line for each call says the answer, fAnyOperationsAborted, and what is where
 * after it, each file by the letter it holds (app_tree.h).
 *
 * Windows 95 prints the same lines for 178 of the 225 calls. The others are:
 * - those where it loses a file, or makes a folder within itself as deep as a
 *   path may be: a move with the source held, and onto the file's own name in
 *   other letters, with a dot or a blank at its end, or by a folder's short name.
 *   Here they are one file, 113, as they are there by any other way to write it;
 * - what is not built: patterns, in either name, a folder's copy, and the
 *   question about a read-only file that moves;
 * - "C:/root.txt", which it reads as a path from the current folder, a name
 *   without a drive, a folder's name with a '\' at the end that it makes before
 *   it fails, and a drive that is not there. Nothing is lost there or here.
 *
 * Its words: "full", what becomes of the file in the way, and of the one that
 * comes, on a disk that is full before the copy is at its end; "across", the same
 * onto a second drive, D:, which Windows 95 was not asked about; "loud", without
 * FOF_SILENT, so that an error's box has an owner; "no", with that answer;
 * "words", the boxes' texts; "errors", the last error; "folders", from the cases
 * on with a folder in them.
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
IMPORTED int __stdcall CopyFileA(const char *from, const char *to, int only_new);
IMPORTED DWORD __stdcall SetFilePointer(void *file, long offset, long *high, DWORD from);
IMPORTED int __stdcall SetEndOfFile(void *file);
IMPORTED DWORD __stdcall GetFileSize(void *file, DWORD *high);
IMPORTED int __stdcall GetDiskFreeSpaceA(const char *root, DWORD *sectors, DWORD *bytes,
                                         DWORD *free_clusters, DWORD *clusters);

#define FO_MOVE 1U
#define FO_COPY 2U
#define FO_RENAME 4U
#define FOF_MULTIDESTFILES 0x0001U
#define FOF_SILENT 0x0004U
#define FOF_RENAMEONCOLLISION 0x0008U
#define FOF_NOCONFIRMATION 0x0010U
#define FOF_NOCONFIRMMKDIR 0x0200U
/* In a case's flags alone: the call is to ask before it makes a folder. */
#define ASKS_FOR_FOLDERS 0x10000U

typedef struct
{
    const char *from;
    const char *to;
    UINT flags;
    /* A file that is open for nobody else meanwhile; one that is read-only. */
    const char *held;
    const char *read_only;
} OverCase;

/* The first of the cases, which are asked about with the question too. */
#define ASKED_TOO 9U

static const OverCase cases[] = {
    /* What comes takes the place of what is there, or cannot. */
    {"C:\\ROOT.TXT\0", "C:\\OTHER\\KEEP.TXT\0", 0, 0, 0},
    {"C:\\NONE.TXT\0", "C:\\OTHER\\KEEP.TXT\0", 0, 0, 0},
    {"C:\\NONE\\ONE.TXT\0", "C:\\OTHER\\KEEP.TXT\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\OTHER\\KEEP.TXT\0", 0, "C:\\ROOT.TXT", 0},
    {"C:\\ROOT.TXT\0", "C:\\OTHER\\KEEP.TXT\0", 0, "C:\\OTHER\\KEEP.TXT", 0},
    {"C:\\ROOT.TXT\0", "C:\\OTHER\\KEEP.TXT\0", 0, 0, "C:\\OTHER\\KEEP.TXT"},
    {"C:\\ROOT.TXT\0", "C:\\OTHER\\KEEP.TXT\0", 0, 0, "C:\\ROOT.TXT"},
    {"C:\\FO\0", "C:\\OTHER\\KEEP.TXT\0", 0, 0, 0},
    {"C:\\FO\\*.*\0", "C:\\OTHER\\KEEP.TXT\0", 0, 0, 0},
    /* One file, written in two ways. */
    {"C:\\ROOT.TXT\0", "C:\\ROOT.TXT\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\\\ROOT.TXT\0", 0, 0, 0},
    {"C:\\\\ROOT.TXT\0", "C:\\ROOT.TXT\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:/root.txt\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\OTHER\\..\\ROOT.TXT\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\ROOT.TXT.\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\ROOT.TXT \0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "ROOT.TXT\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\\0", 0, 0, 0},
    {"C:\\OTHER\\KEEP.TXT\0", "C:\\OTHER\\\\KEEP.TXT\0", 0, 0, 0},
    {"C:\\Long Folder\\A Long Name.txt\0", "C:\\LONGFO~1\\ALONGN~1.TXT\0", 0, 0, 0},
    /* Its own name in other letters. */
    {"C:\\ROOT.TXT\0", "C:\\root.txt\0", 0, 0, 0},
    {"C:\\FO\0", "C:\\fo\0", 0, 0, 0},
    {"C:\\Long Folder\0", "C:\\LONGFO~1\0", 0, 0, 0},
    /* Into a folder. */
    {"C:\\ROOT.TXT\0", "C:\\OTHER\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\OTHER\\\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\\\OTHER\0", 0, 0, 0},
    {"C:\\ROOT.TXT\\\0", "C:\\OTHER\0", 0, 0, 0},
    {"C:\\\\ROOT.TXT\0", "C:\\OTHER\0", 0, 0, 0},
    {"ROOT.TXT\0", "OTHER\0", 0, 0, 0},
    {"C:\\FO\\ONE.TXT\0C:\\ROOT.TXT\0", "C:\\OTHER\0", 0, 0, 0},
    {"C:\\NONE.TXT\0C:\\ROOT.TXT\0", "C:\\OTHER\0", 0, 0, 0},
    {"C:\\FO\\*.*\0", "C:\\OTHER\0", 0, 0, 0},
    /* Several onto one name, which is no folder. */
    {"C:\\FO\\ONE.TXT\0C:\\ROOT.TXT\0", "C:\\OTHER\\KEEP.TXT\0", 0, 0, 0},
    {"C:\\FO\\ONE.TXT\0C:\\ROOT.TXT\0", "C:\\NEW\0", 0, 0, 0},
    {"C:\\FO\\ONE.TXT\0C:\\ROOT.TXT\0", "C:\\OTHER\\KEEP.TXT\0C:\\NEW.TXT\0", FOF_MULTIDESTFILES,
     0, 0},
    {"C:\\FO\\ONE.TXT\0C:\\ROOT.TXT\0", "C:\\NEW.TXT\0", FOF_MULTIDESTFILES, 0, 0},
    {"C:\\FO\\ONE.TXT\0C:\\ROOT.TXT\0", "C:\\NEW.TXT\0C:\\OTHER\\KEEP.TXT\0", 0, 0, 0},
    {"C:\\FO\\ONE.TXT\0C:\\ROOT.TXT\0", "C:\\NEW.TXT\0C:\\NEW.TXT\0", FOF_MULTIDESTFILES, 0,
     0},
    {"C:\\ROOT.TXT\0", "C:\\OTHER\0", FOF_MULTIDESTFILES, 0, 0},
    {"C:\\ROOT.TXT\0C:\\FO\\ONE.TXT\0", "C:\\OTHER\0C:\\OTHER\0", FOF_MULTIDESTFILES, 0, 0},
    {"C:\\ROOT.TXT\0C:\\FO\\ONE.TXT\0", "C:\\NEW\\NEW.TXT\0C:\\NEW\\NEW2.TXT\0",
     FOF_MULTIDESTFILES, 0, 0},
    {"C:\\ROOT.TXT\0C:\\ROOT.TXT\0", "C:\\OTHER\0", 0, 0, 0},
    {"C:\\FO\\ONE.TXT\0C:\\FO\\ONE.TXT\0", "C:\\NEW\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0C:\\NONE.TXT\0C:\\FO\\ONE.TXT\0", "C:\\OTHER\0", 0, 0, 0},
    {"C:\\FO\\ONE.TXT\0C:\\ROOT.TXT\0", "C:\\OTHER\0", 0, "C:\\FO\\ONE.TXT", 0},
    /* Folders. */
    {"C:\\FO\0", "C:\\OTHER\0", 0, 0, 0},
    {"C:\\FO\0", "C:\\NEW\0", 0, 0, 0},
    {"C:\\FO\0", "C:\\FO\0", 0, 0, 0},
    {"C:\\FO\0", "C:\\FO\\SUB\0", 0, 0, 0},
    {"C:\\FO\0", "C:\\FO\\NEW\0", 0, 0, 0},
    {"C:\\FO\\SUB\0", "C:\\FO\0", 0, 0, 0},
    /* Where a folder has to be made first. */
    {"C:\\ROOT.TXT\0", "C:\\NEW\\\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\NONE\\DEEP\\NEW.TXT\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\NONE\\NEW.TXT\0", ASKS_FOR_FOLDERS, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\NONE\\DEEP\\NEW.TXT\0", ASKS_FOR_FOLDERS, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\NEW\\\0", ASKS_FOR_FOLDERS, 0, 0},
    {"C:\\FO\\ONE.TXT\0C:\\ROOT.TXT\0", "C:\\NEW\0", ASKS_FOR_FOLDERS, 0, 0},
    {"C:\\FO\\ONE.TXT\0C:\\ROOT.TXT\0", "C:\\NONE\\NEW\0", ASKS_FOR_FOLDERS, 0, 0},
    {"C:\\NONE.TXT\0", "C:\\NEW\\NEW.TXT\0", ASKS_FOR_FOLDERS, 0, 0},
    {"C:\\FO\\ONE.TXT\0C:\\NONE.TXT\0", "C:\\NEW\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\FO\\ONE.TXT\\NEW.TXT\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "Q:\\NEW.TXT\0", 0, 0, 0},
    /* Where nothing can go. */
    {"C:\\ROOT.TXT\0", "C:\\NONE\\NEW.TXT\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\NEW\tX\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\OTHER\\KEEP.TXT\n\0", 0, 0, 0},
    {"C:\\ROOT.TXT\n\0", "C:\\OTHER\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\OTHER\\K*.TXT\0", 0, 0, 0},
    /* A name of its own for what comes. */
    {"C:\\ROOT.TXT\0", "C:\\OTHER\\KEEP.TXT\0", FOF_RENAMEONCOLLISION, 0, 0},
    {"C:\\ROOT.TXT\0", "C:\\\\ROOT.TXT\0", FOF_RENAMEONCOLLISION, 0, 0},
};

#define CASES (sizeof(cases) / sizeof(cases[0]))

/* To another drive, where a file is copied and, for a move, deleted after; D:\THERE.TXT holds 'T'. */
static const OverCase across[] = {
    {"C:\\ROOT.TXT\0", "D:\\THERE.TXT\0", 0, 0, 0},
    {"C:\\NONE.TXT\0", "D:\\THERE.TXT\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "D:\\THERE.TXT\0", 0, "C:\\ROOT.TXT", 0},
    {"C:\\ROOT.TXT\0", "D:\\THERE.TXT\0", 0, "D:\\THERE.TXT", 0},
    {"C:\\ROOT.TXT\0", "D:\\THERE.TXT\0", 0, 0, "D:\\THERE.TXT"},
    {"C:\\ROOT.TXT\0", "D:\\THERE.TXT\0", 0, "D:\\THERE.TXT", "D:\\THERE.TXT"},
    {"C:\\ROOT.TXT\0", "D:\\THERE.TXT\0", 0, 0, "C:\\ROOT.TXT"},
    {"C:\\ROOT.TXT\0", "D:\\THERE.TXT\0", FOF_RENAMEONCOLLISION, 0, 0},
    {"C:\\FO\\ONE.TXT\0C:\\ROOT.TXT\0", "D:\\NEW\0", 0, 0, 0},
    {"C:\\FO\\ONE.TXT\0C:\\ROOT.TXT\0", "D:\\THERE.TXT\0", 0, 0, 0},
    {"C:\\ROOT.TXT\0", "D:\\NONE\\NEW.TXT\0", 0, 0, 0},
    {"C:\\FO\0", "D:\\NEW\0", 0, 0, 0},
    {"C:\\FO\0", "D:\\THERE.TXT\0", 0, 0, 0},
};

/* The first of those with a folder in them, to begin with by the word "folders". */
#define FOLDERS_FROM 51U

/* A second drive's own, where there is one: it holds nothing but what these calls put there. */
static int has_second;

static void make_second(void)
{
    each_other("D:\\", 1);
    write_letter("D:\\THERE.TXT", 'T');
}

/* The call of a case over what is there, and what came of it. */
static void ask_on(const OverCase *one, const char *way, UINT function, UINT flags)
{
    SHFILEOPSTRUCTA operation;
    void *held = NO_HANDLE;
    DWORD error;
    int answer;

    if (one->read_only != 0) {
        SetFileAttributesA(one->read_only, FILE_ATTRIBUTE_READONLY);
    }
    if (one->held != 0) {
        held = CreateFileA(one->held, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
    }
    operation.hwnd = 0;
    operation.wFunc = function;
    operation.pFrom = one->from;
    operation.pTo = one->to;
    operation.fFlags = (unsigned short) (one->flags | flags |
                                         ((one->flags & ASKS_FOR_FOLDERS) != 0 ? 0
                                                                               : FOF_NOCONFIRMMKDIR) |
                                         (is_told("loud") ? 0 : FOF_SILENT));
    operation.fAnyOperationsAborted = 7;
    operation.hNameMappings = 0;
    operation.lpszProgressTitle = 0;
    watch_begin();
    SetLastError(77);
    answer = SHFileOperationA(&operation);
    error = GetLastError();
    watch_end();
    if (held != NO_HANDLE) {
        CloseHandle(held);
    }

    put("=");
    put(way);
    put(one->flags == FOF_RENAMEONCOLLISION ? " renamed "
        : one->flags == FOF_MULTIDESTFILES  ? " each "
        : one->flags == ASKS_FOR_FOLDERS    ? " asking "
                                            : " ");
    put_names(one->from);
    put(" to ");
    put_names(one->to);
    if (one->held != 0) {
        put(" held ");
        put(one->held + 3);
    }
    if (one->read_only != 0) {
        put(" read-only ");
        put(one->read_only + 3);
    }
    say_line();
    put("=  ");
    put_number((DWORD) answer);
    put(" ");
    put_number((DWORD) operation.fAnyOperationsAborted);
    if (is_told("errors")) {
        put(" error ");
        put_number(error);
    }
    put_tree();
    if (has_second) {
        put(" D:");
        each_other("D:\\", 0);
    }
    put(watched.boxes);
    say_line();
}

static void ask(const OverCase *one, const char *way, UINT function, UINT flags)
{
    make_tree();
    if (has_second) {
        make_second();
    }
    ask_on(one, way, function, flags);
}

/* What comes onto a disk with room for a third of it. */
#define COMING "C:\\NEW"
#define COMING_BYTES 0x60000UL
#define ROOM_LEFT 0x20000UL
#define FILLERS 8

static char filler_name[] = "C:\\FILL0";

static DWORD room_in_kilobytes(void)
{
    char drive[4] = {filler_name[0], ':', '\\', '\0'};
    DWORD sectors = 0;
    DWORD bytes = 0;
    DWORD clusters = 0;
    DWORD all;

    GetDiskFreeSpaceA(drive, &sectors, &bytes, &clusters, &all);

    return sectors * bytes / 512 * clusters / 2;
}

/* A file as long as it is asked to be, its bytes whatever the disk had there. */
static int make_long(const char *name, DWORD size)
{
    void *file = CreateFileA(name, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    int made = file != NO_HANDLE && SetFilePointer(file, (long) size, 0, 0) == size &&
               SetEndOfFile(file);

    if (file != NO_HANDLE) {
        CloseHandle(file);
    }

    return made;
}

static void fill_disk(void)
{
    for (int number = 0; number < FILLERS; number++) {
        DWORD room = room_in_kilobytes();
        DWORD wanted = room - ROOM_LEFT / 1024;

        filler_name[app_strlen(filler_name) - 1] = (char) ('0' + number);
        if (room <= ROOM_LEFT / 1024) {
            return;
        }
        make_long(filler_name, (wanted < 0x100000UL ? wanted : 0x100000UL) * 1024);
    }
}

static void empty_disk(void)
{
    for (int number = 0; number < FILLERS; number++) {
        filler_name[app_strlen(filler_name) - 1] = (char) ('0' + number);
        DeleteFileA(filler_name);
    }
}

static void put_size(const char *name)
{
    void *file = CreateFileA(name, GENERIC_READ, SHARE_ALL, 0, OPEN_EXISTING, 0, 0);

    put(" ");
    put(name + 3);
    if (file == NO_HANDLE) {
        put(" gone");
        return;
    }
    put(" ");
    put_number(GetFileSize(file, 0));
    CloseHandle(file);
}

static void ask_full(const char *way, const char *to, UINT function, UINT flags)
{
    OverCase one = {COMING "\0", to, 0, 0, 0};
    DWORD error;
    int answer;

    make_tree();
    make_long(COMING, COMING_BYTES);
    fill_disk();
    if (function != 0) {
        ask_on(&one, way, function, flags);
    } else {
        SetLastError(77);
        answer = CopyFileA(COMING, to, 0);
        error = GetLastError();
        put("=");
        put(way);
        put(" \"");
        put(to);
        put("\": ");
        put_number((DWORD) answer);
        put(" ");
        put_number(error);
        put_tree();
        say_line();
    }
    put("=  sizes:");
    put_size(COMING);
    put_size(to);
    say_line();
    empty_disk();
    DeleteFileA("C:\\OTHER\\FRESH.TXT");
    DeleteFileA("D:\\FRESH.TXT");
}

static void ask_all_full(void)
{
    static const char over[] = "C:\\OTHER\\KEEP.TXT\0";
    static const char fresh[] = "C:\\OTHER\\FRESH.TXT\0";

    ask_full("CopyFileA", over, 0, 0);
    ask_full("CopyFileA", fresh, 0, 0);
    ask_full("full copy", over, FO_COPY, FOF_NOCONFIRMATION);
    ask_full("full copy asked", over, FO_COPY, 0);
    ask_full("full copy", fresh, FO_COPY, FOF_NOCONFIRMATION);
    ask_full("full move", over, FO_MOVE, FOF_NOCONFIRMATION);
}

/*
 * Onto a file that is read-only, on a drive with not a cluster left for another
 * one beside it: it is written over where it is.
 */
static void ask_in_place(void)
{
    static const OverCase one = {"C:\\ROOT.TXT\0", "D:\\THERE.TXT\0", 0, 0, "D:\\THERE.TXT"};
    static const char block[512];
    void *rest;
    DWORD done = sizeof(block);

    make_second();
    fill_disk();
    rest = CreateFileA("D:\\REST", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    while (done == sizeof(block)) {
        done = 0;
        WriteFile(rest, block, sizeof(block), &done, 0);
    }
    CloseHandle(rest);
    make_tree();
    ask_on(&one, "in place copy", FO_COPY, FOF_NOCONFIRMATION);
    make_tree();
    write_letter("D:\\THERE.TXT", 'T');
    ask_on(&one, "in place move", FO_MOVE, FOF_NOCONFIRMATION);
    DeleteFileA("D:\\REST");
    empty_disk();
}

/* The same onto another drive, and onto one that is full. */
static void ask_all_across(void)
{
    static const char over[] = "D:\\THERE.TXT\0";
    static const char fresh[] = "D:\\FRESH.TXT\0";

    has_second = 1;
    for (DWORD number = 0; number < sizeof(across) / sizeof(across[0]); number++) {
        ask(&across[number], "copy", FO_COPY, FOF_NOCONFIRMATION);
        ask(&across[number], "move", FO_MOVE, FOF_NOCONFIRMATION);
    }
    filler_name[0] = 'D';
    make_second();
    ask_full("CopyFileA", over, 0, 0);
    ask_full("full copy", over, FO_COPY, FOF_NOCONFIRMATION);
    ask_full("full copy", fresh, FO_COPY, FOF_NOCONFIRMATION);
    ask_full("full move", over, FO_MOVE, FOF_NOCONFIRMATION);
    ask_in_place();
}

void mainCRTStartup(void)
{
    watch_start(is_told("no") ? IDNO : IDYES);
    if (is_told("full")) {
        ask_all_full();
        ExitProcess(0);
    }
    if (is_told("across")) {
        ask_all_across();
        ExitProcess(0);
    }
    for (DWORD number = is_told("folders") ? FOLDERS_FROM : 0; number < CASES; number++) {
        ask(&cases[number], "copy", FO_COPY, FOF_NOCONFIRMATION);
        ask(&cases[number], "move", FO_MOVE, FOF_NOCONFIRMATION);
        ask(&cases[number], "rename", FO_RENAME, FOF_NOCONFIRMATION);
    }
    for (DWORD number = 0; number < ASKED_TOO; number++) {
        ask(&cases[number], "asked copy", FO_COPY, 0);
        ask(&cases[number], "asked move", FO_MOVE, 0);
    }

    ExitProcess(0);
}
