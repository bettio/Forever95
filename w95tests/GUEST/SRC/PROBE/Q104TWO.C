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
 * Two programs and one sound card, as Windows 95 shares it (with no card,
 * every open is refused and the cases only print so). A console program; one
 * entry, Q104TWO, whose children are copies of itself started with
 * "/q104k <n>". Each case starts after 0.7 s of silence with a "c" line, so
 * the recording made beside the run can be read against it:
 *
 *   - held: a child holds device 0 with a 2 s tone while this program opens
 *     device 0 and WAVE_MAPPER, plays with PlaySoundA and sndPlaySoundA,
 *     and calls MessageBeep; then opens device 0 again after the child ends;
 *   - twice: device 0 opened twice by this program, then WAVE_MAPPER;
 *   - cut: a child plays TADA with SND_ASYNC while this program plays CHORD
 *     with SND_SYNC: whether one cuts the other;
 *   - after_play: this program plays TADA with SND_ASYNC while a child opens
 *     device 0;
 *   - under_hold: this program holds device 0 with a tone while a child
 *     plays with PlaySoundA.
 *
 * A child answers through its exit code, 0x10400000 with the answer in the
 * low bits; any other code is printed as it is. Children write no lines.
 * Every child ends by itself within 4 s. Times go on "tm" lines of their own.
 */

#include "PROBEPX.H"

#include <mmsystem.h>

#define Q104T_ID "Q104TWO"
#define Q104T_KID "/q104k"
#define Q104T_KID_HOLD 1
#define Q104T_KID_PLAY 2
#define Q104T_KID_OPEN 3
#define Q104T_KID_SYNC 4
#define Q104T_CODE 0x10400000UL
#define Q104T_GAP_MS 700
#define Q104T_RATE 22050UL
#define Q104T_TONE (Q104T_RATE * 2)

#define Q104T_MEDIA "C:\\WINDOWS\\MEDIA\\"
#define Q104T_CHORD Q104T_MEDIA "CHORD.WAV"
#define Q104T_DING Q104T_MEDIA "DING.WAV"
#define Q104T_TADA Q104T_MEDIA "TADA.WAV"

static BYTE q104t_tone[Q104T_TONE];
static DWORD q104t_start;

static DWORD q104t_now(void)
{
    return timeGetTime() - q104t_start;
}

static void q104t_case(const char *name)
{
    Sleep(Q104T_GAP_MS);
    probe_start("c");
    probe_str("n", name);
    probe_end();
    probe_start("tm");
    probe_str("n", name);
    probe_u32("at", q104t_now());
    probe_end();
}

static void q104t_answer(const char *name, long result)
{
    probe_start("r");
    probe_str("n", name);
    probe_s32("r", result);
    probe_end();
}

static void q104t_took(const char *name, DWORD ms)
{
    probe_start("tm");
    probe_str("n", name);
    probe_u32("took", ms);
    probe_end();
}

static void q104t_triangle(BYTE *out, DWORD frames, DWORD hertz)
{
    DWORD step = hertz * 65536UL / Q104T_RATE;
    DWORD phase = 0;
    DWORD frame;

    for (frame = 0; frame < frames; frame++) {
        DWORD position = (phase >> 8) & 0xFF;
        long triangle = (long) (position < 128 ? position * 2 : (255 - position) * 2) - 127;

        out[frame] = (BYTE) (128 + triangle / 2);
        phase = (phase + step) & 0xFFFF;
    }
}

