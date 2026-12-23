/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * AttachThreadInput (ADR-666) between two programs, where Q113ATT's two
 * threads of one say nothing: the other's cursor, which is how a program
 * draws the pointer into a picture of the screen; its focus, active window
 * and capture; what each is told as the focus goes from one to the other;
 * which window Alt+F4 closes;
 * that one told late undoes nothing done since; a third thread attached to
 * the first; and what the end of one undoes. The program starts itself with
 * "/child", which does what it is sent to do; each has a window with a box in
 * it, and the child a form as well.
 */

#include "app_support.h"

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CHILD 0x40000000UL
#define WM_SETFOCUS 0x0007U
#define WM_KILLFOCUS 0x0008U
#define WM_SYSKEYDOWN 0x0104U
#define WM_INITDIALOG 0x0110U
#define WM_SYSCOMMAND 0x0112U
#define SC_CLOSE 0xF060U
#define VK_F4 0x73U
#define KEY_ALT_HELD 0x20000000L
#define PM_REMOVE 0x0001U
#define GW_CHILD 5U

#define IDC_ARROW ((const char *) 32512UL)
#define IDC_WAIT ((const char *) 32514UL)
#define IDC_CROSS ((const char *) 32515UL)

/* What the parent sends the child's window. */
#define ASK_SAY 0x8001U
#define ASK_CAPTURE 0x8002U
#define ASK_RELEASE 0x8003U
#define ASK_END 0x8004U
#define ASK_FORM 0x8005U

#define ID_FIRST 101
#define ID_SECOND 102

#define CLASS_NAME "F95_ATTACH"
#define READY_EVENT "F95_ATTACH_READY"
#define WAIT_MS 15000UL
#define SETTLE_MS 200UL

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
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void *__stdcall OpenEventA(unsigned long dwDesiredAccess, int bInheritHandle,
                                                 const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

__declspec(dllimport) int __stdcall AttachThreadInput(unsigned long idAttach,
                                                      unsigned long idAttachTo, int fAttach);
__declspec(dllimport) void *__stdcall CreateDialogIndirectParamA(void *hInstance,
                                                                 const void *lpTemplate,
                                                                 void *hWndParent,
                                                                 void *lpDialogFunc,
                                                                 long dwInitParam);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) void *__stdcall GetCapture(void);
__declspec(dllimport) void *__stdcall GetCursor(void);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) void *__stdcall GetFocus(void);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) void *__stdcall LoadCursorA(void *hInstance, const char *lpCursorName);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                 unsigned int max, unsigned int remove);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WindowClass *lpWndClass);
__declspec(dllimport) int __stdcall ReleaseCapture(void);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall SetActiveWindow(void *hWnd);
__declspec(dllimport) void *__stdcall SetCapture(void *hWnd);
__declspec(dllimport) void *__stdcall SetCursor(void *hCursor);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);

/* A shown popup with a caption, "form", holding two edits. Every item starts on a DWORD. */
/* clang-format off: one line for the header, one for each item. */
__attribute__((aligned(4))) static const unsigned short layout[] = {
    0x0080, 0x90C0, 0x0000, 0x0000, 2, 10, 90, 120, 60, 0, 0, 'f', 'o', 'r', 'm', 0,
    0x0080, 0x5081, 0x0000, 0x0000, 5, 5, 60, 12, ID_FIRST, 0xFFFF, 0x0081, 0, 0, 0,
    0x0080, 0x5081, 0x0000, 0x0000, 5, 25, 60, 12, ID_SECOND, 0xFFFF, 0x0081, 0, 0, 0,
};
/* clang-format on */

static const char *who = "parent";
static int ended;

/* The two programs' windows and boxes, as each finds them. */
static void *parent_window;
static void *parent_box;
static void *child_window;
static void *child_box;
static void *form;
static void *second_edit;

static char line[128];
static unsigned long used;

static void put(const char *text)
{
    while (*text != '\0' && used < sizeof(line) - 2) {
        line[used++] = *text++;
    }
}

static void end_line(void)
{
    unsigned long written;

    line[used++] = '\r';
    line[used++] = '\n';
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
    used = 0;
}

static void begin_line(const char *what)
{
    put(who);
    put(": ");
    put(what);
}

