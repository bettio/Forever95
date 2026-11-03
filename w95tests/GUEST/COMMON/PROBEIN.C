/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

#include "PROBEIN.H"

#define IN_SCREEN_W 640
#define IN_SCREEN_H 480
#define IN_POLL_MS 100
#define IN_HELD_KEYS 8
#define IN_BUTTON_LEFT 1
#define IN_BUTTON_RIGHT 2
#define IN_DEADLINE_LINE 64

typedef struct InScan
{
    BYTE vk;
    BYTE scan;
    BYTE extended;
} InScan;

/* Set 1, as a US 101-key keyboard sends them; letters and digits are computed. */
static const InScan in_scans[] = {
    {VK_BACK, 0x0E, 0},   {VK_TAB, 0x0F, 0},     {VK_RETURN, 0x1C, 0},  {VK_SHIFT, 0x2A, 0},
    {VK_CONTROL, 0x1D, 0}, {VK_MENU, 0x38, 0},   {VK_CAPITAL, 0x3A, 0}, {VK_ESCAPE, 0x01, 0},
    {VK_SPACE, 0x39, 0},  {VK_PRIOR, 0x49, 1},   {VK_NEXT, 0x51, 1},    {VK_END, 0x4F, 1},
    {VK_HOME, 0x47, 1},   {VK_LEFT, 0x4B, 1},    {VK_UP, 0x48, 1},      {VK_RIGHT, 0x4D, 1},
    {VK_DOWN, 0x50, 1},   {VK_INSERT, 0x52, 1},  {VK_DELETE, 0x53, 1},  {0x5D, 0x5D, 1},
    {VK_F1, 0x3B, 0},     {VK_F2, 0x3C, 0},      {VK_F3, 0x3D, 0},      {VK_F4, 0x3E, 0},
    {VK_F5, 0x3F, 0},     {VK_F6, 0x40, 0},      {VK_F7, 0x41, 0},      {VK_F8, 0x42, 0},
    {VK_F9, 0x43, 0},     {VK_F10, 0x44, 0},     {VK_F11, 0x57, 0},     {VK_F12, 0x58, 0},
    {VK_NUMLOCK, 0x45, 0}, {VK_MULTIPLY, 0x37, 0}, {VK_ADD, 0x4E, 0},   {VK_SUBTRACT, 0x4A, 0},
    {VK_DECIMAL, 0x53, 0}, {VK_DIVIDE, 0x35, 1}, {VK_NUMPAD0, 0x52, 0}, {VK_NUMPAD1, 0x4F, 0},
    {VK_NUMPAD2, 0x50, 0}, {VK_NUMPAD3, 0x51, 0}, {VK_NUMPAD4, 0x4B, 0}, {VK_NUMPAD5, 0x4C, 0},
    {VK_NUMPAD6, 0x4D, 0}, {VK_NUMPAD7, 0x47, 0}, {VK_NUMPAD8, 0x48, 0}, {VK_NUMPAD9, 0x49, 0},
    {0xBA, 0x27, 0},      {0xBB, 0x0D, 0},       {0xBC, 0x33, 0},       {0xBD, 0x0C, 0},
    {0xBE, 0x34, 0},      {0xBF, 0x35, 0},       {0xC0, 0x29, 0},       {0xDB, 0x1A, 0},
    {0xDC, 0x2B, 0},      {0xDD, 0x1B, 0},       {0xDE, 0x28, 0},
};

/* Scan codes of A..Z, in order. */
static const BYTE in_letters[26] = {0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17,
                                    0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13,
                                    0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};

volatile LONG probe_quiet;

static const char *in_id;
static CRITICAL_SECTION in_lock;
static DWORD in_deadline;
static volatile DWORD in_held;
static volatile DWORD in_held_until;
static volatile DWORD in_watch_until;
static volatile DWORD in_fired;
static volatile DWORD in_watch_count;
static BYTE in_keys[IN_HELD_KEYS];
static DWORD in_key_count;

