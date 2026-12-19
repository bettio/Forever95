/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * DirectSound's mixing, read from the recording made beside the run. A
 * console program with a window of its own in front, at DSSCL_PRIORITY with
 * the primary buffer at 22050 Hz stereo 16-bit (the recording's format, so
 * that samples compare exactly) and playing, so the sound card never stops
 * between cases; one entry, Q106DMIX. Each case starts 700 ms after the one
 * before (1200 ms after the slowed one) and is marked by a "tm" line with
 * its time in milliseconds since the program began; a tone is a sine of
 * 1102.5 Hz (20 samples a period) for 400 ms in both channels:
 *
 *   - ref: amplitude 8192, at volume 0 and pan 0;
 *   - volume: -600, -1200 and -2400 hundredths of a decibel;
 *   - pan: 1000, -1000 and -10000;
 *   - frequency: the buffer played at 11025 and at 44100 Hz;
 *   - ratio: an impulse every 10 frames played at 16097 Hz (the
 *     interpolation);
 *   - clip: a tone of amplitude 24576 with a level of 16384 beside it;
 *   - eight: a buffer of 8-bit samples, 64 about 128;
 *   - focus: while a child's window is in front, a buffer without
 *     DSBCAPS_GLOBALFOCUS and one with it, then the first again once this
 *     program's window is back in front (the muting).
 *
 * With no device it prints DirectSoundCreate's answer and ends. The window
 * that was in front at the start is put back at the end.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#include <mmsystem.h>

#include "Q106DX.H"

#define Q106X_ID "Q106DMIX"
#define Q106X_MARKER 0x51065106UL
#define Q106X_FRAMES 8820UL
#define Q106X_GAP_MS 700UL
#define Q106X_CHILD_MS 3000UL

static const long q106x_quarter[6] = {0, 2531, 4815, 6627, 7791, 8192};

static HMODULE q106x_dll;
static Q106DSCreate q106x_create;
static void *q106x_ds;
static void *q106x_primary;
static HWND q106x_window;
static DWORD q106x_start;
static BYTE q106x_format[20];
static DWORD q106x_bd[8];

static void q106x_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q106x_put16(BYTE *at, DWORD value)
{
    at[0] = (BYTE) (value & 0xFF);
    at[1] = (BYTE) ((value >> 8) & 0xFF);
}

static void q106x_put32(BYTE *at, DWORD value)
{
    q106x_put16(at, value & 0xFFFF);
    q106x_put16(at + 2, value >> 16);
}

/* Sample @p k (0 to 19) of the sine, times @p scale. */
static long q106x_sine(DWORD k, long scale)
{
    DWORD q = k % 10;
    long value = q <= 5 ? q106x_quarter[q] : q106x_quarter[10 - q];

    return k >= 10 ? -(value * scale) : value * scale;
}

/* 22050 Hz stereo at @p bits, in q106x_format. */
static void q106x_wave(DWORD bits)
{
    DWORD block = 2 * bits / 8;

    probe_zero(q106x_format, sizeof(q106x_format));
    q106x_put16(q106x_format + Q106_WF_TAG, 1);
    q106x_put16(q106x_format + Q106_WF_CHANNELS, 2);
    q106x_put32(q106x_format + Q106_WF_RATE, 22050);
    q106x_put32(q106x_format + Q106_WF_AVERAGE, 22050 * block);
    q106x_put16(q106x_format + Q106_WF_ALIGN, block);
    q106x_put16(q106x_format + Q106_WF_BITS, bits);
}

static void *q106x_buffer(DWORD flags, DWORD bits, DWORD bytes, long *answer)
{
    void *buffer = (void *) Q106X_MARKER;

    q106x_wave(bits);
    probe_zero(q106x_bd, sizeof(q106x_bd));
    q106x_bd[Q106_BD_SIZE] = 0x14;
    q106x_bd[Q106_BD_FLAGS] = flags;
    q106x_bd[Q106_BD_BYTES] = bytes;
    q106x_bd[Q106_BD_FORMAT] = (flags & Q106_DSBCAPS_PRIMARYBUFFER) != 0 ? 0 : (DWORD) q106x_format;
    *answer = Q106_CALL3(q106x_ds, Q106_DS_CREATESOUNDBUFFER, q106x_bd, &buffer, NULL);
    if (*answer != 0 || buffer == (void *) Q106X_MARKER) {
        return NULL;
    }
    return buffer;
}

