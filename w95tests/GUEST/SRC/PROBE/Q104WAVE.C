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
 * waveOut's cycle on device 0, as Windows 95 runs it with a sound card (with
 * none, each phase prints waveOutOpen's refusal and stops). One entry,
 * Q104WAVE; it has a window of its own for CALLBACK_WINDOW. Every buffer
 * plays its own pitch, so the recording made beside the run shows which
 * buffer played when. The phases:
 *
 *   - window, function, thread, event: open, prepare three 100 ms buffers,
 *     write them, wait for them, unprepare them and close, with each
 *     callback kind; each header's flags after each step and at each
 *     notification; which notifications come, in which order, on which
 *     thread, with what in them; how often an event is set;
 *   - pos: waveOutGetPosition with each kind of time before a write, while
 *     a second plays, after it and after a reset; a structure too small;
 *   - pause: paused before the first write, then during a buffer, and
 *     restarted: where the position stands meanwhile;
 *   - reset: three 300 ms buffers reset during the first: what each header
 *     says after, which notifications come;
 *   - loop: one buffer looped three times; ten times with waveOutBreakLoop
 *     after 250 ms; a loop over two buffers;
 *   - volume: waveOutGetVolume by device and by handle, waveOutSetVolume,
 *     and the volume put back;
 *   - errors: an unprepared write, a header prepared twice, an unprepare and
 *     a close while playing, a write after the close, an empty buffer,
 *     headers of the wrong size, waveOutGetID, waveOutMessage;
 *   - formats: 200 ms in each of 8-bit mono at 11025 Hz, 8-bit stereo at
 *     22050 Hz, 16-bit mono at 22050 Hz and 16-bit stereo at 44100 Hz.
 *
 * Answers go on their own lines; milliseconds (since this program began, by
 * timeGetTime) go on "tm" lines of their own, which hold times and nothing
 * else. Every WINMM call is imported.
 */

#include "PROBEPX.H"

#include <mmsystem.h>

#define Q104W_ID "Q104WAVE"
#define Q104W_CALLBACK_EVENT 0x00050000UL
#define Q104W_RATE 22050UL
#define Q104W_SHORT (Q104W_RATE / 10)
#define Q104W_MID (Q104W_RATE * 3 / 10)
#define Q104W_SECOND Q104W_RATE
#define Q104W_FORMAT_BYTES (44100UL * 4 / 5)
#define Q104W_LOG 48
#define Q104W_HEADERS 3

typedef struct Q104WEvent
{
    char source;
    UINT message;
    int header;
    DWORD instance;
    DWORD flags[Q104W_HEADERS];
    int other_thread;
    DWORD at;
} Q104WEvent;

static BYTE q104w_tones[Q104W_HEADERS][Q104W_MID];
static BYTE q104w_second[Q104W_SECOND];
static BYTE q104w_format[Q104W_FORMAT_BYTES];
static WAVEHDR q104w_headers[Q104W_HEADERS];
static Q104WEvent q104w_log[Q104W_LOG];
static LONG q104w_logged;
static DWORD q104w_main_thread;
static HWND q104w_window;
static DWORD q104w_start;

/* ---- helpers ---------------------------------------------------------------------------- */

static DWORD q104w_now(void)
{
    return timeGetTime() - q104w_start;
}

static void q104w_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    probe_start("tm");
    probe_str("p", name);
    probe_u32("at", q104w_now());
    probe_end();
}

static void q104w_time(const char *name, DWORD ms)
{
    probe_start("tm");
    probe_str("n", name);
    probe_u32("ms", ms);
    probe_end();
}

/* A triangle wave of @p hertz into 8-bit or 16-bit samples, every channel the same. */
static void q104w_triangle(BYTE *out, DWORD frames, DWORD rate, DWORD hertz, WORD bits,
                           WORD channels)
{
    DWORD step = hertz * 65536UL / rate;
    DWORD phase = 0;
    DWORD frame;
    WORD channel;

    for (frame = 0; frame < frames; frame++) {
        DWORD position = (phase >> 8) & 0xFF;
        long triangle = (long) (position < 128 ? position * 2 : (255 - position) * 2) - 127;

        for (channel = 0; channel < channels; channel++) {
            if (bits == 8) {
                *out++ = (BYTE) (128 + triangle * 3 / 4);
            } else {
                long sample = triangle * 96;

                *out++ = (BYTE) (sample & 0xFF);
                *out++ = (BYTE) ((sample >> 8) & 0xFF);
            }
        }
        phase = (phase + step) & 0xFFFF;
    }
}

