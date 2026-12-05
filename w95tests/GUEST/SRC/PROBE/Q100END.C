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
 * The end of a session, past Q92END and Q97END2: in what order WM_ENDSESSION
 * goes to two processes the caller is not, its lParam for a shut down, the
 * caller's other thread, EWX_FORCE, and whether the caller's own windows are
 * asked last or never. Our session.c asks the caller's windows in their
 * place, tells in asking order and leaves the last error alone, by rules run
 * 11 refuted or left open. Three entries share this program:
 *
 *   Q100END (/end3), in the very last block of copy A: a log-off or a shut
 *     down refused, so nothing ends. The caller, a child (/q100call), owns the
 *     topmost windows ca and cb; a third process (/q100third) owns xa and xb;
 *     this program owns pa and pl, pl refusing every WM_QUERYENDSESSION; all
 *     topmost, pl the lowest. Cases: xtop (ca, xa, pa, cb, xb, pl: Q97END2's,
 *     the third process asked first and newest), ptop (ca, pa, xa, cb, xb, pl:
 *     this program asked first, the third still newest), cthr (ca, xa, c2,
 *     pa, cb, xb, pl with c2 a window of the caller's second thread that
 *     refuses too: are a caller's windows its thread's or its process's?),
 *     and last, the one that would shut the machine down were it not
 *     refused, shut (xtop's stack, EWX_SHUTDOWN: a shut down's lParam);
 *   Q100ENDF (/endforce), the last line of copy T1's first boot:
 *     ExitWindowsEx(EWX_SHUTDOWN | EWX_FORCE) on xtop's stack, pl refusing:
 *     who is asked and told anything, in what order. It ends the session;
 *   Q100ENDZ (/endlast), copy T1's second boot, alone: EWX_SHUTDOWN with the
 *     caller's own window cr the only refuser (ca, xa, pa, cr, xb, pb): if
 *     the caller's windows are asked last, cr refuses and the session goes
 *     on; if never, it ends.
 *
 * How the log-offs on copy A cannot end it: before each call this program
 * reads the z-order back, and the caller calls only when pl (and c2) stand
 * above every window of anyone else, so that Program Manager and the console
 * are never asked. A guard thread answers any box that comes up meanwhile,
 * of any program, with IDCANCEL, WM_CLOSE, IDNO or its No or Cancel button,
 * never OK or Yes, and reads it only with GetWindowTextA, which sends nothing.
 *
 * The two entries that may end the session write C:\W95T\RESULTS\<ID>.RAN
 * first, and do nothing but a "skip" line if it is already there, so that a
 * list started again never repeats them. Their trace is written and flushed
 * before the call; what arrives during it is also appended, one flushed line
 * an arrival, to C:\W95T\RESULTS\<ID>.ARR by whichever process gets it.
 *
 * Children never write a line; they leave what they saw in the shared block
 * Q100ESHR. Every child ends itself, and none ends while it owns the active
 * window (Program Manager would leave its icon).
 */

#include "PROBEIN.H"
#include "PROBEPX.H"
#include "PROBESH.H"

#define END_ID "Q100END"
#define ENDF_ID "Q100ENDF"
#define ENDZ_ID "Q100ENDZ"

/* No word holds another. */
#define END_W_REFUSED "/end3"
#define END_W_FORCE "/endforce"
#define END_W_LAST "/endlast"
#define END_W_CALL "/q100call"
#define END_W_THIRD "/q100third"

#define END_DEPTH "Q100EDEPTH"
#define END_CODE 0xA5000000UL
#define END_SHARE_NAME "Q100ESHR"
#define END_SHARE_SIZE 4096
#define END_MUTEX_NAME "Q100EMTX"
#define END_GO_EVENT "Q100EGO"
#define END_BYE_EVENT "Q100EBYE"
#define END_SENTINEL 0xA5A5UL
#define END_LATE_MS 27000
#define END_RESULTS "C:\\W95T\\RESULTS\\"

#define END_AGREE_CLASS "W95T_Q100EA"
#define END_REFUSE_CLASS "W95T_Q100EN"

/* The 1994 headers predate it. */
#ifndef BM_CLICK
#define BM_CLICK 0x00F5
#endif

/* The windows, by label. */
#define END_CA 0
#define END_CB 1
#define END_C2 2
#define END_CR 3
#define END_XA 4
#define END_XB 5
#define END_PA 6
#define END_PL 7
#define END_PB 8
#define END_WINDOWS 9

/* The cases, as the shared block carries them. */
#define END_K_XTOP 1
#define END_K_PTOP 2
#define END_K_SHUT 3
#define END_K_CTHR 4
#define END_K_FORCE 5
#define END_K_LAST 6

#define END_ARRIVALS 48
#define END_BOXES 6

static const char *const end_labels[END_WINDOWS] = {"ca", "cb", "c2", "cr", "xa",
                                                    "xb", "pa", "pl", "pb"};

/* One message of the session's end, as the window that got it saw it. */
typedef struct EndArrival
{
    DWORD seq;
    DWORD who;
    DWORD message;
    DWORD wparam;
    DWORD lparam;
    DWORD answer;
    DWORD at;
} EndArrival;

typedef struct EndShare
{
    volatile LONG seq;
    EndArrival arrivals[END_ARRIVALS];
    volatile DWORD windows[END_WINDOWS];
    volatile DWORD kind;
    volatile DWORD flags;
    volatile DWORD ready_call;
    volatile DWORD ready_third;
    volatile DWORD skip;
    volatile DWORD called;
    volatile DWORD call_done;
    volatile DWORD side;
    volatile DWORD go_at;
    DWORD answer;
    DWORD error;
    DWORD elapsed;
    DWORD seq_at_return;
    char side_path[64];
    char id[12];
} EndShare;

typedef struct EndBox
{
    char title[40];
    char texts[2][64];
    char buttons[48];
    DWORD statics;
    DWORD whose;
    DWORD round;
} EndBox;

static const char *end_id = END_ID;
static HINSTANCE end_instance;
static DWORD end_started;
static EndShare *end_share;
static HANDLE end_mutex;
static HWND end_windows[END_WINDOWS];
static DWORD end_third_pid;
static DWORD end_call_pid;

/* ---- helpers --------------------------------------------------------------------------------- */

static void end_pump(DWORD ms)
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

static void end_error(const char *key, DWORD error)
{
    if (error == END_SENTINEL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

static EndShare *end_map(void)
{
    HANDLE mapping = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0,
                                        END_SHARE_SIZE, END_SHARE_NAME);

    if (mapping == NULL) {
        return NULL;
    }
    return (EndShare *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
}

static void end_register(const char *name, WNDPROC proc)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = end_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static int end_ours(HWND window)
{
    DWORD pid = 0;

    if (window == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

/* ---- the side file: one line an arrival, flushed, for a session that ends ------------------ */

static DWORD end_put(char *line, DWORD used, const char *text)
{
    while (*text != '\0' && used < 118) {
        line[used++] = *text++;
    }
    return used;
}

static DWORD end_put_number(char *line, DWORD used, DWORD value)
{
    char digits[12];
    DWORD count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0 && count < sizeof(digits));
    while (count > 0 && used < 118) {
        line[used++] = digits[--count];
    }
    return used;
}

static DWORD end_put_hex(char *line, DWORD used, DWORD value)
{
    used = end_put(line, used, "0x");
    if (used + 8 < 120) {
        used = probe_format_hex(line, used, value);
    }
    return used;
}

/* The arrival as a trace line would carry it, appended and flushed while the session lasts. */
static void end_side_line(const EndArrival *arrival)
{
    char line[128];
    DWORD used = 0;
    DWORD written;
    HANDLE file;

    if (!end_share->side || end_share->side_path[0] == '\0') {
        return;
    }
    used = end_put(line, used, end_share->id);
    used = end_put(line, used, "|qe|n=");
    used = end_put_number(line, used, arrival->seq);
    used = end_put(line, used, "|w=");
    used = end_put(line, used, arrival->who < END_WINDOWS ? end_labels[arrival->who] : "?");
    used = end_put(line, used, "|m=");
    used = end_put_hex(line, used, arrival->message);
    used = end_put(line, used, "|wp=");
    used = end_put_hex(line, used, arrival->wparam);
    used = end_put(line, used, "|lp=");
    used = end_put_hex(line, used, arrival->lparam);
    used = end_put(line, used, "|r=");
    used = end_put_number(line, used, arrival->answer);
    used = end_put(line, used, "|t=");
    used = end_put_number(line, used, arrival->at);
    line[used++] = '\r';
    line[used++] = '\n';
    file = CreateFileA(end_share->side_path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                       NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        SetFilePointer(file, 0, NULL, FILE_END);
        WriteFile(file, line, used, &written, NULL);
        FlushFileBuffers(file);
        CloseHandle(file);
    }
}

/* ---- the windows: one that agrees, one that refuses --------------------------------------------
 */

static int end_kept(UINT message)
{
    return message == WM_QUERYENDSESSION || message == WM_ENDSESSION || message == WM_CLOSE ||
           message == WM_DESTROY;
}

/*
 * Every window keeps what it is told of the session's end in the shared
 * block, under a mutex: the sends come one at a time for a refused end, but
 * a forced one may not wait for them.
 */
static void end_record(HWND window, UINT message, WPARAM wparam, LPARAM lparam, DWORD answer)
{
    DWORD who = (DWORD) GetWindowLongA(window, GWL_USERDATA);
    EndArrival *arrival;
    LONG seq;
    DWORD waited = WAIT_FAILED;

    if (end_share == NULL) {
        return;
    }
    if (end_mutex != NULL) {
        waited = WaitForSingleObject(end_mutex, 500);
    }
    seq = end_share->seq + 1;
    end_share->seq = seq;
    if (seq >= 1 && seq <= END_ARRIVALS) {
        arrival = &end_share->arrivals[seq - 1];
        arrival->seq = (DWORD) seq;
        arrival->who = who;
        arrival->message = message;
        arrival->wparam = (DWORD) wparam;
        arrival->lparam = (DWORD) lparam;
        arrival->answer = answer;
        arrival->at = GetTickCount() - end_share->go_at;
        end_side_line(arrival);
    }
    if (waited == WAIT_OBJECT_0 || waited == WAIT_ABANDONED) {
        ReleaseMutex(end_mutex);
    }
}

static LRESULT CALLBACK end_agree_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_QUERYENDSESSION) {
        end_record(window, message, wparam, lparam, TRUE);
        return TRUE;
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (end_kept(message)) {
        end_record(window, message, wparam, lparam, (DWORD) result);
    }
    return result;
}

/* FALSE to every WM_QUERYENDSESSION, so the session goes on. */
static LRESULT CALLBACK end_refuse_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    if (message == WM_QUERYENDSESSION) {
        end_record(window, message, wparam, lparam, FALSE);
        return FALSE;
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (end_kept(message)) {
        end_record(window, message, wparam, lparam, (DWORD) result);
    }
    return result;
}

/* A labelled topmost window, shown without taking the activation. */
static HWND end_make(DWORD label, int refuses, long x, long y)
{
    HWND window = CreateWindowExA(WS_EX_TOPMOST, refuses ? END_REFUSE_CLASS : END_AGREE_CLASS,
                                  end_labels[label], WS_OVERLAPPED | WS_CAPTION, (int) x, (int) y,
                                  130, 60, NULL, NULL, end_instance, NULL);

    if (window != NULL) {
        SetWindowLongA(window, GWL_USERDATA, (LONG) label);
        ShowWindow(window, SW_SHOWNOACTIVATE);
    }
    end_windows[label] = window;
    if (end_share != NULL) {
        end_share->windows[label] = (DWORD) window;
    }
    return window;
}

static void end_child_wait(HANDLE until, DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    while (GetTickCount() - start < ms) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        if (WaitForSingleObject(until, 20) == WAIT_OBJECT_0) {
            return;
        }
    }
}

/* ---- the children: the caller and the third process ---------------------------------------- */

static HANDLE end_c2_ready;
static volatile LONG end_c2_quit;

/* The caller's second thread: c2, which refuses, for cthr. */
static DWORD WINAPI end_c2_thread(LPVOID parameter)
{
    MSG message;

    (void) parameter;
    end_make(END_C2, 1, 460, 160);
    SetEvent(end_c2_ready);
    while (!end_c2_quit) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
    if (end_windows[END_C2] != NULL) {
        DestroyWindow(end_windows[END_C2]);
    }
    return 0;
}

/* The caller: its windows, then ExitWindowsEx once it is told it may. */
static void end_caller(void)
{
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, END_GO_EVENT);
    HANDLE bye = CreateEventA(NULL, TRUE, FALSE, END_BYE_EVENT);
    HANDLE thread = NULL;
    DWORD kind;
    DWORD start;

    end_share = end_map();
    end_mutex = CreateMutexA(NULL, FALSE, END_MUTEX_NAME);
    if (end_share == NULL || go == NULL || bye == NULL) {
        ExitProcess(END_CODE | 0xCEF);
    }
    end_register(END_AGREE_CLASS, end_agree_proc);
    end_register(END_REFUSE_CLASS, end_refuse_proc);
    kind = end_share->kind;
    end_make(END_CA, 0, 460, 20);
    if (kind == END_K_LAST) {
        end_make(END_CR, 1, 460, 300);
    } else {
        end_make(END_CB, 0, 460, 300);
    }
    if (kind == END_K_CTHR) {
        end_c2_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
        thread = CreateThread(NULL, 0, end_c2_thread, NULL, 0, NULL);
        if (thread != NULL) {
            WaitForSingleObject(end_c2_ready, 3000);
        }
    }
    end_share->ready_call = 1;
    end_child_wait(go, 15000);
    if (WaitForSingleObject(go, 0) == WAIT_OBJECT_0 && end_share->skip == 0) {
        end_share->called = 1;
        SetLastError(END_SENTINEL);
        start = GetTickCount();
        end_share->answer = (DWORD) ExitWindowsEx(end_share->flags, 0);
        end_share->error = GetLastError();
        end_share->elapsed = GetTickCount() - start;
        end_share->seq_at_return = (DWORD) end_share->seq;
    }
    end_share->call_done = 1;
    end_child_wait(bye, 30000);
    if (thread != NULL) {
        end_c2_quit = 1;
        WaitForSingleObject(thread, 2000);
        CloseHandle(thread);
    }
    if (end_windows[END_CR] != NULL) {
        DestroyWindow(end_windows[END_CR]);
    }
    if (end_windows[END_CB] != NULL) {
        DestroyWindow(end_windows[END_CB]);
    }
    DestroyWindow(end_windows[END_CA]);
    ExitProcess(END_CODE | 0xC1);
}

/* The third process: two windows that agree. */
static void end_third(void)
{
    HANDLE bye = CreateEventA(NULL, TRUE, FALSE, END_BYE_EVENT);

    end_share = end_map();
    end_mutex = CreateMutexA(NULL, FALSE, END_MUTEX_NAME);
    if (end_share == NULL || bye == NULL) {
        ExitProcess(END_CODE | 0xDEF);
    }
    end_register(END_AGREE_CLASS, end_agree_proc);
    end_register(END_REFUSE_CLASS, end_refuse_proc);
    end_make(END_XA, 0, 240, 20);
    end_make(END_XB, 0, 240, 300);
    end_share->ready_third = 1;
    end_child_wait(bye, 45000);
    DestroyWindow(end_windows[END_XB]);
    DestroyWindow(end_windows[END_XA]);
    ExitProcess(END_CODE | 0xD1);
}

/* ---- the guard: any box, answered never with OK or Yes -------------------------------------- */

static HWND end_seen[24];
static DWORD end_seen_count;
static EndBox end_boxes[END_BOXES];
static HWND end_box_windows[END_BOXES];
static volatile DWORD end_box_count;
static volatile LONG end_guard_stop;
static volatile DWORD end_guard_posts;

static int end_class_is(HWND window, const char *name)
{
    char text[16];

    text[0] = '\0';
    GetClassNameA(window, text, sizeof(text));
    return lstrcmpiA(text, name) == 0;
}

static int end_is_box(HWND window)
{
    return IsWindowVisible(window) && end_class_is(window, "#32770");
}

static BOOL CALLBACK end_snapshot_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (end_is_box(window) && end_seen_count < 24) {
        end_seen[end_seen_count++] = window;
    }
    return TRUE;
}

