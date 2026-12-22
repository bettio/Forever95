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
 * KERNEL32's calls that picture viewers, players and their installers of the
 * late nineties ask for and that no earlier probe measured. One program, one
 * entry for each question:
 *
 *   - Q113KRN (/krn), the small ones: affinity masks, GetProcessVersion,
 *     GetStringTypeExA beside GetStringTypeA, ExpandEnvironmentStringsA,
 *     GetSystemTimeAsFileTime, two W calls and one time-zone call, and
 *     CreateFileA's template of -1.
 *   - Q113RES (/res), EnumResourceNamesA: the order, what the callback is
 *     given, a type by name in the other case, and where it stops.
 *   - Q113INI (/ini), a structure in an INI file: the text it becomes, and
 *     what reading answers for another size, a wrong checksum and a wrong
 *     digit.
 *   - Q113THR (/thr), TerminateThread: a thread that runs, sleeps, waits, owns
 *     a mutex or a critical section, is suspended or has ended; itself; the
 *     process's first thread, in a child (/kid).
 *   - Q113THW (/thw), the same for a thread with a window, and for one that
 *     another thread's SendMessage waits for.
 */

#include "PROBE.H"

#define Q113_MARK 0x5A5A5A5AUL
#define Q113_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))
#define Q113_TEXT 96
#define Q113_KIND "Q113KIND"
#define Q113_NO_TEMPLATE ((HANDLE) 0xFFFFFFFFUL)
#define Q113_KILLED 0x77UL
#define Q113_WAIT_MS 2000UL

typedef BOOL(WINAPI *Q113Affinity)(HANDLE, DWORD *, DWORD *);
typedef DWORD(WINAPI *Q113Version)(DWORD);
typedef BOOL(WINAPI *Q113TypesEx)(LCID, DWORD, const char *, int, WORD *);
typedef void(WINAPI *Q113Now)(FILETIME *);
typedef WCHAR *(WINAPI *Q113CopyW)(WCHAR *, const WCHAR *);
typedef BOOL(WINAPI *Q113ZoneTime)(void *, SYSTEMTIME *, SYSTEMTIME *);
typedef BOOL(WINAPI *Q113WriteStruct)(const char *, const char *, void *, UINT, const char *);
typedef BOOL(WINAPI *Q113ReadStruct)(const char *, const char *, void *, UINT, const char *);
typedef DWORD(WINAPI *Q113Expand)(const char *, char *, DWORD);
typedef BOOL(WINAPI *Q113End)(HANDLE, DWORD);

static char q113_directory[MAX_PATH];
static Q113Expand q113_expand_call;
static Q113End q113_end_thread;

static void q113_arm(void)
{
    SetLastError(Q113_MARK);
}

/* Open a line with the answer and the last error, read before anything else can change it. */
static void q113_line(const char *tag, const char *name, DWORD answer)
{
    DWORD error = GetLastError();

    probe_start(tag);
    probe_str("f", name);
    probe_hex("r", answer);
    if (error == Q113_MARK) {
        probe_str("err", "keep");
    } else {
        probe_u32("err", error);
    }
}

static void q113_answer(const char *tag, const char *name, DWORD answer)
{
    q113_line(tag, name, answer);
    probe_end();
}

/* Not every name is in the import libraries this is linked with. */
static FARPROC q113_find(const char *name)
{
    FARPROC found = GetProcAddress(GetModuleHandleA("KERNEL32"), name);

    probe_start("proc");
    probe_str("f", name);
    probe_u32("r", found != NULL);
    probe_end();

    return found;
}

/* Bytes as text: what cannot be seen as '~', so that a buffer left alone shows its '#'. */
static void q113_show(char *out, const char *bytes, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        out[index] = (char) (bytes[index] >= ' ' && bytes[index] < 0x7F ? bytes[index] : '~');
    }
    out[count] = '\0';
}

static void q113_fill(char *bytes, DWORD count, char value)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        bytes[index] = value;
    }
}

static const char *q113_at(const char *name)
{
    static char path[2][MAX_PATH + 16];
    static int turn;

    turn ^= 1;
    lstrcpyA(path[turn], q113_directory);
    lstrcatA(path[turn], name);

    return path[turn];
}

/* ---- /krn ------------------------------------------------------------- */

static void q113_affinity(Q113Affinity call, const char *name, HANDLE process)
{
    DWORD mine = Q113_MARK;
    DWORD machine = Q113_MARK;
    BOOL answer;

    q113_arm();
    answer = call(process, &mine, &machine);
    q113_line("aff", name, (DWORD) answer);
    probe_hex("p", mine);
    probe_hex("s", machine);
    probe_end();
}

