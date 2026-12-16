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
 * WINMM's answers that make no sound, as Windows 95 gives them with no sound
 * card and with one. A console program; one entry, Q104DEV:
 *
 *   - ver: mmsystemGetVersion;
 *   - devs: every class's GetNumDevs (wave out and in, MIDI out and in, aux,
 *     mixer, joystick);
 *   - wcaps: waveOutGetDevCapsA for devices 0, 1 and WAVE_MAPPER, with the
 *     whole structure, 8 bytes and none, over a filled structure, and which
 *     bytes it wrote; the other classes' caps for their device 0;
 *   - query: WAVE_FORMAT_QUERY for PCM at eight rates, 8 and 16 bits, one and
 *     two channels, on device 0 and WAVE_MAPPER, and PCM formats that are
 *     wrong in one field each;
 *   - open: waveOutOpen's refusals (a device past the last, no handle, the
 *     callback kinds with nothing behind them) and one open and close on
 *     device 0 with nothing written; waveOutClose and waveOutGetID on
 *     handles that are not;
 *   - text: waveOutGetErrorTextA for every code from 0 to 21 and 32 to 35,
 *     and an unknown one, into 128 bytes, then 8 bytes, none and no buffer;
 *     waveInGetErrorTextA and midiOutGetErrorTextA for their own codes;
 *   - tcaps: timeGetDevCaps; timeBeginPeriod and timeEndPeriod at the edges
 *     and unmatched;
 *   - steps: how timeGetTime and GetTickCount move, before and inside
 *     timeBeginPeriod(1): the sizes of their steps over 300 ms;
 *   - timer: timeSetEvent one-shot and periodic, its ids, what its callback
 *     is given and on which thread, timeKillEvent of live, dead and made-up
 *     ids, the refusals, TIME_CALLBACK_EVENT_SET;
 *   - scheme: HKEY_CURRENT_USER\AppEvents: the scheme's events and the file
 *     each names, the applications' events, the labels and the schemes;
 *   - ini: WIN.INI's [sounds], SYSTEM.INI's [drivers] and [mci];
 *   - procs: the processes Toolhelp lists (Mmtask among them or not).
 *
 * WINMM answers through its return values, which are printed as they are; the
 * periodic timer's count is printed in tens. Nothing is played: device 0 is opened once and closed with nothing
 * written. Toolhelp, which the 1994 headers lack, is taken with
 * GetProcAddress; every WINMM call is imported.
 */

#include "PROBEPX.H"

#include <mmsystem.h>

#define Q104D_ID "Q104DEV"
#define Q104D_FILL 0xA5
#define Q104D_TEXT 128
#define Q104D_SECTION 4096
#define Q104D_NAME 128
#define Q104D_STEP_MS 300UL
#define Q104D_STEP_BINS 12

/* CALLBACK_EVENT, which the 1994 headers lack. */
#define Q104D_CALLBACK_EVENT 0x00050000UL

/* Toolhelp's PROCESSENTRY32, which the 1994 headers lack: nine DWORDs, then the path. */
typedef struct Q104DProcessEntry
{
    DWORD size;
    DWORD usage;
    DWORD process;
    DWORD heap;
    DWORD module;
    DWORD threads;
    DWORD parent;
    LONG base;
    DWORD flags;
    char file[MAX_PATH];
} Q104DProcessEntry;

typedef HANDLE(WINAPI *Q104DSnapshot)(DWORD flags, DWORD process);
typedef BOOL(WINAPI *Q104DWalk)(HANDLE snapshot, Q104DProcessEntry *entry);

/* What the timer callbacks saw: written by the callback's thread, read after. */
typedef struct Q104DTimerSeen
{
    LONG count;
    UINT id;
    UINT message;
    DWORD user;
    DWORD first;
    DWORD second;
    DWORD thread;
    int priority;
    LONG other_threads;
} Q104DTimerSeen;

static Q104DTimerSeen q104d_seen;
static DWORD q104d_main_thread;

static void q104d_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q104d_fill(void *memory, DWORD size)
{
    BYTE *byte = (BYTE *) memory;
    DWORD index;

    for (index = 0; index < size; index++) {
        byte[index] = Q104D_FILL;
    }
}

/* How many bytes from the start differ from the fill: what a call wrote, at most. */
static DWORD q104d_written(const void *memory, DWORD size)
{
    const BYTE *byte = (const BYTE *) memory;
    DWORD last = 0;
    DWORD index;

    for (index = 0; index < size; index++) {
        if (byte[index] != Q104D_FILL) {
            last = index + 1;
        }
    }
    return last;
}

