/*
 * Copyright 2027 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SHFileOperationA with longer lists than it has room for. A name that the room
 * cuts must not be taken for the shorter one that is left of it: here that is
 * the name of the folder that all the files are in. No file may be lost by a
 * move whose list of targets is cut, and a call that answers 0 has done all it
 * was asked. And the kernel's count of the names, which lay right behind its
 * list, is none of them: 46 is a "." and 47 a "/". Windows 95, which does all of
 * it, prints the same lines.
 */

#include "app_support.h"

#pragma pack(push, 1)
typedef struct
{
    void *hwnd;
    unsigned int wFunc;
    const char *pFrom;
    const char *pTo;
    unsigned short fFlags;
    int fAnyOperationsAborted;
    void *hNameMappings;
    const char *lpszProgressTitle;
} SHFILEOPSTRUCTA;
#pragma pack(pop)

typedef struct
{
    unsigned long dwFileAttributes;
    unsigned long times[6];
    unsigned long nFileSizeHigh;
    unsigned long nFileSizeLow;
    unsigned long dwReserved[2];
    char cFileName[260];
    char cAlternateFileName[14];
} WIN32_FIND_DATAA;

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode, void *lpSecurity,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName, void *lpSecurity);
__declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char *lpPathName);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) void *__stdcall FindFirstFileA(const char *lpFileName,
                                                    WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) int __stdcall FindNextFileA(void *hFindFile,
                                                  WIN32_FIND_DATAA *lpFindFileData);
__declspec(dllimport) int __stdcall FindClose(void *hFindFile);
__declspec(dllimport) int __stdcall SHFileOperationA(SHFILEOPSTRUCTA *lpFileOp);

#define INVALID_HANDLE_VALUE ((void *) 0xFFFFFFFFUL)
#define NO_FILE 0xFFFFFFFFUL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define FILE_ATTRIBUTE_DIRECTORY 0x10UL
#define FO_MOVE 1U
#define FO_DELETE 3U
#define FOF_MULTIDESTFILES 0x0001U
#define FOF_SILENT 0x0004U
#define FOF_NOCONFIRMATION 0x0010U

/* Where the kernel's room for a list ends: this many characters of it are read. */
#define READ_OF_A_LIST 4095U

/* Long names, each with its NUL, and the one after them that the cut falls into. */
#define FOLDER "C:\\CUT"
#define LONG_NAME 80U
#define LONG_NAMES 50
#define BEFORE_THE_CUT (READ_OF_A_LIST - (sizeof(FOLDER) - 1U))
#define REST_NAME (BEFORE_THE_CUT - LONG_NAMES * (LONG_NAME + 1U) - 1U)

static char from_list[8192];
static char to_list[8192];
static unsigned int from_length;
static unsigned int to_length;

static void say(const char *text)
{
    app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), text);
}

static void say_number(const char *what, unsigned long number)
{
    char digits[11];

    app_dec(number, digits);
    say(what);
    say(digits);
    say("\n");
}

static void say_whether(const char *what, int is_so)
{
    say(what);
    say(is_so ? "yes\n" : "no\n");
}

/* A name at the end of a list: a folder's, two digits, and as many letters as its length wants. */
static const char *add_name(char *list, unsigned int *length, const char *folder, int number,
                            unsigned int long_as)
{
    static const char extension[] = ".TXT";
    char *name = list + *length;
    unsigned int at = 0;

    while (folder[at] != '\0') {
        name[at] = folder[at];
        at++;
    }
    name[at++] = '\\';
    name[at++] = (char) ('0' + number / 10);
    name[at++] = (char) ('0' + number % 10);
    while (at + sizeof(extension) - 1U < long_as) {
        name[at++] = 'x';
    }
    for (unsigned int index = 0; index < sizeof(extension); index++) {
        name[at + index] = extension[index];
    }
    *length += at + sizeof(extension);
    list[*length] = '\0';

    return name;
}

