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
 * Starting processes: what Q54PROC left open. Three entries share this
 * program, each with its own trace:
 *
 *   Q63PROC  (no mode word): which of STARTF_USESTDHANDLES and
 *            bInheritHandles decides CreateProcessA's last error; odd current
 *            directories, NULL arguments and odd STARTUPINFOA fields; the exit
 *            codes of threads and of faulting children; the error mode a
 *            child inherits; WinExec's answer and its child's STARTUPINFOA;
 *            OpenProcess, TerminateProcess, ResumeThread and SuspendThread on
 *            processes and threads in odd states; DuplicateHandle between
 *            processes and an inherited event; command lines that are long,
 *            lack ".EXE" or hold unquoted spaces; priority classes; two heap
 *            overruns;
 *   Q63WIN   (/windows): a GUI child's first window under each kind of
 *            STARTUPINFOA, SendMessageA and the window text of another
 *            process's windows, and what GetWindowRect answers;
 *   Q63RISK  (/risky): programs that cannot load (a DllMain that refuses, a
 *            missing DLL, a DLL named as the program) and a fault without
 *            SEM_NOGPFAULTERRORBOX. Windows 95 may answer these with a box,
 *            so a watchdog thread closes every new dialog box and says what it
 *            was, and this entry runs after every other.
 *
 * A child is this program again with "/child N" and the parent's mode word,
 * or its GUI twin Q63GUI.EXE (the same object linked for the Windows
 * subsystem), always by an absolute path, which is all Windows 95 resolves.
 * A child that shares its parent's output writes its own lines, and the
 * parent waits for it before writing how it started and ended, so the lines
 * keep their order. A child whose output
 * may not reach the trace answers through its exit code or through the shared
 * block Q63SHARE. Children never write a verdict line. Any process started
 * without a role while one of these runs ends at once (Q63DEPTH), so a
 * command line that loses its words cannot start the probe again.
 */

#include "PROBE.H"

#define Q63_ID "Q63PROC"
#define Q63_WIN_ID "Q63WIN"
#define Q63_RISK_ID "Q63RISK"
#define Q63_CHILD "/child"
#define Q63_HANDLE "/h"
#define Q63_WINDOWS "/windows"
#define Q63_RISKY "/risky"
#define Q63_LINGER_MS 4000
#define Q63_WATCH_MS 10000
/* The watchdog's own end, 20 s of 250 ms rounds: past any case's call and its lingering. */
#define Q63_WATCH_ROUNDS 80
#define Q63_SENTINEL 0x6363
#define Q63_WAIT_MS 10000
#define Q63_DEADLINE_MS 40000
#define Q63_COMMAND_CAP 1100
#define Q63_CODE 0x63000000UL
#define Q63_TMP "C:\\W95T\\TMP"
#define Q63_DIR "C:\\W95T\\TMP\\Q63"
#define Q63_SPACED "C:\\W95T\\TMP\\Q63\\A B"
#define Q63_SERVER_CLASS "Q63SRV"
#define Q63_FIRST_CLASS "Q63FIRST"
#define Q63_RECT_CLASS "Q63RECT"
#define Q63_SENT (WM_USER + 5)
#define Q63_BOXES 8
#define Q63_SEEN 32
/* The 1994 headers predate the message; Windows 95's buttons take it. */
#ifndef BM_CLICK
#define BM_CLICK 0x00F5
#endif

/* Children, by number. */
#define Q63_QUICK 0x01
#define Q63_REPORT 0x02
#define Q63_STDH 0x03
#define Q63_CALLER 0x04
#define Q63_SIBLING 0x05
#define Q63_AV 0x06
#define Q63_UD 0x07
#define Q63_RAISE 0x08
#define Q63_ERRMODE 0x09
#define Q63_WXREPORT 0x0A
#define Q63_SLEEP 0x0B
#define Q63_NULLSI 0x0C
#define Q63_NULLPI 0x0D
#define Q63_DUPRECV 0x0E
#define Q63_DUPSEND 0x0F
#define Q63_INHEV 0x10
#define Q63_CMDLEN 0x11
#define Q63_PRIO 0x12
#define Q63_WHOAMI 0x13
#define Q63_HEAPNEW 0x14
#define Q63_HEAPLAST 0x15
#define Q63_FIRSTWIN 0x16
#define Q63_SERVE 0x17
#define Q63_AVBOX 0x18

/* What a child whose output is lost leaves for its parent. */
typedef struct Q63Share
{
    DWORD done;
    DWORD value[8];
    char text[32];
} Q63Share;

typedef DWORD(WINAPI *Q63ThreadCall)(HANDLE thread);
typedef DWORD(WINAPI *Q63PriorityCall)(HANDLE process);
typedef BOOL(WINAPI *Q63CopyCall)(LPCSTR from, LPCSTR to, BOOL fail_if_exists);
typedef BOOL(WINAPI *Q63InSendCall)(void);

/* One dialog box the watchdog saw. */
typedef struct Q63Box
{
    char title[24];
    DWORD whose;
    DWORD round;
} Q63Box;

static const char *q63_id = Q63_ID;
static int q63_kind;
static const char *q63_mode = "";
static char q63_path[MAX_PATH];
static char q63_gui[MAX_PATH];
static char q63_init[MAX_PATH];
static char q63_dll[MAX_PATH];
static char q63_bare[MAX_PATH];
static char q63_command[Q63_COMMAND_CAP];
static char q63_text[MAX_PATH];
static DWORD q63_started;
static UINT q63_inherited_mode;
static Q63Share *q63_share;
static HANDLE q63_go;
static HANDLE q63_stop;
static HANDLE q63_ready;
static HINSTANCE q63_instance;

static HWND q63_seen[Q63_SEEN];
static DWORD q63_seen_count;
static Q63Box q63_boxes[Q63_BOXES];
static HWND q63_box_windows[Q63_BOXES];
static DWORD q63_box_count;
static DWORD q63_watch_pid;
static volatile LONG q63_watch_stop;

/* ---- helpers --------------------------------------------------------------- */

static DWORD q63_spawn_error;

static void q63_arm(void)
{
    SetLastError(Q63_SENTINEL);
}

static void q63_error_value(DWORD error)
{
    if (error == Q63_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static void q63_error(void)
{
    q63_error_value(GetLastError());
}

static FARPROC q63_kernel(const char *name)
{
    return GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), name);
}

static DWORD q63_copy_text(char *to, DWORD used, DWORD cap, const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0' && used + 1 < cap; index++) {
        to[used++] = text[index];
    }
    to[used] = '\0';
    return used;
}

static DWORD q63_append(DWORD used, const char *text)
{
    return q63_copy_text(q63_command, used, Q63_COMMAND_CAP, text);
}

static DWORD q63_append_hex(DWORD used, DWORD value)
{
    static const char table[] = "0123456789ABCDEF";
    int shift;

    for (shift = 28; shift >= 0 && used + 1 < Q63_COMMAND_CAP; shift -= 4) {
        q63_command[used++] = table[(value >> shift) & 0xF];
    }
    q63_command[used] = '\0';
    return used;
}

/* "<program>" /child N [/h X] and the mode word, in q63_command. */
static void q63_command_for(const char *program, DWORD child, DWORD handle)
{
    DWORD used = 0;

    used = q63_append(used, "\"");
    used = q63_append(used, program);
    used = q63_append(used, "\" " Q63_CHILD " ");
    used = q63_append_hex(used, child);
    if (handle != 0) {
        used = q63_append(used, " " Q63_HANDLE " ");
        used = q63_append_hex(used, handle);
    }
    q63_append(used, q63_mode);
}

