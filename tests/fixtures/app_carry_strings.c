/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Texts sent to another process's windows (ADR-287), as W1 saw a 16-bit
 * task add to another's list box: from a child process, LB_ADDSTRING and
 * LB_FINDSTRINGEXACT to a list box, CB_ADDSTRING to a combo box,
 * EM_REPLACESEL to a multi-line edit, and a broadcast WM_WININICHANGE naming a
 * section, each reaching this process as a text it reads; an owner-drawn
 * list without LBS_HASSTRINGS keeps its lParam as data; CB_GETLBTEXT's
 * item comes back to the child. Then texts past 255 characters: a
 * 1,000-character WM_SETTEXT and WM_GETTEXT, and a SendMessageTimeoutA that
 * gives up while the window still answers, whose text still arrives. It
 * reports through its exit status (ADR-029).
 *
 * The child is this same program, so its literals lie at the parent's own
 * addresses: a text sent from one would read right in the parent even if it
 * were never carried. Each is sent from the child's stack instead, where the
 * parent keeps something else.
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName, const char *lpWindowName);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);

__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) long __stdcall SendMessageTimeoutA(void *hWnd, unsigned int Msg,
                                                         unsigned int wParam, long lParam,
                                                         unsigned int fuFlags, unsigned int uTimeout,
                                                         unsigned long *lpdwResult);
__declspec(dllimport) int __stdcall GetWindowTextLengthA(void *hWnd);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define PM_REMOVE 0x0001U
#define WAIT_TIMEOUT 0x00000102UL
#define WM_WININICHANGE 0x001AU
#define EM_REPLACESEL 0x00C2U
#define LB_ADDSTRING 0x0180U
#define LB_GETTEXT 0x0189U
#define LB_FINDSTRINGEXACT 0x01A2U
#define LB_GETITEMDATA 0x0199U
#define CB_ADDSTRING 0x0143U
#define CB_GETLBTEXT 0x0148U
#define LBS_OWNERDRAWFIXED 0x0010UL
#define CBS_DROPDOWNLIST 0x0003UL
#define ES_MULTILINE 0x0004UL
#define HWND_BROADCAST ((void *) 0xFFFF)
#define ITEM_DATA 0x12345678L
#define LIST_ID 1
#define DATA_ID 2
#define COMBO_ID 3
#define EDIT_ID 4
#define LONG_ID 5
#define SLOW_ID 6
#define WM_SETTEXT 0x000CU
#define WM_GETTEXT 0x000DU
#define LONG_TEXT 1000
#define SMTO_NORMAL 0x0000U

static const char class_name[] = "F95_CARRY";
static char section[64];
static char text[64];
static char long_text[LONG_TEXT + 1];
static char long_back[2 * LONG_TEXT];
static void *slow_window;

/* @p length letters that differ from their neighbours, so a cut shows. */
static const char *letters(int length)
{
    for (int at = 0; at < length; at++) {
        long_text[at] = (char) ('a' + at % 26);
    }
    long_text[length] = '\0';

    return long_text;
}

