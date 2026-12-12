/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Init's private calls (ADR-174), made by a program the runtime kernel boots
 * as INIT.EXE. It logs more lines than the boot's early ring holds, and still
 * reads the kernel log from the boot's first line; it adds a line of its own,
 * and has a second thread wait in a read until a line comes. It takes the
 * registry as records, which hold a default's key, and is told the size a
 * short buffer needs; it waits for the registry to change, which a value set
 * on another thread does, and a RegFlushKey makes the next wait answer at once
 * with bit 31 (ADR-192). It starts itself again nine times, as a child that
 * makes one of the nine calls (the log's read and write, ending the others, a
 * mount and an unmount, ADR-183, the wait for a component's end and a
 * restart, ADR-184, the registry's records and its wait, ADR-192) and is to be
 * refused for it, since only init may make them; once as a child that prints
 * a line, which is the program's output and not the kernel's, so never in the
 * log; and once as a child that waits for good, which ending every other
 * process ends, as it lets go threads of its own that wait to hear of a
 * component's end (ADR-184) and of the registry's change (ADR-192). It
 * reports what it found in its exit status (ADR-029): 0 when all held.
 */

#include "app_support.h"

#define SYSCALL_INIT_LOG_READ 0xF00FUL
#define SYSCALL_INIT_LOG_WRITE 0xF010UL
#define SYSCALL_INIT_END_OTHERS 0xF011UL
#define SYSCALL_INIT_MOUNT 0xF012UL
#define SYSCALL_INIT_UNMOUNT 0xF013UL
#define SYSCALL_INIT_WAIT_END 0xF014UL
#define SYSCALL_INIT_RESTART 0xF015UL
#define SYSCALL_INIT_REGISTRY_SNAPSHOT 0xF016UL
#define SYSCALL_INIT_REGISTRY_WAIT 0xF017UL
#define REGISTRY_FLUSH_ASKED 0x80000000UL
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define REG_SZ 1UL

#define INFINITE 0xFFFFFFFFUL
#define WAIT_OBJECT_0 0UL
#define ABNORMAL_EXIT 0xFFFFFFFFUL
#define REFUSED_CHILD_EXIT 5UL
#define WAIT_MS 5000UL

#define FAIL_BOOT_LINE 0x01UL
#define FAIL_WRITE 0x02UL
#define FAIL_WOKEN 0x04UL
#define FAIL_REFUSED_READ 0x08UL
#define FAIL_REFUSED_WRITE 0x10UL
#define FAIL_REFUSED_END 0x20UL
#define FAIL_ENDED 0x40UL
#define FAIL_SHORT_READ 0x80UL
#define FAIL_OUTPUT_LOGGED 0x100UL
#define FAIL_REFUSED_MOUNT 0x200UL
#define FAIL_REFUSED_UNMOUNT 0x400UL
#define FAIL_REFUSED_WAIT_END 0x800UL
#define FAIL_REFUSED_RESTART 0x1000UL
#define FAIL_END_WAIT_KEPT 0x2000UL
#define FAIL_REFUSED_SNAPSHOT 0x4000UL
#define FAIL_REFUSED_REGISTRY_WAIT 0x8000UL
#define FAIL_SNAPSHOT 0x10000UL
#define FAIL_REGISTRY_WAIT 0x20000UL
#define FAIL_REGISTRY_WAIT_KEPT 0x40000UL

/* Lines enough to fill the 1 KiB ring a boot starts with, several times over. */
#define FILLER_LINES 48

#define BOOT_LINE "BOOT: entered"
#define WOKEN_LINE "calls: woken"
#define CHILD_OUTPUT "calls: a child's output"
#define AFTER_CHILD_LINE "calls: after the child"
#define STD_OUTPUT ((unsigned long) -11)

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

__declspec(dllimport) int __stdcall CreateProcessA(const char *, char *, void *, void *, int,
                                                   unsigned long, void *, const char *,
                                                   STARTUPINFOA *, PROCESS_INFORMATION *);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *, unsigned long);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *, unsigned long *);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *, unsigned long *);
__declspec(dllimport) int __stdcall CloseHandle(void *);
__declspec(dllimport) void *__stdcall CreateThread(void *, unsigned long,
                                                   unsigned long(__stdcall *)(void *), void *,
                                                   unsigned long, unsigned long *);
__declspec(dllimport) void __stdcall Sleep(unsigned long);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int);
__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long);
__declspec(dllimport) int __stdcall WriteFile(void *, const void *, unsigned long, unsigned long *,
                                              void *);