/* The last 20 characters of a text, or "null". */
static void q63_tail(const char *key, const char *text)
{
    DWORD length;

    if (text == NULL) {
        probe_str(key, "null");
        return;
    }
    length = (DWORD) lstrlenA(text);
    probe_str(key, length <= 20 ? text : text + length - 20);
}

/* A file beside this program, in "to". */
static void q63_beside(char *to, const char *name)
{
    DWORD used = q63_copy_text(to, 0, MAX_PATH, q63_path);

    while (used > 0 && to[used - 1] != '\\') {
        used--;
    }
    to[used] = '\0';
    q63_copy_text(to, used, MAX_PATH, name);
}

static int q63_late(const char *phase)
{
    if (GetTickCount() - q63_started < Q63_DEADLINE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static void q63_startup(STARTUPINFOA *startup)
{
    probe_zero(startup, sizeof(*startup));
    startup->cb = sizeof(*startup);
    startup->dwFlags = STARTF_USESTDHANDLES;
    startup->hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    startup->hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    startup->hStdError = GetStdHandle(STD_ERROR_HANDLE);
}

/*
 * A started child may write before its parent gets the processor back, so a
 * start that worked is reported only in the "ended" line, after the child's
 * own lines; one that failed is reported at once.
 */
static BOOL q63_create(const char *tag, const char *program, char *command, BOOL inherit,
                       DWORD flags, const char *directory, STARTUPINFOA *startup,
                       PROCESS_INFORMATION *process)
{
    BOOL started;

    probe_zero(process, sizeof(*process));
    q63_arm();
    started = CreateProcessA(program, command, NULL, NULL, inherit, flags, NULL, directory,
                             startup, process);
    q63_spawn_error = GetLastError();
    if (!started) {
        probe_start("spawn");
        probe_str("case", tag);
        probe_u32("r", 0);
        q63_error_value(q63_spawn_error);
        probe_end();
    }
    return started;
}

/* A child of this program (or of its twin) with the plain STARTUPINFOA. */
static BOOL q63_spawn(const char *tag, const char *program, DWORD child, DWORD handle,
                      DWORD flags, PROCESS_INFORMATION *process)
{
    STARTUPINFOA startup;

    q63_startup(&startup);
    q63_command_for(program, child, handle);
    return q63_create(tag, program, q63_command, TRUE, flags, NULL, &startup, process);
}

/* Waits for a child, ends it if it lingers, and prints its exit code. */
static DWORD q63_reap(const char *tag, PROCESS_INFORMATION *process)
{
    DWORD waited = WaitForSingleObject(process->hProcess, Q63_WAIT_MS);
    DWORD code = 0;

    if (waited == WAIT_TIMEOUT) {
        TerminateProcess(process->hProcess, 0xDEAD);
        WaitForSingleObject(process->hProcess, Q63_WAIT_MS);
    }
    GetExitCodeProcess(process->hProcess, &code);
    probe_start("ended");
    probe_str("case", tag);
    q63_error_value(q63_spawn_error);
    probe_u32("late", (DWORD) (waited == WAIT_TIMEOUT));
    probe_hex("code", code);
    probe_end();
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);
    return code;
}

static void q63_share_open(void)
{
    HANDLE mapping =
        CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 4096, "Q63SHARE");

    if (mapping != NULL) {
        q63_share = (Q63Share *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    }
    q63_go = CreateEventA(NULL, FALSE, FALSE, "Q63GO");
    q63_stop = CreateEventA(NULL, TRUE, FALSE, "Q63STOP");
    q63_ready = CreateEventA(NULL, TRUE, FALSE, "Q63READY");
}

static void q63_share_clear(void)
{
    if (q63_share != NULL) {
        probe_zero(q63_share, sizeof(*q63_share));
    }
}

/* Waits up to 5 s for a child to say it has written the shared block. */
static DWORD q63_share_wait(DWORD done)
{
    DWORD waited = 0;

    while (q63_share != NULL && q63_share->done < done && waited < 5000) {
        Sleep(50);
        waited += 50;
    }
    return q63_share != NULL ? q63_share->done : 0;
}

/* ---- the children -------------------------------------------------------------- */

static void q63_child_report(void)
{
    STARTUPINFOA startup;
    DWORD length;

    probe_zero(&startup, sizeof(startup));
    GetStartupInfoA(&startup);
    probe_start("c_start");
    probe_u32("cb", startup.cb);
    probe_hex("flags", startup.dwFlags);
    probe_u32("show", startup.wShowWindow);
    probe_u32("desktop", (DWORD) (startup.lpDesktop != NULL));
    probe_u32("cbr2", startup.cbReserved2);
    if (startup.cbReserved2 >= 4 && startup.lpReserved2 != NULL &&
        !IsBadReadPtr(startup.lpReserved2, 4)) {
        probe_hex("r2", *(DWORD *) startup.lpReserved2);
    }
    probe_end();
    if (startup.lpDesktop != NULL && !IsBadStringPtrA(startup.lpDesktop, 64)) {
        probe_start("c_desktop");
        q63_tail("d", startup.lpDesktop);
        probe_end();
    }
    probe_start("c_cmd");
    length = (DWORD) lstrlenA(GetCommandLineA());
    probe_u32("len", length);
    q63_tail("tail", GetCommandLineA());
    probe_end();
    probe_zero(q63_text, sizeof(q63_text));
    length = GetCurrentDirectoryA(sizeof(q63_text), q63_text);
    probe_start("c_dir");
    probe_u32("r", length);
    q63_tail("dir", q63_text);
    probe_end();
}

/* Bits for what a child's standard output is, in its exit code. */
static DWORD q63_child_stdh(void)
{
    HANDLE parent = (HANDLE) probe_argument_hex(Q63_HANDLE);
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    STARTUPINFOA startup;
    DWORD type = GetFileType(output);
    DWORD bits = 0;

    probe_zero(&startup, sizeof(startup));
    GetStartupInfoA(&startup);
    if (output == parent) {
        bits |= 0x01;
    }
    if (type == FILE_TYPE_DISK) {
        bits |= 0x02;
    }
    if (type == FILE_TYPE_CHAR) {
        bits |= 0x04;
    }
    if (output == NULL) {
        bits |= 0x08;
    }
    if (output == INVALID_HANDLE_VALUE) {
        bits |= 0x10;
    }
    if (GetStdHandle(STD_INPUT_HANDLE) == NULL) {
        bits |= 0x20;
    }
    if ((startup.dwFlags & STARTF_USESTDHANDLES) != 0) {
        bits |= 0x40;
    }
    return bits;
}

static DWORD WINAPI q63_sibling_exits(LPVOID parameter)
{
    (void) parameter;
    ExitProcess(Q63_CODE | 0xCD);
    return 0;
}

static void q63_fault(DWORD child)
{
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    if (child == Q63_AVBOX) {
        SetErrorMode(0);
    }
    if (child == Q63_AV || child == Q63_AVBOX) {
        __asm {
            xor eax, eax
            mov dword ptr [eax], 99
        }
    } else if (child == Q63_UD) {
        __asm {
            _emit 0x0F
            _emit 0x0B
        }
    } else {
        RaiseException(0xE0636363UL, 0, 0, NULL);
    }
}

static void q63_child_null(DWORD child)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    BOOL started;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    q63_startup(&startup);
    q63_command_for(q63_path, Q63_QUICK, 0);
    probe_zero(&process, sizeof(process));
    q63_arm();
    if (child == Q63_NULLSI) {
        started = CreateProcessA(q63_path, q63_command, NULL, NULL, TRUE, 0, NULL, NULL, NULL,
                                 &process);
    } else {
        started = CreateProcessA(q63_path, q63_command, NULL, NULL, TRUE, 0, NULL, NULL, &startup,
                                 NULL);
    }
    probe_start("c_null");
    probe_str("arg", child == Q63_NULLSI ? "si" : "pi");
    probe_u32("r", (DWORD) started);
    q63_error();
    probe_end();
    if (started && child == Q63_NULLSI) {
        WaitForSingleObject(process.hProcess, Q63_WAIT_MS);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    /* A grandchild with no handle here ends on its own. */
    Sleep(200);
}

static void q63_child_wxreport(void)
{
    STARTUPINFOA startup;

    probe_zero(&startup, sizeof(startup));
    GetStartupInfoA(&startup);
    if (q63_share != NULL) {
        q63_share->value[0] = startup.cb;
        q63_share->value[1] = startup.dwFlags;
        q63_share->value[2] = startup.wShowWindow;
        q63_share->value[3] = (DWORD) lstrlenA(GetCommandLineA());
        q63_share->value[4] = (DWORD) (startup.hStdOutput != NULL);
        q63_share->done = 1;
    }
}

static void q63_child_duprecv(void)
{
    BOOL answer;

    WaitForSingleObject(q63_go, Q63_WAIT_MS);
    if (q63_share == NULL) {
        return;
    }
    q63_arm();
    answer = SetEvent((HANDLE) q63_share->value[0]);
    q63_share->value[1] = (DWORD) answer;
    q63_share->value[2] = GetLastError();
    q63_share->done = 1;
}

static void q63_child_dupsend(void)
{
    HANDLE event = CreateEventA(NULL, TRUE, FALSE, NULL);
    HANDLE parent;
    HANDLE copy = NULL;
    BOOL answer;

    if (q63_share == NULL) {
        return;
    }
    parent = OpenProcess(PROCESS_DUP_HANDLE, FALSE, probe_argument_hex(Q63_HANDLE));
    q63_arm();
    answer = DuplicateHandle(GetCurrentProcess(), event, parent, &copy, 0, FALSE,
                             DUPLICATE_SAME_ACCESS);
    q63_share->value[0] = (DWORD) copy;
    q63_share->value[1] = (DWORD) answer;
    q63_share->value[2] = GetLastError();
    q63_share->value[3] = (DWORD) (parent != NULL);
    q63_share->value[4] = (DWORD) event;
    SetEvent(event);
    q63_share->done = 1;
    /* The parent takes the event back, closing it here, before saying go. */
    WaitForSingleObject(q63_go, Q63_WAIT_MS);
    q63_arm();
    q63_share->value[5] = WaitForSingleObject(event, 0);
    q63_share->value[6] = GetLastError();
    q63_share->done = 2;
    if (parent != NULL) {
        CloseHandle(parent);
    }
}

static void q63_child_inhev(void)
{
    HANDLE event = (HANDLE) probe_argument_hex(Q63_HANDLE);
    BOOL answer;

    q63_arm();
    answer = SetEvent(event);
    probe_start("c_setev");
    probe_u32("r", (DWORD) answer);
    q63_error();
    probe_end();
}

static void q63_child_whoami(void)
{
    DWORD length;

    probe_zero(q63_text, sizeof(q63_text));
    length = GetModuleFileNameA(NULL, q63_text, MAX_PATH);
    if (q63_share != NULL) {
        q63_share->value[0] = length;
        q63_copy_text(q63_share->text, 0, sizeof(q63_share->text),
                      length <= 20 ? q63_text : q63_text + length - 20);
        q63_share->done = 1;
    }
}

static void q63_child_heap(DWORD child)
{
    HANDLE heap = child == Q63_HEAPNEW ? HeapCreate(0, 0x10000, 0) : GetProcessHeap();
    DWORD *block = NULL;
    DWORD *before = NULL;
    void *after;
    DWORD index;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    if (heap != NULL) {
        before = (DWORD *) HeapAlloc(heap, 0, 32);
        block = child == Q63_HEAPNEW ? before : (DWORD *) HeapAlloc(heap, 0, 32);
    }
    probe_start("c_heap");
    probe_str("case", child == Q63_HEAPNEW ? "new_first" : "proc_second");
    probe_set("heap", heap);
    probe_set("block", block);
    probe_end();
    if (block != NULL) {
        for (index = 0; index < 16; index++) {
            block[index] = 0x41414141UL;
        }
    }
    q63_arm();
    after = heap != NULL ? HeapAlloc(heap, 0, 32) : NULL;
    probe_start("c_heap2");
    probe_set("after", after);
    q63_error();
    probe_end();
}

/* The first window of a GUI child, as each STARTUPINFOA leaves it. */
static void q63_window_line(const char *tag, HWND window)
{
    RECT rect;

    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    probe_start(tag);
    probe_rect("r", &rect);
    probe_u32("vis", (DWORD) (IsWindowVisible(window) != 0));
    probe_u32("icon", (DWORD) (IsIconic(window) != 0));
    probe_u32("zoom", (DWORD) (IsZoomed(window) != 0));
    probe_end();
}

static void q63_child_firstwin(void)
{
    WNDCLASSA kind;
    HWND window;
    DWORD explicit_place = probe_argument_hex(Q63_HANDLE);

    probe_zero(&kind, sizeof(kind));
    kind.lpfnWndProc = DefWindowProcA;
    kind.hInstance = q63_instance;
    kind.lpszClassName = Q63_FIRST_CLASS;
    RegisterClassA(&kind);
    if (explicit_place) {
        window = CreateWindowA(Q63_FIRST_CLASS, "Q63 first", WS_OVERLAPPEDWINDOW, 50, 60, 200, 150,
                               NULL, NULL, q63_instance, NULL);
    } else {
        window = CreateWindowA(Q63_FIRST_CLASS, "Q63 first", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                               CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, NULL, NULL,
                               q63_instance, NULL);
    }
    if (window == NULL) {
        probe_start("c_made");
        probe_str("w", "null");
        probe_end();
        return;
    }
    q63_window_line("c_made", window);
    ShowWindow(window, SW_SHOWNORMAL);
    q63_window_line("c_show1", window);
    ShowWindow(window, SW_SHOWNORMAL);
    q63_window_line("c_show2", window);
    DestroyWindow(window);
}

static LRESULT CALLBACK q63_serve_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == Q63_SENT) {
        Q63InSendCall in_send =
            (Q63InSendCall) GetProcAddress(GetModuleHandleA("USER32.DLL"), "InSendMessage");
        DWORD sending = in_send != NULL ? (DWORD) (in_send() != 0) : 2;

        probe_start("c_sent");
        probe_u32("w", (DWORD) wparam);
        probe_u32("l", (DWORD) lparam);
        probe_u32("insend", sending);
        probe_end();
        return (LRESULT) (wparam * 16 + lparam);
    }
    if (message == WM_TIMER || message == WM_DESTROY) {
        if (message == WM_TIMER) {
            KillTimer(window, 1);
            DestroyWindow(window);
        } else if (GetParent(window) == NULL && (GetWindowLongA(window, GWL_STYLE) & WS_POPUP) == 0) {
            PostQuitMessage(0);
        }
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* Windows whose text another process reads, until it closes them. */
static void q63_child_serve(void)
{
    WNDCLASSA kind;
    HWND top;
    HWND edit;
    HWND popup;
    MSG message;

    probe_zero(&kind, sizeof(kind));
    kind.lpfnWndProc = q63_serve_proc;
    kind.hInstance = q63_instance;
    kind.lpszClassName = Q63_SERVER_CLASS;
    RegisterClassA(&kind);
    top = CreateWindowA(Q63_SERVER_CLASS, "Q63 server", WS_OVERLAPPEDWINDOW, 0, 0, 320, 200, NULL,
                        NULL, q63_instance, NULL);
    CreateWindowA("BUTTON", "OK", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 10, 10, 60, 24, top,
                  (HMENU) 101, q63_instance, NULL);
    CreateWindowA("STATIC", "Static text", WS_CHILD | WS_VISIBLE, 10, 40, 120, 20, top,
                  (HMENU) 102, q63_instance, NULL);
    CreateWindowA("EDIT", "Edit text", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 70, 120, 20, top,
                  (HMENU) 103, q63_instance, NULL);
    edit = CreateWindowA("EDIT", "Edit made", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 100, 120, 20,
                         top, (HMENU) 104, q63_instance, NULL);
    SetWindowTextA(edit, "Edit later");
    popup = CreateWindowA(Q63_SERVER_CLASS, "Popup text", WS_POPUP, 0, 0, 50, 50, NULL, NULL,
                          q63_instance, NULL);
    SetTimer(top, 1, 15000, NULL);
    SetEvent(q63_ready);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    if (popup != NULL) {
        DestroyWindow(popup);
    }
}

static void q63_child(DWORD child)
{
    DWORD code = Q63_CODE | child;
    Q63PriorityCall priority;

    switch (child) {
    case Q63_REPORT:
        q63_child_report();
        break;
    case Q63_STDH:
        code = Q63_CODE | q63_child_stdh();
        break;
    case Q63_CALLER:
        ExitProcess(Q63_CODE | 0xAB);
        break;
    case Q63_SIBLING: {
        DWORD id;
        HANDLE thread = CreateThread(NULL, 0, q63_sibling_exits, NULL, 0, &id);

        /* The new thread ends the process; this one waits for that. */
        if (thread != NULL) {
            WaitForSingleObject(thread, Q63_WAIT_MS);
        }
        break;
    }
    case Q63_AV:
    case Q63_UD:
    case Q63_RAISE:
    case Q63_AVBOX:
        q63_fault(child);
        break;
    case Q63_ERRMODE:
        code = Q63_CODE | q63_inherited_mode;
        break;
    case Q63_WXREPORT:
        q63_child_wxreport();
        break;
    case Q63_SLEEP:
        WaitForSingleObject(q63_stop, Q63_WAIT_MS);
        break;
    case Q63_NULLSI:
    case Q63_NULLPI:
        q63_child_null(child);
        break;
    case Q63_DUPRECV:
        q63_child_duprecv();
        break;
    case Q63_DUPSEND:
        q63_child_dupsend();
        break;
    case Q63_INHEV:
        q63_child_inhev();
        break;
    case Q63_CMDLEN:
        code = (DWORD) lstrlenA(GetCommandLineA());
        break;
    case Q63_PRIO:
        priority = (Q63PriorityCall) q63_kernel("GetPriorityClass");
        code = priority != NULL ? priority(GetCurrentProcess()) : 0;
        break;
    case Q63_WHOAMI:
        q63_child_whoami();
        break;
    case Q63_HEAPNEW:
    case Q63_HEAPLAST:
        q63_child_heap(child);
        break;
    case Q63_FIRSTWIN:
        q63_child_firstwin();
        break;
    case Q63_SERVE:
        q63_child_serve();
        break;
    case Q63_QUICK:
    default:
        break;
    }
    ExitProcess(code);
}

/* ---- Q63PROC's phases ------------------------------------------------------------ */

static void q63_stdh(void)
{
    static const char *tags[4] = {"use_inh", "use_noinh", "nouse_inh", "nouse_noinh"};
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    DWORD index;

    probe_phase("stdh");
    for (index = 0; index < 4; index++) {
        q63_startup(&startup);
        if (index >= 2) {
            startup.dwFlags = 0;
        }
        q63_command_for(q63_path, Q63_STDH, (DWORD) GetStdHandle(STD_OUTPUT_HANDLE));
        if (q63_create(tags[index], q63_path, q63_command, (index & 1) == 0, 0, NULL, &startup,
                       &process)) {
            q63_reap(tags[index], &process);
        }
    }
}

static void q63_dirs(void)
{
    static const char *dirs[5] = {"C:\\W95T\\NODIR", "C:\\W95T\\REV.TXT", "OUT",
                                  "C:\\W95T\\OUT\\", "C:"};
    static const char *tags[5] = {"missing", "file", "relative", "trailing", "drive"};
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    DWORD index;

    probe_phase("dir");
    for (index = 0; index < 5; index++) {
        q63_startup(&startup);
        q63_command_for(q63_path, Q63_REPORT, 0);
        if (q63_create(tags[index], q63_path, q63_command, TRUE, 0, dirs[index], &startup,
                       &process)) {
            q63_reap(tags[index], &process);
        }
    }
}

static void q63_nulls(void)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;

    probe_phase("null");
    if (q63_spawn("null_si", q63_path, Q63_NULLSI, 0, 0, &process)) {
        q63_reap("null_si", &process);
    }
    if (q63_spawn("null_pi", q63_path, Q63_NULLPI, 0, 0, &process)) {
        q63_reap("null_pi", &process);
    }
    /* The program named, no command line: the child finds its role in its
     * environment. */
    SetEnvironmentVariableA("Q63ROLE", "2");
    q63_startup(&startup);
    if (q63_create("app_only", q63_path, NULL, TRUE, 0, NULL, &startup, &process)) {
        q63_reap("app_only", &process);
    }
    SetEnvironmentVariableA("Q63ROLE", NULL);
}

