/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * WINMM's waveOut (ADR-387), over the wave test's list: the program plays C
 * major's arpeggio as a Windows program does, four headers prepared and
 * written to a device opened with a function to call back; the harness holds
 * what the card played to tests/sound/arpeggio_s16.txt. The function hears
 * WOM_OPEN before the open returns and WOM_DONE for each header in order, and
 * each header comes back done. The position after the tune is the tune, in
 * bytes, samples and milliseconds. A query takes the tune's format and refuses
 * three channels and 96000 Hz; while the program holds the device, its own
 * second open and a child's are MMSYSERR_ALLOCATED. A second of silence then
 * stands for what is still playing: an unprepared write, a close and an
 * unprepare are refused, and a reset gives the header back done. The close
 * says WOM_CLOSE, and the handle is no handle after it. Then four blocks of
 * silence, more than the kernel's slots hold, are written to a paused
 * stream: every write answers at once, and after the restart each block
 * comes back done, in order; written to a paused stream again and reset,
 * every block comes back done before the reset answers, those the kernel
 * never took after those it did. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

typedef struct
{
    unsigned short wFormatTag;
    unsigned short nChannels;
    unsigned long nSamplesPerSec;
    unsigned long nAvgBytesPerSec;
    unsigned short nBlockAlign;
    unsigned short wBitsPerSample;
} PCMWAVEFORMAT;

typedef struct wavehdr_tag
{
    char *lpData;
    unsigned long dwBufferLength;
    unsigned long dwBytesRecorded;
    unsigned long dwUser;
    unsigned long dwFlags;
    unsigned long dwLoops;
    struct wavehdr_tag *lpNext;
    unsigned long reserved;
} WAVEHDR;

typedef struct
{
    unsigned short wMid;
    unsigned short wPid;
    unsigned int vDriverVersion;
    char szPname[32];
    unsigned long dwFormats;
    unsigned short wChannels;
    unsigned short wReserved1;
    unsigned long dwSupport;
} WAVEOUTCAPSA;

typedef struct
{
    unsigned int wType;
    unsigned long value;
    unsigned long more;
} MMTIME;

__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

__declspec(dllimport) unsigned int __stdcall waveOutGetNumDevs(void);
__declspec(dllimport) unsigned int __stdcall waveOutGetDevCapsA(unsigned int uDeviceID,
                                                                WAVEOUTCAPSA *pwoc,
                                                                unsigned int cbwoc);
__declspec(dllimport) unsigned int __stdcall waveOutOpen(void **phwo, unsigned int uDeviceID,
                                                         const PCMWAVEFORMAT *pwfx,
                                                         unsigned long dwCallback,
                                                         unsigned long dwInstance,
                                                         unsigned long fdwOpen);
__declspec(dllimport) unsigned int __stdcall waveOutPrepareHeader(void *hwo, WAVEHDR *pwh,
                                                                  unsigned int cbwh);
__declspec(dllimport) unsigned int __stdcall waveOutUnprepareHeader(void *hwo, WAVEHDR *pwh,
                                                                    unsigned int cbwh);
__declspec(dllimport) unsigned int __stdcall waveOutWrite(void *hwo, WAVEHDR *pwh,
                                                          unsigned int cbwh);
__declspec(dllimport) unsigned int __stdcall waveOutReset(void *hwo);
__declspec(dllimport) unsigned int __stdcall waveOutPause(void *hwo);
__declspec(dllimport) unsigned int __stdcall waveOutRestart(void *hwo);
__declspec(dllimport) unsigned int __stdcall waveOutClose(void *hwo);
__declspec(dllimport) unsigned int __stdcall waveOutGetPosition(void *hwo, MMTIME *pmmt,
                                                                unsigned int cbmmt);
__declspec(dllimport) unsigned int __stdcall waveOutGetErrorTextA(unsigned int mmrError,
                                                                  char *pszText,
                                                                  unsigned int cchText);