/* A box's texts by GetWindowTextA, which sends nothing: what each control was made with. */
static BOOL CALLBACK end_box_child(HWND window, LPARAM parameter)
{
    EndBox *box = (EndBox *) parameter;
    char text[32];
    DWORD used;

    if (end_class_is(window, "Static") && box->statics < 2) {
        GetWindowTextA(window, box->texts[box->statics], sizeof(box->texts[0]) - 1);
        if (box->texts[box->statics][0] != '\0') {
            box->statics++;
        }
    } else if (end_class_is(window, "Button")) {
        text[0] = '\0';
        GetWindowTextA(window, text, sizeof(text) - 1);
        used = (DWORD) lstrlenA(box->buttons);
        if (used + (DWORD) lstrlenA(text) + 2 < sizeof(box->buttons)) {
            if (used != 0) {
                lstrcatA(box->buttons, ",");
            }
            lstrcatA(box->buttons, text);
        }
    }
    return TRUE;
}

static BOOL CALLBACK end_find_no(HWND window, LPARAM parameter)
{
    HWND *found = (HWND *) parameter;
    char text[16];

    if (!end_class_is(window, "Button")) {
        return TRUE;
    }
    text[0] = '\0';
    GetWindowTextA(window, text, sizeof(text) - 1);
    if (lstrcmpiA(text, "No") == 0 || lstrcmpiA(text, "&No") == 0 ||
        lstrcmpiA(text, "Cancel") == 0 || lstrcmpiA(text, "&Cancel") == 0) {
        *found = window;
        return FALSE;
    }
    return TRUE;
}

