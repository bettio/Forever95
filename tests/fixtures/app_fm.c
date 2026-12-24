/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The FM chip's program (ADR-729): over the FM driver it plays pure tones
 * through private call 0xF0F0, as WINMM does, and the harness hears what the
 * chip played (tests/sound/fm_chip.txt): voices 1, 5 and 9 one after the
 * other and then together; silence once their keys are up; a child's note,
 * and silence once the child has ended with the key down; a note in the same
 * voice that sounds on after its holder's close, and silence as the chip is
 * opened again, though another note waited to be played then.
 * Before the open its writes and its close are refused; while it holds the
 * chip a second open of its own and a child's are busy; more writes than
 * there is room for are taken in part, at once; writes that are not the
 * program's memory, wholly or from a page on, are refused, those before them
 * taken; after the close a write is refused again.
 *
 * /none, with no chip in the machine, finds no device in any call. /restart,
 * named init by its suite, has the driver started again while it plays
 * (tests/sound/fm_restart.txt): the note ends with the driver, the program no
 * longer holds the chip, and the new driver's plays for it.
 *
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
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define PAGE_READWRITE 0x04UL
#define PAGE_SIZE 4096UL
#define CHILD_WAIT_MS 10000UL
#define CHILD_FAILED 0xFFFFFFFFUL

/* The FM chip's call and init's (kernel/win32/user_startup.h). */
#define SYSCALL_INIT_RESTART 0xF015UL
#define SYSCALL_FM 0xF0F0UL
#define FM_OP_VOICES 0UL
#define FM_OP_OPEN 1UL
#define FM_OP_WRITE 2UL
#define FM_OP_CLOSE 3UL
#define FM_OP_UNKNOWN 4UL
#define FM_OK 0UL
#define FM_NO_DEVICE 1UL
#define FM_BUSY 2UL
#define FM_NOT_OPEN 3UL
#define FM_BAD_POINTER 4UL
#define FM_BAD_CALL 5UL

/* The driver's ring, and how many writes the kernel copies in at a time. */
#define RING 1024UL
#define COPIED 64UL
#define TONE_WRITES 9UL
#define KEY_WRITES 2UL

/* QEMU's chip, a YM3812. */
#define VOICES 9UL

/* Block 4's numbers for a pitch: Hz * 65536 / 49716. */
#define NOTE_A4 580UL
#define NOTE_CIS5 731UL
#define NOTE_E5 869UL
#define BLOCK 4UL

#define WRITE(number, value) ((unsigned long) (number) << 8 | (unsigned long) (value))

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned long fm(unsigned long operation, unsigned long first, unsigned long second,
                        unsigned long *value)
{
    unsigned long id = SYSCALL_FM;
    unsigned long out = first;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+d"(out) : "c"(operation), "b"(second)
                         : "memory");
    if (value != 0) {
        *value = out;
    }

    return id;
}

static int restart(const char *name)
{
    unsigned long id = SYSCALL_INIT_RESTART;
    unsigned long length = app_strlen(name);

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(name), "+d"(length) : : "memory");

    return id == 0;
}

/* Every one of @p count writes taken. */
static int play(const unsigned long *writes, unsigned long count)
{
    unsigned long taken = 0;

    return fm(FM_OP_WRITE, (unsigned long) writes, count, &taken) == FM_OK && taken == count;
}

/*
 * What makes @p voice a pure tone: its carrier alone heard, at once and as
 * long as its key is down.
 */
static void add_tone(unsigned long *writes, unsigned long voice)
{
    unsigned long modulator = voice / 3 * 8 + voice % 3;
    unsigned long carrier = modulator + 3;
    const unsigned long tone[TONE_WRITES] = {
        WRITE(0x20 + modulator, 0x21), WRITE(0x40 + modulator, 0x3F),
        WRITE(0x60 + modulator, 0xF0), WRITE(0x80 + modulator, 0x0F),
        WRITE(0x20 + carrier, 0x21),   WRITE(0x40 + carrier, 0x08),
        WRITE(0x60 + carrier, 0xF0),   WRITE(0x80 + carrier, 0x0F),
        WRITE(0xC0 + voice, 0x01),
    };

    for (unsigned long i = 0; i < TONE_WRITES; i++) {
        writes[i] = tone[i];
    }
}

static int make_tone(unsigned long voice)
{
    unsigned long writes[TONE_WRITES];

    add_tone(writes, voice);

    return play(writes, TONE_WRITES);
}

