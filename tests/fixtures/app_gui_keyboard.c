/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The keyboard calls Windows 95's COMCTL32 and Q43USER ask of USER32, each
 * with the answers Q43USER saw Windows 95 give: Shift held with keybd_event
 * and read three ways, the keyboard state set and put back, the layout and
 * the keyboard's type, codes mapped and keys named, and buffers it cannot
 * write refused. It reports what it found in its exit status (ADR-029).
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

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) short __stdcall GetKeyState(int nVirtKey);
__declspec(dllimport) int __stdcall GetKeyboardState(unsigned char *lpKeyState);
__declspec(dllimport) int __stdcall SetKeyboardState(unsigned char *lpKeyState);
__declspec(dllimport) short __stdcall GetAsyncKeyState(int vKey);
__declspec(dllimport) unsigned long __stdcall GetKeyboardLayout(unsigned long idThread);
__declspec(dllimport) int __stdcall GetKeyboardLayoutNameA(char *pwszKLID);
__declspec(dllimport) int __stdcall GetKeyboardType(int nTypeFlag);
__declspec(dllimport) unsigned int __stdcall MapVirtualKeyA(unsigned int uCode,
                                                            unsigned int uMapType);
__declspec(dllimport) int __stdcall GetKeyNameTextA(long lParam, char *lpString, int nSize);

#define WM_TIMER 0x0113U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_SHIFT 0x10
#define VK_NUMPAD4 0x64
#define SCAN_SHIFT 0x2A
#define SCAN_A 0x1E
#define ERROR_NOACCESS 998UL
#define UNWRITABLE ((void *) 16)

#define PUMP_TIMER 7U
#define PUMP_MS 50U

static void *window;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Every key pressed so far is taken from the queue before the timer comes round. */
static void pump(void)
{
    MSG message;

    SetTimer(window, PUMP_TIMER, PUMP_MS, 0);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        if (message.message == WM_TIMER && message.hwnd == window) {
            break;
        }
        DispatchMessageA(&message);
    }
    KillTimer(window, PUMP_TIMER);
}

/* Q43USER shift and shift_up: the state the program has seen, and the keys as they are. */
static unsigned long check_shift(void)
{
    unsigned char state[256];
    unsigned long checks = 0;
    int read;
    short first;
    short second;

    keybd_event(VK_SHIFT, SCAN_SHIFT, 0, 0);
    pump();
    app_fill(state, 0x55, sizeof(state));
    CALL(read = GetKeyboardState(state));
    CALL(first = GetAsyncKeyState(VK_SHIFT));
    CALL(second = GetAsyncKeyState(VK_SHIFT));
    if (read && state[VK_SHIFT] == 0x81 && state[0xA0] == 0 && (unsigned short) first == 0x8001 &&
        (unsigned short) second == 0x8000) {
        checks |= APP_GUI_KEYBOARD_HELD;
    }

    keybd_event(VK_SHIFT, SCAN_SHIFT, KEYEVENTF_KEYUP, 0);
    pump();
    CALL(read = GetKeyboardState(state));
    CALL(first = GetAsyncKeyState(VK_SHIFT));
    if (read && state[VK_SHIFT] == 0x01 && first == 0 && GetKeyState(VK_SHIFT) == 1) {
        checks |= APP_GUI_KEYBOARD_RELEASED;
    }

    return checks;
}

/* Q43USER setstate: 'A' set down, read back, and the state put back as it was. */
static unsigned long check_set(void)
{
    unsigned char saved[256];
    unsigned char state[256];
    unsigned long index;
    int set;
    int restored;
    short seen;
    short now;

    GetKeyboardState(saved);
    for (index = 0; index < sizeof(state); index++) {
        state[index] = saved[index];
    }
    state['A'] = 0x80;
    CALL(set = SetKeyboardState(state));
    seen = GetKeyState('A');
    now = GetAsyncKeyState('A');
    CALL(restored = SetKeyboardState(saved));
    if (set == 1 && restored == 1 && (unsigned short) seen == 0xFF80 && (now & 0x8000) == 0 &&
        GetKeyState('A') == 0) {
        return APP_GUI_KEYBOARD_SET;
    }

    return 0;
}