static void q63_startup_fields(void)
{
    static DWORD bigger[32];
    static BYTE reserved[16] = {0x63, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
                                0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F};
    STARTUPINFOA startup;
    STARTUPINFOA *large = (STARTUPINFOA *) bigger;
    PROCESS_INFORMATION process;

    probe_phase("startup");
    q63_startup(&startup);
    startup.cb = 0;
    q63_command_for(q63_path, Q63_REPORT, 0);
    if (q63_create("cb0", q63_path, q63_command, TRUE, 0, NULL, &startup, &process)) {
        q63_reap("cb0", &process);
    }
    probe_zero(bigger, sizeof(bigger));
    q63_startup(large);
    large->cb = sizeof(bigger);
    q63_command_for(q63_path, Q63_REPORT, 0);
    if (q63_create("cb128", q63_path, q63_command, TRUE, 0, NULL, large, &process)) {
        q63_reap("cb128", &process);
    }
    q63_startup(&startup);
    startup.cbReserved2 = sizeof(reserved);
    startup.lpReserved2 = reserved;
    q63_command_for(q63_path, Q63_REPORT, 0);
    if (q63_create("reserved2", q63_path, q63_command, TRUE, 0, NULL, &startup, &process)) {
        q63_reap("reserved2", &process);
    }
    q63_startup(&startup);
    startup.lpDesktop = "WinSta0\\Default";
    q63_command_for(q63_path, Q63_REPORT, 0);
    if (q63_create("desktop", q63_path, q63_command, TRUE, 0, NULL, &startup, &process)) {
        q63_reap("desktop", &process);
    }
}