/* A printable copy of at most @p size characters of @p text, cut at the first ';' or control. */
static void q104d_copy(char *out, DWORD size, const char *text)
{
    DWORD index = 0;

    while (index + 1 < size && text[index] != '\0' && text[index] != ';' &&
           (BYTE) text[index] >= ' ') {
        out[index] = text[index];
        index++;
    }
    out[index] = '\0';
}

static void q104d_text(const char *key, const char *text, DWORD size)
{
    char printable[96];

    q104d_copy(printable, size < sizeof(printable) ? size : sizeof(printable), text);
    probe_str(key, printable);
}

static FARPROC q104d_proc(const char *dll, const char *name)
{
    HMODULE module = GetModuleHandleA(dll);

    if (module == NULL) {
        module = LoadLibraryA(dll);
    }
    if (module == NULL) {
        return NULL;
    }
    return GetProcAddress(module, name);
}

static void q104d_pcm(WAVEFORMATEX *format, DWORD rate, WORD bits, WORD channels)
{
    probe_zero(format, sizeof(*format));
    format->wFormatTag = WAVE_FORMAT_PCM;
    format->nChannels = channels;
    format->nSamplesPerSec = rate;
    format->wBitsPerSample = bits;
    format->nBlockAlign = (WORD) (channels * bits / 8);
    format->nAvgBytesPerSec = rate * format->nBlockAlign;
    format->cbSize = 0;
}

/* ---- the devices -------------------------------------------------------------------- */

static void q104d_version_phase(void)
{
    q104d_phase("ver");
    probe_start("mmv");
    probe_hex("v", mmsystemGetVersion());
    probe_end();
}

static void q104d_devices_phase(void)
{
    q104d_phase("devs");
    probe_start("n");
    probe_u32("wo", waveOutGetNumDevs());
    probe_u32("wi", waveInGetNumDevs());
    probe_u32("mo", midiOutGetNumDevs());
    probe_u32("mi", midiInGetNumDevs());
    probe_u32("aux", auxGetNumDevs());
    probe_u32("mix", mixerGetNumDevs());
    probe_u32("joy", joyGetNumDevs());
    probe_end();
}

static void q104d_wave_caps(const char *label, UINT device, UINT size)
{
    WAVEOUTCAPSA caps;
    MMRESULT result;

    q104d_fill(&caps, sizeof(caps));
    result = waveOutGetDevCapsA(device, size == 0 ? NULL : &caps, size);
    probe_start("wc");
    probe_str("d", label);
    probe_u32("sz", size);
    probe_u32("r", result);
    probe_u32("wr", q104d_written(&caps, sizeof(caps)));
    if (result == MMSYSERR_NOERROR && size == sizeof(caps)) {
        probe_u32("mid", caps.wMid);
        probe_u32("pid", caps.wPid);
        probe_hex("ver", caps.vDriverVersion);
        probe_hex("fmt", caps.dwFormats);
        probe_u32("ch", caps.wChannels);
        probe_hex("sup", caps.dwSupport);
        probe_end();
        probe_start("wcn");
        probe_str("d", label);
        q104d_text("name", caps.szPname, sizeof(caps.szPname));
    }
    probe_end();
}