static DWORD WINAPI q113_idle_thread(LPVOID argument)
{
    (void) argument;
    Sleep(200);

    return 0;
}

static void q113_affinities(void)
{
    Q113Affinity call = (Q113Affinity) q113_find("GetProcessAffinityMask");
    HANDLE own = OpenProcess(PROCESS_ALL_ACCESS, FALSE, GetCurrentProcessId());
    HANDLE event = CreateEventA(NULL, FALSE, FALSE, NULL);
    DWORD tid;
    HANDLE thread = CreateThread(NULL, 0, q113_idle_thread, NULL, 0, &tid);

    if (call != NULL) {
        q113_affinity(call, "self", GetCurrentProcess());
        q113_affinity(call, "opened", own);
        q113_affinity(call, "zero", NULL);
        q113_affinity(call, "bad", (HANDLE) 0x1234);
        q113_affinity(call, "event", event);
        q113_affinity(call, "thread", thread);
    }
    WaitForSingleObject(thread, INFINITE);
    CloseHandle(thread);
    CloseHandle(event);
    CloseHandle(own);
}

/* The subsystem version in this program's own header, which GetProcessVersion may answer. */
static DWORD q113_own_version(void)
{
    const BYTE *image = (const BYTE *) GetModuleHandleA(NULL);
    const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *) image;
    const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *) (image + dos->e_lfanew);

    return MAKELONG(nt->OptionalHeader.MinorSubsystemVersion,
                    nt->OptionalHeader.MajorSubsystemVersion);
}

static void q113_versions(void)
{
    Q113Version call = (Q113Version) q113_find("GetProcessVersion");
    DWORD answer;

    probe_start("hdr");
    probe_hex("ver", q113_own_version());
    probe_end();
    if (call == NULL) {
        return;
    }
    q113_arm();
    answer = call(0);
    q113_answer("ver", "zero", answer);
    q113_arm();
    answer = call(GetCurrentProcessId());
    q113_answer("ver", "own", answer);
    q113_arm();
    answer = call(0x1234);
    q113_answer("ver", "bad", answer);
    q113_arm();
    answer = call(GetCurrentThreadId());
    q113_answer("ver", "tid", answer);
}

static void q113_types(Q113TypesEx call, const char *name, LCID locale, DWORD kind, int length)
{
    static const char text[9] = {'a', 'Z', '1', ' ', '\t', (char) 0xE9, (char) 0x80, (char) 0xFF, 0};
    WORD plain[10];
    WORD extended[10];
    BOOL first;
    BOOL second;
    DWORD first_error;
    DWORD index;
    DWORD same = 0;
    DWORD touched = 0;

    for (index = 0; index < 10; index++) {
        plain[index] = 0x5A5A;
        extended[index] = 0x5A5A;
    }
    q113_arm();
    first = GetStringTypeA(locale, kind, text, length, plain);
    first_error = GetLastError();
    q113_arm();
    second = call(locale, kind, text, length, extended);
    q113_line("typ", name, (DWORD) second);
    for (index = 0; index < 10; index++) {
        same += plain[index] == extended[index];
        touched += extended[index] != 0x5A5A;
    }
    probe_u32("n", touched);
    probe_u32("same", same);
    probe_u32("a", (DWORD) first);
    probe_u32("aerr", first_error == Q113_MARK ? 0xFFFFUL : first_error);
    probe_end();
}

static void q113_string_types(void)
{
    Q113TypesEx call = (Q113TypesEx) q113_find("GetStringTypeExA");
    char shared[8];
    BOOL answer;

    if (call == NULL) {
        return;
    }
    q113_types(call, "ctype1", LOCALE_USER_DEFAULT, 1, 8);
    q113_types(call, "ctype2", LOCALE_USER_DEFAULT, 2, 8);
    q113_types(call, "ctype3", LOCALE_USER_DEFAULT, 4, 8);
    q113_types(call, "to_nul", LOCALE_USER_DEFAULT, 1, -1);
    q113_types(call, "us", 0x0409, 1, 8);
    q113_types(call, "neutral", 0, 1, 8);
    q113_types(call, "system", LOCALE_SYSTEM_DEFAULT, 1, 8);
    q113_types(call, "no_locale", 0x1234, 1, 8);
    q113_types(call, "type0", LOCALE_USER_DEFAULT, 0, 8);
    q113_types(call, "type3", LOCALE_USER_DEFAULT, 3, 8);
    q113_types(call, "type8", LOCALE_USER_DEFAULT, 8, 8);
    q113_types(call, "none", LOCALE_USER_DEFAULT, 1, 0);
    lstrcpyA(shared, "ab");
    q113_arm();
    answer = call(LOCALE_USER_DEFAULT, 1, shared, 2, (WORD *) shared);
    q113_answer("typ", "in_place", (DWORD) answer);
}