__declspec(dllimport) long __stdcall RegCreateKeyA(void *, const char *, void **);
__declspec(dllimport) long __stdcall RegSetValueExA(void *, const char *, unsigned long,
                                                    unsigned long, const void *, unsigned long);
__declspec(dllimport) long __stdcall RegFlushKey(void *);
__declspec(dllimport) long __stdcall RegCloseKey(void *);

static unsigned long call(unsigned long id, unsigned long first, unsigned long second)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(first), "+d"(second) : : "memory");

    return id;
}

/* A call whose answer comes in EDX as well as EAX. */
static unsigned long call_both(unsigned long id, unsigned long first, unsigned long second,
                               unsigned long *second_out)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(first), "+d"(second) : : "memory");
    *second_out = second;

    return id;
}

static unsigned long log_read(char *buffer, unsigned long size)
{
    return call(SYSCALL_INIT_LOG_READ, (unsigned long) buffer, size);
}

static unsigned long log_write(const char *text)
{
    return call(SYSCALL_INIT_LOG_WRITE, (unsigned long) text, app_strlen(text));
}

/* The command line's last character, which names a child's part. */
static char part(void)
{
    const char *line = GetCommandLineA();
    unsigned long length = app_strlen(line);

    return length > 0 ? line[length - 1] : '\0';
}

static int contains(const char *text, unsigned long length, const char *wanted)
{
    unsigned long size = app_strlen(wanted);

    for (unsigned long at = 0; at + size <= length; at++) {
        if (app_bytes_equal(text + at, wanted, size)) {
            return 1;
        }
    }

    return 0;
}

/*
 * Reads until the woken line comes, which needs the main thread's write. The
 * line is matched as the bytes come, so it is found wherever reads cut it.
 */
/*
 * A thread waiting to hear of a component's end, of which a boot with no
 * list has none: ending every other process lets it go, with 0, the answer
 * plus one being its exit code.
 */
static unsigned long __stdcall end_waiter(void *unused)
{
    static char name[64];

    (void) unused;

    return call(SYSCALL_INIT_WAIT_END, (unsigned long) name, sizeof(name)) + 1;
}

static unsigned long __stdcall reader(void *unused)
{
    unsigned long wanted = app_strlen(WOKEN_LINE);
    unsigned long matched = 0;

    (void) unused;
    for (;;) {
        char chunk[64];
        unsigned long got = log_read(chunk, sizeof(chunk));

        for (unsigned long i = 0; i < got; i++) {
            if (chunk[i] == WOKEN_LINE[matched]) {
                matched++;
            } else {
                matched = chunk[i] == WOKEN_LINE[0] ? 1 : 0;
            }
            if (matched == wanted) {
                return 1;
            }
        }
    }
}

/* The generation the registry was at when the last snapshot was taken. */
static unsigned long seen_generation;

/* A thread waiting for the registry to change from what it was; its answer is its exit code. */
static unsigned long __stdcall registry_waiter(void *unused)
{
    (void) unused;

    return call(SYSCALL_INIT_REGISTRY_WAIT, seen_generation, 0) + 1;
}

/*
 * The registry's records hold the defaults' txtfile class, and a buffer too
 * short is told the size it needs, its generation the same.
 */
static unsigned long snapshot_held(void)
{
    static char records[16384];
    unsigned long short_generation = 0;
    unsigned long size = call_both(SYSCALL_INIT_REGISTRY_SNAPSHOT, (unsigned long) records,
                                   sizeof(records), &seen_generation);

    return size != 0 && size <= sizeof(records) &&
           contains(records, size, "SOFTWARE\\Classes\\txtfile") &&
           call_both(SYSCALL_INIT_REGISTRY_SNAPSHOT, (unsigned long) records, 8,
                     &short_generation) == size &&
           short_generation == seen_generation && seen_generation != 0;
}

/*
 * A wait answers at once for a generation not the registry's; another waits
 * until a value set changes it; a RegFlushKey makes the next answer at once
 * with bit 31, the generation the same.
 */
