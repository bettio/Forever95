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
 * The clipboard viewer chain as Windows 95 runs it: who hears of a change and
 * when, and what joining and leaving tell whom. Three hidden windows of this
 * program, v1, v2 and v3, follow the chain as the SDK asks (WM_DRAWCLIPBOARD
 * passed on to the next, WM_CHANGECBCHAIN taken or passed on), each answering
 * WM_CHANGECBCHAIN with a value of its own (0x111, 0x222, 0x333) so that
 * ChangeClipboardChain's answer names whose it is; a fourth, own, opens the
 * clipboard. Every phase announces itself on a "phase" line, each call's
 * answer and the chain's first window after it (GetClipboardViewer) follow on
 * a "ret" line, and a "pump" line after 150 ms of the message loop: the
 * clipboard messages traced before a call's "ret" came inside it, those after
 * it through the queue.
 *   - set1, set2: SetClipboardViewer for v1, then v2: the answer, and whether
 *     WM_DRAWCLIPBOARD comes at once;
 *   - empty, setdata, noop, addfmt: OpenClipboard, EmptyClipboard alone and
 *     CloseClipboard; the same with SetClipboardData; an open and close
 *     changing nothing; SetClipboardData without EmptyClipboard;
 *   - rmnone, rmsecond, readd, rmfirst, rmlast: ChangeClipboardChain for v3,
 *     which is not in the chain, for v1 behind v2, v1 joining again in front,
 *     then leaving as the first, and v2 leaving as the last of the probe's:
 *     what each is told and the answer;
 *   - kid1, kid2: v1 in the chain, a window of a child process joins in front
 *     of it and is destroyed without leaving (kid1), or its process ends
 *     with it there (kid2): what the child heard and saw, the chain's first
 *     window after it, and whether v1 hears the next change; then the chain
 *     is repaired (ChangeClipboardChain on the dead window, else v1 made
 *     first again) and v1 leaves.
 * The chain ends as it was found (restored=1 on the "chain" line, compared by
 * GetClipboardViewer, which this program takes by name).
 *
 * The clipboard is the machine's: the probe first keeps every format it finds
 * held in a block (a bitmap or palette through CF_DIB), empties it, and at its
 * end, after its windows have left the chain, puts back what it kept, saying
 * restored=1 or naming what it lost. The child is this program started
 * again ("/q100vkid N"); it writes no line, answers through the mapping
 * W95T_Q100CBV and ends itself at 4 s, and this process runs its message
 * loop while it waits, since the child's window passes WM_DRAWCLIPBOARD on to
 * v1. Windows are printed by name (kid for the child's), never as numbers.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBEMS.H"

#define Q100V_ID "Q100CBV"
#define Q100V_KID_WORD "/q100vkid"
#define Q100V_MAP_NAME "W95T_Q100CBV"
#define Q100V_CLASS "W95T_Q100CBV"
#define Q100V_SENTINEL 0x0000A5A5UL
#define Q100V_PUMP_MS 150UL
#define Q100V_KID_LIFE_MS 4000UL
#define Q100V_KID_WAIT_MS 6000UL
#define Q100V_KID_CODE 0x10000000UL
#define Q100V_GUARD_CODE 0x100DEAD0UL
#define Q100V_DONE 0x100D0E00UL
#define Q100V_STOPPED 0xDEADDEADUL
#define Q100V_ABSENT 0xFFFFFFFFUL
#define Q100V_FLAGS (GMEM_MOVEABLE | GMEM_DDESHARE)
#define Q100V_KEEP_MAX 24
#define Q100V_KEEP_BYTES (4UL * 1024 * 1024)
#define Q100V_LIST_MAX 64

#define Q100V_KID_DESTROY 1
#define Q100V_KID_EXIT 2

/* The child's answers, one slot each. */
#define Q100V_SLOT_WINDOW 2
#define Q100V_SLOT_JOINED 3
#define Q100V_SLOT_DRAWS 4
#define Q100V_SLOT_DESTROYED 5
#define Q100V_SLOT_HEAD 6
#define Q100V_SLOT_CHANGES 7

#define Q100V_V1 0
#define Q100V_V2 1
#define Q100V_V3 2
#define Q100V_OWN 3
#define Q100V_WINDOWS 4

typedef HWND(WINAPI *Q100VViewer)(void);

typedef struct Q100VWindow
{
    HWND window;
    HWND next;
    LRESULT answer;
    const char *name;
} Q100VWindow;

typedef struct Q100VKept
{
    UINT format;
    HGLOBAL copy;
} Q100VKept;

static Q100VWindow q100v_windows[Q100V_WINDOWS] = {
    {NULL, NULL, 0x111, "v1"},
    {NULL, NULL, 0x222, "v2"},
    {NULL, NULL, 0x333, "v3"},
    {NULL, NULL, 0x444, "own"},
};

static Q100VViewer q100v_viewer;
static HWND q100v_before;
static DWORD *q100v_slots;
static HWND q100v_kid_next;
static DWORD q100v_kid_draws;
static DWORD q100v_kid_changes;
static Q100VKept q100v_kept[Q100V_KEEP_MAX];
static DWORD q100v_kept_count;
static char q100v_lost[25];
static DWORD q100v_lost_length;
static UINT q100v_list[Q100V_LIST_MAX];

/* ---- lines ------------------------------------------------------------------------------ */

static void q100v_arm(void)
{
    SetLastError(Q100V_SENTINEL);
}

static void q100v_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

/* The chain's first window, or Q100V_ABSENT where GetClipboardViewer is not exported. */
static HWND q100v_head(void)
{
    return q100v_viewer != NULL ? q100v_viewer() : (HWND) Q100V_ABSENT;
}

static void q100v_head_key(const char *key, HWND head)
{
    if (head == (HWND) Q100V_ABSENT) {
        probe_str(key, "absent");
    } else {
        probe_window(key, head);
    }
}

/* A call's answer, a window's by its name, and the chain's first window after it. */
static void q100v_after(const char *call, DWORD answer, DWORD error, int window)
{
    HWND head = q100v_head();

    probe_start("ret");
    probe_str("c", call);
    if (window) {
        probe_window("r", (HWND) answer);
    } else {
        probe_hex("r", answer);
    }
    probe_hex("e", error);
    q100v_head_key("head", head);
    probe_end();
}

/* The message loop for a while, dispatching as D what was posted. */
static void q100v_pump(const char *call)
{
    MSG message;
    DWORD start = GetTickCount();
    DWORD count = 0;

    while (GetTickCount() - start < Q100V_PUMP_MS) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            probe_ms_dispatch(&message);
            count++;
        }
        MsgWaitForMultipleObjects(0, NULL, FALSE, 20, QS_ALLINPUT);
    }
    probe_start("pump");
    probe_str("c", call);
    probe_u32("n", count);
    probe_end();
}

