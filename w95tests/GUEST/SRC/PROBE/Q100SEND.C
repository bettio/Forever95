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
 * Sends between threads and processes, a thread's end and DDEML's answers:
 * what the folders2 group and run 11 left open (B7). A windowed program; four
 * entries share it, each with its own trace:
 *
 *   Q100SEND (/burst): a burst of 40 sends to a window whose thread is busy
 *     (it peeks for messages and counts between peeks), idle in GetMessageA,
 *     or waiting in MsgWaitForMultipleObjects for QS_SENDMESSAGE, from this
 *     program's first thread and from a child process (/q100sk), twice each:
 *     how long each send takes and how far the receiver counted between its
 *     answer and the sender's next instruction (does the sender get the CPU
 *     back at each answer? Q98NOT's masked n1). MessageBoxA run from inside
 *     the dispatch of a posted message and of a posted WM_KEYDOWN, and called
 *     directly, MB_OKCANCEL and the lone-OK MB_OK, each ended by WM_COMMAND
 *     IDOK posted from another thread: what it answers and what ended it.
 *     AllocConsole on a child's second thread (/q100ak): the console window
 *     found by its class and the child's process id, and whose thread it
 *     says it is, while that thread runs and after it ended;
 *   Q100LOOP (/loops): while this thread runs a TrackPopupMenu loop, a
 *     keyboard move (SC_MOVE) and size (SC_SIZE) loop, and a move loop held
 *     by the mouse on the caption, another thread posts, sends a notice and
 *     sends with SendMessageTimeoutA: answered inside the loop, after it, or
 *     not at all. Each kind twice; each loop ends by Escape or the button
 *     let go, from PROBEIN's helper;
 *   Q100TEND (/thrend), in the very last block: a second thread ends while its
 *     window holds the activation, and while this thread's does, its windows
 *     left alive (two shown, one hidden, a child, a popup this thread owns, a
 *     child of this thread's window), with a popup of this thread owned by its
 *     window: what its windows are told as it ends, which of them live on,
 *     what this thread's windows are told, who is active after, and what the
 *     shell window hears. This program's window takes the shell window's role
 *     (type 2) meanwhile, with ARW_HIDE set as Q95HOOK2's exiter had it, so
 *     that Program Manager is never told to leave its icon; both are put back;
 *   Q100DDE (/dde3): XTYP_XACT_COMPLETE's hData, as a value, for REQUEST,
 *     POKE, ADVSTART, ADVSTOP and EXECUTE made with TIMEOUT_ASYNC, and for
 *     an EXECUTE and a POKE the server refuses and an EXECUTE it answers
 *     busy; DdeGetLastError after each, and DdeGetData on the value after;
 *     then DdeInitializeA again with CBF_SKIP_DISCONNECTS with no error left
 *     pending, and with one a failing DdeGetData left: which of the two the
 *     0x4006 Q97DDE2 read after its re-initialisation was.
 *
 * Every send that crosses to another process comes from a child, as run 9's
 * Q91SEND died inside its own send. Children never write a line: they leave
 * what they saw in the shared block Q100SNSH and end themselves. Only the
 * first thread writes lines; the others record in arrays it prints. Times are
 * timeGetTime's where WINMM has it ("tick=1" marks GetTickCount's).
 */

#include "PROBEIN.H"
#include "PROBEPX.H"
#include "W95X.H"

/* After windows.h, which PROBE.H includes. */
#include <dde.h>
#include <ddeml.h>

#define SEND_ID "Q100SEND"
#define LOOP_ID "Q100LOOP"
#define TEND_ID "Q100TEND"
#define DDE_ID "Q100DDE"

/* No mode word holds another, and no child's word holds a mode's. */
#define SEND_W_BURST "/burst"
#define SEND_W_LOOPS "/loops"
#define SEND_W_TEND "/thrend"
#define SEND_W_DDE "/dde3"
#define SEND_W_SENDER "/q100sk"
#define SEND_W_ALLOC "/q100ak"

#define SEND_DEPTH "Q100SDEPTH"
#define SEND_CODE 0xA3000000UL
#define SEND_SHARE_NAME "Q100SNSH"
#define SEND_SHARE_SIZE 4096
#define SEND_SENTINEL 0xA3A3UL
#define SEND_LATE_MS 27000
#define SEND_SETTLE_MS 150
#define SEND_KID_LIFE_MS 20000

#define SEND_MAIN_CLASS "W95T_Q100SM"
#define SEND_RECV_CLASS "W95T_Q100SR"
#define SEND_THREAD_CLASS "W95T_Q100ST"
#define SEND_SHELL_CLASS "W95T_Q100SS"
#define SEND_DDE_CLASS "W95T_Q100SD"

#define SEND_PING (WM_USER + 0x1A0)
#define SEND_NUDGE (WM_USER + 0x1A1)
#define SEND_BOX (WM_USER + 0x1A2)
#define LOOP_POSTED (WM_USER + 0x1A3)
#define LOOP_NOTE (WM_USER + 0x1A4)
#define LOOP_SEND (WM_USER + 0x1A5)
#define TEND_MAKE (WM_USER + 0x1A6)
#define DDE_END_TALK (WM_USER + 0x1A7)

/* The 1994 headers predate these. */
#ifndef WM_ENTERSIZEMOVE
#define WM_ENTERSIZEMOVE 0x0231
#define WM_EXITSIZEMOVE 0x0232
#endif
#ifndef QS_SENDMESSAGE
#define QS_SENDMESSAGE 0x0040
#endif
#ifndef SPI_SETMINIMIZEDMETRICS
#define SPI_SETMINIMIZEDMETRICS 0x002C
#endif
#define SEND_ARW_HIDE 0x0008

typedef DWORD(WINAPI *SendClock)(void);
typedef BOOL(WINAPI *SendShellHook)(HWND window, DWORD type);

static const char *send_id = SEND_ID;
static HINSTANCE send_instance;
static DWORD send_started;
static DWORD send_main_tid;
static SendClock send_clock;
static HWND send_home;
static char send_text[40];

/* ---- the shared block --------------------------------------------------------------------- */

#define SEND_BURST_N 40

typedef struct SendShare
{
    /* The busy receiver's count, read by any sender. */
    volatile LONG work;
    /* The sender child's burst. */
    volatile DWORD target;
    volatile DWORD sender_go;
    volatile DWORD sender_done;
    volatile DWORD sender_ready;
    DWORD sender_tick;
    DWORD elapsed[SEND_BURST_N];
    DWORD gap[SEND_BURST_N];
    /* The console child. */
    volatile DWORD alloc_done;
    DWORD alloc_r;
    DWORD alloc_error;
    DWORD alloc_found[2];
    DWORD alloc_tid[2];
    DWORD alloc_pid[2];
    DWORD alloc_visible[2];
    DWORD alloc_free;
    DWORD alloc_gone;
    DWORD alloc_waited;
    RECT alloc_rect;
    char alloc_title[28];
    char alloc_class[16];
} SendShare;

static SendShare *send_share;

/* ---- helpers --------------------------------------------------------------------------------- */

static DWORD send_now(void)
{
    return send_clock != NULL ? send_clock() : GetTickCount();
}

static void send_clock_bind(void)
{
    HMODULE winmm = LoadLibraryA("WINMM.DLL");

    send_clock = winmm != NULL ? (SendClock) GetProcAddress(winmm, "timeGetTime") : NULL;
}