/* The buffer's 16-bit stereo frames: the sine times @p scale plus @p level, or impulses. */
static void q106x_fill16(void *buffer, long scale, long level, int impulses)
{
    BYTE *first = NULL;
    BYTE *second = NULL;
    DWORD first_bytes = 0;
    DWORD second_bytes = 0;
    DWORD frame;

    if (Q106_CALL7(buffer, Q106_SB_LOCK, 0, Q106X_FRAMES * 4, &first, &first_bytes, &second,
                   &second_bytes, 0) != 0) {
        return;
    }
    for (frame = 0; frame < first_bytes / 4; frame++) {
        long value = level + q106x_sine(frame % 20, scale);

        if (impulses) {
            value = frame % 10 == 0 ? 16384 : 0;
        }
        q106x_put16(first + frame * 4, (DWORD) value & 0xFFFF);
        q106x_put16(first + frame * 4 + 2, (DWORD) value & 0xFFFF);
    }
    Q106_CALL4(buffer, Q106_SB_UNLOCK, first, first_bytes, second, second_bytes);
}

static void q106x_fill8(void *buffer)
{
    BYTE *first = NULL;
    BYTE *second = NULL;
    DWORD first_bytes = 0;
    DWORD second_bytes = 0;
    DWORD frame;

    if (Q106_CALL7(buffer, Q106_SB_LOCK, 0, Q106X_FRAMES * 2, &first, &first_bytes, &second,
                   &second_bytes, 0) != 0) {
        return;
    }
    for (frame = 0; frame < first_bytes / 2; frame++) {
        DWORD k = frame % 20;
        DWORD q = k % 10;
        long size = (q <= 5 ? q106x_quarter[q] : q106x_quarter[10 - q]) / 128;
        long value = k >= 10 ? 128 - size : 128 + size;

        first[frame * 2] = (BYTE) value;
        first[frame * 2 + 1] = (BYTE) value;
    }
    Q106_CALL4(buffer, Q106_SB_UNLOCK, first, first_bytes, second, second_bytes);
}

/* Until @p ms have passed since @p at, the window's messages handled. */
static void q106x_wait(DWORD at, DWORD ms)
{
    MSG message;

    while (timeGetTime() - at < ms) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(5);
    }
}

/* The case's mark, then its gap. */
static void q106x_play(const char *name, void **buffers, DWORD count, DWORD gap)
{
    long played[2];
    DWORD at = timeGetTime();
    DWORD index;

    for (index = 0; index < count; index++) {
        played[index] = Q106_CALL3(buffers[index], Q106_SB_PLAY, 0, 0, 0);
    }
    probe_start("tm");
    probe_str("n", name);
    probe_u32("at", at - q106x_start);
    probe_end();
    probe_start("play");
    probe_str("c", name);
    probe_hex("r", (DWORD) played[0]);
    if (count > 1) {
        probe_hex("r2", (DWORD) played[1]);
    }
    probe_end();
    q106x_wait(at, gap);
    for (index = 0; index < count; index++) {
        Q106_CALL0(buffers[index], Q106_SB_STOP);
    }
}