/* ---- the probe's windows ---------------------------------------------------------------- */

static Q100VWindow *q100v_find(HWND window)
{
    DWORD index;

    for (index = 0; index < Q100V_WINDOWS; index++) {
        if (q100v_windows[index].window == window && window != NULL) {
            return &q100v_windows[index];
        }
    }
    return NULL;
}

/* A viewer as the SDK asks: tells the next window, takes a leaving next window's next. */
static LRESULT CALLBACK q100v_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    Q100VWindow *me = q100v_find(window);
    LRESULT result = 0;

    if (!probe_quiet && (message == WM_DESTROY || (message >= 0x0305 && message <= 0x030E))) {
        probe_trace(kind, window, message, wparam, lparam);
    }
    if (message == WM_DRAWCLIPBOARD && me != NULL) {
        if (me->next != NULL) {
            SendMessageA(me->next, WM_DRAWCLIPBOARD, wparam, lparam);
        }
    } else if (message == WM_CHANGECBCHAIN && me != NULL) {
        if ((HWND) wparam == me->next) {
            me->next = (HWND) lparam;
        } else if (me->next != NULL) {
            SendMessageA(me->next, WM_CHANGECBCHAIN, wparam, lparam);
        }
        result = me->answer;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_ms_leave();
    return result;
}