static unsigned long registry_wait_held(void)
{
    char records[8];
    unsigned long id;
    unsigned long told = 0;
    void *key = 0;
    void *waiter;
    unsigned long answer;

    /*
     * The key is made before the waiter starts, and the generation read
     * after: the waiter is to see the value's change alone, not the key's,
     * which it could wake for first when its turn comes in between.
     */
    if (RegCreateKeyA(HKEY_CURRENT_USER, "Software\\Calls", &key) != 0 ||
        call_both(SYSCALL_INIT_REGISTRY_SNAPSHOT, (unsigned long) records, sizeof(records),
                  &seen_generation) == 0) {
        return 0;
    }
    if (call(SYSCALL_INIT_REGISTRY_WAIT, seen_generation + 1, 0) != seen_generation) {
        return 0;
    }
    waiter = CreateThread(0, 0, registry_waiter, 0, 0, &id);
    Sleep(100);
    if (waiter == 0 || RegSetValueExA(key, "v", 0, REG_SZ, "1", 2) != 0 ||
        WaitForSingleObject(waiter, WAIT_MS) != WAIT_OBJECT_0 ||
        !GetExitCodeThread(waiter, &told)) {
        return 0;
    }
    CloseHandle(waiter);
    told -= 1;
    if (told == seen_generation || (told & REGISTRY_FLUSH_ASKED) != 0 || RegFlushKey(key) != 0) {
        return 0;
    }
    answer = call(SYSCALL_INIT_REGISTRY_WAIT, told, 0);
    RegCloseKey(key);
    seen_generation = told;

    return answer == (told | REGISTRY_FLUSH_ASKED);
}

static unsigned long start(const char *command_line, PROCESS_INFORMATION *started)
{
    static char line[64];
    STARTUPINFOA startup;
    unsigned long length = app_strlen(command_line);

    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    app_fill(line, 0, sizeof(line));
    for (unsigned long i = 0; i < length && i + 1 < sizeof(line); i++) {
        line[i] = command_line[i];
    }

    return (unsigned long) CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &startup, started);
}

/* A child that makes one of init's calls ends there, refused, or exits 5. */
static unsigned long refused(const char *command_line)
{
    PROCESS_INFORMATION started;
    unsigned long code = 0;

    if (!start(command_line, &started) ||
        WaitForSingleObject(started.hProcess, WAIT_MS) != WAIT_OBJECT_0 ||
        !GetExitCodeProcess(started.hProcess, &code)) {
        return 0;
    }
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);

    return code == ABNORMAL_EXIT;
}

/*
 * A child's line goes out on the serial line as the program's output; the
 * log holds what init wrote after the child ended, and not the child's line.
 */
static unsigned long output_kept_out(void)
{
    static char seen[1024];
    PROCESS_INFORMATION started;
    unsigned long length = 0;
    unsigned long logged = 0;

    if (!start("INIT.EXE /p", &started) ||
        WaitForSingleObject(started.hProcess, WAIT_MS) != WAIT_OBJECT_0) {
        return 0;
    }
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
    log_write(AFTER_CHILD_LINE);
    while (!contains(seen, length, AFTER_CHILD_LINE) && length < sizeof(seen)) {
        length += log_read(seen + length, sizeof(seen) - length);
    }
    logged = contains(seen, length, CHILD_OUTPUT);

    return contains(seen, length, AFTER_CHILD_LINE) && !logged;
}

