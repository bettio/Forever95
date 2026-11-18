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
 * ShellExecuteA's answers: what it gives back, what the program it starts is
 * handed, and which failures it names.
 *
 * A console program. It makes a file class of its own for the extension
 * ".q79" (HKEY_CLASSES_ROOT\.q79 = "Q79File", whose shell\open\command names
 * Q79GUI.EXE /q79twin %1), and documents in C:\W95T\TMP\Q79; the class and
 * the directory are removed in every outcome, before the verdict. Q79GUI.EXE
 * is this program linked for the Windows subsystem. Started with /q79twin, it
 * opens no window and prints nothing: it writes its command line, its length,
 * its current directory and its STARTUPINFOA's show fields into the shared
 * block Q79SHARE and ends. ShellExecuteA gives back no process, so the probe
 * waits for that block, 5 s at most.
 *
 * Each case calls ShellExecuteA, taken from SHELL32.DLL by name, with no
 * window and SW_SHOWNORMAL: the twin with parameters, with no verb, with
 * a command line past 128 bytes, in a directory that is there and one that
 * is not, by its bare name with and without a directory; a missing program,
 * a missing directory, a missing document, a file no class takes, a verb the
 * class lacks; and documents of the class with short and long names. Windows
 * 95 may answer some of these with a box, so a watchdog thread closes every
 * new dialog box and says which case it came in; this entry runs after every
 * other.
 *
 * A successful answer's value is the machine's and goes on a line of its
 * own. The twin's lines print its path as "$" and the work directory as "@".
 * Any process started without /q79twin while the probe runs ends at once
 * (Q79DEPTH), so a command that loses its words cannot start the probe again.
 * With /q79time each phase also prints the milliseconds since the start.
 */

#include "PROBE.H"

#define Q79_ID "Q79SHEX"
#define Q79_TWIN "/q79twin"
#define Q79_TIME "/q79time"
#define Q79_TMP "C:\\W95T\\TMP"
#define Q79_WORK "C:\\W95T\\TMP\\Q79"
#define Q79_SENTINEL 0x7979UL
#define Q79_SHARE "Q79SHARE"
#define Q79_DEPTH "Q79DEPTH"
#define Q79_WAIT_MS 5000
#define Q79_FAIL_WAIT_MS 300
#define Q79_CODE 0x79000000UL
#define Q79_TEXT 600
#define Q79_CLASS "Q79File"
#define Q79_EXT ".q79"
#define Q79_SHELL "Q79File\\shell"
#define Q79_OPEN "Q79File\\shell\\open"
#define Q79_COMMAND "Q79File\\shell\\open\\command"
#define Q79_CASES 24
#define Q79_BOXES 8
#define Q79_SEEN 32
/* The watchdog's own end, 60 s of 250 ms rounds: past every case. */
#define Q79_WATCH_ROUNDS 240
#define Q79_LINGER_MS 2000
#define Q79_WATCH_MS 6000
/* No case starts past this, and no wait runs past Q79_LAST_MS, so that the
 * class is always removed before TSTRUN's 60 s are up. */
#define Q79_CASES_MS 24000
#define Q79_LAST_MS 29000
/* The 1994 headers predate the message; Windows 95's buttons take it. */
#ifndef BM_CLICK
#define BM_CLICK 0x00F5
#endif

typedef HINSTANCE(WINAPI *Q79ShellExecute)(HWND window, LPCSTR verb, LPCSTR file, LPCSTR parameters,
                                           LPCSTR directory, int show);

/* What the twin leaves for the probe. */
typedef struct Q79Share
{
    DWORD done;
    DWORD length;
    DWORD flags;
    DWORD show;
    DWORD dir_length;
    char command[Q79_TEXT];
    char directory[MAX_PATH];
} Q79Share;

/* One dialog box the watchdog saw. */
typedef struct Q79Box
{
    char title[24];
    DWORD whose;
    DWORD round;
    DWORD during;
} Q79Box;

/* A box's buttons: the first, and the one that says OK. */
typedef struct Q79Buttons
{
    HWND first;
    HWND ok;
} Q79Buttons;

