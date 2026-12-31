/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Shut Down while programs have something to say (ADR-828). The program is the
 * shell's part: it opens SHELL32's box, presses Yes, and goes on with its
 * messages while two more of itself, "one" and "two", are asked. They ask
 * back, refuse, or agree without a word; a question is answered only once it
 * is in front with the dimming gone. While one takes its time, the screen is
 * dimmed where the box was too, and the pointer is an hourglass. Before all
 * that one of them comes to the front while the box is up, which is a No.
 * Each line says what is looked at, and 1 where it is so, and Windows 95 says
 * the same of all but the last part, which was not run there. In that one
 * everybody agrees, and the session ends with it: a DLL that all three have
 * would say so if it heard of that, and on Windows 95 none does (Q121END).
 */

#include "app_support.h"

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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
    unsigned long cb;
    void *words[8];
    unsigned long numbers[5];
    void *more[4];
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *hModule, char *lpFilename,
                                                                 unsigned long nSize);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall InSendMessage(void);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall GetLastActivePopup(void *hWnd);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowEnabled(void *hWnd);
__declspec(dllimport) int __stdcall ExitWindowsEx(unsigned int uFlags, unsigned long dwReserved);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall GetCursor(void);
__declspec(dllimport) void *__stdcall LoadCursorA(void *hInstance, const char *lpCursorName);
__declspec(dllimport) int __stdcall SetCursorPos(int X, int Y);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) unsigned long __stdcall ExitWindowsDialog(void *hwndOwner);

#define WM_QUERYENDSESSION 0x0011U
#define WM_ENDSESSION 0x0016U
#define WM_COMMAND 0x0111U
#define WM_TIMER 0x0113U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define PM_REMOVE 1U
#define MB_YESNOCANCEL 3U
#define IDOK 1
#define IDCANCEL 2
#define IDYES 6

#define EWX_SHUTDOWN 1U
#define SENTINEL 777UL

#define FAKE_DESKTOP "FakeDesktopWClass"
#define PATIENCE 6000UL
#define LOOK_TIMER 1U
#define LOOK_MS 30U

/* What a program is told to do when it is asked. */
#define WM_BEHAVE 0x0500U
#define AGREES 0U
#define REFUSES 1U
#define ASKS_CANCEL 2U
#define ASKS_YES 3U
#define REFUSES_LATER 4U
#define LATER 1500UL
#define IDC_ARROW ((const char *) 32512)
#define IDC_WAIT ((const char *) 32514)
/* What it reports of it: that it is asked, that its question is in front, and that the session goes on. */
#define WM_REPORT 0x0501U
#define ASKED 1U
#define IN_FRONT 2U
#define GOES_ON 3U
#define BY_THE_SECOND 3U
/* Sent once its question is in front: the shell asks for a shut down of its own then. */
#define WM_LATE 0x0502U
#define WM_COME_UP 0x0503U

static void *own;
static void *programs[2];
/* What was reported, a digit each in its order: 1 to 3 by "one", 4 to 6 by "two". */
static unsigned long reported;
static int own_asked;
static int own_told;
static int own_sent;
static int late_refused;
static int box_stayed;
static int arrow_beside_box;
/* Where the box was as it was answered. */
static RECT box_at;

static void *shell;
static unsigned int number;
static unsigned int behaviour;
static unsigned long asked_at;

static void say(const char *what, int so)
{
    static const char end[2][4] = {" 0\r\n", " 1\r\n"};
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), what, app_strlen(what), &written, 0);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), end[so != 0], sizeof(end[0]), &written, 0);
}

static void report(unsigned int what)
{
    PostMessageA(shell, WM_REPORT, number, (long) what);
}

/* The question is answered once it is in front of everything, or when that takes too long. */
static void look_at_question(void *hwnd)
{
    void *box = GetLastActivePopup(hwnd);
    int in_front = box != hwnd && GetForegroundWindow() == box && FindWindowA(FAKE_DESKTOP, 0) == 0;

    if (in_front) {
        report(IN_FRONT);
        SendMessageA(shell, WM_LATE, 0, 0);
    }
    if (in_front || GetTickCount() - asked_at > PATIENCE) {
        KillTimer(hwnd, LOOK_TIMER);
        PostMessageA(box, WM_COMMAND, behaviour == ASKS_YES ? IDYES : IDCANCEL, 0);
    }
}

