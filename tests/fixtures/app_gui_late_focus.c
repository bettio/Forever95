/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window told that it is active, whose thread answers late: before
 * DefWindowProcA gives it the focus, another thread's window has taken the
 * foreground, and with it the keyboard, which stays there. The same for a
 * dialog, which gives the focus back to the control that had it. Events hold
 * each window inside its WM_ACTIVATE until the other one is in front, so the
 * order is always this. Activated again, the window has the focus as any
 * other.
 *
 * And a dialog another thread's window took the foreground from, which hears
 * of it as its thread looks for messages: it has the control that had the
 * focus again as it comes back, with what was selected in it, also when the
 * program shows a toolbar of its own on the way.
 *
 * And a dialog that stays in front while another thread gives the focus to a
 * window that is never shown, as an installer does as it closes: it has the
 * focus again once that window, its thread or its process goes, or SetFocus
 * takes it back. One that is shown comes to the front, and has it then; the
 * dialog behind it gets nothing as it goes. It reports through its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned int style;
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
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                  int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, void *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall CreateDialogIndirectParamA(void *hInstance,
                                                                const void *lpTemplate,
                                                                void *hWndParent,
                                                                void *lpDialogFunc,
                                                                long dwInitParam);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void *__stdcall GetFocus(void);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define SW_HIDE 0
#define SW_SHOWNORMAL 1
#define SW_SHOW 5
#define SW_SHOWMINNOACTIVE 7
#define SW_RESTORE 9
#define GW_HWNDNEXT 2U
#define PM_REMOVE 0x0001U
#define WM_ACTIVATE 0x0006U
#define WM_SETTEXT 0x000CU
#define WM_ACTIVATEAPP 0x001CU
#define WM_NCDESTROY 0x0082U
#define WM_GETDLGCODE 0x0087U
#define DLGC_DEFPUSHBUTTON 0x0010L
#define DLGC_UNDEFPUSHBUTTON 0x0020L
#define EM_GETSEL 0x00B0U
#define EM_SETSEL 0x00B1U
#define WM_INITDIALOG 0x0110U
#define ID_FIRST 101
#define ID_SECOND 102
#define ID_BUTTON 103
#define WAIT_MS 20000UL

/* A popup with a caption, not WS_VISIBLE, holding two edits and a default button. Every item
 * starts on a DWORD. */
/* clang-format off: one line for the header, one for each item. */
__attribute__((aligned(4))) static const unsigned short layout[] = {
    0x0080, 0x80C0, 0x0000, 0x0000, 3, 10, 90, 120, 60, 0, 0, 0,
    0x0080, 0x5081, 0x0000, 0x0000, 5, 5, 60, 12, ID_FIRST, 0xFFFF, 0x0081, 0, 0, 0,
    0x0080, 0x5081, 0x0000, 0x0000, 5, 25, 60, 12, ID_SECOND, 0xFFFF, 0x0081, 0, 0, 0,
    0x0001, 0x5001, 0x0000, 0x0000, 75, 5, 35, 12, ID_BUTTON, 0xFFFF, 0x0080, 0, 0, 0,
};
/* clang-format on */

/* The window is told; the other is in front; the window has answered; the other has looked. */
static void *told;
static void *taken;
static void *answered;
static void *looked;
static volatile int held;

static void *front;
static volatile unsigned long checks;

/* The other thread is asked for a window at the front, and has put it there. */
static void *asked;
static void *done;
static void *volatile wanted;

/* The program's toolbar, which its window hides while another program is in front, as games do. */
static void *toolbar;

/* What had the focus as the dialog was told that it is no longer active, with a control gone. */
static int listening;
static void *kept;
static void *doomed;

/* Inside a WM_ACTIVATE: the other thread's window takes the foreground before it is answered. */
static void answer_late(unsigned int message, unsigned int wparam)
{
    if (message == WM_ACTIVATE && (wparam & 0xFFFFU) != 0 && held) {
        held = 0;
        SetEvent(told);
        WaitForSingleObject(taken, WAIT_MS);
    }
}

/* A window that takes the focus back as it goes; one that leaves it where it is in front. */
static void *volatile clinging;
static void *volatile quiet;