static void q113_expand(const char *name, const char *text, DWORD size)
{
    char out[Q113_TEXT];
    char seen[32];
    DWORD answer;

    q113_fill(out, sizeof(out), '#');
    q113_arm();
    answer = q113_expand_call(text, size != 0 ? out : NULL, size);
    q113_line("exp", name, answer);
    q113_show(seen, out, 24);
    probe_str("out", seen);
    probe_end();
}

static void q113_expansions(void)
{
    q113_expand_call = (Q113Expand) q113_find("ExpandEnvironmentStringsA");
    if (q113_expand_call == NULL) {
        return;
    }
    SetEnvironmentVariableA("Q113A", "alpha");
    SetEnvironmentVariableA("Q113N", "<%Q113A%>");
    q113_expand("plain", "abc", 64);
    q113_expand("one", "%Q113A%", 64);
    q113_expand("lower", "%q113a%", 64);
    q113_expand("inside", "x%Q113A%y", 64);
    q113_expand("two", "%Q113A%%Q113A%", 64);
    q113_expand("nested", "%Q113N%", 64);
    q113_expand("unknown", "x%NOPE113%y", 64);
    q113_expand("percent", "%", 64);
    q113_expand("percents", "%%", 64);
    q113_expand("doubled", "%%Q113A%%", 64);
    q113_expand("last", "50%", 64);
    q113_expand("open", "%Q113A", 64);
    q113_expand("unknown_open", "%NOPE%Q113A%", 64);
    q113_expand("empty", "", 64);
    q113_expand("exact", "x%Q113A%y", 8);
    q113_expand("short1", "x%Q113A%y", 7);
    q113_expand("short5", "x%Q113A%y", 3);
    q113_expand("size1", "x%Q113A%y", 1);
    q113_expand("plain_short", "abcdef", 4);
    q113_expand("size0", "x%Q113A%y", 0);
}

/* The clock's step as the two calls show it, and whether they agree to two seconds. */
static void q113_clock(void)
{
    Q113Now call = (Q113Now) q113_find("GetSystemTimeAsFileTime");
    SYSTEMTIME system;
    SYSTEMTIME parts;
    FILETIME from_parts;
    FILETIME now;
    FILETIME back;
    FILETIME next;
    DWORD turns = 0;

    if (call == NULL) {
        return;
    }
    GetSystemTime(&system);
    SystemTimeToFileTime(&system, &from_parts);
    q113_arm();
    call(&now);
    q113_line("now", "as_filetime", 0);
    probe_u32("near", now.dwLowDateTime - from_parts.dwLowDateTime < 20000000UL);
    FileTimeToSystemTime(&now, &parts);
    SystemTimeToFileTime(&parts, &back);
    probe_u32("below_ms", now.dwLowDateTime - back.dwLowDateTime);
    probe_end();
    call(&now);
    do {
        call(&next);
        turns++;
    } while (next.dwLowDateTime == now.dwLowDateTime && turns < 5000000UL);
    now = next;
    do {
        call(&next);
    } while (next.dwLowDateTime == now.dwLowDateTime);
    probe_start("step");
    probe_u32("us", (next.dwLowDateTime - now.dwLowDateTime) / 10);
    probe_end();
}

static void q113_stubs(void)
{
    Q113CopyW copy = (Q113CopyW) q113_find("lstrcpyW");
    Q113ZoneTime zone = (Q113ZoneTime) q113_find("SystemTimeToTzSpecificLocalTime");
    WCHAR text[4];
    SYSTEMTIME utc;
    SYSTEMTIME local;

    if (copy != NULL) {
        DWORD answer;

        text[0] = 'q';
        text[1] = 0;
        q113_arm();
        answer = (DWORD) copy(text, L"ab");
        q113_line("stub", "lstrcpyW", answer == (DWORD) text ? 1 : answer);
        probe_u32("changed", text[0] != 'q');
        probe_end();
    }
    if (zone != NULL) {
        DWORD answer;

        GetSystemTime(&utc);
        probe_zero(&local, sizeof(local));
        q113_arm();
        answer = (DWORD) zone(NULL, &utc, &local);
        q113_line("stub", "zone_time", answer);
        probe_u32("changed", local.wYear != 0);
        probe_end();
    }
}

static void q113_template(const char *name, const char *path, DWORD access, DWORD how,
                          HANDLE template_file)
{
    HANDLE file;

    q113_arm();
    file = CreateFileA(path, access, 0, NULL, how, FILE_ATTRIBUTE_NORMAL, template_file);
    q113_answer("tpl", name, file != INVALID_HANDLE_VALUE);
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
}

