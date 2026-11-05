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
 * Starting processes, beyond what Q08SCOPE, Q09EXPOS and Q17BAD needed: the
 * answers of WinExec and CreateProcessA, the handles and ids a parent gets,
 * waiting on a process and on its thread, its exit code while it runs and
 * after, TerminateProcess, CREATE_SUSPENDED and ResumeThread, OpenProcess,
 * an inherited handle used by the child, and what a child sees of its
 * environment block, current directory and STARTUPINFOA.
 *
 * A console program with no window. Each child is this program started
 * again with "/child N" (and "/h X" for a handle value), by its absolute
 * path, because Windows 95 will not resolve a relative one. A child writes
 * its own lines into the same output, which it inherits, and the parent
 * waits for it before going on, so the lines keep their order. A child's
 * exit code says whether it saw the ids its parent was given: the parent
 * compares it with dwProcessId ^ dwThreadId, so no id is printed.
 */

#include "PROBE.H"

#define Q54_ID "Q54PROC"
#define Q54_CHILD "/child"
#define Q54_HANDLE "/h"
#define Q54_SENTINEL 0x5454
#define Q54_WAIT_MS 10000
#define Q54_COMMAND_CAP (MAX_PATH + 64)
#define Q54_FILE "C:\\W95T\\OUT\\Q54INH.TXT"
#define Q54_TERMINATED 0x1234

/* Children, by number. */
#define Q54_REPORT 1
#define Q54_SLEEP 2
#define Q54_LINGER 3
#define Q54_QUICK 4
#define Q54_HANDLES 5

static char q54_path[MAX_PATH];
static char q54_command[Q54_COMMAND_CAP];
static char q54_text[MAX_PATH];

/* ---- helpers --------------------------------------------------------------- */

static void q54_arm(void)
{
    SetLastError(Q54_SENTINEL);
}

