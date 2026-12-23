/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Hot keys (ADR-665) where Q113HOT and Q113HOTM, one thread of one program,
 * say nothing: a key another program has, keys pressed while another program
 * has the focus, what a thread and a program leave when they end, and more
 * keys than a page of memory holds, all left for the program's end to take.
 * The program starts itself with "/child"; each says what it is told.
 */

#include "app_support.h"

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WM_KEYFIRST 0x0100U
#define WM_KEYLAST 0x0108U
#define WM_HOTKEY 0x0312U
#define PM_REMOVE 0x0001U
#define KEYEVENTF_KEYUP 0x0002UL

#define MOD_ALT 1U
#define MOD_CONTROL 2U
#define MOD_SHIFT 4U

#define VK_SHIFT 0x10UL
#define VK_CONTROL 0x11UL
#define VK_F5 0x74UL
#define VK_F7 0x76UL
#define VK_F8 0x77UL
#define VK_F11 0x7AUL
#define VK_F12 0x7BUL

#define SCAN_CONTROL 0x1DUL
#define SCAN_SHIFT 0x2AUL
#define SCAN_F5 0x3FUL
#define SCAN_F7 0x41UL
#define SCAN_F11 0x57UL
#define SCAN_F12 0x58UL

#define READY_EVENT "F95_HOT_KEY_READY"
#define WAIT_MS 15000UL
#define TOLD_MS 300UL

/* A key for each of these with each of the eight sets of modifiers. */
#define MANY_FIRST 0x30U
#define MANY_LAST 0x7FU
#define MANY_SETS 8U
#define MANY_ID 1000U

typedef struct
{
    unsigned int style;
    void *procedure;
    int class_extra;
    int window_extra;
    void *instance;
    void *icon;
    void *cursor;
    void *background;
    const char *menu;
    const char *name;
} WindowClass;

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
    unsigned long size;
    void *unused[10];
    unsigned long flags;
    unsigned short show;
    unsigned short extra;
    void *more[4];
} StartupInfo;

typedef struct
{
    void *process;
    void *thread;
    unsigned long process_id;
    unsigned long thread_id;
} ProcessInformation;

__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpAttributes, int bManual, int bInitial,
                                                   const char *lpName);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   StartupInfo *lpStartupInfo,
                                                   ProcessInformation *lpProcessInformation);
__declspec(dllimport) void *__stdcall CreateThread(void *lpAttributes, unsigned long dwStackSize,
                                                   void *lpStart, void *lpParameter,
                                                   unsigned long dwFlags, unsigned long *lpId);
__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void *__stdcall OpenEventA(unsigned long dwDesiredAccess, int bInheritHandle,
                                                 const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                 unsigned int max, unsigned int remove);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WindowClass *lpWndClass);
__declspec(dllimport) int __stdcall RegisterHotKey(void *hWnd, int id, unsigned int fsModifiers,
                                                   unsigned int vk);
__declspec(dllimport) int __stdcall UnregisterHotKey(void *hWnd, int id);
__declspec(dllimport) void __stdcall keybd_event(unsigned long bVk, unsigned long bScan,
                                                 unsigned long dwFlags,
                                                 unsigned long dwExtraInfo);

static const char *who = "parent";
static int ended;

static char line[96];
static unsigned long used;

static void put(const char *text)
{
    while (*text != '\0' && used < sizeof(line) - 2) {
        line[used++] = *text++;
    }
}

static void put_number(unsigned long value)
{
    char digits[11];

    app_dec(value, digits);
    put(digits);
}

static void put_hex(unsigned long value)
{
    char digits[9];

    app_hex8(value, digits);
    put(digits);
}

static void end_line(void)
{
    unsigned long written;

    line[used++] = '\r';
    line[used++] = '\n';
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
    used = 0;
}

static void say(const char *what, unsigned long answer)
{
    put(who);
    put(": ");
    put(what);
    put(" ");
    put_number(answer);
    end_line();
}

static void say_message(const char *whose, const MSG *message)
{
    put(who);
    put(whose);
    put_hex(message->message);
    put(" ");
    put_hex(message->wParam);
    put(" ");
    put_hex((unsigned long) message->lParam);
    end_line();
}