static void q106x_tone(const char *name, DWORD flags, long volume, long pan, DWORD frequency,
                       DWORD gap)
{
    long answer;
    long set_volume;
    long set_pan;
    long set_frequency = 0;
    void *buffer = q106x_buffer(flags, 16, Q106X_FRAMES * 4, &answer);

    if (buffer == NULL) {
        probe_start("case");
        probe_str("c", name);
        probe_hex("r", (DWORD) answer);
        probe_end();
        return;
    }
    q106x_fill16(buffer, 1, 0, frequency == 16097);
    set_volume = Q106_CALL1(buffer, Q106_SB_SETVOLUME, volume);
    set_pan = Q106_CALL1(buffer, Q106_SB_SETPAN, pan);
    if (frequency != 0) {
        set_frequency = Q106_CALL1(buffer, Q106_SB_SETFREQUENCY, frequency);
    }
    probe_start("case");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_hex("rv", (DWORD) set_volume);
    probe_hex("rp", (DWORD) set_pan);
    probe_hex("rf", (DWORD) set_frequency);
    probe_end();
    q106x_play(name, &buffer, 1, gap);
    Q106_RELEASE(buffer);
}

static void q106x_clip(void)
{
    void *buffers[2];
    long one;
    long two;

    buffers[0] = q106x_buffer(0xE0, 16, Q106X_FRAMES * 4, &one);
    buffers[1] = q106x_buffer(0xE0, 16, Q106X_FRAMES * 4, &two);
    probe_start("case");
    probe_str("c", "clip");
    probe_hex("r", (DWORD) one);
    probe_hex("r2", (DWORD) two);
    probe_end();
    if (buffers[0] != NULL && buffers[1] != NULL) {
        q106x_fill16(buffers[0], 3, 0, 0);
        q106x_fill16(buffers[1], 0, 16384, 0);
        q106x_play("clip", buffers, 2, Q106X_GAP_MS);
    }
    if (buffers[1] != NULL) {
        Q106_RELEASE(buffers[1]);
    }
    if (buffers[0] != NULL) {
        Q106_RELEASE(buffers[0]);
    }
}

static void q106x_eight(void)
{
    long answer;
    void *buffer = q106x_buffer(0xE0, 8, Q106X_FRAMES * 2, &answer);

    probe_start("case");
    probe_str("c", "eight");
    probe_hex("r", (DWORD) answer);
    probe_end();
    if (buffer != NULL) {
        q106x_fill8(buffer);
        q106x_play("eight", &buffer, 1, Q106X_GAP_MS);
        Q106_RELEASE(buffer);
    }
}

static void q106x_front(const char *name)
{
    probe_start("front");
    probe_str("c", name);
    probe_u32("own", (DWORD) (GetForegroundWindow() == q106x_window));
    probe_end();
}