static void q104w_pcm(WAVEFORMATEX *format, DWORD rate, WORD bits, WORD channels)
{
    probe_zero(format, sizeof(*format));
    format->wFormatTag = WAVE_FORMAT_PCM;
    format->nChannels = channels;
    format->nSamplesPerSec = rate;
    format->wBitsPerSample = bits;
    format->nBlockAlign = (WORD) (channels * bits / 8);
    format->nAvgBytesPerSec = rate * format->nBlockAlign;
}

static int q104w_which(const WAVEHDR *header)
{
    int index;

    for (index = 0; index < Q104W_HEADERS; index++) {
        if (header == &q104w_headers[index]) {
            return index;
        }
    }
    return header == NULL ? -1 : -2;
}

static void q104w_record(char source, UINT message, DWORD parameter, DWORD instance)
{
    LONG slot = InterlockedIncrement(&q104w_logged) - 1;
    Q104WEvent *event;
    int index;

    if (slot >= Q104W_LOG) {
        return;
    }
    event = &q104w_log[slot];
    event->source = source;
    event->message = message;
    event->header = message == MM_WOM_DONE ? q104w_which((const WAVEHDR *) parameter) : -3;
    event->instance = instance;
    for (index = 0; index < Q104W_HEADERS; index++) {
        event->flags[index] = q104w_headers[index].dwFlags;
    }
    event->other_thread = GetCurrentThreadId() != q104w_main_thread;
    event->at = q104w_now();
}

static void q104w_log_reset(void)
{
    q104w_logged = 0;
}

static const char *q104w_message_name(UINT message)
{
    switch (message) {
    case MM_WOM_OPEN:
        return "open";
    case MM_WOM_DONE:
        return "done";
    case MM_WOM_CLOSE:
        return "close";
    default:
        return "other";
    }
}

static void q104w_print_log(void)
{
    LONG count = q104w_logged < Q104W_LOG ? q104w_logged : Q104W_LOG;
    LONG index;
    char source[2];

    source[1] = '\0';
    for (index = 0; index < count; index++) {
        const Q104WEvent *event = &q104w_log[index];

        source[0] = event->source;
        probe_start("ev");
        probe_str("s", source);
        probe_str("m", q104w_message_name(event->message));
        if (event->message != MM_WOM_DONE) {
            probe_hex("msg", event->message);
        }
        probe_s32("h", event->header);
        probe_hex("f0", event->flags[0]);
        probe_hex("f1", event->flags[1]);
        probe_hex("f2", event->flags[2]);
        probe_str("thr", event->other_thread ? "other" : "same");
        probe_end();
        if (event->source == 'F') {
            probe_start("evi");
            probe_hex("inst", event->instance);
            probe_end();
        }
        q104w_time(q104w_message_name(event->message), event->at);
    }
    probe_start("evn");
    probe_u32("n", (DWORD) q104w_logged);
    probe_end();
}

/* Runs the message loop for @p ms, taking thread messages for CALLBACK_THREAD. */
static void q104w_pump(DWORD ms)
{
    DWORD start = timeGetTime();
    MSG message;

    do {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.hwnd == NULL && message.message >= MM_WOM_OPEN &&
                message.message <= MM_WOM_DONE) {
                q104w_record('T', message.message, (DWORD) message.lParam,
                             (DWORD) message.wParam);
            } else {
                DispatchMessageA(&message);
            }
        }
        Sleep(5);
    } while (timeGetTime() - start < ms);
}

static int q104w_all_done(DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        if ((q104w_headers[index].dwFlags & WHDR_DONE) == 0) {
            return 0;
        }
    }
    return 1;
}

/* Pumps until the first @p count headers are done or @p limit ms pass; how long it took. */
static DWORD q104w_wait_done(DWORD count, DWORD limit, HANDLE event, DWORD *signals)
{
    DWORD start = timeGetTime();

    while (!q104w_all_done(count) && timeGetTime() - start < limit) {
        q104w_pump(10);
        while (event != NULL && WaitForSingleObject(event, 0) == WAIT_OBJECT_0) {
            (*signals)++;
        }
    }
    return timeGetTime() - start;
}