static long __stdcall late_procedure(void *window, unsigned int message, unsigned int wparam,
                                     long lparam)
{
    if (message == WM_NCDESTROY && window == clinging) {
        SetFocus(window);
    }
    if (message == WM_ACTIVATE && window == quiet) {
        return 0;
    }
    answer_late(message, wparam);
    if (message == WM_ACTIVATEAPP && toolbar != 0) {
        ShowWindow(toolbar, wparam != 0 ? SW_SHOWNORMAL : SW_HIDE);
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static int __stdcall late_dialog(void *box, unsigned int message, unsigned int wparam, long lparam)
{
    (void) box;
    (void) lparam;
    answer_late(message, wparam);
    if (message == WM_ACTIVATE && (wparam & 0xFFFFU) == 0 && listening) {
        if (doomed != 0) {
            DestroyWindow(doomed);
        }
        kept = GetFocus();
    }

    return message == WM_INITDIALOG;
}

static void *make_window(const char *title, int x)
{
    return CreateWindowExA(0, "F95_LATE", title, WS_OVERLAPPEDWINDOW, x, 20, 200, 120, 0, 0,
                           GetModuleHandleA(0), 0);
}

/* A window that is not shown, whose edit is given the focus: the edit. */
static void *hide_focus(void **hidden)
{
    void *inside;

    *hidden = make_window("Hidden", 240);
    inside = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE, 5, 5, 60, 20, *hidden, 0,
                             GetModuleHandleA(0), 0);
    SetFocus(inside);

    return inside;
}

static unsigned long __stdcall ending_thread(void *unused)
{
    void *hidden;

    (void) unused;
    (void) hide_focus(&hidden);

    return 0;
}

/* One that comes to the front with the focus it took, and ends there. */
static unsigned long __stdcall fronting_thread(void *unused)
{
    void *hidden;

    (void) unused;
    (void) hide_focus(&hidden);
    quiet = hidden;
    ShowWindow(hidden, SW_SHOW);

    return 0;
}

static void run_to_end(void *thread)
{
    void *running = CreateThread(0, 0, thread, 0, 0, 0);

    WaitForSingleObject(running, WAIT_MS);
    CloseHandle(running);
}

static void look(void)
{
    SetEvent(done);
    WaitForSingleObject(asked, WAIT_MS);
}

/* The focus taken behind the dialog in front, which looks at its own after each way it ends. */
static void take_behind(void)
{
    char line[] = "APP.EXE /behind";
    unsigned long startup[17] = {68};
    PROCESS_INFORMATION child;
    void *hidden;
    void *inside = hide_focus(&hidden);
    int had = GetFocus() == inside;

    look();
    DestroyWindow(hidden);

    (void) hide_focus(&hidden);
    clinging = hidden;
    DestroyWindow(hidden);
    look();

    inside = hide_focus(&hidden);
    had = had && GetFocus() == inside;
    SetFocus(0);
    look();
    DestroyWindow(hidden);

    run_to_end((void *) ending_thread);
    look();

    if (CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, startup, &child)) {
        WaitForSingleObject(child.hProcess, WAIT_MS);
        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
    }
    look();

    run_to_end((void *) fronting_thread);
    look();

    (void) hide_focus(&hidden);
    ShowWindow(hidden, SW_SHOW);
    if (had && GetForegroundWindow() == hidden && GetFocus() == hidden) {
        checks |= APP_GUI_LATE_FOCUS_SHOWN;
    }
    DestroyWindow(hidden);
}

/* The other window comes to the front when the late one is told, and is asked for the focus once
 * that one has answered. */
static void come_first(unsigned long check)
{
    if (WaitForSingleObject(told, WAIT_MS) != 0) {
        return;
    }
    ShowWindow(front, SW_SHOW);
    SetForegroundWindow(front);

    int first = GetForegroundWindow() == front && GetFocus() == front;

    SetEvent(taken);
    WaitForSingleObject(answered, WAIT_MS);
    if (first && GetForegroundWindow() == front && GetFocus() == front) {
        checks |= check;
    }
    SetEvent(looked);
}

