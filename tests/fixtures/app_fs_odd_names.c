/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * KERNEL32's calls by names that could be taken for another file's (Q138ODD):
 * with a character in them that no name has, a '\' at the end, two at the
 * beginning; a folder moved into itself, or with a file of it open. A line for
 * each call says its answer, the last error, and what is where after it, each
 * file by the letter it holds (app_tree.h).
 *
 * Windows 95 prints the same lines but for two things. A file that goes as it is
 * closed, after its folder was moved, goes here; there whatever has its old name
 * by then goes. And a copy onto the file's own short name is 32 there, not 80.
 */

#include "app_tree.h"

#define FILE_FLAG_DELETE_ON_CLOSE 0x04000000UL

IMPORTED int __stdcall MoveFileA(const char *from, const char *to);
IMPORTED int __stdcall CopyFileA(const char *from, const char *to, int only_new);
IMPORTED DWORD __stdcall GetShortPathNameA(const char *name, char *out, DWORD size);
IMPORTED DWORD __stdcall GetFullPathNameA(const char *name, DWORD size, char *out, char **part);

typedef enum
{
    Delete,
    Remove,
    Make,
    Attributes,
    SetAttributes,
    Find,
    Open,
    Full,
    Enter,
    Short,
    Move,
    Copy
} what_t;

typedef enum
{
    SharedWithAll,
    SharedWithNone,
    /* It is deleted as it is closed, and by then another one has its old name. */
    DeletedOnClose
} how_held_t;

static const char *const hows[] = {"", " alone", " to be deleted"};

static const char *const whats[] = {"delete", "remove", "make", "attributes", "set", "find",
                                    "open",   "full",   "enter", "short", "move", "copy"};

typedef struct
{
    what_t what;
    const char *from;
    const char *to;
} OddCase;

/* One with a file open meanwhile. */
typedef struct
{
    OddCase asked;
    const char *held;
    how_held_t how;
} HeldCase;