static void q104w_header(int index, BYTE *data, DWORD length)
{
    probe_zero(&q104w_headers[index], sizeof(WAVEHDR));
    q104w_headers[index].lpData = data;
    q104w_headers[index].dwBufferLength = length;
}

static void q104w_flags_line(const char *tag, int index, MMRESULT result)
{
    probe_start(tag);
    probe_s32("h", index);
    probe_u32("r", result);
    probe_hex("f", q104w_headers[index].dwFlags);
    probe_end();
}

static MMRESULT q104w_open(HWAVEOUT *wave, DWORD callback, DWORD instance, DWORD kind)
{
    WAVEFORMATEX format;
    MMRESULT result;

    q104w_pcm(&format, Q104W_RATE, 8, 1);
    *wave = NULL;
    result = waveOutOpen(wave, 0, (LPCWAVEFORMAT) &format, callback, instance, kind);
    probe_start("open");
    probe_u32("r", result);
    probe_end();
    return result;
}

static void q104w_event_line(const char *stage, HANDLE event, DWORD *signals)
{
    if (event == NULL) {
        return;
    }
    while (WaitForSingleObject(event, 0) == WAIT_OBJECT_0) {
        (*signals)++;
    }
    probe_start("sig");
    probe_str("at", stage);
    probe_u32("n", *signals);
    probe_end();
}

/* ---- the callback kinds ------------------------------------------------------------------- */

static LRESULT CALLBACK q104w_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message >= MM_WOM_OPEN && message <= MM_WOM_DONE) {
        q104w_record('W', message, (DWORD) lparam, (DWORD) wparam);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void CALLBACK q104w_function(HWAVEOUT wave, UINT message, DWORD instance, DWORD first,
                                   DWORD second)
{
    (void) wave;
    (void) second;
    q104w_record('F', message, first, instance);
}

static void q104w_cycle(const char *name, DWORD callback, DWORD instance, DWORD kind,
                        HANDLE event)
{
    HWAVEOUT wave;
    MMRESULT result;
    DWORD signals = 0;
    DWORD took;
    int index;

    q104w_phase(name);
    q104w_log_reset();
    if (q104w_open(&wave, callback, instance, kind) != MMSYSERR_NOERROR) {
        return;
    }
    q104w_pump(150);
    q104w_event_line("open", event, &signals);
    for (index = 0; index < Q104W_HEADERS; index++) {
        q104w_header(index, q104w_tones[index], Q104W_SHORT);
        result = waveOutPrepareHeader(wave, &q104w_headers[index], sizeof(WAVEHDR));
        q104w_flags_line("pf", index, result);
    }
    for (index = 0; index < Q104W_HEADERS; index++) {
        result = waveOutWrite(wave, &q104w_headers[index], sizeof(WAVEHDR));
        q104w_flags_line("wf", index, result);
    }
    took = q104w_wait_done(Q104W_HEADERS, 3000, event, &signals);
    probe_start("done");
    probe_u32("all", (DWORD) q104w_all_done(Q104W_HEADERS));
    probe_end();
    q104w_time("wait", took);
    q104w_event_line("done", event, &signals);
    q104w_pump(100);
    for (index = 0; index < Q104W_HEADERS; index++) {
        result = waveOutUnprepareHeader(wave, &q104w_headers[index], sizeof(WAVEHDR));
        q104w_flags_line("uf", index, result);
    }
    probe_start("close");
    probe_u32("r", waveOutClose(wave));
    probe_end();
    q104w_pump(200);
    q104w_event_line("close", event, &signals);
    q104w_print_log();
}

static void q104w_callback_phases(void)
{
    HANDLE event;

    q104w_cycle("window", (DWORD) q104w_window, 0, CALLBACK_WINDOW, NULL);
    q104w_cycle("function", (DWORD) q104w_function, 0x1040F00DUL, CALLBACK_FUNCTION, NULL);
    q104w_cycle("thread", GetCurrentThreadId(), 0x1040BEEFUL, CALLBACK_THREAD, NULL);
    event = CreateEventA(NULL, FALSE, FALSE, NULL);
    q104w_cycle("event", (DWORD) event, 0, Q104W_CALLBACK_EVENT, event);
    CloseHandle(event);
}

/* ---- position, pause, reset, loops ----------------------------------------------------- */

static void q104w_position(const char *stage, HWAVEOUT wave, UINT kind)
{
    MMTIME time;
    MMRESULT result;

    probe_zero(&time, sizeof(time));
    time.wType = kind;
    result = waveOutGetPosition(wave, &time, sizeof(time));
    probe_start("pos");
    probe_str("at", stage);
    probe_u32("ask", kind);
    probe_u32("r", result);
    probe_u32("got", time.wType);
    if (time.wType == TIME_SMPTE) {
        probe_u32("hour", time.u.smpte.hour);
        probe_u32("min", time.u.smpte.min);
        probe_u32("sec", time.u.smpte.sec);
        probe_u32("frame", time.u.smpte.frame);
        probe_u32("fps", time.u.smpte.fps);
    } else if (time.wType == TIME_MIDI) {
        probe_u32("songpos", time.u.midi.songptrpos);
    }
    probe_end();
    if (time.wType != TIME_SMPTE && time.wType != TIME_MIDI) {
        q104w_time(stage, time.u.ms);
    }
}

static void q104w_positions(const char *stage, HWAVEOUT wave)
{
    q104w_position(stage, wave, TIME_BYTES);
    q104w_position(stage, wave, TIME_SAMPLES);
    q104w_position(stage, wave, TIME_MS);
    q104w_position(stage, wave, TIME_SMPTE);
    q104w_position(stage, wave, TIME_MIDI);
    q104w_position(stage, wave, TIME_TICKS);
}

static void q104w_position_phase(void)
{
    HWAVEOUT wave;
    MMTIME time;
    DWORD took;

    q104w_phase("pos");
    if (q104w_open(&wave, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        return;
    }
    q104w_positions("before", wave);
    q104w_header(0, q104w_second, Q104W_SECOND);
    waveOutPrepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR));
    waveOutWrite(wave, &q104w_headers[0], sizeof(WAVEHDR));
    Sleep(300);
    q104w_position("during", wave, TIME_BYTES);
    took = q104w_wait_done(1, 3000, NULL, NULL);
    q104w_time("wait", took);
    q104w_positions("after", wave);
    probe_zero(&time, sizeof(time));
    time.wType = TIME_BYTES;
    probe_start("possmall");
    probe_u32("r", waveOutGetPosition(wave, &time, 4));
    probe_end();
    waveOutReset(wave);
    q104w_position("reset", wave, TIME_BYTES);
    waveOutUnprepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR));
    probe_start("close");
    probe_u32("r", waveOutClose(wave));
    probe_end();
}

