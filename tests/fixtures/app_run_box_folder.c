/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The folder a command of the Run box starts in (SHELL32 #61 RunFileDlg). This
 * program stands in C:\START and runs itself from the box under other names,
 * by a path and by its name alone, the box's caller naming no folder, an empty
 * one or C:\OTHER, with RFF_CALCDIRECTORY and without. Each start prints where
 * it is, and the test holds the lines. A timer of this program's fills each
 * box in and presses OK.
 */

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentDirectoryA(unsigned long nBufferLength,
                                                                  char *lpBuffer);
__declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char *lpPathName);
__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
/* By ordinal: shell32_run_box.def numbers it and gives it no name, as Windows 95 does. */
__declspec(dllimport) unsigned long __stdcall RunFileDlg(void *hwndOwner, void *hIcon,
                                                        const char *lpszDir,
                                                        const char *lpszTitle,
                                                        const char *lpszDesc,
                                                        unsigned int uFlags);

#define WM_COMMAND 0x0111U
#define IDOK 1
#define ID_COMMAND 12298
#define RFF_CALCDIRECTORY 0x0004U
#define STD_OUTPUT_HANDLE 0xFFFFFFF5UL
#define WAIT_OBJECT_0 0UL
#define LOOK_MS 50U
#define CHILD_WAIT_MS 20000UL
#define LINE_SIZE 300
#define CHILD_EVENT "F95_RUN_BOX_FOLDER"
#define EXIT_RAN 37U
#define EXIT_NO_CHILD 38U

typedef struct
{
    const char *command;
    const char *folder;
    unsigned int flags;
} Start;

static const Start starts[] = {
    {"C:\\TOOLS\\PLACE.EXE path,no-folder", 0, 0},
    {"C:\\TOOLS\\PLACE.EXE path,empty-folder", "", 0},
    {"C:\\TOOLS\\PLACE.EXE path,folder", "C:\\OTHER", 0},
    {"C:\\TOOLS\\PLACE.EXE path,folder,flag", "C:\\OTHER", RFF_CALCDIRECTORY},
    {"C:\\ROOT.EXE root,no-folder", 0, 0},
    {"NAMED.EXE name,no-folder,flag", 0, RFF_CALCDIRECTORY},
    {"NAMED.EXE name,folder,flag", "C:\\OTHER", RFF_CALCDIRECTORY},
};

static const char *command;

static unsigned long put(char *out, unsigned long at, const char *text)
{
    while (*text != '\0' && at < LINE_SIZE - 2) {
        out[at] = *text;
        at++;
        text++;
    }
    return at;
}

/* The start a program was given, its command line's last word; none for the first program. */
static const char *asked(void)
{
    const char *found = 0;

    for (const char *at = GetCommandLineA(); *at != '\0'; at++) {
        if (*at == ' ') {
            found = at + 1;
        }
    }
    return found != 0 && *found != '\0' ? found : 0;
}

static void say_where(const char *start)
{
    static char line[LINE_SIZE];
    static char where[LINE_SIZE];
    unsigned long at;
    unsigned long written;

    where[0] = '?';
    where[1] = '\0';
    GetCurrentDirectoryA(sizeof(where), where);
    at = put(line, 0, "RUNBOX:");
    at = put(line, at, start);
    at = put(line, at, "|in=");
    at = put(line, at, where);
    line[at] = '\r';
    line[at + 1] = '\n';
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, at + 2, &written, 0);
}

static void __stdcall look(void *hwnd, unsigned int message, unsigned int id, unsigned long time)
{
    void *box = FindWindowA("#32770", "Run");

    (void) message;
    (void) time;
    if (box == 0 || command == 0) {
        return;
    }
    KillTimer(hwnd, id);
    SetWindowTextA(GetDlgItem(box, ID_COMMAND), command);
    command = 0;
    PostMessageA(box, WM_COMMAND, IDOK, 0);
}

void mainCRTStartup(void)
{
    const char *start = asked();
    void *said = CreateEventA(0, 0, 0, CHILD_EVENT);

    if (start != 0) {
        say_where(start);
        SetEvent(said);
        ExitProcess(0);
    }
    SetCurrentDirectoryA("C:\\START");
    for (unsigned int index = 0; index < sizeof(starts) / sizeof(starts[0]); index++) {
        command = starts[index].command;
        SetTimer(0, 0, LOOK_MS, (void *) look);
        RunFileDlg(0, 0, starts[index].folder, 0, 0, starts[index].flags);
        if (WaitForSingleObject(said, CHILD_WAIT_MS) != WAIT_OBJECT_0) {
            ExitProcess(EXIT_NO_CHILD);
        }
    }
    ExitProcess(EXIT_RAN);
}