static int q100v_windows_make(void)
{
    WNDCLASSA klass;
    DWORD index;

    probe_zero(&klass, sizeof(klass));
    klass.lpfnWndProc = q100v_proc;
    klass.hInstance = GetModuleHandleA(NULL);
    klass.lpszClassName = Q100V_CLASS;
    RegisterClassA(&klass);
    for (index = 0; index < Q100V_WINDOWS; index++) {
        Q100VWindow *entry = &q100v_windows[index];

        entry->window = CreateWindowExA(0, Q100V_CLASS, entry->name, WS_OVERLAPPED, 0, 0, 64, 48,
                                        NULL, NULL, GetModuleHandleA(NULL), NULL);
        if (entry->window == NULL) {
            return 0;
        }
        probe_name_window(entry->window, entry->name);
    }
    return 1;
}

static HWND q100v_window(DWORD index)
{
    return q100v_windows[index].window;
}

/* ---- the clipboard, kept and put back --------------------------------------------------- */

static void q100v_put_decimal(char *text, DWORD *length, DWORD value)
{
    char digits[10];
    DWORD count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (count > 0) {
        text[(*length)++] = digits[--count];
    }
}

static void q100v_lose(UINT format)
{
    if (q100v_lost_length + 6 < sizeof(q100v_lost)) {
        if (q100v_lost_length != 0) {
            q100v_lost[q100v_lost_length++] = ',';
        }
        if (format >= 0xC000) {
            q100v_lost[q100v_lost_length++] = 'r';
        } else {
            q100v_put_decimal(q100v_lost, &q100v_lost_length, format);
        }
    }
    q100v_lost[q100v_lost_length] = '\0';
}

static int q100v_handle_format(UINT format)
{
    return format == CF_BITMAP || format == CF_METAFILEPICT || format == CF_PALETTE ||
           format == CF_ENHMETAFILE || format == CF_OWNERDISPLAY || format == CF_DSPBITMAP ||
           format == CF_DSPMETAFILEPICT || format == CF_DSPENHMETAFILE ||
           (format >= CF_PRIVATEFIRST && format <= CF_PRIVATELAST) ||
           (format >= CF_GDIOBJFIRST && format <= CF_GDIOBJLAST);
}

static HGLOBAL q100v_block(const void *bytes, DWORD size)
{
    HGLOBAL block = GlobalAlloc(Q100V_FLAGS, size);
    BYTE *target;
    DWORD index;

    if (block == NULL) {
        return NULL;
    }
    target = (BYTE *) GlobalLock(block);
    if (target == NULL) {
        GlobalFree(block);
        return NULL;
    }
    for (index = 0; index < size; index++) {
        target[index] = ((const BYTE *) bytes)[index];
    }
    GlobalUnlock(block);
    return block;
}

static void q100v_keep_one(UINT format)
{
    HANDLE data = GetClipboardData(format);
    DWORD size = data != NULL ? (DWORD) GlobalSize(data) : 0;
    const BYTE *bytes;
    HGLOBAL copy;

    if (size == 0 || size > Q100V_KEEP_BYTES || q100v_kept_count == Q100V_KEEP_MAX) {
        q100v_lose(format);
        return;
    }
    bytes = (const BYTE *) GlobalLock(data);
    copy = bytes != NULL ? q100v_block(bytes, size) : NULL;
    if (bytes != NULL) {
        GlobalUnlock(data);
    }
    if (copy == NULL) {
        q100v_lose(format);
        return;
    }
    q100v_kept[q100v_kept_count].format = format;
    q100v_kept[q100v_kept_count].copy = copy;
    q100v_kept_count++;
}

/*
 * Every format the clipboard holds: a block's bytes copied, a bitmap or a
 * palette kept when CF_DIB is offered beside it, anything else lost; then
 * the clipboard emptied, before any window of the probe's is a viewer.
 */