static long __stdcall program_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                        long lparam)
{
    switch (message) {
    case WM_BEHAVE:
        behaviour = wparam;
        return 0;
    case WM_COME_UP:
        SetForegroundWindow(hwnd);
        return 0;
    case WM_QUERYENDSESSION:
        report(ASKED);
        if (behaviour < ASKS_CANCEL) {
            return behaviour == AGREES;
        }
        if (behaviour == REFUSES_LATER) {
            Sleep(LATER);
            return 0;
        }
        asked_at = GetTickCount();
        SetTimer(hwnd, LOOK_TIMER, LOOK_MS, 0);
        return MessageBoxA(hwnd, "Save the changes?", number == 0 ? "one" : "two",
                           MB_YESNOCANCEL) != IDCANCEL;
    case WM_ENDSESSION:
        if (wparam == 0) {
            report(GOES_ON);
        }
        return 0;
    case WM_TIMER:
        look_at_question(hwnd);
        return 0;
    default:
        return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}

/* The box over the dimming, once it is up. */
static void *box_up(void)
{
    void *fake = FindWindowA(FAKE_DESKTOP, 0);
    void *box = fake != 0 ? GetLastActivePopup(fake) : 0;

    return box != 0 && box != fake && IsWindowVisible(box) ? box : 0;
}

static void __stdcall press_yes(void *hwnd, unsigned int message, unsigned int id,
                                unsigned long time)
{
    void *box = box_up();

    (void) message;
    (void) time;
    if (box != 0) {
        KillTimer(hwnd, id);
        GetWindowRect(box, &box_at);
        PostMessageA(box, WM_COMMAND, IDOK, 0);
    }
}

/*
 * The pointer goes beside the box, and once it has been looked at there "one"
 * comes to the front over the box; a box that stays all the same is cancelled
 * in the end.
 */
static void __stdcall bring_one_up(void *hwnd, unsigned int message, unsigned int id,
                                   unsigned long time)
{
    static int told;
    void *box = box_up();

    (void) hwnd;
    (void) message;
    (void) id;
    (void) time;
    if (box != 0 && told++ == 0) {
        SetCursorPos(20, 440);
    } else if (box != 0 && told == 4) {
        arrow_beside_box = GetCursor() == LoadCursorA(0, IDC_ARROW);
        PostMessageA(programs[0], WM_COME_UP, 0, 0);
    } else if (box != 0 && told == PATIENCE / LOOK_MS) {
        box_stayed = 1;
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    }
}

static long __stdcall shell_procedure(void *hwnd, unsigned int message, unsigned int wparam,
                                      long lparam)
{
    switch (message) {
    case WM_REPORT:
        reported = reported * 10 + (unsigned long) lparam + BY_THE_SECOND * wparam;
        return 0;
    case WM_BEHAVE:
        programs[wparam] = (void *) lparam;
        return 0;
    case WM_QUERYENDSESSION:
        own_asked++;
        own_sent = InSendMessage();
        return 1;
    case WM_ENDSESSION:
        own_told += wparam == 0;
        return 0;
    case WM_LATE:
        SetLastError(SENTINEL);
        late_refused += !ExitWindowsEx(EWX_SHUTDOWN, 0) && GetLastError() == SENTINEL;
        return 0;
    default:
        return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}

static void *make_window(const char *title, void *procedure, int at)
{
    WNDCLASSA wc = {0};

    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = (void *) 6;
    wc.lpszClassName = "ExitAsks";
    (void) RegisterClassA(&wc);

    return CreateWindowExA(0, "ExitAsks", title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, 30 + 60 * at,
                           30 + 60 * at, 260, 160, 0, 0, GetModuleHandleA(0), 0);
}

static void program(unsigned int which)
{
    MSG message;
    void *hwnd;

    number = which;
    shell = FindWindowA("ExitAsks", "shell");
    hwnd = make_window(which == 0 ? "one" : "two", (void *) program_procedure, (int) which);
    PostMessageA(shell, WM_BEHAVE, which, (long) hwnd);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    ExitProcess(0);
}

static void go_on(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
    Sleep(10);
}

/* The shell's messages, until so many reports have come and the dimming has gone. */
static void go_on_until(unsigned long reports)
{
    unsigned long begun = GetTickCount();
    unsigned long least = 1;

    while (--reports > 0) {
        least *= 10;
    }
    while ((reported < least || FindWindowA(FAKE_DESKTOP, 0) != 0) &&
           GetTickCount() - begun < 2 * PATIENCE) {
        go_on();
    }
}

/* Another program's window comes up only once that program has had its turn. */
static void bring_up(void *hwnd)
{
    unsigned long begun = GetTickCount();
    int turns = 0;

    SetForegroundWindow(hwnd);
    while ((GetForegroundWindow() != hwnd || turns++ < 10) && GetTickCount() - begun < PATIENCE) {
        go_on();
    }
}

static void start_programs(void)
{
    unsigned long begun = GetTickCount();
    unsigned int which;

    for (which = 0; which < 2; which++) {
        STARTUPINFOA startup;
        PROCESS_INFORMATION started;
        char command[80];
        unsigned long length = GetModuleFileNameA(0, command, sizeof(command) - 4);

        command[length] = ' ';
        command[length + 1] = '/';
        command[length + 2] = (char) ('0' + which);
        command[length + 3] = '\0';
        app_fill(&startup, 0, sizeof(startup));
        startup.cb = sizeof(startup);
        (void) CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started);
        while (programs[which] == 0 && GetTickCount() - begun < PATIENCE) {
            go_on();
        }
    }
    say("two programs", programs[0] != 0 && programs[1] != 0);
}

/*
 * Yes in the box, with "two" in front of "one" and the shell's window before
 * both, or behind; what the call answers, and whether it did so at once.
 */
static int shut_down(unsigned int first, unsigned int second, int shell_in_front)
{
    void *fake;
    unsigned long answer;

    SendMessageA(programs[0], WM_BEHAVE, first, 0);
    SendMessageA(programs[1], WM_BEHAVE, second, 0);
    bring_up(programs[0]);
    bring_up(programs[1]);
    if (shell_in_front) {
        bring_up(own);
    }
    reported = 0;
    own_asked = 0;
    own_told = 0;
    own_sent = 0;
    late_refused = 0;
    SetTimer(own, LOOK_TIMER, LOOK_MS, (void *) press_yes);
    SetLastError(SENTINEL);
    answer = ExitWindowsDialog(own);
    if (answer != 1 || GetLastError() != 0 || own_asked != 0) {
        return 0;
    }
    fake = FindWindowA(FAKE_DESKTOP, 0);

    return fake != 0 && IsWindowVisible(fake) && IsWindowEnabled(fake) &&
           GetForegroundWindow() == fake;
}

static void left_alone(void)
{
    unsigned long answer;

    SetTimer(own, LOOK_TIMER, LOOK_MS, (void *) bring_one_up);
    SetLastError(SENTINEL);
    answer = ExitWindowsDialog(own);
    say("the pointer an arrow beside the box", arrow_beside_box);
    say("a program that comes to the front takes the box away",
        !box_stayed && answer == 0x10 && GetLastError() == SENTINEL);
    KillTimer(own, LOOK_TIMER);
    bring_up(programs[0]);
    say("the dimming too", FindWindowA(FAKE_DESKTOP, 0) == 0);
}

/* "two" is asked first and agrees, then "one", whose question is cancelled; both are told, "two" first. */
static void cancelled(void)
{
    say("Yes answers at once, the dimming still up", shut_down(ASKS_CANCEL, AGREES, 1));
    go_on_until(5);
    say("a question is in front, the dimming gone", reported / 100 == 412);
    say("cancelled, every program is told that the session goes on", reported % 100 == 63);
    say("the shell's window too, asked by another thread",
        own_asked == 1 && own_told == 1 && own_sent);
    say("a second call meanwhile refused, its last error left alone", late_refused == 1);
    say("and the program is in front", GetForegroundWindow() == programs[0]);
}

static void refused(void)
{
    say("Yes answers at once again", shut_down(AGREES, REFUSES, 0));
    go_on_until(3);
    say("one that refuses without a word ends the asking", reported == 463);
    say("the shell's window behind it is told all the same", own_asked == 0 && own_told == 1);
    say("the dimming goes, and the program is in front",
        FindWindowA(FAKE_DESKTOP, 0) == 0 && GetForegroundWindow() == programs[1]);
}

/* Where the box was every other pixel is black, as on the rest of the dimmed screen. */
static int dimmed_under_box(void)
{
    void *screen = GetDC(0);
    int dimmed = 1;
    long y;
    long x;

    for (y = box_at.top; y < box_at.bottom; y += 7) {
        for (x = box_at.left; x < box_at.right; x += 5) {
            dimmed = dimmed && (((x + y) & 1) == 0 || GetPixel(screen, (int) x, (int) y) == 0);
        }
    }
    ReleaseDC(0, screen);

    return dimmed;
}

/* The program in front refuses only after a while. */
static void slow(void)
{
    void *hourglass = LoadCursorA(0, IDC_WAIT);

    say("Yes answers at once though one takes its time", shut_down(AGREES, REFUSES_LATER, 0));
    say("the screen dimmed where the box was too", dimmed_under_box());
    go_on();
    go_on();
    say("the pointer an hourglass", GetCursor() == hourglass);
    SetCursorPos(300, 300);
    go_on();
    go_on();
    say("as it moves too", GetCursor() == hourglass);
    go_on_until(3);
    say("until it refuses", reported == 463);
}

static void both_ask(void)
{
    say("Yes answers at once a third time", shut_down(ASKS_CANCEL, ASKS_YES, 0));
    go_on_until(6);
    say("two questions, one after the other, each in front", reported == 451263);
}

void mainCRTStartup(void)
{
    const char *line = GetCommandLineA();
    unsigned long length = app_strlen(line);

    (void) LoadLibraryA("EXITASKS.DLL");
    if (length > 2 && line[length - 2] == '/') {
        program((unsigned int) (line[length - 1] - '0'));
    }
    own = make_window("shell", (void *) shell_procedure, 3);
    start_programs();
    left_alone();
    cancelled();
    refused();
    slow();
    both_ask();
    say("Yes answers at once a last time", shut_down(AGREES, ASKS_YES, 0));
    go_on_until(9);
    say("the session has ended", 0);
    ExitProcess(1);
}
