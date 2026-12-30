/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Four small calls of USER32's that Visual Basic's runtimes import:
 * IsCharAlphaA, ToAscii with a key state of the program's own,
 * DestroyAcceleratorTable and GetClassInfoExA, each held to what Windows 95
 * answered (Q119USR). It reports in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned int cbSize;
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
    void *hIconSm;
} WNDCLASSEXA;

typedef struct
{
    unsigned char fVirt;
    unsigned char padding;
    unsigned short key;
    unsigned short cmd;
} ACCEL;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) int __stdcall IsCharAlphaA(char ch);
__declspec(dllimport) int __stdcall ToAscii(unsigned int uVirtKey, unsigned int uScanCode,
                                            const unsigned char *lpKeyState, unsigned short *lpChar,
                                            unsigned int uFlags);
__declspec(dllimport) void *__stdcall CreateAcceleratorTableA(const ACCEL *lpaccl, int cEntries);
__declspec(dllimport) int __stdcall CopyAcceleratorTableA(void *hAccelSrc, ACCEL *lpAccelDst,
                                                          int cAccelEntries);
__declspec(dllimport) int __stdcall DestroyAcceleratorTable(void *hAccel);
__declspec(dllimport) unsigned short __stdcall RegisterClassExA(const WNDCLASSEXA *lpWndClass);
__declspec(dllimport) int __stdcall GetClassInfoExA(void *hInstance, const char *lpszClass,
                                                    WNDCLASSEXA *lpwcx);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned long wParam, long lParam);
__declspec(dllimport) void *__stdcall LoadIconA(void *hInstance, const char *lpIconName);

#define MARK 0x5A5A5A5AUL
#define DOWN 0x80
#define TOGGLED 0x01
#define NOTHING 0xEEEE

#define VK_CANCEL 0x03
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_CAPITAL 0x14
#define VK_ESCAPE 0x1B
#define VK_SPACE 0x20
#define VK_NUMPAD5 0x65
#define VK_OEM_MINUS 0xBD
#define VK_OEM_5 0xDC
#define VK_OEM_102 0xE2

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int alpha_right(void)
{
    static const unsigned char letters[] = {'A', 'Z', 'a', 'z', 0xE9, 0xC9, 0xDF};
    static const unsigned char others[] = {'0', '9', ' ', '@', '[', '`', '{', 0xD7, 0xF7, 0x00};
    int right = 1;
    int answer;
    unsigned int index;

    for (index = 0; index < sizeof(letters); index++) {
        CALL(answer = IsCharAlphaA((char) letters[index]));
        right = right && answer == 1;
    }
    for (index = 0; index < sizeof(others); index++) {
        CALL(answer = IsCharAlphaA((char) others[index]));
        right = right && answer == 0;
    }

    return right;
}

/* The character a key makes with these held or on, or NOTHING, which the call must leave there. */
static unsigned int typed(unsigned int key, int shift, int control, int alt, int caps,
                          unsigned int scan)
{
    static unsigned char state[256];
    unsigned short character = NOTHING;
    int answer;

    state[VK_SHIFT] = (unsigned char) (shift ? DOWN : 0);
    state[VK_CONTROL] = (unsigned char) (control ? DOWN : 0);
    state[VK_MENU] = (unsigned char) (alt ? DOWN : 0);
    state[VK_CAPITAL] = (unsigned char) (caps ? TOGGLED : 0);
    CALL(answer = ToAscii(key, scan, state, &character, 0));

    return answer == (character != NOTHING) ? character : 0x10000U;
}