static void q104d_other_caps(void)
{
    WAVEINCAPSA in_caps;
    MIDIOUTCAPSA midi_out;
    MIDIINCAPSA midi_in;
    AUXCAPSA aux;
    MIXERCAPSA mixer;
    MMRESULT result;

    probe_zero(&in_caps, sizeof(in_caps));
    result = waveInGetDevCapsA(0, &in_caps, sizeof(in_caps));
    probe_start("oc");
    probe_str("k", "wi");
    probe_u32("r", result);
    if (result == MMSYSERR_NOERROR) {
        probe_hex("fmt", in_caps.dwFormats);
        probe_u32("ch", in_caps.wChannels);
        q104d_text("name", in_caps.szPname, sizeof(in_caps.szPname));
    }
    probe_end();

    probe_zero(&midi_out, sizeof(midi_out));
    result = midiOutGetDevCapsA(0, &midi_out, sizeof(midi_out));
    probe_start("oc");
    probe_str("k", "mo");
    probe_u32("r", result);
    if (result == MMSYSERR_NOERROR) {
        probe_u32("tech", midi_out.wTechnology);
        probe_u32("voices", midi_out.wVoices);
        q104d_text("name", midi_out.szPname, sizeof(midi_out.szPname));
    }
    probe_end();

    probe_zero(&midi_out, sizeof(midi_out));
    result = midiOutGetDevCapsA((UINT) MIDI_MAPPER, &midi_out, sizeof(midi_out));
    probe_start("oc");
    probe_str("k", "mo_map");
    probe_u32("r", result);
    if (result == MMSYSERR_NOERROR) {
        q104d_text("name", midi_out.szPname, sizeof(midi_out.szPname));
    }
    probe_end();

    probe_zero(&midi_in, sizeof(midi_in));
    result = midiInGetDevCapsA(0, &midi_in, sizeof(midi_in));
    probe_start("oc");
    probe_str("k", "mi");
    probe_u32("r", result);
    if (result == MMSYSERR_NOERROR) {
        q104d_text("name", midi_in.szPname, sizeof(midi_in.szPname));
    }
    probe_end();

    probe_zero(&aux, sizeof(aux));
    result = auxGetDevCapsA(0, &aux, sizeof(aux));
    probe_start("oc");
    probe_str("k", "aux");
    probe_u32("r", result);
    if (result == MMSYSERR_NOERROR) {
        probe_u32("tech", aux.wTechnology);
        q104d_text("name", aux.szPname, sizeof(aux.szPname));
    }
    probe_end();

    probe_zero(&mixer, sizeof(mixer));
    result = mixerGetDevCapsA(0, &mixer, sizeof(mixer));
    probe_start("oc");
    probe_str("k", "mix");
    probe_u32("r", result);
    if (result == MMSYSERR_NOERROR) {
        probe_u32("dests", mixer.cDestinations);
        q104d_text("name", mixer.szPname, sizeof(mixer.szPname));
    }
    probe_end();
}

static void q104d_caps_phase(void)
{
    q104d_phase("wcaps");
    q104d_wave_caps("0", 0, sizeof(WAVEOUTCAPSA));
    q104d_wave_caps("0", 0, 8);
    q104d_wave_caps("0", 0, 0);
    q104d_wave_caps("1", 1, sizeof(WAVEOUTCAPSA));
    q104d_wave_caps("map", (UINT) WAVE_MAPPER, sizeof(WAVEOUTCAPSA));
    q104d_wave_caps("map", (UINT) WAVE_MAPPER, 8);
    q104d_other_caps();
}

/* ---- formats and opens --------------------------------------------------------------- */

static const DWORD q104d_rates[8] = {4000, 5000, 8000, 11025, 22050, 44100, 48000, 96000};
static const char *const q104d_rate_keys[8] = {"k4", "k5", "k8", "k11", "k22", "k44", "k48",
                                               "k96"};

static MMRESULT q104d_query(UINT device, const WAVEFORMATEX *format)
{
    return waveOutOpen(NULL, device, (LPCWAVEFORMAT) format, 0, 0, WAVE_FORMAT_QUERY);
}

static void q104d_query_grid(const char *label, UINT device)
{
    WAVEFORMATEX format;
    WORD bits;
    WORD channels;
    DWORD index;

    for (bits = 8; bits <= 16; bits = (WORD) (bits + 8)) {
        for (channels = 1; channels <= 2; channels++) {
            probe_start("q");
            probe_str("d", label);
            probe_u32("b", bits);
            probe_u32("c", channels);
            for (index = 0; index < 8; index++) {
                q104d_pcm(&format, q104d_rates[index], bits, channels);
                probe_u32(q104d_rate_keys[index], q104d_query(device, &format));
            }
            probe_end();
        }
    }
}

static void q104d_query_bad(const char *label, WAVEFORMATEX *format)
{
    probe_start("qb");
    probe_str("k", label);
    probe_u32("d0", q104d_query(0, format));
    probe_u32("map", q104d_query((UINT) WAVE_MAPPER, format));
    probe_end();
}

static void q104d_query_phase(void)
{
    WAVEFORMATEX format;

    q104d_phase("query");
    q104d_query_grid("0", 0);
    q104d_query_grid("map", (UINT) WAVE_MAPPER);

    q104d_pcm(&format, 22050, 8, 1);
    format.nBlockAlign = 2;
    q104d_query_bad("align", &format);
    q104d_pcm(&format, 22050, 8, 1);
    format.nAvgBytesPerSec = 11025;
    q104d_query_bad("avg", &format);
    q104d_pcm(&format, 22050, 12, 1);
    format.nBlockAlign = 2;
    format.nAvgBytesPerSec = 44100;
    q104d_query_bad("bits12", &format);
    q104d_pcm(&format, 22050, 8, 3);
    q104d_query_bad("ch3", &format);
    q104d_pcm(&format, 22050, 8, 0);
    format.nBlockAlign = 1;
    q104d_query_bad("ch0", &format);
    q104d_pcm(&format, 0, 8, 1);
    q104d_query_bad("rate0", &format);
    q104d_pcm(&format, 22050, 8, 1);
    format.cbSize = 40;
    q104d_query_bad("cb40", &format);
    q104d_pcm(&format, 22050, 8, 1);
    format.wFormatTag = 0x7777;
    q104d_query_bad("tag", &format);
}

