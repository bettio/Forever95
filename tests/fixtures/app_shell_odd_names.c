/*
 * Copyright 2027 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The calls that take a file's name on their way to something else (Q138ODD):
 * to look for it, load it, start it or read its settings, or only to say what it
 * would be. Each is given the names that no file has, those of another computer,
 * and, to compare, one that is not there. A line for each call says its answer,
 * the last error and what it wrote.
 *
 * Windows 95 prints the same lines for all but thirteen: what OpenFile leaves in
 * nErrCode after a success, which is its own state; an INI file with a '"' in its
 * name, which is kept in memory here; a folder's change asked for below one that
 * no folder can be, 3 there; the type it writes beside an answer of 0 for another
 * computer's file, and FindExecutableA's two numbers for such a one; and the type
 * of a file of no class, "TXT File" where Explorer is the shell.
 */

#include "app_tree.h"

typedef struct
{
    unsigned char cBytes;
    unsigned char fFixedDisk;
    unsigned short nErrCode;
    unsigned short Reserved1;
    unsigned short Reserved2;
    char szPathName[128];
} OFSTRUCT;

typedef struct
{
    void *hIcon;
    int iIcon;
    DWORD dwAttributes;
    char szDisplayName[260];
    char szTypeName[80];
} SHFILEINFOA;

typedef struct
{
    DWORD cb;
    void *reserved[3];
    DWORD place[7];
    DWORD dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    void *more[4];
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    DWORD dwProcessId;
    DWORD dwThreadId;
} PROCESS_INFORMATION;

IMPORTED int __stdcall OpenFile(const char *name, OFSTRUCT *info, UINT style);
IMPORTED UINT __stdcall GetTempFileNameA(const char *folder, const char *prefix, UINT number,
                                         char *out);
IMPORTED DWORD __stdcall SearchPathA(const char *path, const char *name, const char *extension,
                                     DWORD size, char *out, char **part);
IMPORTED void *__stdcall LoadLibraryA(const char *name);
IMPORTED UINT __stdcall WinExec(const char *command, UINT show);
IMPORTED int __stdcall CreateProcessA(const char *name, char *command, void *process_security,
                                      void *thread_security, int inherits, DWORD flags,
                                      void *environment, const char *folder, STARTUPINFOA *startup,
                                      PROCESS_INFORMATION *started);
IMPORTED DWORD __stdcall GetPrivateProfileStringA(const char *section, const char *key,
                                                  const char *otherwise, char *out, DWORD size,
                                                  const char *name);
IMPORTED int __stdcall WritePrivateProfileStringA(const char *section, const char *key,
                                                  const char *value, const char *name);
IMPORTED void *__stdcall FindFirstChangeNotificationA(const char *name, int subtree, DWORD filter);
IMPORTED int __stdcall FindCloseChangeNotification(void *watch);
IMPORTED UINT __stdcall SetErrorMode(UINT mode);
IMPORTED DWORD __stdcall SHGetFileInfoA(const char *name, DWORD attributes, SHFILEINFOA *info,
                                        UINT size, UINT flags);
IMPORTED void *__stdcall FindExecutableA(const char *name, const char *folder, char *out);
IMPORTED void *__stdcall ShellExecuteA(void *owner, const char *verb, const char *name,
                                       const char *parameters, const char *folder, int show);

#define OF_PARSE 0x0100U
#define OF_DELETE 0x0200U
#define OF_CREATE 0x1000U
#define OF_EXIST 0x4000U
#define SEM_NO_BOXES 0x8001U
#define NOTIFY_NAMES 1UL
#define INFO_NAMES 0x0600U
#define INFO_GIVEN 0x0610U

typedef enum
{
    Exists,
    Parse,
    OldDelete,
    OldCreate,
    Temp,
    TempNumbered,
    Search,
    Load,
    Run,
    Start,
    ReadIni,
    WriteIni,
    Watch,
    Info,
    InfoGiven,
    InfoGivenFolder,
    FindProgram,
    Execute,
    WHATS
} what_t;

static const char *const whats[] = {
    "exists", "parse",    "old delete", "old create", "temp",       "temp 1",
    "search", "load",     "run",        "start",      "read ini",   "write ini",
    "watch",  "info",     "given file", "given folder", "find program", "execute",
};

static const char *const names[] = {
    "C:\\NONE.TXT",
    "C:\\NONE\\X.TXT",
    "C:\\FO\\A<B.TXT",
    "C:\\FO\\A|B.TXT",
    "C:\\FO\\A\"B.TXT",
    "C:\\FO\\ONE.TXT\n",
    "C:\\FO\n\\ONE.TXT",
    "A<B.TXT",
    "A<B",
    "C:\\FO\\NONE.TXT\\",
    "\\\\FO\\SUB\\TWO.TXT",
    "\\\\FO\\SUB",
    "\\\\FO",
    "C:\\\\FO",
    "C:\\\\NONE.TXT",
};