static void send_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static int send_late(const char *what)
{
    if (GetTickCount() - send_started < SEND_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void send_error(const char *key, DWORD error)
{
    if (error == SEND_SENTINEL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

static SendShare *send_map(void)
{
    HANDLE mapping = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0,
                                        SEND_SHARE_SIZE, SEND_SHARE_NAME);

    if (mapping == NULL) {
        return NULL;
    }
    return (SendShare *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
}

static void send_register(const char *name, WNDPROC proc)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = send_instance;
    wc.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

/* A child that ends by itself, ended past @p ms. Its exit code; *killed when it was ended. */
static DWORD send_kid_wait(HANDLE process, DWORD ms, int *killed)
{
    DWORD start = GetTickCount();
    DWORD code = 0;

    *killed = 0;
    if (process == NULL) {
        return 0;
    }
    while (WaitForSingleObject(process, 20) != WAIT_OBJECT_0) {
        send_pump(0);
        if (GetTickCount() - start >= ms) {
            if (send_home != NULL) {
                SetForegroundWindow(send_home);
                send_pump(50);
            }
            TerminateProcess(process, 0xDEAD);
            WaitForSingleObject(process, 2000);
            *killed = 1;
            break;
        }
    }
    GetExitCodeProcess(process, &code);
    CloseHandle(process);
    return code;
}

/* Sorts a few values in place: a burst's 40 at most. */
static void send_sort(DWORD *values, DWORD count)
{
    DWORD index;
    DWORD inner;
    DWORD value;

    for (index = 1; index < count; index++) {
        value = values[index];
        for (inner = index; inner > 0 && values[inner - 1] > value; inner--) {
            values[inner] = values[inner - 1];
        }
        values[inner] = value;
    }
}

/* ======================================================================================== */
/* Q100SEND: the burst                                                                       */
/* ======================================================================================== */

#define SEND_R_IDLE 0
#define SEND_R_BUSY 1
#define SEND_R_WAIT 2

static HWND send_r;
static HANDLE send_r_thread;
static HANDLE send_r_ready;
static HANDLE send_never;
static volatile LONG send_r_mode;
static volatile LONG send_r_quit;
static volatile LONG send_r_wakes;
static volatile LONG send_r_timeouts;

static LRESULT CALLBACK send_r_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == SEND_PING) {
        return (LRESULT) send_share->work;
    }
    if (message == SEND_NUDGE) {
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/*
 * The receiver: busy, it peeks and counts in turn and never sleeps; idle, it
 * waits in GetMessageA; waiting, in MsgWaitForMultipleObjects for a send,
 * then peeks. A mode is taken up at the next nudge.
 */
static DWORD WINAPI send_r_main(LPVOID parameter)
{
    MSG message;
    LONG mode;
    DWORD answer;
    int spin;

    (void) parameter;
    send_r = CreateWindowA(SEND_RECV_CLASS, "Q100 r", WS_POPUP, 0, 0, 10, 10, NULL, NULL,
                           send_instance, NULL);
    SetEvent(send_r_ready);
    while (!send_r_quit) {
        mode = send_r_mode;
        if (mode == SEND_R_BUSY) {
            while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
                DispatchMessageA(&message);
            }
            for (spin = 0; spin < 64; spin++) {
                send_share->work++;
            }
        } else if (mode == SEND_R_WAIT) {
            answer = MsgWaitForMultipleObjects(1, &send_never, FALSE, 200, QS_SENDMESSAGE);
            if (answer == WAIT_OBJECT_0 + 1) {
                send_r_wakes++;
            } else if (answer == WAIT_TIMEOUT) {
                send_r_timeouts++;
            }
            while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
                DispatchMessageA(&message);
            }
        } else if (GetMessageA(&message, NULL, 0, 0) > 0) {
            DispatchMessageA(&message);
        } else {
            break;
        }
    }
    if (send_r != NULL) {
        DestroyWindow(send_r);
    }
    return 0;
}

static void send_r_set(LONG mode)
{
    send_r_mode = mode;
    if (send_r != NULL) {
        PostMessageA(send_r, SEND_NUDGE, 0, 0);
    }
    send_pump(50);
}

/* The burst's summary: elapsed times and the receiver's count between its answer and ours. */
static void send_burst_lines(const char *tag, const DWORD *elapsed, const DWORD *gap, DWORD count,
                             DWORD total, int tick)
{
    static DWORD sorted[SEND_BURST_N];
    DWORD index;
    DWORD zero = 0;
    DWORD slow = 0;

    for (index = 0; index < count; index++) {
        sorted[index] = elapsed[index];
        if (elapsed[index] >= 10) {
            slow++;
        }
    }
    send_sort(sorted, count);
    probe_start("bu");
    probe_str("c", tag);
    probe_u32("n", count);
    probe_u32("tot", total);
    if (count != 0) {
        probe_u32("emin", sorted[0]);
        probe_u32("emed", sorted[count / 2]);
        probe_u32("emax", sorted[count - 1]);
    }
    probe_u32("slow", slow);
    if (tick) {
        probe_u32("tick", 1);
    }
    probe_end();
    for (index = 0; index < count; index++) {
        sorted[index] = gap[index];
        if (gap[index] == 0) {
            zero++;
        }
    }
    send_sort(sorted, count);
    probe_start("bug");
    probe_str("c", tag);
    if (count != 0) {
        probe_u32("gmin", sorted[0]);
        probe_u32("gmed", sorted[count / 2]);
        probe_u32("gmax", sorted[count - 1]);
    }
    probe_u32("g0", zero);
    probe_end();
    probe_start("bue");
    probe_str("c", tag);
    for (index = 0; index < 8 && index < count; index++) {
        char key[4];

        key[0] = 'e';
        key[1] = (char) ('0' + index);
        key[2] = '\0';
        probe_u32(key, elapsed[index]);
    }
    probe_end();
}

/* 40 sends from this thread, each timed, the receiver's count read at once after each. */
static void send_burst_here(const char *tag, LONG mode)
{
    static DWORD elapsed[SEND_BURST_N];
    static DWORD gap[SEND_BURST_N];
    DWORD index;
    DWORD start;
    DWORD before;
    LONG answer;

    if (send_late(tag)) {
        return;
    }
    send_r_wakes = 0;
    send_r_timeouts = 0;
    send_r_set(mode);
    start = send_now();
    for (index = 0; index < SEND_BURST_N; index++) {
        before = send_now();
        answer = (LONG) SendMessageA(send_r, SEND_PING, index, 0);
        elapsed[index] = send_now() - before;
        gap[index] = (DWORD) (send_share->work - answer);
    }
    send_burst_lines(tag, elapsed, gap, SEND_BURST_N, send_now() - start, send_clock == NULL);
    send_r_set(SEND_R_IDLE);
    if (mode == SEND_R_WAIT) {
        probe_start("buw");
        probe_str("c", tag);
        probe_u32("wakes", (DWORD) send_r_wakes);
        probe_u32("tos", (DWORD) send_r_timeouts);
        probe_end();
    }
}

/* The sender child: the same burst, from another process, to this program's receiver. */
static void send_sender_kid(void)
{
    DWORD start = GetTickCount();
    DWORD index;
    DWORD before;
    LONG answer;
    HWND target;

    send_share = send_map();
    if (send_share == NULL) {
        ExitProcess(SEND_CODE | 0x5EF);
    }
    send_clock_bind();
    target = (HWND) send_share->target;
    /* The thread's first USER call, before anything is timed. */
    IsWindow(target);
    send_share->sender_ready = 1;
    while (!send_share->sender_go && GetTickCount() - start < SEND_KID_LIFE_MS) {
        Sleep(10);
    }
    if (send_share->sender_go) {
        for (index = 0; index < SEND_BURST_N; index++) {
            before = send_now();
            answer = (LONG) SendMessageA(target, SEND_PING, index, 0);
            send_share->elapsed[index] = send_now() - before;
            send_share->gap[index] = (DWORD) (send_share->work - answer);
        }
        send_share->sender_tick = send_clock == NULL;
        send_share->sender_done = 1;
    }
    ExitProcess(SEND_CODE | 0x501);
}

static void send_burst_there(const char *tag, LONG mode)
{
    PROCESS_INFORMATION process;
    DWORD start;
    DWORD total = 0;
    DWORD code;
    int killed = 0;
    BOOL spawned;

    if (send_late(tag)) {
        return;
    }
    send_share->target = (DWORD) send_r;
    send_share->sender_go = 0;
    send_share->sender_done = 0;
    send_share->sender_ready = 0;
    spawned = probe_spawn_self(SEND_W_SENDER, &process);
    if (!spawned) {
        probe_start("bu");
        probe_str("c", tag);
        probe_str("r", "nospawn");
        probe_end();
        return;
    }
    CloseHandle(process.hThread);
    start = GetTickCount();
    while (!send_share->sender_ready && GetTickCount() - start < 4000) {
        send_pump(20);
    }
    send_r_set(mode);
    start = send_now();
    send_share->sender_go = 1;
    while (!send_share->sender_done && send_now() - start < 8000) {
        Sleep(20);
    }
    total = send_now() - start;
    send_r_set(SEND_R_IDLE);
    code = send_kid_wait(process.hProcess, 3000, &killed);
    probe_start("kid");
    probe_str("c", tag);
    probe_u32("ready", (DWORD) send_share->sender_ready);
    probe_u32("done", (DWORD) send_share->sender_done);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
    if (send_share->sender_done) {
        send_burst_lines(tag, send_share->elapsed, send_share->gap, SEND_BURST_N, total,
                         (int) send_share->sender_tick);
    }
}

static void send_bursts(void)
{
    DWORD run;
    char tag[8];

    send_never = CreateEventA(NULL, TRUE, FALSE, NULL);
    send_r_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    send_r_mode = SEND_R_IDLE;
    send_r_quit = 0;
    send_r_thread = CreateThread(NULL, 0, send_r_main, NULL, 0, NULL);
    if (send_r_thread != NULL) {
        WaitForSingleObject(send_r_ready, 5000);
    }
    probe_start("recv");
    probe_u32("made", (DWORD) (send_r != NULL));
    probe_u32("clock", (DWORD) (send_clock != NULL));
    probe_end();
    if (send_r == NULL) {
        return;
    }
    for (run = 1; run <= 2; run++) {
        tag[0] = 't';
        tag[2] = (char) ('0' + run);
        tag[3] = '\0';
        tag[1] = 'b';
        send_burst_here(tag, SEND_R_BUSY);
        tag[1] = 'i';
        send_burst_here(tag, SEND_R_IDLE);
        tag[1] = 'w';
        send_burst_here(tag, SEND_R_WAIT);
        tag[0] = 'p';
        tag[1] = 'b';
        send_burst_there(tag, SEND_R_BUSY);
        tag[1] = 'i';
        send_burst_there(tag, SEND_R_IDLE);
    }
    send_r_quit = 1;
    PostMessageA(send_r, SEND_NUDGE, 0, 0);
    if (send_r_thread != NULL) {
        WaitForSingleObject(send_r_thread, 3000);
        CloseHandle(send_r_thread);
        send_r_thread = NULL;
    }
    CloseHandle(send_r_ready);
    CloseHandle(send_never);
    send_r = NULL;
}

/* ---- MessageBoxA ended by another thread's posted IDOK
 * ------------------------------------------- */

#define SEND_BOX_DIRECT 0
#define SEND_BOX_POSTED 1
#define SEND_BOX_KEY 2
#define SEND_BOX_TITLE "Q100 box"

static volatile UINT send_box_type;
static volatile int send_box_answered;
static volatile int send_box_answer;
static volatile DWORD send_box_elapsed;
/* What the helper saw and did: the box found, foreground, owned by us; which post ended it. */
static volatile DWORD send_box_found;
static volatile DWORD send_box_front;
static volatile DWORD send_box_owner;
static volatile DWORD send_box_end;
static volatile DWORD send_box_wait;
static volatile LONG send_box_stop;

static void send_box_run(void)
{
    DWORD start = send_now();

    send_box_answer = MessageBoxA(send_home, "Q100 box text", SEND_BOX_TITLE, send_box_type);
    send_box_elapsed = send_now() - start;
    send_box_answered = 1;
}

/*
 * The helper: once the box is up, WM_COMMAND IDOK posted to it; if it is
 * still up a second later, IDCANCEL; then WM_CLOSE. send_box_end says which
 * was the last post (1, 2, 3; 0 if the box never came).
 */
static DWORD WINAPI send_box_helper(LPVOID parameter)
{
    DWORD start = GetTickCount();
    HWND box = NULL;
    DWORD round;

    (void) parameter;
    while (box == NULL && !send_box_stop && GetTickCount() - start < 3000) {
        Sleep(20);
        box = FindWindowA(NULL, SEND_BOX_TITLE);
        if (box != NULL && !IsWindowVisible(box)) {
            box = NULL;
        }
    }
    if (box == NULL) {
        return 0;
    }
    send_box_found = 1;
    send_box_wait = GetTickCount() - start;
    send_box_front = GetForegroundWindow() == box;
    send_box_owner = GetWindow(box, GW_OWNER) == send_home;
    for (round = 1; round <= 3 && IsWindow(box) && !send_box_stop; round++) {
        send_box_end = round;
        if (round == 1) {
            PostMessageA(box, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), 0);
        } else if (round == 2) {
            PostMessageA(box, WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED), 0);
        } else {
            PostMessageA(box, WM_CLOSE, 0, 0);
        }
        start = GetTickCount();
        while (IsWindow(box) && GetTickCount() - start < 1000) {
            Sleep(20);
        }
    }
    return 0;
}