static void q104d_open_line(const char *label, MMRESULT result, HWAVEOUT wave)
{
    probe_start("op");
    probe_str("k", label);
    probe_u32("r", result);
    probe_set("h", (const void *) wave);
    probe_end();
}

static void q104d_open_phase(void)
{
    WAVEFORMATEX format;
    HWAVEOUT wave;
    MMRESULT result;
    UINT device;
    HANDLE thread_event;

    q104d_phase("open");
    q104d_pcm(&format, 22050, 8, 1);

    wave = NULL;
    result = waveOutOpen(&wave, 99, (LPCWAVEFORMAT) &format, 0, 0, CALLBACK_NULL);
    q104d_open_line("dev99", result, wave);

    result = waveOutOpen(NULL, 0, (LPCWAVEFORMAT) &format, 0, 0, CALLBACK_NULL);
    q104d_open_line("nohandle", result, NULL);

    wave = NULL;
    result = waveOutOpen(&wave, 0, (LPCWAVEFORMAT) &format, 0, 0, CALLBACK_WINDOW);
    q104d_open_line("win_null", result, wave);
    if (result == MMSYSERR_NOERROR) {
        waveOutClose(wave);
    }

    wave = NULL;
    result = waveOutOpen(&wave, 0, (LPCWAVEFORMAT) &format, 0x1234, 0, CALLBACK_WINDOW);
    q104d_open_line("win_bad", result, wave);
    if (result == MMSYSERR_NOERROR) {
        waveOutClose(wave);
    }

    wave = NULL;
    result = waveOutOpen(&wave, 0, (LPCWAVEFORMAT) &format, 0, 0, CALLBACK_FUNCTION);
    q104d_open_line("fn_null", result, wave);
    if (result == MMSYSERR_NOERROR) {
        waveOutClose(wave);
    }

    thread_event = CreateEventA(NULL, FALSE, FALSE, NULL);
    wave = NULL;
    result = waveOutOpen(&wave, 0, (LPCWAVEFORMAT) &format, (DWORD) GetCurrentProcess(), 0,
                         Q104D_CALLBACK_EVENT);
    q104d_open_line("ev_process", result, wave);
    if (result == MMSYSERR_NOERROR) {
        waveOutClose(wave);
    }
    wave = NULL;
    result = waveOutOpen(&wave, 0, (LPCWAVEFORMAT) &format, (DWORD) thread_event, 0,
                         Q104D_CALLBACK_EVENT);
    q104d_open_line("ev_event", result, wave);
    if (result == MMSYSERR_NOERROR) {
        probe_start("evs");
        probe_u32("signalled", WaitForSingleObject(thread_event, 0) == WAIT_OBJECT_0);
        probe_end();
        waveOutClose(wave);
    }
    CloseHandle(thread_event);

    wave = NULL;
    result = waveOutOpen(&wave, 0, (LPCWAVEFORMAT) &format, 0, 0, 0x00070000UL);
    q104d_open_line("kind7", result, wave);
    if (result == MMSYSERR_NOERROR) {
        waveOutClose(wave);
    }

    wave = NULL;
    result = waveOutOpen(&wave, 0, (LPCWAVEFORMAT) &format, 0, 0, CALLBACK_NULL);
    q104d_open_line("plain", result, wave);
    if (result == MMSYSERR_NOERROR) {
        device = 0xEEEE;
        probe_start("id");
        probe_u32("r", waveOutGetID(wave, &device));
        probe_hex("dev", device);
        probe_end();
        probe_start("cl");
        probe_str("k", "plain");
        probe_u32("r", waveOutClose(wave));
        probe_end();
        probe_start("cl");
        probe_str("k", "again");
        probe_u32("r", waveOutClose(wave));
        probe_end();
    }

    wave = NULL;
    result = waveOutOpen(&wave, (UINT) WAVE_MAPPER, (LPCWAVEFORMAT) &format, 0, 0, CALLBACK_NULL);
    q104d_open_line("mapper", result, wave);
    if (result == MMSYSERR_NOERROR) {
        device = 0xEEEE;
        probe_start("id");
        probe_u32("r", waveOutGetID(wave, &device));
        probe_hex("dev", device);
        probe_end();
        waveOutClose(wave);
    }

    probe_start("cl");
    probe_str("k", "null");
    probe_u32("r", waveOutClose(NULL));
    probe_end();
    probe_start("cl");
    probe_str("k", "made_up");
    probe_u32("r", waveOutClose((HWAVEOUT) 0x1234));
    probe_end();
    device = 0xEEEE;
    probe_start("id");
    probe_u32("r", waveOutGetID((HWAVEOUT) 0x1234, &device));
    probe_hex("dev", device);
    probe_end();
}

