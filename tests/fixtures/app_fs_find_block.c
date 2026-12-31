/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Which bytes of a program's block FindFirstFileA and FindNextFileA write, for
 * what they find and for what they do not, and what they say of a block or a
 * name that the program's memory cuts short. Each call is made over two
 * fillings: a byte is written where one of them is gone. Windows 95 prints the
 * same lines.
 */

#include "app_support.h"

__declspec(dllimport) void *__stdcall FindFirstFileA(const char *lpFileName, void *lpFindFileData);
__declspec(dllimport) int __stdcall FindNextFileA(void *hFindFile, void *lpFindFileData);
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
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define PAGE_READWRITE 4UL
#define PAGE_SIZE 0x1000UL

/* A WIN32_FIND_DATAA, with room on both sides to see what is written past it. */
#define BLOCK_SIZE 320U
#define BESIDE 32U
#define NAME_AT 44U
#define ROOM (BESIDE + BLOCK_SIZE + BESIDE)

/* A last error no call here sets, to see it kept. */
#define KEPT 4660UL

#define FOLDER "C:\\FINDS"

static unsigned char rooms[2][ROOM];
static const unsigned char fillings[2] = {0xCC, 0x55};

static void say(const char *text)
{
    app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), text);
}

static void say_number(unsigned long number)
{
    char digits[11];

    app_dec(number, digits);
    say(digits);
}

static unsigned char *block_of(unsigned int room)
{
    return &rooms[room][BESIDE];
}

static void fill(unsigned int room)
{
    app_fill(rooms[room], fillings[room], ROOM);
    SetLastError(KEPT);
}

static void say_answer(const char *what, int found)
{
    unsigned long error = GetLastError();

    say(what);
    say(found ? ": found" : ": none");
    if (error != KEPT) {
        say(", error ");
        say_number(error);
    }
}

/* From where to where the block was written, and whether its reserved words are 0 then. */
static void say_written(void)
{
    static const unsigned char none[8];
    unsigned int index;
    unsigned int from = ROOM;

    say(", wrote");
    for (index = 0; index <= ROOM; index++) {
        int written = index < ROOM &&
                      (rooms[0][index] != fillings[0] || rooms[1][index] != fillings[1]);

        if (written && from == ROOM) {
            from = index;
        } else if (!written && from != ROOM) {
            say(" ");
            say_number(from - BESIDE);
            say("-");
            say_number(index - 1 - BESIDE);
            from = ROOM;
        }
    }
    say(app_bytes_equal(block_of(0) + 36, none, sizeof(none)) ? ", reserved 0\r\n" : "\r\n");
}

static void *first(const char *what, const char *pattern)
{
    void *find;

    fill(0);
    find = FindFirstFileA(pattern, block_of(0));
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
    }
    fill(1);
    find = FindFirstFileA(pattern, block_of(1));
    say_answer(what, find != INVALID_HANDLE_VALUE);
    say_written();

    return find;
}

static void only_first(const char *what, const char *pattern)
{
    void *find = first(what, pattern);

    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
    }
}

/* The next of two searches that have come as far. */
static int next(const char *what, void *one, void *other)
{
    int found;

    fill(0);
    (void) FindNextFileA(one, block_of(0));
    fill(1);
    found = FindNextFileA(other, block_of(1));
    say_answer(what, found);
    if (found) {
        say(" ");
        say((const char *) block_of(1) + NAME_AT);
    }
    say_written();

    return found;
}

/* A block of @p size bytes at the end of the memory, or none at all; how much of it was written. */
static void cut_short(const char *what, unsigned char *end, unsigned long size, void *find)
{
    unsigned char *block = size != 0 ? end - size : 0;
    void *found;

    app_fill(end - PAGE_SIZE, fillings[0], PAGE_SIZE);
    SetLastError(KEPT);
    if (find != 0) {
        say_answer(what, FindNextFileA(find, block));
    } else {
        found = FindFirstFileA(FOLDER "\\SHORT.TXT", block);
        say_answer(what, found != INVALID_HANDLE_VALUE);
        if (found != INVALID_HANDLE_VALUE) {
            FindClose(found);
        }
    }
    say(app_all_bytes_are(end - PAGE_SIZE, fillings[0], PAGE_SIZE) ? ", wrote nothing\r\n"
                                                                    : ", wrote\r\n");
}

static void make(const char *name)
{
    CloseHandle(CreateFileA(name, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0));
}

static void finds(void)
{
    void *one;
    void *other;

    only_first("one letter", FOLDER "\\A");
    only_first("short", FOLDER "\\SHORT.TXT");
    only_first("long", FOLDER "\\long file name.text");
    only_first("a folder", FOLDER);
    one = first("all", FOLDER "\\*");
    other = FindFirstFileA(FOLDER "\\*", block_of(0));
    while (next("next", one, other)) {
    }
    next("past the end again", one, other);
    FindClose(one);
    FindClose(other);
    next("closed", one, other);
    next("no handle", 0, 0);
    one = first("a device", FOLDER "\\NUL");
    next("next", one, one);
    FindClose(one);
}

static void finds_nothing(void)
{
    static char longest[400];
    unsigned int index;

    only_first("nobody", FOLDER "\\NOBODY.XYZ");
    only_first("nobody, by a pattern", FOLDER "\\*.XYZ");
    only_first("no folder", "C:\\NODIR\\*");
    only_first("the root", "C:\\");
    only_first("no name", "");
    only_first("a device in no form it has", "NUL:");
    for (index = 0; index < 380; index++) {
        longest[index] = index < 9 ? FOLDER "\\"[index] : 'x';
    }
    only_first("380 letters", longest);
    only_first("NULL", 0);
}

static void memory_ends(void)
{
    static const char name[] = FOLDER "\\SHORT.TXT";
    unsigned char *end = VirtualAlloc(0, 2 * PAGE_SIZE, MEM_RESERVE, PAGE_READWRITE);
    void *find = FindFirstFileA(FOLDER "\\*", block_of(0));
    unsigned int index;
    char *at;

    end = (unsigned char *) VirtualAlloc(end, PAGE_SIZE, MEM_COMMIT, PAGE_READWRITE) + PAGE_SIZE;
    cut_short("a whole block", end, BLOCK_SIZE, 0);
    cut_short("one byte short", end, BLOCK_SIZE - 1, 0);
    cut_short("room for the names", end, 305, 0);
    cut_short("NULL", end, 0, 0);
    cut_short("next, a whole block", end, BLOCK_SIZE, find);
    cut_short("next, one byte short", end, BLOCK_SIZE - 1, find);
    cut_short("next, NULL", end, 0, find);
    FindClose(find);
    cut_short("closed, NULL", end, 0, find);

    at = (char *) end - sizeof(name);
    for (index = 0; index < sizeof(name); index++) {
        at[index] = name[index];
    }
    only_first("a name that ends with the memory", at);
    for (index = sizeof(name) - 1; index > 0; index--) {
        at[index] = at[index - 1];
    }
    only_first("a name that does not", at + 1);
}

void mainCRTStartup(void)
{
    CreateDirectoryA(FOLDER, 0);
    make(FOLDER "\\A");
    make(FOLDER "\\SHORT.TXT");
    make(FOLDER "\\Long File Name.text");
    finds();
    finds_nothing();
    memory_ends();
    ExitProcess(0);
}
