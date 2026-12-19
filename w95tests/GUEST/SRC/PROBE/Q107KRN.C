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
 * KERNEL32's answers that Forever95 builds without a measurement yet. A
 * console program; one entry, Q107KRN:
 *
 *   - qpc: QueryPerformanceFrequency and QueryPerformanceCounter's answers,
 *     with a buffer of NULL and one at 1000h; the counter's progress against
 *     GetTickCount's over a sleep;
 *   - pulse: PulseEvent on a manual-reset event with two waiters, on an
 *     automatic one with two, with no waiter, with a WaitForMultipleObjects
 *     waiter for either and one for both of two objects, with a
 *     MsgWaitForMultipleObjects waiter, and on a handle that is no event;
 *   - drv: GetLogicalDriveStringsA's answers for a buffer at 1000h, of 0, 4,
 *     5 and 100 bytes, and the strings it wrote;
 *   - loc: EnumSystemLocalesA's lists, each name as it is spelt, in order,
 *     for LCID_INSTALLED and LCID_SUPPORTED; how many names a callback that
 *     answers 0 at once is still handed; flags 0, 3 and 4 and no callback;
 *   - lmod: LoadModule of this program with a counted command line and a
 *     show command, the child reporting what it was given; of a program not
 *     there, of WIN.INI, which is no program, and with no parameter block;
 *   - susp: SuspendThread's answers at 126, 127 and 128 suspensions; and a
 *     wait that its object satisfies while its thread is suspended: whether
 *     the object is taken then or only after the resume.
 *
 * Each case's answer and last error are printed. The calls that VC2's 1994
 * headers may lack are taken with GetProcAddress.
 */

#include "PROBEPX.H"

#define Q107K_ID "Q107KRN"
#define Q107K_CHILD "/q107kc"
#define Q107K_SHARE "Q107KSHARE"
#define Q107K_SHARE_LINE 120
#define Q107K_UNSET 0xE0E0E0E0UL
#define Q107K_BAD ((void *) 0x1000)
#define Q107K_LCID_INSTALLED 1UL
#define Q107K_LCID_SUPPORTED 2UL
#define Q107K_NAMES 300

typedef BOOL(WINAPI *Q107KCounter)(LARGE_INTEGER *count);
typedef BOOL(WINAPI *Q107KPulse)(HANDLE event);
typedef DWORD(WINAPI *Q107KDrives)(DWORD length, LPSTR buffer);
typedef BOOL(CALLBACK *Q107KLocaleProc)(LPSTR name);
typedef BOOL(WINAPI *Q107KLocales)(Q107KLocaleProc proc, DWORD flags);
typedef DWORD(WINAPI *Q107KLoadModule)(LPCSTR name, LPVOID block);
typedef DWORD(WINAPI *Q107KSuspend)(HANDLE thread);

/* LOADPARMS32, which the 1994 headers may not have. */
typedef struct
{
    LPSTR environment;
    LPSTR command_line;
    LPVOID show;
    DWORD reserved;
} Q107KLoadParms;

/* What LoadModule's child leaves for its parent. */
typedef struct
{
    DWORD seen;
    DWORD show;
    char line[Q107K_SHARE_LINE];
} Q107KShare;

static Q107KCounter q107k_frequency;
static Q107KCounter q107k_counter;
static Q107KPulse q107k_pulse;
static Q107KDrives q107k_drives;
static Q107KLocales q107k_locales;
static Q107KLoadModule q107k_load_module;
static Q107KSuspend q107k_suspend;
static Q107KShare *q107k_share;
static char q107k_path[MAX_PATH];

static FARPROC q107k_proc(const char *name)
{
    return GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), name);
}

static void q107k_error(void)
{
    probe_hex("e", GetLastError());
}

/* ---- qpc ------------------------------------------------------------------------------ */