#define MMSYSERR_NOERROR 0U
#define MMSYSERR_ALLOCATED 4U
#define MMSYSERR_INVALHANDLE 5U
#define MMSYSERR_INVALPARAM 11U
#define WAVERR_BADFORMAT 32U
#define WAVERR_STILLPLAYING 33U
#define WAVERR_UNPREPARED 34U
#define WAVE_FORMAT_PCM 1U
#define WAVE_FORMAT_QUERY 0x0001UL
#define WAVE_FORMAT_2M16 0x00000040UL
#define CALLBACK_FUNCTION 0x00030000UL
#define WOM_OPEN 0x3BBU
#define WOM_CLOSE 0x3BCU
#define WOM_DONE 0x3BDU
#define WHDR_DONE 0x01UL
#define WHDR_PREPARED 0x02UL
#define WHDR_INQUEUE 0x10UL
#define TIME_MS 0x0001U
#define TIME_SAMPLES 0x0002U
#define TIME_BYTES 0x0004U

#define INSTANCE 0x1040C0DEUL
#define CHILD_WAIT_MS 10000UL
#define CHILD_FAILED 0xFFFFFFFFUL
#define DONE_WAIT_MS 10000UL
#define EVENTS_MAX 16
/* 192 KiB in all: more than the kernel's 32 slots of 4096 bytes hold. */
#define BLOCKS 4
#define BLOCK_BYTES (48UL * 1024UL)

/* tests/sound/arpeggio_s16.txt, as app_wave.c makes it (sound_check.py's samples). */
#define TUNE_AMPLITUDE 12000L
#define TUNE_NOTES 4
#define TUNE_FRAMES 27561UL
#define TUNE_BYTES (TUNE_FRAMES * 2)
#define TUNE_HEADERS 4

static const unsigned long note_frames[TUNE_NOTES] = {5512UL, 5512UL, 5512UL, 11025UL};
static const unsigned long note_steps[TUNE_NOTES] = {101920470UL, 128411750UL, 152708176UL,
                                                     203840959UL};

static unsigned char tune[TUNE_BYTES];
static unsigned char silence[44100];
static WAVEHDR headers[TUNE_HEADERS];
static WAVEHDR quiet;
static unsigned char block[BLOCKS][BLOCK_BYTES];
static WAVEHDR blocks[BLOCKS];

/* What the callback heard: the messages, the headers of WOM_DONE, the instance each time. */
static volatile unsigned int heard[EVENTS_MAX];
static WAVEHDR *volatile heard_header[EVENTS_MAX];
static volatile long heard_count;
static volatile int instance_kept = 1;

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void __stdcall callback(void *wave, unsigned int message, unsigned long instance,
                               unsigned long first, unsigned long second)
{
    long at = heard_count;

    (void) wave;
    (void) second;
    instance_kept = instance_kept && instance == INSTANCE;
    if (at < EVENTS_MAX) {
        heard[at] = message;
        heard_header[at] = (WAVEHDR *) first;
        heard_count = at + 1;
    }
}

static long triangle(unsigned long phase)
{
    long top = (long) (phase >> 16);
    long value = top < 32768L ? top - 16384L : 49151L - top;

    return (value * TUNE_AMPLITUDE) >> 14;
}

static void make_tune(void)
{
    unsigned long phase = 0;
    unsigned long at = 0;

    for (int note = 0; note < TUNE_NOTES; note++) {
        for (unsigned long frame = 0; frame < note_frames[note]; frame++) {
            long value = triangle(phase);

            tune[at++] = (unsigned char) (value & 0xFF);
            tune[at++] = (unsigned char) ((value >> 8) & 0xFF);
            phase += note_steps[note];
        }
    }
}

static void format_of(PCMWAVEFORMAT *format, unsigned long rate, unsigned short channels)
{
    format->wFormatTag = WAVE_FORMAT_PCM;
    format->nChannels = channels;
    format->nSamplesPerSec = rate;
    format->wBitsPerSample = 16;
    format->nBlockAlign = (unsigned short) (channels * 2);
    format->nAvgBytesPerSec = rate * format->nBlockAlign;
}

static const char *find(const char *word)
{
    const char *line;

    CALL(line = GetCommandLineA());
    for (; *line != '\0'; line++) {
        const char *a = line;
        const char *b = word;

        while (*b != '\0' && *a == *b) {
            a++;
            b++;
        }
        if (*b == '\0') {
            return line;
        }
    }

    return 0;
}