static void q100v_keep(void)
{
    DWORD walked = 0;
    DWORD dib = 0;
    DWORD text = 0xFFFFFFFFUL;
    DWORD index;
    HANDLE data;
    UINT format = 0;

    q100v_lost[0] = '\0';
    q100v_lost_length = 0;
    if (!OpenClipboard(q100v_window(Q100V_OWN))) {
        probe_start("keep");
        probe_u32("open", 0);
        probe_end();
        return;
    }
    while (walked < Q100V_LIST_MAX) {
        format = EnumClipboardFormats(format);
        if (format == 0) {
            break;
        }
        q100v_list[walked++] = format;
        dib |= format == CF_DIB;
    }
    for (index = 0; index < walked; index++) {
        if (q100v_handle_format(q100v_list[index])) {
            if (!dib || (q100v_list[index] != CF_BITMAP && q100v_list[index] != CF_PALETTE)) {
                q100v_lose(q100v_list[index]);
            }
        } else {
            q100v_keep_one(q100v_list[index]);
        }
    }
    data = GetClipboardData(CF_TEXT);
    if (data != NULL) {
        const char *bytes = (const char *) GlobalLock(data);

        if (bytes != NULL) {
            text = (DWORD) lstrlenA(bytes);
            GlobalUnlock(data);
        }
    }
    EmptyClipboard();
    CloseClipboard();
    probe_start("keep");
    probe_u32("open", 1);
    probe_u32("n", walked);
    probe_u32("kept", q100v_kept_count);
    probe_s32("text", (long) text);
    probe_str("lost", q100v_lost_length != 0 ? q100v_lost : "-");
    probe_end();
}

static void q100v_restore(void)
{
    DWORD put = 0;
    DWORD count = 0;
    DWORD index;

    if (!OpenClipboard(q100v_window(Q100V_OWN))) {
        probe_start("restore");
        probe_u32("restored", 0);
        probe_end();
        return;
    }
    EmptyClipboard();
    for (index = 0; index < q100v_kept_count; index++) {
        if (SetClipboardData(q100v_kept[index].format, q100v_kept[index].copy) != NULL) {
            put++;
        } else {
            GlobalFree(q100v_kept[index].copy);
        }
    }
    CloseClipboard();
    if (OpenClipboard(q100v_window(Q100V_OWN))) {
        count = (DWORD) CountClipboardFormats();
        CloseClipboard();
    }
    probe_start("restore");
    probe_u32("kept", q100v_kept_count);
    probe_u32("put", put);
    probe_u32("n", count);
    probe_u32("restored", (DWORD) (put == q100v_kept_count && q100v_lost_length == 0));
    probe_str("lost", q100v_lost_length != 0 ? q100v_lost : "-");
    probe_end();
}

/* ---- the clipboard calls each phase makes ----------------------------------------------- */

static int q100v_open(void)
{
    DWORD answer;

    q100v_arm();
    answer = (DWORD) OpenClipboard(q100v_window(Q100V_OWN));
    q100v_after("open", answer, GetLastError(), 0);
    return answer != 0;
}

static void q100v_empty(void)
{
    DWORD answer;

    q100v_arm();
    answer = (DWORD) EmptyClipboard();
    q100v_after("empty", answer, GetLastError(), 0);
}

static void q100v_set(UINT format, const char *text)
{
    HGLOBAL block = q100v_block(text, (DWORD) lstrlenA(text) + 1);
    HANDLE answer;

    q100v_arm();
    answer = SetClipboardData(format, block);
    q100v_after("set", (DWORD) (answer != NULL), GetLastError(), 0);
}

static void q100v_close(void)
{
    DWORD answer;

    q100v_arm();
    answer = (DWORD) CloseClipboard();
    q100v_after("close", answer, GetLastError(), 0);
}

