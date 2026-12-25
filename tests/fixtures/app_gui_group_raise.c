/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A red window, a blue one that it owns and a yellow child in the blue one,
 * with another thread's green window laid over a part of all three. One of
 * the two is then brought up, and the other comes along: activated by the
 * other thread or by its own, placed on top, placed there as it moves, shown,
 * or activated while hidden. Once the thread's messages have run, each shows
 * its own colour where the green window lay. One that nothing had covered is
 * not drawn again as it comes along.
 *
 * Then the red window is disabled, as under an open box, and pressed: it
 * comes back with the blue one active, or with what the blue one has open
 * once that is disabled too. A press by another button only sounds the beep,
 * which every press does, and so does the left one's where another window of
 * the thread, not topmost, is met before the blue one. A blue one that lies
 * below the red one comes up all the same. It reports through its exit status
 * (ADR-029).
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
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                 unsigned int max, unsigned int remove);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) unsigned long __stdcall MsgWaitForMultipleObjects(unsigned long nCount,
                                                                        void *const *pHandles,
                                                                        int fWaitAll,
                                                                        unsigned long dwMilliseconds,
                                                                        unsigned long dwWakeMask);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) void *__stdcall SetActiveWindow(void *hWnd);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall MessageBeep(unsigned int uType);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);

#define WM_PAINT 0x000FU
#define WM_ERASEBKGND 0x0014U
#define WM_SETCURSOR 0x0020U
#define WM_NCPAINT 0x0085U
#define WM_LBUTTONDOWN 0x0201U
#define WM_RBUTTONDOWN 0x0204U
#define WM_MBUTTONDOWN 0x0207U
#define HTERROR_WORD 0xFFFEU
#define HWND_BOTTOM ((void *) 1)
#define HWND_TOPMOST ((void *) -1)
#define HWND_NOTOPMOST ((void *) -2)
#define GW_HWNDNEXT 2
#define MB_OK 0U
#define MB_ICONASTERISK 0x40U
/* The helper that plays the system's sounds, which this program stands in for (user_startup.h). */
#define SYSCALL_SYSTEM_SOUNDS 0xF043U
#define SYSTEM_SOUNDS_REGISTER 0U
#define SYSTEM_SOUNDS_WAIT 1U
#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define SW_HIDE 0
#define SW_SHOW 5
#define SW_SHOWNA 8
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOACTIVATE 0x0010U
#define SWP_SHOWWINDOW 0x0040U
#define PM_REMOVE 0x0001U
#define QS_ALLINPUT 0x00FFUL
#define RED 0x000000FFUL
#define GREEN 0x0000FF00UL
#define BLUE 0x00FF0000UL
#define YELLOW 0x0000FFFFUL
#define WAIT_MS 20000UL

/* Under the green window: the red one alone, the blue one, and its child. */
#define RED_X 70
#define RED_Y 70
#define BLUE_X 110
#define BLUE_Y 90
#define CHILD_X 150
#define CHILD_Y 120

static void *owner;
static void *owned;
static void *cover;
static void *ready;
static void *asked;
static void *done;
/* The window the other thread is asked to bring to the front, or none to end it. */
static void *volatile wanted;
/* The green window is to lie over the red one alone. */
static volatile int aside;
/* How often the blue window was drawn, frame, background or client. */
static int drawn;