static unsigned long run_child(void)
{
    static char line[] = "APP.EXE /child";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = CHILD_FAILED;
    int ok;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    CALL(ok = CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process));
    if (!ok) {
        return CHILD_FAILED;
    }
    CALL(WaitForSingleObject(process.hProcess, CHILD_WAIT_MS));
    CALL(ok = GetExitCodeProcess(process.hProcess, &code));
    CALL(CloseHandle(process.hThread));
    CALL(CloseHandle(process.hProcess));

    return ok ? code : CHILD_FAILED;
}

/* The tune's headers' WOM_DONE, in order, after WOM_OPEN, each header done and out of the queue. */
static int tune_heard(void)
{
    if (heard_count != 1 + TUNE_HEADERS || heard[0] != WOM_OPEN || !instance_kept) {
        return 0;
    }
    for (int i = 0; i < TUNE_HEADERS; i++) {
        if (heard[1 + i] != WOM_DONE || heard_header[1 + i] != &headers[i] ||
            (headers[i].dwFlags & (WHDR_DONE | WHDR_PREPARED | WHDR_INQUEUE)) !=
                (WHDR_DONE | WHDR_PREPARED)) {
            return 0;
        }
    }

    return 1;
}

/* WOM_DONE for each block, in order, from @p at of what the callback heard; each block done. */
static int blocks_done_from(long at)
{
    if (heard_count != at + BLOCKS) {
        return 0;
    }
    for (int i = 0; i < BLOCKS; i++) {
        if (heard[at + i] != WOM_DONE || heard_header[at + i] != &blocks[i] ||
            (blocks[i].dwFlags & (WHDR_DONE | WHDR_INQUEUE)) != WHDR_DONE) {
            return 0;
        }
    }

    return 1;
}

/* The blocks written: 1 when every write answered with no error and every block is queued. */
static int write_blocks(void *wave)
{
    unsigned int answers = 0;
    int queued = 1;

    for (int i = 0; i < BLOCKS; i++) {
        CALL(answers |= waveOutWrite(wave, &blocks[i], sizeof(WAVEHDR)));
    }
    for (int i = 0; i < BLOCKS; i++) {
        queued = queued && (blocks[i].dwFlags & (WHDR_DONE | WHDR_INQUEUE)) == WHDR_INQUEUE;
    }

    return answers == MMSYSERR_NOERROR && queued;
}

static int position_is_tune(void *wave)
{
    MMTIME bytes = {TIME_BYTES, 0, 0};
    MMTIME samples = {TIME_SAMPLES, 0, 0};
    MMTIME ms = {TIME_MS, 0, 0};
    unsigned int answers;

    CALL(answers = waveOutGetPosition(wave, &bytes, sizeof(bytes)) |
                   waveOutGetPosition(wave, &samples, sizeof(samples)) |
                   waveOutGetPosition(wave, &ms, sizeof(ms)));

    return answers == MMSYSERR_NOERROR && bytes.wType == TIME_BYTES &&
           bytes.value == TUNE_BYTES && samples.wType == TIME_SAMPLES &&
           samples.value == TUNE_FRAMES && ms.wType == TIME_MS &&
           ms.value == TUNE_BYTES * 1000 / 44100;
}

/* What Windows 95 answers for an error's text: what it returns and how many bytes it writes. */
typedef struct
{
    unsigned int error;
    unsigned int size;
    unsigned int answer;
    unsigned int written;
} ErrorText;