static void q54_error(void)
{
    DWORD error = GetLastError();

    if (error == Q54_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static DWORD q54_append(DWORD used, const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0' && used + 1 < Q54_COMMAND_CAP; index++) {
        q54_command[used++] = text[index];
    }
    q54_command[used] = '\0';
    return used;
}

static DWORD q54_append_hex(DWORD used, DWORD value)
{
    static const char table[] = "0123456789ABCDEF";
    int shift;

    for (shift = 28; shift >= 0 && used + 1 < Q54_COMMAND_CAP; shift -= 4) {
        q54_command[used++] = table[(value >> shift) & 0xF];
    }
    q54_command[used] = '\0';
    return used;
}

/* "<path>" /child N [/h X] in q54_command. */
static void q54_command_for(DWORD child, DWORD handle)
{
    DWORD used = 0;

    used = q54_append(used, "\"");
    used = q54_append(used, q54_path);
    used = q54_append(used, "\" " Q54_CHILD " ");
    used = q54_append_hex(used, child);
    if (handle != 0) {
        used = q54_append(used, " " Q54_HANDLE " ");
        used = q54_append_hex(used, handle);
    }
}

static BOOL q54_spawn(DWORD child, DWORD handle, DWORD flags, void *environment,
                      const char *directory, STARTUPINFOA *startup,
                      PROCESS_INFORMATION *process)
{
    STARTUPINFOA plain;
    BOOL started;

    if (startup == NULL) {
        probe_zero(&plain, sizeof(plain));
        plain.cb = sizeof(plain);
        plain.dwFlags = STARTF_USESTDHANDLES;
        plain.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        plain.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
        plain.hStdError = GetStdHandle(STD_ERROR_HANDLE);
        startup = &plain;
    }
    q54_command_for(child, handle);
    probe_zero(process, sizeof(*process));
    q54_arm();
    started = CreateProcessA(q54_path, q54_command, NULL, NULL, TRUE, flags, environment,
                             directory, startup, process);
    probe_start("spawn");
    probe_u32("child", child);
    probe_u32("r", (DWORD) started);
    q54_error();
    if (started) {
        probe_u32("hp_set", (DWORD) (process->hProcess != NULL));
        probe_u32("ht_set", (DWORD) (process->hThread != NULL));
        probe_u32("same_h", (DWORD) (process->hProcess == process->hThread));
        probe_u32("pid_set", (DWORD) (process->dwProcessId != 0));
        probe_u32("tid_set", (DWORD) (process->dwThreadId != 0));
    }
    probe_end();
    return started;
}

/* Waits for a child to end and prints its exit code against the ids. */
static void q54_reap(const char *tag, PROCESS_INFORMATION *process)
{
    DWORD waited;
    DWORD code = 0;
    DWORD thread_code = 0;

    waited = WaitForSingleObject(process->hProcess, Q54_WAIT_MS);
    if (waited == WAIT_TIMEOUT) {
        TerminateProcess(process->hProcess, 0xDEAD);
        WaitForSingleObject(process->hProcess, Q54_WAIT_MS);
    }
    GetExitCodeProcess(process->hProcess, &code);
    probe_start("reaped");
    probe_str("case", tag);
    probe_hex("wait", waited);
    probe_u32("ids", (DWORD) (code == (process->dwProcessId ^ process->dwThreadId)));
    if (code != (process->dwProcessId ^ process->dwThreadId)) {
        probe_hex("code", code);
    }
    probe_hex("twait", WaitForSingleObject(process->hThread, 0));
    probe_u32("tcode_r", (DWORD) GetExitCodeThread(process->hThread, &thread_code));
    probe_u32("tcode_ids", (DWORD) (thread_code == code));
    probe_u32("close_t", (DWORD) CloseHandle(process->hThread));
    probe_u32("close_p", (DWORD) CloseHandle(process->hProcess));
    probe_end();
}

/* ---- the children -------------------------------------------------------------- */

static void q54_child_text(const char *key, const char *text)
{
    DWORD length = text != NULL ? (DWORD) lstrlenA(text) : 0;

    if (text == NULL) {
        probe_str(key, "null");
    } else if (length <= 20) {
        probe_str(key, text);
    } else {
        probe_str(key, text + length - 20);
    }
}

static void q54_child_report(void)
{
    STARTUPINFOA startup;
    char *environment;
    char *walk;
    DWORD count = 0;
    DWORD length;

    probe_zero(&startup, sizeof(startup));
    GetStartupInfoA(&startup);
    probe_start("c_start");
    probe_u32("cb", startup.cb);
    probe_hex("flags", startup.dwFlags);
    probe_u32("show", startup.wShowWindow);
    q54_child_text("title", startup.lpTitle);
    probe_u32("desktop", (DWORD) (startup.lpDesktop != NULL));
    probe_u32("cbr2", startup.cbReserved2);
    probe_end();
    probe_start("c_pos");
    probe_u32("x", startup.dwX);
    probe_u32("y", startup.dwY);
    probe_u32("w", startup.dwXSize);
    probe_u32("h", startup.dwYSize);
    probe_u32("same_out", (DWORD) (startup.hStdOutput == GetStdHandle(STD_OUTPUT_HANDLE)));
    probe_end();

    probe_start("c_cmd");
    length = (DWORD) lstrlenA(GetCommandLineA());
    probe_u32("len", length);
    q54_child_text("tail", GetCommandLineA());
    probe_end();

    probe_zero(q54_text, sizeof(q54_text));
    length = GetCurrentDirectoryA(sizeof(q54_text), q54_text);
    probe_start("c_dir");
    probe_u32("r", length);
    q54_child_text("dir", q54_text);
    probe_end();

    environment = GetEnvironmentStrings();
    for (walk = environment; walk != NULL && *walk != '\0'; walk += lstrlenA(walk) + 1) {
        count++;
    }
    probe_start("c_env");
    probe_u32("count", count);
    probe_zero(q54_text, sizeof(q54_text));
    probe_u32("var_r", GetEnvironmentVariableA("Q54VAR", q54_text, 64));
    q54_child_text("var", q54_text);
    probe_zero(q54_text, sizeof(q54_text));
    probe_u32("path_r", GetEnvironmentVariableA("PATH", q54_text, sizeof(q54_text)) != 0);
    probe_zero(q54_text, sizeof(q54_text));
    probe_u32("comspec_r", GetEnvironmentVariableA("COMSPEC", q54_text, sizeof(q54_text)) != 0);
    probe_end();
    if (environment != NULL) {
        FreeEnvironmentStringsA(environment);
    }
}

static void q54_child_handles(void)
{
    HANDLE inherited = (HANDLE) probe_argument_hex(Q54_HANDLE);
    DWORD written = 0;
    BOOL answer;

    q54_arm();
    answer = WriteFile(inherited, "child\r\n", 7, &written, NULL);
    probe_start("c_write");
    probe_u32("r", (DWORD) answer);
    probe_u32("n", written);
    q54_error();
    probe_end();
    q54_arm();
    probe_start("c_type");
    probe_u32("r", GetFileType(inherited));
    q54_error();
    probe_end();
}

static void q54_child(DWORD child)
{
    DWORD ids = GetCurrentProcessId() ^ GetCurrentThreadId();
    DWORD waited = 0;

    probe_start("child");
    probe_u32("n", child);
    probe_end();
    switch (child) {
    case Q54_REPORT:
        q54_child_report();
        break;
    case Q54_SLEEP:
        Sleep(2000);
        break;
    case Q54_LINGER:
        /* Ends by itself after 20 s if nobody terminates it first. */
        while (waited < 20000) {
            Sleep(250);
            waited += 250;
        }
        break;
    case Q54_HANDLES:
        q54_child_handles();
        break;
    case Q54_QUICK:
    default:
        break;
    }
    ExitProcess(ids);
}

/* ---- the parent's phases -------------------------------------------------------- */

static void q54_winexec(void)
{
    UINT answer;

    probe_phase("winexec");
    q54_command_for(Q54_QUICK, 0);
    q54_arm();
    answer = WinExec(q54_command, SW_SHOWMINNOACTIVE);
    probe_start("winexec");
    probe_str("case", "self");
    probe_u32("above31", (DWORD) (answer > 31));
    if (answer <= 31) {
        probe_u32("r", answer);
    }
    q54_error();
    probe_end();
    /* The child of WinExec has no handle here; it ends on its own. */
    Sleep(1000);

    q54_arm();
    answer = WinExec("C:\\W95T\\NOPE.EXE", SW_SHOWNORMAL);
    probe_start("winexec");
    probe_str("case", "missing");
    probe_u32("r", answer);
    q54_error();
    probe_end();

    q54_arm();
    answer = WinExec("C:\\W95T\\NODIR\\NOPE.EXE", SW_SHOWNORMAL);
    probe_start("winexec");
    probe_str("case", "nodir");
    probe_u32("r", answer);
    q54_error();
    probe_end();

    q54_arm();
    answer = WinExec("C:\\W95T\\REV.TXT", SW_SHOWNORMAL);
    probe_start("winexec");
    probe_str("case", "text");
    probe_u32("r", answer);
    q54_error();
    probe_end();
}

static void q54_refused(const char *tag, const char *application, char *command)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    BOOL started;

    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    probe_zero(&process, sizeof(process));
    q54_arm();
    started = CreateProcessA(application, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup,
                             &process);
    probe_start("refused");
    probe_str("case", tag);
    probe_u32("r", (DWORD) started);
    q54_error();
    probe_u32("hp_null", (DWORD) (process.hProcess == NULL));
    probe_end();
    if (started) {
        WaitForSingleObject(process.hProcess, Q54_WAIT_MS);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
}

static void q54_create(void)
{
    static char missing[] = "C:\\W95T\\NOPE.EXE";
    static char relative[] = "OUT\\BIN\\Q54PROC.EXE /child 4";
    static char text_file[] = "C:\\W95T\\REV.TXT";
    PROCESS_INFORMATION process;

    probe_phase("create");
    q54_refused("missing", missing, NULL);
    q54_refused("missing_cmd", NULL, missing);
    q54_refused("text", text_file, NULL);
    q54_refused("relative", "OUT\\BIN\\Q54PROC.EXE", relative);
    q54_refused("null_both", NULL, NULL);

    /* The command line alone names the program. */
    q54_command_for(Q54_QUICK, 0);
    probe_zero(&process, sizeof(process));
    {
        STARTUPINFOA startup;
        BOOL started;

        probe_zero(&startup, sizeof(startup));
        startup.cb = sizeof(startup);
        q54_arm();
        started = CreateProcessA(NULL, q54_command, NULL, NULL, FALSE, 0, NULL, NULL, &startup,
                                 &process);
        probe_start("cmdonly");
        probe_u32("r", (DWORD) started);
        q54_error();
        probe_end();
        if (started) {
            q54_reap("cmdonly", &process);
        }
    }

    if (q54_spawn(Q54_REPORT, 0, 0, NULL, NULL, NULL, &process)) {
        q54_reap("report", &process);
    }
}

static void q54_wait(void)
{
    PROCESS_INFORMATION process;
    HANDLE opened;
    DWORD code = 0;

    probe_phase("wait");
    if (!q54_spawn(Q54_SLEEP, 0, 0, NULL, NULL, NULL, &process)) {
        return;
    }
    probe_start("running");
    probe_hex("wait0", WaitForSingleObject(process.hProcess, 0));
    probe_hex("wait100", WaitForSingleObject(process.hProcess, 100));
    probe_u32("code_r", (DWORD) GetExitCodeProcess(process.hProcess, &code));
    probe_hex("code", code);
    probe_hex("twait0", WaitForSingleObject(process.hThread, 0));
    probe_end();

    q54_arm();
    opened = OpenProcess(PROCESS_ALL_ACCESS, FALSE, process.dwProcessId);
    probe_start("open");
    probe_u32("set", (DWORD) (opened != NULL));
    probe_u32("same", (DWORD) (opened == process.hProcess));
    q54_error();
    probe_end();
    q54_arm();
    probe_start("open_bad");
    probe_u32("set", (DWORD) (OpenProcess(PROCESS_ALL_ACCESS, FALSE, 0x12345678) != NULL));
    q54_error();
    probe_end();

    probe_start("waited");
    probe_hex("wait", WaitForSingleObject(process.hProcess, Q54_WAIT_MS));
    if (opened != NULL) {
        probe_hex("wait_open", WaitForSingleObject(opened, 0));
        GetExitCodeProcess(opened, &code);
        probe_u32("ids_open", (DWORD) (code == (process.dwProcessId ^ process.dwThreadId)));
        probe_u32("close_open", (DWORD) CloseHandle(opened));
    }
    probe_end();
    q54_reap("sleep", &process);

    /* A closed handle waited on again. */
    q54_arm();
    probe_start("closed");
    probe_hex("wait", WaitForSingleObject(process.hProcess, 0));
    q54_error();
    q54_arm();
    probe_u32("close", (DWORD) CloseHandle(process.hProcess));
    q54_error();
    probe_end();
}

static void q54_terminate(void)
{
    PROCESS_INFORMATION process;
    DWORD code = 0;

    probe_phase("terminate");
    if (!q54_spawn(Q54_LINGER, 0, 0, NULL, NULL, NULL, &process)) {
        return;
    }
    Sleep(300);
    q54_arm();
    probe_start("terminate");
    probe_u32("r", (DWORD) TerminateProcess(process.hProcess, Q54_TERMINATED));
    q54_error();
    probe_hex("wait", WaitForSingleObject(process.hProcess, Q54_WAIT_MS));
    GetExitCodeProcess(process.hProcess, &code);
    probe_hex("code", code);
    probe_end();
    q54_arm();
    probe_start("terminate2");
    probe_u32("r", (DWORD) TerminateProcess(process.hProcess, 7));
    q54_error();
    GetExitCodeProcess(process.hProcess, &code);
    probe_hex("code", code);
    probe_hex("tcode_r", GetExitCodeThread(process.hThread, &code));
    probe_hex("tcode", code);
    probe_end();
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
}

static void q54_suspended(void)
{
    PROCESS_INFORMATION process;
    DWORD code = 0;

    probe_phase("suspended");
    if (!q54_spawn(Q54_QUICK, 0, CREATE_SUSPENDED, NULL, NULL, NULL, &process)) {
        return;
    }
    probe_start("held");
    probe_hex("wait", WaitForSingleObject(process.hProcess, 500));
    GetExitCodeProcess(process.hProcess, &code);
    probe_hex("code", code);
    q54_arm();
    probe_hex("resume", ResumeThread(process.hThread));
    q54_error();
    probe_end();
    q54_reap("suspended", &process);

    if (!q54_spawn(Q54_SLEEP, 0, 0, NULL, NULL, NULL, &process)) {
        return;
    }
    q54_arm();
    probe_start("resume_running");
    probe_hex("r", ResumeThread(process.hThread));
    q54_error();
    probe_end();
    q54_reap("resume_running", &process);
}

static void q54_inherit(void)
{
    SECURITY_ATTRIBUTES security;
    PROCESS_INFORMATION process;
    HANDLE shared;
    HANDLE kept;

    probe_phase("inherit");
    DeleteFileA(Q54_FILE);
    probe_zero(&security, sizeof(security));
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;
    shared = CreateFileA(Q54_FILE, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ |
                         FILE_SHARE_WRITE, &security, CREATE_ALWAYS, 0, NULL);
    probe_check(shared != INVALID_HANDLE_VALUE, "inherit_file");
    if (shared == INVALID_HANDLE_VALUE) {
        return;
    }
    if (q54_spawn(Q54_HANDLES, (DWORD) shared, 0, NULL, NULL, NULL, &process)) {
        q54_reap("inherited", &process);
    }
    probe_start("inh_size");
    probe_u32("size", GetFileSize(shared, NULL));
    probe_end();
    CloseHandle(shared);

    kept = CreateFileA(Q54_FILE, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                       NULL, OPEN_EXISTING, 0, NULL);
    if (kept != INVALID_HANDLE_VALUE) {
        if (q54_spawn(Q54_HANDLES, (DWORD) kept, 0, NULL, NULL, NULL, &process)) {
            q54_reap("not_inherited", &process);
        }
        probe_start("kept_size");
        probe_u32("size", GetFileSize(kept, NULL));
        probe_end();
        CloseHandle(kept);
    }
    DeleteFileA(Q54_FILE);
}

static void q54_environment(void)
{
    static char block[] = "Q54VAR=custom\0A=1\0Z=last\0";
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;

    probe_phase("environment");
    SetEnvironmentVariableA("Q54VAR", "inherited");
    if (q54_spawn(Q54_REPORT, 0, 0, NULL, NULL, NULL, &process)) {
        q54_reap("env_inherited", &process);
    }
    if (q54_spawn(Q54_REPORT, 0, 0, block, "C:\\W95T\\OUT", NULL, &process)) {
        q54_reap("env_block", &process);
    }
    SetEnvironmentVariableA("Q54VAR", NULL);

    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW | STARTF_USEPOSITION |
                      STARTF_USESIZE;
    startup.wShowWindow = SW_SHOWMINNOACTIVE;
    startup.lpTitle = "Q54TITLE";
    startup.dwX = 11;
    startup.dwY = 22;
    startup.dwXSize = 333;
    startup.dwYSize = 144;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    if (q54_spawn(Q54_REPORT, 0, 0, NULL, "C:\\", &startup, &process)) {
        q54_reap("startup", &process);
    }
}

void w95t_entry(void)
{
    DWORD length;

    probe_no_fault_box();
    probe_begin(Q54_ID);
    if (probe_has_argument(Q54_CHILD)) {
        q54_child(probe_argument_hex(Q54_CHILD));
    }
    length = GetModuleFileNameA(NULL, q54_path, MAX_PATH);
    probe_check(length != 0 && length < MAX_PATH, "module_path");
    q54_winexec();
    q54_create();
    q54_wait();
    q54_terminate();
    q54_suspended();
    q54_inherit();
    q54_environment();
    probe_finish();
}