static void q107k_count(const char *tag, Q107KCounter call, LARGE_INTEGER *buffer)
{
    BOOL answer = 99;

    SetLastError(Q107K_UNSET);
    if (call != NULL) {
        answer = call(buffer);
    }
    probe_start(tag);
    probe_set("buf", buffer);
    probe_s32("r", answer);
    q107k_error();
    if (answer && buffer != NULL && buffer != Q107K_BAD) {
        probe_hex("lo", buffer->LowPart);
        probe_hex("hi", (DWORD) buffer->HighPart);
    }
    probe_end();
}

static void q107k_qpc_phase(void)
{
    LARGE_INTEGER value;
    LARGE_INTEGER start;
    LARGE_INTEGER end;
    DWORD ticks;
    DWORD back = 0;
    int index;

    probe_phase("qpc");
    q107k_count("freq", q107k_frequency, &value);
    q107k_count("freq_null", q107k_frequency, NULL);
    q107k_count("freq_bad", q107k_frequency, (LARGE_INTEGER *) Q107K_BAD);
    q107k_count("count", q107k_counter, &value);
    q107k_count("count_null", q107k_counter, NULL);
    q107k_count("count_bad", q107k_counter, (LARGE_INTEGER *) Q107K_BAD);
    if (q107k_counter == NULL) {
        return;
    }
    q107k_counter(&start);
    for (index = 0; index < 2000; index++) {
        q107k_counter(&value);
        if (value.HighPart < start.HighPart ||
            (value.HighPart == start.HighPart && value.LowPart < start.LowPart)) {
            back++;
        }
        start = value;
    }
    q107k_counter(&start);
    ticks = GetTickCount();
    Sleep(500);
    q107k_counter(&end);
    ticks = GetTickCount() - ticks;
    probe_start("rate");
    probe_u32("back", back);
    probe_u32("counts", end.LowPart - start.LowPart);
    probe_u32("ms", ticks);
    probe_end();
}

/* ---- pulse ---------------------------------------------------------------------------- */

typedef struct
{
    int kind;
    HANDLE objects[2];
    volatile DWORD answer;
} Q107KWaiter;

#define Q107K_WAIT_ONE 0
#define Q107K_WAIT_ANY 1
#define Q107K_WAIT_ALL 2
#define Q107K_WAIT_MSG 3

static DWORD WINAPI q107k_wait_thread(LPVOID argument)
{
    Q107KWaiter *waiter = (Q107KWaiter *) argument;

    switch (waiter->kind) {
    case Q107K_WAIT_ANY:
        waiter->answer = WaitForMultipleObjects(2, waiter->objects, FALSE, 3000);
        break;
    case Q107K_WAIT_ALL:
        waiter->answer = WaitForMultipleObjects(2, waiter->objects, TRUE, 3000);
        break;
    case Q107K_WAIT_MSG:
        waiter->answer = MsgWaitForMultipleObjects(1, waiter->objects, FALSE, 3000, QS_ALLINPUT);
        break;
    default:
        waiter->answer = WaitForSingleObject(waiter->objects[0], 3000);
        break;
    }
    return 0;
}

static HANDLE q107k_start_waiter(Q107KWaiter *waiter, int kind, HANDLE first, HANDLE second)
{
    DWORD id;

    waiter->kind = kind;
    waiter->objects[0] = first;
    waiter->objects[1] = second;
    waiter->answer = Q107K_UNSET;
    return CreateThread(NULL, 0, q107k_wait_thread, waiter, 0, &id);
}

/* A pulse with the waiters given, then what each was told after a while and the event's state. */
static void q107k_pulse_case(const char *tag, HANDLE event, Q107KWaiter *waiters, int count)
{
    BOOL answer = 99;
    DWORD state;
    int index;

    Sleep(200);
    SetLastError(Q107K_UNSET);
    if (q107k_pulse != NULL) {
        answer = q107k_pulse(event);
    }
    probe_start(tag);
    probe_s32("r", answer);
    q107k_error();
    Sleep(300);
    for (index = 0; index < count; index++) {
        probe_hex(index == 0 ? "w0" : index == 1 ? "w1" : "w2", waiters[index].answer);
    }
    state = WaitForSingleObject(event, 0);
    probe_hex("after", state);
    probe_end();
}