static void q63_thread_codes(void)
{
    static const DWORD children[2] = {Q63_CALLER, Q63_SIBLING};
    static const char *tags[2] = {"caller", "sibling"};
    PROCESS_INFORMATION process;
    DWORD index;
    DWORD code;
    DWORD answer;

    probe_phase("tcode");
    for (index = 0; index < 2; index++) {
        if (!q63_spawn(tags[index], q63_path, children[index], 0, 0, &process)) {
            continue;
        }
        WaitForSingleObject(process.hProcess, Q63_WAIT_MS);
        code = 0;
        GetExitCodeProcess(process.hProcess, &code);
        probe_start("pcode");
        probe_str("case", tags[index]);
        probe_hex("code", code);
        probe_end();
        code = 0;
        q63_arm();
        answer = (DWORD) GetExitCodeThread(process.hThread, &code);
        /* A thread's code may be a value of the moment: a line of its own. */
        probe_start("tcode");
        probe_str("case", tags[index]);
        probe_u32("r", answer);
        probe_hex("code", code);
        q63_error();
        probe_end();
        q63_reap(tags[index], &process);
    }
}

static void q63_faults(void)
{
    static const DWORD children[3] = {Q63_AV, Q63_UD, Q63_RAISE};
    static const char *tags[3] = {"av", "ud", "raise"};
    static const UINT modes[2] = {SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX,
                                  SEM_NOOPENFILEERRORBOX | SEM_NOGPFAULTERRORBOX};
    PROCESS_INFORMATION process;
    DWORD index;
    UINT previous;

    probe_phase("faults");
    for (index = 0; index < 3; index++) {
        if (q63_spawn(tags[index], q63_path, children[index], 0, 0, &process)) {
            q63_reap(tags[index], &process);
        }
    }
    for (index = 0; index < 2; index++) {
        previous = SetErrorMode(modes[index]);
        probe_start("errmode");
        probe_hex("set", modes[index]);
        probe_hex("prev", previous);
        probe_end();
        if (q63_spawn("errmode", q63_path, Q63_ERRMODE, 0, 0, &process)) {
            q63_reap("errmode", &process);
        }
    }
    SetErrorMode(SEM_NOGPFAULTERRORBOX);
}

