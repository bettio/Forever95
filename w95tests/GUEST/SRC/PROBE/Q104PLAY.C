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
 * What PlaySoundA, sndPlaySoundA, MessageBeep, Beep and MessageBoxA answer,
 * and what they play, as Windows 95 does it with no sound card and with one.
 * A console program with four entries, each within TSTRUN's minute: Q104PLAY
 * (alias, file), Q104ASYN (/async: async, memory and resource, snd), Q104BEEP
 * (/beep: beep, mix) and Q104BOX (/box: box). The machine's sound is recorded
 * beside the run, so each entry begins with three 1 kHz pips from memory (its
 * "mark"), to be found in the recording, and each case starts after 0.7 s of
 * silence and prints a "c" line as it starts. The cases:
 *
 *   - alias: SND_ALIAS for the scheme's events, an unknown one with and
 *     without SND_NODEFAULT, SND_ALIAS_ID and SND_APPLICATION;
 *   - file: SND_FILENAME for a full path, a bare name, a name without its
 *     extension, a missing file with and without SND_NODEFAULT, a file that
 *     is no WAV, and a name with neither flag;
 *   - async: SND_ASYNC alone; then cut by PlaySoundA(NULL), by SND_PURGE, by
 *     another sound; refused by SND_NOSTOP; SND_LOOP for 1.3 s; SND_NOWAIT;
 *   - memory and resource: SND_MEMORY with a WAV built here and with one
 *     that is not; SND_RESOURCE with this program's WAVE and a missing name;
 *   - snd: sndPlaySoundA with a path, an alias, SND_ASYNC cut by NULL, and
 *     NULL alone;
 *   - beep: MessageBeep for every icon type, 0, -1 and an unknown type; Beep
 *     with frequencies and lengths in and out of range;
 *   - box: MessageBoxA with each icon and none, closed by a second thread
 *     0.7 s after it appears;
 *   - mix: a MessageBeep while PlaySoundA plays, and a PlaySoundA straight
 *     after a MessageBeep.
 *
 * Every call's answer goes on an "r" line. How long a call took and when each
 * case started (milliseconds since this program began, by timeGetTime) go on
 * "tm" lines of their own, which hold the times and nothing else. Every WINMM
 * call is imported.
 */

#include "PROBEPX.H"

#include <mmsystem.h>

#define Q104P_ID "Q104PLAY"
#define Q104P_ASYNC_ID "Q104ASYN"
#define Q104P_BEEP_ID "Q104BEEP"
#define Q104P_BOX_ID "Q104BOX"
#define Q104P_GAP_MS 700
#define Q104P_RATE 11025
#define Q104P_TONE_FRAMES (Q104P_RATE * 3 / 10)
#define Q104P_PIP_FRAMES (Q104P_RATE / 20)
#define Q104P_PIPS_FRAMES (Q104P_PIP_FRAMES * 6)
#define Q104P_HEADER 44
#define Q104P_BOX_CLOSE_MS 700

/* PlaySound's flags the 1994 headers lack. */
#define Q104P_SND_PURGE 0x0040UL
#define Q104P_SND_APPLICATION 0x0080UL

#define Q104P_MEDIA "C:\\WINDOWS\\MEDIA\\"
#define Q104P_CHORD Q104P_MEDIA "CHORD.WAV"
#define Q104P_DING Q104P_MEDIA "DING.WAV"
#define Q104P_TADA Q104P_MEDIA "TADA.WAV"
#define Q104P_MISSING Q104P_MEDIA "Q104NONE.WAV"

static BYTE q104p_tone[Q104P_HEADER + Q104P_TONE_FRAMES];
static BYTE q104p_pips[Q104P_HEADER + Q104P_PIPS_FRAMES];
static BYTE q104p_not_wave[Q104P_HEADER + 64];
static DWORD q104p_start;

/* ---- WAVs built in memory: 8-bit mono at 11025 Hz ---------------------------------------- */

