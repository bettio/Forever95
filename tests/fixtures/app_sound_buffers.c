/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * dsound.buffers: DirectSound's buffers through private call 0xF070
 * (ADR-492), as DSOUND.DLL makes them: in the program's own memory, with a
 * status area the kernel writes. A buffer made shows on its status area at
 * once, and so does a setting, its position in whole frames; what the mixer
 * does not take is refused, and so are places the program cannot write and a
 * status area that names a buffer already; a buffer the program never made
 * is not found. Sixty-four buffers live at once, and one given back is
 * forgotten. A copy of this program, at the same addresses, cannot give back
 * this one's buffer, and ends holding three of its own; this one ends holding
 * one: the suite holds every record freed with them.
 * Started with /none on a machine with no sound, a buffer is refused there.
 * It reports what it found in its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define CHILD_WAIT_MS 10000UL
/* The copy's exit code when its parent's buffer, at the same address in its memory, was not its. */
#define CHILD_KEPT_OUT 0x600DUL

/* DirectSound's buffers' call (kernel/win32/user_startup.h). */
#define SYSCALL_SOUND_BUFFER 0xF070UL
#define OP_MAKE 0UL
#define OP_SET 1UL
#define OP_GIVE 2UL
#define BUFFER_OK 0UL
#define BUFFER_NO_DEVICE 1UL
#define BUFFER_NO_MEMORY 2UL
#define BUFFER_NOT_FOUND 3UL
#define BUFFER_BAD_FORMAT 4UL
#define BUFFER_BAD_POINTER 5UL
#define BUFFER_STOP 0UL
#define BUFFER_LOOP 2UL
#define POSITION_KEPT 0xFFFFFFFFUL

#define BYTES 10000UL
#define MANY 64

/* A buffer's place, as the kernel takes it: its samples, their bytes and its status area. */
typedef struct
{
    unsigned long samples;
    unsigned long bytes;
    unsigned long status;
} Made;

typedef struct
{
    unsigned long rate;
    unsigned long channels;
    unsigned long bits;
    unsigned long play;
    unsigned long position;
    long volume;
    long pan;
    unsigned long frequency;
} Settings;

typedef struct
{
    unsigned long sequence;
    unsigned long position;
    unsigned long state;
    unsigned long generation;
} Status;

static unsigned long buffer_call(unsigned long operation, unsigned long first,
                                 unsigned long second)
{
    unsigned long id = SYSCALL_SOUND_BUFFER;
    unsigned long out = first;
    unsigned long op = operation;
    unsigned long other = second;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+d"(out), "+c"(op), "+b"(other) : : "memory");

    return id;
}

static unsigned char samples_kept[BYTES];
static Status status_kept;
static unsigned char samples_many[MANY][4096];
static Status status_many[MANY];

static unsigned long make(Made *made, unsigned char *samples, unsigned long bytes, Status *status)
{
    made->samples = (unsigned long) samples;
    made->bytes = bytes;
    made->status = (unsigned long) status;
    return buffer_call(OP_MAKE, (unsigned long) made, 0);
}

static unsigned long set(const Made *made, const Settings *settings)
{
    return buffer_call(OP_SET, made->status, (unsigned long) settings);
}

static unsigned long give(const Made *made)
{
    return buffer_call(OP_GIVE, made->status, 0);
}

/* The status page's head between two equal even sequences, as a program reads it. */
static Status read_status(const Made *made)
{
    const volatile Status *page = (const volatile Status *) made->status;
    Status status;

    do {
        status.sequence = page->sequence;
        status.position = page->position;
        status.state = page->state;
        status.generation = page->generation;
    } while ((status.sequence & 1UL) != 0 || status.sequence != page->sequence);

    return status;
}

static Settings stereo(unsigned long play, unsigned long position)
{
    Settings settings = {22050, 2, 16, play, position, -600, 300, 0};

    return settings;
}