static void q63_winexec(void)
{
    static const UINT shows[2] = {SW_SHOWMINNOACTIVE, SW_SHOWNORMAL};
    DWORD index;
    UINT answer;
    DWORD done;

    probe_phase("winexec");
    for (index = 0; index < 2; index++) {
        q63_share_clear();
        q63_command_for(q63_path, Q63_WXREPORT, 0);
        q63_arm();
        answer = WinExec(q63_command, shows[index]);
        /* The answer may be an instance of the moment: a line of its own. */
        probe_start("winexec");
        probe_u32("show", shows[index]);
        probe_u32("r", answer);
        q63_error();
        probe_end();
        done = q63_share_wait(1);
        probe_start("wx_child");
        probe_u32("seen", done);
        if (done != 0) {
            probe_u32("cb", q63_share->value[0]);
            probe_hex("flags", q63_share->value[1]);
            probe_u32("show", q63_share->value[2]);
            probe_u32("cmdlen", q63_share->value[3]);
            probe_u32("out", q63_share->value[4]);
        }
        probe_end();
        Sleep(300);
    }
}

static void q63_open(void)
{
    PROCESS_INFORMATION process;
    HANDLE opened;
    DWORD pid;
    DWORD code = 0;

    probe_phase("open");
    if (q63_spawn("open_ended", q63_path, Q63_QUICK, 0, 0, &process)) {
        pid = process.dwProcessId;
        WaitForSingleObject(process.hProcess, Q63_WAIT_MS);
        q63_arm();
        opened = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
        probe_start("open_ended");
        probe_set("h", opened);
        q63_error();
        if (opened != NULL) {
            probe_hex("wait", WaitForSingleObject(opened, 0));
            GetExitCodeProcess(opened, &code);
            probe_hex("code", code);
            probe_u32("close", (DWORD) CloseHandle(opened));
        }
        probe_end();
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        q63_arm();
        opened = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
        probe_start("open_gone");
        probe_set("h", opened);
        q63_error();
        probe_end();
        if (opened != NULL) {
            CloseHandle(opened);
        }
    }
    q63_arm();
    opened = OpenProcess(PROCESS_ALL_ACCESS, FALSE, 0);
    probe_start("open_zero");
    probe_set("h", opened);
    q63_error();
    probe_end();
    if (opened != NULL) {
        CloseHandle(opened);
    }
    q63_arm();
    opened = OpenProcess(PROCESS_ALL_ACCESS, FALSE, GetCurrentProcessId());
    probe_start("open_self");
    probe_set("h", opened);
    probe_u32("pseudo", (DWORD) (opened == GetCurrentProcess()));
    q63_error();
    if (opened != NULL) {
        probe_hex("wait", WaitForSingleObject(opened, 0));
        probe_u32("close", (DWORD) CloseHandle(opened));
    }
    probe_end();
}

static DWORD WINAPI q63_waiter(LPVOID parameter)
{
    (void) parameter;
    WaitForSingleObject(q63_stop, Q63_WAIT_MS);
    return 0x63;
}

static void q63_suspend_counts(const char *tag, HANDLE thread, Q63ThreadCall suspend)
{
    probe_start(tag);
    q63_arm();
    probe_hex("s1", suspend(thread));
    probe_hex("s2", suspend(thread));
    probe_hex("r1", ResumeThread(thread));
    probe_hex("r2", ResumeThread(thread));
    probe_hex("r3", ResumeThread(thread));
    q63_error();
    probe_end();
}