static void q100v_join(DWORD index, const char *call)
{
    HWND answer;

    q100v_arm();
    answer = SetClipboardViewer(q100v_window(index));
    q100v_windows[index].next = answer;
    q100v_after(call, (DWORD) answer, GetLastError(), 1);
}

static void q100v_leave(DWORD index, HWND next, const char *call)
{
    DWORD answer;

    q100v_arm();
    answer = (DWORD) ChangeClipboardChain(q100v_window(index), next);
    q100v_after(call, answer, GetLastError(), 0);
}

/* ---- the chain -------------------------------------------------------------------------- */

static void q100v_chain(void)
{
    q100v_phase("set1");
    q100v_join(Q100V_V1, "set1");
    q100v_pump("set1");
    q100v_phase("set2");
    q100v_join(Q100V_V2, "set2");
    q100v_pump("set2");

    q100v_phase("empty");
    if (q100v_open()) {
        q100v_empty();
        q100v_close();
    }
    q100v_pump("empty");
    q100v_phase("setdata");
    if (q100v_open()) {
        q100v_empty();
        q100v_set(CF_TEXT, "Viewer text");
        q100v_close();
    }
    q100v_pump("setdata");
    q100v_phase("noop");
    if (q100v_open()) {
        q100v_close();
    }
    q100v_pump("noop");
    q100v_phase("addfmt");
    if (q100v_open()) {
        q100v_set(RegisterClipboardFormatA("W95T Q100 Viewer"), "Added");
        q100v_close();
    }
    q100v_pump("addfmt");

    q100v_phase("rmnone");
    q100v_leave(Q100V_V3, NULL, "rmnone");
    q100v_pump("rmnone");
    q100v_phase("rmsecond");
    q100v_leave(Q100V_V1, q100v_windows[Q100V_V1].next, "rmsecond");
    q100v_pump("rmsecond");
    q100v_phase("readd");
    q100v_join(Q100V_V1, "readd");
    q100v_pump("readd");
    q100v_phase("rmfirst");
    q100v_leave(Q100V_V1, q100v_windows[Q100V_V1].next, "rmfirst");
    q100v_pump("rmfirst");
    q100v_phase("rmlast");
    q100v_leave(Q100V_V2, q100v_windows[Q100V_V2].next, "rmlast");
    q100v_pump("rmlast");
}

/* ---- a viewer of another process, destroyed without leaving ------------------------------- */

static void q100v_map_open(void)
{
    HANDLE map = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096,
                                    Q100V_MAP_NAME);

    q100v_slots = map != NULL ? (DWORD *) MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0) : NULL;
}

static DWORD WINAPI q100v_guard(LPVOID parameter)
{
    (void) parameter;
    Sleep(Q100V_KID_LIFE_MS);
    ExitProcess(Q100V_GUARD_CODE);
    return 0;
}

