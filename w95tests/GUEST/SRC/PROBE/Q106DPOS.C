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
 * DirectSound's cursors over time. A console program with a hidden window for
 * the cooperative level, at DSSCL_PRIORITY with the primary buffer at 22050 Hz
 * stereo 16-bit; one entry, Q106DPOS. Its lines are times and positions,
 * which differ from run to run: they describe the mixer for a model and are
 * never held line for line.
 *
 *   - run: buffers at 22050 Hz stereo 16-bit, 11025 Hz mono 8-bit, 44100 Hz
 *     stereo 16-bit and 22050 Hz mono 16-bit, and a music buffer of 45,056
 *     bytes with DSBCAPS_GLOBALFOCUS, each without and with
 *     DSBCAPS_GETCURRENTPOSITION2: GetCurrentPosition about once a
 *     millisecond for 300 ms after a looping Play, kept in memory and
 *     summed up after Stop (the samples, the changes, the first change's
 *     time, the play cursor's least and greatest step, the write cursor's
 *     least and greatest lead, the rate by timeGetTime), then the first
 *     eight changes;
 *   - edges: the cursors when made, at Play, 100 ms later, at a
 *     SetCurrentPosition while playing and 20 ms later, at Stop and 50 ms
 *     later, and at a Play that resumes;
 *   - end: how long a static buffer of 100 ms, and a plain one, take to
 *     stop by themselves, and where their cursors stand then.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#include <mmsystem.h>

#include "Q106DX.H"

#define Q106P_ID "Q106DPOS"
#define Q106P_SAMPLES 400
#define Q106P_SPAN_MS 300UL
#define Q106P_CHANGES 8
#define Q106P_EDGES 8
#define Q106P_MARKER 0x51065106UL
#define Q106P_POS2 0x00010000UL

typedef struct Q106PFormat {
    const char *name;
    DWORD flags;
    DWORD bytes;
    DWORD channels;
    DWORD rate;
    DWORD bits;
} Q106PFormat;

static const Q106PFormat q106p_formats[] = {
    {"s22k16", 0xE0, 44100, 2, 22050, 16},
    {"m11k8", 0xE0, 11025, 1, 11025, 8},
    {"s44k16", 0xE0, 88200, 2, 44100, 16},
    {"m22k16", 0xE0, 22050, 1, 22050, 16},
    {"music", 0x8000, 45056, 2, 22050, 16}};

static const char *const q106p_edge_names[Q106P_EDGES] = {
    "made", "played", "play100", "set", "set20", "stopped", "stop50", "resumed"};

static HMODULE q106p_dll;
static Q106DSCreate q106p_create;
static void *q106p_ds;
static void *q106p_primary;
static HWND q106p_window;
static DWORD q106p_time[Q106P_SAMPLES];
static DWORD q106p_play[Q106P_SAMPLES];
static DWORD q106p_write[Q106P_SAMPLES];
static DWORD q106p_edge_time[Q106P_EDGES];
static DWORD q106p_edge_play[Q106P_EDGES];
static DWORD q106p_edge_write[Q106P_EDGES];
static BYTE q106p_format[20];
static DWORD q106p_bd[8];
static DWORD q106p_bcaps[Q106_DSBCAPS_DWORDS];

static void q106p_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q106p_put16(BYTE *at, DWORD value)
{
    at[0] = (BYTE) (value & 0xFF);
    at[1] = (BYTE) ((value >> 8) & 0xFF);
}

static void q106p_put32(BYTE *at, DWORD value)
{
    q106p_put16(at, value & 0xFFFF);
    q106p_put16(at + 2, value >> 16);
}

static void q106p_wave(DWORD channels, DWORD rate, DWORD bits)
{
    DWORD block = channels * bits / 8;

    probe_zero(q106p_format, sizeof(q106p_format));
    q106p_put16(q106p_format + Q106_WF_TAG, 1);
    q106p_put16(q106p_format + Q106_WF_CHANNELS, channels);
    q106p_put32(q106p_format + Q106_WF_RATE, rate);
    q106p_put32(q106p_format + Q106_WF_AVERAGE, rate * block);
    q106p_put16(q106p_format + Q106_WF_ALIGN, block);
    q106p_put16(q106p_format + Q106_WF_BITS, bits);
}