static long __stdcall procedure(void *window, unsigned int message, unsigned int wparam,
                                long lparam)
{
    if (window == owned &&
        (message == WM_PAINT || message == WM_ERASEBKGND || message == WM_NCPAINT)) {
        drawn++;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static void register_class(const char *name, unsigned long colour)
{
    WNDCLASSA window_class = {0};

    window_class.lpfnWndProc = (void *) procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = CreateSolidBrush(colour);
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

static void look(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* The thread's messages run until @p event is set, and those left then too. */
static int look_until(void *event)
{
    unsigned long answer;

    do {
        look();
        answer = MsgWaitForMultipleObjects(1, &event, 0, WAIT_MS, QS_ALLINPUT);
    } while (answer == 1);
    look();

    return answer == 0;
}

static unsigned long __stdcall other_thread(void *unused)
{
    (void) unused;
    cover = CreateWindowExA(0, "F95_GREEN", "over", WS_POPUP, 60, 60, 200, 120, 0, 0,
                            GetModuleHandleA(0), 0);
    ShowWindow(cover, SW_SHOW);
    look();
    SetEvent(ready);
    while (look_until(asked) && wanted != 0) {
        SetForegroundWindow(wanted);
        /* Active already, it was not raised: a case that activates nothing leaves it so. */
        if (wanted == cover) {
            SetWindowPos(cover, 0, 60, aside ? 45 : 60, aside ? 30 : 200, aside ? 30 : 120,
                         SWP_NOACTIVATE);
        }
        look();
        SetEvent(done);
    }

    return 0;
}

static int ask_front(void *window)
{
    wanted = window;
    SetEvent(asked);

    return look_until(done) && GetForegroundWindow() == window;
}

static int shows(int x, int y, unsigned long colour)
{
    void *screen = GetDC(0);
    unsigned long pixel = GetPixel(screen, x, y);

    ReleaseDC(0, screen);

    return pixel == colour;
}

/* The green window over all three again, wherever the last case left them. */
static int covered(void)
{
    return ask_front(cover) && shows(RED_X, RED_Y, GREEN) && shows(BLUE_X, BLUE_Y, GREEN) &&
           shows(CHILD_X, CHILD_Y, GREEN);
}

static int all_back(void)
{
    look();

    return shows(RED_X, RED_Y, RED) && shows(BLUE_X, BLUE_Y, BLUE) &&
           shows(CHILD_X, CHILD_Y, YELLOW);
}

/* The owned window hidden, and the green one over its owner. */
static int covered_alone(void)
{
    ShowWindow(owned, SW_HIDE);
    look();

    return covered();
}

static unsigned int sounds_call(unsigned int operation, unsigned int *kind)
{
    unsigned int result = SYSCALL_SYSTEM_SOUNDS;

    __asm__ volatile("int $0x30"
                     : "+a"(result), "+c"(operation), "=d"(*kind)
                     :
                     : "memory", "cc");

    return result;
}

/*
 * The red window's procedure is told of a press while it is disabled, as the
 * pointer over it tells it. The answer is whether that sounded the default
 * beep, once: a second sound ends the wait where there was none.
 */
static int press_disabled(unsigned int button)
{
    unsigned int first;
    unsigned int second = MB_OK;

    SendMessageA(owner, WM_SETCURSOR, (unsigned int) owner, (long) (button << 16 | HTERROR_WORD));
    look();
    MessageBeep(MB_ICONASTERISK);
    sounds_call(SYSTEM_SOUNDS_WAIT, &first);
    if (first == MB_OK) {
        sounds_call(SYSTEM_SOUNDS_WAIT, &second);
    }

    return second == MB_ICONASTERISK;
}

/* A press that sounds the beep and brings nothing up. */
static int only_beeps(unsigned int button)
{
    return press_disabled(button) && GetForegroundWindow() == cover && shows(RED_X, RED_Y, GREEN) &&
           shows(BLUE_X, BLUE_Y, GREEN);
}

static int lies_below(void *window, void *upper)
{
    void *next = GetWindow(upper, GW_HWNDNEXT);

    while (next != 0 && next != window) {
        next = GetWindow(next, GW_HWNDNEXT);
    }

    return next != 0;
}

static unsigned long check_presses(void)
{
    void *instance = GetModuleHandleA(0);
    unsigned long checks = 0;
    unsigned int none;

    sounds_call(SYSTEM_SOUNDS_REGISTER, &none);
    ShowWindow(owned, SW_SHOW);
    EnableWindow(owner, 0);

    if (covered() && press_disabled(WM_LBUTTONDOWN) && GetForegroundWindow() == owned &&
        all_back()) {
        checks |= APP_GUI_GROUP_PRESSED;
    }
    if (covered() && only_beeps(WM_RBUTTONDOWN) && only_beeps(WM_MBUTTONDOWN)) {
        checks |= APP_GUI_GROUP_PRESSED_OTHERWISE;
    }

    /* Hidden, or disabled itself, the blue one is not taken; what it has open is then. */
    int neither = 0;

    if (covered_alone()) {
        neither = only_beeps(WM_LBUTTONDOWN);
        ShowWindow(owned, SW_SHOW);
    }
    EnableWindow(owned, 0);
    neither = neither && covered() && only_beeps(WM_LBUTTONDOWN);

    void *deeper =
        CreateWindowExA(0, "F95_YELLOW", "deeper", WS_POPUP, 300, 210, 30, 20, owned, 0, instance, 0);

    ShowWindow(deeper, SW_SHOW);
    if (neither && covered() && press_disabled(WM_LBUTTONDOWN) && GetForegroundWindow() == deeper &&
        all_back()) {
        checks |= APP_GUI_GROUP_PRESSED_DEEP;
    }
    EnableWindow(owned, 1);
    DestroyWindow(deeper);

    /* A window of the thread's that is not the red one's, below it; then above all, topmost. */
    void *apart =
        CreateWindowExA(0, "F95_YELLOW", "apart", WS_POPUP, 300, 210, 30, 20, 0, 0, instance, 0);

    ShowWindow(apart, SW_SHOWNA);
    SetWindowPos(apart, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (covered() && only_beeps(WM_LBUTTONDOWN)) {
        SetWindowPos(apart, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        if (press_disabled(WM_LBUTTONDOWN) && GetForegroundWindow() == owned && all_back()) {
            checks |= APP_GUI_GROUP_PRESSED_APART;
        }
    }

    /* The blue one below the red one, as Alt+Esc can leave it, with that window above both. */
    SetWindowPos(apart, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetWindowPos(owned, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (covered() && lies_below(owned, owner) && lies_below(owner, apart) &&
        press_disabled(WM_LBUTTONDOWN) && GetForegroundWindow() == owned && all_back()) {
        checks |= APP_GUI_GROUP_PRESSED_BELOW;
    }
    DestroyWindow(apart);

    return checks;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    unsigned long id;
    void *instance = GetModuleHandleA(0);

    register_class("F95_RED", RED);
    register_class("F95_GREEN", GREEN);
    register_class("F95_BLUE", BLUE);
    register_class("F95_YELLOW", YELLOW);
    ready = CreateEventA(0, 0, 0, 0);
    asked = CreateEventA(0, 0, 0, 0);
    done = CreateEventA(0, 0, 0, 0);

    owner = CreateWindowExA(0, "F95_RED", "owner", WS_POPUP, 40, 40, 300, 200, 0, 0, instance, 0);
    ShowWindow(owner, SW_SHOW);
    owned =
        CreateWindowExA(0, "F95_BLUE", "owned", WS_POPUP, 100, 80, 200, 120, owner, 0, instance, 0);
    CreateWindowExA(0, "F95_YELLOW", "child", WS_CHILD | WS_VISIBLE, 20, 20, 60, 40, owned, 0,
                    instance, 0);
    ShowWindow(owned, SW_SHOW);
    look();
    checks |= all_back() ? APP_GUI_GROUP_FIRST : 0;

    void *other = CreateThread(0, 0, (void *) other_thread, 0, 0, &id);

    look_until(ready);

    /* The other thread brings one of the two back. */
    if (covered() && ask_front(owner) && all_back()) {
        checks |= APP_GUI_GROUP_OTHER_OWNER;
    }
    if (covered() && ask_front(owned) && all_back()) {
        checks |= APP_GUI_GROUP_OTHER_OWNED;
    }

    /* Their own thread does. */
    if (covered() && SetForegroundWindow(owner) && all_back()) {
        checks |= APP_GUI_GROUP_OWN_OWNER;
    }
    if (covered() && SetForegroundWindow(owned) && all_back()) {
        checks |= APP_GUI_GROUP_OWN_OWNED;
    }

    /* Placed on top, where it is and somewhere else, with nothing activated. */
    if (covered() && SetWindowPos(owner, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) &&
        all_back()) {
        checks |= APP_GUI_GROUP_PLACED;
    }
    if (covered() && SetWindowPos(owner, 0, 44, 40, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE) &&
        all_back()) {
        checks |= APP_GUI_GROUP_MOVED;
    }

    /* The green window over the red one alone: the blue one comes along and is not drawn. */
    aside = 1;
    if (ask_front(cover) && shows(RED_X, RED_Y, GREEN) && shows(BLUE_X, BLUE_Y, BLUE)) {
        drawn = 0;
        if (ask_front(owner) && all_back() && drawn == 0) {
            checks |= APP_GUI_GROUP_UNTOUCHED;
        }
    }
    aside = 0;

    /* The owned one shown again, over an owner that was covered. */
    if (covered_alone()) {
        ShowWindow(owned, SW_SHOW);
        checks |= all_back() ? APP_GUI_GROUP_SHOWN : 0;
    }
    if (covered_alone() &&
        SetWindowPos(owned, 0, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW) &&
        all_back()) {
        checks |= APP_GUI_GROUP_SHOWN_PLACED;
    }

    /* Activated hidden, it brings its owner up all the same. */
    if (covered_alone()) {
        SetActiveWindow(owned);
        look();
        if (shows(RED_X, RED_Y, RED) && shows(BLUE_X, BLUE_Y, RED)) {
            checks |= APP_GUI_GROUP_HIDDEN;
        }
    }

    checks |= check_presses();

    wanted = 0;
    SetEvent(asked);
    WaitForSingleObject(other, WAIT_MS);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