static void q106x_focus(void)
{
    PROCESS_INFORMATION process;
    DWORD code = Q106X_MARKER;
    int spawned = probe_spawn_self("/front", &process);

    q106x_wait(timeGetTime(), 500);
    q106x_front("child");
    q106x_tone("normal", 0xE0, 0, 0, 0, Q106X_GAP_MS);
    q106x_tone("global", 0xE0 | Q106_DSBCAPS_GLOBALFOCUS, 0, 0, 0, Q106X_GAP_MS);
    if (spawned) {
        DWORD at = timeGetTime();

        while (WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT &&
               timeGetTime() - at < Q106X_CHILD_MS) {
            q106x_wait(timeGetTime(), 20);
        }
        if (WaitForSingleObject(process.hProcess, 0) == WAIT_TIMEOUT) {
            TerminateProcess(process.hProcess, 0x51060001UL);
            WaitForSingleObject(process.hProcess, 2000);
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("child");
    probe_u32("ok", (DWORD) spawned);
    probe_hex("x", code);
    probe_end();
    SetForegroundWindow(q106x_window);
    q106x_wait(timeGetTime(), 200);
    q106x_front("back");
    q106x_tone("back", 0xE0, 0, 0, 0, Q106X_GAP_MS);
}

static LRESULT CALLBACK q106x_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static HWND q106x_make_window(const char *title)
{
    WNDCLASSA wc;
    HWND window;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q106x_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = "Q106X";
    RegisterClassA(&wc);
    window = CreateWindowExA(0, "Q106X", title, WS_OVERLAPPEDWINDOW, 40, 40, 240, 120, NULL, NULL,
                             wc.hInstance, NULL);
    ShowWindow(window, SW_SHOWNORMAL);
    UpdateWindow(window);
    SetForegroundWindow(window);
    return window;
}

/* The child: a window in front for a while, and nothing printed. */
static void q106x_child(void)
{
    q106x_make_window("Q106DMIX child");
    q106x_wait(timeGetTime(), 2500);
    ExitProcess(0);
}

void w95t_entry(void)
{
    HWND before;
    long answer;
    long level;
    long formatted = -1;
    long played = -1;

    probe_no_fault_box();
    if (probe_has_argument("/front")) {
        q106x_child();
    }
    q106x_start = timeGetTime();
    probe_begin(Q106X_ID);
    probe_in_init(Q106X_ID);
    probe_env("start");
    q106x_dll = LoadLibraryA("DSOUND.DLL");
    if (q106x_dll != NULL) {
        q106x_create = (Q106DSCreate) GetProcAddress(q106x_dll, "DirectSoundCreate");
    }
    answer = q106x_create != NULL ? q106x_create(NULL, &q106x_ds, NULL) : -1;
    if (answer != 0 || q106x_ds == NULL) {
        probe_start("none");
        probe_str("dll", "DSOUND.DLL");
        probe_set("h", q106x_dll);
        probe_hex("r", (DWORD) answer);
        probe_end();
        probe_env("end");
        probe_finish();
    }
    timeBeginPeriod(1);
    before = GetForegroundWindow();
    q106x_window = q106x_make_window("Q106DMIX");
    q106x_wait(timeGetTime(), 200);
    q106x_front("start");
    level = Q106_CALL2(q106x_ds, Q106_DS_SETCOOPERATIVELEVEL, q106x_window, Q106_DSSCL_PRIORITY);
    q106x_primary = q106x_buffer(Q106_DSBCAPS_PRIMARYBUFFER, 16, 0, &answer);
    if (q106x_primary != NULL) {
        q106x_wave(16);
        formatted = Q106_CALL1(q106x_primary, Q106_SB_SETFORMAT, q106x_format);
        played = Q106_CALL3(q106x_primary, Q106_SB_PLAY, 0, 0, Q106_DSBPLAY_LOOPING);
    }
    probe_start("setup");
    probe_hex("level", (DWORD) level);
    probe_hex("prim", (DWORD) answer);
    probe_hex("fmt", (DWORD) formatted);
    probe_hex("play", (DWORD) played);
    probe_end();
    q106x_wait(timeGetTime(), 300);
    q106x_phase("tones");
    q106x_tone("ref", 0xE0, 0, 0, 0, Q106X_GAP_MS);
    q106x_tone("v600", 0xE0, -600, 0, 0, Q106X_GAP_MS);
    q106x_tone("v1200", 0xE0, -1200, 0, 0, Q106X_GAP_MS);
    q106x_tone("v2400", 0xE0, -2400, 0, 0, Q106X_GAP_MS);
    q106x_tone("p1000", 0xE0, 0, 1000, 0, Q106X_GAP_MS);
    q106x_tone("pm1000", 0xE0, 0, -1000, 0, Q106X_GAP_MS);
    q106x_tone("pm10000", 0xE0, 0, -10000, 0, Q106X_GAP_MS);
    q106x_tone("fhalf", 0xE0, 0, 0, 11025, 1200);
    q106x_tone("fdouble", 0xE0, 0, 0, 44100, Q106X_GAP_MS);
    q106x_tone("ratio", 0xE0, 0, 0, 16097, Q106X_GAP_MS);
    q106x_clip();
    q106x_eight();
    q106x_phase("focus");
    q106x_focus();
    q106x_phase("end");
    if (q106x_primary != NULL) {
        Q106_CALL0(q106x_primary, Q106_SB_STOP);
        Q106_RELEASE(q106x_primary);
    }
    Q106_RELEASE(q106x_ds);
    DestroyWindow(q106x_window);
    if (before != NULL && IsWindow(before)) {
        SetForegroundWindow(before);
    }
    timeEndPeriod(1);
    probe_env("end");
    probe_finish();
}