static void q107k_pulse_phase(void)
{
    Q107KWaiter waiters[2];
    HANDLE threads[2];
    HANDLE manual;
    HANDLE automatic;
    HANDLE other;
    BOOL answer = 99;
    int index;

    probe_phase("pulse");
    manual = CreateEventA(NULL, TRUE, FALSE, NULL);
    automatic = CreateEventA(NULL, FALSE, FALSE, NULL);
    other = CreateEventA(NULL, TRUE, TRUE, NULL);

    for (index = 0; index < 2; index++) {
        threads[index] = q107k_start_waiter(&waiters[index], Q107K_WAIT_ONE, manual, NULL);
    }
    q107k_pulse_case("manual_two", manual, waiters, 2);
    WaitForMultipleObjects(2, threads, TRUE, 4000);
    CloseHandle(threads[0]);
    CloseHandle(threads[1]);

    for (index = 0; index < 2; index++) {
        threads[index] = q107k_start_waiter(&waiters[index], Q107K_WAIT_ONE, automatic, NULL);
    }
    q107k_pulse_case("auto_two", automatic, waiters, 2);
    SetEvent(automatic);
    WaitForMultipleObjects(2, threads, TRUE, 4000);
    CloseHandle(threads[0]);
    CloseHandle(threads[1]);

    q107k_pulse_case("none", manual, waiters, 0);

    threads[0] = q107k_start_waiter(&waiters[0], Q107K_WAIT_ANY, other, manual);
    ResetEvent(other);
    q107k_pulse_case("many_any", manual, waiters, 1);
    WaitForSingleObject(threads[0], 4000);
    CloseHandle(threads[0]);

    SetEvent(other);
    threads[0] = q107k_start_waiter(&waiters[0], Q107K_WAIT_ALL, other, manual);
    q107k_pulse_case("many_all", manual, waiters, 1);
    WaitForSingleObject(threads[0], 4000);
    CloseHandle(threads[0]);

    threads[0] = q107k_start_waiter(&waiters[0], Q107K_WAIT_MSG, manual, NULL);
    q107k_pulse_case("msgwait", manual, waiters, 1);
    WaitForSingleObject(threads[0], 4000);
    CloseHandle(threads[0]);

    SetLastError(Q107K_UNSET);
    if (q107k_pulse != NULL) {
        answer = q107k_pulse((HANDLE) 0x1234);
    }
    probe_start("bad");
    probe_s32("r", answer);
    q107k_error();
    probe_end();

    CloseHandle(manual);
    CloseHandle(automatic);
    CloseHandle(other);
}

/* ---- drv ------------------------------------------------------------------------------ */

static void q107k_drives_case(const char *tag, DWORD length, LPSTR buffer)
{
    char shown[64];
    DWORD answer = 0xFFFFFFFFUL;
    DWORD index;

    if (buffer != NULL && buffer != (LPSTR) Q107K_BAD) {
        for (index = 0; index < 100; index++) {
            buffer[index] = 'X';
        }
    }
    SetLastError(Q107K_UNSET);
    if (q107k_drives != NULL) {
        answer = q107k_drives(length, buffer);
    }
    probe_start(tag);
    probe_u32("len", length);
    probe_u32("r", answer);
    q107k_error();
    if (buffer != NULL && buffer != (LPSTR) Q107K_BAD) {
        /* Each byte as it is, a NUL as '|', up to 24. */
        for (index = 0; index < 24 && index < sizeof(shown) - 1; index++) {
            shown[index] = buffer[index] == '\0' ? '|' : buffer[index];
        }
        shown[index] = '\0';
        probe_str("bytes", shown);
    }
    probe_end();
}

static void q107k_drives_phase(void)
{
    static char buffer[100];

    probe_phase("drv");
    q107k_drives_case("bad", 10, (LPSTR) Q107K_BAD);
    q107k_drives_case("zero", 0, NULL);
    q107k_drives_case("four", 4, buffer);
    q107k_drives_case("five", 5, buffer);
    q107k_drives_case("full", 100, buffer);
}