static void q104p_put16(BYTE *at, DWORD value)
{
    at[0] = (BYTE) value;
    at[1] = (BYTE) (value >> 8);
}

static void q104p_put32(BYTE *at, DWORD value)
{
    q104p_put16(at, value);
    q104p_put16(at + 2, value >> 16);
}

static void q104p_tag(BYTE *at, const char *tag)
{
    at[0] = (BYTE) tag[0];
    at[1] = (BYTE) tag[1];
    at[2] = (BYTE) tag[2];
    at[3] = (BYTE) tag[3];
}

static void q104p_header(BYTE *wav, DWORD frames)
{
    q104p_tag(wav, "RIFF");
    q104p_put32(wav + 4, 36 + frames);
    q104p_tag(wav + 8, "WAVE");
    q104p_tag(wav + 12, "fmt ");
    q104p_put32(wav + 16, 16);
    q104p_put16(wav + 20, WAVE_FORMAT_PCM);
    q104p_put16(wav + 22, 1);
    q104p_put32(wav + 24, Q104P_RATE);
    q104p_put32(wav + 28, Q104P_RATE);
    q104p_put16(wav + 32, 1);
    q104p_put16(wav + 34, 8);
    q104p_tag(wav + 36, "data");
    q104p_put32(wav + 40, frames);
}

/*
 * A triangle wave of @p hertz, sounding for @p on frames out of every
 * @p on + @p off; a whole tone when @p off is 0.
 */
static void q104p_triangle(BYTE *samples, DWORD frames, DWORD hertz, DWORD on, DWORD off)
{
    DWORD step = hertz * 65536UL / Q104P_RATE;
    DWORD phase = 0;
    DWORD index;

    for (index = 0; index < frames; index++) {
        DWORD within = off == 0 ? 0 : index % (on + off);
        long value = 0;

        if (within < on) {
            DWORD position = (phase >> 8) & 0xFF;
            long triangle = (long) (position < 128 ? position * 2 : (255 - position) * 2) - 127;

            value = triangle * 3 / 4;
        }
        samples[index] = (BYTE) (128 + value);
        phase = (phase + step) & 0xFFFF;
    }
}

static void q104p_build(void)
{
    DWORD index;

    q104p_header(q104p_tone, Q104P_TONE_FRAMES);
    q104p_triangle(q104p_tone + Q104P_HEADER, Q104P_TONE_FRAMES, 440, Q104P_TONE_FRAMES, 0);
    q104p_header(q104p_pips, Q104P_PIPS_FRAMES);
    q104p_triangle(q104p_pips + Q104P_HEADER, Q104P_PIPS_FRAMES, 1000, Q104P_PIP_FRAMES,
                   Q104P_PIP_FRAMES);
    for (index = 0; index < sizeof(q104p_not_wave); index++) {
        q104p_not_wave[index] = (BYTE) (index * 7);
    }
}

/* ---- cases ------------------------------------------------------------------------------ */

static DWORD q104p_now(void)
{
    return timeGetTime() - q104p_start;
}

/* After the gap of silence, the case's own line and the time it started. */
static void q104p_case(const char *name)
{
    Sleep(Q104P_GAP_MS);
    probe_start("c");
    probe_str("n", name);
    probe_end();
    probe_start("tm");
    probe_str("n", name);
    probe_u32("at", q104p_now());
    probe_end();
}

static void q104p_answer(const char *name, long result, DWORD took)
{
    probe_start("r");
    probe_str("n", name);
    probe_s32("r", result);
    probe_end();
    probe_start("tm");
    probe_str("n", name);
    probe_u32("took", took);
    probe_end();
}

static BOOL q104p_play_call(const char *name, LPCSTR sound, HMODULE module, DWORD flags)
{
    DWORD before = timeGetTime();
    BOOL result = PlaySoundA(sound, module, flags);

    q104p_answer(name, (long) result, timeGetTime() - before);
    return result;
}

static void q104p_play(const char *name, LPCSTR sound, HMODULE module, DWORD flags)
{
    q104p_case(name);
    q104p_play_call(name, sound, module, flags);
}