/* The child's viewer: counts what it hears and passes it on as the SDK asks; it writes no line. */
static LRESULT CALLBACK q100v_kid_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_DRAWCLIPBOARD) {
        q100v_kid_draws++;
        if (q100v_kid_next != NULL) {
            SendMessageA(q100v_kid_next, WM_DRAWCLIPBOARD, wparam, lparam);
        }
        return 0;
    }
    if (message == WM_CHANGECBCHAIN) {
        q100v_kid_changes++;
        if ((HWND) wparam == q100v_kid_next) {
            q100v_kid_next = (HWND) lparam;
        } else if (q100v_kid_next != NULL) {
            SendMessageA(q100v_kid_next, WM_CHANGECBCHAIN, wparam, lparam);
        }
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q100v_kid(DWORD mode)
{
    WNDCLASSA klass;
    HANDLE guard;
    HWND window;
    MSG message;
    DWORD start;
    DWORD id;

    guard = CreateThread(NULL, 0, q100v_guard, NULL, 0, &id);
    if (guard != NULL) {
        CloseHandle(guard);
    }
    q100v_map_open();
    if (q100v_slots == NULL) {
        ExitProcess(Q100V_KID_CODE);
    }
    probe_zero(&klass, sizeof(klass));
    klass.lpfnWndProc = q100v_kid_proc;
    klass.hInstance = GetModuleHandleA(NULL);
    klass.lpszClassName = Q100V_CLASS;
    RegisterClassA(&klass);
    window = CreateWindowExA(0, Q100V_CLASS, "kid", WS_OVERLAPPED, 0, 0, 64, 48, NULL, NULL,
                             GetModuleHandleA(NULL), NULL);
    q100v_slots[Q100V_SLOT_WINDOW] = (DWORD) window;
    if (window != NULL) {
        q100v_kid_next = SetClipboardViewer(window);
        q100v_slots[Q100V_SLOT_JOINED] = (DWORD) q100v_kid_next;
        start = GetTickCount();
        while (GetTickCount() - start < 200) {
            while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
                DispatchMessageA(&message);
            }
            Sleep(20);
        }
        if (mode == Q100V_KID_DESTROY) {
            q100v_slots[Q100V_SLOT_DESTROYED] = (DWORD) DestroyWindow(window);
        }
    }
    q100v_slots[Q100V_SLOT_HEAD] = (DWORD) q100v_head();
    q100v_slots[Q100V_SLOT_DRAWS] = q100v_kid_draws;
    q100v_slots[Q100V_SLOT_CHANGES] = q100v_kid_changes;
    q100v_slots[1] = Q100V_DONE;
    ExitProcess(Q100V_KID_CODE);
}

/* The child, this process's message loop running meanwhile: v1 may be sent to by it. */
static DWORD q100v_kid_run(DWORD mode, DWORD *stopped)
{
    PROCESS_INFORMATION process;
    char arguments[24];
    MSG message;
    DWORD code = 0;
    DWORD start;
    DWORD index;
    DWORD length = 0;

    *stopped = 0;
    for (index = 0; Q100V_KID_WORD[index] != '\0'; index++) {
        arguments[length++] = Q100V_KID_WORD[index];
    }
    arguments[length++] = ' ';
    probe_format_hex(arguments, length, mode);
    if (!probe_spawn_self(arguments, &process)) {
        return Q100V_STOPPED;
    }
    start = GetTickCount();
    for (;;) {
        if (MsgWaitForMultipleObjects(1, &process.hProcess, FALSE, 50, QS_ALLINPUT) ==
            WAIT_OBJECT_0) {
            break;
        }
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= Q100V_KID_WAIT_MS) {
            TerminateProcess(process.hProcess, Q100V_STOPPED);
            WaitForSingleObject(process.hProcess, 3000);
            *stopped = 1;
            break;
        }
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}

/*
 * The dead window out of the chain again: ChangeClipboardChain names it with
 * v1 as its next; failing that, v1 is made first, its next the window found
 * first at the start.
 */
static void q100v_repair(void)
{
    HWND head = q100v_head();
    HWND v1 = q100v_window(Q100V_V1);
    DWORD answer;

    if (head == (HWND) Q100V_ABSENT || head == v1 || head == q100v_before) {
        return;
    }
    q100v_arm();
    answer = (DWORD) ChangeClipboardChain(head, v1);
    q100v_after("repair", answer, GetLastError(), 0);
    head = q100v_head();
    if (head != v1 && head != q100v_before) {
        q100v_arm();
        answer = (DWORD) SetClipboardViewer(v1);
        q100v_windows[Q100V_V1].next = q100v_before;
        q100v_after("repair2", answer, GetLastError(), 1);
    }
}