static BOOL CALLBACK end_watch_one(HWND window, LPARAM parameter)
{
    EndBox *box;
    DWORD index;
    DWORD pid = 0;

    (void) parameter;
    if (!end_is_box(window)) {
        return TRUE;
    }
    for (index = 0; index < end_seen_count; index++) {
        if (end_seen[index] == window) {
            return TRUE;
        }
    }
    for (index = 0; index < end_box_count; index++) {
        if (end_box_windows[index] == window) {
            return TRUE;
        }
    }
    if (end_box_count >= END_BOXES) {
        return TRUE;
    }
    box = &end_boxes[end_box_count];
    probe_zero(box, sizeof(*box));
    GetWindowTextA(window, box->title, sizeof(box->title) - 1);
    GetWindowThreadProcessId(window, &pid);
    box->whose = pid == GetCurrentProcessId() ? 1
                 : pid == end_call_pid        ? 2
                 : pid == end_third_pid       ? 3
                                              : 4;
    EnumChildWindows(window, (WNDENUMPROC) end_box_child, (LPARAM) box);
    end_box_windows[end_box_count] = window;
    end_box_count++;
    return TRUE;
}

/* Any new box: IDCANCEL, WM_CLOSE, IDNO, then a click on its No or Cancel, 250 ms apart. */
static DWORD WINAPI end_guard(LPVOID parameter)
{
    DWORD index;
    HWND window;
    HWND button;

    (void) parameter;
    while (!end_guard_stop) {
        Sleep(250);
        if (end_guard_stop) {
            break;
        }
        EnumWindows((WNDENUMPROC) end_watch_one, 0);
        for (index = 0; index < end_box_count; index++) {
            window = end_box_windows[index];
            if (window == NULL) {
                continue;
            }
            if (!IsWindow(window)) {
                end_box_windows[index] = NULL;
                continue;
            }
            end_boxes[index].round++;
            end_guard_posts++;
            switch (end_boxes[index].round) {
            case 1:
                PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
                break;
            case 2:
                PostMessageA(window, WM_CLOSE, 0, 0);
                break;
            case 3:
                PostMessageA(window, WM_COMMAND, IDNO, 0);
                break;
            default:
                button = NULL;
                EnumChildWindows(window, (WNDENUMPROC) end_find_no, (LPARAM) &button);
                if (button != NULL) {
                    PostMessageA(button, BM_CLICK, 0, 0);
                }
                break;
            }
        }
    }
    return 0;
}