/* ---- error texts --------------------------------------------------------------------- */

static void q104d_text_line(const char *kind, MMRESULT code, UINT size, int buffer)
{
    char text[Q104D_TEXT];
    MMRESULT result;

    q104d_fill(text, sizeof(text));
    text[sizeof(text) - 1] = '\0';
    if (kind[0] == 'w' && kind[1] == 'o') {
        result = waveOutGetErrorTextA(code, buffer ? text : NULL, size);
    } else if (kind[0] == 'w') {
        result = waveInGetErrorTextA(code, buffer ? text : NULL, size);
    } else {
        result = midiOutGetErrorTextA(code, buffer ? text : NULL, size);
    }
    probe_start("et");
    probe_str("k", kind);
    probe_u32("c", code);
    probe_u32("sz", size);
    probe_u32("r", result);
    probe_u32("wr", q104d_written(text, sizeof(text) - 1));
    if (buffer && size != 0 && q104d_written(text, sizeof(text) - 1) != 0) {
        q104d_text("t", text, sizeof(text));
    }
    probe_end();
}

static void q104d_text_phase(void)
{
    MMRESULT code;

    q104d_phase("text");
    for (code = 0; code <= 21; code++) {
        q104d_text_line("wo", code, Q104D_TEXT, 1);
    }
    for (code = 32; code <= 35; code++) {
        q104d_text_line("wo", code, Q104D_TEXT, 1);
    }
    q104d_text_line("wo", 100, Q104D_TEXT, 1);
    q104d_text_line("wo", MMSYSERR_ALLOCATED, 8, 1);
    q104d_text_line("wo", MMSYSERR_ALLOCATED, 1, 1);
    q104d_text_line("wo", MMSYSERR_ALLOCATED, 0, 1);
    q104d_text_line("wo", MMSYSERR_ALLOCATED, Q104D_TEXT, 0);
    q104d_text_line("wi", 32, Q104D_TEXT, 1);
    q104d_text_line("wi", MMSYSERR_ALLOCATED, Q104D_TEXT, 1);
    q104d_text_line("mo", 64, Q104D_TEXT, 1);
    q104d_text_line("mo", 67, Q104D_TEXT, 1);
}

/* ---- the time calls ------------------------------------------------------------------ */

static void q104d_time_caps_phase(void)
{
    TIMECAPS caps;
    MMRESULT result;
    UINT period;

    q104d_phase("tcaps");
    q104d_fill(&caps, sizeof(caps));
    result = timeGetDevCaps(&caps, sizeof(caps));
    probe_start("tc");
    probe_u32("r", result);
    probe_u32("min", caps.wPeriodMin);
    probe_u32("max", caps.wPeriodMax);
    probe_end();
    probe_start("tc0");
    probe_u32("r", timeGetDevCaps(&caps, 0));
    probe_u32("rnull", timeGetDevCaps(NULL, sizeof(caps)));
    probe_end();

    period = caps.wPeriodMax;
    probe_start("tbp");
    probe_u32("p0", timeBeginPeriod(0));
    probe_u32("p1", timeBeginPeriod(1));
    probe_u32("p5", timeBeginPeriod(5));
    probe_u32("pmax", timeBeginPeriod(period));
    probe_u32("pover", timeBeginPeriod(period + 1));
    probe_end();
    probe_start("tep");
    probe_u32("p1", timeEndPeriod(1));
    probe_u32("p5", timeEndPeriod(5));
    probe_u32("pmax", timeEndPeriod(period));
    probe_u32("p7", timeEndPeriod(7));
    probe_u32("p1again", timeEndPeriod(1));
    probe_u32("p0", timeEndPeriod(0));
    probe_end();
}