static void q104w_pause_phase(void)
{
    HWAVEOUT wave;
    DWORD took;

    q104w_phase("pause");
    if (q104w_open(&wave, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        return;
    }
    probe_start("pz");
    probe_str("k", "before_write");
    probe_u32("r", waveOutPause(wave));
    probe_end();
    q104w_header(0, q104w_second, Q104W_SECOND * 6 / 10);
    waveOutPrepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR));
    waveOutWrite(wave, &q104w_headers[0], sizeof(WAVEHDR));
    Sleep(300);
    q104w_flags_line("pzf", 0, 0);
    q104w_position("paused_written", wave, TIME_BYTES);
    probe_start("rs");
    probe_u32("r", waveOutRestart(wave));
    probe_end();
    took = q104w_wait_done(1, 3000, NULL, NULL);
    q104w_time("wait1", took);

    q104w_headers[0].dwFlags &= ~WHDR_DONE;
    waveOutWrite(wave, &q104w_headers[0], sizeof(WAVEHDR));
    Sleep(150);
    probe_start("pz");
    probe_str("k", "playing");
    probe_u32("r", waveOutPause(wave));
    probe_end();
    q104w_position("paused_1", wave, TIME_BYTES);
    Sleep(300);
    q104w_position("paused_2", wave, TIME_BYTES);
    probe_start("pz");
    probe_str("k", "again");
    probe_u32("r", waveOutPause(wave));
    probe_end();
    probe_start("rs");
    probe_u32("r", waveOutRestart(wave));
    probe_u32("again", waveOutRestart(wave));
    probe_end();
    took = q104w_wait_done(1, 3000, NULL, NULL);
    q104w_time("wait2", took);
    waveOutUnprepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR));
    probe_start("close");
    probe_u32("r", waveOutClose(wave));
    probe_end();
}