static void both(char *out, const char *one, const char *other)
{
    while (*one != '\0') {
        *out++ = *one++;
    }
    *out++ = '|';
    while (*other != '\0') {
        *out++ = *other++;
    }
    *out = '\0';
}

static DWORD old_call(const char *name, UINT style, char text[600])
{
    static OFSTRUCT info;
    char digits[11];
    int answer;

    info.nErrCode = 0;
    info.szPathName[0] = '\0';
    answer = OpenFile(name, &info, style);
    app_dec(info.nErrCode, digits);
    both(text, digits, info.szPathName);
    if (answer > 0) {
        CloseHandle((void *) answer);
        return 1;
    }

    return (DWORD) answer;
}

/* The call of a case; its answer, and with @p text what it wrote. */
static DWORD call(what_t what, const char *name, char text[600])
{
    static STARTUPINFOA startup;
    static PROCESS_INFORMATION started;
    static SHFILEINFOA info;
    static char command[300];
    DWORD answer;
    void *handle;
    char *part;

    text[0] = '\0';
    switch (what) {
    case Exists:
        return old_call(name, OF_EXIST, text);
    case Parse:
        return old_call(name, OF_PARSE, text);
    case OldDelete:
        return old_call(name, OF_DELETE, text);
    case OldCreate:
        return old_call(name, OF_CREATE, text);
    case Temp:
        answer = GetTempFileNameA(name, "PRE", 0, text);
        return answer != 0;
    case TempNumbered:
        return GetTempFileNameA(name, "PRE", 1, text);
    case Search:
        return SearchPathA(0, name, 0, 300, text, &part);
    case Load:
        return LoadLibraryA(name) != 0;
    case Run:
        return WinExec(name, 0);
    case Start:
        startup.cb = sizeof(startup);
        for (answer = 0; answer < sizeof(command) - 1 && name[answer] != '\0'; answer++) {
            command[answer] = name[answer];
        }
        command[answer] = '\0';
        answer = (DWORD) CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started);
        if (answer != 0) {
            CloseHandle(started.hProcess);
            CloseHandle(started.hThread);
        }
        return answer;
    case ReadIni:
        return GetPrivateProfileStringA("S", "K", "none", text, 300, name);
    case WriteIni:
        return (DWORD) WritePrivateProfileStringA("S", "K", "V", name);
    case Watch:
        handle = FindFirstChangeNotificationA(name, 0, NOTIFY_NAMES);
        return handle != NO_HANDLE && FindCloseChangeNotification(handle);
    case FindProgram:
        return (DWORD) FindExecutableA(name, 0, text);
    case Execute:
        return (DWORD) ShellExecuteA(0, 0, name, 0, 0, 0);
    case Info:
    case InfoGiven:
    case InfoGivenFolder:
    default:
        info.szDisplayName[0] = '\0';
        info.szTypeName[0] = '\0';
        answer = SHGetFileInfoA(name,
                                what == InfoGivenFolder ? FILE_ATTRIBUTE_DIRECTORY
                                                        : FILE_ATTRIBUTE_ARCHIVE,
                                &info, sizeof(info), what == Info ? INFO_NAMES : INFO_GIVEN);
        both(text, info.szDisplayName, info.szTypeName);
        return answer;
    }
}

static void ask(what_t what, const char *name)
{
    static char text[600];
    DWORD answer;
    DWORD error;

    make_tree();
    SetCurrentDirectoryA("C:\\FO");
    SetLastError(77);
    answer = call(what, name, text);
    error = GetLastError();
    SetCurrentDirectoryA("C:\\");

    put("=");
    put(whats[what]);
    put(" \"");
    put_name(name);
    put("\": ");
    put_number(answer);
    put(" ");
    put_number(error);
    put(" ");
    put_name(text);
    put_tree();
    say_line();
}

static int is_folder(const char *name)
{
    return app_text_equal(name, "C:\\\\FO");
}

void mainCRTStartup(void)
{
    SetErrorMode(SEM_NO_BOXES);
    for (int what = 0; what < WHATS; what++) {
        for (DWORD number = 0; number < sizeof(names) / sizeof(names[0]); number++) {
            /* A folder by such a name is opened all the same, where a shell is there to open it. */
            if (!(what >= FindProgram && is_folder(names[number]))) {
                ask((what_t) what, names[number]);
            }
        }
    }

    ExitProcess(0);
}