static void *q106p_buffer(DWORD flags, DWORD bytes, int with_format, long *answer)
{
    void *buffer = (void *) Q106P_MARKER;

    probe_zero(q106p_bd, sizeof(q106p_bd));
    q106p_bd[Q106_BD_SIZE] = 0x14;
    q106p_bd[Q106_BD_FLAGS] = flags;
    q106p_bd[Q106_BD_BYTES] = bytes;
    q106p_bd[Q106_BD_FORMAT] = with_format ? (DWORD) q106p_format : 0;
    *answer = Q106_CALL3(q106p_ds, Q106_DS_CREATESOUNDBUFFER, q106p_bd, &buffer, NULL);
    if (*answer != 0 || buffer == (void *) Q106P_MARKER) {
        return NULL;
    }
    return buffer;
}

/* The whole buffer silent: 0 for 16-bit samples, 80h for 8-bit ones. */
static void q106p_silence(void *buffer, DWORD bytes, DWORD bits)
{
    BYTE *first = NULL;
    BYTE *second = NULL;
    DWORD first_bytes = 0;
    DWORD second_bytes = 0;
    DWORD index;

    if (Q106_CALL7(buffer, Q106_SB_LOCK, 0, bytes, &first, &first_bytes, &second, &second_bytes,
                   0) != 0) {
        return;
    }
    for (index = 0; index < first_bytes; index++) {
        first[index] = bits == 8 ? 0x80 : 0;
    }
    Q106_CALL4(buffer, Q106_SB_UNLOCK, first, first_bytes, second, second_bytes);
}

/* The cursors about once a millisecond until @p span has passed since @p start. */
static DWORD q106p_sample(void *buffer, DWORD start, DWORD span)
{
    DWORD count = 0;
    DWORD now = timeGetTime();

    while (now - start < span && count < Q106P_SAMPLES) {
        DWORD last = now;

        q106p_time[count] = now - start;
        q106p_play[count] = Q106P_MARKER;
        q106p_write[count] = Q106P_MARKER;
        Q106_CALL2(buffer, Q106_SB_GETCURRENTPOSITION, &q106p_play[count], &q106p_write[count]);
        count++;
        do {
            now = timeGetTime();
        } while (now == last);
    }
    return count;
}

static DWORD q106p_distance(DWORD to, DWORD from, DWORD size)
{
    if (to >= from) {
        return to - from;
    }
    return to + size - from;
}

static void q106p_summary(const char *name, DWORD mode, DWORD count, DWORD size)
{
    DWORD changes = 0;
    DWORD first = Q106P_MARKER;
    DWORD last = 0;
    DWORD step_min = Q106P_MARKER;
    DWORD step_max = 0;
    DWORD lead_min = Q106P_MARKER;
    DWORD lead_max = 0;
    DWORD advance = 0;
    DWORD rate = 0;
    DWORD index;

    for (index = 0; index < count; index++) {
        DWORD lead = q106p_distance(q106p_write[index], q106p_play[index], size);

        lead_min = lead < lead_min ? lead : lead_min;
        lead_max = lead > lead_max ? lead : lead_max;
        if (index > 0 && q106p_play[index] != q106p_play[index - 1]) {
            DWORD step = q106p_distance(q106p_play[index], q106p_play[index - 1], size);

            step_min = step < step_min ? step : step_min;
            step_max = step > step_max ? step : step_max;
            if (changes == 0) {
                first = q106p_time[index];
            } else {
                advance += step;
            }
            last = q106p_time[index];
            changes++;
        }
    }
    if (changes > 1 && last > first) {
        rate = advance * 1000UL / (last - first);
    }
    probe_start("sum");
    probe_str("c", name);
    probe_u32("m", mode);
    probe_u32("n", count);
    probe_u32("ch", changes);
    probe_u32("first", first);
    probe_u32("smin", step_min);
    probe_u32("smax", step_max);
    probe_u32("lmin", lead_min);
    probe_u32("lmax", lead_max);
    probe_u32("rate", rate);
    probe_end();
    changes = 0;
    for (index = 1; index < count && changes < Q106P_CHANGES; index++) {
        if (q106p_play[index] != q106p_play[index - 1]) {
            probe_start("chg");
            probe_str("c", name);
            probe_u32("m", mode);
            probe_u32("i", changes);
            probe_u32("t", q106p_time[index]);
            probe_u32("p", q106p_play[index]);
            probe_u32("w", q106p_write[index]);
            probe_end();
            changes++;
        }
    }
}