static void add_text(char *list, unsigned int *length, const char *name)
{
    unsigned int at = 0;

    do {
        list[*length + at] = name[at];
    } while (name[at++] != '\0');
    *length += at;
    list[*length] = '\0';
}

static void make_file(const char *name)
{
    void *file = CreateFileA(name, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);

    if (file == INVALID_HANDLE_VALUE) {
        say("a file was not made\n");
        return;
    }
    CloseHandle(file);
}

static int is_there(const char *name)
{
    return GetFileAttributesA(name) != NO_FILE;
}

/* How many of a list's first names are there. */
static unsigned long there_of(const char *list, int names)
{
    unsigned long there = 0;

    for (int index = 0; index < names; index++) {
        there += is_there(list) ? 1U : 0U;
        list += app_strlen(list) + 1U;
    }

    return there;
}

static unsigned long files_in(const char *pattern)
{
    static WIN32_FIND_DATAA found;
    void *search = FindFirstFileA(pattern, &found);
    unsigned long count = 0;

    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    do {
        count += (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 ? 1U : 0U;
    } while (FindNextFileA(search, &found));
    FindClose(search);

    return count;
}

/* What a move has done, and what it says of it: all, or none of it. */
static void say_of_move(const char *in_all, int answer, unsigned long left, unsigned long moved)
{
    say_number(in_all, left + moved);
    say_whether("done by its answer and not by the disk: ", answer == 0 && left != 0);
    say_whether("failed by its answer and yet begun: ", answer != 0 && moved != 0);
}

static int operate(unsigned int function, unsigned short flags)
{
    SHFILEOPSTRUCTA operation;

    operation.hwnd = 0;
    operation.wFunc = function;
    operation.pFrom = from_list;
    operation.pTo = to_list;
    operation.fFlags = (unsigned short) (flags | FOF_SILENT | FOF_NOCONFIRMATION);
    operation.fAnyOperationsAborted = 0;
    operation.hNameMappings = 0;
    operation.lpszProgressTitle = 0;

    return SHFileOperationA(&operation);
}

static void begin(void)
{
    from_length = 0;
    to_length = 0;
    from_list[0] = '\0';
    to_list[0] = '\0';
}

/* The list is cut right behind the folder's name in C:\CUT\SUB\GOES.TXT. */
static void cut_to_a_folder(void)
{
    begin();
    CreateDirectoryA(FOLDER, 0);
    CreateDirectoryA(FOLDER "\\SUB", 0);
    make_file(FOLDER "\\KEPT.TXT");
    make_file(FOLDER "\\SUB\\KEPT.TXT");
    for (int number = 0; number < LONG_NAMES; number++) {
        make_file(add_name(from_list, &from_length, FOLDER, number, LONG_NAME));
    }
    make_file(add_name(from_list, &from_length, FOLDER, LONG_NAMES, REST_NAME));
    say_number("the cut falls into the name that begins at ", from_length);
    add_text(from_list, &from_length, FOLDER "\\SUB\\GOES.TXT");
    make_file(FOLDER "\\SUB\\GOES.TXT");

    int answer = operate(FO_DELETE, 0);
    unsigned long left = there_of(from_list, LONG_NAMES + 2);

    say_whether("a delete leaves what it was not asked for: ",
                is_there(FOLDER "\\KEPT.TXT") && is_there(FOLDER "\\SUB\\KEPT.TXT"));
    say_number("whole names that are still there: ", there_of(from_list, LONG_NAMES + 1));
    say_whether("done by its answer and not by the disk: ", answer == 0 && left != 0);
}

/*
 * The list is cut in its 46th name, or in its 47th, by how long the names are.
 * A walk that goes on behind the cut name into the count finds "." there, the
 * folder that the program is in, or "/", the whole drive.
 */
static void cut_before_the_count(unsigned int long_as, const char *kept, const char *what)
{
    begin();
    CreateDirectoryA(FOLDER, 0);
    make_file(kept);
    for (int number = 0; number < LONG_NAMES; number++) {
        make_file(add_name(from_list, &from_length, FOLDER, number, long_as));
    }
    say_number("names that end before the cut: ", READ_OF_A_LIST / (long_as + 1U));

    int answer = operate(FO_DELETE, 0);
    unsigned long left = there_of(from_list, LONG_NAMES);

    say_whether(what, is_there(kept));
    say_whether("done by its answer and not by the disk: ", answer == 0 && left != 0);
}

/* As many files as a folder's window may have chosen, by short names. */
static void many_moved(void)
{
    begin();
    CreateDirectoryA("C:\\MANY", 0);
    CreateDirectoryA("C:\\TAKEN", 0);
    for (int number = 0; number < 70; number++) {
        make_file(add_name(from_list, &from_length, "C:\\MANY", number, 0));
    }
    add_text(to_list, &to_length, "C:\\TAKEN");

    int answer = operate(FO_MOVE, 0);

    say_of_move("files in all after a move of seventy: ", answer, files_in("C:\\MANY\\*.*"),
                files_in("C:\\TAKEN\\*.*"));
}

/* Each to a name of its own, and those are cut: the files without one may not share the first. */
static void pairs_moved(void)
{
    begin();
    CreateDirectoryA("C:\\PAIRS", 0);
    CreateDirectoryA("C:\\PAIRED", 0);
    for (int number = 0; number < 60; number++) {
        make_file(add_name(from_list, &from_length, "C:\\PAIRS", number, 0));
        add_name(to_list, &to_length, "C:\\PAIRED", number, LONG_NAME);
    }

    int answer = operate(FO_MOVE, FOF_MULTIDESTFILES);

    say_of_move("files in all after a move of sixty pairs: ", answer, files_in("C:\\PAIRS\\*.*"),
                files_in("C:\\PAIRED\\*.*"));
}

/* A file moved into one folder, with no FOF_MULTIDESTFILES. */
static void moved_into_one(const char *behind)
{
    make_file("C:\\ONE\\FILE.TXT");

    int answer = operate(FO_MOVE, 0);

    say(behind);
    say_number(" behind the only target, and the move answers ", (unsigned long) answer);
    say_whether("the file has come there: ", is_there("C:\\INTO\\FILE.TXT"));
}

/*
 * A call that has one target does not look at what lies behind its name, which
 * is anything where a program leaves out the second NUL: here more names than
 * there is room for, then a name that never ends within it.
 */
static void one_target_alone(void)
{
    begin();
    CreateDirectoryA("C:\\ONE", 0);
    CreateDirectoryA("C:\\INTO", 0);
    add_text(from_list, &from_length, "C:\\ONE\\FILE.TXT");
    add_text(to_list, &to_length, "C:\\INTO");
    for (int number = 0; number < 70; number++) {
        add_text(to_list, &to_length, "MORE");
    }
    moved_into_one("seventy names");
    for (unsigned int at = sizeof("C:\\INTO"); at < sizeof(to_list) - 2U; at++) {
        to_list[at] = 'x';
    }
    moved_into_one("one without an end");
}

void mainCRTStartup(void)
{
    cut_to_a_folder();
    many_moved();
    pairs_moved();
    one_target_alone();
    CreateDirectoryA("C:\\HERE", 0);
    SetCurrentDirectoryA("C:\\HERE");
    cut_before_the_count(89, "C:\\HERE\\KEPT.TXT",
                         "the folder the program is in keeps its file: ");
    SetCurrentDirectoryA("C:\\");
    CreateDirectoryA("C:\\BESIDE", 0);
    cut_before_the_count(87, "C:\\BESIDE\\KEPT.TXT",
                         "another folder of the drive keeps its file: ");
    ExitProcess(0);
}