static void add_key(unsigned long *writes, unsigned long voice, unsigned long note, int down)
{
    writes[0] = WRITE(0xA0 + voice, note & 0xFF);
    writes[1] = WRITE(0xB0 + voice, (down ? 0x20 : 0) | BLOCK << 2 | note >> 8);
}

static int key(unsigned long voice, unsigned long note, int down)
{
    unsigned long writes[KEY_WRITES];

    add_key(writes, voice, note, down);

    return play(writes, KEY_WRITES);
}

/* A note of its own, let go after its time. */
static int note(unsigned long voice, unsigned long number, unsigned long milliseconds)
{
    int played = key(voice, number, 1);

    CALL(Sleep(milliseconds));

    return key(voice, number, 0) && played;
}

static int find(const char *word)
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
            return 1;
        }
    }

    return 0;
}

/* A copy of this program: its open's answer, or 0 once it has ended with its note on. */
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

static unsigned long child(void)
{
    unsigned long answer = fm(FM_OP_OPEN, 0, 0, 0);

    if (answer != FM_OK) {
        return answer;
    }
    if (!make_tone(0) || !key(0, NOTE_A4, 1)) {
        return CHILD_FAILED;
    }
    CALL(Sleep(400));

    return FM_OK;
}

/* More writes than the ring has room for, to the level of a voice nobody hears. */
static int fills_ring(void)
{
    static unsigned long writes[2 * RING + 100];
    unsigned long count = sizeof(writes) / sizeof(writes[0]);
    unsigned long given;
    unsigned long taken = 0;

    for (unsigned long i = 0; i < count; i++) {
        writes[i] = WRITE(0x41, 0x3F);
    }
    if (fm(FM_OP_WRITE, (unsigned long) writes, count, &taken) != FM_OK || taken != RING) {
        return 0;
    }
    given = taken;
    for (int turn = 0; turn < 100 && given < count; turn++) {
        CALL(Sleep(10));
        if (fm(FM_OP_WRITE, (unsigned long) (writes + given), count - given, &taken) != FM_OK) {
            return 0;
        }
        given += taken;
    }
    /* Whatever is still in the ring has room beside it for what follows. */
    CALL(Sleep(50));

    return given == count;
}

/*
 * The ring full, a whole note at its end, and the chip opened anew before the
 * driver has come to it: a note that is not to be heard.
 */
static int drops_what_waits(void)
{
    static unsigned long writes[RING];
    unsigned long *note = writes + RING - TONE_WRITES - KEY_WRITES;

    for (unsigned long i = 0; i < RING; i++) {
        writes[i] = WRITE(0x41, 0x3F);
    }
    add_tone(note, 4);
    add_key(note + TONE_WRITES, 4, NOTE_CIS5, 1);

    return play(writes, RING) && fm(FM_OP_CLOSE, 0, 0, 0) == FM_OK &&
           fm(FM_OP_OPEN, 0, 0, 0) == FM_OK;
}

/* No memory at all, and memory that ends after the kernel's first piece. */
static int refuses_pointers(void)
{
    unsigned long taken = 99;
    unsigned long *page;
    unsigned long *writes;

    if (fm(FM_OP_WRITE, 0, 1, &taken) != FM_BAD_POINTER || taken != 0) {
        return 0;
    }
    CALL(page = VirtualAlloc(0, 2 * PAGE_SIZE, MEM_RESERVE, PAGE_READWRITE));
    CALL(page = VirtualAlloc(page, PAGE_SIZE, MEM_COMMIT, PAGE_READWRITE));
    if (page == 0) {
        return 0;
    }
    writes = page + PAGE_SIZE / sizeof(page[0]) - COPIED;
    for (unsigned long i = 0; i < COPIED; i++) {
        writes[i] = WRITE(0x41, 0x3F);
    }

    return fm(FM_OP_WRITE, (unsigned long) writes, 2 * COPIED, &taken) == FM_BAD_POINTER &&
           taken == COPIED;
}

