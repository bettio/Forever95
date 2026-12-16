/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A shell for INIT.EXE whose session's sounds are played (ADR-391). It writes
 * C major's arpeggio to C:\WINDOWS and makes it the scheme's SystemStart, or
 * with /exit its SystemExit, then waits for input as a shell does, which has
 * init start MMTASK.EXE, long enough for the start-up sound to play out, and
 * shuts down with ExitWindowsEx. The recording holds the one tune. With
 * /scheme it leaves the scheme's own sound to the event and silences the
 * other one (ADR-393). Should anything fail, it ends with exit code 1,
 * which init's line shows.
 */

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned long wParam;
    long lParam;
    unsigned long time;
    long pt_x;
    long pt_y;
} MSG;

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall ExitWindowsEx(unsigned int uFlags, unsigned long dwReserved);
__declspec(dllimport) long __stdcall RegCreateKeyA(void *hKey, const char *lpSubKey,
                                                   void **phkResult);
__declspec(dllimport) long __stdcall RegSetValueA(void *hKey, const char *lpSubKey,
                                                  unsigned long dwType, const char *lpData,
                                                  unsigned long cbData);

#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define REG_SZ 1UL
#define WM_TIMER 0x0113U
#define EWX_SHUTDOWN 1U

#define SCHEME "AppEvents\\Schemes\\Apps\\.Default\\"
#define TUNE_FILE "C:\\WINDOWS\\TUNE.WAV"

/*
 * How long it waits for input: the start-up sound, 1.25 s, plays out within
 * it, MMTASK.EXE's start included, before the session's end would cut it.
 */
#define START_WAIT_MILLISECONDS 4000U
/* The scheme's start-up sound is 3.6 s long. */
#define SCHEME_START_WAIT_MILLISECONDS 6000U
#define EXIT_WAIT_MILLISECONDS 500U

/* tests/sound/arpeggio_s16.txt, as app_wave.c makes it (sound_check.py's samples). */
#define TUNE_AMPLITUDE 12000L
#define TUNE_NOTES 4
#define TUNE_FRAMES 27561UL
#define TUNE_BYTES (TUNE_FRAMES * 2)
#define HEADER 44

static const unsigned long note_frames[TUNE_NOTES] = {5512UL, 5512UL, 5512UL, 11025UL};
static const unsigned long note_steps[TUNE_NOTES] = {101920470UL, 128411750UL, 152708176UL,
                                                     203840959UL};

static unsigned char tune_wav[HEADER + TUNE_BYTES];

static unsigned long text_length(const char *text)
{
    unsigned long length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

/* Whether @p word is one of the words after the program's name on its command line. */
static int has_word(const char *word)
{
    const char *line = GetCommandLineA();

    for (const char *at = line; *at != '\0'; at++) {
        const char *a = at;
        const char *b = word;

        if (at == line || at[-1] != ' ') {
            continue;
        }
        while (*b != '\0' && *a == *b) {
            a++;
            b++;
        }
        if (*b == '\0' && (*a == '\0' || *a == ' ')) {
            return 1;
        }
    }

    return 0;
}

static void put32(unsigned char *at, unsigned long value)
{
    at[0] = (unsigned char) value;
    at[1] = (unsigned char) (value >> 8);
    at[2] = (unsigned char) (value >> 16);
    at[3] = (unsigned char) (value >> 24);
}

static void put16(unsigned char *at, unsigned long value)
{
    at[0] = (unsigned char) value;
    at[1] = (unsigned char) (value >> 8);
}

static void copy_bytes(unsigned char *to, const char *from, unsigned long count)
{
    for (unsigned long i = 0; i < count; i++) {
        to[i] = (unsigned char) from[i];
    }
}

static long triangle(unsigned long phase)
{
    long top = (long) (phase >> 16);
    long value = top < 32768L ? top - 16384L : 49151L - top;

    return (value * TUNE_AMPLITUDE) >> 14;
}

/* The arpeggio as signed 16-bit mono at 22050 Hz, with its WAV header. */
static void make_tune(void)
{
    unsigned long phase = 0;
    unsigned long at = HEADER;

    copy_bytes(tune_wav, "RIFF", 4);
    put32(tune_wav + 4, 36 + TUNE_BYTES);
    copy_bytes(tune_wav + 8, "WAVEfmt ", 8);
    put32(tune_wav + 16, 16);
    put16(tune_wav + 20, 1);
    put16(tune_wav + 22, 1);
    put32(tune_wav + 24, 22050);
    put32(tune_wav + 28, 44100);
    put16(tune_wav + 32, 2);
    put16(tune_wav + 34, 16);
    copy_bytes(tune_wav + 36, "data", 4);
    put32(tune_wav + 40, TUNE_BYTES);
    for (int note = 0; note < TUNE_NOTES; note++) {
        for (unsigned long frame = 0; frame < note_frames[note]; frame++) {
            long value = triangle(phase);

            tune_wav[at++] = (unsigned char) (value & 0xFF);
            tune_wav[at++] = (unsigned char) ((value >> 8) & 0xFF);
            phase += note_steps[note];
        }
    }
}

static int write_tune(void)
{
    void *file = CreateFileA(TUNE_FILE, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    unsigned long written = 0;
    int ok;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    ok = WriteFile(file, tune_wav, sizeof(tune_wav), &written, 0);
    CloseHandle(file);

    return ok && written == sizeof(tune_wav);
}

/* Names @p file the scheme's sound for @p event; an empty one is no sound. */
static int set_event(const char *event, const char *file)
{
    char path[96];
    unsigned long at = 0;
    void *key = 0;

    for (const char *from = SCHEME; *from != '\0'; from++) {
        path[at++] = *from;
    }
    for (const char *from = event; *from != '\0'; from++) {
        path[at++] = *from;
    }
    path[at] = '\0';
    if (RegCreateKeyA(HKEY_CURRENT_USER, path, &key) != 0) {
        return 0;
    }

    return RegSetValueA(key, ".Current", REG_SZ, file, text_length(file)) == 0;
}

void mainCRTStartup(void)
{
    int at_exit = has_word("/exit");
    int scheme = has_word("/scheme");
    unsigned int wait = at_exit ? EXIT_WAIT_MILLISECONDS : START_WAIT_MILLISECONDS;
    MSG message;

    if (scheme) {
        if (!set_event(at_exit ? "SystemStart" : "SystemExit", "")) {
            ExitProcess(1);
        }
        if (!at_exit) {
            wait = SCHEME_START_WAIT_MILLISECONDS;
        }
    } else {
        make_tune();
        if (!write_tune() || !set_event(at_exit ? "SystemExit" : "SystemStart", TUNE_FILE)) {
            ExitProcess(1);
        }
    }
    if (SetTimer(0, 0, wait, 0) == 0) {
        ExitProcess(1);
    }
    while (GetMessageA(&message, 0, 0, 0) > 0 && message.message != WM_TIMER) {
    }
    ExitWindowsEx(EWX_SHUTDOWN, 0);
    ExitProcess(1);
}