static void q113_templates(void)
{
    const char *path = q113_at("Q113T.TMP");

    DeleteFileA(path);
    q113_template("new", path, GENERIC_WRITE, CREATE_NEW, Q113_NO_TEMPLATE);
    q113_template("always", path, GENERIC_WRITE, CREATE_ALWAYS, Q113_NO_TEMPLATE);
    q113_template("open", path, GENERIC_READ, OPEN_EXISTING, Q113_NO_TEMPLATE);
    q113_template("open_minus2", path, GENERIC_READ, OPEN_EXISTING, (HANDLE) 0xFFFFFFFEUL);
    q113_template("nul", "NUL", GENERIC_WRITE, OPEN_EXISTING, Q113_NO_TEMPLATE);
    DeleteFileA(path);
}

static void q113_krn_entry(void)
{
    probe_phase("affinity");
    q113_affinities();
    probe_phase("version");
    q113_versions();
    probe_phase("types");
    q113_string_types();
    probe_phase("expand");
    q113_expansions();
    probe_phase("clock");
    q113_clock();
    probe_phase("stubs");
    q113_stubs();
    probe_phase("template");
    q113_templates();
}

/* ---- /res ------------------------------------------------------------- */

typedef struct Q113Names
{
    DWORD count;
    DWORD stop_at;
    HMODULE module;
    const char *type;
} Q113Names;

static const char *q113_name_text(const char *name, char *room)
{
    if (HIWORD((DWORD) name) == 0) {
        wsprintfA(room, "#%lu", (DWORD) name);
        return room;
    }

    return name;
}

static BOOL CALLBACK q113_name_proc(HMODULE module, LPCSTR type, LPSTR name, LONG parameter)
{
    Q113Names *names = (Q113Names *) parameter;
    char room[16];

    names->count++;
    probe_start("name");
    probe_str("n", q113_name_text(name, room));
    probe_u32("mod", module == names->module);
    probe_u32("type", type == names->type);
    probe_u32("text", HIWORD((DWORD) type) != 0 && lstrcmpA(type, Q113_KIND) == 0);
    probe_end();

    return names->stop_at == 0 || names->count < names->stop_at;
}

static void q113_names(const char *label, HMODULE module, const char *type, DWORD stop_at)
{
    Q113Names names;
    BOOL answer;

    names.count = 0;
    names.stop_at = stop_at;
    names.module = module;
    names.type = type;
    q113_arm();
    answer = EnumResourceNamesA(module, type, (ENUMRESNAMEPROC) q113_name_proc, (LONG) &names);
    q113_line("enum", label, (DWORD) answer);
    probe_u32("n", names.count);
    probe_end();
}

static void q113_res_entry(void)
{
    HMODULE self = GetModuleHandleA(NULL);

    probe_phase("own");
    q113_names("null", NULL, Q113_KIND, 0);
    q113_names("module", self, Q113_KIND, 0);
    q113_names("lower", self, "q113kind", 0);
    q113_names("rcdata", self, RT_RCDATA, 0);
    q113_names("hash", self, "#10", 0);
    probe_phase("stop");
    q113_names("first", self, Q113_KIND, 1);
    q113_names("second", self, Q113_KIND, 2);
    probe_phase("absent");
    q113_names("no_name", self, "Q113NONE", 0);
    q113_names("no_id", self, MAKEINTRESOURCE(77), 0);
    probe_phase("system");
    q113_names("kernel_version", GetModuleHandleA("KERNEL32"), MAKEINTRESOURCE(16), 0);
    probe_phase("module");
    q113_names("no_module", (HMODULE) 0x00010000UL, RT_RCDATA, 0);
}

/* ---- /ini ------------------------------------------------------------- */

static Q113WriteStruct q113_write_struct;
static Q113ReadStruct q113_read_struct;

/* A line for every line of the file, so that where each key went shows. */
static void q113_file_lines(const char *label, const char *path)
{
    static char bytes[2048];
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD got = 0;
    DWORD start = 0;
    DWORD index;
    DWORD row = 0;

    if (file == INVALID_HANDLE_VALUE) {
        probe_start("file");
        probe_str("f", label);
        probe_str("t", "none");
        probe_end();
        return;
    }
    ReadFile(file, bytes, sizeof(bytes) - 1, &got, NULL);
    CloseHandle(file);
    bytes[got] = '\n';
    for (index = 0; index <= got; index++) {
        if (bytes[index] != '\n') {
            continue;
        }
        if (index > start) {
            char seen[72];
            DWORD count = index - start < 70 ? index - start : 70;

            q113_show(seen, bytes + start, count);
            probe_start("file");
            probe_str("f", label);
            probe_u32("row", row);
            probe_str("t", seen);
            probe_end();
        }
        row++;
        start = index + 1;
    }
}