static void q104w_reset_phase(void)
{
    HWAVEOUT wave;
    int index;

    q104w_phase("reset");
    q104w_log_reset();
    if (q104w_open(&wave, (DWORD) q104w_window, 0, CALLBACK_WINDOW) != MMSYSERR_NOERROR) {
        return;
    }
    q104w_pump(100);
    for (index = 0; index < Q104W_HEADERS; index++) {
        q104w_header(index, q104w_tones[index], Q104W_MID);
        waveOutPrepareHeader(wave, &q104w_headers[index], sizeof(WAVEHDR));
        waveOutWrite(wave, &q104w_headers[index], sizeof(WAVEHDR));
    }
    q104w_pump(150);
    probe_start("rst");
    probe_u32("r", waveOutReset(wave));
    probe_end();
    for (index = 0; index < Q104W_HEADERS; index++) {
        q104w_flags_line("rf", index, 0);
    }
    q104w_position("after_reset", wave, TIME_BYTES);
    q104w_pump(300);
    for (index = 0; index < Q104W_HEADERS; index++) {
        waveOutUnprepareHeader(wave, &q104w_headers[index], sizeof(WAVEHDR));
    }
    probe_start("rst");
    probe_str("k", "idle");
    probe_u32("r", waveOutReset(wave));
    probe_end();
    probe_start("close");
    probe_u32("r", waveOutClose(wave));
    probe_end();
    q104w_pump(200);
    q104w_print_log();
}

static void q104w_loop_phase(void)
{
    HWAVEOUT wave;
    DWORD took;

    q104w_phase("loop");
    if (q104w_open(&wave, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        return;
    }
    q104w_header(0, q104w_tones[0], Q104W_SHORT);
    q104w_headers[0].dwFlags = WHDR_BEGINLOOP | WHDR_ENDLOOP;
    q104w_headers[0].dwLoops = 3;
    probe_start("lp");
    probe_str("k", "three");
    probe_u32("prep", waveOutPrepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR)));
    probe_hex("f", q104w_headers[0].dwFlags);
    probe_u32("w", waveOutWrite(wave, &q104w_headers[0], sizeof(WAVEHDR)));
    probe_end();
    took = q104w_wait_done(1, 3000, NULL, NULL);
    q104w_time("three", took);
    q104w_flags_line("lpf", 0, 0);
    waveOutUnprepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR));

    q104w_header(0, q104w_tones[1], Q104W_SHORT);
    q104w_headers[0].dwFlags = WHDR_BEGINLOOP | WHDR_ENDLOOP;
    q104w_headers[0].dwLoops = 10;
    waveOutPrepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR));
    waveOutWrite(wave, &q104w_headers[0], sizeof(WAVEHDR));
    Sleep(250);
    probe_start("lp");
    probe_str("k", "break");
    probe_u32("r", waveOutBreakLoop(wave));
    probe_end();
    took = q104w_wait_done(1, 3000, NULL, NULL);
    q104w_time("break", took);
    waveOutUnprepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR));

    q104w_header(0, q104w_tones[0], Q104W_SHORT);
    q104w_header(1, q104w_tones[1], Q104W_SHORT);
    q104w_header(2, q104w_tones[2], Q104W_SHORT);
    q104w_headers[0].dwFlags = WHDR_BEGINLOOP;
    q104w_headers[0].dwLoops = 2;
    q104w_headers[1].dwFlags = WHDR_ENDLOOP;
    waveOutPrepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR));
    waveOutPrepareHeader(wave, &q104w_headers[1], sizeof(WAVEHDR));
    waveOutPrepareHeader(wave, &q104w_headers[2], sizeof(WAVEHDR));
    waveOutWrite(wave, &q104w_headers[0], sizeof(WAVEHDR));
    waveOutWrite(wave, &q104w_headers[1], sizeof(WAVEHDR));
    waveOutWrite(wave, &q104w_headers[2], sizeof(WAVEHDR));
    took = q104w_wait_done(3, 3000, NULL, NULL);
    q104w_time("span", took);
    probe_start("lp");
    probe_str("k", "span");
    probe_u32("all", (DWORD) q104w_all_done(3));
    probe_end();
    waveOutUnprepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR));
    waveOutUnprepareHeader(wave, &q104w_headers[1], sizeof(WAVEHDR));
    waveOutUnprepareHeader(wave, &q104w_headers[2], sizeof(WAVEHDR));
    probe_start("close");
    probe_u32("r", waveOutClose(wave));
    probe_end();
}