static void send_box_case(const char *tag, int how, UINT type)
{
    HANDLE helper;
    DWORD start;

    if (send_late(tag)) {
        return;
    }
    send_box_type = type;
    send_box_answered = 0;
    send_box_answer = -1;
    send_box_elapsed = 0;
    send_box_found = 0;
    send_box_front = 0;
    send_box_owner = 0;
    send_box_end = 0;
    send_box_wait = 0;
    send_box_stop = 0;
    SetForegroundWindow(send_home);
    send_pump(SEND_SETTLE_MS);
    helper = CreateThread(NULL, 0, send_box_helper, NULL, 0, NULL);
    if (how == SEND_BOX_DIRECT) {
        send_box_run();
    } else if (how == SEND_BOX_POSTED) {
        PostMessageA(send_home, SEND_BOX, 0, 0);
    } else {
        /* F2, as the label edit's rename refusal was opened. */
        PostMessageA(send_home, WM_KEYDOWN, VK_F2, 0x003C0001L);
    }
    start = GetTickCount();
    while (!send_box_answered && GetTickCount() - start < 6000) {
        send_pump(20);
    }
    send_box_stop = 1;
    if (helper != NULL) {
        WaitForSingleObject(helper, 3000);
        CloseHandle(helper);
    }
    probe_start("box");
    probe_str("c", tag);
    probe_str("how", how == SEND_BOX_DIRECT ? "direct" : how == SEND_BOX_POSTED ? "post" : "key");
    probe_hex("t", type);
    probe_u32("done", (DWORD) send_box_answered);
    probe_s32("r", (long) send_box_answer);
    probe_u32("found", send_box_found);
    probe_u32("fg", send_box_front);
    probe_u32("own", send_box_owner);
    probe_u32("end", send_box_end);
    probe_end();
    probe_start("boxt");
    probe_str("c", tag);
    probe_u32("wait", send_box_wait);
    probe_u32("el", send_box_elapsed);
    probe_end();
}

static void send_boxes(void)
{
    send_box_case("bd_oc", SEND_BOX_DIRECT, MB_OKCANCEL);
    send_box_case("bp_oc", SEND_BOX_POSTED, MB_OKCANCEL);
    send_box_case("bk_oc", SEND_BOX_KEY, MB_OKCANCEL);
    send_box_case("bp_ok", SEND_BOX_POSTED, MB_OK);
    send_box_case("bk_ok", SEND_BOX_KEY, MB_OK);
}

/* ---- AllocConsole on a child's second thread ------------------------------------------------- */

static DWORD send_alloc_first;
static volatile DWORD send_alloc_second;
static HANDLE send_alloc_made;
static HANDLE send_alloc_go;
static HWND send_alloc_window;

typedef struct SendSeek
{
    DWORD pid;
    HWND found;
} SendSeek;