static void q113_write(const char *label, const char *section, const char *key, void *data,
                       UINT size, const char *path)
{
    BOOL answer;

    q113_arm();
    answer = q113_write_struct(section, key, data, size, path);
    q113_answer("wps", label, (DWORD) answer);
}

static void q113_read(const char *label, const char *section, const char *key, UINT size,
                      const char *path)
{
    BYTE out[16];
    char text[40];
    BOOL answer;
    DWORD index;

    q113_fill((char *) out, sizeof(out), (char) 0xAA);
    q113_arm();
    answer = q113_read_struct(section, key, out, size, path);
    q113_line("gps", label, (DWORD) answer);
    for (index = 0; index < 8; index++) {
        wsprintfA(text + 2 * index, "%02X", out[index]);
    }
    probe_str("out", text);
    probe_end();
}

static void q113_put(const char *key, const char *text, const char *path)
{
    WritePrivateProfileStringA("raw", key, text, path);
}

static void q113_ini_entry(void)
{
    static BYTE five[5] = {0x00, 0x7F, 0x80, 0xFF, 0x1A};
    static BYTE long_data[300];
    static BYTE long_back[300];
    const char *path = q113_at("Q113S.INI");
    DWORD index;
    DWORD same = 0;
    BOOL answer;

    q113_write_struct = (Q113WriteStruct) q113_find("WritePrivateProfileStructA");
    q113_read_struct = (Q113ReadStruct) q113_find("GetPrivateProfileStructA");
    if (q113_write_struct == NULL || q113_read_struct == NULL) {
        return;
    }
    DeleteFileA(path);
    probe_phase("write");
    q113_write("five", "s", "five", five, 5, path);
    q113_write("none", "s", "none", five, 0, path);
    q113_write("null", "s", "null", NULL, 5, path);
    q113_write("null0", "s", "null0", NULL, 0, path);
    q113_file_lines("written", path);
    probe_phase("read");
    q113_read("five", "s", "five", 5, path);
    q113_read("less", "s", "five", 4, path);
    q113_read("more", "s", "five", 6, path);
    q113_read("zero", "s", "five", 0, path);
    q113_read("none", "s", "none", 0, path);
    q113_read("none1", "s", "none", 1, path);
    q113_read("no_key", "s", "nokey", 5, path);
    q113_read("no_section", "t", "five", 5, path);
    q113_read("no_file", "s", "five", 5, q113_at("Q113N.INI"));
    probe_phase("raw");
    /* 01 + 02 = 03, then the same with a wrong sum, small letters, spaces, a stray digit. */
    q113_put("good", "010203", path);
    q113_put("sum", "010204", path);
    q113_put("wide", "FFFFFE", path);
    q113_put("small", "ffff" "fe", path);
    q113_put("odd", "0102030", path);
    q113_put("letters", "01G203", path);
    q113_put("quoted", "\"010203\"", path);
    q113_put("spaces", "01 02 03", path);
    q113_put("empty", "", path);
    q113_read("good", "raw", "good", 2, path);
    q113_read("sum", "raw", "sum", 2, path);
    q113_read("wide", "raw", "wide", 2, path);
    q113_read("small", "raw", "small", 2, path);
    q113_read("odd", "raw", "odd", 2, path);
    q113_read("letters", "raw", "letters", 2, path);
    q113_read("quoted", "raw", "quoted", 2, path);
    q113_read("spaces", "raw", "spaces", 2, path);
    q113_read("empty", "raw", "empty", 0, path);
    q113_read("empty2", "raw", "empty", 2, path);
    probe_phase("long");
    for (index = 0; index < sizeof(long_data); index++) {
        long_data[index] = (BYTE) (index * 7 + 1);
    }
    q113_write("long", "s", "long", long_data, sizeof(long_data), path);
    q113_arm();
    answer = q113_read_struct("s", "long", long_back, sizeof(long_back), path);
    q113_line("gps", "long", (DWORD) answer);
    for (index = 0; index < sizeof(long_data); index++) {
        same += long_data[index] == long_back[index];
    }
    probe_u32("same", same);
    probe_end();
    probe_phase("delete");
    q113_write("key", "s", "five", NULL, 0, path);
    q113_write("section", "raw", NULL, NULL, 0, path);
    q113_write("section_data", "s", NULL, five, 5, path);
    q113_file_lines("after", path);
    DeleteFileA(path);
}

/* ---- /thr ------------------------------------------------------------- */

typedef enum
{
    Q113Spin,
    Q113Sleep,
    Q113Wait,
    Q113Mutex,
    Q113Section,
    Q113Returned,
    Q113Self,
    Q113Watch
} q113_job_t;