static int ascii_right(void)
{
    int plain = typed('A', 0, 0, 0, 0, 0x1E) == 'a' && typed('5', 0, 0, 0, 0, 0x06) == '5' &&
                typed(VK_ESCAPE, 0, 0, 0, 0, 0x01) == 0x1B &&
                typed(VK_CANCEL, 0, 0, 0, 0, 0x46) == 0x03 &&
                typed(VK_NUMPAD5, 0, 0, 0, 0, 0x4C) == '5' &&
                typed(VK_OEM_102, 0, 0, 0, 0, 0x56) == '\\' &&
                typed(VK_SHIFT, 0, 0, 0, 0, 0x2A) == NOTHING;
    int shift = typed('A', 1, 0, 0, 0, 0x1E) == 'A' && typed('2', 1, 0, 0, 0, 0x03) == '@' &&
                typed('A', 0, 0, 0, 1, 0x1E) == 'A' && typed('A', 1, 0, 0, 1, 0x1E) == 'a' &&
                typed(VK_ESCAPE, 1, 0, 0, 0, 0x01) == NOTHING &&
                typed(VK_NUMPAD5, 1, 0, 0, 0, 0x4C) == NOTHING;
    int control = typed('A', 0, 1, 0, 0, 0x1E) == 0x01 && typed('6', 0, 1, 0, 0, 0x07) == NOTHING &&
                  typed(VK_SPACE, 0, 1, 0, 0, 0x39) == ' ' &&
                  typed(VK_OEM_5, 0, 1, 0, 0, 0x2B) == 0x1C &&
                  typed('A', 1, 1, 0, 0, 0x1E) == 0x01 && typed('6', 1, 1, 0, 0, 0x07) == 0x1E &&
                  typed(VK_OEM_MINUS, 1, 1, 0, 0, 0x0C) == 0x1F &&
                  typed(VK_SPACE, 1, 1, 0, 0, 0x39) == NOTHING &&
                  typed(VK_RETURN, 1, 1, 0, 0, 0x1C) == NOTHING;
    int alt = typed('A', 0, 0, 1, 0, 0x1E) == 'a' &&
              typed(VK_NUMPAD5, 0, 0, 1, 0, 0x4C) == NOTHING &&
              typed('A', 0, 1, 1, 0, 0x1E) == NOTHING;

    return plain && shift && control && alt && typed('A', 0, 0, 0, 0, 0x801E) == NOTHING;
}

static int table_right(void)
{
    static const ACCEL given[2] = {{1, 0, 'S', 201}, {1, 0, 'T', 202}};
    void *table = CreateAcceleratorTableA(given, 2);
    int gone;
    int again;
    int none;
    unsigned long error;

    SetLastError(MARK);
    CALL(gone = DestroyAcceleratorTable(table));
    CALL(again = DestroyAcceleratorTable(table));
    CALL(none = DestroyAcceleratorTable(0));
    error = GetLastError();

    return table != 0 && gone == 1 && again == 0 && none == 0 && error == MARK &&
           CopyAcceleratorTableA(table, 0, 0) == 0;
}

static long __stdcall window_proc(void *window, unsigned int message, unsigned long wparam,
                                  long lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static int class_right(void)
{
    void *instance = GetModuleHandleA(0);
    WNDCLASSEXA given = {sizeof(given), 8, (void *) window_proc, 4, 12, 0, 0, 0, (void *) 6, 0,
                         "RUNTIMECLASS", 0};
    WNDCLASSEXA with_small;
    WNDCLASSEXA told;
    WNDCLASSEXA untouched;
    int atom;
    int small_atom;
    int answer;
    int right;

    given.hInstance = instance;
    given.hIcon = LoadIconA(0, (const char *) 32512);
    with_small = given;
    with_small.lpszClassName = "RUNTIMESMALL";
    with_small.hIconSm = LoadIconA(0, (const char *) 32513);
    atom = RegisterClassExA(&given);
    small_atom = RegisterClassExA(&with_small);

    /* The size is nothing to the call, and stays. */
    app_fill(&told, 0xA5, sizeof(told));
    told.cbSize = 7;
    SetLastError(MARK);
    CALL(answer = GetClassInfoExA(instance, "runtimeclass", &told));
    right = atom != 0 && answer == atom && GetLastError() == MARK && told.cbSize == 7 &&
            told.style == 8 && told.lpfnWndProc == (void *) window_proc &&
            told.cbClsExtra == 4 && told.cbWndExtra == 12 && told.hInstance == instance &&
            told.hIcon == given.hIcon && told.hCursor == 0 && told.hbrBackground == (void *) 6 &&
            told.lpszMenuName == 0 && told.hIconSm == 0;

    CALL(answer = GetClassInfoExA(instance, "RUNTIMESMALL", &told));
    right = right && small_atom != 0 && answer == small_atom && told.hIconSm == with_small.hIconSm;

    CALL(answer = GetClassInfoExA(0, "BUTTON", &told));
    right = right && answer != 0 && told.hInstance == 0 && told.hCursor != 0 && told.hIconSm == 0;

    app_fill(&untouched, 0xA5, sizeof(untouched));
    CALL(answer = GetClassInfoExA(instance, "RUNTIMENONE", &untouched));

    return right && answer == 0 && untouched.style == 0xA5A5A5A5U;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    checks |= alpha_right() ? APP_USER_RUNTIME_ALPHA : 0;
    checks |= ascii_right() ? APP_USER_RUNTIME_ASCII : 0;
    checks |= table_right() ? APP_USER_RUNTIME_TABLE : 0;
    checks |= class_right() ? APP_USER_RUNTIME_CLASS : 0;
    checks |= stack_balanced ? APP_USER_RUNTIME_STACK_BALANCE : 0;

    ExitProcess(APP_CHECKS_STATUS(checks));
}