/* The sizes of a clock's steps over 300 ms: how many of each size from 1 to 11, and the rest. */
static void q104d_steps(const char *label, int tick_count)
{
    DWORD bins[Q104D_STEP_BINS];
    DWORD start = timeGetTime();
    DWORD previous = tick_count ? GetTickCount() : timeGetTime();
    DWORD now;
    DWORD changes = 0;
    DWORD largest = 0;
    DWORD index;

    for (index = 0; index < Q104D_STEP_BINS; index++) {
        bins[index] = 0;
    }
    while (timeGetTime() - start < Q104D_STEP_MS) {
        now = tick_count ? GetTickCount() : timeGetTime();
        if (now != previous) {
            DWORD step = now - previous;

            bins[step < Q104D_STEP_BINS ? step : 0]++;
            if (step > largest) {
                largest = step;
            }
            changes++;
            previous = now;
        }
    }
    probe_start("st");
    probe_str("k", label);
    probe_u32("n", changes);
    probe_u32("big", largest);
    probe_u32("s1", bins[1]);
    probe_u32("s2", bins[2]);
    probe_u32("s3", bins[3]);
    probe_u32("s4", bins[4]);
    probe_u32("s5", bins[5]);
    probe_u32("s10", bins[10]);
    probe_u32("s11", bins[11]);
    probe_u32("more", bins[0]);
    probe_end();
}

static void q104d_steps_phase(void)
{
    q104d_phase("steps");
    q104d_steps("tgt", 0);
    q104d_steps("tick", 1);
    timeBeginPeriod(1);
    q104d_steps("tgt_p1", 0);
    q104d_steps("tick_p1", 1);
    timeEndPeriod(1);
}

static void CALLBACK q104d_timer(UINT id, UINT message, DWORD user, DWORD first, DWORD second)
{
    if (InterlockedIncrement(&q104d_seen.count) == 1) {
        q104d_seen.id = id;
        q104d_seen.message = message;
        q104d_seen.user = user;
        q104d_seen.first = first;
        q104d_seen.second = second;
        q104d_seen.thread = GetCurrentThreadId();
        q104d_seen.priority = GetThreadPriority(GetCurrentThread());
    } else if (GetCurrentThreadId() != q104d_seen.thread) {
        InterlockedIncrement(&q104d_seen.other_threads);
    }
}

static void q104d_seen_reset(void)
{
    probe_zero(&q104d_seen, sizeof(q104d_seen));
}

static void q104d_seen_line(const char *label, UINT id)
{
    probe_start("cb");
    probe_str("k", label);
    probe_u32("n", (DWORD) q104d_seen.count);
    if (q104d_seen.count != 0) {
        probe_u32("id_same", q104d_seen.id == id);
        probe_hex("msg", q104d_seen.message);
        probe_hex("user", q104d_seen.user);
        probe_hex("dw1", q104d_seen.first);
        probe_hex("dw2", q104d_seen.second);
        probe_str("thr", q104d_seen.thread == q104d_main_thread ? "same" : "other");
        probe_s32("prio", q104d_seen.priority);
        probe_u32("others", (DWORD) q104d_seen.other_threads);
    }
    probe_end();
}

static void q104d_event_line(const char *label, UINT id)
{
    probe_start("ev");
    probe_str("k", label);
    probe_hex("id", id);
    probe_end();
}