static void q104p_snd_call(const char *name, LPCSTR sound, UINT flags)
{
    DWORD before = timeGetTime();
    BOOL result = sndPlaySoundA(sound, flags);

    q104p_answer(name, (long) result, timeGetTime() - before);
}

static void q104p_mark(void)
{
    q104p_play("mark", (LPCSTR) q104p_pips, NULL, SND_MEMORY | SND_SYNC | SND_NODEFAULT);
}

static void q104p_alias_cases(void)
{
    q104p_play("a_default", ".Default", NULL, SND_ALIAS | SND_SYNC | SND_NODEFAULT);
    q104p_play("a_asterisk", "SystemAsterisk", NULL, SND_ALIAS | SND_SYNC | SND_NODEFAULT);
    q104p_play("a_exclam", "SystemExclamation", NULL, SND_ALIAS | SND_SYNC | SND_NODEFAULT);
    q104p_play("a_hand", "SystemHand", NULL, SND_ALIAS | SND_SYNC | SND_NODEFAULT);
    q104p_play("a_question", "SystemQuestion", NULL, SND_ALIAS | SND_SYNC | SND_NODEFAULT);
    q104p_play("a_start", "SystemStart", NULL, SND_ALIAS | SND_SYNC | SND_NODEFAULT);
    q104p_play("a_exit", "SystemExit", NULL, SND_ALIAS | SND_SYNC | SND_NODEFAULT);
    q104p_play("a_maximize", "Maximize", NULL, SND_ALIAS | SND_SYNC | SND_NODEFAULT);
    q104p_play("a_none_nd", "Q104NoSuchEvent", NULL, SND_ALIAS | SND_SYNC | SND_NODEFAULT);
    q104p_play("a_none", "Q104NoSuchEvent", NULL, SND_ALIAS | SND_SYNC);
    q104p_play("a_id", (LPCSTR) SND_ALIAS_SYSTEMASTERISK, NULL, SND_ALIAS_ID | SND_SYNC);
    q104p_play("a_app", "SystemAsterisk", NULL,
               SND_ALIAS | Q104P_SND_APPLICATION | SND_SYNC | SND_NODEFAULT);
}

static void q104p_file_cases(void)
{
    q104p_play("f_path", Q104P_CHORD, NULL, SND_FILENAME | SND_SYNC | SND_NODEFAULT);
    q104p_play("f_bare", "CHORD.WAV", NULL, SND_FILENAME | SND_SYNC | SND_NODEFAULT);
    q104p_play("f_noext", "CHORD", NULL, SND_FILENAME | SND_SYNC | SND_NODEFAULT);
    q104p_play("f_missing_nd", Q104P_MISSING, NULL, SND_FILENAME | SND_SYNC | SND_NODEFAULT);
    q104p_play("f_missing", Q104P_MISSING, NULL, SND_FILENAME | SND_SYNC);
    q104p_play("f_notwav", "C:\\WINDOWS\\WIN.INI", NULL, SND_FILENAME | SND_SYNC | SND_NODEFAULT);
    q104p_play("f_neither", Q104P_DING, NULL, SND_SYNC | SND_NODEFAULT);
    q104p_play("f_neither_alias", "SystemExclamation", NULL, SND_SYNC | SND_NODEFAULT);
}