static const OddCase cases[] = {
    /* A character that no name has. */
    {Delete, "C:\\ROOT.TXT\n", 0},
    {Delete, "C:\\ROOT.TXT\tX", 0},
    {Delete, "C:\\ROOT.TXT\001", 0},
    {Delete, "C:\\ROOT.TXT\n\\X", 0},
    {Delete, "C:\\ROOT.TXT|", 0},
    {Delete, "C:\\ROOT.TXT:X", 0},
    {Remove, "C:\\NEW\n", 0},
    {Remove, "C:\\NEW\tX", 0},
    {Remove, "C:\\NEW\n\\X", 0},
    {Make, "C:\\NEW\n", 0},
    {Make, "C:\\NEW\tX", 0},
    {Make, "C:\\FO\n\\NEW", 0},
    {Attributes, "C:\\FO\n", 0},
    {Attributes, "C:\\FO\tX", 0},
    {Attributes, "C:\\FO\n\\ONE.TXT", 0},
    {Attributes, "C:\\FO\\ONE.TXT\001", 0},
    {SetAttributes, "C:\\ROOT.TXT\n", 0},
    {Find, "C:\\FO\n", 0},
    {Find, "C:\\FO\tX", 0},
    {Find, "C:\\FO\n\\*.*", 0},
    {Open, "C:\\ROOT.TXT\n", 0},
    {Open, "C:\\FO\n\\ONE.TXT", 0},
    {Full, "C:\\FO|", 0},
    {Full, "C:\\FO\n", 0},
    {Enter, "C:\\FO\n", 0},
    {Enter, "C:\\FO\tX", 0},
    {Enter, "C:\\FO|", 0},
    {Short, "C:\\FO\n", 0},
    {Move, "C:\\ROOT.TXT\n", "C:\\NEW.TXT"},
    {Move, "C:\\ROOT.TXT", "C:\\NEW.TXT\n"},
    {Move, "C:\\ROOT.TXT", "C:\\NEW\tX"},
    {Move, "C:\\FO\n", "C:\\NEW"},
    {Copy, "C:\\ROOT.TXT\n", "C:\\NEW.TXT"},
    {Copy, "C:\\ROOT.TXT", "C:\\OTHER\\KEEP.TXT\n"},
    {Copy, "C:\\ROOT.TXT", "C:\\NEW\tX"},
    /* A '\' at the end, two in the middle, and what a file system leaves out. */
    {Delete, "C:\\ROOT.TXT\\", 0},
    {Delete, "C:\\ROOT.TXT\\.", 0},
    {Delete, "C:\\FO\\\\ONE.TXT", 0},
    {Delete, "C:\\ROOT.TXT ", 0},
    {Delete, "C:\\ROOT.TXT.", 0},
    {Remove, "C:\\NEW\\\\", 0},
    {Remove, "C:\\NEW ", 0},
    {Make, "C:\\NEW\\", 0},
    {Make, "C:\\NEW\\\\", 0},
    {Make, "C:\\FO\\\\NEW", 0},
    {Attributes, "C:\\FO\\", 0},
    {Attributes, "C:\\FO\\\\", 0},
    {Attributes, "C:\\ROOT.TXT\\", 0},
    {Attributes, "C:\\FO\\\\SUB", 0},
    {SetAttributes, "C:\\ROOT.TXT\\", 0},
    {SetAttributes, "C:\\FO\\", 0},
    {SetAttributes, "C:\\FO\\\\", 0},
    {Find, "C:\\FO\\\\O*", 0},
    {Find, "C:\\FO\\", 0},
    {Open, "C:\\FO\\\\ONE.TXT", 0},
    {Open, "C:\\ROOT.TXT\\", 0},
    {Full, "C:\\FO\\\\SUB", 0},
    {Full, "C:\\FO ", 0},
    {Full, "C:\\FO.", 0},
    {Full, "C:\\FO\\\\..\\OTHER", 0},
    {Enter, "C:\\FO\\", 0},
    {Enter, "C:\\FO\\\\", 0},
    {Short, "C:\\FO\\", 0},
    {Move, "C:\\ROOT.TXT", "C:\\NEW.TXT\\"},
    {Move, "C:\\ROOT.TXT\\", "C:\\NEW.TXT"},
    {Move, "C:\\FO\\", "C:\\NEW"},
    {Move, "C:\\FO", "C:\\NEW\\"},
    {Copy, "C:\\ROOT.TXT\\", "C:\\NEW.TXT"},
    {Copy, "C:\\ROOT.TXT", "C:\\NEW.TXT\\"},
    {Copy, "C:\\ROOT.TXT", "C:\\OTHER\\"},
    {Copy, "C:\\ROOT.TXT", "C:\\OTHER\\KEEP.TXT\\"},
    {Copy, "C:\\ROOT.TXT", "C:\\ROOT.TXT"},
    {Copy, "C:\\ROOT.TXT", "C:\\ROOT.TXT."},
    {Copy, "C:\\ROOT.TXT", "C:\\OTHER\\\\NEW.TXT"},
    {Copy, "C:\\Long Folder\\A Long Name.txt", "C:\\LONGFO~1\\ALONGN~1.TXT"},
    /* Two '\' after the drive, or where a name begins: another computer's. */
    {Delete, "C:\\\\ROOT.TXT", 0},
    {Delete, "\\\\ROOT.TXT", 0},
    {Delete, "\\\\FO\\ONE.TXT", 0},
    {Delete, "\\\\FO\\SUB\\TWO.TXT", 0},
    {Remove, "C:\\\\NEW", 0},
    {Remove, "\\\\FO\\SUB\\NEW", 0},
    {Make, "C:\\\\NEW", 0},
    {Make, "\\\\FO\\SUB\\NEW", 0},
    {Attributes, "C:\\\\FO", 0},
    {Attributes, "C:\\\\ROOT.TXT", 0},
    {Attributes, "C:\\\\", 0},
    {Attributes, "\\\\ROOT.TXT", 0},
    {Attributes, "\\\\FO\\SUB", 0},
    {Attributes, "\\\\FO\\SUB\\TWO.TXT", 0},
    {SetAttributes, "C:\\\\ROOT.TXT", 0},
    {Find, "\\\\FO\\SUB\\*.*", 0},
    {Find, "\\\\FO\\*.*", 0},
    {Find, "C:\\\\FO", 0},
    {Find, "C:\\\\FO\\*.*", 0},
    {Open, "C:\\\\ROOT.TXT", 0},
    {Open, "C:\\\\FO\\ONE.TXT", 0},
    {Open, "\\\\ROOT.TXT", 0},
    {Open, "\\\\FO\\ONE.TXT", 0},
    {Open, "\\\\FO\\SUB\\TWO.TXT", 0},
    {Full, "\\\\FO\\SUB\\TWO.TXT", 0},
    {Full, "\\\\ROOT.TXT", 0},
    {Full, "C:\\\\FO", 0},
    {Enter, "\\\\FO\\SUB", 0},
    {Enter, "C:\\\\FO", 0},
    {Short, "\\\\FO\\SUB\\TWO.TXT", 0},
    {Short, "C:\\\\FO", 0},
    {Move, "\\\\FO\\SUB\\TWO.TXT", "C:\\NEW.TXT"},
    {Move, "C:\\ROOT.TXT", "\\\\FO\\SUB\\NEW.TXT"},
    {Move, "C:\\\\ROOT.TXT", "C:\\\\NEW.TXT"},
    {Move, "C:\\ROOT.TXT", "C:\\\\NEW.TXT"},
    {Copy, "\\\\FO\\SUB\\TWO.TXT", "C:\\NEW.TXT"},
    {Copy, "C:\\ROOT.TXT", "\\\\FO\\SUB\\NEW.TXT"},
    {Copy, "C:\\ROOT.TXT", "\\\\NEW.TXT"},
    {Copy, "C:\\ROOT.TXT", "C:\\\\ROOT.TXT"},
    {Copy, "C:\\\\ROOT.TXT", "C:\\NEW.TXT"},
    /* A folder into itself, and names that are there or are the same. */
    {Remove, "C:\\FO", 0},
    {Remove, "C:\\FO\\SUB\\..\\..\\NEW", 0},
    {Move, "C:\\ROOT.TXT", "C:\\root.txt"},
    {Move, "C:\\FO", "C:\\fo"},
    {Move, "C:\\ROOT.TXT", "C:\\ROOT.TXT."},
    {Move, "C:\\FO", "C:\\FO\\NEW"},
    {Move, "C:\\FO", "C:\\FO\\SUB\\NEW"},
    {Move, "C:\\FO", "C:\\FO\\SUB"},
    {Move, "C:\\FO", "c:\\fo\\sub\\NEW"},
    {Move, "C:\\FO", "C:\\FO\\SUB\\..\\NEW"},
    {Move, "C:\\Long Folder", "C:\\LONGFO~1\\NEW"},
    {Move, "C:\\FO\\SUB", "C:\\FO\\NEW"},
    {Move, "C:\\ROOT.TXT", "C:\\OTHER\\KEEP.TXT"},
};