static void q104d_timer_phase(void)
{
    UINT id;
    UINT second_id;
    HANDLE event;
    DWORD start;
    DWORD signals;

    q104d_phase("timer");

    q104d_seen_reset();
    id = timeSetEvent(50, 10, q104d_timer, 0x1040ABCDUL, TIME_ONESHOT);
    q104d_event_line("oneshot", id);
    Sleep(400);
    q104d_seen_line("oneshot", id);
    probe_start("kill");
    probe_str("k", "oneshot_done");
    probe_u32("r", timeKillEvent(id));
    probe_end();

    q104d_seen_reset();
    id = timeSetEvent(10, 1, q104d_timer, 0x2040ABCDUL, TIME_PERIODIC);
    second_id = timeSetEvent(20, 0, q104d_timer, 0x3040ABCDUL, TIME_PERIODIC);
    q104d_event_line("periodic", id);
    q104d_event_line("periodic2", second_id);
    Sleep(500);
    probe_start("kill");
    probe_str("k", "periodic");
    probe_u32("r", timeKillEvent(id));
    probe_u32("r2", timeKillEvent(second_id));
    probe_u32("again", timeKillEvent(id));
    probe_end();
    q104d_seen_line("periodic_both", id);
    probe_start("pc");
    probe_u32("tenths", ((DWORD) q104d_seen.count + 5) / 10);
    probe_end();

    probe_start("kill");
    probe_str("k", "made_up");
    probe_u32("r0", timeKillEvent(0));
    probe_u32("r", timeKillEvent(0x7777));
    probe_end();

    probe_start("bad");
    probe_hex("delay0", id = timeSetEvent(0, 0, q104d_timer, 0, TIME_ONESHOT));
    if (id != 0) {
        timeKillEvent(id);
    }
    probe_hex("delay_big", id = timeSetEvent(1000001, 0, q104d_timer, 0, TIME_ONESHOT));
    if (id != 0) {
        timeKillEvent(id);
    }
    probe_hex("res_big", id = timeSetEvent(100, 1000001, q104d_timer, 0, TIME_ONESHOT));
    if (id != 0) {
        timeKillEvent(id);
    }
    probe_hex("flags", id = timeSetEvent(100, 0, q104d_timer, 0, 0x80));
    if (id != 0) {
        timeKillEvent(id);
    }
    probe_end();

    event = CreateEventA(NULL, FALSE, FALSE, NULL);
    q104d_seen_reset();
    id = timeSetEvent(30, 1, (LPTIMECALLBACK) event, 0, TIME_PERIODIC | TIME_CALLBACK_EVENT_SET);
    q104d_event_line("event_set", id);
    signals = 0;
    start = GetTickCount();
    while (id != 0 && GetTickCount() - start < 400) {
        if (WaitForSingleObject(event, 100) == WAIT_OBJECT_0) {
            signals++;
        }
    }
    if (id != 0) {
        timeKillEvent(id);
    }
    probe_start("evset");
    probe_u32("signals_any", signals != 0);
    probe_u32("cb", (DWORD) q104d_seen.count);
    probe_end();
    CloseHandle(event);
}

/* ---- the scheme and the profiles ------------------------------------------------------ */

static void q104d_current(HKEY events, const char *event, const char *which, char *out, LONG *size)
{
    char path[Q104D_NAME * 2];
    DWORD length = 0;
    DWORD index;

    for (index = 0; event[index] != '\0' && length + 1 < sizeof(path); index++) {
        path[length++] = event[index];
    }
    if (length + 1 < sizeof(path)) {
        path[length++] = '\\';
    }
    for (index = 0; which[index] != '\0' && length + 1 < sizeof(path); index++) {
        path[length++] = which[index];
    }
    path[length] = '\0';
    out[0] = '\0';
    if (RegQueryValueA(events, path, out, size) != ERROR_SUCCESS) {
        out[0] = '?';
        out[1] = '\0';
    }
}

static void q104d_events(const char *app_label, HKEY events)
{
    char event[Q104D_NAME];
    char current[MAX_PATH];
    char standard[MAX_PATH];
    LONG size;
    DWORD index;

    for (index = 0; RegEnumKeyA(events, index, event, sizeof(event)) == ERROR_SUCCESS; index++) {
        size = sizeof(current);
        q104d_current(events, event, ".Current", current, &size);
        size = sizeof(standard);
        q104d_current(events, event, ".Default", standard, &size);
        probe_start("ev");
        probe_str("a", app_label);
        q104d_text("n", event, sizeof(event));
        q104d_text("cur", current, sizeof(current));
        probe_end();
        if (standard[0] != '?' || current[0] == '?') {
            probe_start("evd");
            probe_str("a", app_label);
            q104d_text("n", event, sizeof(event));
            q104d_text("def", standard, sizeof(standard));
            probe_end();
        }
    }
}

