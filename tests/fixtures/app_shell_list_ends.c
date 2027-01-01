/*
 * Copyright 2027 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What SHFileOperationA does with a list whose second NUL the program has left
 * out, so that anything lies behind its name: of the targets it looks at no more
 * than it needs, and a source that is longer than a path stops the call before
 * anything is done. The lines are Windows 95's (Q138BEHIND), but for the two with
 * more files named for a move or a copy than there is room for.
 */

#include "app_support.h"

#define IMPORTED __declspec(dllimport)

typedef struct __attribute__((packed))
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

IMPORTED void *__stdcall CreateFileA(const char *name, unsigned long access, unsigned long share,
                                     void *security, unsigned long disposition, unsigned long flags,
                                     void *template_file);
IMPORTED int __stdcall CloseHandle(void *handle);
IMPORTED int __stdcall CreateDirectoryA(const char *name, void *security);
IMPORTED int __stdcall DeleteFileA(const char *name);
IMPORTED unsigned long __stdcall GetFileAttributesA(const char *name);
IMPORTED int __stdcall SHFileOperationA(SHFILEOPSTRUCTA *operation);

#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define NO_HANDLE ((void *) (-1L))
#define NO_ATTRIBUTES 0xFFFFFFFFUL
#define FO_MOVE 1U
#define FO_COPY 2U
#define FO_DELETE 3U
#define FOF_MULTIDESTFILES 0x0001U
#define FOF_SILENT 0x0004U
#define FOF_NOCONFIRMATION 0x0010U
#define FOF_ALLOWUNDO 0x0040U
#define LIST_SIZE 8192U

typedef enum
{
    BehindEnd,
    BehindWord,
    BehindLonger,
    BehindEndless,
    BehindNothing,
    BehindMany,
    BEHINDS
} behind_t;

static const char *const behinds[] = {
    "two ends", "a word", "300 letters", "8,000 letters", "a name of nothing", "seventy names"};

static const char file[] = "C:\\BEHIND\\A.TXT";
static char from[LIST_SIZE];
static char to[LIST_SIZE];

static void say(const char *text)
{
    app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), text);
}

static unsigned int put(char *out, unsigned int at, const char *text)
{
    do {
        out[at++] = *text;
    } while (*text++ != '\0');

    return at;
}

static void make_list(char *out, const char *first, behind_t behind)
{
    unsigned int at = put(out, 0, first);
    unsigned int letters = behind == BehindLonger ? 300 : behind == BehindEndless ? 8000 - at : 0;

    while (at + letters < LIST_SIZE) {
        out[at + letters++] = '\0';
    }
    if (behind == BehindLonger || behind == BehindEndless) {
        for (unsigned int letter = at; letter < (behind == BehindLonger ? at + 300 : 8000);
             letter++) {
            out[letter] = 'j';
        }
    } else if (behind == BehindWord) {
        put(out, at, "junk");
    } else if (behind == BehindNothing) {
        put(out, at, "<|>");
    } else if (behind == BehindMany) {
        for (int number = 0; number < 70; number++) {
            at = put(out, at, "MORE");
        }
    }
}

static int is_there(const char *name)
{
    return GetFileAttributesA(name) != NO_ATTRIBUTES;
}

static void ask(const char *said, behind_t behind, unsigned int function, unsigned int flags,
                const char *comes)
{
    SHFILEOPSTRUCTA operation;
    char digits[11];
    void *made = CreateFileA(file, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);

    if (made != NO_HANDLE) {
        CloseHandle(made);
    }
    operation.hwnd = 0;
    operation.wFunc = function;
    operation.pFrom = from;
    operation.pTo = function == FO_DELETE ? 0 : to;
    operation.fFlags = (unsigned short) (FOF_SILENT | FOF_NOCONFIRMATION | flags);
    operation.fAnyOperationsAborted = 0;
    operation.hNameMappings = 0;
    operation.lpszProgressTitle = 0;
    app_dec((unsigned long) SHFileOperationA(&operation), digits);
    say("=");
    say(said);
    say(behinds[behind]);
    say(": answer ");
    say(digits);
    say(is_there(file) ? ", it stayed" : ", it went");
    say(is_there(comes) ? ", it came\n" : ", it did not come\n");
    DeleteFileA(comes);
}

void mainCRTStartup(void)
{
    static const char into[] = "C:\\INTO\\A.TXT";
    static const char own[] = "C:\\INTO\\B.TXT";

    CreateDirectoryA("C:\\BEHIND", 0);
    CreateDirectoryA("C:\\INTO", 0);
    for (behind_t behind = BehindEnd; behind < BEHINDS; behind++) {
        make_list(from, file, behind);
        make_list(to, "C:\\INTO", BehindEnd);
        ask("delete, behind the file ", behind, FO_DELETE, 0, into);
        ask("delete into the bin, behind the file ", behind, FO_DELETE, FOF_ALLOWUNDO, into);
        ask("move, behind the file ", behind, FO_MOVE, 0, into);
        ask("copy, behind the file ", behind, FO_COPY, 0, into);
        make_list(from, file, BehindEnd);
        make_list(to, "C:\\INTO", behind);
        ask("move, behind the target ", behind, FO_MOVE, 0, into);
        ask("copy, behind the target ", behind, FO_COPY, 0, into);
        make_list(to, own, behind);
        ask("move to its own, behind the target ", behind, FO_MOVE, FOF_MULTIDESTFILES, own);
    }
    DeleteFileA(file);

    ExitProcess(0);
}