/* Every error's text, as Windows 95 writes it with its Sound Blaster 16's driver. */
static int texts_as_measured(void)
{
    static const ErrorText measured[] = {
        {0, 128, 0, 51},   {1, 128, 0, 38},   {2, 128, 0, 76},   {3, 128, 0, 40},
        {4, 128, 0, 95},   {5, 128, 0, 52},   {6, 128, 0, 57},   {7, 128, 0, 111},
        {8, 128, 0, 114},  {9, 128, 0, 77},   {10, 128, 0, 61},  {11, 128, 0, 66},
        {12, 128, 0, 78},  {13, 128, 0, 50},  {14, 128, 0, 46},  {15, 128, 0, 54},
        {16, 128, 0, 67},  {17, 128, 0, 50},  {18, 128, 0, 61},  {19, 128, 0, 65},
        {20, 128, 0, 63},  {21, 128, 9, 1},   {32, 128, 0, 124}, {33, 128, 0, 103},
        {34, 128, 0, 114}, {35, 128, 0, 108}, {100, 128, 9, 1},  {4, 8, 0, 8},
        {4, 1, 0, 1},      {4, 0, 0, 0},
        /* PROVISIONAL: three letters of the words. */
        {4, 20, 0, 16},
    };
    static const char whole[] = "MMSYSTEM004 The specified device is already in use. Wait until it "
                                "is free, and then try again.";
    char text[128];
    unsigned int answer;
    int same = 1;

    for (unsigned int i = 0; i < sizeof(measured) / sizeof(measured[0]); i++) {
        unsigned int written = 0;

        app_fill(text, 0xEE, sizeof(text));
        CALL(answer = waveOutGetErrorTextA(measured[i].error, text, measured[i].size));
        while (written < sizeof(text) && (unsigned char) text[written] != 0xEE) {
            written++;
        }
        same = same && answer == measured[i].answer && written == measured[i].written;
        if (written > 12) {
            same = same && text[9] == '0' + measured[i].error / 10 &&
                   text[10] == '0' + measured[i].error % 10 && text[written - 1] == '\0';
        }
    }
    CALL(answer = waveOutGetErrorTextA(MMSYSERR_ALLOCATED, 0, sizeof(text)));
    same = same && answer == MMSYSERR_INVALPARAM;
    CALL(answer = waveOutGetErrorTextA(MMSYSERR_ALLOCATED, text, sizeof(text)));

    return same && answer == MMSYSERR_NOERROR && app_text_equal(text, whole);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    PCMWAVEFORMAT format;
    PCMWAVEFORMAT other;
    WAVEOUTCAPSA caps;
    void *wave = 0;
    void *second = 0;
    unsigned int answer;
    unsigned long waited = 0;

    format_of(&format, 22050, 1);
    if (find("/child") != 0) {
        CALL(answer = waveOutOpen(&second, 0, &format, 0, 0, 0));
        CALL(ExitProcess(answer));
    }
    make_tune();
    app_fill(&caps, 0, sizeof(caps));
    CALL(answer = waveOutGetDevCapsA(0, &caps, sizeof(caps)));
    if (waveOutGetNumDevs() == 1 && answer == MMSYSERR_NOERROR && caps.wChannels == 2 &&
        (caps.dwFormats & WAVE_FORMAT_2M16) != 0 && caps.szPname[0] != '\0') {
        checks |= APP_WINMM_DEVICES;
    }
    format_of(&other, 22050, 3);
    other.nChannels = 3;
    if (waveOutOpen(0, 0, &format, 0, 0, WAVE_FORMAT_QUERY) == MMSYSERR_NOERROR &&
        waveOutOpen(0, 0, &other, 0, 0, WAVE_FORMAT_QUERY) == WAVERR_BADFORMAT) {
        format_of(&other, 96000, 1);
        if (waveOutOpen(0, 0, &other, 0, 0, WAVE_FORMAT_QUERY) == WAVERR_BADFORMAT) {
            checks |= APP_WINMM_QUERY;
        }
    }
    if (texts_as_measured()) {
        checks |= APP_WINMM_TEXT;
    }
    CALL(answer = waveOutOpen(&wave, 0, &format, (unsigned long) callback, INSTANCE,
                              CALLBACK_FUNCTION));
    if (answer != MMSYSERR_NOERROR) {
        CALL(ExitProcess(APP_CHECKS_STATUS(checks)));
    }
    if (heard_count == 1 && heard[0] == WOM_OPEN) {
        checks |= APP_WINMM_OPEN;
    }
    for (int i = 0; i < TUNE_HEADERS; i++) {
        unsigned long from = (unsigned long) i * (TUNE_BYTES / TUNE_HEADERS & ~1UL);

        app_fill(&headers[i], 0, sizeof(headers[i]));
        headers[i].lpData = (char *) (tune + from);
        headers[i].dwBufferLength =
            i + 1 == TUNE_HEADERS ? TUNE_BYTES - from : TUNE_BYTES / TUNE_HEADERS & ~1UL;
        CALL(waveOutPrepareHeader(wave, &headers[i], sizeof(WAVEHDR)));
    }
    for (int i = 0; i < TUNE_HEADERS; i++) {
        CALL(waveOutWrite(wave, &headers[i], sizeof(WAVEHDR)));
    }
    if (waveOutOpen(&second, 0, &format, 0, 0, 0) == MMSYSERR_ALLOCATED &&
        run_child() == MMSYSERR_ALLOCATED) {
        checks |= APP_WINMM_ALLOCATED;
    }
    while (heard_count < 1 + TUNE_HEADERS && waited < DONE_WAIT_MS) {
        CALL(Sleep(20));
        waited += 20;
    }
    if (tune_heard()) {
        checks |= APP_WINMM_DONE;
    }
    if (position_is_tune(wave)) {
        checks |= APP_WINMM_POSITION;
    }
    app_fill(&quiet, 0, sizeof(quiet));
    quiet.lpData = (char *) silence;
    quiet.dwBufferLength = sizeof(silence);
    if (waveOutWrite(wave, &quiet, sizeof(quiet)) == WAVERR_UNPREPARED) {
        checks |= APP_WINMM_UNPREPARED;
    }
    CALL(waveOutPrepareHeader(wave, &quiet, sizeof(quiet)));
    CALL(waveOutWrite(wave, &quiet, sizeof(quiet)));
    if (waveOutClose(wave) == WAVERR_STILLPLAYING &&
        waveOutUnprepareHeader(wave, &quiet, sizeof(quiet)) == WAVERR_STILLPLAYING &&
        waveOutReset(wave) == MMSYSERR_NOERROR &&
        (quiet.dwFlags & (WHDR_DONE | WHDR_INQUEUE)) == WHDR_DONE) {
        checks |= APP_WINMM_STILL_PLAYING;
    }
    for (int i = 0; i < TUNE_HEADERS; i++) {
        CALL(waveOutUnprepareHeader(wave, &headers[i], sizeof(WAVEHDR)));
    }
    CALL(waveOutUnprepareHeader(wave, &quiet, sizeof(quiet)));
    CALL(answer = waveOutClose(wave));
    if (answer == MMSYSERR_NOERROR && heard_count > 0 && heard[heard_count - 1] == WOM_CLOSE &&
        waveOutWrite(wave, &quiet, sizeof(quiet)) == MMSYSERR_INVALHANDLE) {
        checks |= APP_WINMM_CLOSED;
    }
    /*
     * At 22050 Hz mono: QEMU's card has been seen to stop interrupting for
     * good at 44100 Hz stereo when the host is busy, the kernel and the
     * driver having done their part, which would be no fault of this test.
     */
    format_of(&other, 22050, 1);
    heard_count = 0;
    CALL(answer = waveOutOpen(&wave, 0, &other, (unsigned long) callback, INSTANCE,
                              CALLBACK_FUNCTION));
    if (answer == MMSYSERR_NOERROR) {
        int queued;

        for (int i = 0; i < BLOCKS; i++) {
            app_fill(&blocks[i], 0, sizeof(blocks[i]));
            blocks[i].lpData = (char *) block[i];
            blocks[i].dwBufferLength = BLOCK_BYTES;
            CALL(waveOutPrepareHeader(wave, &blocks[i], sizeof(WAVEHDR)));
        }
        /* A write that waited for the card would wait for ever here: the stream is paused. */
        CALL(waveOutPause(wave));
        queued = write_blocks(wave);
        CALL(waveOutRestart(wave));
        waited = 0;
        while (heard_count < 1 + BLOCKS && waited < DONE_WAIT_MS) {
            CALL(Sleep(20));
            waited += 20;
        }
        if (queued && heard[0] == WOM_OPEN && blocks_done_from(1)) {
            checks |= APP_WINMM_PAUSED_WRITE;
        }
        heard_count = 0;
        CALL(waveOutPause(wave));
        queued = write_blocks(wave);
        CALL(answer = waveOutReset(wave));
        if (queued && answer == MMSYSERR_NOERROR && blocks_done_from(0)) {
            checks |= APP_WINMM_RESET_UNWRITTEN;
        }
        for (int i = 0; i < BLOCKS; i++) {
            CALL(waveOutUnprepareHeader(wave, &blocks[i], sizeof(WAVEHDR)));
        }
        CALL(waveOutClose(wave));
    }
    if (stack_balanced) {
        checks |= APP_WINMM_STACK_BALANCE;
    }
    CALL(ExitProcess(APP_CHECKS_STATUS(checks)));
}