static void q104d_scheme_phase(void)
{
    HKEY apps;
    HKEY app;
    HKEY key;
    char name[Q104D_NAME];
    char value[MAX_PATH];
    LONG size;
    DWORD index;

    q104d_phase("scheme");
    size = sizeof(value);
    value[0] = '\0';
    probe_start("cur");
    probe_u32("r", (DWORD) RegQueryValueA(HKEY_CURRENT_USER, "AppEvents\\Schemes", value, &size));
    q104d_text("v", value, sizeof(value));
    probe_end();

    if (RegOpenKeyA(HKEY_CURRENT_USER, "AppEvents\\Schemes\\Apps", &apps) == ERROR_SUCCESS) {
        for (index = 0; RegEnumKeyA(apps, index, name, sizeof(name)) == ERROR_SUCCESS; index++) {
            size = sizeof(value);
            value[0] = '\0';
            RegQueryValueA(apps, name, value, &size);
            probe_start("app");
            q104d_text("n", name, sizeof(name));
            q104d_text("v", value, sizeof(value));
            probe_end();
            if (RegOpenKeyA(apps, name, &app) == ERROR_SUCCESS) {
                q104d_events(name, app);
                RegCloseKey(app);
            }
        }
        RegCloseKey(apps);
    } else {
        probe_start("noapps");
        probe_end();
    }

    if (RegOpenKeyA(HKEY_CURRENT_USER, "AppEvents\\EventLabels", &key) == ERROR_SUCCESS) {
        for (index = 0; RegEnumKeyA(key, index, name, sizeof(name)) == ERROR_SUCCESS; index++) {
            size = sizeof(value);
            value[0] = '\0';
            RegQueryValueA(key, name, value, &size);
            probe_start("lab");
            q104d_text("n", name, sizeof(name));
            q104d_text("v", value, sizeof(value));
            probe_end();
        }
        RegCloseKey(key);
    }

    if (RegOpenKeyA(HKEY_CURRENT_USER, "AppEvents\\Schemes\\Names", &key) == ERROR_SUCCESS) {
        for (index = 0; RegEnumKeyA(key, index, name, sizeof(name)) == ERROR_SUCCESS; index++) {
            size = sizeof(value);
            value[0] = '\0';
            RegQueryValueA(key, name, value, &size);
            probe_start("sch");
            q104d_text("n", name, sizeof(name));
            q104d_text("v", value, sizeof(value));
            probe_end();
        }
        RegCloseKey(key);
    }
}

static void q104d_section(const char *label, const char *section, const char *file)
{
    static char buffer[Q104D_SECTION];
    DWORD length;
    DWORD at = 0;

    buffer[0] = '\0';
    if (file == NULL) {
        length = GetProfileSectionA(section, buffer, sizeof(buffer));
    } else {
        length = GetPrivateProfileSectionA(section, buffer, sizeof(buffer), file);
    }
    probe_start("sec");
    probe_str("k", label);
    probe_u32("len", length);
    probe_end();
    while (at < length && buffer[at] != '\0') {
        DWORD entry = at;

        while (at < length && buffer[at] != '\0') {
            at++;
        }
        probe_start("ln");
        probe_str("k", label);
        q104d_text("l", buffer + entry, at - entry + 1);
        probe_end();
        at++;
    }
}

static void q104d_ini_phase(void)
{
    q104d_phase("ini");
    q104d_section("sounds", "sounds", NULL);
    q104d_section("drivers", "drivers", "SYSTEM.INI");
    q104d_section("mci", "mci", "SYSTEM.INI");
}

/* ---- processes ------------------------------------------------------------------------- */

static const char *q104d_base_name(const char *path)
{
    const char *base = path;

    while (*path != '\0') {
        if (*path == '\\' || *path == ':') {
            base = path + 1;
        }
        path++;
    }
    return base;
}

static void q104d_process_phase(void)
{
    Q104DSnapshot snapshot = (Q104DSnapshot) q104d_proc("KERNEL32.DLL", "CreateToolhelp32Snapshot");
    Q104DWalk first = (Q104DWalk) q104d_proc("KERNEL32.DLL", "Process32First");
    Q104DWalk next = (Q104DWalk) q104d_proc("KERNEL32.DLL", "Process32Next");
    Q104DProcessEntry entry;
    HANDLE handle;
    BOOL more;

    q104d_phase("procs");
    if (snapshot == NULL || first == NULL || next == NULL) {
        probe_start("nothelp");
        probe_end();
        return;
    }
    handle = snapshot(2, 0);
    if (handle == INVALID_HANDLE_VALUE) {
        probe_start("nosnap");
        probe_end();
        return;
    }
    probe_zero(&entry, sizeof(entry));
    entry.size = sizeof(entry);
    for (more = first(handle, &entry); more; more = next(handle, &entry)) {
        probe_start("pr");
        q104d_text("n", q104d_base_name(entry.file), MAX_PATH);
        probe_u32("thr", entry.threads);
        probe_end();
        entry.size = sizeof(entry);
    }
    CloseHandle(handle);
}

void w95t_entry(void)
{
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q104d_main_thread = GetCurrentThreadId();
    probe_begin(Q104D_ID);
    probe_env("start");
    q104d_version_phase();
    q104d_devices_phase();
    q104d_caps_phase();
    q104d_query_phase();
    q104d_open_phase();
    q104d_text_phase();
    q104d_time_caps_phase();
    q104d_steps_phase();
    q104d_timer_phase();
    q104d_scheme_phase();
    q104d_ini_phase();
    q104d_process_phase();
    probe_env("end");
    probe_finish();
}