/* ---- volume, errors, formats ------------------------------------------------------------- */

static void q104w_volume_phase(void)
{
    HWAVEOUT wave;
    DWORD device_volume = 0xEEEEEEEEUL;
    DWORD handle_volume = 0xEEEEEEEEUL;
    DWORD after = 0xEEEEEEEEUL;
    MMRESULT device_result;

    q104w_phase("volume");
    device_result = waveOutGetVolume(0, &device_volume);
    probe_start("vol");
    probe_str("k", "device");
    probe_u32("r", device_result);
    probe_hex("v", device_volume);
    probe_end();
    if (q104w_open(&wave, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        return;
    }
    probe_start("vol");
    probe_str("k", "handle");
    probe_u32("r", waveOutGetVolume((UINT) wave, &handle_volume));
    probe_hex("v", handle_volume);
    probe_end();
    probe_start("vol");
    probe_str("k", "set");
    probe_u32("r", waveOutSetVolume((UINT) wave, 0x40004000UL));
    probe_u32("rget", waveOutGetVolume((UINT) wave, &after));
    probe_hex("v", after);
    probe_end();
    probe_start("vol");
    probe_str("k", "restore");
    probe_u32("r", waveOutSetVolume((UINT) wave, handle_volume));
    probe_end();
    waveOutClose(wave);
}

static void q104w_error_phase(void)
{
    HWAVEOUT wave;
    WAVEFORMATEX format;
    MMRESULT result;
    UINT device = 0xEEEE;

    q104w_phase("errors");
    if (q104w_open(&wave, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        return;
    }
    q104w_header(0, q104w_tones[0], Q104W_SHORT);
    probe_start("er");
    probe_str("k", "unprepared");
    probe_u32("r", waveOutWrite(wave, &q104w_headers[0], sizeof(WAVEHDR)));
    probe_hex("f", q104w_headers[0].dwFlags);
    probe_end();

    probe_start("er");
    probe_str("k", "prepare_twice");
    probe_u32("r1", waveOutPrepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR)));
    probe_u32("r2", waveOutPrepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR)));
    probe_hex("f", q104w_headers[0].dwFlags);
    probe_end();

    q104w_header(1, q104w_second, Q104W_SECOND);
    waveOutPrepareHeader(wave, &q104w_headers[1], sizeof(WAVEHDR));
    waveOutWrite(wave, &q104w_headers[1], sizeof(WAVEHDR));
    Sleep(100);
    probe_start("er");
    probe_str("k", "playing");
    probe_u32("unprep", waveOutUnprepareHeader(wave, &q104w_headers[1], sizeof(WAVEHDR)));
    probe_u32("close", waveOutClose(wave));
    probe_u32("write_again", waveOutWrite(wave, &q104w_headers[1], sizeof(WAVEHDR)));
    probe_hex("f", q104w_headers[1].dwFlags);
    probe_end();
    waveOutReset(wave);
    waveOutUnprepareHeader(wave, &q104w_headers[1], sizeof(WAVEHDR));

    q104w_header(2, q104w_tones[2], 0);
    probe_start("er");
    probe_str("k", "empty");
    probe_u32("prep", waveOutPrepareHeader(wave, &q104w_headers[2], sizeof(WAVEHDR)));
    probe_u32("write", waveOutWrite(wave, &q104w_headers[2], sizeof(WAVEHDR)));
    probe_end();
    q104w_wait_done(1, 500, NULL, NULL);
    q104w_flags_line("emptyf", 2, 0);
    waveOutReset(wave);
    waveOutUnprepareHeader(wave, &q104w_headers[2], sizeof(WAVEHDR));

    q104w_header(2, q104w_tones[2], Q104W_SHORT);
    probe_start("er");
    probe_str("k", "size");
    probe_u32("prep_small", waveOutPrepareHeader(wave, &q104w_headers[2], sizeof(WAVEHDR) - 4));
    probe_u32("prep_big", waveOutPrepareHeader(wave, &q104w_headers[2], sizeof(WAVEHDR) + 4));
    probe_hex("f", q104w_headers[2].dwFlags);
    probe_end();
    waveOutUnprepareHeader(wave, &q104w_headers[2], sizeof(WAVEHDR));

    probe_start("er");
    probe_str("k", "id");
    probe_u32("r", waveOutGetID(wave, &device));
    probe_hex("dev", device);
    probe_u32("msg", waveOutMessage(wave, 0x4000, 0, 0));
    probe_end();

    waveOutUnprepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR));
    probe_start("er");
    probe_str("k", "closed");
    probe_u32("close", waveOutClose(wave));
    probe_u32("write", waveOutWrite(wave, &q104w_headers[0], sizeof(WAVEHDR)));
    probe_u32("reset", waveOutReset(wave));
    probe_u32("close_again", waveOutClose(wave));
    probe_end();

    q104w_pcm(&format, 96000, 8, 1);
    wave = NULL;
    result = waveOutOpen(&wave, 0, (LPCWAVEFORMAT) &format, 0, 0, CALLBACK_NULL);
    probe_start("er");
    probe_str("k", "rate96k");
    probe_u32("r", result);
    probe_end();
    if (result == MMSYSERR_NOERROR) {
        waveOutClose(wave);
    }
}