typedef struct Q113Worker
{
    q113_job_t job;
    HANDLE ready;
    HANDLE object;
    HANDLE watched;
    CRITICAL_SECTION section;
    volatile DWORD turns;
    volatile DWORD answer;
    void *stack;
} Q113Worker;

static DWORD WINAPI q113_work(LPVOID argument)
{
    Q113Worker *worker = (Q113Worker *) argument;
    DWORD here = 0;

    worker->stack = &here;
    switch (worker->job) {
    case Q113Mutex:
        WaitForSingleObject(worker->object, INFINITE);
        break;
    case Q113Section:
        EnterCriticalSection(&worker->section);
        EnterCriticalSection(&worker->section);
        break;
    default:
        break;
    }
    SetEvent(worker->ready);
    switch (worker->job) {
    case Q113Spin:
        for (;;) {
            worker->turns++;
        }
    case Q113Wait:
        worker->answer = WaitForSingleObject(worker->object, INFINITE);
        return 3;
    case Q113Returned:
        return 7;
    case Q113Self:
        worker->answer = (DWORD) q113_end_thread(GetCurrentThread(), 11);
        return 12;
    case Q113Watch:
        worker->answer = WaitForSingleObject(worker->watched, Q113_WAIT_MS);
        return 0;
    default:
        Sleep(INFINITE);
        return 4;
    }
}

static HANDLE q113_start_worker(Q113Worker *worker, q113_job_t job, HANDLE object, DWORD flags)
{
    DWORD tid;
    HANDLE thread;

    probe_zero(worker, sizeof(*worker));
    worker->job = job;
    worker->object = object;
    worker->answer = Q113_MARK;
    worker->ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    InitializeCriticalSection(&worker->section);
    thread = CreateThread(NULL, 0, q113_work, worker, flags, &tid);
    if ((flags & CREATE_SUSPENDED) == 0) {
        WaitForSingleObject(worker->ready, Q113_WAIT_MS);
        Sleep(50);
    }

    return thread;
}

static void q113_state(const char *name, const void *address)
{
    MEMORY_BASIC_INFORMATION memory;

    probe_zero(&memory, sizeof(memory));
    VirtualQuery((void *) address, &memory, sizeof(memory));
    probe_start("stk");
    probe_str("f", name);
    probe_hex("state", memory.State);
    probe_end();
}

/* End the thread, then say when its handle is signalled and with what code. */
static void q113_kill(const char *name, HANDLE thread, DWORD code)
{
    DWORD exit_code = Q113_MARK;
    DWORD at_once;
    DWORD later;
    BOOL answer;

    q113_arm();
    answer = q113_end_thread(thread, code);
    q113_line("kill", name, (DWORD) answer);
    at_once = WaitForSingleObject(thread, 0);
    later = WaitForSingleObject(thread, Q113_WAIT_MS);
    GetExitCodeThread(thread, &exit_code);
    probe_hex("now", at_once);
    probe_hex("then", later);
    probe_hex("code", exit_code);
    probe_end();
}

static void q113_refused(const char *name, HANDLE handle)
{
    BOOL answer;

    q113_arm();
    answer = q113_end_thread(handle, Q113_KILLED);
    q113_answer("kill", name, (DWORD) answer);
}

static void q113_thr_kid(const char *command, const char *name)
{
    PROCESS_INFORMATION child;
    DWORD code = Q113_MARK;
    DWORD waited;

    if (!probe_spawn_self(command, &child)) {
        q113_answer("kid", name, 0);
        return;
    }
    waited = WaitForSingleObject(child.hProcess, 10000);
    GetExitCodeProcess(child.hProcess, &code);
    probe_start("kid");
    probe_str("f", name);
    probe_hex("wait", waited);
    probe_hex("code", code);
    GetExitCodeThread(child.hThread, &code);
    probe_hex("tcode", code);
    probe_end();
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
}