static void in_scan(BYTE vk, BYTE *scan, DWORD *flags)
{
    DWORD index;

    *scan = 0;
    *flags = 0;
    if (vk >= 'A' && vk <= 'Z') {
        *scan = in_letters[vk - 'A'];
        return;
    }
    if (vk >= '1' && vk <= '9') {
        *scan = (BYTE) (0x02 + (vk - '1'));
        return;
    }
    if (vk == '0') {
        *scan = 0x0B;
        return;
    }
    for (index = 0; index < sizeof(in_scans) / sizeof(in_scans[0]); index++) {
        if (in_scans[index].vk == vk) {
            *scan = in_scans[index].scan;
            *flags = in_scans[index].extended ? KEYEVENTF_EXTENDEDKEY : 0;
            return;
        }
    }
}

static void in_send_key(BYTE vk, int up)
{
    BYTE scan;
    DWORD flags;

    in_scan(vk, &scan, &flags);
    keybd_event(vk, scan, flags | (up ? KEYEVENTF_KEYUP : 0), 0);
}

static DWORD in_absolute(long pixel, long extent)
{
    return ((DWORD) pixel * 65536 + 32768) / (DWORD) extent;
}

/* Every held button and key let go, each exactly once, whichever thread asks. */
static void in_let_go(int keys_too)
{
    DWORD held;
    BYTE keys[IN_HELD_KEYS];
    DWORD key_count = 0;
    DWORD index;

    EnterCriticalSection(&in_lock);
    held = in_held;
    in_held = 0;
    in_held_until = 0;
    if (keys_too) {
        for (index = 0; index < in_key_count; index++) {
            keys[index] = in_keys[index];
        }
        key_count = in_key_count;
        in_key_count = 0;
    }
    LeaveCriticalSection(&in_lock);
    if (held & IN_BUTTON_LEFT) {
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    }
    if (held & IN_BUTTON_RIGHT) {
        mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
    }
    for (index = 0; index < key_count; index++) {
        in_send_key(keys[index], 1);
    }
}

static void in_deadline_line(void)
{
    char line[IN_DEADLINE_LINE];
    DWORD length = 0;
    DWORD index;
    DWORD written;

    for (index = 0; in_id != NULL && in_id[index] != '\0' && length < 32; index++) {
        line[length++] = in_id[index];
    }
    for (index = 0; "|deadline\r\n"[index] != '\0'; index++) {
        line[length++] = "|deadline\r\n"[index];
    }
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, length, &written, NULL);
}

static DWORD WINAPI in_helper(LPVOID unused)
{
    (void) unused;
    for (;;) {
        DWORD now;
        DWORD until;

        Sleep(IN_POLL_MS);
        now = GetTickCount();
        until = in_held_until;
        if (until != 0 && (long) (now - until) >= 0) {
            in_fired++;
            in_let_go(0);
        }
        until = in_watch_until;
        if (until != 0 && (long) (now - until) >= 0) {
            in_watch_until = 0;
            in_watch_count++;
            if (probe_in_front()) {
                in_send_key(VK_ESCAPE, 0);
                in_send_key(VK_ESCAPE, 1);
            }
            in_let_go(1);
        }
        if ((long) (now - in_deadline) >= 0) {
            in_let_go(1);
            in_deadline_line();
            ExitProcess(4);
        }
    }
}

void probe_in_init(const char *id)
{
    HANDLE thread;
    DWORD thread_id;

    in_id = id;
    InitializeCriticalSection(&in_lock);
    in_deadline = GetTickCount() + PROBE_IN_DEADLINE_MS;
    thread = CreateThread(NULL, 0, in_helper, NULL, 0, &thread_id);
    if (thread != NULL) {
        CloseHandle(thread);
    }
}

int probe_in_front(void)
{
    HWND front = GetForegroundWindow();
    DWORD process = 0;

    if (front == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(front, &process);
    return process == GetCurrentProcessId();
}

void probe_in_move(long x, long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, in_absolute(x, IN_SCREEN_W),
                in_absolute(y, IN_SCREEN_H), 0, 0);
}

void probe_in_park(void)
{
    probe_in_move(IN_SCREEN_W - 1, IN_SCREEN_H - 1);
}

/* WindowFromPoint sends WM_NCHITTEST to this thread's windows: kept quiet. */
static int in_ours_at(long x, long y)
{
    POINT point;
    HWND window;
    DWORD process = 0;

    point.x = x;
    point.y = y;
    probe_quiet++;
    window = WindowFromPoint(point);
    probe_quiet--;
    if (window != NULL) {
        GetWindowThreadProcessId(window, &process);
    }
    if (window != NULL && process == GetCurrentProcessId()) {
        return 1;
    }
    probe_start("inmiss");
    probe_point("pt", x, y);
    probe_end();
    return 0;
}