static long __stdcall proc(void *window, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_HOTKEY || (message >= WM_KEYFIRST && message <= WM_KEYLAST)) {
        MSG told;

        told.message = message;
        told.wParam = wparam;
        told.lParam = lparam;
        say_message(" window: ", &told);
        return 0;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void *make_window(int left)
{
    static WindowClass class_of;

    class_of.procedure = (void *) proc;
    class_of.instance = GetModuleHandleA(0);
    class_of.name = "F95_HOT_KEY";
    RegisterClassA(&class_of);

    return CreateWindowExA(0, "F95_HOT_KEY", who, WS_OVERLAPPEDWINDOW | WS_VISIBLE, left, 60, 200,
                           120, 0, 0, class_of.instance, 0);
}

/* The messages of a while, those of the thread alone said here; the child's own key ends it. */
static void pump(unsigned long milliseconds)
{
    unsigned long start = GetTickCount();
    MSG message;

    while (!ended && GetTickCount() - start < milliseconds) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            if (message.hwnd == 0) {
                say_message(" thread: ", &message);
                ended = message.message == WM_HOTKEY;
            }
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
}

static void press(unsigned long vk, unsigned long scan)
{
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

static void with_control(unsigned long vk, unsigned long scan)
{
    keybd_event(VK_CONTROL, SCAN_CONTROL, 0, 0);
    press(vk, scan);
    keybd_event(VK_CONTROL, SCAN_CONTROL, KEYEVENTF_KEYUP, 0);
}

/* What the parent has it cannot have; it ends by its own key, letting neither go. */
static void run_child(void)
{
    void *ready = OpenEventA(0x001F0003UL, 0, READY_EVENT);
    void *window;

    who = "child";
    window = make_window(320);
    pump(TOLD_MS);
    say("in front", GetForegroundWindow() == window);
    say("the parent's Ctrl+F11", (unsigned long) RegisterHotKey(window, 4, MOD_CONTROL, VK_F11));
    say("Ctrl+F12", (unsigned long) RegisterHotKey(window, 5, MOD_CONTROL, VK_F12));
    say("F7", (unsigned long) RegisterHotKey(0, 6, 0, VK_F7));
    SetEvent(ready);
    pump(WAIT_MS);
    ExitProcess(0);
}

static unsigned long __stdcall run_thread(void *unused)
{
    (void) unused;
    say("a thread's Alt+F8", (unsigned long) RegisterHotKey(0, 3, MOD_ALT, VK_F8));

    return 0;
}

static void other_program(void *window)
{
    static char command[] = "APP.EXE /child";
    static StartupInfo startup;
    ProcessInformation started;
    void *ready = CreateEventA(0, 1, 0, READY_EVENT);

    say("Ctrl+F11", (unsigned long) RegisterHotKey(window, 1, MOD_CONTROL, VK_F11));
    startup.size = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        say("child started", 0);
        return;
    }
    say("child ready", WaitForSingleObject(ready, WAIT_MS) == 0);
    say("the child's Ctrl+F12", (unsigned long) RegisterHotKey(window, 2, MOD_CONTROL, VK_F12));
    with_control(VK_F11, SCAN_F11);
    with_control(VK_F12, SCAN_F12);
    pump(TOLD_MS);
    press(VK_F7, SCAN_F7);
    say("child ended", WaitForSingleObject(started.process, WAIT_MS) == 0);
    CloseHandle(started.thread);
    CloseHandle(started.process);
    CloseHandle(ready);
    say("Ctrl+F12 after it", (unsigned long) RegisterHotKey(window, 2, MOD_CONTROL, VK_F12));
}

static void other_thread(void *window)
{
    unsigned long id;
    void *thread = CreateThread(0, 0, (void *) run_thread, 0, 0, &id);

    WaitForSingleObject(thread, WAIT_MS);
    CloseHandle(thread);
    say("Alt+F8 after it", (unsigned long) RegisterHotKey(window, 3, MOD_ALT, VK_F8));
}

static int many_id(unsigned int modifiers, unsigned int vk)
{
    return (int) (MANY_ID + modifiers * 0x100U + vk);
}

/* All but the three it has; one pressed; every other one let go, and the rest left. */
static void many(void *window)
{
    unsigned long registered = 0;
    unsigned long released = 0;

    for (unsigned int modifiers = 0; modifiers < MANY_SETS; modifiers++) {
        for (unsigned int vk = MANY_FIRST; vk <= MANY_LAST; vk++) {
            registered += (unsigned long) RegisterHotKey(window, many_id(modifiers, vk), modifiers,
                                                         vk);
        }
    }
    say("more keys", registered);
    keybd_event(VK_SHIFT, SCAN_SHIFT, 0, 0);
    with_control(VK_F5, SCAN_F5);
    keybd_event(VK_SHIFT, SCAN_SHIFT, KEYEVENTF_KEYUP, 0);
    pump(TOLD_MS);
    for (unsigned int modifiers = 0; modifiers < MANY_SETS; modifiers++) {
        for (unsigned int vk = MANY_FIRST; vk <= MANY_LAST; vk += 2) {
            released += (unsigned long) UnregisterHotKey(window, many_id(modifiers, vk));
        }
    }
    say("of them let go", released);
}

void mainCRTStartup(void)
{
    const char *at = GetCommandLineA();
    void *window;

    while (*at != '\0' && *at != '/') {
        at++;
    }
    if (*at == '/') {
        run_child();
    }
    window = make_window(40);
    pump(TOLD_MS);
    other_program(window);
    other_thread(window);
    many(window);
    ExitProcess(0);
}