/* A file that is open, and a folder that it lies in. */
static const HeldCase held_cases[] = {
    {{Delete, "C:\\ROOT.TXT", 0}, "C:\\ROOT.TXT", SharedWithAll},
    {{Move, "C:\\FO", "C:\\NEW"}, "C:\\FO\\ONE.TXT", SharedWithAll},
    {{Move, "C:\\FO", "C:\\NEW"}, "C:\\FO\\SUB\\TWO.TXT", SharedWithAll},
    {{Move, "C:\\FO", "C:\\OTHER\\NEW"}, "C:\\FO\\ONE.TXT", SharedWithAll},
    {{Move, "C:\\FO", "C:\\NEW"}, "C:\\FO\\ONE.TXT", SharedWithNone},
    {{Move, "C:\\FO", "C:\\NEW"}, "C:\\FO\\SUB\\TWO.TXT", SharedWithNone},
    {{Move, "C:\\FO", "C:\\NEW"}, "C:\\FO\\ONE.TXT", DeletedOnClose},
    {{Move, "C:\\FO", "C:\\NEW"}, "C:\\FO\\SUB\\TWO.TXT", DeletedOnClose},
    {{Move, "C:\\Long Folder", "C:\\NEW"}, "C:\\LONGFO~1\\ALONGN~1.TXT", DeletedOnClose},
    {{Move, "C:\\ROOT.TXT", "C:\\NEW.TXT"}, "C:\\ROOT.TXT", SharedWithAll},
    {{Move, "C:\\ROOT.TXT", "C:\\NEW.TXT"}, "C:\\ROOT.TXT", DeletedOnClose},
};

#define CASES (sizeof(cases) / sizeof(cases[0]))
#define HELD_CASES (sizeof(held_cases) / sizeof(held_cases[0]))