/* Q43USER layout. */
static unsigned long check_layout(void)
{
    char name[16];
    unsigned long layout;
    int named;
    int type;
    int subtype;
    int keys;

    app_fill(name, 'x', sizeof(name));
    CALL(layout = GetKeyboardLayout(0));
    CALL(named = GetKeyboardLayoutNameA(name));
    CALL(type = GetKeyboardType(0));
    CALL(subtype = GetKeyboardType(1));
    CALL(keys = GetKeyboardType(2));
    if (layout == 0x04090409UL && named && app_text_equal(name, "00000409") && name[9] == 'x' &&
        type == 4 && subtype == 0 && keys == 12) {
        return APP_GUI_KEYBOARD_LAYOUT;
    }

    return 0;
}

/* Q43USER mapvk: three ways, and a fourth Windows 95 does not have. */
static unsigned long check_map(void)
{
    unsigned int scan;
    unsigned int vk;
    unsigned int character;
    unsigned int keypad;
    unsigned int fourth;

    CALL(scan = MapVirtualKeyA('A', 0));
    CALL(vk = MapVirtualKeyA(SCAN_A, 1));
    CALL(character = MapVirtualKeyA('A', 2));
    CALL(keypad = MapVirtualKeyA(VK_NUMPAD4, 2));
    CALL(fourth = MapVirtualKeyA(SCAN_A, 3));
    if (scan == SCAN_A && vk == 'A' && character == 'A' && keypad == 0 && fourth == 0) {
        return APP_GUI_KEYBOARD_MAP;
    }

    return 0;
}

/* Q43USER keyname: an extended key, a short buffer, and Right Shift without its side. */
static unsigned long check_names(void)
{
    char name[32];
    int extended;
    int short_one;
    int sideless;
    int short_kept;

    CALL(extended = GetKeyNameTextA(0x011C0000L, name, sizeof(name)));
    if (extended != 9 || !app_text_equal(name, "Num Enter")) {
        return 0;
    }
    app_fill(name, 'x', sizeof(name));
    CALL(short_one = GetKeyNameTextA((long) SCAN_A << 16, name, 1));
    short_kept = name[0] == 'A' && name[1] == 'x';
    CALL(sideless = GetKeyNameTextA(0x02360000L, name, sizeof(name)));
    if (short_one == 1 && short_kept && sideless == 5 && app_text_equal(name, "Shift")) {
        return APP_GUI_KEYBOARD_NAMES;
    }

    return 0;
}

/* Nothing is written where the program cannot write, and the calls say so. */
static unsigned long check_unwritable(void)
{
    unsigned long refused = 0;

    SetLastError(0);
    if (GetKeyboardState(UNWRITABLE) == 0 && GetLastError() == ERROR_NOACCESS) {
        refused++;
    }
    SetLastError(0);
    if (SetKeyboardState(UNWRITABLE) == 0 && GetLastError() == ERROR_NOACCESS) {
        refused++;
    }
    SetLastError(0);
    if (GetKeyboardLayoutNameA(UNWRITABLE) == 0 && GetLastError() == ERROR_NOACCESS) {
        refused++;
    }
    SetLastError(0);
    if (GetKeyNameTextA((long) SCAN_A << 16, UNWRITABLE, 32) == 0 &&
        GetLastError() == ERROR_NOACCESS) {
        refused++;
    }

    return refused == 4 ? APP_GUI_KEYBOARD_UNWRITABLE : 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_KEYBOARD";
    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_KEYBOARD", "keys", WS_OVERLAPPEDWINDOW, 40, 40, 320, 240, 0,
                             0, GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    ShowWindow(window, SW_SHOW);
    pump();

    checks |= check_shift();
    checks |= check_set();
    checks |= check_layout();
    checks |= check_map();
    checks |= check_names();
    checks |= check_unwritable();
    if (stack_balanced) {
        checks |= APP_GUI_KEYBOARD_STACK_BALANCE;
    }

    DestroyWindow(window);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