static Q79ShellExecute q79_execute;
static Q79Share *q79_share;
static DWORD q79_started;
static int q79_timed;
static char q79_path[MAX_PATH];
static char q79_gui[MAX_PATH];
static char q79_bin[MAX_PATH];
static char q79_command[Q79_TEXT];
static char q79_parameters[Q79_TEXT];
static char q79_raw[Q79_TEXT];
static char q79_text[Q79_TEXT];
static char q79_paths[3][MAX_PATH];
static const char *q79_labels[Q79_CASES];
static volatile DWORD q79_case_index;

static HWND q79_seen[Q79_SEEN];
static DWORD q79_seen_count;
static Q79Box q79_boxes[Q79_BOXES];
static HWND q79_box_windows[Q79_BOXES];
static volatile DWORD q79_box_count;
static volatile LONG q79_watch_stop;

/* ---- helpers --------------------------------------------------------------- */

static const char *q79_at(DWORD slot, const char *name)
{
    lstrcpyA(q79_paths[slot], Q79_WORK "\\");
    lstrcatA(q79_paths[slot], name);
    return q79_paths[slot];
}

static void q79_arm(void)
{
    SetLastError(Q79_SENTINEL);
}

static void q79_err_as(const char *key, DWORD error)
{
    if (error == Q79_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

static void q79_phase(const char *name)
{
    DWORD now = GetTickCount();

    probe_phase(name);
    if (q79_timed) {
        probe_start("tick");
        probe_str("p", name);
        probe_u32("ms", now - q79_started);
        probe_end();
    }
}

static char q79_upper(char value)
{
    return value >= 'a' && value <= 'z' ? (char) (value - 'a' + 'A') : value;
}

/* How many characters of @p text spell @p prefix, in any case; 0 if not all. */
static DWORD q79_starts(const char *text, const char *prefix)
{
    DWORD index = 0;

    while (prefix[index] != '\0') {
        if (q79_upper(text[index]) != q79_upper(prefix[index])) {
            return 0;
        }
        index++;
    }
    return index;
}

/* @p from into q79_text, the twin's path written "$" and the work directory
 * "@"; the length. */
static DWORD q79_subst(const char *from)
{
    DWORD used = 0;
    DWORD index = 0;
    DWORD matched;

    while (from[index] != '\0' && used + 1 < Q79_TEXT) {
        matched = q79_starts(from + index, q79_gui);
        if (matched == 0) {
            matched = q79_starts(from + index, Q79_WORK);
            if (matched != 0) {
                q79_text[used++] = '@';
                index += matched;
                continue;
            }
            q79_text[used++] = from[index++];
            continue;
        }
        q79_text[used++] = '$';
        index += matched;
    }
    q79_text[used] = '\0';
    return used;
}

/* A file beside this program, in @p to. */
static void q79_beside(char *to, const char *name)
{
    DWORD used = (DWORD) lstrlenA(q79_path);

    lstrcpyA(to, q79_path);
    while (used > 0 && to[used - 1] != '\\') {
        used--;
    }
    to[used] = '\0';
    lstrcatA(to, name);
}

static void q79_make(const char *name)
{
    HANDLE file;
    DWORD written = 0;

    file = CreateFileA(q79_at(0, name), GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        WriteFile(file, "q79", 3, &written, NULL);
        CloseHandle(file);
    }
}

/* ---- the twin -------------------------------------------------------------- */

static void q79_twin(void)
{
    HANDLE mapping = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, Q79_SHARE);
    Q79Share *share = NULL;
    STARTUPINFOA startup;
    const char *command = GetCommandLineA();
    DWORD index;

    if (mapping != NULL) {
        share = (Q79Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
    if (share != NULL) {
        for (index = 0; command != NULL && command[index] != '\0' && index + 1 < Q79_TEXT;
             index++) {
            share->command[index] = command[index];
        }
        share->command[index] = '\0';
        share->length = command != NULL ? (DWORD) lstrlenA(command) : 0;
        probe_zero(&startup, sizeof(startup));
        GetStartupInfoA(&startup);
        share->flags = startup.dwFlags;
        share->show = startup.wShowWindow;
        share->dir_length = GetCurrentDirectoryA(MAX_PATH, share->directory);
        /* Last, so that the probe never reads a block half written. */
        *(volatile DWORD *) &share->done = share->done + 1;
        UnmapViewOfFile(share);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    ExitProcess(Q79_CODE | (share != NULL ? 1 : 0));
}

/* ---- the watchdog ---------------------------------------------------------- */

static int q79_is_box(HWND window)
{
    char name[16];

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, "#32770") == 0 && IsWindowVisible(window);
}

static BOOL CALLBACK q79_snapshot_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q79_is_box(window) && q79_seen_count < Q79_SEEN) {
        q79_seen[q79_seen_count++] = window;
    }
    return TRUE;
}

static BOOL CALLBACK q79_find_button(HWND window, LPARAM parameter)
{
    Q79Buttons *buttons = (Q79Buttons *) parameter;
    char name[16];
    char text[16];

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    if (lstrcmpiA(name, "Button") != 0) {
        return TRUE;
    }
    if (buttons->first == NULL) {
        buttons->first = window;
    }
    probe_zero(text, sizeof(text));
    GetWindowTextA(window, text, sizeof(text));
    if (lstrcmpiA(text, "OK") == 0 || lstrcmpiA(text, "&OK") == 0) {
        buttons->ok = window;
        return FALSE;
    }
    return TRUE;
}

static BOOL CALLBACK q79_watch_one(HWND window, LPARAM parameter)
{
    DWORD index;
    DWORD pid = 0;
    Q79Box *box;

    (void) parameter;
    if (!q79_is_box(window)) {
        return TRUE;
    }
    for (index = 0; index < q79_seen_count; index++) {
        if (q79_seen[index] == window) {
            return TRUE;
        }
    }
    for (index = 0; index < q79_box_count; index++) {
        if (q79_box_windows[index] == window) {
            return TRUE;
        }
    }
    if (q79_box_count >= Q79_BOXES) {
        return TRUE;
    }
    box = &q79_boxes[q79_box_count];
    q79_box_windows[q79_box_count] = window;
    probe_zero(box, sizeof(*box));
    box->during = q79_case_index;
    GetWindowTextA(window, box->title, sizeof(box->title));
    GetWindowThreadProcessId(window, &pid);
    box->whose = pid == GetCurrentProcessId() ? 1 : 3;
    q79_box_count++;
    return TRUE;
}

/* Closes each new box: WM_CLOSE first, then IDCANCEL, IDOK and a click on
 * its OK button, or its first, a round of 250 ms each. */
static DWORD WINAPI q79_watchdog(LPVOID parameter)
{
    DWORD round = 0;
    DWORD index;
    HWND window;
    Q79Buttons buttons;

    (void) parameter;
    while (!q79_watch_stop && round < Q79_WATCH_ROUNDS) {
        EnumWindows(q79_watch_one, 0);
        for (index = 0; index < q79_box_count; index++) {
            window = q79_box_windows[index];
            if (window == NULL) {
                continue;
            }
            if (!IsWindow(window)) {
                q79_box_windows[index] = NULL;
                continue;
            }
            q79_boxes[index].round++;
            switch (q79_boxes[index].round) {
            case 1:
                PostMessageA(window, WM_CLOSE, 0, 0);
                break;
            case 2:
                PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
                break;
            case 3:
                PostMessageA(window, WM_COMMAND, IDOK, 0);
                break;
            default:
                buttons.first = NULL;
                buttons.ok = NULL;
                EnumChildWindows(window, q79_find_button, (LPARAM) &buttons);
                if (buttons.ok != NULL || buttons.first != NULL) {
                    PostMessageA(buttons.ok != NULL ? buttons.ok : buttons.first, BM_CLICK, 0, 0);
                }
                break;
            }
        }
        Sleep(250);
        round++;
    }
    return 0;
}

static HANDLE q79_watch_start(void)
{
    DWORD id;

    q79_seen_count = 0;
    q79_box_count = 0;
    EnumWindows(q79_snapshot_one, 0);
    q79_watch_stop = 0;
    return CreateThread(NULL, 0, q79_watchdog, NULL, 0, &id);
}

static int q79_boxes_gone(void)
{
    DWORD index;

    for (index = 0; index < q79_box_count; index++) {
        if (q79_box_windows[index] != NULL) {
            return 0;
        }
    }
    return 1;
}

/* The watch goes on until every box it saw has gone, or, when none came,
 * until Q79_LINGER_MS have passed; for Q79_WATCH_MS at most. */
static void q79_watch_end(HANDLE thread)
{
    DWORD index;
    DWORD waited;
    DWORD during;

    for (waited = 0; thread != NULL && waited < Q79_WATCH_MS; waited += 250) {
        if (q79_box_count != 0 ? q79_boxes_gone() : waited >= Q79_LINGER_MS) {
            break;
        }
        Sleep(250);
    }
    q79_watch_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    for (index = 0; index < q79_box_count; index++) {
        during = q79_boxes[index].during;
        probe_start("box");
        probe_u32("n", index);
        probe_str("during", during != 0 && during <= Q79_CASES && q79_labels[during - 1] != NULL
                                ? q79_labels[during - 1]
                                : "-");
        probe_u32("whose", q79_boxes[index].whose);
        probe_u32("closes", q79_boxes[index].round);
        probe_u32("gone", (DWORD) (q79_box_windows[index] == NULL));
        probe_str("t", q79_boxes[index].title);
        probe_end();
    }
    probe_start("boxes");
    probe_u32("n", q79_box_count);
    probe_end();
}

/* ---- the class ------------------------------------------------------------- */

static void q79_unregister(void)
{
    RegDeleteKeyA(HKEY_CLASSES_ROOT, Q79_COMMAND);
    RegDeleteKeyA(HKEY_CLASSES_ROOT, Q79_OPEN);
    RegDeleteKeyA(HKEY_CLASSES_ROOT, Q79_SHELL);
    RegDeleteKeyA(HKEY_CLASSES_ROOT, Q79_CLASS);
    RegDeleteKeyA(HKEY_CLASSES_ROOT, Q79_EXT);
}

static int q79_key_there(const char *name)
{
    HKEY key = NULL;

    if (RegOpenKeyA(HKEY_CLASSES_ROOT, name, &key) != ERROR_SUCCESS) {
        return 0;
    }
    RegCloseKey(key);
    return 1;
}

static int q79_register(void)
{
    LONG extension;
    LONG command;

    lstrcpyA(q79_command, q79_gui);
    lstrcatA(q79_command, " " Q79_TWIN " %1");
    extension = RegSetValueA(HKEY_CLASSES_ROOT, Q79_EXT, REG_SZ, Q79_CLASS,
                             (DWORD) lstrlenA(Q79_CLASS) + 1);
    command = RegSetValueA(HKEY_CLASSES_ROOT, Q79_COMMAND, REG_SZ, q79_command,
                           (DWORD) lstrlenA(q79_command) + 1);
    q79_subst(q79_command);
    probe_start("reg");
    probe_s32("ext", extension);
    probe_s32("cmd", command);
    probe_str("v", q79_text);
    probe_end();
    return extension == ERROR_SUCCESS && command == ERROR_SUCCESS;
}

/* ---- the cases ------------------------------------------------------------- */

/* Waits up to @p limit ms for the twin to say it has written the block. */
static DWORD q79_wait(DWORD limit)
{
    DWORD waited = 0;

    while (q79_share != NULL && q79_share->done == 0 && waited < limit &&
           GetTickCount() - q79_started < Q79_LAST_MS) {
        Sleep(50);
        waited += 50;
    }
    return q79_share != NULL ? q79_share->done : 0;
}

static void q79_twin_lines(const char *label)
{
    char chunk[25];
    DWORD index;
    DWORD length;
    DWORD dir_length;
    DWORD flags;
    DWORD show;
    DWORD real;

    for (index = 0; index + 1 < Q79_TEXT && q79_share->command[index] != '\0'; index++) {
        q79_raw[index] = q79_share->command[index];
    }
    q79_raw[index] = '\0';
    real = q79_share->length;
    flags = q79_share->flags;
    show = q79_share->show;
    dir_length = q79_share->dir_length;
    length = q79_subst(q79_raw);
    for (index = 0; index < 24 && 24 + index < length; index++) {
        chunk[index] = q79_text[24 + index];
    }
    chunk[index] = '\0';
    probe_start("tw");
    probe_str("c", label);
    probe_u32("len", real);
    probe_hex("flags", flags);
    probe_u32("show", show);
    probe_end();
    probe_start("twc");
    probe_str("c", label);
    probe_str("p1", length != 0 ? q79_text : "-");
    probe_str("p2", chunk[0] != '\0' ? chunk : "-");
    probe_str("tail", length > 48 ? q79_text + length - 20 : "-");
    probe_end();
    for (index = 0; index + 1 < MAX_PATH && q79_share->directory[index] != '\0'; index++) {
        q79_raw[index] = q79_share->directory[index];
    }
    q79_raw[index] = '\0';
    q79_subst(q79_raw);
    probe_start("twd");
    probe_str("c", label);
    probe_u32("r", dir_length);
    probe_str("d", q79_text[0] != '\0' ? q79_text : "-");
    probe_end();
}

static void q79_case(const char *label, const char *verb, const char *file, const char *parameters,
                     const char *directory)
{
    HINSTANCE answer;
    DWORD value;
    DWORD error;
    DWORD seen;

    if (GetTickCount() - q79_started > Q79_CASES_MS) {
        probe_start("sx");
        probe_str("c", label);
        probe_str("skip", "late");
        probe_end();
        return;
    }
    if (q79_case_index < Q79_CASES) {
        q79_labels[q79_case_index] = label;
    }
    q79_case_index++;
    if (q79_share != NULL) {
        probe_zero(q79_share, sizeof(*q79_share));
    }
    q79_arm();
    answer = q79_execute(NULL, verb, file, parameters, directory, SW_SHOWNORMAL);
    error = GetLastError();
    value = (DWORD) answer;
    seen = q79_wait(value > 32 ? Q79_WAIT_MS : Q79_FAIL_WAIT_MS);
    probe_start("sx");
    probe_str("c", label);
    probe_u32("above31", value > 31);
    if (value <= 32) {
        probe_u32("v", value);
    } else {
        probe_str("v", "inst");
    }
    q79_err_as("err", error);
    probe_u32("twin", seen);
    probe_end();
    if (value > 32) {
        /* An instance's value is the machine's. */
        probe_start("sxm");
        probe_str("c", label);
        probe_u32("v", value);
        probe_end();
    }
    if (seen != 0) {
        q79_twin_lines(label);
    }
}

static void q79_programs(void)
{
    DWORD used;

    q79_phase("programs");
    q79_case("exe", "open", q79_gui, Q79_TWIN " exe a b", NULL);
    q79_case("exe_noverb", NULL, q79_gui, Q79_TWIN " noverb", NULL);
    lstrcpyA(q79_parameters, Q79_TWIN " long ");
    for (used = (DWORD) lstrlenA(q79_parameters); used < 150; used++) {
        q79_parameters[used] = (char) ('a' + used % 26);
    }
    q79_parameters[used] = '\0';
    q79_case("long", "open", q79_gui, q79_parameters, NULL);
    q79_case("dir", "open", q79_gui, Q79_TWIN " dir", Q79_WORK);
    q79_case("nodir", "open", q79_gui, Q79_TWIN " nodir", Q79_WORK "\\NODIR");
    q79_case("bare_dir", "open", "Q79GUI.EXE", Q79_TWIN " bare_dir", q79_bin);
    q79_case("bare", "open", "Q79GUI.EXE", Q79_TWIN " bare", NULL);
}

static void q79_failures(void)
{
    q79_phase("failures");
    q79_case("missing_file", "open", q79_at(1, "NONE.EXE"), NULL, NULL);
    q79_case("missing_dir", "open", q79_at(1, "NODIR\\NONE.EXE"), NULL, NULL);
    q79_case("missing_doc", "open", q79_at(1, "NONE.Q79"), NULL, NULL);
    q79_case("noclass", "open", q79_at(1, "Q79X.Q7N"), NULL, NULL);
    q79_case("noverb", "print", q79_at(1, "Q79DOC.Q79"), NULL, NULL);
}

static void q79_documents(void)
{
    q79_phase("documents");
    q79_case("doc", "open", q79_at(1, "Q79DOC.Q79"), NULL, NULL);
    q79_case("doc_noverb", NULL, q79_at(1, "Q79DOC.Q79"), NULL, NULL);
    q79_case("doc_long", "open", q79_at(1, "Q79 long doc.q79"), NULL, NULL);
    q79_case("doc_params", "open", q79_at(1, "Q79DOC.Q79"), "p1 p2", NULL);
    q79_case("doc_dir", "open", q79_at(1, "Q79DOC.Q79"), NULL, Q79_WORK);
}

static void q79_remove_work(void)
{
    DeleteFileA(q79_at(0, "Q79DOC.Q79"));
    DeleteFileA(q79_at(0, "Q79 long doc.q79"));
    DeleteFileA(q79_at(0, "Q79X.Q7N"));
    RemoveDirectoryA(Q79_WORK);
}

void w95t_entry(void)
{
    HMODULE shell;
    HANDLE mapping;
    HANDLE watch;
    char depth[8];
    DWORD length;
    DWORD there;
    DWORD gone;
    DWORD work_gone;
    int registered;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (probe_has_argument(Q79_TWIN)) {
        q79_twin();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q79_DEPTH, depth, sizeof(depth)) != 0) {
        /* Started again without its word: never run the probe twice. */
        ExitProcess(Q79_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q79_DEPTH, "1");
    probe_begin(Q79_ID);
    q79_timed = probe_has_argument(Q79_TIME);
    q79_started = GetTickCount();
    length = GetModuleFileNameA(NULL, q79_path, MAX_PATH);
    q79_beside(q79_gui, "Q79GUI.EXE");
    q79_beside(q79_bin, "");
    if (q79_bin[0] != '\0' && q79_bin[lstrlenA(q79_bin) - 1] == '\\') {
        q79_bin[lstrlenA(q79_bin) - 1] = '\0';
    }
    shell = LoadLibraryA("SHELL32.DLL");
    q79_execute = shell != NULL ? (Q79ShellExecute) GetProcAddress(shell, "ShellExecuteA") : NULL;
    mapping = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, Q79_SHARE);
    if (mapping != NULL) {
        q79_share = (Q79Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
    there = GetFileAttributesA(q79_gui) != 0xFFFFFFFF;
    probe_start("setup");
    probe_u32("path", length != 0 && length < MAX_PATH);
    probe_set("shell", shell);
    probe_set("call", (const void *) q79_execute);
    probe_set("share", q79_share);
    probe_u32("twin", there);
    probe_end();
    probe_check(length != 0 && length < MAX_PATH, "module_path");
    probe_check(q79_execute != NULL && q79_share != NULL, "setup");

    /* Whatever a run that ended early left. */
    q79_unregister();
    CreateDirectoryA(Q79_TMP, NULL);
    q79_remove_work();
    CreateDirectoryA(Q79_WORK, NULL);
    q79_make("Q79DOC.Q79");
    q79_make("Q79 long doc.q79");
    q79_make("Q79X.Q7N");
    registered = q79_register();
    if (q79_execute != NULL && q79_share != NULL && registered) {
        watch = q79_watch_start();
        q79_programs();
        q79_failures();
        q79_documents();
        q79_phase("watch");
        q79_watch_end(watch);
    }
    q79_phase("cleanup");
    q79_unregister();
    q79_remove_work();
    RemoveDirectoryA(Q79_TMP);
    gone = !q79_key_there(Q79_EXT) && !q79_key_there(Q79_CLASS);
    work_gone = GetFileAttributesA(Q79_WORK) == 0xFFFFFFFF;
    probe_start("cleanup");
    probe_u32("class_gone", gone);
    probe_u32("work_gone", work_gone);
    probe_end();
    if (q79_share != NULL) {
        UnmapViewOfFile(q79_share);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    if (shell != NULL) {
        FreeLibrary(shell);
    }
    probe_finish();
}