static void q63_suspend(void)
{
    Q63ThreadCall suspend = (Q63ThreadCall) q63_kernel("SuspendThread");
    PROCESS_INFORMATION process;
    HANDLE thread;
    DWORD id;
    DWORD code = 0;

    probe_phase("suspend");
    if (q63_spawn("never_ran", q63_path, Q63_QUICK, 0, CREATE_SUSPENDED, &process)) {
        q63_arm();
        probe_start("term_held");
        probe_u32("r", (DWORD) TerminateProcess(process.hProcess, Q63_CODE | 0xEE));
        q63_error();
        probe_hex("wait", WaitForSingleObject(process.hProcess, Q63_WAIT_MS));
        GetExitCodeProcess(process.hProcess, &code);
        probe_hex("code", code);
        probe_end();
        q63_arm();
        probe_start("ended_thread");
        probe_hex("resume", ResumeThread(process.hThread));
        q63_error();
        if (suspend != NULL) {
            q63_arm();
            probe_hex("suspend", suspend(process.hThread));
            q63_error();
        }
        probe_end();
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("suspend");
    probe_set("call", (const void *) suspend);
    probe_end();
    if (suspend == NULL) {
        return;
    }
    ResetEvent(q63_stop);
    if (q63_spawn("running", q63_path, Q63_SLEEP, 0, 0, &process)) {
        Sleep(200);
        q63_suspend_counts("susp_child", process.hThread, suspend);
        SetEvent(q63_stop);
        q63_reap("running", &process);
        ResetEvent(q63_stop);
    }
    thread = CreateThread(NULL, 0, q63_waiter, NULL, 0, &id);
    if (thread != NULL) {
        Sleep(100);
        q63_suspend_counts("susp_own", thread, suspend);
        SetEvent(q63_stop);
        WaitForSingleObject(thread, Q63_WAIT_MS);
        CloseHandle(thread);
        ResetEvent(q63_stop);
    }
}

static void q63_dup(void)
{
    SECURITY_ATTRIBUTES security;
    PROCESS_INFORMATION process;
    HANDLE event;
    HANDLE copy;
    HANDLE mine;
    BOOL answer;
    DWORD flags;
    DWORD round;

    probe_phase("dup");
    for (round = 0; round < 2; round++) {
        flags = round == 0 ? DUPLICATE_SAME_ACCESS : DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE;
        event = CreateEventA(NULL, TRUE, FALSE, NULL);
        q63_share_clear();
        if (!q63_spawn("dup_recv", q63_path, Q63_DUPRECV, 0, 0, &process)) {
            CloseHandle(event);
            continue;
        }
        copy = NULL;
        q63_arm();
        answer = DuplicateHandle(GetCurrentProcess(), event, process.hProcess, &copy, 0, FALSE,
                                 flags);
        probe_start("dup_out");
        probe_u32("close", round);
        probe_u32("r", (DWORD) answer);
        q63_error();
        probe_u32("same", (DWORD) (copy == event));
        probe_set("copy", copy);
        probe_end();
        if (q63_share != NULL) {
            q63_share->value[0] = (DWORD) copy;
        }
        SetEvent(q63_go);
        q63_reap("dup_recv", &process);
        probe_start("dup_recv");
        probe_u32("done", q63_share != NULL ? q63_share->done : 0);
        if (q63_share != NULL) {
            probe_u32("r", q63_share->value[1]);
            q63_error_value(q63_share->value[2]);
        }
        probe_end();
        q63_arm();
        probe_start("dup_mine");
        probe_hex("wait", WaitForSingleObject(event, 0));
        q63_error();
        probe_end();
        q63_arm();
        probe_start("dup_close");
        probe_u32("r", (DWORD) CloseHandle(event));
        q63_error();
        probe_end();
    }

    q63_share_clear();
    if (q63_spawn("dup_send", q63_path, Q63_DUPSEND, GetCurrentProcessId(), 0, &process)) {
        q63_share_wait(1);
        probe_start("dup_in");
        probe_u32("done", q63_share != NULL ? q63_share->done : 0);
        if (q63_share != NULL) {
            probe_u32("open", q63_share->value[3]);
            probe_u32("r", q63_share->value[1]);
            q63_error_value(q63_share->value[2]);
            probe_hex("wait", WaitForSingleObject((HANDLE) q63_share->value[0], 0));
            probe_u32("close", (DWORD) CloseHandle((HANDLE) q63_share->value[0]));
        }
        probe_end();
        mine = NULL;
        q63_arm();
        answer = DuplicateHandle(process.hProcess, (HANDLE) (q63_share != NULL ? q63_share->value[4]
                                                                             : 0),
                                 GetCurrentProcess(), &mine, 0, FALSE,
                                 DUPLICATE_SAME_ACCESS | DUPLICATE_CLOSE_SOURCE);
        probe_start("dup_pull");
        probe_u32("r", (DWORD) answer);
        q63_error();
        probe_hex("wait", mine != NULL ? WaitForSingleObject(mine, 0) : 0);
        probe_end();
        if (mine != NULL) {
            CloseHandle(mine);
        }
        SetEvent(q63_go);
        q63_reap("dup_send", &process);
        probe_start("dup_after");
        probe_u32("done", q63_share != NULL ? q63_share->done : 0);
        if (q63_share != NULL) {
            probe_hex("wait", q63_share->value[5]);
            q63_error_value(q63_share->value[6]);
        }
        probe_end();
    }

    probe_zero(&security, sizeof(security));
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;
    event = CreateEventA(&security, TRUE, FALSE, NULL);
    if (q63_spawn("inh_event", q63_path, Q63_INHEV, (DWORD) event, 0, &process)) {
        q63_reap("inh_event", &process);
    }
    probe_start("inh_event");
    probe_hex("wait", WaitForSingleObject(event, 0));
    probe_end();
    CloseHandle(event);
}

static void q63_long_command(const char *tag, DWORD length)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    DWORD used;

    q63_command_for(q63_path, Q63_CMDLEN, 0);
    used = (DWORD) lstrlenA(q63_command);
    used = q63_append(used, " ");
    while (used < length && used + 1 < Q63_COMMAND_CAP) {
        q63_command[used++] = 'x';
    }
    q63_command[used] = '\0';
    q63_startup(&startup);
    if (q63_create(tag, q63_path, q63_command, TRUE, 0, NULL, &startup, &process)) {
        q63_reap(tag, &process);
    }
}

/* A child whose output may go elsewhere says which file it is. */
static void q63_whoami(const char *tag, const char *application)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;

    q63_share_clear();
    q63_startup(&startup);
    if (q63_create(tag, application, q63_command, TRUE, 0, NULL, &startup, &process)) {
        q63_reap(tag, &process);
    }
    probe_start("whoami");
    probe_str("case", tag);
    probe_u32("done", q63_share != NULL ? q63_share->done : 0);
    if (q63_share != NULL && q63_share->done != 0) {
        probe_u32("len", q63_share->value[0]);
        probe_str("tail", q63_share->text);
    }
    probe_end();
}

static void q63_names(void)
{
    static const DWORD classes[4] = {HIGH_PRIORITY_CLASS, IDLE_PRIORITY_CLASS,
                                     REALTIME_PRIORITY_CLASS,
                                     HIGH_PRIORITY_CLASS | IDLE_PRIORITY_CLASS};
    static const char *tags[4] = {"high", "idle", "realtime", "high_idle"};
    Q63CopyCall copy = (Q63CopyCall) q63_kernel("CopyFileA");
    PROCESS_INFORMATION process;
    DWORD index;
    DWORD used;

    probe_phase("names");
    q63_long_command("cmd300", 300);
    q63_long_command("cmd1000", 1000);

    /* No ".EXE" on the program's name, then none in the command line. */
    q63_command_for(q63_path, Q63_CMDLEN, 0);
    {
        STARTUPINFOA startup;

        q63_startup(&startup);
        if (q63_create("app_noext", q63_bare, q63_command, TRUE, 0, NULL, &startup, &process)) {
            q63_reap("app_noext", &process);
        }
        used = q63_append(0, q63_bare);
        used = q63_append(used, " " Q63_CHILD " ");
        q63_append_hex(used, Q63_CMDLEN);
        q63_startup(&startup);
        if (q63_create("cmd_noext", NULL, q63_command, TRUE, 0, NULL, &startup, &process)) {
            q63_reap("cmd_noext", &process);
        }
    }

    /* An unquoted name with a space, with a program at the space's left. */
    CreateDirectoryA(Q63_TMP, NULL);
    CreateDirectoryA(Q63_DIR, NULL);
    CreateDirectoryA(Q63_SPACED, NULL);
    probe_start("copies");
    probe_set("call", (const void *) copy);
    if (copy != NULL) {
        probe_u32("a", (DWORD) copy(q63_path, Q63_DIR "\\A.EXE", FALSE));
        probe_u32("spaced", (DWORD) copy(q63_path, Q63_SPACED "\\Q63PROC.EXE", FALSE));
    }
    probe_end();
    used = q63_append(0, Q63_SPACED "\\Q63PROC.EXE " Q63_CHILD " ");
    q63_append_hex(used, Q63_WHOAMI);
    q63_whoami("unquoted", NULL);
    used = q63_append(0, "\"" Q63_SPACED "\\Q63PROC.EXE\" " Q63_CHILD " ");
    q63_append_hex(used, Q63_WHOAMI);
    q63_whoami("quoted", NULL);
    DeleteFileA(Q63_DIR "\\A.EXE");
    DeleteFileA(Q63_SPACED "\\Q63PROC.EXE");
    RemoveDirectoryA(Q63_SPACED);
    RemoveDirectoryA(Q63_DIR);
    RemoveDirectoryA(Q63_TMP);

    for (index = 0; index < 4; index++) {
        if (q63_spawn(tags[index], q63_path, Q63_PRIO, 0, classes[index], &process)) {
            q63_reap(tags[index], &process);
        }
    }
}