static unsigned long __stdcall other_thread(void *unused)
{
    (void) unused;
    front = make_window("Front", 240);
    come_first(APP_GUI_LATE_FOCUS_WINDOW);
    come_first(APP_GUI_LATE_FOCUS_DIALOG);
    while (WaitForSingleObject(asked, WAIT_MS) == 0 && wanted != 0) {
        SetForegroundWindow(wanted);
        SetEvent(done);
    }
    DestroyWindow(front);
    take_behind();

    return 0;
}

/* The other thread brings a window to the front, and this one hears of it. */
static void brought(void *window)
{
    MSG message;

    wanted = window;
    SetEvent(asked);
    WaitForSingleObject(done, WAIT_MS);
    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static int selected(void *edit, unsigned int from, unsigned int to)
{
    return SendMessageA(edit, EM_GETSEL, 0, 0) == (long) (from | (to << 16));
}

/* Whether the dialog's button has the default frame, or none does. */
static int framed(void *box, long as)
{
    long code = SendMessageA(GetDlgItem(box, ID_BUTTON), WM_GETDLGCODE, 0, 0);

    return (code & (DLGC_DEFPUSHBUTTON | DLGC_UNDEFPUSHBUTTON)) == as;
}

static int lies_over(void *window, void *other)
{
    while (window != 0 && window != other) {
        window = GetWindow(window, GW_HWNDNEXT);
    }

    return window != 0;
}

/* The other thread goes on behind the dialog, until it has something to look at. */
static void let_behind(void)
{
    SetEvent(asked);
    WaitForSingleObject(done, WAIT_MS);
}

/* The dialog, whose second edit has the focus, leaves the front to the other thread and is back. */
static void leave_and_return(void *window, void *box)
{
    void *first = GetDlgItem(box, ID_FIRST);
    void *second = GetDlgItem(box, ID_SECOND);

    SendMessageA(second, WM_SETTEXT, 0, (long) "kept");
    SendMessageA(second, EM_SETSEL, 1, 3);
    kept = 0;
    listening = 1;
    brought(front);
    listening = 0;
    if (kept == second && GetFocus() == 0 && GetForegroundWindow() == front &&
        framed(box, DLGC_UNDEFPUSHBUTTON)) {
        checks |= APP_GUI_LATE_FOCUS_ASKED;
    }
    brought(box);
    if (GetForegroundWindow() == box && GetFocus() == second && selected(second, 1, 3) &&
        framed(box, DLGC_DEFPUSHBUTTON)) {
        checks |= APP_GUI_LATE_FOCUS_KEPT;
    }

    /* Another control has the focus the next time, so another one is given back. */
    SetFocus(first);
    brought(front);
    brought(box);

    int other_one = GetFocus() == first;

    /* Told twice that it is not active, the dialog keeps what it kept the first time. */
    SendMessageA(box, WM_ACTIVATE, 0, 0);
    SetFocus(second);
    brought(front);
    brought(box);
    other_one = other_one && GetFocus() == first;

    /* An icon keeps it until it is a window again. */
    SetFocus(second);
    brought(front);
    ShowWindow(box, SW_SHOWMINNOACTIVE);
    brought(box);
    other_one = other_one && GetFocus() != second;
    ShowWindow(box, SW_RESTORE);
    other_one = other_one && GetFocus() == second;

    /* A dialog asked for the focus itself gives it to its first tab stop, with all its text. */
    SetFocus(second);
    SendMessageA(first, WM_SETTEXT, 0, (long) "first");
    SetForegroundWindow(window);
    SetForegroundWindow(box);
    other_one = other_one && GetFocus() == second && selected(second, 1, 3);
    SetFocus(window);
    SetFocus(second);
    SetFocus(box);
    if (other_one && GetFocus() == first && selected(first, 0, 5)) {
        checks |= APP_GUI_LATE_FOCUS_ONCE;
    }

    /* The toolbar takes the dialog's place for a moment. */
    SetFocus(second);
    toolbar = CreateWindowExA(0, "F95_LATE", "Bar", WS_POPUP, 30, 100, 60, 60, window, 0,
                              GetModuleHandleA(0), 0);
    ShowWindow(toolbar, SW_SHOWNORMAL);
    SetForegroundWindow(box);
    brought(front);
    brought(box);
    if (toolbar != 0 && GetForegroundWindow() == box && GetFocus() == second &&
        lies_over(box, toolbar)) {
        checks |= APP_GUI_LATE_FOCUS_TOOLBAR;
    }
    toolbar = 0;

    /* A program that destroys what had the focus, as a list that closes does, asks for it then. */
    doomed = second;
    kept = second;
    listening = 1;
    brought(front);
    listening = 0;

    int gone = kept != second;

    brought(box);
    if (gone && GetForegroundWindow() == box && GetFocus() == first) {
        checks |= APP_GUI_LATE_FOCUS_GONE;
    }

    /* The other thread takes the focus behind the dialog, and gives it up in four ways. */
    static const unsigned long given_up[] = {
        APP_GUI_LATE_FOCUS_DESTROYED,
        APP_GUI_LATE_FOCUS_NONE,
        APP_GUI_LATE_FOCUS_THREAD,
        APP_GUI_LATE_FOCUS_PROCESS,
    };

    /* The dialog moves the focus itself meanwhile: it has nothing to have again. */
    wanted = 0;
    let_behind();
    SetFocus(GetDlgItem(box, ID_BUTTON));
    SetFocus(0);
    if (GetFocus() == 0) {
        checks |= APP_GUI_LATE_FOCUS_OWN;
    }
    SetFocus(first);

    for (int way = 0; way < 4; way++) {
        let_behind();
        if (GetForegroundWindow() == box && GetFocus() == first) {
            checks |= given_up[way];
        }
    }

    /* Nor has it once another window was in front. */
    let_behind();
    if (GetForegroundWindow() != box && GetFocus() == 0) {
        checks |= APP_GUI_LATE_FOCUS_FRONT;
    }
    SetEvent(asked);
}

/* Whether the program is the child that takes the focus and ends. */
static int is_behind(void)
{
    const char *line = GetCommandLineA();

    while (*line != 0 && *line != '/') {
        line++;
    }

    return *line != 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0, late_procedure, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "F95_LATE"};
    void *window;
    void *box;
    void *other;

    told = CreateEventA(0, 0, 0, 0);
    taken = CreateEventA(0, 0, 0, 0);
    answered = CreateEventA(0, 0, 0, 0);
    looked = CreateEventA(0, 0, 0, 0);
    asked = CreateEventA(0, 0, 0, 0);
    done = CreateEventA(0, 0, 0, 0);
    (void) RegisterClassA(&kind);
    if (is_behind()) {
        (void) hide_focus(&window);
        ExitProcess(0);
    }
    window = make_window("Late", 20);
    box = CreateDialogIndirectParamA(GetModuleHandleA(0), layout, 0, (void *) late_dialog, 0);
    other = CreateThread(0, 0, (void *) other_thread, 0, 0, 0);
    if (window == 0 || box == 0 || other == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }

    held = 1;
    ShowWindow(window, SW_SHOW);
    SetEvent(answered);
    WaitForSingleObject(looked, WAIT_MS);

    SetForegroundWindow(window);
    if (GetFocus() == window) {
        checks |= APP_GUI_LATE_FOCUS_AGAIN;
    }

    /* The dialog goes to the back with its second edit focused, which it is to have again. */
    ShowWindow(box, SW_SHOW);
    SetForegroundWindow(box);
    SetFocus(GetDlgItem(box, ID_SECOND));
    SetForegroundWindow(window);
    held = 1;
    SetForegroundWindow(box);
    SetEvent(answered);
    WaitForSingleObject(looked, WAIT_MS);
    SetForegroundWindow(window);
    SetForegroundWindow(box);
    if (GetFocus() == GetDlgItem(box, ID_SECOND)) {
        checks |= APP_GUI_LATE_FOCUS_CONTROL;
    }

    leave_and_return(window, box);
    WaitForSingleObject(other, WAIT_MS);
    CloseHandle(other);
    DestroyWindow(box);
    DestroyWindow(window);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