static HANDLE end_guard_start(void)
{
    DWORD id;

    end_seen_count = 0;
    end_box_count = 0;
    end_guard_posts = 0;
    end_guard_stop = 0;
    EnumWindows((WNDENUMPROC) end_snapshot_one, 0);
    return CreateThread(NULL, 0, end_guard, NULL, 0, &id);
}

static void end_guard_end(HANDLE thread)
{
    DWORD index;
    DWORD text;

    end_guard_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    for (index = 0; index < end_box_count; index++) {
        const EndBox *box = &end_boxes[index];

        probe_start("guardbox");
        probe_u32("n", index);
        probe_u32("whose", box->whose);
        probe_u32("closes", box->round);
        probe_u32("gone", (DWORD) (end_box_windows[index] == NULL));
        probe_short_text("t", box->title);
        probe_short_text("b", box->buttons[0] != '\0' ? box->buttons : "-");
        probe_end();
        for (text = 0; text < box->statics; text++) {
            probe_start("boxs");
            probe_u32("n", index);
            probe_u32("i", text);
            probe_short_text("t", box->texts[text]);
            probe_end();
        }
    }
    probe_start("guard");
    probe_u32("boxes", end_box_count);
    probe_u32("posts", end_guard_posts);
    probe_end();
}

/* ---- this program: the cases ------------------------------------------------------------------
 */