/* ---- loc ------------------------------------------------------------------------------ */

static DWORD q107k_handed;
static DWORD q107k_stop_after;

static BOOL CALLBACK q107k_each_locale(LPSTR name)
{
    q107k_handed++;
    if (q107k_handed <= Q107K_NAMES) {
        probe_start("name");
        probe_u32("i", q107k_handed);
        probe_str("n", name);
        probe_end();
    }
    return q107k_handed < q107k_stop_after;
}

static void q107k_locales_case(const char *tag, Q107KLocaleProc proc, DWORD flags, DWORD stop)
{
    BOOL answer = 99;

    q107k_handed = 0;
    q107k_stop_after = stop;
    SetLastError(Q107K_UNSET);
    if (q107k_locales != NULL) {
        answer = q107k_locales(proc, flags);
    }
    probe_start(tag);
    probe_hex("fl", flags);
    probe_s32("r", answer);
    q107k_error();
    probe_u32("handed", q107k_handed);
    probe_end();
}

static void q107k_locales_phase(void)
{
    probe_phase("loc");
    q107k_locales_case("installed", q107k_each_locale, Q107K_LCID_INSTALLED, 100000UL);
    q107k_locales_case("supported", q107k_each_locale, Q107K_LCID_SUPPORTED, 100000UL);
    q107k_locales_case("stop_first", q107k_each_locale, Q107K_LCID_SUPPORTED, 1);
    q107k_locales_case("flags0", q107k_each_locale, 0, 100000UL);
    q107k_locales_case("flags3", q107k_each_locale, 3, 100000UL);
    q107k_locales_case("flags4", q107k_each_locale, 4, 100000UL);
    q107k_locales_case("noproc", NULL, Q107K_LCID_INSTALLED, 100000UL);
}

/* ---- lmod ----------------------------------------------------------------------------- */

static Q107KShare *q107k_open_share(void)
{
    HANDLE mapping = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0,
                                        sizeof(Q107KShare), Q107K_SHARE);

    if (mapping == NULL) {
        return NULL;
    }
    return (Q107KShare *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Q107KShare));
}

/* The child: its command line and show command, for its parent to print. */
static void q107k_child(void)
{
    STARTUPINFOA startup;
    Q107KShare *share = q107k_open_share();
    const char *line = GetCommandLineA();
    int index;

    if (share == NULL) {
        return;
    }
    GetStartupInfoA(&startup);
    for (index = 0; index < Q107K_SHARE_LINE - 1 && line[index] != '\0'; index++) {
        share->line[index] = line[index];
    }
    share->line[index] = '\0';
    share->show = (startup.dwFlags & STARTF_USESHOWWINDOW) != 0 ? startup.wShowWindow : 0xFFFF;
    share->seen = 1;
}

static void q107k_load_case(const char *tag, LPCSTR name, LPVOID block)
{
    DWORD answer = 0xFFFFFFFFUL;
    int waited;

    if (q107k_share != NULL) {
        probe_zero(q107k_share, sizeof(Q107KShare));
    }
    SetLastError(Q107K_UNSET);
    if (q107k_load_module != NULL) {
        answer = q107k_load_module(name, block);
    }
    probe_start(tag);
    probe_u32("r", answer);
    q107k_error();
    probe_end();
    for (waited = 0; q107k_share != NULL && !q107k_share->seen && waited < 30; waited++) {
        Sleep(100);
    }
    if (q107k_share != NULL && q107k_share->seen) {
        probe_start("child");
        probe_str("cmd", q107k_share->line);
        probe_hex("show", q107k_share->show);
        probe_end();
    }
}