static void q106p_run(const Q106PFormat *it, DWORD mode)
{
    DWORD flags = mode != 0 ? it->flags | Q106P_POS2 : it->flags;
    DWORD first_play = Q106P_MARKER;
    DWORD first_write = Q106P_MARKER;
    DWORD count = 0;
    long played = -1;
    long answer;
    void *buffer;

    q106p_wave(it->channels, it->rate, it->bits);
    buffer = q106p_buffer(flags, it->bytes, 1, &answer);
    probe_zero(q106p_bcaps, sizeof(q106p_bcaps));
    if (buffer != NULL) {
        DWORD start;

        q106p_bcaps[0] = Q106_DSBCAPS_DWORDS * 4;
        Q106_CALL1(buffer, Q106_SB_GETCAPS, q106p_bcaps);
        q106p_silence(buffer, it->bytes, it->bits);
        Q106_CALL2(buffer, Q106_SB_GETCURRENTPOSITION, &first_play, &first_write);
        start = timeGetTime();
        played = Q106_CALL3(buffer, Q106_SB_PLAY, 0, 0, Q106_DSBPLAY_LOOPING);
        count = q106p_sample(buffer, start, Q106P_SPAN_MS);
        Q106_CALL0(buffer, Q106_SB_STOP);
    }
    probe_start("run");
    probe_str("c", it->name);
    probe_u32("m", mode);
    probe_hex("r", (DWORD) answer);
    probe_hex("fl", q106p_bcaps[1]);
    probe_hex("rp", (DWORD) played);
    probe_u32("p0", first_play);
    probe_u32("w0", first_write);
    probe_end();
    if (buffer != NULL) {
        q106p_summary(it->name, mode, count, it->bytes);
        Q106_RELEASE(buffer);
    }
}

static void q106p_edge(void *buffer, DWORD slot, DWORD start)
{
    q106p_edge_play[slot] = Q106P_MARKER;
    q106p_edge_write[slot] = Q106P_MARKER;
    Q106_CALL2(buffer, Q106_SB_GETCURRENTPOSITION, &q106p_edge_play[slot],
               &q106p_edge_write[slot]);
    q106p_edge_time[slot] = timeGetTime() - start;
}

static void q106p_edges_phase(void)
{
    long answer;
    void *buffer;
    DWORD start;
    DWORD slot;

    q106p_phase("edges");
    q106p_wave(2, 22050, 16);
    buffer = q106p_buffer(0xE0, 44100, 1, &answer);
    if (buffer == NULL) {
        probe_start("edges");
        probe_hex("r", (DWORD) answer);
        probe_end();
        return;
    }
    q106p_silence(buffer, 44100, 16);
    start = timeGetTime();
    q106p_edge(buffer, 0, start);
    Q106_CALL3(buffer, Q106_SB_PLAY, 0, 0, Q106_DSBPLAY_LOOPING);
    q106p_edge(buffer, 1, start);
    Sleep(100);
    q106p_edge(buffer, 2, start);
    Q106_CALL1(buffer, Q106_SB_SETCURRENTPOSITION, 22048);
    q106p_edge(buffer, 3, start);
    Sleep(20);
    q106p_edge(buffer, 4, start);
    Q106_CALL0(buffer, Q106_SB_STOP);
    q106p_edge(buffer, 5, start);
    Sleep(50);
    q106p_edge(buffer, 6, start);
    Q106_CALL3(buffer, Q106_SB_PLAY, 0, 0, Q106_DSBPLAY_LOOPING);
    q106p_edge(buffer, 7, start);
    Q106_CALL0(buffer, Q106_SB_STOP);
    Q106_RELEASE(buffer);
    for (slot = 0; slot < Q106P_EDGES; slot++) {
        probe_start("edge");
        probe_str("c", q106p_edge_names[slot]);
        probe_u32("t", q106p_edge_time[slot]);
        probe_u32("p", q106p_edge_play[slot]);
        probe_u32("w", q106p_edge_write[slot]);
        probe_end();
    }
}