static BOOL CALLBACK send_seek_console(HWND window, LPARAM parameter)
{
    SendSeek *seek = (SendSeek *) parameter;
    char name[8];
    DWORD pid = 0;

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    GetWindowThreadProcessId(window, &pid);
    if (lstrcmpiA(name, "tty") == 0 && pid == seek->pid) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

/* This process's console window, by class and process id, looked for up to 2.5 s. */
static HWND send_find_console(void)
{
    SendSeek seek;
    DWORD start = GetTickCount();

    seek.pid = GetCurrentProcessId();
    seek.found = NULL;
    while (seek.found == NULL && GetTickCount() - start < 2500) {
        EnumWindows((WNDENUMPROC) send_seek_console, (LPARAM) &seek);
        if (seek.found == NULL) {
            Sleep(100);
        }
    }
    send_share->alloc_waited = GetTickCount() - start;
    return seek.found;
}

/* 1 the thread that made the console, 2 the first thread, 3 another, 0 none. */
static DWORD send_relation(DWORD thread)
{
    if (thread == 0) {
        return 0;
    }
    if (thread == send_alloc_second) {
        return 1;
    }
    if (thread == send_alloc_first) {
        return 2;
    }
    return 3;
}

static void send_alloc_ask(DWORD index)
{
    DWORD pid = 0;
    DWORD thread = 0;

    send_share->alloc_found[index] =
        (DWORD) (send_alloc_window != NULL && IsWindow(send_alloc_window));
    if (send_share->alloc_found[index]) {
        thread = GetWindowThreadProcessId(send_alloc_window, &pid);
        send_share->alloc_visible[index] = (DWORD) (IsWindowVisible(send_alloc_window) != 0);
    }
    send_share->alloc_tid[index] = send_relation(thread);
    send_share->alloc_pid[index] = pid == 0 ? 0 : (pid == GetCurrentProcessId() ? 1 : 2);
}

static DWORD WINAPI send_alloc_thread(LPVOID parameter)
{
    (void) parameter;
    send_alloc_second = GetCurrentThreadId();
    SetLastError(SEND_SENTINEL);
    send_share->alloc_r = (DWORD) (AllocConsole() != 0);
    send_share->alloc_error = GetLastError();
    send_alloc_window = send_find_console();
    if (send_alloc_window != NULL) {
        GetWindowRect(send_alloc_window, &send_share->alloc_rect);
        GetWindowTextA(send_alloc_window, send_share->alloc_title,
                       sizeof(send_share->alloc_title) - 1);
        GetClassNameA(send_alloc_window, send_share->alloc_class,
                      sizeof(send_share->alloc_class) - 1);
    }
    send_alloc_ask(0);
    SetEvent(send_alloc_made);
    WaitForSingleObject(send_alloc_go, 5000);
    return 0;
}

/*
 * The child: a console made on its second thread, asked about while that
 * thread runs and after it ended; the activation handed back to the parent's
 * window before the console goes, so that no window of this child is active
 * when it ends.
 */
static void send_alloc_kid(void)
{
    HANDLE thread;
    DWORD id;
    HWND home;

    send_share = send_map();
    send_alloc_made = CreateEventA(NULL, TRUE, FALSE, NULL);
    send_alloc_go = CreateEventA(NULL, TRUE, FALSE, NULL);
    if (send_share == NULL || send_alloc_made == NULL || send_alloc_go == NULL) {
        ExitProcess(SEND_CODE | 0xAEF);
    }
    home = (HWND) send_share->target;
    send_alloc_first = GetCurrentThreadId();
    thread = CreateThread(NULL, 0, send_alloc_thread, NULL, 0, &id);
    if (thread == NULL) {
        ExitProcess(SEND_CODE | 0xAEE);
    }
    WaitForSingleObject(send_alloc_made, 8000);
    SetEvent(send_alloc_go);
    WaitForSingleObject(thread, 3000);
    CloseHandle(thread);
    Sleep(150);
    send_alloc_ask(1);
    if (home != NULL && IsWindow(home)) {
        SetForegroundWindow(home);
    }
    Sleep(150);
    send_share->alloc_free = (DWORD) (FreeConsole() != 0);
    Sleep(400);
    send_share->alloc_gone = (DWORD) (send_alloc_window != NULL && !IsWindow(send_alloc_window));
    send_share->alloc_done = 1;
    ExitProcess(SEND_CODE | 0xA01);
}

static void send_alloc(void)
{
    static const char *const relations[4] = {"none", "maker", "first", "other"};
    PROCESS_INFORMATION process;
    DWORD code;
    DWORD index;
    int killed = 0;

    if (send_late("alloc")) {
        return;
    }
    probe_zero(
        (void *) &send_share->alloc_done,
        (DWORD) (sizeof(SendShare) - ((BYTE *) &send_share->alloc_done - (BYTE *) send_share)));
    send_share->target = (DWORD) send_home;
    if (!probe_spawn_self(SEND_W_ALLOC, &process)) {
        probe_start("acon");
        probe_str("r", "nospawn");
        probe_end();
        return;
    }
    CloseHandle(process.hThread);
    code = send_kid_wait(process.hProcess, 14000, &killed);
    send_pump(200);
    probe_start("acon");
    probe_u32("done", send_share->alloc_done);
    probe_u32("r", send_share->alloc_r);
    send_error("err", send_share->alloc_error);
    probe_u32("waited", send_share->alloc_waited);
    probe_u32("free", send_share->alloc_free);
    probe_u32("gone", send_share->alloc_gone);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
    for (index = 0; index < 2; index++) {
        probe_start("acon2");
        probe_str("at", index == 0 ? "running" : "ended");
        probe_u32("found", send_share->alloc_found[index]);
        probe_str("tid", relations[send_share->alloc_tid[index] & 3]);
        probe_u32("pid", send_share->alloc_pid[index]);
        probe_u32("vis", send_share->alloc_visible[index]);
        probe_end();
    }
    if (send_share->alloc_found[0]) {
        probe_start("acon3");
        probe_rect("rc", &send_share->alloc_rect);
        probe_str("cls", send_share->alloc_class);
        probe_str("t", send_share->alloc_title[0] != '\0' ? send_share->alloc_title : "-");
        probe_end();
    }
}

/* ---- Q100SEND's window and entry
 * ----------------------------------------------------------------- */

static LRESULT CALLBACK send_main_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == SEND_BOX || (message == WM_KEYDOWN && wparam == VK_F2)) {
        send_box_run();
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void send_burst_entry(void)
{
    send_register(SEND_MAIN_CLASS, send_main_proc);
    send_register(SEND_RECV_CLASS, send_r_proc);
    send_home = CreateWindowA(SEND_MAIN_CLASS, "Q100 home", WS_OVERLAPPEDWINDOW, 60, 60, 300, 200,
                              NULL, NULL, send_instance, NULL);
    ShowWindow(send_home, SW_SHOWNORMAL);
    SetForegroundWindow(send_home);
    send_pump(SEND_SETTLE_MS);
    probe_phase("burst");
    send_bursts();
    probe_phase("boxes");
    send_boxes();
    probe_phase("alloc");
    send_alloc();
    SetForegroundWindow(send_home);
    send_pump(SEND_SETTLE_MS);
    DestroyWindow(send_home);
    send_home = NULL;
    send_pump(SEND_SETTLE_MS);
}

/* ======================================================================================== */
/* Q100LOOP: sends while this thread is in a modal loop                                       */
/* ======================================================================================== */

#define LOOP_MENU 0
#define LOOP_MOVE 1
#define LOOP_SIZE 2
#define LOOP_DRAG 3
#define LOOP_LENGTH_MS 1300
#define LOOP_DELAY_MS 350

/*
 * Moments this thread saw, from the case's start; 0xFFFFFFFF never. "Inside"
 * is inside the call that runs the loop (TrackPopupMenu, the WM_SYSCOMMAND
 * send, the caption press's DefWindowProcA): Windows 95 may tell a 3.10
 * program no WM_ENTERSIZEMOVE, which is kept only as it comes.
 */
static DWORD loop_t0;
static volatile DWORD loop_enter;
static volatile DWORD loop_exit;
static volatile DWORD loop_call_from;
static volatile DWORD loop_call_to;
static volatile DWORD loop_posted_at;
static volatile DWORD loop_note_at;
static volatile DWORD loop_send_at;
static volatile int loop_inside;
static volatile int loop_posted_in;
static volatile int loop_note_in;
static volatile int loop_send_in;
/* What the helper did: the send's answer, its result and how long it took; the menu up then. */
static volatile DWORD loop_sent_ok;
static volatile DWORD loop_sent_result;
static volatile DWORD loop_sent_elapsed;
static volatile DWORD loop_menu_up;
static volatile DWORD loop_helper_done;
static HANDLE loop_go;
static HWND loop_window;
static HMENU loop_menu;

static LRESULT CALLBACK loop_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    DWORD now = send_now() - loop_t0;
    LRESULT result;

    switch (message) {
    case WM_ENTERMENULOOP:
    case WM_ENTERSIZEMOVE:
        if (loop_enter == 0xFFFFFFFFUL) {
            loop_enter = now;
        }
        break;
    case WM_EXITMENULOOP:
    case WM_EXITSIZEMOVE:
        loop_exit = now;
        break;
    case WM_NCLBUTTONDOWN:
        /* The caption press: the move loop runs inside this DefWindowProcA. */
        loop_call_from = now;
        loop_inside = 1;
        result = DefWindowProcA(window, message, wparam, lparam);
        loop_inside = 0;
        loop_call_to = send_now() - loop_t0;
        return result;
    case LOOP_POSTED:
        loop_posted_at = now;
        loop_posted_in = loop_inside;
        return 0;
    case LOOP_NOTE:
        loop_note_at = now;
        loop_note_in = loop_inside;
        return 0;
    case LOOP_SEND:
        loop_send_at = now;
        loop_send_in = loop_inside;
        return 0x9701;
    default:
        break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* Any shown menu window: the system keeps a hidden #32768 too, so FindWindowA will not do. */
static BOOL CALLBACK loop_menu_one(HWND window, LPARAM parameter)
{
    char name[8];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (lstrcmpA(name, "#32768") == 0 && IsWindowVisible(window)) {
        *(DWORD *) parameter = 1;
        return FALSE;
    }
    return TRUE;
}

/* The helper: LOOP_DELAY_MS after the go, a post, a notice and a timed send to the window. */
static DWORD WINAPI loop_helper(LPVOID parameter)
{
    DWORD before;
    DWORD result = 0;
    DWORD menu;

    (void) parameter;
    /* An auto-reset go: one round a case. */
    while (WaitForSingleObject(loop_go, 8000) == WAIT_OBJECT_0) {
        if (loop_window == NULL) {
            break;
        }
        Sleep(LOOP_DELAY_MS);
        menu = 0;
        EnumWindows((WNDENUMPROC) loop_menu_one, (LPARAM) &menu);
        loop_menu_up = menu;
        PostMessageA(loop_window, LOOP_POSTED, 1, 0);
        SendNotifyMessageA(loop_window, LOOP_NOTE, 2, 0);
        before = send_now();
        loop_sent_ok = (DWORD) (SendMessageTimeoutA(loop_window, LOOP_SEND, 3, 0, SMTO_NORMAL, 3000,
                                                    &result) != 0);
        loop_sent_elapsed = send_now() - before;
        loop_sent_result = result;
        loop_helper_done = 1;
    }
    return 0;
}

static void loop_case(const char *tag, int kind)
{
    RECT rect;
    DWORD fired = probe_in_watch_fired();
    DWORD released = probe_in_fired();
    DWORD start;
    long x;
    long y;

    if (send_late(tag)) {
        return;
    }
    SetForegroundWindow(loop_window);
    send_pump(SEND_SETTLE_MS);
    loop_enter = 0xFFFFFFFFUL;
    loop_exit = 0xFFFFFFFFUL;
    loop_call_from = 0xFFFFFFFFUL;
    loop_call_to = 0xFFFFFFFFUL;
    loop_posted_at = 0xFFFFFFFFUL;
    loop_note_at = 0xFFFFFFFFUL;
    loop_send_at = 0xFFFFFFFFUL;
    loop_inside = 0;
    loop_posted_in = 0;
    loop_note_in = 0;
    loop_send_in = 0;
    loop_sent_ok = 0;
    loop_sent_result = 0;
    loop_sent_elapsed = 0;
    loop_menu_up = 0;
    loop_helper_done = 0;
    GetWindowRect(loop_window, &rect);
    loop_t0 = send_now();
    SetEvent(loop_go);
    switch (kind) {
    case LOOP_MENU:
        probe_in_watch(LOOP_LENGTH_MS);
        loop_call_from = send_now() - loop_t0;
        loop_inside = 1;
        TrackPopupMenu(loop_menu, TPM_LEFTALIGN | TPM_LEFTBUTTON, rect.left + 40, rect.top + 60, 0,
                       loop_window, NULL);
        loop_inside = 0;
        loop_call_to = send_now() - loop_t0;
        break;
    case LOOP_MOVE:
    case LOOP_SIZE:
        probe_in_watch(LOOP_LENGTH_MS);
        loop_call_from = send_now() - loop_t0;
        loop_inside = 1;
        SendMessageA(loop_window, WM_SYSCOMMAND, kind == LOOP_MOVE ? SC_MOVE : SC_SIZE, 0);
        loop_inside = 0;
        loop_call_to = send_now() - loop_t0;
        break;
    default:
        /* The caption's middle, held until PROBEIN's helper lets go. */
        x = (rect.left + rect.right) / 2;
        y = rect.top + GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CYCAPTION) / 2;
        probe_in_press(x, y, LOOP_LENGTH_MS);
        break;
    }
    start = GetTickCount();
    while ((!loop_helper_done || loop_call_to == 0xFFFFFFFFUL) && GetTickCount() - start < 4000) {
        send_pump(20);
    }
    probe_in_watch_off();
    probe_in_release();
    send_pump(200);
    probe_in_park();
    probe_start("lp");
    probe_str("c", tag);
    probe_u32("call", (DWORD) (loop_call_to != 0xFFFFFFFFUL));
    if (loop_call_from != 0xFFFFFFFFUL && loop_call_to != 0xFFFFFFFFUL) {
        probe_u32("lms", loop_call_to - loop_call_from);
    }
    probe_u32("enter", (DWORD) (loop_enter != 0xFFFFFFFFUL));
    probe_u32("exit", (DWORD) (loop_exit != 0xFFFFFFFFUL));
    probe_u32("menu", loop_menu_up);
    probe_u32("wd", probe_in_watch_fired() - fired);
    probe_u32("rel", probe_in_fired() - released);
    probe_end();
    probe_start("lps");
    probe_str("c", tag);
    probe_u32("sr", loop_sent_ok);
    probe_hex("res", loop_sent_result);
    probe_u32("el", loop_sent_elapsed);
    probe_u32("sin", (DWORD) loop_send_in);
    probe_u32("pin", (DWORD) loop_posted_in);
    probe_u32("nin", (DWORD) loop_note_in);
    probe_u32("p", (DWORD) (loop_posted_at != 0xFFFFFFFFUL));
    probe_u32("nt", (DWORD) (loop_note_at != 0xFFFFFFFFUL));
    if (send_clock == NULL) {
        probe_u32("tick", 1);
    }
    probe_end();
}

static void loop_entry(void)
{
    static const char *const names[4][2] = {
        {"menu1", "menu2"}, {"move1", "move2"}, {"size1", "size2"}, {"drag1", "drag2"}};
    HANDLE helper;
    int kind;
    int run;

    send_register(SEND_MAIN_CLASS, loop_proc);
    loop_window = CreateWindowA(SEND_MAIN_CLASS, "Q100 loop", WS_OVERLAPPEDWINDOW, 120, 80, 300,
                                200, NULL, NULL, send_instance, NULL);
    loop_menu = CreatePopupMenu();
    AppendMenuA(loop_menu, MF_STRING, 0x101, "One");
    AppendMenuA(loop_menu, MF_STRING, 0x102, "Two");
    ShowWindow(loop_window, SW_SHOWNORMAL);
    UpdateWindow(loop_window);
    probe_in_park();
    loop_go = CreateEventA(NULL, FALSE, FALSE, NULL);
    helper = CreateThread(NULL, 0, loop_helper, NULL, 0, NULL);
    probe_start("set");
    probe_u32("w", (DWORD) (loop_window != NULL));
    probe_u32("helper", (DWORD) (helper != NULL));
    probe_u32("clock", (DWORD) (send_clock != NULL));
    probe_end();
    if (loop_window != NULL && helper != NULL) {
        for (kind = LOOP_MENU; kind <= LOOP_DRAG; kind++) {
            for (run = 0; run < 2; run++) {
                loop_case(names[kind][run], kind);
            }
        }
    }
    DestroyWindow(loop_window);
    loop_window = NULL;
    SetEvent(loop_go);
    if (helper != NULL) {
        WaitForSingleObject(helper, 3000);
        CloseHandle(helper);
    }
    CloseHandle(loop_go);
    DestroyMenu(loop_menu);
    send_pump(SEND_SETTLE_MS);
}

/* ======================================================================================== */
/* Q100TEND: a thread's end with its windows alive                                            */
/* ======================================================================================== */

#define TEND_RECORDS 48
#define TEND_ARRIVALS 16

/* What the ending thread's windows were told once it set out to end. */
typedef struct TendRecord
{
    DWORD window;
    DWORD message;
    DWORD wparam;
    DWORD lparam;
    DWORD own_thread;
} TendRecord;

static TendRecord tend_records[TEND_RECORDS];
static volatile LONG tend_count;
static volatile LONG tend_ending;
static DWORD tend_tid;
static HANDLE tend_ready;

/* The second thread's windows: w1, w2 shown, w3 hidden, wc w1's child, wo a popup p0 owns, wx p0's
 * child. */
static HWND tend_w1;
static HWND tend_w2;
static HWND tend_w3;
static HWND tend_wc;
static HWND tend_wo;
static HWND tend_wx;
/* This thread's: p0, its window; pq, a popup w1 owns; s, the shell window catcher. */
static HWND tend_p0;
static HWND tend_pq;
static HWND tend_s;
static int tend_hold;

static SendShellHook tend_shell_hook;
static UINT tend_msg_shellhook;
static UINT tend_msg_created;
static UINT tend_msg_destroyed;
static UINT tend_msg_activate;

typedef struct TendArrival
{
    UINT message;
    WPARAM wparam;
    LPARAM lparam;
} TendArrival;

static TendArrival tend_arrivals[TEND_ARRIVALS];
static DWORD tend_arrival_count;

static const char *tend_name(HWND window)
{
    if (window == NULL) {
        return "null";
    }
    if (window == tend_w1) {
        return "w1";
    }
    if (window == tend_w2) {
        return "w2";
    }
    if (window == tend_w3) {
        return "w3";
    }
    if (window == tend_wc) {
        return "wc";
    }
    if (window == tend_wo) {
        return "wo";
    }
    if (window == tend_wx) {
        return "wx";
    }
    if (window == tend_p0) {
        return "p0";
    }
    if (window == tend_pq) {
        return "pq";
    }
    if (window == tend_s) {
        return "s";
    }
    send_text[0] = '\0';
    GetClassNameA(window, send_text, 16);
    if (lstrcmpA(send_text, "Progman") == 0 || lstrcmpA(send_text, "tty") == 0) {
        return send_text;
    }
    return IsWindow(window) ? "other" : "gone";
}

/* The second thread's procedure: once it set out to end, everything is kept. */
static LRESULT CALLBACK tend_thread_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (tend_ending) {
        LONG index = tend_count;

        if (index < TEND_RECORDS) {
            TendRecord *record = &tend_records[index];

            record->window = (DWORD) window;
            record->message = message;
            record->wparam = (DWORD) wparam;
            record->lparam = (DWORD) lparam;
            record->own_thread = GetCurrentThreadId() == tend_tid;
            tend_count = index + 1;
        }
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static LRESULT CALLBACK tend_shell_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message >= 0xC000 && message <= 0xFFFF) {
        if (tend_arrival_count < TEND_ARRIVALS) {
            tend_arrivals[tend_arrival_count].message = message;
            tend_arrivals[tend_arrival_count].wparam = wparam;
            tend_arrivals[tend_arrival_count].lparam = lparam;
        }
        tend_arrival_count++;
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/*
 * This thread's own windows are traced as they are told: D for what its own
 * pump dispatched, S for the rest.
 */
static int tend_tracing;
static int tend_depth;
static int tend_dispatching;

static LRESULT CALLBACK tend_main_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;
    char kind;

    tend_depth++;
    kind = tend_dispatching && tend_depth == 1 ? 'D' : 'S';
    if (tend_tracing && message != WM_TIMER && message != 0x0118) {
        probe_trace(kind, window, message, wparam, lparam);
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    tend_depth--;
    return result;
}

static void tend_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            tend_dispatching = 1;
            DispatchMessageA(&message);
            tend_dispatching = 0;
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static DWORD WINAPI tend_thread(LPVOID parameter)
{
    MSG message;
    DWORD start = GetTickCount();

    (void) parameter;
    tend_w1 = CreateWindowA(SEND_THREAD_CLASS, "Q100 w1", WS_OVERLAPPEDWINDOW, 300, 40, 220, 140,
                            NULL, NULL, send_instance, NULL);
    tend_w2 = CreateWindowA(SEND_THREAD_CLASS, "Q100 w2", WS_OVERLAPPEDWINDOW, 330, 200, 220, 140,
                            NULL, NULL, send_instance, NULL);
    tend_w3 = CreateWindowA(SEND_THREAD_CLASS, "Q100 w3", WS_OVERLAPPEDWINDOW, 360, 300, 200, 100,
                            NULL, NULL, send_instance, NULL);
    tend_wc = CreateWindowA(SEND_THREAD_CLASS, "Q100 wc", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10,
                            80, 40, tend_w1, NULL, send_instance, NULL);
    tend_wo = CreateWindowA(SEND_THREAD_CLASS, "Q100 wo", WS_POPUP | WS_CAPTION, 60, 260, 160, 80,
                            tend_p0, NULL, send_instance, NULL);
    tend_wx = CreateWindowA(SEND_THREAD_CLASS, "Q100 wx", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10,
                            80, 40, tend_p0, NULL, send_instance, NULL);
    ShowWindow(tend_w2, SW_SHOWNOACTIVATE);
    ShowWindow(tend_wo, SW_SHOWNOACTIVATE);
    ShowWindow(tend_w1, tend_hold ? SW_SHOWNORMAL : SW_SHOWNOACTIVATE);
    if (tend_hold) {
        SetForegroundWindow(tend_w1);
    }
    SetEvent(tend_ready);
    /* The first thread says when: a WM_QUIT once it has looked at everything. */
    while (GetTickCount() - start < 10000 && GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    tend_ending = 1;
    return 0;
}

static void tend_register_line(const char *tag, HWND window, DWORD type)
{
    BOOL answer;
    DWORD error;

    if (tend_shell_hook == NULL) {
        probe_start("hkreg");
        probe_str("f", tag);
        probe_str("r", "nofn");
        probe_end();
        return;
    }
    SetLastError(SEND_SENTINEL);
    answer = tend_shell_hook(window, type);
    error = GetLastError();
    probe_start("hkreg");
    probe_str("f", tag);
    probe_u32("t", type);
    /* An answer can be the window's own 16-bit handle. */
    if (window != NULL && ((DWORD) answer & 0xFFFF) == ((DWORD) window & 0xFFFF)) {
        probe_str("r", "hwnd");
    } else {
        probe_s32("r", (long) answer);
    }
    send_error("err", error);
    probe_end();
}

static void tend_alive_line(const char *tag)
{
    static HWND *const windows[] = {&tend_w1, &tend_w2, &tend_w3, &tend_wc,
                                    &tend_wo, &tend_wx, &tend_pq, &tend_p0};
    static const char *const names[] = {"w1", "w2", "w3", "wc", "wo", "wx", "pq", "p0"};
    DWORD index;

    probe_start("alive");
    probe_str("c", tag);
    for (index = 0; index < 8; index++) {
        HWND window = *windows[index];

        probe_u32(names[index], (DWORD) (window != NULL && IsWindow(window)));
    }
    probe_end();
}

static void tend_state(const char *tag, const char *when)
{
    probe_start("st");
    probe_str("c", tag);
    probe_str("w", when);
    probe_str("fg", tend_name(GetForegroundWindow()));
    probe_str("act", tend_name(GetActiveWindow()));
    probe_end();
}

static const char *tend_message_label(UINT message)
{
    if (message == tend_msg_shellhook) {
        return "sh";
    }
    if (message == tend_msg_created) {
        return "owc";
    }
    if (message == tend_msg_destroyed) {
        return "owd";
    }
    if (message == tend_msg_activate) {
        return "asw";
    }
    return "reg";
}

static void tend_case(const char *tag, int hold)
{
    HANDLE thread;
    DWORD start;
    DWORD index;
    LONG count;

    if (send_late(tag)) {
        return;
    }
    tend_hold = hold;
    tend_count = 0;
    tend_ending = 0;
    tend_arrival_count = 0;
    tend_w1 = tend_w2 = tend_w3 = tend_wc = tend_wo = tend_wx = tend_pq = NULL;
    SetForegroundWindow(tend_p0);
    send_pump(SEND_SETTLE_MS);
    ResetEvent(tend_ready);
    thread = CreateThread(NULL, 0, tend_thread, NULL, 0, &tend_tid);
    start = GetTickCount();
    while (thread != NULL && WaitForSingleObject(tend_ready, 20) != WAIT_OBJECT_0 &&
           GetTickCount() - start < 4000) {
        send_pump(0);
    }
    /* A popup of this thread's, owned by the second thread's w1. */
    tend_pq = CreateWindowA(SEND_MAIN_CLASS, "Q100 pq", WS_POPUP | WS_CAPTION, 60, 360, 160, 80,
                            tend_w1, NULL, send_instance, NULL);
    probe_name_window(tend_pq, "pq");
    ShowWindow(tend_pq, SW_SHOWNOACTIVATE);
    if (!hold) {
        SetForegroundWindow(tend_p0);
    }
    tend_pump(SEND_SETTLE_MS);
    probe_start("case");
    probe_str("c", tag);
    probe_u32("thread", (DWORD) (thread != NULL));
    probe_u32("hold", (DWORD) hold);
    probe_end();
    tend_state(tag, "pre");
    tend_alive_line(tag);
    tend_arrival_count = 0;
    probe_phase(tag);
    tend_tracing = 1;
    if (thread != NULL) {
        PostThreadMessageA(tend_tid, WM_QUIT, 0, 0);
        start = GetTickCount();
        while (WaitForSingleObject(thread, 20) != WAIT_OBJECT_0 && GetTickCount() - start < 4000) {
            tend_pump(0);
        }
    }
    tend_pump(500);
    tend_tracing = 0;
    probe_phase("idle");
    count = tend_count;
    for (index = 0; index < (DWORD) count && index < TEND_RECORDS; index++) {
        const TendRecord *record = &tend_records[index];
        const char *name = probe_message_name(record->message);

        probe_start("tm");
        probe_str("c", tag);
        probe_u32("i", index);
        probe_str("w", tend_name((HWND) record->window));
        if (name != NULL) {
            probe_str("m", name);
        } else {
            probe_hex("m", record->message);
        }
        probe_hex("wp", record->wparam < 0x10000UL ? record->wparam : 0xFFFFFFFFUL);
        probe_hex("lp", record->lparam < 0x10000UL ? record->lparam : 0xFFFFFFFFUL);
        probe_u32("own", record->own_thread);
        probe_end();
    }
    probe_start("tmn");
    probe_str("c", tag);
    probe_u32("n", (DWORD) count);
    probe_end();
    for (index = 0; index < tend_arrival_count && index < TEND_ARRIVALS; index++) {
        probe_start("hka");
        probe_str("c", tag);
        probe_str("m", tend_message_label(tend_arrivals[index].message));
        if (tend_arrivals[index].message == tend_msg_shellhook) {
            probe_hex("code", (DWORD) tend_arrivals[index].wparam);
            probe_str("l", tend_name((HWND) tend_arrivals[index].lparam));
        } else {
            probe_str("w", tend_name((HWND) tend_arrivals[index].wparam));
        }
        probe_end();
    }
    probe_start("hkn");
    probe_str("c", tag);
    probe_u32("n", tend_arrival_count);
    probe_end();
    tend_state(tag, "post");
    tend_alive_line(tag);
    if (thread != NULL) {
        CloseHandle(thread);
    }
    /* Whatever lives on goes now, this thread's popup first. */
    if (tend_pq != NULL && IsWindow(tend_pq)) {
        DestroyWindow(tend_pq);
    }
    SetForegroundWindow(tend_p0);
    send_pump(SEND_SETTLE_MS);
}

static int tend_metrics_get(MINIMIZEDMETRICS *metrics)
{
    probe_zero(metrics, sizeof(*metrics));
    metrics->cbSize = sizeof(*metrics);
    return SystemParametersInfoA(SPI_GETMINIMIZEDMETRICS, sizeof(*metrics), metrics, 0) != 0;
}

/* Only iArrange changes; nothing is written to the registry or broadcast. */
static int tend_metrics_set(const MINIMIZEDMETRICS *saved, int arrange)
{
    MINIMIZEDMETRICS metrics;

    metrics.cbSize = sizeof(metrics);
    metrics.iWidth = saved->iWidth;
    metrics.iHorzGap = saved->iHorzGap;
    metrics.iVertGap = saved->iVertGap;
    metrics.iArrange = arrange;
    return SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0) != 0;
}

static void tend_entry(void)
{
    MINIMIZEDMETRICS saved;
    MINIMIZEDMETRICS now;
    HMODULE shell = LoadLibraryA("SHELL32.DLL");
    HWND manager = FindWindowA("Progman", NULL);
    int known;
    int was_icon = manager != NULL && IsIconic(manager);

    tend_shell_hook = shell != NULL ? (SendShellHook) GetProcAddress(shell, (LPCSTR) 181) : NULL;
    tend_msg_shellhook = RegisterWindowMessageA("SHELLHOOK");
    tend_msg_created = RegisterWindowMessageA("OTHERWINDOWCREATED");
    tend_msg_destroyed = RegisterWindowMessageA("OTHERWINDOWDESTROYED");
    tend_msg_activate = RegisterWindowMessageA("ACTIVATESHELLWINDOW");
    send_register(SEND_MAIN_CLASS, tend_main_proc);
    send_register(SEND_THREAD_CLASS, tend_thread_proc);
    send_register(SEND_SHELL_CLASS, tend_shell_proc);
    tend_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    tend_p0 = CreateWindowA(SEND_MAIN_CLASS, "Q100 p0", WS_OVERLAPPEDWINDOW, 20, 20, 240, 180, NULL,
                            NULL, send_instance, NULL);
    tend_s = CreateWindowA(SEND_SHELL_CLASS, "Q100 s", WS_OVERLAPPEDWINDOW, 20, 220, 160, 100, NULL,
                           NULL, send_instance, NULL);
    send_home = tend_p0;
    ShowWindow(tend_p0, SW_SHOWNORMAL);
    ShowWindow(tend_s, SW_SHOWNOACTIVATE);
    SetForegroundWindow(tend_p0);
    send_pump(SEND_SETTLE_MS);
    probe_name_window(tend_p0, "p0");
    known = tend_metrics_get(&saved);
    probe_start("set");
    probe_u32("hook", (DWORD) (tend_shell_hook != NULL));
    probe_u32("pm", (DWORD) (manager != NULL));
    probe_u32("pmicon", (DWORD) was_icon);
    probe_u32("mm", (DWORD) known);
    probe_hex("arr", known ? (DWORD) saved.iArrange : 0);
    probe_end();
    if (known) {
        probe_start("mmset");
        probe_u32("r", (DWORD) tend_metrics_set(&saved, saved.iArrange | SEND_ARW_HIDE));
        probe_end();
    }
    tend_register_line("s", tend_s, 2);
    send_pump(SEND_SETTLE_MS);
    tend_case("te_a", 1);
    tend_case("te_n", 0);
    /* Program Manager is the shell window again: type 0, then 2. */
    tend_register_line("s", tend_s, 0);
    if (manager != NULL && IsWindow(manager)) {
        tend_register_line("pm", manager, 0);
        tend_register_line("pm", manager, 2);
    }
    if (known) {
        tend_metrics_set(&saved, saved.iArrange);
    }
    if (manager != NULL && was_icon && IsWindow(manager) && !IsIconic(manager)) {
        ShowWindow(manager, SW_SHOWMINNOACTIVE);
        send_pump(SEND_SETTLE_MS);
    }
    probe_start("restore");
    probe_str("what", "shell");
    probe_u32("pm", (DWORD) (manager != NULL && IsWindow(manager)));
    probe_u32("icon", (DWORD) (manager != NULL && IsWindow(manager) && IsIconic(manager)));
    probe_u32("arr", (DWORD) (known && tend_metrics_get(&now) && now.iArrange == saved.iArrange));
    probe_u32("restored",
              (DWORD) ((!known || (tend_metrics_get(&now) && now.iArrange == saved.iArrange)) &&
                       (!was_icon || (manager != NULL && IsIconic(manager)))));
    probe_end();
    DestroyWindow(tend_s);
    DestroyWindow(tend_p0);
    tend_s = NULL;
    tend_p0 = NULL;
    send_home = NULL;
    CloseHandle(tend_ready);
    send_pump(SEND_SETTLE_MS);
}

/* ======================================================================================== */
/* Q100DDE: XTYP_XACT_COMPLETE's hData, and DdeInitializeA's error                           */
/* ======================================================================================== */

typedef UINT(WINAPI *DdeInit)(LPDWORD instance, PFNCALLBACK callback, DWORD flags, DWORD reserved);
typedef HSZ(WINAPI *DdeHszMake)(DWORD instance, LPCSTR text, int code_page);
typedef BOOL(WINAPI *DdeHszFree)(DWORD instance, HSZ string);
typedef HCONV(WINAPI *DdeConnectFn)(DWORD instance, HSZ service, HSZ topic, PCONVCONTEXT context);
typedef HDDEDATA(WINAPI *DdeTransact)(LPBYTE data, DWORD size, HCONV conversation, HSZ item,
                                      UINT format, UINT type, DWORD timeout, LPDWORD result);
typedef BOOL(WINAPI *DdeFreeData)(HDDEDATA data);
typedef UINT(WINAPI *DdeLastError)(DWORD instance);
typedef BOOL(WINAPI *DdeUninit)(DWORD instance);
typedef DWORD(WINAPI *DdeGetDataFn)(HDDEDATA data, LPBYTE target, DWORD size, DWORD offset);
typedef LONG(WINAPI *DdePack)(UINT message, UINT low, UINT high);
typedef BOOL(WINAPI *DdeUnpack)(UINT message, LONG packed, PUINT low, PUINT high);
typedef BOOL(WINAPI *DdeFreePacked)(UINT message, LONG packed);

typedef struct DdeCalls
{
    DdeInit initialize;
    DdeHszMake create;
    DdeHszFree free_string;
    DdeConnectFn connect;
    DdeTransact transact;
    DdeFreeData free_data;
    DdeLastError last_error;
    DdeUninit uninitialize;
    DdeGetDataFn get_data;
    DdePack pack;
    DdeUnpack unpack;
    DdeFreePacked free_packed;
} DdeCalls;

#define DDE_CALLS 8

typedef struct DdeSeen
{
    DWORD type;
    DWORD data;
    DWORD data1;
    DWORD data2;
    char text[12];
} DdeSeen;

static DdeCalls dde;
static DdeSeen dde_seen[DDE_CALLS];
static DWORD dde_seen_count;
static DWORD dde_id;
static DWORD dde_xid;
/* The transaction in flight, and the last completion value that was no REQUEST's data. */
static UINT dde_type;
static DWORD dde_bad;
static HSZ dde_service;
static HSZ dde_topic;
static HSZ dde_item;
static HWND dde_server;
static HWND dde_client;
static HANDLE dde_ready;

static FARPROC dde_user(const char *name)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");

    return user != NULL ? GetProcAddress(user, name) : NULL;
}

static int dde_bind(void)
{
    dde.initialize = (DdeInit) dde_user("DdeInitializeA");
    dde.create = (DdeHszMake) dde_user("DdeCreateStringHandleA");
    dde.free_string = (DdeHszFree) dde_user("DdeFreeStringHandle");
    dde.connect = (DdeConnectFn) dde_user("DdeConnect");
    dde.transact = (DdeTransact) dde_user("DdeClientTransaction");
    dde.free_data = (DdeFreeData) dde_user("DdeFreeDataHandle");
    dde.last_error = (DdeLastError) dde_user("DdeGetLastError");
    dde.uninitialize = (DdeUninit) dde_user("DdeUninitialize");
    dde.get_data = (DdeGetDataFn) dde_user("DdeGetData");
    dde.pack = (DdePack) dde_user("PackDDElParam");
    dde.unpack = (DdeUnpack) dde_user("UnpackDDElParam");
    dde.free_packed = (DdeFreePacked) dde_user("FreeDDElParam");
    probe_start("bind");
    probe_set("init", (const void *) dde.initialize);
    probe_set("xact", (const void *) dde.transact);
    probe_set("getdata", (const void *) dde.get_data);
    probe_set("pack", (const void *) dde.pack);
    probe_end();
    return dde.initialize != NULL && dde.create != NULL && dde.free_string != NULL &&
           dde.connect != NULL && dde.transact != NULL && dde.free_data != NULL &&
           dde.last_error != NULL && dde.uninitialize != NULL && dde.get_data != NULL &&
           dde.pack != NULL && dde.unpack != NULL && dde.free_packed != NULL;
}

static int dde_names_ours(LPARAM lparam)
{
    char app[12];
    char topic[12];

    app[0] = '\0';
    topic[0] = '\0';
    if (LOWORD(lparam) != 0) {
        GlobalGetAtomNameA(LOWORD(lparam), app, sizeof(app));
    }
    if (HIWORD(lparam) != 0) {
        GlobalGetAtomNameA(HIWORD(lparam), topic, sizeof(topic));
    }
    return lstrcmpiA(app, "Q100SRV") == 0 && lstrcmpiA(topic, "Q100TOP") == 0;
}

static void dde_ack(HWND window, HWND client, UINT status, UINT high)
{
    PostMessageA(client, WM_DDE_ACK, (WPARAM) window, dde.pack(WM_DDE_ACK, status, high));
}

/* WM_DDE_DATA with a GMEM_DDESHARE block holding CF_TEXT @p text, the item's atom given back. */
static void dde_data(HWND window, HWND client, ATOM atom, const char *text, WORD flags)
{
    DWORD length = (DWORD) lstrlenA(text) + 1;
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 4 + length);
    BYTE *bytes;
    LONG packed;

    if (block == NULL) {
        return;
    }
    bytes = (BYTE *) GlobalLock(block);
    if (bytes != NULL) {
        *(WORD *) bytes = flags;
        *(WORD *) (bytes + 2) = CF_TEXT;
        lstrcpyA((char *) bytes + 4, text);
        GlobalUnlock(block);
    }
    packed = dde.pack(WM_DDE_DATA, (UINT) block, (UINT) atom);
    if (!PostMessageA(client, WM_DDE_DATA, (WPARAM) window, packed)) {
        dde.free_packed(WM_DDE_DATA, packed);
        GlobalFree(block);
    }
}