static void q107k_load_phase(void)
{
    static char counted[16];
    static WORD show[2] = {2, SW_SHOWMINNOACTIVE};
    Q107KLoadParms block;
    int length;

    probe_phase("lmod");
    q107k_share = q107k_open_share();
    lstrcpyA(counted + 1, Q107K_CHILD);
    length = lstrlenA(counted + 1);
    counted[0] = (char) length;
    counted[1 + length] = '\r';
    block.environment = NULL;
    block.command_line = counted;
    block.show = show;
    block.reserved = 0;
    q107k_load_case("self", q107k_path, &block);
    q107k_load_case("missing", "C:\\Q107NONE.EXE", &block);
    q107k_load_case("text", "C:\\WINDOWS\\WIN.INI", &block);
}

/* ---- susp ----------------------------------------------------------------------------- */

static HANDLE q107k_event;
static volatile DWORD q107k_waited = Q107K_UNSET;

static DWORD WINAPI q107k_blocked(LPVOID argument)
{
    (void) argument;
    q107k_waited = WaitForSingleObject(q107k_event, 5000);
    return 0;
}

static void q107k_suspend_phase(void)
{
    HANDLE thread;
    DWORD id;
    DWORD answer = 0;
    DWORD state;
    int count;

    probe_phase("susp");
    if (q107k_suspend == NULL) {
        return;
    }
    q107k_event = CreateEventA(NULL, FALSE, FALSE, NULL);
    thread = CreateThread(NULL, 0, q107k_blocked, NULL, 0, &id);
    Sleep(200);
    for (count = 0; count < 128; count++) {
        SetLastError(Q107K_UNSET);
        answer = q107k_suspend(thread);
        if (count >= 125) {
            probe_start("limit");
            probe_u32("call", (DWORD) count + 1);
            probe_hex("r", answer);
            q107k_error();
            probe_end();
        }
    }
    for (count = 0; count < 200; count++) {
        answer = ResumeThread(thread);
        if (answer <= 1 || answer == 0xFFFFFFFFUL) {
            break;
        }
    }

    /* Suspended in its wait, its object set: taken now, or after the resume? */
    q107k_suspend(thread);
    SetEvent(q107k_event);
    Sleep(300);
    state = WaitForSingleObject(q107k_event, 0);
    probe_start("taken");
    probe_hex("look", state);
    probe_hex("waited", q107k_waited);
    probe_end();
    if (state == WAIT_OBJECT_0) {
        SetEvent(q107k_event);
    }
    ResumeThread(thread);
    WaitForSingleObject(thread, 6000);
    probe_start("after_resume");
    probe_hex("waited", q107k_waited);
    probe_end();
    CloseHandle(thread);
    CloseHandle(q107k_event);
}

/* ---- the entry ------------------------------------------------------------------------ */

void w95t_entry(void)
{
    if (probe_has_argument(Q107K_CHILD)) {
        q107k_child();
        return;
    }
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    probe_begin(Q107K_ID);
    probe_env("start");
    GetModuleFileNameA(NULL, q107k_path, MAX_PATH);
    q107k_frequency = (Q107KCounter) q107k_proc("QueryPerformanceFrequency");
    q107k_counter = (Q107KCounter) q107k_proc("QueryPerformanceCounter");
    q107k_pulse = (Q107KPulse) q107k_proc("PulseEvent");
    q107k_drives = (Q107KDrives) q107k_proc("GetLogicalDriveStringsA");
    q107k_locales = (Q107KLocales) q107k_proc("EnumSystemLocalesA");
    q107k_load_module = (Q107KLoadModule) q107k_proc("LoadModule");
    q107k_suspend = (Q107KSuspend) q107k_proc("SuspendThread");
    q107k_qpc_phase();
    q107k_pulse_phase();
    q107k_drives_phase();
    q107k_locales_phase();
    q107k_load_phase();
    q107k_suspend_phase();
    probe_env("end");
    /* Last: Windows 95's LoadModule faulted on a NULL block (M3's DirectX 3 boot), ending
       the probe; a phase line with no case after it is that answer. */
    probe_phase("lmodnull");
    q107k_load_case("noblock", q107k_path, NULL);
    probe_finish();
}