static unsigned long check_chip(void)
{
    static const unsigned long quiet[1] = {WRITE(0x41, 0x3F)};
    unsigned long checks = 0;
    unsigned long value = 0;
    int played;

    if (fm(FM_OP_VOICES, 0, 0, &value) == FM_OK && value == VOICES) {
        checks |= APP_FM_VOICES;
    }
    if (fm(FM_OP_WRITE, (unsigned long) quiet, 1, &value) == FM_NOT_OPEN && value == 0 &&
        fm(FM_OP_CLOSE, 0, 0, 0) == FM_NOT_OPEN) {
        checks |= APP_FM_NOT_OPEN;
    }
    if (fm(FM_OP_OPEN, 0, 0, 0) != FM_OK) {
        return checks;
    }
    if (fm(FM_OP_OPEN, 0, 0, 0) == FM_BUSY && run_child() == FM_BUSY) {
        checks |= APP_FM_BUSY;
    }
    if (fills_ring()) {
        checks |= APP_FM_FULL;
    }
    if (refuses_pointers()) {
        checks |= APP_FM_BAD_POINTER;
    }
    if (fm(FM_OP_UNKNOWN, 0, 0, 0) == FM_BAD_CALL) {
        checks |= APP_FM_BAD_CALL;
    }
    played = make_tone(0) && make_tone(4) && make_tone(8);
    played = note(0, NOTE_A4, 400) && note(4, NOTE_CIS5, 300) && note(8, NOTE_E5, 300) && played;
    played = key(0, NOTE_A4, 1) && key(4, NOTE_CIS5, 1) && note(8, NOTE_E5, 400) && played;
    played = key(0, NOTE_A4, 0) && key(4, NOTE_CIS5, 0) && played;
    if (played) {
        checks |= APP_FM_PLAYED;
    }
    if (fm(FM_OP_CLOSE, 0, 0, 0) == FM_OK &&
        fm(FM_OP_WRITE, (unsigned long) quiet, 1, 0) == FM_NOT_OPEN) {
        checks |= APP_FM_CLOSED;
    }
    CALL(Sleep(300));
    if (run_child() == FM_OK) {
        checks |= APP_FM_CHILD;
    }
    CALL(Sleep(300));
    /* The voice whose key the child left down. */
    if (fm(FM_OP_OPEN, 0, 0, 0) == FM_OK && make_tone(0) && key(0, NOTE_E5, 1)) {
        CALL(Sleep(200));
        if (fm(FM_OP_CLOSE, 0, 0, 0) == FM_OK) {
            CALL(Sleep(200));
            if (fm(FM_OP_OPEN, 0, 0, 0) == FM_OK && drops_what_waits()) {
                checks |= APP_FM_AGAIN;
            }
        }
    }
    CALL(Sleep(400));

    return checks;
}

static unsigned long check_none(void)
{
    static const unsigned long quiet[1] = {WRITE(0x41, 0x3F)};
    unsigned long value = 99;

    if (fm(FM_OP_VOICES, 0, 0, &value) == FM_NO_DEVICE && value == 0 &&
        fm(FM_OP_OPEN, 0, 0, 0) == FM_NO_DEVICE &&
        fm(FM_OP_WRITE, (unsigned long) quiet, 1, 0) == FM_NO_DEVICE &&
        fm(FM_OP_CLOSE, 0, 0, 0) == FM_NO_DEVICE) {
        return APP_FM_NONE;
    }

    return 0;
}

static unsigned long check_restart(void)
{
    static const unsigned long quiet[1] = {WRITE(0x41, 0x3F)};
    /* Timer 1, by which a driver knows the chip, has run out when the next one looks. */
    static const unsigned long timer[] = {WRITE(0x02, 0xFF), WRITE(0x04, 0x21)};
    unsigned long checks = 0;

    if (fm(FM_OP_OPEN, 0, 0, 0) == FM_OK && play(timer, 2) && make_tone(0) &&
        key(0, NOTE_A4, 1)) {
        CALL(Sleep(400));
        if (restart("fm")) {
            checks |= APP_FM_RESTARTED;
        }
    }
    if (fm(FM_OP_WRITE, (unsigned long) quiet, 1, 0) == FM_NOT_OPEN) {
        checks |= APP_FM_LOST;
    }
    CALL(Sleep(300));
    if (fm(FM_OP_OPEN, 0, 0, 0) == FM_OK && make_tone(8) && note(8, NOTE_E5, 400) &&
        fm(FM_OP_CLOSE, 0, 0, 0) == FM_OK) {
        checks |= APP_FM_PLAYED;
    }

    return checks;
}

void mainCRTStartup(void)
{
    unsigned long checks;

    if (find("/child")) {
        CALL(ExitProcess((unsigned int) child()));
    }
    if (find("/none")) {
        checks = check_none();
    } else if (find("/restart")) {
        checks = check_restart();
    } else {
        checks = check_chip();
    }
    if (stack_balanced) {
        checks |= APP_FM_STACK_BALANCE;
    }
    CALL(ExitProcess(APP_CHECKS_STATUS(checks)));
}