static void q104p_async_cases(void)
{
    q104p_play("y_async", Q104P_CHORD, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    Sleep(1500);

    q104p_case("y_cut_null");
    q104p_play_call("y_cut_null_a", Q104P_TADA, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    Sleep(300);
    q104p_play_call("y_cut_null_b", NULL, NULL, 0);
    Sleep(1500);

    q104p_case("y_cut_purge");
    q104p_play_call("y_cut_purge_a", Q104P_TADA, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    Sleep(300);
    q104p_play_call("y_cut_purge_b", NULL, NULL, Q104P_SND_PURGE);
    Sleep(1500);

    q104p_case("y_cut_other");
    q104p_play_call("y_cut_other_a", Q104P_TADA, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    Sleep(300);
    q104p_play_call("y_cut_other_b", Q104P_CHORD, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    Sleep(1500);

    q104p_case("y_nostop");
    q104p_play_call("y_nostop_a", Q104P_TADA, NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    Sleep(300);
    q104p_play_call("y_nostop_b", Q104P_CHORD, NULL,
                    SND_FILENAME | SND_ASYNC | SND_NOSTOP | SND_NODEFAULT);
    Sleep(2500);

    q104p_case("y_loop");
    q104p_play_call("y_loop_a", Q104P_DING, NULL,
                    SND_FILENAME | SND_ASYNC | SND_LOOP | SND_NODEFAULT);
    Sleep(1300);
    q104p_play_call("y_loop_b", NULL, NULL, 0);

    q104p_play("y_nowait", Q104P_DING, NULL, SND_FILENAME | SND_ASYNC | SND_NOWAIT | SND_NODEFAULT);
    Sleep(1000);
}

static void q104p_memory_cases(void)
{
    HMODULE self = GetModuleHandleA(NULL);

    q104p_play("m_tone", (LPCSTR) q104p_tone, NULL, SND_MEMORY | SND_SYNC | SND_NODEFAULT);
    q104p_play("m_bad_nd", (LPCSTR) q104p_not_wave, NULL, SND_MEMORY | SND_SYNC | SND_NODEFAULT);
    q104p_play("m_bad", (LPCSTR) q104p_not_wave, NULL, SND_MEMORY | SND_SYNC);
    q104p_play("res", "Q104TONE", self, SND_RESOURCE | SND_SYNC | SND_NODEFAULT);
    q104p_play("res_missing", "Q104NONE", self, SND_RESOURCE | SND_SYNC | SND_NODEFAULT);
    q104p_play("res_nomodule", "Q104TONE", NULL, SND_RESOURCE | SND_SYNC | SND_NODEFAULT);
}

static void q104p_snd_cases(void)
{
    q104p_case("s_path");
    q104p_snd_call("s_path", Q104P_CHORD, SND_SYNC | SND_NODEFAULT);
    q104p_case("s_alias");
    q104p_snd_call("s_alias", "SystemAsterisk", SND_SYNC | SND_NODEFAULT);
    q104p_case("s_missing");
    q104p_snd_call("s_missing", Q104P_MISSING, SND_SYNC);
    q104p_case("s_cut");
    q104p_snd_call("s_cut_a", Q104P_TADA, SND_ASYNC | SND_NODEFAULT);
    Sleep(300);
    q104p_snd_call("s_cut_b", NULL, 0);
    Sleep(1500);
    q104p_case("s_null");
    q104p_snd_call("s_null", NULL, 0);
}

static void q104p_beep_cases(void)
{
    static const UINT kinds[7] = {0,
                                  MB_ICONHAND,
                                  MB_ICONQUESTION,
                                  MB_ICONEXCLAMATION,
                                  MB_ICONASTERISK,
                                  0xFFFFFFFFU,
                                  0x50U};
    static const char *const names[7] = {"mb0",    "mbhand", "mbquest", "mbexcl",
                                         "mbast",  "mbff",   "mb50"};
    static const DWORD beeps[6][2] = {{440, 300}, {2000, 100}, {37, 10},
                                      {32767, 100}, {36, 10}, {0, 0}};
    static const char *const beep_names[6] = {"bp440", "bp2000", "bp37", "bp32767", "bp36",
                                              "bp0"};
    DWORD index;

    for (index = 0; index < 7; index++) {
        DWORD before;
        BOOL result;

        q104p_case(names[index]);
        before = timeGetTime();
        result = MessageBeep(kinds[index]);
        q104p_answer(names[index], (long) result, timeGetTime() - before);
        Sleep(1000);
    }
    for (index = 0; index < 6; index++) {
        DWORD before;
        BOOL result;

        q104p_case(beep_names[index]);
        before = timeGetTime();
        result = Beep(beeps[index][0], beeps[index][1]);
        q104p_answer(beep_names[index], (long) result, timeGetTime() - before);
        Sleep(1000);
    }
}

/* Closes the box titled by @p parameter with IDOK once it has shown for 0.7 s. */
static DWORD WINAPI q104p_closer(void *parameter)
{
    const char *title = (const char *) parameter;
    DWORD shown = 0;
    DWORD waited;

    for (waited = 0; waited < 8000; waited += 50) {
        HWND box = FindWindowA("#32770", title);

        if (box != NULL) {
            shown += 50;
            if (shown >= Q104P_BOX_CLOSE_MS) {
                PostMessageA(box, WM_COMMAND, IDOK, 0);
                return 1;
            }
        }
        Sleep(50);
    }
    return 0;
}

static void q104p_box_cases(void)
{
    static const UINT styles[5] = {MB_OK, MB_OK | MB_ICONHAND, MB_OK | MB_ICONQUESTION,
                                   MB_OK | MB_ICONEXCLAMATION, MB_OK | MB_ICONASTERISK};
    static const char *const titles[5] = {"Q104PLAY box", "Q104PLAY hand", "Q104PLAY question",
                                          "Q104PLAY exclamation", "Q104PLAY asterisk"};
    static const char *const names[5] = {"box", "boxhand", "boxquest", "boxexcl", "boxast"};
    DWORD index;

    for (index = 0; index < 5; index++) {
        HANDLE closer;
        DWORD thread;
        DWORD closed = 0;
        int answer;

        q104p_case(names[index]);
        closer = CreateThread(NULL, 0, q104p_closer, (void *) titles[index], 0, &thread);
        answer = MessageBoxA(NULL, "Q104PLAY", titles[index], styles[index]);
        if (closer != NULL) {
            WaitForSingleObject(closer, 9000);
            GetExitCodeThread(closer, &closed);
            CloseHandle(closer);
        }
        probe_start("r");
        probe_str("n", names[index]);
        probe_s32("r", answer);
        probe_u32("closed", closed);
        probe_end();
        Sleep(1300);
    }
}

static void q104p_mix_cases(void)
{
    DWORD before;
    BOOL result;

    q104p_case("x_beep_over_play");
    q104p_play_call("x_beep_over_play_a", Q104P_TADA, NULL,
                    SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
    Sleep(300);
    before = timeGetTime();
    result = MessageBeep(MB_ICONASTERISK);
    q104p_answer("x_beep_over_play_b", (long) result, timeGetTime() - before);
    Sleep(2500);

    q104p_case("x_play_after_beep");
    before = timeGetTime();
    result = MessageBeep(MB_ICONEXCLAMATION);
    q104p_answer("x_play_after_beep_a", (long) result, timeGetTime() - before);
    q104p_play_call("x_play_after_beep_b", Q104P_DING, NULL,
                    SND_FILENAME | SND_SYNC | SND_NODEFAULT);
    Sleep(1500);
}

void w95t_entry(void)
{
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q104p_start = timeGetTime();
    q104p_build();
    if (probe_has_argument("/async")) {
        probe_begin(Q104P_ASYNC_ID);
    } else if (probe_has_argument("/beep")) {
        probe_begin(Q104P_BEEP_ID);
    } else if (probe_has_argument("/box")) {
        probe_begin(Q104P_BOX_ID);
    } else {
        probe_begin(Q104P_ID);
    }
    probe_env("start");
    probe_start("devs");
    probe_u32("wo", waveOutGetNumDevs());
    probe_end();
    q104p_mark();
    if (probe_has_argument("/async")) {
        q104p_async_cases();
        q104p_memory_cases();
        q104p_snd_cases();
    } else if (probe_has_argument("/beep")) {
        q104p_beep_cases();
        q104p_mix_cases();
    } else if (probe_has_argument("/box")) {
        q104p_box_cases();
    } else {
        q104p_alias_cases();
        q104p_file_cases();
    }
    probe_env("end");
    probe_finish();
}