/* The call of a case; its answer, and with @p text what a call wrote. */
static DWORD call(const OddCase *one, char text[300])
{
    static WIN32_FIND_DATAA found;
    DWORD answer;
    char *part;
    void *handle;

    text[0] = '\0';
    switch (one->what) {
    case Delete:
        return (DWORD) DeleteFileA(one->from);
    case Remove:
        return (DWORD) RemoveDirectoryA(one->from);
    case Make:
        return (DWORD) CreateDirectoryA(one->from, 0);
    case Attributes:
        answer = GetFileAttributesA(one->from);
        return answer == NO_ATTRIBUTES ? 0 : answer;
    case SetAttributes:
        return (DWORD) SetFileAttributesA(one->from, FILE_ATTRIBUTE_READONLY);
    case Find:
        handle = FindFirstFileA(one->from, &found);
        if (handle == NO_HANDLE) {
            return 0;
        }
        FindClose(handle);
        join(text, "found", found.cFileName);
        return 1;
    case Open:
        handle = CreateFileA(one->from, GENERIC_READ, SHARE_ALL, 0, OPEN_EXISTING, 0, 0);
        return handle != NO_HANDLE && CloseHandle(handle);
    case Full:
        return GetFullPathNameA(one->from, 300, text, &part);
    case Enter:
        answer = (DWORD) SetCurrentDirectoryA(one->from);
        return answer;
    case Short:
        return GetShortPathNameA(one->from, text, 300);
    case Move:
        return (DWORD) MoveFileA(one->from, one->to);
    case Copy:
    default:
        return (DWORD) CopyFileA(one->from, one->to, 0);
    }
}

static void say_call(const OddCase *one)
{
    put("=");
    put(whats[one->what]);
    put(" \"");
    put_name(one->from);
    put("\"");
    if (one->to != 0) {
        put(" to \"");
        put_name(one->to);
        put("\"");
    }
}

static void say_answer(DWORD answer, DWORD error, const char *text)
{
    put(": ");
    put_number(answer);
    put(" ");
    put_number(error);
    if (text[0] != '\0') {
        put(" ");
        put_name(text);
    }
}

static void ask(const OddCase *one)
{
    static char text[300];
    DWORD answer;
    DWORD error;

    make_tree();
    if (one->what == Remove) {
        CreateDirectoryA("C:\\NEW", 0);
    }
    SetLastError(77);
    answer = call(one, text);
    error = GetLastError();

    say_call(one);
    say_answer(answer, error, text);
    put_tree();
    say_line();
    SetFileAttributesA("C:\\ROOT.TXT", FILE_ATTRIBUTE_ARCHIVE);
}

/*
 * What becomes of the held file while it is open: one held alone is asked for
 * by its new name, and where it is to be deleted as it is closed, another one
 * comes to its old name first, with the letter 'x'.
 */
static void meanwhile(const HeldCase *one)
{
    int in_folder = one->held[6] != 'O';
    void *again;

    if (one->how == DeletedOnClose) {
        CreateDirectoryA("C:\\FO", 0);
        CreateDirectoryA("C:\\FO\\SUB", 0);
        CreateDirectoryA("C:\\Long Folder", 0);
        write_letter(one->held, 'x');
    }
    if (one->how == SharedWithNone) {
        again = CreateFileA(in_folder ? "C:\\NEW\\SUB\\TWO.TXT" : "C:\\NEW\\ONE.TXT", GENERIC_READ,
                            SHARE_ALL, 0, OPEN_EXISTING, 0, 0);
        put("=  by its new name: ");
        put_number(again == NO_HANDLE ? GetLastError() : 0);
        say_line();
        if (again != NO_HANDLE) {
            CloseHandle(again);
        }
    }
}

static void ask_held(const HeldCase *one)
{
    static char text[300];
    void *held;
    DWORD answer;
    DWORD error;

    make_tree();
    held = CreateFileA(one->held, GENERIC_READ, one->how == SharedWithNone ? 0 : SHARE_ALL, 0,
                       OPEN_EXISTING, one->how == DeletedOnClose ? FILE_FLAG_DELETE_ON_CLOSE : 0,
                       0);
    SetLastError(77);
    answer = call(&one->asked, text);
    error = GetLastError();

    say_call(&one->asked);
    put(" held ");
    put(one->held + 3);
    put(hows[one->how]);
    say_answer(answer, error, text);
    say_line();
    meanwhile(one);
    CloseHandle(held);
    put("=  ");
    put_tree();
    say_line();
}

void mainCRTStartup(void)
{
    for (DWORD number = 0; number < CASES; number++) {
        ask(&cases[number]);
    }
    for (DWORD number = 0; number < HELD_CASES; number++) {
        ask_held(&held_cases[number]);
    }

    ExitProcess(0);
}
