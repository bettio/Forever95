/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The console keys program: shown with its window, it reads the input
 * records the keys typed into the window make, Q57CON's keys: A, Shift+B,
 * F1, Left and Ctrl+C. Read raw, they must be Q57CON's records, the A's
 * press included, which Q57CON's own menu step had taken. Started with
 * "ctrl", the input stays processed: Ctrl+C makes no record but reaches the
 * program's handler as a control event, and the window, whose program is no
 * client of the console, stays. The program cannot hand the console a key
 * itself as its window does: only the console's view may. It reports in its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned short EventType;
    unsigned short pad;
    int bKeyDown;
    unsigned short wRepeatCount;
    unsigned short wVirtualKeyCode;
    unsigned short wVirtualScanCode;
    unsigned short uChar;
    unsigned long dwControlKeyState;
} INPUT_RECORD;

__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall SetConsoleMode(void *hConsoleHandle, unsigned long dwMode);
__declspec(dllimport) int __stdcall FlushConsoleInputBuffer(void *hConsoleInput);
__declspec(dllimport) int __stdcall ReadConsoleInputA(void *hConsoleInput, INPUT_RECORD *lpBuffer,
                                                     unsigned long nLength,
                                                     unsigned long *lpNumberOfEventsRead);
__declspec(dllimport) int __stdcall SetConsoleCtrlHandler(void *HandlerRoutine, int Add);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetNumberOfConsoleInputEvents(void *hConsoleInput,
                                                                 unsigned long *lpcNumberOfEvents);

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

#define WM_KEYDOWN 0x0100U
#define SYSCALL_CONSOLE_KEY 0xF00EUL

#define CTRL_C_EVENT 0UL
#define PROCESSED_INPUT 0x0001UL

/* Two seconds for the control event's thread to run. */
#define EVENT_TRIES 200
#define EVENT_TRY_MS 10

typedef struct
{
    int down;
    unsigned short vk;
    unsigned short scan;
    unsigned short ch;
    unsigned long control;
} KeyRecord;

/* Q57CON's 17 `rec` lines, after the A's press it never read. */
static const KeyRecord raw_records[] = {
    {1, 0x41, 0x1E, 0x61, 0x000}, {0, 0x41, 0x1E, 0x61, 0x000}, {0, 0x10, 0x2A, 0x00, 0x000},
    {1, 0x42, 0x30, 0x42, 0x010}, {1, 0x10, 0x2A, 0x00, 0x010}, {0, 0x10, 0x2A, 0x00, 0x000},
    {0, 0x42, 0x30, 0x42, 0x010}, {1, 0x10, 0x2A, 0x00, 0x010}, {1, 0x70, 0x3B, 0x00, 0x000},
    {0, 0x70, 0x3B, 0x00, 0x000}, {1, 0x25, 0x4B, 0x00, 0x100}, {0, 0x25, 0x4B, 0x00, 0x100},
    {0, 0x11, 0x1D, 0x00, 0x000}, {1, 0x43, 0x2E, 0x03, 0x008}, {1, 0x11, 0x1D, 0x00, 0x008},
    {0, 0x11, 0x1D, 0x00, 0x000}, {0, 0x43, 0x2E, 0x03, 0x008}, {1, 0x11, 0x1D, 0x00, 0x008},
};

/* Processed, Ctrl+C makes none, nor do the Ctrl records around it. */
#define PROCESSED_RECORDS 12

void mainCRTStartup(void);

static unsigned long before_call;
static int stack_balanced = 1;
static volatile int ctrl_c_seen;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int __stdcall on_control(unsigned long event)
{
    if (event == CTRL_C_EVENT) {
        ctrl_c_seen = 1;
    }

    return 1;
}

static int started_with_ctrl(void)
{
    const char *line = GetCommandLineA();

    for (; *line != '\0'; line++) {
        if (line[0] == 'c' && line[1] == 't' && line[2] == 'r' && line[3] == 'l') {
            return 1;
        }
    }

    return 0;
}

static int read_records(void *in, int count)
{
    int index;

    for (index = 0; index < count; index++) {
        INPUT_RECORD record;
        unsigned long read = 0;
        const KeyRecord *wanted = &raw_records[index];
        int ok;

        CALL(ok = ReadConsoleInputA(in, &record, 1, &read));
        if (!ok || read != 1 || record.EventType != 1 || (record.bKeyDown != 0) != wanted->down ||
            record.wRepeatCount != 1 || record.wVirtualKeyCode != wanted->vk ||
            record.wVirtualScanCode != wanted->scan || record.uChar != wanted->ch ||
            record.dwControlKeyState != wanted->control) {
            return 0;
        }
    }

    return 1;
}

/* The view's own call, made by the console's program: refused, and nothing queued. */
static int key_refused(void *in)
{
    MSG message = {0, WM_KEYDOWN, 'Z', 0x002C0001L, 0, 0, 0};
    unsigned long answer = SYSCALL_CONSOLE_KEY;
    void *handle = in;
    MSG *sent = &message;
    unsigned long waiting = 1;
    int ok;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(handle), "+d"(sent) : : "memory");
    CALL(ok = GetNumberOfConsoleInputEvents(in, &waiting));

    return answer == 0 && ok && waiting == 0;
}

static int control_event_seen(void)
{
    int tries;

    for (tries = 0; !ctrl_c_seen && tries < EVENT_TRIES; tries++) {
        CALL(Sleep(EVENT_TRY_MS));
    }

    return ctrl_c_seen;
}

void mainCRTStartup(void)
{
    void *in = GetStdHandle(STD_INPUT_HANDLE);
    unsigned long checks = 0;
    int ctrl = started_with_ctrl();
    int ok;

    CALL(ok = SetConsoleMode(in, ctrl ? PROCESSED_INPUT : 0));
    CALL(ok = ok && FlushConsoleInputBuffer(in));
    if (ctrl) {
        CALL(ok = ok && SetConsoleCtrlHandler((void *) on_control, 1));
    }

    if (ok && key_refused(in)) {
        checks |= APP_KEYS_REFUSED;
    }
    if (ok && read_records(in, ctrl ? PROCESSED_RECORDS
                                    : (int) (sizeof(raw_records) / sizeof(raw_records[0])))) {
        checks |= APP_KEYS_RECORDS;
    }
    if (ctrl && control_event_seen()) {
        void *window;

        checks |= APP_KEYS_CTRL_EVENT;
        CALL(Sleep(EVENT_TRY_MS));
        CALL(window = FindWindowA("tty", 0));
        if (window != 0 && IsWindow(window)) {
            checks |= APP_KEYS_VIEW_KEPT;
        }
    }
    if (stack_balanced) {
        checks |= APP_KEYS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