/* How long a buffer of 100 ms takes to stop by itself. */
static void q106p_end_one(const char *name, DWORD flags)
{
    DWORD status = Q106P_MARKER;
    DWORD play = Q106P_MARKER;
    DWORD write = Q106P_MARKER;
    DWORD took = Q106P_MARKER;
    long played = -1;
    long answer;
    void *buffer;

    q106p_wave(1, 22050, 16);
    buffer = q106p_buffer(flags, 4410, 1, &answer);
    if (buffer != NULL) {
        DWORD start;

        q106p_silence(buffer, 4410, 16);
        start = timeGetTime();
        played = Q106_CALL3(buffer, Q106_SB_PLAY, 0, 0, 0);
        while (timeGetTime() - start < 1000) {
            status = Q106P_MARKER;
            Q106_CALL1(buffer, Q106_SB_GETSTATUS, &status);
            if ((status & Q106_DSBSTATUS_PLAYING) == 0) {
                took = timeGetTime() - start;
                break;
            }
        }
        Q106_CALL2(buffer, Q106_SB_GETCURRENTPOSITION, &play, &write);
        Q106_RELEASE(buffer);
    }
    probe_start("end");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_hex("rp", (DWORD) played);
    probe_u32("ms", took);
    probe_hex("st", status);
    probe_u32("p", play);
    probe_u32("w", write);
    probe_end();
}

static LRESULT CALLBACK q106p_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

void w95t_entry(void)
{
    WNDCLASSA wc;
    long answer;
    long level = -1;
    long formatted = -1;
    DWORD index;

    probe_no_fault_box();
    probe_begin(Q106P_ID);
    probe_in_init(Q106P_ID);
    probe_env("start");
    q106p_dll = LoadLibraryA("DSOUND.DLL");
    if (q106p_dll != NULL) {
        q106p_create = (Q106DSCreate) GetProcAddress(q106p_dll, "DirectSoundCreate");
    }
    answer = q106p_create != NULL ? q106p_create(NULL, &q106p_ds, NULL) : -1;
    if (answer != 0 || q106p_ds == NULL) {
        probe_start("none");
        probe_str("dll", "DSOUND.DLL");
        probe_set("h", q106p_dll);
        probe_hex("r", (DWORD) answer);
        probe_end();
        probe_env("end");
        probe_finish();
    }
    timeBeginPeriod(1);
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q106p_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "Q106P";
    RegisterClassA(&wc);
    q106p_window = CreateWindowExA(0, "Q106P", "Q106P", WS_OVERLAPPEDWINDOW, 10, 10, 200, 100,
                                   NULL, NULL, wc.hInstance, NULL);
    level = Q106_CALL2(q106p_ds, Q106_DS_SETCOOPERATIVELEVEL, q106p_window, Q106_DSSCL_PRIORITY);
    q106p_primary = q106p_buffer(Q106_DSBCAPS_PRIMARYBUFFER, 0, 0, &answer);
    if (q106p_primary != NULL) {
        q106p_wave(2, 22050, 16);
        formatted = Q106_CALL1(q106p_primary, Q106_SB_SETFORMAT, q106p_format);
    }
    probe_start("setup");
    probe_hex("level", (DWORD) level);
    probe_hex("prim", (DWORD) answer);
    probe_hex("fmt", (DWORD) formatted);
    probe_end();
    q106p_phase("run");
    for (index = 0; index < sizeof(q106p_formats) / sizeof(q106p_formats[0]); index++) {
        q106p_run(&q106p_formats[index], 0);
        q106p_run(&q106p_formats[index], 1);
    }
    q106p_edges_phase();
    q106p_phase("end");
    q106p_end_one("static", 0xE2);
    q106p_end_one("plain", 0xE0);
    if (q106p_primary != NULL) {
        Q106_RELEASE(q106p_primary);
    }
    Q106_RELEASE(q106p_ds);
    DestroyWindow(q106p_window);
    timeEndPeriod(1);
    probe_env("end");
    probe_finish();
}