static MMRESULT q104t_open(HWAVEOUT *wave, UINT device)
{
    WAVEFORMATEX format;

    probe_zero(&format, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 1;
    format.nSamplesPerSec = Q104T_RATE;
    format.nAvgBytesPerSec = Q104T_RATE;
    format.nBlockAlign = 1;
    format.wBitsPerSample = 8;
    *wave = NULL;
    return waveOutOpen(wave, device, (LPCWAVEFORMAT) &format, 0, 0, CALLBACK_NULL);
}

/* Plays @p frames of the tone on an open device; the header stays the caller's to unprepare. */
static void q104t_play_tone(HWAVEOUT wave, WAVEHDR *header, DWORD frames)
{
    probe_zero(header, sizeof(*header));
    header->lpData = q104t_tone;
    header->dwBufferLength = frames;
    waveOutPrepareHeader(wave, header, sizeof(*header));
    waveOutWrite(wave, header, sizeof(*header));
}

static void q104t_wait_header(WAVEHDR *header, DWORD limit)
{
    DWORD start = timeGetTime();

    while ((header->dwFlags & WHDR_DONE) == 0 && timeGetTime() - start < limit) {
        Sleep(20);
    }
}

/* ---- the children ------------------------------------------------------------------------- */

static void q104t_child(DWORD kind)
{
    HWAVEOUT wave;
    WAVEHDR header;
    MMRESULT result;
    BOOL played;

    switch (kind) {
    case Q104T_KID_HOLD:
        result = q104t_open(&wave, 0);
        if (result == MMSYSERR_NOERROR) {
            q104t_play_tone(wave, &header, Q104T_TONE);
            q104t_wait_header(&header, 3500);
            waveOutUnprepareHeader(wave, &header, sizeof(header));
            waveOutClose(wave);
        }
        ExitProcess(Q104T_CODE | result);
        break;
    case Q104T_KID_PLAY:
        played = PlaySoundA(Q104T_TADA, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
        Sleep(3000);
        ExitProcess(Q104T_CODE | (DWORD) played);
        break;
    case Q104T_KID_OPEN:
        result = q104t_open(&wave, 0);
        if (result == MMSYSERR_NOERROR) {
            waveOutClose(wave);
        }
        ExitProcess(Q104T_CODE | result);
        break;
    case Q104T_KID_SYNC:
        played = PlaySoundA(Q104T_CHORD, NULL, SND_FILENAME | SND_SYNC | SND_NODEFAULT);
        ExitProcess(Q104T_CODE | (DWORD) played);
        break;
    default:
        ExitProcess(Q104T_CODE | 0xEE);
    }
}

static BOOL q104t_spawn(DWORD kind, PROCESS_INFORMATION *process)
{
    char arguments[16];
    DWORD length = 0;
    const char *flag = Q104T_KID;

    while (*flag != '\0') {
        arguments[length++] = *flag++;
    }
    arguments[length++] = ' ';
    length = probe_format_hex(arguments, length, kind);
    arguments[length] = '\0';
    return probe_spawn_self(arguments, process);
}

static void q104t_child_line(const char *name, PROCESS_INFORMATION *process, BOOL started)
{
    DWORD code = 0xEEEEEEEEUL;

    if (started) {
        WaitForSingleObject(process->hProcess, 8000);
        GetExitCodeProcess(process->hProcess, &code);
        CloseHandle(process->hThread);
        CloseHandle(process->hProcess);
    }
    probe_start("kid");
    probe_str("n", name);
    probe_u32("started", (DWORD) started);
    if ((code & 0xFFFF0000UL) == Q104T_CODE) {
        probe_u32("r", code & 0xFFFFUL);
    } else {
        probe_hex("code", code);
    }
    probe_end();
}

/* ---- the cases ---------------------------------------------------------------------------- */

static void q104t_held(void)
{
    PROCESS_INFORMATION process;
    HWAVEOUT wave;
    MMRESULT result;
    DWORD before;
    BOOL started;

    q104t_case("held");
    started = q104t_spawn(Q104T_KID_HOLD, &process);
    Sleep(500);
    result = q104t_open(&wave, 0);
    q104t_answer("held_open0", (long) result);
    if (result == MMSYSERR_NOERROR) {
        waveOutClose(wave);
    }
    result = q104t_open(&wave, (UINT) WAVE_MAPPER);
    q104t_answer("held_mapper", (long) result);
    if (result == MMSYSERR_NOERROR) {
        waveOutClose(wave);
    }
    before = timeGetTime();
    q104t_answer("held_play",
                 (long) PlaySoundA(Q104T_CHORD, NULL, SND_FILENAME | SND_SYNC | SND_NODEFAULT));
    q104t_took("held_play", timeGetTime() - before);
    before = timeGetTime();
    q104t_answer("held_snd", (long) sndPlaySoundA(Q104T_DING, SND_SYNC | SND_NODEFAULT));
    q104t_took("held_snd", timeGetTime() - before);
    q104t_answer("held_beep", (long) MessageBeep(MB_ICONASTERISK));
    q104t_child_line("held", &process, started);
    result = q104t_open(&wave, 0);
    q104t_answer("held_after", (long) result);
    if (result == MMSYSERR_NOERROR) {
        waveOutClose(wave);
    }
}

static void q104t_twice(void)
{
    HWAVEOUT first;
    HWAVEOUT second;
    HWAVEOUT mapper;
    MMRESULT first_result;
    MMRESULT second_result;
    MMRESULT mapper_result;

    q104t_case("twice");
    first_result = q104t_open(&first, 0);
    second_result = q104t_open(&second, 0);
    mapper_result = q104t_open(&mapper, (UINT) WAVE_MAPPER);
    q104t_answer("twice_first", (long) first_result);
    q104t_answer("twice_second", (long) second_result);
    q104t_answer("twice_mapper", (long) mapper_result);
    if (mapper_result == MMSYSERR_NOERROR) {
        waveOutClose(mapper);
    }
    if (second_result == MMSYSERR_NOERROR) {
        waveOutClose(second);
    }
    if (first_result == MMSYSERR_NOERROR) {
        waveOutClose(first);
    }
}

static void q104t_cut(void)
{
    PROCESS_INFORMATION process;
    DWORD before;
    BOOL started;

    q104t_case("cut");
    started = q104t_spawn(Q104T_KID_PLAY, &process);
    Sleep(500);
    before = timeGetTime();
    q104t_answer("cut_play",
                 (long) PlaySoundA(Q104T_CHORD, NULL, SND_FILENAME | SND_SYNC | SND_NODEFAULT));
    q104t_took("cut_play", timeGetTime() - before);
    q104t_child_line("cut", &process, started);
}

static void q104t_after_play(void)
{
    PROCESS_INFORMATION process;
    BOOL started;

    q104t_case("after_play");
    q104t_answer("after_play_a",
                 (long) PlaySoundA(Q104T_TADA, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT));
    Sleep(300);
    started = q104t_spawn(Q104T_KID_OPEN, &process);
    q104t_child_line("after_play", &process, started);
    Sleep(2000);
    PlaySoundA(NULL, NULL, 0);
}

static void q104t_under_hold(void)
{
    PROCESS_INFORMATION process;
    HWAVEOUT wave;
    WAVEHDR header;
    MMRESULT result;
    BOOL started;

    q104t_case("under_hold");
    result = q104t_open(&wave, 0);
    q104t_answer("under_hold_open", (long) result);
    if (result != MMSYSERR_NOERROR) {
        return;
    }
    q104t_play_tone(wave, &header, Q104T_TONE * 3 / 4);
    Sleep(200);
    started = q104t_spawn(Q104T_KID_SYNC, &process);
    q104t_child_line("under_hold", &process, started);
    q104t_wait_header(&header, 3000);
    waveOutUnprepareHeader(wave, &header, sizeof(header));
    waveOutClose(wave);
}

void w95t_entry(void)
{
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q104t_start = timeGetTime();
    q104t_triangle(q104t_tone, Q104T_TONE, 392);
    if (probe_has_argument(Q104T_KID)) {
        q104t_child(probe_argument_hex(Q104T_KID));
    }
    probe_begin(Q104T_ID);
    probe_env("start");
    probe_start("devs");
    probe_u32("wo", waveOutGetNumDevs());
    probe_end();
    q104t_held();
    q104t_twice();
    q104t_cut();
    q104t_after_play();
    q104t_under_hold();
    probe_env("end");
    probe_finish();
}