static void q63_heaps(void)
{
    PROCESS_INFORMATION process;

    probe_phase("heap");
    if (q63_spawn("heap_new", q63_path, Q63_HEAPNEW, 0, 0, &process)) {
        q63_reap("heap_new", &process);
    }
    if (q63_spawn("heap_last", q63_path, Q63_HEAPLAST, 0, 0, &process)) {
        q63_reap("heap_last", &process);
    }
}

/* ---- Q63WIN ---------------------------------------------------------------------- */

static void q63_first_windows(void)
{
    static const char *tags[4] = {"maximized", "minimized", "plain", "explicit"};
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    DWORD index;

    probe_phase("firstwin");
    for (index = 0; index < 4; index++) {
        q63_startup(&startup);
        if (index == 0) {
            startup.dwFlags |= STARTF_USESHOWWINDOW;
            startup.wShowWindow = SW_SHOWMAXIMIZED;
        } else if (index == 1 || index == 3) {
            startup.dwFlags |= STARTF_USEPOSITION | STARTF_USESIZE;
            startup.dwX = 100;
            startup.dwY = 120;
            startup.dwXSize = 300;
            startup.dwYSize = 200;
            if (index == 1) {
                startup.dwFlags |= STARTF_USESHOWWINDOW;
                startup.wShowWindow = SW_SHOWMINNOACTIVE;
            }
        }
        q63_command_for(q63_gui, Q63_FIRSTWIN, index == 3 ? 1 : 0);
        if (q63_create(tags[index], q63_gui, q63_command, TRUE, 0, NULL, &startup, &process)) {
            q63_reap(tags[index], &process);
        }
    }
}

static void q63_text_lines(const char *name, HWND window)
{
    static char text[32];
    LRESULT answer;

    probe_zero(text, sizeof(text));
    q63_arm();
    answer = (LRESULT) GetWindowTextA(window, text, sizeof(text));
    probe_start("wtext");
    probe_str("w", name);
    probe_u32("r", (DWORD) answer);
    probe_str("t", text);
    probe_u32("len", (DWORD) GetWindowTextLengthA(window));
    q63_error();
    probe_end();
    probe_zero(text, sizeof(text));
    answer = SendMessageA(window, WM_GETTEXT, sizeof(text), (LPARAM) text);
    probe_start("wmsg");
    probe_str("w", name);
    probe_u32("r", (DWORD) answer);
    probe_str("t", text);
    probe_u32("len", (DWORD) SendMessageA(window, WM_GETTEXTLENGTH, 0, 0));
    probe_end();
}

static void q63_serve(void)
{
    static char text[32];
    PROCESS_INFORMATION process;
    HWND top;
    HWND popup;
    LRESULT answer;

    probe_phase("serve");
    ResetEvent(q63_ready);
    if (!q63_spawn("serve", q63_gui, Q63_SERVE, 0, 0, &process)) {
        return;
    }
    probe_start("ready");
    probe_hex("wait", WaitForSingleObject(q63_ready, 5000));
    probe_end();
    top = FindWindowA(Q63_SERVER_CLASS, "Q63 server");
    popup = FindWindowA(Q63_SERVER_CLASS, "Popup text");
    probe_start("found");
    probe_set("top", top);
    probe_set("popup", popup);
    probe_end();
    if (top != NULL) {
        answer = SendMessageA(top, Q63_SENT, 5, 7);
        probe_start("sent");
        probe_u32("r", (DWORD) answer);
        probe_end();
        q63_text_lines("top", top);
        q63_text_lines("button", GetDlgItem(top, 101));
        q63_text_lines("static", GetDlgItem(top, 102));
        q63_text_lines("edit", GetDlgItem(top, 103));
        q63_text_lines("edit_set", GetDlgItem(top, 104));
        if (popup != NULL) {
            q63_text_lines("popup", popup);
        }
        answer = SendMessageA(top, WM_SETTEXT, 0, (LPARAM) "Q63 renamed");
        probe_zero(text, sizeof(text));
        GetWindowTextA(top, text, sizeof(text));
        probe_start("settext");
        probe_u32("r", (DWORD) answer);
        probe_str("t", text);
        probe_end();
        PostMessageA(top, WM_CLOSE, 0, 0);
    }
    q63_reap("serve", &process);
}

static void q63_rects(void)
{
    static const int places[4][4] = {
        {0, 0, 100, 200}, {10, 20, 20, 40}, {0, 0, 640, 480}, {-5, -5, 55, 1000}};
    WNDCLASSA kind;
    RECT rect;
    HWND window;
    DWORD index;
    DWORD answer;

    probe_phase("rects");
    probe_zero(&kind, sizeof(kind));
    kind.lpfnWndProc = DefWindowProcA;
    kind.hInstance = q63_instance;
    kind.lpszClassName = Q63_RECT_CLASS;
    RegisterClassA(&kind);
    for (index = 0; index < 4; index++) {
        window = CreateWindowA(Q63_RECT_CLASS, "", WS_POPUP, places[index][0], places[index][1],
                               places[index][2], places[index][3], NULL, NULL, q63_instance, NULL);
        probe_zero(&rect, sizeof(rect));
        answer = (DWORD) GetWindowRect(window, &rect);
        probe_start("rect");
        probe_hex("r", answer);
        probe_rect("rc", &rect);
        probe_zero(&rect, sizeof(rect));
        probe_hex("client_r", (DWORD) GetClientRect(window, &rect));
        probe_end();
        DestroyWindow(window);
    }
}

/* ---- Q63RISK --------------------------------------------------------------------- */

static int q63_is_box(HWND window)
{
    char name[16];

    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, "#32770") == 0 && IsWindowVisible(window);
}

static BOOL CALLBACK q63_snapshot_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q63_is_box(window) && q63_seen_count < Q63_SEEN) {
        q63_seen[q63_seen_count++] = window;
    }
    return TRUE;
}

/* Boxes already on the screen are not this case's. */
static void q63_snapshot(void)
{
    q63_seen_count = 0;
    q63_box_count = 0;
    EnumWindows(q63_snapshot_one, 0);
}

/* A box's buttons: the first, and the one that says OK, which a loader's box has alone. */
typedef struct Q63Buttons
{
    HWND first;
    HWND ok;
} Q63Buttons;