static void q113_thr_entry(void)
{
    static Q113Worker worker;
    static Q113Worker watcher;
    HANDLE event = CreateEventA(NULL, FALSE, FALSE, NULL);
    HANDLE mutex = CreateMutexA(NULL, FALSE, NULL);
    HANDLE thread;
    HANDLE watch;
    DWORD turns;

    q113_end_thread = (Q113End) q113_find("TerminateThread");
    if (q113_end_thread == NULL) {
        return;
    }
    probe_phase("run");
    thread = q113_start_worker(&worker, Q113Spin, NULL, 0);
    q113_state("before", worker.stack);
    q113_kill("spin", thread, Q113_KILLED);
    turns = worker.turns;
    Sleep(50);
    probe_start("spin");
    probe_u32("ran", turns != 0);
    probe_u32("stopped", turns == worker.turns);
    probe_end();
    q113_state("after", worker.stack);
    q113_kill("again", thread, 0x78);
    CloseHandle(thread);

    thread = q113_start_worker(&worker, Q113Sleep, NULL, 0);
    q113_kill("sleep", thread, 0);
    CloseHandle(thread);

    probe_phase("wait");
    thread = q113_start_worker(&worker, Q113Wait, event, 0);
    q113_kill("wait", thread, STILL_ACTIVE);
    CloseHandle(thread);
    SetEvent(event);
    probe_start("left");
    probe_str("f", "event");
    probe_hex("w", WaitForSingleObject(event, 0));
    probe_end();

    probe_phase("own");
    thread = q113_start_worker(&worker, Q113Mutex, mutex, 0);
    q113_kill("mutex", thread, Q113_KILLED);
    CloseHandle(thread);
    probe_start("left");
    probe_str("f", "mutex");
    probe_hex("w", WaitForSingleObject(mutex, 0));
    probe_hex("w2", WaitForSingleObject(mutex, 0));
    probe_end();
    thread = q113_start_worker(&worker, Q113Section, NULL, 0);
    q113_kill("section", thread, Q113_KILLED);
    CloseHandle(thread);
    probe_start("left");
    probe_str("f", "section");
    probe_s32("lock", worker.section.LockCount);
    probe_s32("recursion", worker.section.RecursionCount);
    probe_u32("owner", worker.section.OwningThread != NULL);
    probe_end();

    probe_phase("ended");
    thread = q113_start_worker(&worker, Q113Returned, NULL, 0);
    WaitForSingleObject(thread, Q113_WAIT_MS);
    q113_kill("returned", thread, Q113_KILLED);
    CloseHandle(thread);
    thread = q113_start_worker(&worker, Q113Self, NULL, 0);
    WaitForSingleObject(thread, Q113_WAIT_MS);
    GetExitCodeThread(thread, &turns);
    probe_start("self");
    probe_hex("code", turns);
    probe_u32("back", worker.answer != Q113_MARK);
    probe_end();
    CloseHandle(thread);
    thread = q113_start_worker(&worker, Q113Sleep, NULL, CREATE_SUSPENDED);
    q113_kill("suspended", thread, Q113_KILLED);
    probe_start("resume");
    probe_hex("r", ResumeThread(thread));
    probe_end();
    CloseHandle(thread);

    probe_phase("watched");
    thread = q113_start_worker(&worker, Q113Sleep, NULL, 0);
    probe_zero(&watcher, sizeof(watcher));
    watcher.job = Q113Watch;
    watcher.watched = thread;
    watcher.answer = Q113_MARK;
    watcher.ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    watch = CreateThread(NULL, 0, q113_work, &watcher, 0, &turns);
    WaitForSingleObject(watcher.ready, Q113_WAIT_MS);
    Sleep(50);
    q113_kill("watched", thread, Q113_KILLED);
    WaitForSingleObject(watch, Q113_WAIT_MS);
    probe_start("watch");
    probe_hex("w", watcher.answer);
    probe_end();
    CloseHandle(watch);
    CloseHandle(thread);

    probe_phase("handles");
    q113_refused("zero", NULL);
    q113_refused("bad", (HANDLE) 0x1234);
    q113_refused("event", event);
    probe_phase("first");
    q113_thr_kid("/kid", "first_thread");
    CloseHandle(event);
    CloseHandle(mutex);
}

static HANDLE q113_first_thread;

static DWORD WINAPI q113_kid_work(LPVOID argument)
{
    (void) argument;
    Sleep(100);
    q113_end_thread(q113_first_thread, 5);
    Sleep(200);

    return 6;
}

/* The process's first thread, ended by its second, which then returns. It writes nothing. */
static void q113_kid_entry(void)
{
    DWORD tid;

    q113_end_thread =
        (Q113End) GetProcAddress(GetModuleHandleA("KERNEL32"), "TerminateThread");
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(),
                    &q113_first_thread, 0, FALSE, DUPLICATE_SAME_ACCESS);
    CreateThread(NULL, 0, q113_kid_work, NULL, 0, &tid);
    Sleep(INFINITE);
}

/* ---- /thw ------------------------------------------------------------- */

typedef struct Q113Pump
{
    HANDLE ready;
    BOOL pump;
    volatile HWND window;
    volatile DWORD destroyed;
    volatile DWORD messages;
    volatile DWORD answer;
    volatile DWORD error;
    volatile DWORD done;
} Q113Pump;

static Q113Pump q113_pumps[2];