/* The first character of a block's text past @p skip bytes, or 0. */
static char dde_block_first(HGLOBAL block, DWORD skip)
{
    const BYTE *bytes;
    char first = '\0';

    if (block == NULL || GlobalSize(block) <= skip) {
        return '\0';
    }
    bytes = (const BYTE *) GlobalLock(block);
    if (bytes != NULL) {
        first = (char) bytes[skip];
        GlobalUnlock(block);
    }
    return first;
}

/*
 * A raw DDE server on a thread of this program. An EXECUTE whose command
 * starts with "[N" is refused (no DDE_FACK), "[B" answered busy; a POKE of a
 * text starting with 'N' is refused; everything else is acknowledged.
 */
static LRESULT CALLBACK dde_server_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    HWND client = (HWND) wparam;
    UINT low = 0;
    UINT high = 0;
    UINT status;
    char first;

    switch (message) {
    case WM_DDE_INITIATE:
        if (dde_names_ours(lparam)) {
            dde_client = client;
            SendMessageA(client, WM_DDE_ACK, (WPARAM) window,
                         MAKELPARAM(GlobalAddAtomA("Q100SRV"), GlobalAddAtomA("Q100TOP")));
        }
        return 0;
    case WM_DDE_REQUEST:
        dde_data(window, client, HIWORD(lparam), "Q100DATA", 0x3000);
        return 0;
    case WM_DDE_POKE:
    case WM_DDE_ADVISE:
        dde.unpack(message, lparam, &low, &high);
        dde.free_packed(message, lparam);
        first = message == WM_DDE_POKE ? dde_block_first((HGLOBAL) low, 4) : '\0';
        status = first == 'N' ? 0 : DDE_FACK;
        dde_ack(window, client, status, high);
        if (message == WM_DDE_ADVISE) {
            dde_data(window, client, GlobalAddAtomA("Q100ITEM"), "Q100ADV", 0x2000);
        }
        return 0;
    case WM_DDE_UNADVISE:
        dde_ack(window, client, DDE_FACK, HIWORD(lparam));
        return 0;
    case WM_DDE_EXECUTE:
        first = dde_block_first((HGLOBAL) lparam, 1);
        status = first == 'N' ? 0 : first == 'B' ? DDE_FBUSY : DDE_FACK;
        dde_ack(window, client, status, (UINT) lparam);
        return 0;
    case WM_DDE_ACK:
        dde.unpack(message, lparam, &low, &high);
        dde.free_packed(message, lparam);
        return 0;
    case WM_DDE_TERMINATE:
        if (GetPropA(window, "Q100ENDED") == NULL) {
            PostMessageA(client, WM_DDE_TERMINATE, (WPARAM) window, 0);
        }
        RemovePropA(window, "Q100ENDED");
        return 0;
    case DDE_END_TALK:
        SetPropA(window, "Q100ENDED", (HANDLE) 1);
        PostMessageA(client, WM_DDE_TERMINATE, (WPARAM) window, 0);
        return 0;
    default:
        break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static DWORD WINAPI dde_server_thread(LPVOID parameter)
{
    MSG message;

    (void) parameter;
    dde_server =
        CreateWindowA(SEND_DDE_CLASS, "s", WS_POPUP, 0, 0, 10, 10, NULL, NULL, send_instance, NULL);
    SetEvent(dde_ready);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    if (dde_server != NULL) {
        DestroyWindow(dde_server);
    }
    return 0;
}

/*
 * The client's callback keeps each call. Only a REQUEST's completion data is
 * read, while it is valid: Q97DDE2's callback read the others too, and the
 * error that left is what this entry looks for.
 */
static HDDEDATA CALLBACK dde_callback(UINT type, UINT format, HCONV conversation, HSZ one, HSZ two,
                                      HDDEDATA data, DWORD data1, DWORD data2)
{
    (void) format;
    (void) conversation;
    (void) one;
    (void) two;
    if (dde_seen_count < DDE_CALLS) {
        DdeSeen *seen = &dde_seen[dde_seen_count];

        seen->type = type;
        seen->data = (DWORD) data;
        seen->data1 = data1;
        seen->data2 = data2;
        seen->text[0] = '\0';
        if (type == XTYP_XACT_COMPLETE && dde_type == XTYP_REQUEST && (DWORD) data > 1) {
            DWORD got = dde.get_data(data, (LPBYTE) seen->text, sizeof(seen->text) - 1, 0);

            seen->text[got < sizeof(seen->text) ? got : sizeof(seen->text) - 1] = '\0';
        }
    }
    dde_seen_count++;
    return type == XTYP_ADVDATA ? (HDDEDATA) DDE_FACK : 0;
}

static void dde_pump(DWORD ms)
{
    send_pump(ms);
}

/*
 * One transaction with TIMEOUT_ASYNC; then the callback's calls, the error
 * left after them, and DdeGetData tried on the completion's hData after the
 * callback has returned, with the error it leaves.
 */
static void dde_xact(const char *tag, HCONV conversation, UINT type, const char *data)
{
    DWORD result = 0x97979797UL;
    DWORD length = data != NULL ? (DWORD) lstrlenA(data) + 1 : 0;
    int execute = type == XTYP_EXECUTE;
    HDDEDATA answer;
    UINT error;
    UINT after;
    DWORD index;
    DWORD completed = 0;
    char buffer[16];

    if (send_late(tag)) {
        return;
    }
    dde_seen_count = 0;
    dde_type = type;
    answer = dde.transact((LPBYTE) data, length, conversation, execute ? 0 : dde_item,
                          execute ? 0 : CF_TEXT, type, TIMEOUT_ASYNC, &result);
    error = dde.last_error(dde_id);
    dde_xid = result;
    probe_start("xact");
    probe_str("c", tag);
    probe_hex("r", (DWORD) answer);
    probe_hex("res", result);
    probe_hex("err", error);
    probe_end();
    dde_pump(400);
    after = dde.last_error(dde_id);
    for (index = 0; index < dde_seen_count && index < DDE_CALLS; index++) {
        const DdeSeen *seen = &dde_seen[index];

        probe_start("xc");
        probe_str("c", tag);
        probe_u32("i", index);
        probe_hex("t", seen->type);
        probe_hex("d", seen->data);
        if (seen->data1 == dde_xid && dde_xid != 0) {
            probe_str("d1", "xid");
        } else {
            probe_hex("d1", seen->data1);
        }
        probe_hex("d2", seen->data2);
        if (seen->text[0] != '\0') {
            probe_str("tx", seen->text);
        }
        probe_end();
        if (seen->type == XTYP_XACT_COMPLETE) {
            completed = seen->data;
        }
    }
    probe_start("xe");
    probe_str("c", tag);
    probe_u32("n", dde_seen_count);
    probe_hex("e1", after);
    probe_end();
    if (completed > 1 && type != XTYP_REQUEST) {
        DWORD got;

        dde_bad = completed;
        buffer[0] = '\0';
        got = dde.get_data((HDDEDATA) completed, (LPBYTE) buffer, sizeof(buffer) - 1, 0);
        probe_start("xg");
        probe_str("c", tag);
        probe_hex("gd", got);
        probe_hex("e2", dde.last_error(dde_id));
        probe_end();
    }
}

static void dde_reinit(const char *tag, DWORD flags)
{
    DWORD id = dde_id;
    UINT answer = dde.initialize(&id, (PFNCALLBACK) dde_callback, flags, 0);

    probe_start("reinit");
    probe_str("c", tag);
    probe_hex("r", answer);
    probe_str("id", id == dde_id ? "same" : (id == 0 ? "0" : "other"));
    probe_hex("err", dde.last_error(dde_id));
    probe_end();
}

/*
 * Whether DdeInitializeA with CBF_SKIP_DISCONNECTS leaves an error itself, or
 * passed on one a failing call left before it.
 */
static void dde_reinits(void)
{
    BYTE buffer[8];
    DWORD got;

    probe_start("drain");
    probe_hex("e", dde.last_error(dde_id));
    probe_end();
    dde_reinit("skip", APPCMD_CLIENTONLY | CBF_SKIP_DISCONNECTS);
    dde_reinit("back", APPCMD_CLIENTONLY);
    /* A value DdeGetData is known to refuse cleanly: a completion's, else none. */
    got = dde.get_data((HDDEDATA) dde_bad, buffer, sizeof(buffer), 0);
    probe_start("bogus");
    probe_str("v", dde_bad != 0 ? "xact" : "null");
    probe_hex("gd", got);
    probe_end();
    dde_reinit("skip2", APPCMD_CLIENTONLY | CBF_SKIP_DISCONNECTS);
    probe_start("drain");
    probe_hex("e", dde.last_error(dde_id));
    probe_end();
    dde_reinit("back2", APPCMD_CLIENTONLY);
}

static void dde_entry(void)
{
    HANDLE thread;
    HCONV conversation;
    UINT answer;
    DWORD id;

    if (!dde_bind()) {
        probe_start("absent");
        probe_str("c", "ddeml");
        probe_end();
        return;
    }
    send_register(SEND_DDE_CLASS, dde_server_proc);
    dde_ready = CreateEventA(NULL, FALSE, FALSE, NULL);
    thread = CreateThread(NULL, 0, dde_server_thread, NULL, 0, &id);
    if (thread != NULL) {
        WaitForSingleObject(dde_ready, 5000);
    }
    dde_id = 0;
    answer = dde.initialize(&dde_id, (PFNCALLBACK) dde_callback, APPCMD_CLIENTONLY, 0);
    probe_start("init");
    probe_hex("r", answer);
    probe_set("id", (const void *) dde_id);
    probe_set("srv", dde_server);
    probe_end();
    if (answer == DMLERR_NO_ERROR && dde_server != NULL) {
        dde_service = dde.create(dde_id, "Q100SRV", CP_WINANSI);
        dde_topic = dde.create(dde_id, "Q100TOP", CP_WINANSI);
        dde_item = dde.create(dde_id, "Q100ITEM", CP_WINANSI);
        conversation = dde.connect(dde_id, dde_service, dde_topic, NULL);
        dde_pump(150);
        probe_start("conn");
        probe_u32("set", conversation != 0);
        probe_hex("err", dde.last_error(dde_id));
        probe_end();
        if (conversation != 0) {
            probe_phase("async");
            dde_xact("req_a", conversation, XTYP_REQUEST, NULL);
            dde_xact("poke_a", conversation, XTYP_POKE, "Q100POKE");
            dde_xact("pokn_a", conversation, XTYP_POKE, "NO POKE");
            dde_xact("advs_a", conversation, XTYP_ADVSTART, NULL);
            dde_xact("adve_a", conversation, XTYP_ADVSTOP, NULL);
            dde_xact("exec_a", conversation, XTYP_EXECUTE, "[Q100(1)]");
            dde_xact("exen_a", conversation, XTYP_EXECUTE, "[NO(1)]");
            dde_xact("exeb_a", conversation, XTYP_EXECUTE, "[BUSY(1)]");
            probe_phase("reinit");
            dde_reinits();
            if (dde_client != NULL) {
                SendMessageA(dde_server, DDE_END_TALK, (WPARAM) dde_client, 0);
            }
            dde_pump(300);
        }
        dde.free_string(dde_id, dde_service);
        dde.free_string(dde_id, dde_topic);
        dde.free_string(dde_id, dde_item);
    }
    if (answer == DMLERR_NO_ERROR) {
        probe_start("uninit");
        probe_s32("r", dde.uninitialize(dde_id));
        probe_end();
    }
    dde_pump(100);
    if (dde_server != NULL) {
        PostMessageA(dde_server, WM_QUIT, 0, 0);
    }
    if (thread != NULL) {
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
    }
    CloseHandle(dde_ready);
}

/* ======================================================================================== */
/* The entry                                                                                  */
/* ======================================================================================== */

static void send_begin(const char *id)
{
    send_id = id;
    probe_begin(id);
    probe_in_init(id);
    probe_env("start");
}

void w95t_entry(void)
{
    char depth[8];

    probe_no_fault_box();
    send_instance = GetModuleHandleA(NULL);
    send_started = GetTickCount();
    send_main_tid = GetCurrentThreadId();
    if (probe_has_argument(SEND_W_SENDER)) {
        send_sender_kid();
    }
    if (probe_has_argument(SEND_W_ALLOC)) {
        send_alloc_kid();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(SEND_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(SEND_CODE | 0xED);
    }
    SetEnvironmentVariableA(SEND_DEPTH, "1");
    send_clock_bind();
    send_share = send_map();
    if (probe_has_argument(SEND_W_BURST)) {
        send_begin(SEND_ID);
        if (send_share != NULL) {
            send_burst_entry();
        }
    } else if (probe_has_argument(SEND_W_LOOPS)) {
        send_begin(LOOP_ID);
        loop_entry();
    } else if (probe_has_argument(SEND_W_TEND)) {
        send_begin(TEND_ID);
        tend_entry();
    } else if (probe_has_argument(SEND_W_DDE)) {
        send_begin(DDE_ID);
        dde_entry();
    } else {
        send_begin(SEND_ID);
        probe_start("mode");
        probe_str("r", "none");
        probe_end();
        probe_check(0, "mode");
    }
    if (send_share == NULL) {
        probe_start("share");
        probe_str("r", "none");
        probe_end();
    }
    probe_env("end");
    probe_finish();
}