static BOOL CALLBACK q63_find_button(HWND window, LPARAM parameter)
{
    Q63Buttons *buttons = (Q63Buttons *) parameter;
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

static BOOL CALLBACK q63_watch_one(HWND window, LPARAM parameter)
{
    DWORD index;
    DWORD pid = 0;
    Q63Box *box;

    (void) parameter;
    if (!q63_is_box(window)) {
        return TRUE;
    }
    for (index = 0; index < q63_seen_count; index++) {
        if (q63_seen[index] == window) {
            return TRUE;
        }
    }
    for (index = 0; index < q63_box_count; index++) {
        if (q63_box_windows[index] == window) {
            return TRUE;
        }
    }
    if (q63_box_count >= Q63_BOXES) {
        return TRUE;
    }
    box = &q63_boxes[q63_box_count];
    q63_box_windows[q63_box_count] = window;
    q63_box_count++;
    probe_zero(box, sizeof(*box));
    GetWindowTextA(window, box->title, sizeof(box->title));
    GetWindowThreadProcessId(window, &pid);
    box->whose = pid == GetCurrentProcessId() ? 1 : pid == q63_watch_pid ? 2 : 3;
    return TRUE;
}

/* Closes each new box: WM_CLOSE first, then IDCANCEL, IDOK and a click on
 * its OK button, or its first, a round of 250 ms each. */
static DWORD WINAPI q63_watchdog(LPVOID parameter)
{
    DWORD round = 0;
    DWORD index;
    HWND window;
    Q63Buttons buttons;

    (void) parameter;
    while (!q63_watch_stop && round < Q63_WATCH_ROUNDS) {
        EnumWindows(q63_watch_one, 0);
        for (index = 0; index < q63_box_count; index++) {
            window = q63_box_windows[index];
            if (window == NULL) {
                continue;
            }
            if (!IsWindow(window)) {
                q63_box_windows[index] = NULL;
                continue;
            }
            q63_boxes[index].round++;
            switch (q63_boxes[index].round) {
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
                EnumChildWindows(window, q63_find_button, (LPARAM) &buttons);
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

static HANDLE q63_watch_start(void)
{
    DWORD id;

    q63_snapshot();
    q63_watch_pid = 0;
    q63_watch_stop = 0;
    return CreateThread(NULL, 0, q63_watchdog, NULL, 0, &id);
}

/* Every box the watch saw is gone. */
static int q63_boxes_gone(void)
{
    DWORD index;

    for (index = 0; index < q63_box_count; index++) {
        if (q63_box_windows[index] != NULL) {
            return 0;
        }
    }
    return 1;
}

/*
 * A loader's box comes after CreateProcessA has failed, on its own (run 5:
 * "missing" and "dll" returned, then their boxes came up with no watch left).
 * The watch goes on until every box it saw has gone, or, when none came,
 * until Q63_LINGER_MS have passed; for Q63_WATCH_MS at most.
 */
static void q63_watch_end(HANDLE thread)
{
    DWORD index;
    DWORD waited;

    for (waited = 0; thread != NULL && waited < Q63_WATCH_MS; waited += 250) {
        if (q63_box_count != 0 ? q63_boxes_gone() : waited >= Q63_LINGER_MS) {
            break;
        }
        Sleep(250);
    }
    q63_watch_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    for (index = 0; index < q63_box_count; index++) {
        probe_start("box");
        probe_u32("n", index);
        probe_u32("whose", q63_boxes[index].whose);
        probe_u32("closes", q63_boxes[index].round);
        probe_u32("gone", (DWORD) (q63_box_windows[index] == NULL));
        probe_str("t", q63_boxes[index].title);
        probe_end();
    }
}

/* A program that cannot load, with and without SEM_FAILCRITICALERRORS. */
static void q63_cannot_load(const char *tag, const char *program, const char *directory)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    HANDLE watch;
    DWORD used;

    if (q63_late(tag)) {
        return;
    }
    used = q63_append(0, "\"");
    used = q63_append(used, program);
    q63_append(used, "\"");
    q63_startup(&startup);
    watch = q63_watch_start();
    if (q63_create(tag, program, q63_command, TRUE, 0, directory, &startup, &process)) {
        q63_watch_pid = process.dwProcessId;
        q63_reap(tag, &process);
    }
    q63_watch_end(watch);
}

static void q63_risky(void)
{
    static char copy_path[MAX_PATH];
    Q63CopyCall copy = (Q63CopyCall) q63_kernel("CopyFileA");
    PROCESS_INFORMATION process;
    HANDLE watch;
    DWORD round;
    BOOL copied = FALSE;

    q63_copy_text(copy_path, 0, MAX_PATH, Q63_DIR "\\Q63INIT.EXE");
    CreateDirectoryA(Q63_TMP, NULL);
    CreateDirectoryA(Q63_DIR, NULL);
    if (copy != NULL) {
        copied = copy(q63_init, copy_path, FALSE);
    }
    probe_start("copies");
    probe_set("call", (const void *) copy);
    probe_u32("init", (DWORD) copied);
    probe_end();
    for (round = 0; round < 2; round++) {
        probe_phase(round == 0 ? "load_quiet" : "load_boxes");
        SetErrorMode(round == 0 ? SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX
                                : SEM_NOGPFAULTERRORBOX);
        q63_cannot_load("init", q63_init, NULL);
        q63_cannot_load("missing", copy_path, Q63_DIR);
        q63_cannot_load("dll", q63_dll, NULL);
    }
    SetErrorMode(SEM_NOGPFAULTERRORBOX);
    DeleteFileA(copy_path);
    RemoveDirectoryA(Q63_DIR);
    RemoveDirectoryA(Q63_TMP);

    probe_phase("faultbox");
    if (q63_late("faultbox")) {
        return;
    }
    watch = q63_watch_start();
    if (q63_spawn("av_box", q63_path, Q63_AVBOX, 0, 0, &process)) {
        q63_watch_pid = process.dwProcessId;
        q63_reap("av_box", &process);
    }
    q63_watch_end(watch);
}

/* ---- the entry ------------------------------------------------------------------ */

static DWORD q63_role(void)
{
    char role[16];

    if (probe_has_argument(Q63_CHILD)) {
        return probe_argument_hex(Q63_CHILD);
    }
    probe_zero(role, sizeof(role));
    if (GetEnvironmentVariableA("Q63ROLE", role, sizeof(role)) != 0 && role[0] >= '1' &&
        role[0] <= '9') {
        return (DWORD) (role[0] - '0');
    }
    return 0;
}

void w95t_entry(void)
{
    DWORD length;
    DWORD role;
    char depth[8];

    /* What the parent's error mode left this process, before it changes. */
    q63_inherited_mode = SetErrorMode(SEM_NOGPFAULTERRORBOX);
    if (probe_has_argument(Q63_WINDOWS)) {
        q63_id = Q63_WIN_ID;
        q63_kind = 1;
        q63_mode = " " Q63_WINDOWS;
    } else if (probe_has_argument(Q63_RISKY)) {
        q63_id = Q63_RISK_ID;
        q63_kind = 2;
        q63_mode = " " Q63_RISKY;
    }
    probe_begin(q63_id);
    q63_instance = GetModuleHandleA(NULL);
    length = GetModuleFileNameA(NULL, q63_path, MAX_PATH);
    q63_beside(q63_gui, "Q63GUI.EXE");
    q63_beside(q63_init, "Q63INIT.EXE");
    q63_beside(q63_dll, "Q63DLL.DLL");
    q63_beside(q63_bare, "Q63PROC");
    q63_share_open();
    role = q63_role();
    if (role != 0) {
        q63_child(role);
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA("Q63DEPTH", depth, sizeof(depth)) != 0) {
        /* Started again without its words: never run the probe twice. */
        ExitProcess(Q63_CODE | 0xEE);
    }
    SetEnvironmentVariableA("Q63DEPTH", "1");
    probe_check(length != 0 && length < MAX_PATH, "module_path");
    probe_check(q63_share != NULL && q63_go != NULL && q63_stop != NULL, "shared");
    q63_started = GetTickCount();
    if (q63_kind == 1) {
        q63_first_windows();
        if (!q63_late("serve")) {
            q63_serve();
        }
        q63_rects();
    } else if (q63_kind == 2) {
        q63_risky();
    } else {
        q63_stdh();
        q63_dirs();
        q63_nulls();
        q63_startup_fields();
        q63_thread_codes();
        q63_faults();
        if (!q63_late("winexec")) {
            q63_winexec();
        }
        q63_open();
        if (!q63_late("suspend")) {
            q63_suspend();
        }
        if (!q63_late("dup")) {
            q63_dup();
        }
        if (!q63_late("names")) {
            q63_names();
        }
        if (!q63_late("heap")) {
            q63_heaps();
        }
    }
    probe_finish();
}