static int letters_back(const char *back, int length)
{
    for (int at = 0; at < length; at++) {
        if (back[at] != (char) ('a' + at % 26)) {
            return 0;
        }
    }

    return back[length] == '\0';
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_WININICHANGE && lparam != 0) {
        const char *name = (const char *) lparam;
        unsigned long at = 0;

        for (; at + 1 < sizeof(section) && name[at] != '\0'; at++) {
            section[at] = name[at];
        }
        section[at] = '\0';
        return 0;
    }
    /* The slow window takes its time over a text, longer than its sender waits. */
    if (message == WM_SETTEXT && hwnd == slow_window) {
        Sleep(1000);
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int has_word(const char *word)
{
    const char *line = GetCommandLineA();
    unsigned long i;

    for (; *line != '\0'; line++) {
        for (i = 0; word[i] != '\0' && line[i] == word[i]; i++) {
        }
        if (word[i] == '\0') {
            return 1;
        }
    }

    return 0;
}

/* @p text copied into @p buffer, its address as a message's lParam. */
static long on_stack(char *buffer, const char *text)
{
    int at = 0;

    do {
        buffer[at] = text[at];
    } while (text[at++] != '\0');

    return (long) buffer;
}

/* The sending part: each text sent, each answer checked, the combo's item read back. */
static void sender(void)
{
    char sent[32];
    void *host = FindWindowA(class_name, "carry");
    void *list = host != 0 ? GetDlgItem(host, LIST_ID) : 0;
    void *data = host != 0 ? GetDlgItem(host, DATA_ID) : 0;
    void *combo = host != 0 ? GetDlgItem(host, COMBO_ID) : 0;
    void *edit = host != 0 ? GetDlgItem(host, EDIT_ID) : 0;
    int right = list != 0 && data != 0 && combo != 0 && edit != 0;

    right = right && SendMessageA(list, LB_ADDSTRING, 0, on_stack(sent, "carried item")) == 0 &&
            SendMessageA(list, LB_ADDSTRING, 0, on_stack(sent, "second item")) == 1 &&
            SendMessageA(list, LB_FINDSTRINGEXACT, (unsigned int) -1,
                         on_stack(sent, "second item")) == 1;
    right = right && SendMessageA(data, LB_ADDSTRING, 0, ITEM_DATA) == 0;
    right = right && SendMessageA(combo, CB_ADDSTRING, 0, on_stack(sent, "combo item")) == 0;
    SendMessageA(edit, EM_REPLACESEL, 0, on_stack(sent, "replaced"));
    SendMessageA(HWND_BROADCAST, WM_WININICHANGE, 0, on_stack(sent, "CarrySection"));
    app_fill(text, 0, sizeof(text));
    right = right && SendMessageA(combo, CB_GETLBTEXT, 0, (long) text) == 10 &&
            app_text_equal(text, "combo item");

    void *long_window = host != 0 ? GetDlgItem(host, LONG_ID) : 0;
    void *slow = host != 0 ? GetDlgItem(host, SLOW_ID) : 0;
    unsigned long answer = 0;
    int long_right = long_window != 0 && slow != 0;

    /* A static answers WM_SETTEXT with DefWindowProcA's 0, as on Windows 95 (Q10CHILD). */
    SendMessageA(long_window, WM_SETTEXT, 0, (long) letters(LONG_TEXT));

    app_fill(long_back, 'x', sizeof(long_back));
    long_right = long_right &&
                 SendMessageA(long_window, WM_GETTEXT, sizeof(long_back), (long) long_back) ==
                     LONG_TEXT &&
                 letters_back(long_back, LONG_TEXT);
    long_right = long_right && SendMessageTimeoutA(slow, WM_SETTEXT, 0, (long) letters(LONG_TEXT),
                                                   SMTO_NORMAL, 300, &answer) == 0;

    ExitProcess(right ? (long_right ? 1U : 3U) : 2U);
}

static void *control(void *host, const char *kind, unsigned long style, int id)
{
    return CreateWindowExA(0, kind, "", WS_CHILD | style, 0, 0, 100, 60, host, (void *) id,
                           GetModuleHandleA(0), 0);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    char command[] = "APP.EXE /sender";
    unsigned long checks = 0;
    unsigned long code = 0;

    if (has_word("/sender")) {
        sender();
    }

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = class_name;
    RegisterClassA(&window_class);

    void *host = CreateWindowExA(0, class_name, "carry", WS_POPUP, 0, 0, 300, 200, 0, 0,
                                 GetModuleHandleA(0), 0);
    void *list = control(host, "LISTBOX", 0, LIST_ID);
    void *data = control(host, "LISTBOX", LBS_OWNERDRAWFIXED, DATA_ID);
    void *combo = control(host, "COMBOBOX", CBS_DROPDOWNLIST, COMBO_ID);
    void *edit = control(host, "EDIT", ES_MULTILINE, EDIT_ID);
    void *long_window = control(host, "STATIC", 0, LONG_ID);

    slow_window = CreateWindowExA(0, class_name, "", WS_CHILD, 0, 0, 10, 10, host,
                                  (void *) SLOW_ID, GetModuleHandleA(0), 0);

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (host != 0 && list != 0 && data != 0 && combo != 0 && edit != 0 && long_window != 0 &&
        slow_window != 0 &&
        CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        MSG message;

        /* The windows answer the sends as they come, until the sender has ended. */
        while (WaitForSingleObject(started.hProcess, 10) == WAIT_TIMEOUT) {
            while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
                DispatchMessageA(&message);
            }
        }
        GetExitCodeProcess(started.hProcess, &code);
        CloseHandle(started.hThread);
        CloseHandle(started.hProcess);
    }

    app_fill(text, 0, sizeof(text));
    if (SendMessageA(list, LB_GETTEXT, 0, (long) text) == 12 && app_text_equal(text, "carried item")) {
        checks |= APP_CARRY_LIST;
    }
    if (SendMessageA(data, LB_GETITEMDATA, 0, 0) == ITEM_DATA) {
        checks |= APP_CARRY_DATA;
    }
    app_fill(text, 0, sizeof(text));
    if (SendMessageA(combo, CB_GETLBTEXT, 0, (long) text) == 10 &&
        app_text_equal(text, "combo item")) {
        checks |= APP_CARRY_COMBO;
    }
    if (GetWindowTextA(edit, text, sizeof(text)) == 8 && app_text_equal(text, "replaced")) {
        checks |= APP_CARRY_EDIT;
    }
    if (app_text_equal(section, "CarrySection")) {
        checks |= APP_CARRY_SECTION;
    }
    if (code == 1 || code == 3) {
        checks |= APP_CARRY_ANSWERS;
    }
    if (code == 1 && GetWindowTextLengthA(long_window) == LONG_TEXT) {
        checks |= APP_CARRY_LONG;
    }
    /* The text the sender gave up on arrived all the same, once the window took it. */
    if (code == 1 && GetWindowTextLengthA(slow_window) == LONG_TEXT) {
        checks |= APP_CARRY_GAVE_UP;
    }

    DestroyWindow(host);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