static const char *name_of(void *window)
{
    if (window == 0) {
        return "none";
    }
    if (window == parent_window) {
        return "parent";
    }
    if (window == parent_box) {
        return "parent's box";
    }
    if (window == child_window) {
        return "child";
    }
    if (window == form) {
        return "form";
    }
    if (window == second_edit) {
        return "second edit";
    }

    return window == child_box ? "child's box" : "another";
}

static void put_cursor(void *cursor)
{
    if (cursor == LoadCursorA(0, IDC_ARROW)) {
        put("arrow");
    } else if (cursor == LoadCursorA(0, IDC_WAIT)) {
        put("wait");
    } else if (cursor == LoadCursorA(0, IDC_CROSS)) {
        put("cross");
    } else {
        put("another");
    }
}

static void say_answer(const char *what, int answer)
{
    begin_line(what);
    put(answer ? " yes" : " no");
    end_line();
}

static void say_window(const char *what, void *window)
{
    begin_line(what);
    put(" ");
    put(name_of(window));
    end_line();
}

static void say_input(const char *when)
{
    begin_line(when);
    put(" focus ");
    put(name_of(GetFocus()));
    put(", active ");
    put(name_of(GetActiveWindow()));
    put(", capture ");
    put(name_of(GetCapture()));
    put(", cursor ");
    put_cursor(GetCursor());
    end_line();
}

static void find_windows(void)
{
    parent_window = FindWindowA(CLASS_NAME, "parent");
    child_window = FindWindowA(CLASS_NAME, "child");
    parent_box = GetWindow(parent_window, GW_CHILD);
    child_box = child_window != 0 ? GetWindow(child_window, GW_CHILD) : 0;
    form = FindWindowA(0, "form");
    second_edit = form != 0 ? GetDlgItem(form, ID_SECOND) : 0;
}

static int __stdcall form_proc(void *box, unsigned int message, unsigned int wparam, long lparam)
{
    (void) box;
    (void) wparam;
    (void) lparam;

    return message == WM_INITDIALOG;
}

/* The form, behind the window again, with its first edit to give the focus back to. */
static void make_form(void *window)
{
    void *made = CreateDialogIndirectParamA(GetModuleHandleA(0), layout, 0, (void *) form_proc, 0);

    SetForegroundWindow(made);
    SetFocus(GetDlgItem(made, ID_FIRST));
    SetForegroundWindow(window);
    find_windows();
}

static long __stdcall proc(void *window, unsigned int message, unsigned int wparam, long lparam)
{
    switch (message) {
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            find_windows();
            begin_line(name_of(window));
            put(message == WM_SETFOCUS ? " has the focus from " : " loses the focus to ");
            put(name_of((void *) wparam));
            end_line();
            return 0;
        case WM_SYSCOMMAND:
            if ((wparam & 0xFFF0U) == SC_CLOSE) {
                begin_line(name_of(window));
                put(" is asked to close");
                end_line();
                return 0;
            }
            return DefWindowProcA(window, message, wparam, lparam);
        case ASK_SAY:
            say_input("asked,");
            return 0;
        case ASK_CAPTURE:
            SetCapture(GetWindow(window, GW_CHILD));
            return 0;
        case ASK_RELEASE:
            ReleaseCapture();
            return 0;
        case ASK_FORM:
            make_form(window);
            return 0;
        case ASK_END:
            ended = 1;
            return 0;
        default:
            return DefWindowProcA(window, message, wparam, lparam);
    }
}

static void *make_window(int left)
{
    static WindowClass class_of;
    void *window;

    class_of.procedure = (void *) proc;
    class_of.instance = GetModuleHandleA(0);
    class_of.name = CLASS_NAME;
    RegisterClassA(&class_of);
    window = CreateWindowExA(0, CLASS_NAME, who, WS_OVERLAPPEDWINDOW | WS_VISIBLE, left, 60, 200,
                             120, 0, 0, class_of.instance, 0);
    CreateWindowExA(0, CLASS_NAME, "box", WS_CHILD | WS_VISIBLE, 10, 10, 80, 30, window, 0,
                    class_of.instance, 0);

    return window;
}

static void pump(unsigned long milliseconds)
{
    unsigned long start = GetTickCount();
    MSG message;

    while (!ended && GetTickCount() - start < milliseconds) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
}

static void run_child(void)
{
    void *ready = OpenEventA(0x001F0003UL, 0, READY_EVENT);
    void *window;

    who = "child";
    window = make_window(320);
    pump(SETTLE_MS);
    SetFocus(GetWindow(window, GW_CHILD));
    SetCursor(LoadCursorA(0, IDC_WAIT));
    SetEvent(ready);
    pump(WAIT_MS);
    ExitProcess(0);
}