static const char *end_label(HWND window)
{
    DWORD index;

    if (window == NULL) {
        return "null";
    }
    for (index = 0; index < END_WINDOWS; index++) {
        if (end_windows[index] == window) {
            return end_labels[index];
        }
    }
    return end_ours(window) ? "ours" : "x";
}

/*
 * The top-level windows from the top: the first refuser's place (pl's, or
 * c2's above it, or 0), and how many windows of anyone else stand above it.
 */
static DWORD end_zorder(DWORD *foreign_above, const char **top, DWORD refuser_label)
{
    HWND window = GetTopWindow(NULL);
    DWORD place = 0;
    DWORD refuser = 0;
    DWORD foreign = 0;
    const char *label;
    char name[32];

    *top = "none";
    while (window != NULL && place < 16) {
        place++;
        label = end_label(window);
        if (place == 1) {
            *top = label;
        }
        name[0] = '\0';
        if (label[0] == 'x' && label[1] == '\0') {
            GetClassNameA(window, name, sizeof(name));
        }
        probe_start("z");
        probe_u32("i", place);
        probe_str("w", label);
        if (name[0] != '\0') {
            probe_short_text("cls", name);
        }
        probe_u32("vis", (DWORD) (IsWindowVisible(window) != 0));
        probe_u32("top", (DWORD) ((GetWindowLongA(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0));
        probe_end();
        if (refuser_label < END_WINDOWS && window == end_windows[refuser_label] && refuser == 0) {
            refuser = place;
        }
        if (refuser == 0 && label[0] == 'x' && label[1] == '\0' && IsWindowVisible(window)) {
            foreign++;
        }
        window = GetWindow(window, GW_HWNDNEXT);
    }
    *foreign_above = foreign;
    return refuser;
}

/* The case's windows made topmost in turn from the bottom up, @p order from the top. */
static void end_stack(const DWORD *order, DWORD count)
{
    DWORD index = count;

    while (index > 0) {
        index--;
        if (end_windows[order[index]] != NULL) {
            SetWindowPos(end_windows[order[index]], HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
    }
}

static DWORD end_child_end(PROCESS_INFORMATION *process, int started)
{
    DWORD code = 0;
    DWORD start = GetTickCount();

    if (!started) {
        return 0;
    }
    while (WaitForSingleObject(process->hProcess, 20) != WAIT_OBJECT_0) {
        end_pump(0);
        if (GetTickCount() - start >= 6000) {
            if (end_windows[END_PA] != NULL) {
                SetForegroundWindow(end_windows[END_PA]);
                end_pump(100);
            }
            TerminateProcess(process->hProcess, 0xDEAD);
            WaitForSingleObject(process->hProcess, 3000);
            break;
        }
    }
    GetExitCodeProcess(process->hProcess, &code);
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);
    return code;
}

static const char *end_message_name(DWORD message)
{
    switch (message) {
    case WM_QUERYENDSESSION:
        return "query";
    case WM_ENDSESSION:
        return "end";
    case WM_CLOSE:
        return "close";
    case WM_DESTROY:
        return "destroy";
    default:
        return "?";
    }
}

static void end_arrival_lines(void)
{
    DWORD index;

    for (index = 0; index < END_ARRIVALS && index < (DWORD) end_share->seq; index++) {
        const EndArrival *arrival = &end_share->arrivals[index];

        probe_start("qe");
        probe_u32("n", arrival->seq);
        probe_str("w", arrival->who < END_WINDOWS ? end_labels[arrival->who] : "?");
        probe_str("m", end_message_name(arrival->message));
        probe_hex("wp", arrival->wparam);
        probe_hex("lp", arrival->lparam);
        probe_u32("r", arrival->answer);
        probe_end();
    }
}

/* A trace written so far, on the disk before a call that may end the session. */
static void end_flush(void)
{
    FlushFileBuffers(GetStdHandle(STD_OUTPUT_HANDLE));
}

/* RESULTS\<ID>.RAN made now; 0 if it was there already, so that the entry is not run again. */
static int end_mark(const char *id)
{
    char path[64];
    HANDLE file;
    DWORD written;

    lstrcpyA(path, END_RESULTS);
    lstrcatA(path, id);
    lstrcatA(path, ".RAN");
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return GetLastError() == ERROR_FILE_EXISTS ? 0 : 1;
    }
    WriteFile(file, "ran\r\n", 5, &written, NULL);
    FlushFileBuffers(file);
    CloseHandle(file);
    return 1;
}

typedef struct EndCase
{
    const char *tag;
    DWORD kind;
    DWORD flags;
    DWORD refuser;
    DWORD order[7];
    DWORD count;
} EndCase;

/* clang-format off */
static const EndCase end_cases[] = {
    {"xtop", END_K_XTOP, EWX_LOGOFF, END_PL,
     {END_CA, END_XA, END_PA, END_CB, END_XB, END_PL, 0}, 6},
    {"ptop", END_K_PTOP, EWX_LOGOFF, END_PL,
     {END_CA, END_PA, END_XA, END_CB, END_XB, END_PL, 0}, 6},
    {"cthr", END_K_CTHR, EWX_LOGOFF, END_C2,
     {END_CA, END_XA, END_C2, END_PA, END_CB, END_XB, END_PL}, 7},
    {"shut", END_K_SHUT, EWX_SHUTDOWN, END_PL,
     {END_CA, END_XA, END_PA, END_CB, END_XB, END_PL, 0}, 6},
    {"force", END_K_FORCE, EWX_SHUTDOWN | EWX_FORCE, END_PL,
     {END_CA, END_XA, END_PA, END_CB, END_XB, END_PL, 0}, 6},
    {"last", END_K_LAST, EWX_SHUTDOWN, END_CR,
     {END_CA, END_XA, END_PA, END_CR, END_XB, END_PB, 0}, 6},
};
/* clang-format on */

/*
 * One case: the third process and the caller made, this program's two
 * windows, the stack read back, the call made by the caller once it is safe
 * (or, for the two that may end the session, once everything is written),
 * then every arrival, the answer and who is left.
 */
static void end_case(const EndCase *one, int ending)
{
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, END_GO_EVENT);
    HANDLE bye = CreateEventA(NULL, TRUE, FALSE, END_BYE_EVENT);
    PROCESS_INFORMATION third;
    PROCESS_INFORMATION caller;
    HANDLE guard;
    HWND tty;
    HWND manager;
    const char *top = "none";
    DWORD index;
    DWORD refuser;
    DWORD foreign = 0;
    DWORD start;
    DWORD alive = 0;
    DWORD told = 0;
    DWORD caller_code;
    DWORD third_code;
    int third_up;
    int caller_up = 0;
    int safe;

    probe_phase(one->tag);
    if (go == NULL || bye == NULL) {
        probe_start("endset");
        probe_str("c", one->tag);
        probe_str("missing", "events");
        probe_end();
        return;
    }
    ResetEvent(go);
    ResetEvent(bye);
    end_share->seq = 0;
    probe_zero(end_share->arrivals, sizeof(end_share->arrivals));
    for (index = 0; index < END_WINDOWS; index++) {
        end_windows[index] = NULL;
        end_share->windows[index] = 0;
    }
    end_share->kind = one->kind;
    end_share->flags = one->flags;
    end_share->ready_call = 0;
    end_share->ready_third = 0;
    end_share->skip = 0;
    end_share->called = 0;
    end_share->call_done = 0;
    end_make(END_PA, 0, 20, 20);
    if (one->kind == END_K_LAST) {
        end_make(END_PB, 0, 20, 300);
    } else {
        end_make(END_PL, 1, 20, 300);
    }
    tty = FindWindowA("tty", NULL);
    manager = FindWindowA("Progman", NULL);
    third_up = probe_spawn_self(END_W_THIRD, &third);
    for (start = GetTickCount();
         third_up && !end_share->ready_third && GetTickCount() - start < 8000;) {
        end_pump(20);
    }
    if (third_up && end_share->ready_third) {
        end_third_pid = third.dwProcessId;
        caller_up = probe_spawn_self(END_W_CALL, &caller);
        if (caller_up) {
            end_call_pid = caller.dwProcessId;
        }
    }
    for (start = GetTickCount();
         caller_up && !end_share->ready_call && GetTickCount() - start < 8000;) {
        end_pump(20);
    }
    for (index = END_CA; index <= END_XB; index++) {
        end_windows[index] = (HWND) end_share->windows[index];
    }
    probe_start("endset");
    probe_str("c", one->tag);
    probe_hex("flags", one->flags);
    probe_u32("third", (DWORD) third_up);
    probe_u32("caller", (DWORD) caller_up);
    probe_u32("ready", (DWORD) (end_share->ready_third + end_share->ready_call));
    probe_set("tty", tty);
    probe_set("pm", manager);
    probe_end();
    SetForegroundWindow(end_windows[END_PA]);
    end_pump(200);
    end_stack(one->order, one->count);
    end_pump(300);
    refuser = end_zorder(&foreign, &top, one->refuser);
    safe = caller_up && end_share->ready_call && end_share->ready_third && refuser != 0 &&
           foreign == 0 && lstrcmpA(top, "ca") == 0;
    for (index = 0; index < one->count; index++) {
        HWND window = end_windows[one->order[index]];

        if (window == NULL || !IsWindow(window)) {
            safe = 0;
        }
    }
    probe_start("safe");
    probe_str("c", one->tag);
    probe_u32("r", (DWORD) safe);
    probe_u32("rplace", refuser);
    probe_u32("foreign", foreign);
    probe_str("top", top);
    probe_str("fg", end_label(GetForegroundWindow()));
    probe_end();
    /* The two ending cases call whatever stands below: that is what they ask. */
    end_share->skip = safe || ending ? 0 : 1;
    if (ending) {
        end_share->side = 1;
        probe_start("side");
        /* The path is RESULTS\<ID>.ARR, past a value's 24 characters. */
        probe_str("f", "arr");
        probe_end();
        end_flush();
    }
    guard = end_guard_start();
    end_share->go_at = GetTickCount();
    SetEvent(go);
    for (start = GetTickCount();
         caller_up && !end_share->call_done && GetTickCount() - start < 25000;) {
        end_pump(20);
    }
    end_pump(800);
    end_guard_end(guard);
    end_share->side = 0;
    end_arrival_lines();
    for (index = 0; index < END_WINDOWS; index++) {
        if (end_windows[index] != NULL && IsWindow(end_windows[index])) {
            alive++;
        }
    }
    for (index = 0; index < END_ARRIVALS && index < (DWORD) end_share->seq; index++) {
        if (end_share->arrivals[index].message == WM_ENDSESSION) {
            told++;
        }
    }
    probe_start("ewx");
    probe_str("c", one->tag);
    probe_u32("called", end_share->called);
    probe_hex("r", end_share->answer);
    end_error("err", end_share->called ? end_share->error : END_SENTINEL);
    probe_u32("el", end_share->elapsed);
    probe_u32("before", end_share->seq_at_return);
    probe_u32("n", (DWORD) end_share->seq);
    probe_end();
    probe_start("ewx2");
    probe_str("c", one->tag);
    probe_u32("told", told);
    probe_u32("alive", alive);
    probe_str("fg", end_label(GetForegroundWindow()));
    probe_end();
    SetForegroundWindow(end_windows[END_PA]);
    end_pump(100);
    SetEvent(bye);
    caller_code = end_child_end(&caller, caller_up);
    third_code = end_child_end(&third, third_up);
    probe_start("after");
    probe_str("c", one->tag);
    probe_u32("tty", (DWORD) (tty != NULL && IsWindow(tty)));
    probe_u32("pm", (DWORD) (manager != NULL && IsWindow(manager)));
    probe_hex("ccode", caller_code);
    probe_hex("xcode", third_code);
    probe_end();
    if (end_windows[END_PL] != NULL) {
        DestroyWindow(end_windows[END_PL]);
    }
    if (end_windows[END_PB] != NULL) {
        DestroyWindow(end_windows[END_PB]);
    }
    DestroyWindow(end_windows[END_PA]);
    end_pump(200);
    CloseHandle(go);
    CloseHandle(bye);
}

static void end_refused(void)
{
    DWORD index;

    for (index = 0; index < 4; index++) {
        if (GetTickCount() - end_started >= END_LATE_MS) {
            probe_start("late");
            probe_str("skipped", end_cases[index].tag);
            probe_end();
            continue;
        }
        end_case(&end_cases[index], 0);
    }
}

/* One of the two cases that may end the session, once only, whatever list runs it again. */
static void end_ending(const EndCase *one, const char *id)
{
    if (!end_mark(id)) {
        probe_start("skip");
        probe_str("r", "ran");
        probe_end();
        return;
    }
    lstrcpyA(end_share->side_path, END_RESULTS);
    lstrcatA(end_share->side_path, id);
    lstrcatA(end_share->side_path, ".ARR");
    DeleteFileA(end_share->side_path);
    end_case(one, 1);
}

void w95t_entry(void)
{
    char depth[8];

    probe_no_fault_box();
    end_instance = GetModuleHandleA(NULL);
    end_started = GetTickCount();
    if (probe_has_argument(END_W_CALL)) {
        end_caller();
    }
    if (probe_has_argument(END_W_THIRD)) {
        end_third();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(END_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(END_CODE | 0xED);
    }
    SetEnvironmentVariableA(END_DEPTH, "1");
    if (probe_has_argument(END_W_FORCE)) {
        end_id = ENDF_ID;
    } else if (probe_has_argument(END_W_LAST)) {
        end_id = ENDZ_ID;
    }
    probe_begin(end_id);
    probe_in_init(end_id);
    probe_env("start");
    end_share = end_map();
    end_mutex = CreateMutexA(NULL, FALSE, END_MUTEX_NAME);
    if (end_share == NULL) {
        probe_start("share");
        probe_str("r", "none");
        probe_end();
        probe_check(0, "share");
    } else {
        probe_zero(end_share, sizeof(EndShare));
        lstrcpyA(end_share->id, end_id);
        end_register(END_AGREE_CLASS, end_agree_proc);
        end_register(END_REFUSE_CLASS, end_refuse_proc);
        if (probe_has_argument(END_W_FORCE)) {
            end_ending(&end_cases[4], ENDF_ID);
        } else if (probe_has_argument(END_W_LAST)) {
            end_ending(&end_cases[5], ENDZ_ID);
        } else if (probe_has_argument(END_W_REFUSED)) {
            end_refused();
        } else {
            probe_start("mode");
            probe_str("r", "none");
            probe_end();
            probe_check(0, "mode");
        }
    }
    probe_env("end");
    probe_finish();
}