static LRESULT CALLBACK q113_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    int index = window == q113_pumps[1].window;

    q113_pumps[index].messages++;
    if (message == WM_DESTROY || message == WM_NCDESTROY) {
        q113_pumps[index].destroyed++;
    }
    if (message == WM_USER) {
        return 0x1234;
    }

    return DefWindowProcA(window, message, wparam, lparam);
}

static DWORD WINAPI q113_pump_work(LPVOID argument)
{
    Q113Pump *pump = (Q113Pump *) argument;
    MSG message;

    pump->window = CreateWindowExA(0, "W95T_Q113", "Q113 thread", WS_OVERLAPPEDWINDOW, 40, 40, 160,
                                   120, NULL, NULL, GetModuleHandleA(NULL), NULL);
    ShowWindow(pump->window, SW_SHOWNOACTIVATE);
    UpdateWindow(pump->window);
    SetEvent(pump->ready);
    if (!pump->pump) {
        Sleep(INFINITE);
    }
    while (GetMessageA(&message, NULL, 0, 0)) {
        DispatchMessageA(&message);
    }

    return 0;
}

static DWORD WINAPI q113_sender_work(LPVOID argument)
{
    Q113Pump *pump = (Q113Pump *) argument;

    q113_arm();
    pump->answer = (DWORD) SendMessageA(pump->window, WM_USER, 0, 0);
    pump->error = GetLastError();
    pump->done = 1;

    return 0;
}

static void q113_window_left(const char *name, const Q113Pump *pump)
{
    DWORD pid = Q113_MARK;
    DWORD tid;

    q113_arm();
    tid = GetWindowThreadProcessId(pump->window, &pid);
    probe_start("win");
    probe_str("f", name);
    probe_u32("is", IsWindow(pump->window) != 0);
    probe_u32("shown", IsWindowVisible(pump->window) != 0);
    probe_u32("tid", tid != 0);
    probe_u32("found", FindWindowA("W95T_Q113", NULL) != NULL);
    probe_u32("destroyed", pump->destroyed);
    probe_end();
}

static void q113_thw_entry(void)
{
    WNDCLASSA wc;
    HANDLE thread;
    HANDLE sender;
    DWORD tid;
    DWORD start;
    int index;

    q113_end_thread = (Q113End) q113_find("TerminateThread");
    if (q113_end_thread == NULL) {
        return;
    }
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q113_window_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = "W95T_Q113";
    RegisterClassA(&wc);
    for (index = 0; index < 2; index++) {
        Q113Pump *pump = &q113_pumps[index];

        probe_phase(index == 0 ? "pumping" : "busy");
        pump->ready = CreateEventA(NULL, TRUE, FALSE, NULL);
        pump->pump = index == 0;
        thread = CreateThread(NULL, 0, q113_pump_work, pump, 0, &tid);
        WaitForSingleObject(pump->ready, Q113_WAIT_MS);
        Sleep(200);
        q113_window_left("before", pump);
        sender = NULL;
        if (index == 1) {
            sender = CreateThread(NULL, 0, q113_sender_work, pump, 0, &tid);
            Sleep(200);
            probe_start("send");
            probe_u32("done", pump->done);
            probe_end();
        }
        q113_kill(index == 0 ? "pumping" : "busy", thread, Q113_KILLED);
        q113_window_left("after", pump);
        if (sender != NULL) {
            start = GetTickCount();
            tid = WaitForSingleObject(sender, 5000);
            probe_start("send");
            probe_u32("done", pump->done);
            probe_hex("w", tid);
            probe_hex("r", pump->answer);
            probe_hex("err", pump->error);
            probe_u32("quick", GetTickCount() - start < 1000);
            probe_end();
        }
        Sleep(200);
        q113_window_left("later", pump);
    }
}

void w95t_entry(void)
{
    const char *id = "Q113KRN";
    DWORD length;

    if (probe_has_argument("/kid")) {
        q113_kid_entry();
    }
    if (probe_has_argument("/res")) {
        id = "Q113RES";
    } else if (probe_has_argument("/ini")) {
        id = "Q113INI";
    } else if (probe_has_argument("/thr")) {
        id = "Q113THR";
    } else if (probe_has_argument("/thw")) {
        id = "Q113THW";
    }
    probe_begin(id);
    probe_no_fault_box();
    length = GetTempPathA(MAX_PATH, q113_directory);
    if (length == 0 || length >= MAX_PATH) {
        q113_directory[0] = '\0';
    }
    if (probe_has_argument("/res")) {
        q113_res_entry();
    } else if (probe_has_argument("/ini")) {
        q113_ini_entry();
    } else if (probe_has_argument("/thr")) {
        q113_thr_entry();
    } else if (probe_has_argument("/thw")) {
        q113_thw_entry();
    } else {
        q113_krn_entry();
    }
    probe_finish();
}