/* Attached to the first thread alone, it sees what that one is attached to; it ends attached. */
static unsigned long __stdcall third(void *first)
{
    MSG message;

    PeekMessageA(&message, 0, 0, 0, 0);
    say_input("third, alone,");
    say_answer("third attached to the first",
               AttachThreadInput(GetCurrentThreadId(), (unsigned long) first, 1));
    say_input("third, attached,");

    return 0;
}

/* The parent's window given Alt+F4 while the child is in front. */
static void close_key(void)
{
    SendMessageA(parent_window, WM_SYSKEYDOWN, VK_F4, KEY_ALT_HELD);
    pump(SETTLE_MS);
}

static void focus_between(void)
{
    say_window("its box given the focus, from", SetFocus(parent_box));
    pump(SETTLE_MS);
    say_input("then,");
    SendMessageA(child_window, ASK_SAY, 0, 0);
    say_window("the focus taken, from", SetFocus(0));
    say_input("then,");
    say_window("the child's box given it, from", SetFocus(child_box));
    pump(SETTLE_MS);
    SendMessageA(child_window, ASK_SAY, 0, 0);
    say_window("its window made active, after", SetActiveWindow(parent_window));
    pump(SETTLE_MS);
    say_window("the child's made active, after", SetActiveWindow(child_window));
    /* Its own thread gives it the focus, once it runs. */
    for (unsigned long start = GetTickCount();
         GetFocus() == 0 && GetTickCount() - start < WAIT_MS;) {
        pump(SETTLE_MS);
    }
    say_input("then,");
}

/*
 * The child hears of what is done to its windows once it runs. By then its
 * window is behind again, or the focus is where it was put since.
 */
static void told_late(void)
{
    SetActiveWindow(parent_window);
    pump(SETTLE_MS);
    SetActiveWindow(child_window);
    SetActiveWindow(parent_window);
    pump(SETTLE_MS);
    SendMessageA(child_window, ASK_SAY, 0, 0);
    SendMessageA(child_window, ASK_FORM, 0, 0);
    find_windows();
    SetFocus(second_edit);
    pump(SETTLE_MS);
    SendMessageA(child_window, ASK_SAY, 0, 0);
}

void mainCRTStartup(void)
{
    static char command[] = "APP.EXE /child";
    static StartupInfo startup;
    ProcessInformation started;
    const char *at = GetCommandLineA();
    unsigned long own = GetCurrentThreadId();
    unsigned long id;
    void *ready;
    void *thread;

    while (*at != '\0' && *at != '/') {
        at++;
    }
    if (*at == '/') {
        run_child();
    }
    ready = CreateEventA(0, 1, 0, READY_EVENT);
    make_window(40);
    pump(SETTLE_MS);
    startup.size = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        ExitProcess(1);
    }
    say_answer("child ready", WaitForSingleObject(ready, WAIT_MS) == 0);
    pump(SETTLE_MS);
    find_windows();
    say_input("before,");
    say_window("nobody given the focus, from", SetFocus(0));
    close_key();

    say_answer("attached", AttachThreadInput(own, started.thread_id, 1));
    say_input("attached,");
    close_key();
    SetCursor(LoadCursorA(0, IDC_CROSS));
    SendMessageA(child_window, ASK_CAPTURE, 0, 0);
    SendMessageA(child_window, ASK_SAY, 0, 0);
    say_input("then,");
    SendMessageA(child_window, ASK_RELEASE, 0, 0);
    thread = CreateThread(0, 0, (void *) third, (void *) own, 0, &id);
    WaitForSingleObject(thread, WAIT_MS);
    CloseHandle(thread);
    say_input("after it,");
    focus_between();
    told_late();
    say_answer("detached", AttachThreadInput(own, started.thread_id, 0));
    say_input("detached,");

    say_answer("attached again", AttachThreadInput(own, started.thread_id, 1));
    SendMessageA(child_window, ASK_END, 0, 0);
    WaitForSingleObject(started.process, WAIT_MS);
    pump(SETTLE_MS);
    say_answer("still attached", AttachThreadInput(own, started.thread_id, 0));
    say_input("the child gone,");
    CloseHandle(started.thread);
    CloseHandle(started.process);
    CloseHandle(ready);
    ExitProcess(0);
}