static const char *find(const char *word)
{
    const char *line = GetCommandLineA();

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

/* Made, its status area written at once: stopped at the start, no setting yet. */
static int made_and_shown(Made *made)
{
    static unsigned char samples[BYTES];
    static Status status;
    Status shown;

    status.sequence = 0xA5A5A5A5UL;
    if (make(made, samples, BYTES, &status) != BUFFER_OK) {
        return 0;
    }
    shown = read_status(made);

    return shown.sequence == 2 && shown.position == 0 && shown.state == BUFFER_STOP &&
           shown.generation == 0;
}

/*
 * A setting shows at once: the position in whole frames, kept where none is
 * given, the state, the generation moved. The positions are read while the
 * buffer has never played, so that only these settings write its status: a
 * looping buffer is mixed by the audio server, which moves its position as
 * it goes, and may do so before the program reads it.
 */
static int set_and_shown(const Made *made)
{
    Settings placed = stereo(BUFFER_STOP, 4002);
    Settings kept = stereo(BUFFER_STOP, POSITION_KEPT);
    Settings looping = stereo(BUFFER_LOOP, POSITION_KEPT);
    Settings stopped = stereo(BUFFER_STOP, POSITION_KEPT);
    Status first;
    Status second;
    Status third;

    if (set(made, &placed) != BUFFER_OK) {
        return 0;
    }
    first = read_status(made);
    if (set(made, &kept) != BUFFER_OK) {
        return 0;
    }
    second = read_status(made);
    if (set(made, &looping) != BUFFER_OK) {
        return 0;
    }
    third = read_status(made);
    if (set(made, &stopped) != BUFFER_OK) {
        return 0;
    }

    return first.position == 4000 && first.state == BUFFER_STOP && first.generation == 1 &&
           second.position == 4000 && second.state == BUFFER_STOP && second.generation == 2 &&
           second.sequence > first.sequence && third.state == BUFFER_LOOP &&
           third.generation == 3 && third.sequence > second.sequence;
}

static int refused(const Made *made)
{
    Settings slow = stereo(BUFFER_STOP, 0);
    Settings three = stereo(BUFFER_STOP, 0);
    Settings past = stereo(BUFFER_STOP, BYTES);
    Settings loud = stereo(BUFFER_STOP, 0);
    Settings fine = stereo(BUFFER_STOP, 0);
    Made stranger = {0, 0, (unsigned long) &status_kept};
    Made answer;
    Status other;

    slow.rate = 3999;
    three.channels = 3;
    loud.volume = 1;

    return set(made, &slow) == BUFFER_BAD_FORMAT && set(made, &three) == BUFFER_BAD_FORMAT &&
           set(made, &past) == BUFFER_BAD_FORMAT && set(made, &loud) == BUFFER_BAD_FORMAT &&
           set(&stranger, &fine) == BUFFER_NOT_FOUND && give(&stranger) == BUFFER_NOT_FOUND &&
           set(made, (const Settings *) 0) == BUFFER_BAD_POINTER &&
           make(&answer, samples_kept, 0, &other) == BUFFER_BAD_POINTER &&
           make(&answer, (unsigned char *) 0x10UL, BYTES, &other) == BUFFER_BAD_POINTER &&
           make(&answer, samples_kept, BYTES, (Status *) 0x10UL) == BUFFER_BAD_POINTER &&
           make(&answer, samples_kept, BYTES, (Status *) made->status) == BUFFER_BAD_POINTER &&
           buffer_call(OP_MAKE, 0, 0) == BUFFER_BAD_POINTER;
}

/* Many at once, with no table to fill; each given back. */
static int many(void)
{
    static Made made[MANY];
    int all = 1;

    for (int i = 0; i < MANY; i++) {
        all = all && make(&made[i], samples_many[i], 4096, &status_many[i]) == BUFFER_OK;
    }
    for (int i = 0; i < MANY; i++) {
        all = all && give(&made[i]) == BUFFER_OK;
    }

    return all;
}

static int given_back(const Made *made)
{
    Settings fine = stereo(BUFFER_STOP, 0);

    return give(made) == BUFFER_OK && give(made) == BUFFER_NOT_FOUND &&
           set(made, &fine) == BUFFER_NOT_FOUND;
}

/* A copy of this program, which makes three buffers and ends holding them. */
static int orphans_ended(void)
{
    static char line[] = "APP.EXE /orphans";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long code = 0;

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        return 0;
    }
    WaitForSingleObject(process.hProcess, CHILD_WAIT_MS);
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);

    return code == CHILD_KEPT_OUT;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    Made made;
    Made kept;

    if (find("/orphans") != 0) {
        Made theirs = {0, 0, (unsigned long) &status_kept};
        unsigned long code = give(&theirs) == BUFFER_NOT_FOUND ? CHILD_KEPT_OUT : 0;

        for (int i = 0; i < 3; i++) {
            make(&made, samples_many[i], 4096, &status_many[i]);
        }
        ExitProcess(code);
    }
    if (find("/none") != 0) {
        ExitProcess(make(&made, samples_kept, BYTES, &status_kept) == BUFFER_NO_DEVICE
                         ? APP_CHECKS_STATUS(APP_SOUND_BUFFERS_NO_DEVICE)
                         : APP_CHECKS_STATUS(0));
    }
    if (made_and_shown(&made)) {
        checks |= APP_SOUND_BUFFERS_MADE;
    }
    if (set_and_shown(&made)) {
        checks |= APP_SOUND_BUFFERS_SET;
    }
    if (refused(&made)) {
        checks |= APP_SOUND_BUFFERS_REFUSED;
    }
    if (many()) {
        checks |= APP_SOUND_BUFFERS_MANY;
    }
    if (given_back(&made)) {
        checks |= APP_SOUND_BUFFERS_GIVEN_BACK;
    }
    if (make(&kept, samples_kept, BYTES, &status_kept) == BUFFER_OK && orphans_ended()) {
        checks |= APP_SOUND_BUFFERS_ORPHANS;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