static unsigned long check_init(void)
{
    static char chunk[200];
    unsigned long failures = 0;
    unsigned long got = 0;
    unsigned long code = 0;
    unsigned long id;
    PROCESS_INFORMATION waiting;

    /* The early ring would have lost the boot's first line by now; the log has not. */
    for (int line = 0; line < FILLER_LINES; line++) {
        log_write("calls: a line more than the boot's early ring holds");
    }

    /* The log from the boot's first line on, a little at a time. */
    while (got < sizeof(BOOT_LINE) - 1) {
        got += log_read(chunk + got, sizeof(BOOT_LINE) - 1 - got);
    }
    if (!app_bytes_equal(chunk, BOOT_LINE, sizeof(BOOT_LINE) - 1)) {
        failures |= FAIL_BOOT_LINE;
    }
    if (log_read(chunk, 4) > 4) {
        failures |= FAIL_SHORT_READ;
    }
    if (log_write("calls: written\r\nnot this") != 1) {
        failures |= FAIL_WRITE;
    }

    void *thread = CreateThread(0, 0, reader, 0, 0, &id);

    Sleep(100);
    log_write(WOKEN_LINE);
    if (thread == 0 || WaitForSingleObject(thread, WAIT_MS) != WAIT_OBJECT_0 ||
        !GetExitCodeThread(thread, &code) || code != 1) {
        failures |= FAIL_WOKEN;
    }
    CloseHandle(thread);

    if (!refused("INIT.EXE /r")) {
        failures |= FAIL_REFUSED_READ;
    }
    if (!refused("INIT.EXE /w")) {
        failures |= FAIL_REFUSED_WRITE;
    }
    if (!refused("INIT.EXE /e")) {
        failures |= FAIL_REFUSED_END;
    }
    if (!refused("INIT.EXE /m")) {
        failures |= FAIL_REFUSED_MOUNT;
    }
    if (!refused("INIT.EXE /u")) {
        failures |= FAIL_REFUSED_UNMOUNT;
    }
    if (!refused("INIT.EXE /n")) {
        failures |= FAIL_REFUSED_WAIT_END;
    }
    if (!refused("INIT.EXE /a")) {
        failures |= FAIL_REFUSED_RESTART;
    }
    if (!refused("INIT.EXE /k")) {
        failures |= FAIL_REFUSED_SNAPSHOT;
    }
    if (!refused("INIT.EXE /g")) {
        failures |= FAIL_REFUSED_REGISTRY_WAIT;
    }
    if (!snapshot_held()) {
        failures |= FAIL_SNAPSHOT;
    }
    if (!registry_wait_held()) {
        failures |= FAIL_REGISTRY_WAIT;
    }
    if (!output_kept_out()) {
        failures |= FAIL_OUTPUT_LOGGED;
    }

    code = 0;
    if (!start("INIT.EXE /s", &waiting)) {
        return failures | FAIL_ENDED;
    }

    void *ends = CreateThread(0, 0, end_waiter, 0, 0, &id);
    void *changes = CreateThread(0, 0, registry_waiter, 0, 0, &id);
    unsigned long told = 0;

    Sleep(100);
    call(SYSCALL_INIT_END_OTHERS, 0, 0);
    if (WaitForSingleObject(waiting.hProcess, WAIT_MS) != WAIT_OBJECT_0 ||
        !GetExitCodeProcess(waiting.hProcess, &code) || code != ABNORMAL_EXIT) {
        failures |= FAIL_ENDED;
    }
    if (ends == 0 || WaitForSingleObject(ends, WAIT_MS) != WAIT_OBJECT_0 ||
        !GetExitCodeThread(ends, &told) || told != 1 ||
        call(SYSCALL_INIT_WAIT_END, (unsigned long) &told, sizeof(told)) != 0) {
        failures |= FAIL_END_WAIT_KEPT;
    }
    told = 0;
    if (changes == 0 || WaitForSingleObject(changes, WAIT_MS) != WAIT_OBJECT_0 ||
        !GetExitCodeThread(changes, &told) || told != 1 ||
        call(SYSCALL_INIT_REGISTRY_WAIT, seen_generation + 1, 0) != 0) {
        failures |= FAIL_REGISTRY_WAIT_KEPT;
    }

    return failures;
}

void mainCRTStartup(void)
{
    static char chunk[16];

    switch (part()) {
    case 'r':
        log_read(chunk, sizeof(chunk));
        ExitProcess(REFUSED_CHILD_EXIT);
    case 'w':
        log_write("calls: a child's line");
        ExitProcess(REFUSED_CHILD_EXIT);
    case 'e':
        call(SYSCALL_INIT_END_OTHERS, 0, 0);
        ExitProcess(REFUSED_CHILD_EXIT);
    case 'm':
        call(SYSCALL_INIT_MOUNT, 'C', 0);
        ExitProcess(REFUSED_CHILD_EXIT);
    case 'u':
        call(SYSCALL_INIT_UNMOUNT, 'C', 0);
        ExitProcess(REFUSED_CHILD_EXIT);
    case 'n':
        call(SYSCALL_INIT_WAIT_END, (unsigned long) chunk, sizeof(chunk));
        ExitProcess(REFUSED_CHILD_EXIT);
    case 'a':
        call(SYSCALL_INIT_RESTART, (unsigned long) "fat", 3);
        ExitProcess(REFUSED_CHILD_EXIT);
    case 'k':
        call(SYSCALL_INIT_REGISTRY_SNAPSHOT, (unsigned long) chunk, sizeof(chunk));
        ExitProcess(REFUSED_CHILD_EXIT);
    case 'g':
        call(SYSCALL_INIT_REGISTRY_WAIT, 0, 0);
        ExitProcess(REFUSED_CHILD_EXIT);
    case 's':
        Sleep(INFINITE);
        ExitProcess(REFUSED_CHILD_EXIT);
    case 'p': {
        unsigned long written;

        WriteFile(GetStdHandle(STD_OUTPUT), CHILD_OUTPUT "\r\n", sizeof(CHILD_OUTPUT) + 1,
                  &written, 0);
        ExitProcess(0);
    }
    default:
        ExitProcess(check_init());
    }
}