static void q100v_kid_phase(const char *name, DWORD mode)
{
    HWND head;
    DWORD code;
    DWORD stopped;
    DWORD index;

    q100v_phase(name);
    if (q100v_slots == NULL) {
        probe_start("kid");
        probe_set("map", NULL);
        probe_end();
        return;
    }
    q100v_join(Q100V_V1, "join");
    q100v_pump("join");
    for (index = 0; index < 16; index++) {
        q100v_slots[index] = 0;
    }
    code = q100v_kid_run(mode, &stopped);
    probe_name_window((HWND) q100v_slots[Q100V_SLOT_WINDOW], "kid");
    probe_start("kid");
    probe_hex("code", code);
    probe_u32("stopped", stopped);
    probe_u32("done", (DWORD) (q100v_slots[1] == Q100V_DONE));
    probe_set("w", (const void *) q100v_slots[Q100V_SLOT_WINDOW]);
    probe_window("r", (HWND) q100v_slots[Q100V_SLOT_JOINED]);
    probe_u32("draw", q100v_slots[Q100V_SLOT_DRAWS]);
    probe_u32("chg", q100v_slots[Q100V_SLOT_CHANGES]);
    probe_end();
    probe_start("kid2");
    probe_u32("dw", q100v_slots[Q100V_SLOT_DESTROYED]);
    q100v_head_key("khead", (HWND) q100v_slots[Q100V_SLOT_HEAD]);
    head = q100v_head();
    q100v_head_key("head", head);
    probe_u32("alive", (DWORD) (head != (HWND) Q100V_ABSENT && head != NULL && IsWindow(head)));
    probe_end();
    if (q100v_open()) {
        q100v_empty();
        q100v_set(CF_TEXT, "After kid");
        q100v_close();
    }
    q100v_pump("change");
    q100v_repair();
    head = q100v_head();
    if (head == q100v_window(Q100V_V1)) {
        q100v_leave(Q100V_V1, q100v_windows[Q100V_V1].next, "leave");
    }
    q100v_pump("leave");
}

/* ---- the end ---------------------------------------------------------------------------- */

/*
 * None of the probe's windows first in the chain any more, and the chain as
 * found: one of them still first leaves with the window found first at the
 * start as its next, which takes any of the others behind it out too.
 */
static void q100v_chain_end(void)
{
    HWND head;
    DWORD round;
    DWORD index;

    q100v_phase("end");
    for (round = 0; round < Q100V_WINDOWS; round++) {
        DWORD ours = Q100V_WINDOWS;

        head = q100v_head();
        for (index = 0; index < Q100V_WINDOWS; index++) {
            if (q100v_windows[index].window == head) {
                ours = index;
            }
        }
        if (ours == Q100V_WINDOWS) {
            break;
        }
        q100v_leave(ours, q100v_before, "endleave");
    }
    head = q100v_head();
    probe_start("chain");
    probe_str("at", "end");
    q100v_head_key("head", head);
    if (head == (HWND) Q100V_ABSENT) {
        probe_str("restored", "-");
    } else {
        probe_u32("restored", (DWORD) (head == q100v_before));
    }
    probe_end();
}

void w95t_entry(void)
{
    DWORD index;

    probe_no_fault_box();
    probe_begin(Q100V_ID);
    q100v_viewer =
        (Q100VViewer) GetProcAddress(GetModuleHandleA("USER32.DLL"), "GetClipboardViewer");
    if (probe_has_argument(Q100V_KID_WORD)) {
        q100v_kid(probe_argument_hex(Q100V_KID_WORD));
    }
    probe_in_init(Q100V_ID);
    probe_env("start");
    q100v_map_open();
    probe_check(q100v_windows_make(), "windows");
    q100v_phase("start");
    q100v_before = q100v_head();
    probe_start("chain");
    probe_str("at", "start");
    q100v_head_key("head", q100v_before);
    probe_end();
    if (q100v_windows[Q100V_OWN].window != NULL && q100v_windows[Q100V_V3].window != NULL) {
        q100v_keep();
        q100v_chain();
        q100v_kid_phase("kid1", Q100V_KID_DESTROY);
        q100v_kid_phase("kid2", Q100V_KID_EXIT);
        q100v_chain_end();
        q100v_phase("restore");
        q100v_restore();
    }
    for (index = 0; index < Q100V_WINDOWS; index++) {
        if (q100v_windows[index].window != NULL) {
            DestroyWindow(q100v_windows[index].window);
        }
    }
    probe_env("end");
    probe_finish();
}