void probe_in_click_any(long x, long y)
{
    probe_in_move(x, y);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

int probe_in_click(long x, long y)
{
    if (!in_ours_at(x, y)) {
        return 0;
    }
    probe_in_click_any(x, y);
    return 1;
}

int probe_in_rclick(long x, long y)
{
    if (!in_ours_at(x, y)) {
        return 0;
    }
    probe_in_move(x, y);
    mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
    return 1;
}

int probe_in_dblclick(long x, long y)
{
    if (!in_ours_at(x, y)) {
        return 0;
    }
    probe_in_click_any(x, y);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    return 1;
}

int probe_in_press(long x, long y, DWORD hold_ms)
{
    if (!in_ours_at(x, y)) {
        return 0;
    }
    probe_in_move(x, y);
    EnterCriticalSection(&in_lock);
    in_held |= IN_BUTTON_LEFT;
    in_held_until = GetTickCount() + hold_ms;
    if (in_held_until == 0) {
        in_held_until = 1;
    }
    LeaveCriticalSection(&in_lock);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    return 1;
}

void probe_in_release(void)
{
    in_let_go(0);
}

DWORD probe_in_fired(void)
{
    return in_fired;
}

static int in_front_or_say(BYTE vk)
{
    if (probe_in_front()) {
        return 1;
    }
    probe_start("fgmiss");
    probe_hex("vk", vk);
    probe_end();
    return 0;
}

int probe_in_key(BYTE vk)
{
    if (!in_front_or_say(vk)) {
        return 0;
    }
    in_send_key(vk, 0);
    in_send_key(vk, 1);
    return 1;
}

int probe_in_key_down(BYTE vk)
{
    if (!in_front_or_say(vk)) {
        return 0;
    }
    EnterCriticalSection(&in_lock);
    if (in_key_count < IN_HELD_KEYS) {
        in_keys[in_key_count] = vk;
        in_key_count++;
    }
    LeaveCriticalSection(&in_lock);
    in_send_key(vk, 0);
    return 1;
}

int probe_in_key_up(BYTE vk)
{
    DWORD index;
    DWORD kept = 0;
    int held = 0;

    EnterCriticalSection(&in_lock);
    for (index = 0; index < in_key_count; index++) {
        if (in_keys[index] == vk && !held) {
            held = 1;
            continue;
        }
        in_keys[kept] = in_keys[index];
        kept++;
    }
    in_key_count = kept;
    LeaveCriticalSection(&in_lock);
    /* A release always goes out: a key the watchdog already let go of is up anyway. */
    in_send_key(vk, 1);
    return held;
}

int probe_in_chord(BYTE modifier, BYTE vk)
{
    if (!probe_in_key_down(modifier)) {
        return 0;
    }
    in_send_key(vk, 0);
    in_send_key(vk, 1);
    probe_in_key_up(modifier);
    return 1;
}

int probe_in_type(const char *text)
{
    DWORD index;

    if (!in_front_or_say(0)) {
        return 0;
    }
    for (index = 0; text[index] != '\0'; index++) {
        char value = text[index];

        if (value >= 'a' && value <= 'z') {
            probe_in_key((BYTE) (value - 'a' + 'A'));
        } else if (value >= 'A' && value <= 'Z') {
            probe_in_chord(VK_SHIFT, (BYTE) value);
        } else if (value >= '0' && value <= '9') {
            probe_in_key((BYTE) value);
        } else if (value == ' ') {
            probe_in_key(VK_SPACE);
        } else if (value == '.') {
            probe_in_key(0xBE);
        } else if (value == ',') {
            probe_in_key(0xBC);
        } else if (value == '-') {
            probe_in_key(0xBD);
        }
    }
    return 1;
}

void probe_in_watch(DWORD ms)
{
    DWORD until = GetTickCount() + ms;

    in_watch_until = until != 0 ? until : 1;
}

void probe_in_watch_off(void)
{
    in_watch_until = 0;
}

DWORD probe_in_watch_fired(void)
{
    return in_watch_count;
}