static void q104w_format_play(const char *name, DWORD rate, WORD bits, WORD channels, DWORD hertz)
{
    WAVEFORMATEX format;
    HWAVEOUT wave = NULL;
    MMRESULT result;
    DWORD frames = rate / 5;
    DWORD took;

    q104w_pcm(&format, rate, bits, channels);
    result = waveOutOpen(&wave, 0, (LPCWAVEFORMAT) &format, 0, 0, CALLBACK_NULL);
    probe_start("fm");
    probe_str("k", name);
    probe_u32("r", result);
    probe_end();
    if (result != MMSYSERR_NOERROR) {
        return;
    }
    q104w_triangle(q104w_format, frames, rate, hertz, bits, channels);
    q104w_header(0, q104w_format, frames * format.nBlockAlign);
    waveOutPrepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR));
    waveOutWrite(wave, &q104w_headers[0], sizeof(WAVEHDR));
    took = q104w_wait_done(1, 2000, NULL, NULL);
    q104w_time(name, took);
    waveOutUnprepareHeader(wave, &q104w_headers[0], sizeof(WAVEHDR));
    waveOutClose(wave);
    Sleep(300);
}

static void q104w_format_phase(void)
{
    q104w_phase("formats");
    q104w_format_play("m8_11k", 11025, 8, 1, 523);
    q104w_format_play("s8_22k", 22050, 8, 2, 659);
    q104w_format_play("m16_22k", 22050, 16, 1, 784);
    q104w_format_play("s16_44k", 44100, 16, 2, 1047);
}

/* ---- the program ---------------------------------------------------------------------------- */

static void q104w_build(void)
{
    q104w_triangle(q104w_tones[0], Q104W_MID, Q104W_RATE, 440, 8, 1);
    q104w_triangle(q104w_tones[1], Q104W_MID, Q104W_RATE, 554, 8, 1);
    q104w_triangle(q104w_tones[2], Q104W_MID, Q104W_RATE, 659, 8, 1);
    q104w_triangle(q104w_second, Q104W_SECOND, Q104W_RATE, 330, 8, 1);
}

static void q104w_make_window(void)
{
    WNDCLASSA window_class;

    probe_zero(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = q104w_procedure;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.lpszClassName = "Q104WAVE";
    RegisterClassA(&window_class);
    q104w_window = CreateWindowA("Q104WAVE", "Q104WAVE", WS_OVERLAPPED, 0, 0, 100, 60, NULL, NULL,
                                 GetModuleHandleA(NULL), NULL);
    probe_name_window(q104w_window, "main");
}

void w95t_entry(void)
{
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q104w_start = timeGetTime();
    q104w_main_thread = GetCurrentThreadId();
    q104w_build();
    probe_begin(Q104W_ID);
    probe_env("start");
    q104w_make_window();
    probe_start("devs");
    probe_u32("wo", waveOutGetNumDevs());
    probe_set("win", q104w_window);
    probe_end();
    q104w_callback_phases();
    q104w_position_phase();
    q104w_pause_phase();
    q104w_reset_phase();
    q104w_loop_phase();
    q104w_volume_phase();
    q104w_error_phase();
    q104w_format_phase();
    DestroyWindow(q104w_window);
    probe_env("end");
    probe_finish();
}
