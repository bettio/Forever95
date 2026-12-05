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
 * WH_CBT as Windows 95 runs it, for the rules MFC's hook made us write
 * (ADR-248). Two entries share the program:
 *
 *   Q100CBT (/cbt): a hook on this thread alone, its every call written in
 *     the phase among the window's own messages, as an 'H' line whose message
 *     is 0xCB00 and the code (CB03 for HCBT_CREATEWND):
 *     - create: a top-level window, a child, a dialog and its button, and a
 *       window made by its class's atom: where the hook comes, the
 *       CBT_CREATEWNDA's hwndInsertAfter and the CREATESTRUCTA it hands on
 *       (whose pointers they are, the class as a string or an atom);
 *     - nocreate: the hook answering 1 for a top-level window and a child;
 *     - edit: the hook writing a new place and size into the CREATESTRUCTA
 *       and HWND_BOTTOM into hwndInsertAfter, then HWND_BOTTOM alone, then
 *       nothing: where each child lands and in which order its siblings are;
 *     - activate and focus: SetActiveWindow, SetForegroundWindow, a click and
 *       SetFocus, each heard and then refused;
 *     - minmax: ShowWindow with every command from the normal, minimized and
 *       maximized states (which ask HCBT_MINMAX, with what), and the system
 *       menu's commands (HCBT_SYSCOMMAND), heard and refused;
 *     - move: moving and sizing by keys from SC_MOVE and SC_SIZE: whether
 *       HCBT_MOVESIZE comes before the loop with the window's rectangle or
 *       after it with the new one, and a refusal;
 *     - destroy: a window with a child and an owned popup (which of the three
 *       ask), a refusal, a child refused while its parent goes;
 *     - input: a click and a key with no WH_MOUSE or WH_KEYBOARD hook (does
 *       HCBT_CLICKSKIPPED or HCBT_KEYSKIPPED come all the same?);
 *     - kid: a child (/q100ckey) whose WH_KEYBOARD and WH_MOUSE hooks throw
 *       a key and a click away, with its WH_CBT hook listening, its calls
 *       recorded in the block Q100CSH and printed here (ks lines).
 *   Q100CBTG (/global), late in the list: the hook for every thread.
 *     - gnull: with no module, its procedure a stub of 20 bytes in a
 *       mapping, which Windows 95 places where every process sees it, so a
 *       call in another process lands on code; it only counts the calls;
 *     - gdll: from a child (/q100chook), Q100HOOK.DLL's procedure with the
 *       DLL as its module, while this program makes and drops a window and
 *       a second child (/q100ctarg) does too, then again after the hook is
 *       gone (/q100cafter): which processes the DLL went into, and which
 *       calls each process made (gatt, grec lines).
 *
 * Children never write a line; they leave what they saw in Q100CSH, and the
 * DLL in Q100HKSH. No child ends while it owns the active window, so Program
 * Manager keeps its icon (Q83ACT). Keys and clicks go out only while one of
 * the sending process's windows is in front.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q100C_ID "Q100CBT"
#define Q100C_GLOBAL_ID "Q100CBTG"

/* Children's words; none holds a mode word, and none holds another. */
#define Q100C_KID_KEYS "/q100ckey"
#define Q100C_KID_HOOK "/q100chook"
#define Q100C_KID_TARGET "/q100ctarg"
#define Q100C_KID_AFTER "/q100cafter"
#define Q100C_DEPTH "Q100CDEPTH"

#define Q100C_SHARE_NAME "Q100CSH"
#define Q100C_HOOK_SHARE_NAME "Q100HKSH"
#define Q100C_STUB_NAME "Q100CSTB"
#define Q100C_READY_NAME "Q100CRDY"
#define Q100C_UNHOOK_NAME "Q100CUNH"
#define Q100C_DONE_NAME "Q100CDON"
#define Q100C_SHARE_SIZE 4096
#define Q100C_DLL "Q100HOOK.DLL"
#define Q100C_DLL_PROC "Q100HookCbt"

#define Q100C_CLASS "W95T_Q100C"
#define Q100C_KID_CLASS "W95T_Q100K"
#define Q100C_SENTINEL 0xC100UL
#define Q100C_CODE 0xC1000000UL
#define Q100C_TRACE_BASE 0xCB00
#define Q100C_KID_RECORDS 64
#define Q100C_HOOK_RECORDS 192
#define Q100C_HOOK_ATTACHES 16
#define Q100C_RECORD_LINES 48
#define Q100C_PENDING 4
#define Q100C_KIDS 4

/* The 1994 headers predate these. */
#ifndef WM_CAPTURECHANGED
#define WM_CAPTURECHANGED 0x0215
#endif
#ifndef ERROR_HOOK_NEEDS_HMOD
#define ERROR_HOOK_NEEDS_HMOD 1428
#endif

/* What a child saw, a line each: C its WH_CBT, K its WH_KEYBOARD, M its WH_MOUSE, W its window. */
typedef struct Q100CKidRecord
{
    DWORD kind;
    DWORD code;
    DWORD wparam;
    DWORD lparam;
} Q100CKidRecord;

typedef struct Q100CShare
{
    HWND main;
    DWORD kid_stage;
    DWORD kid_cbt;
    DWORD kid_keyboard;
    DWORD kid_mouse;
    DWORD kid_misses;
    DWORD kid_count;
    Q100CKidRecord kid[Q100C_KID_RECORDS];
    DWORD hk_stage;
    DWORD hk_loaded;
    DWORD hk_proc;
    DWORD hk_hook;
    DWORD hk_error;
    DWORD hk_unhook;
    DWORD hk_unerror;
    DWORD tg_stage[3];
    DWORD tg_pid[3];
    HWND tg_window[3];
    DWORD tg_dll[3];
    DWORD tg_dll_after[3];
} Q100CShare;

/* Q100HOOK.C's Q100HookShare, field for field. */
typedef struct Q100CHookRecord
{
    DWORD pid;
    DWORD code;
    DWORD wparam;
} Q100CHookRecord;

typedef struct Q100CHookShare
{
    LONG lock;
    HHOOK hook;
    DWORD count;
    DWORD dropped;
    DWORD attach_count;
    DWORD attaches[Q100C_HOOK_ATTACHES];
    Q100CHookRecord records[Q100C_HOOK_RECORDS];
} Q100CHookShare;

typedef struct Q100CChild
{
    HWND window;
    const char *name;
} Q100CChild;

static HINSTANCE q100c_instance;
static char q100c_self[MAX_PATH];
static char q100c_bin[MAX_PATH];
static Q100CShare *q100c_share;
static ATOM q100c_atom;
static DWORD q100c_template[64];
static WORD *q100c_at;

/* The hook's state. */
static HHOOK q100c_hook;
static int q100c_tracing;
static long q100c_refuse = -1;
static HWND q100c_refuse_window;
static const char *q100c_pending[Q100C_PENDING];
static DWORD q100c_pending_count;
static int q100c_edit;
static LPCSTR q100c_class_given;
static LPCSTR q100c_name_given;
static DWORD q100c_hook_calls;

static HWND q100c_a;
static HWND q100c_b;
static HWND q100c_c;

/* The typist's script, typed by a second thread into a modal loop. */
static BYTE q100c_script[8];
static DWORD q100c_script_length;
static volatile DWORD q100c_typed;
static volatile DWORD q100c_missed;

/* ---- helpers ------------------------------------------------------------------------- */

static void *q100c_map(const char *name, DWORD size)
{
    HANDLE mapping = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, size, name);

    if (mapping == NULL) {
        return NULL;
    }
    return MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
}

static void q100c_paths(void)
{
    DWORD length = GetModuleFileNameA(NULL, q100c_self, MAX_PATH);
    DWORD last = 0;
    DWORD index;

    if (length == 0 || length >= MAX_PATH) {
        q100c_self[0] = '\0';
        length = 0;
    }
    for (index = 0; index < length; index++) {
        if (q100c_self[index] == '\\') {
            last = index;
        }
    }
    for (index = 0; index < last; index++) {
        q100c_bin[index] = q100c_self[index];
    }
    q100c_bin[last] = '\0';
}

/* A message pump that waits no longer than @p ms, dispatching as the probe's own loop. */
static void q100c_pump(DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_ALLINPUT);
    }
}

/* Waits for @p object while pumping; answers 1 when it was signalled. */
static int q100c_wait(HANDLE object, DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;
    DWORD result;

    for (;;) {
        result = MsgWaitForMultipleObjects(1, &object, FALSE, 50, QS_ALLINPUT);
        if (result == WAIT_OBJECT_0) {
            return 1;
        }
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            return 0;
        }
    }
}

static void q100c_error(const char *key, DWORD error)
{
    if (error == Q100C_SENTINEL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

/* A child of this program, ended by itself; a child that outlives @p ms is ended here. */
static DWORD q100c_kid_end(PROCESS_INFORMATION *process, DWORD ms)
{
    DWORD code = 0xFFFFFFFFUL;

    if (process->hProcess == NULL) {
        return code;
    }
    if (!q100c_wait(process->hProcess, ms)) {
        TerminateProcess(process->hProcess, Q100C_CODE | 0xDE);
        WaitForSingleObject(process->hProcess, 2000);
    }
    GetExitCodeProcess(process->hProcess, &code);
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);
    process->hProcess = NULL;
    return code;
}

static void q100c_word(WORD value)
{
    *q100c_at++ = value;
}

static void q100c_dword(DWORD value)
{
    q100c_word(LOWORD(value));
    q100c_word(HIWORD(value));
}

static void q100c_wide(const char *text)
{
    while (*text != '\0') {
        q100c_word((WORD) (BYTE) *text);
        text++;
    }
    q100c_word(0);
}

/* A hidden dialog of the system's font with one push button, id 1. */
static LPCDLGTEMPLATE q100c_dialog_template(void)
{
    probe_zero(q100c_template, sizeof(q100c_template));
    q100c_at = (WORD *) q100c_template;
    q100c_dword(WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME);
    q100c_dword(0);
    q100c_word(1);
    q100c_word(10);
    q100c_word(10);
    q100c_word(120);
    q100c_word(60);
    q100c_word(0);
    q100c_word(0);
    q100c_wide("d");
    if (((DWORD) q100c_at & 2) != 0) {
        q100c_word(0);
    }
    q100c_dword(WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON);
    q100c_dword(0);
    q100c_word(10);
    q100c_word(10);
    q100c_word(50);
    q100c_word(14);
    q100c_word(IDOK);
    q100c_word(0xFFFF);
    q100c_word(0x0080);
    q100c_wide("OK");
    q100c_word(0);
    return (LPCDLGTEMPLATE) q100c_template;
}

static BOOL CALLBACK q100c_dialog_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) dialog;
    (void) wparam;
    (void) lparam;
    return message == WM_INITDIALOG ? TRUE : FALSE;
}

/* ---- the hook ------------------------------------------------------------------------ */

static void q100c_take_pending(HWND window)
{
    DWORD index;

    if (q100c_pending_count == 0) {
        return;
    }
    probe_name_window(window, q100c_pending[0]);
    for (index = 1; index < q100c_pending_count; index++) {
        q100c_pending[index - 1] = q100c_pending[index];
    }
    q100c_pending_count--;
}

static void q100c_expect(const char *name)
{
    if (q100c_pending_count < Q100C_PENDING) {
        q100c_pending[q100c_pending_count++] = name;
    }
}

/* Whose a string the CREATESTRUCTA names is: the caller's own, a copy, or an atom. */
static const char *q100c_whose(LPCSTR value, LPCSTR given)
{
    if (value == NULL) {
        return "null";
    }
    if (HIWORD((DWORD) value) == 0) {
        return "atom";
    }
    return value == given ? "same" : "copy";
}

/* hwndInsertAfter: HWND_TOP and HWND_BOTTOM by name, a window by the name the probe gave it. */
static void q100c_after(const char *key, HWND after)
{
    if (after == HWND_TOP) {
        probe_str(key, "top");
    } else if (after == HWND_BOTTOM) {
        probe_str(key, "bottom");
    } else {
        probe_window(key, after);
    }
}

static void q100c_create_lines(const CBT_CREATEWNDA *create, int refused)
{
    const CREATESTRUCTA *cs = create->lpcs;

    probe_start("cbtc");
    q100c_after("ia", create->hwndInsertAfter);
    probe_str("cp", q100c_whose(cs->lpszClass, q100c_class_given));
    if (HIWORD((DWORD) cs->lpszClass) != 0) {
        probe_str("cls", cs->lpszClass);
    } else {
        probe_hex("cls", (DWORD) cs->lpszClass);
    }
    probe_str("np", q100c_whose(cs->lpszName, q100c_name_given));
    probe_str("nm", HIWORD((DWORD) cs->lpszName) != 0 ? cs->lpszName : "-");
    probe_end();
    probe_start("cbtc2");
    probe_point("pos", cs->x, cs->y);
    probe_point("size", cs->cx, cs->cy);
    probe_end();
    probe_start("cbtc3");
    probe_hex("st", (DWORD) cs->style);
    probe_hex("ex", cs->dwExStyle);
    probe_window("par", cs->hwndParent);
    probe_hex("menu", (DWORD) cs->hMenu);
    probe_u32("inst", (DWORD) (cs->hInstance == q100c_instance));
    probe_set("cp", cs->lpCreateParams);
    probe_u32("ans", (DWORD) refused);
    probe_end();
}

static void q100c_trace_hook(int code, WPARAM wparam, LPARAM lparam, int refused)
{
    HWND about = NULL;

    switch (code) {
    case HCBT_MOVESIZE:
    case HCBT_MINMAX:
    case HCBT_CREATEWND:
    case HCBT_DESTROYWND:
    case HCBT_ACTIVATE:
    case HCBT_SETFOCUS:
        about = (HWND) wparam;
        break;
    default:
        break;
    }
    if (code == HCBT_CREATEWND || code == HCBT_ACTIVATE || code == HCBT_MOVESIZE ||
        code == HCBT_CLICKSKIPPED) {
        probe_trace('H', about, (UINT) (Q100C_TRACE_BASE + code), wparam, lparam != 0 ? 1 : 0);
    } else {
        probe_trace('H', about, (UINT) (Q100C_TRACE_BASE + code), wparam, lparam);
    }
    if (code == HCBT_CREATEWND && lparam != 0) {
        q100c_create_lines((const CBT_CREATEWNDA *) lparam, refused);
        return;
    }
    if (code == HCBT_ACTIVATE && lparam != 0) {
        const CBTACTIVATESTRUCT *activate = (const CBTACTIVATESTRUCT *) lparam;

        probe_start("cbta");
        probe_u32("m", (DWORD) activate->fMouse);
        probe_window("act", activate->hWndActive);
        probe_u32("ans", (DWORD) refused);
        probe_end();
        return;
    }
    if (code == HCBT_MOVESIZE && lparam != 0) {
        probe_start("cbtm");
        probe_rect("rc", (const RECT *) lparam);
        probe_u32("ans", (DWORD) refused);
        probe_end();
        return;
    }
    if (code == HCBT_CLICKSKIPPED && lparam != 0) {
        const MOUSEHOOKSTRUCT *mouse = (const MOUSEHOOKSTRUCT *) lparam;

        probe_start("cbtk");
        probe_point("pt", mouse->pt.x, mouse->pt.y);
        probe_window("w", mouse->hwnd);
        probe_s32("hit", (long) mouse->wHitTestCode);
        probe_end();
        return;
    }
    if (refused) {
        probe_start("cbtr");
        probe_u32("code", (DWORD) code);
        probe_end();
    }
}

/* The hook's writes, read back or not: a new place and size, HWND_BOTTOM, or HWND_BOTTOM alone. */
static void q100c_edit_create(CBT_CREATEWNDA *create)
{
    if (q100c_edit == 1) {
        create->lpcs->x = 21;
        create->lpcs->y = 22;
        create->lpcs->cx = 43;
        create->lpcs->cy = 44;
    }
    create->hwndInsertAfter = HWND_BOTTOM;
}

static LRESULT CALLBACK q100c_cbt(int code, WPARAM wparam, LPARAM lparam)
{
    int refused = q100c_refuse >= 0 && (long) code == q100c_refuse &&
                  (q100c_refuse_window == NULL || (HWND) wparam == q100c_refuse_window);

    q100c_hook_calls++;
    if (code == HCBT_CREATEWND) {
        q100c_take_pending((HWND) wparam);
    }
    if (q100c_tracing && probe_quiet == 0) {
        q100c_trace_hook(code, wparam, lparam, refused);
    }
    if (code == HCBT_CREATEWND && q100c_edit != 0 && lparam != 0) {
        q100c_edit_create((CBT_CREATEWNDA *) lparam);
        q100c_edit = 0;
    }
    if (refused) {
        return 1;
    }
    return CallNextHookEx(q100c_hook, code, wparam, lparam);
}

/* ---- the windows --------------------------------------------------------------------- */

static LRESULT CALLBACK q100c_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result;

    if (q100c_tracing && probe_quiet == 0 && message != WM_TIMER) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_CLOSE) {
        probe_ms_leave();
        return 0;
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    probe_ms_leave();
    return result;
}

static void q100c_register(void)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q100c_proc;
    wc.hInstance = q100c_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = Q100C_CLASS;
    q100c_atom = RegisterClassA(&wc);
}

static HWND q100c_make(const char *name, DWORD style, HWND parent, long x, long y, long cx, long cy,
                       DWORD id)
{
    q100c_expect(name);
    q100c_class_given = Q100C_CLASS;
    q100c_name_given = name;
    return CreateWindowExA(0, Q100C_CLASS, name, style, x, y, cx, cy, parent, (HMENU) id,
                           q100c_instance, NULL);
}

static void q100c_made(const char *tag, const char *name, HWND window, DWORD error)
{
    probe_start(tag);
    probe_str("w", name);
    probe_set("h", window);
    q100c_error("e", error);
    probe_end();
}

/* Window @p window's rectangle in its parent's client. */
static void q100c_place(HWND window, RECT *rect)
{
    POINT corner;

    GetWindowRect(window, rect);
    corner.x = rect->left;
    corner.y = rect->top;
    if (GetParent(window) != NULL && (GetWindowLongA(window, GWL_STYLE) & WS_CHILD) != 0) {
        ScreenToClient(GetParent(window), &corner);
    }
    rect->right += corner.x - rect->left;
    rect->bottom += corner.y - rect->top;
    rect->left = corner.x;
    rect->top = corner.y;
}

static const char *q100c_child_name(const Q100CChild *children, DWORD count, HWND window)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        if (children[index].window == window) {
            return children[index].name;
        }
    }
    return window == NULL ? "" : "?";
}

/* The siblings under @p parent, top first, by the names the phase gave them. */
static void q100c_chain(const char *tag, HWND parent, const Q100CChild *children, DWORD count)
{
    char text[40];
    DWORD used = 0;
    HWND window = GetWindow(parent, GW_CHILD);
    DWORD steps = 0;
    const char *name;

    text[0] = '\0';
    while (window != NULL && steps < 8) {
        name = q100c_child_name(children, count, window);
        if (used != 0 && used + 1 < sizeof(text)) {
            text[used++] = '>';
        }
        while (*name != '\0' && used + 1 < sizeof(text)) {
            text[used++] = *name++;
        }
        text[used] = '\0';
        window = GetWindow(window, GW_HWNDNEXT);
        steps++;
    }
    probe_start(tag);
    probe_str("chain", text);
    probe_end();
}

static void q100c_edit_line(const char *name, HWND window)
{
    RECT rect;

    probe_zero(&rect, sizeof(rect));
    if (window != NULL) {
        q100c_place(window, &rect);
    }
    probe_start("edit");
    probe_str("w", name);
    probe_set("h", window);
    probe_rect("rc", &rect);
    probe_end();
}

static void q100c_state(const char *tag, const char *what, DWORD answer, HWND window)
{
    DWORD iconic = (DWORD) (IsIconic(window) != 0);
    DWORD zoomed = (DWORD) (IsZoomed(window) != 0);
    DWORD visible = (DWORD) (IsWindowVisible(window) != 0);
    HWND active = GetActiveWindow();

    probe_start(tag);
    probe_str("c", what);
    probe_hex("r", answer);
    probe_u32("i", iconic);
    probe_u32("z", zoomed);
    probe_u32("v", visible);
    probe_window("act", active);
    probe_end();
}

/* ---- Q100CBT's phases ------------------------------------------------------------------ */

static void q100c_phase_create(void)
{
    HWND dialog;
    HWND atom_made;

    probe_phase("create");
    SetLastError(Q100C_SENTINEL);
    q100c_a = q100c_make("a", WS_OVERLAPPEDWINDOW, NULL, 40, 40, 240, 170, 0);
    q100c_made("made", "a", q100c_a, GetLastError());
    probe_name_window(q100c_a, "a");
    q100c_c = q100c_make("c", WS_CHILD | WS_VISIBLE, q100c_a, 10, 10, 60, 30, 7);
    probe_name_window(q100c_c, "c");
    q100c_made("made", "c", q100c_c, Q100C_SENTINEL);
    q100c_expect("d");
    q100c_expect("db");
    q100c_class_given = NULL;
    q100c_name_given = NULL;
    dialog = CreateDialogIndirectParamA(q100c_instance, q100c_dialog_template(), q100c_a,
                                        (DLGPROC) q100c_dialog_proc, 0);
    q100c_made("made", "d", dialog, Q100C_SENTINEL);
    q100c_pending_count = 0;
    q100c_expect("x");
    q100c_class_given = (LPCSTR) MAKEINTATOM(q100c_atom);
    q100c_name_given = "x";
    atom_made = CreateWindowExA(0, (LPCSTR) MAKEINTATOM(q100c_atom), "x", WS_POPUP, 0, 0, 50, 50,
                                q100c_a, NULL, q100c_instance, NULL);
    q100c_made("made", "x", atom_made, Q100C_SENTINEL);
    q100c_pending_count = 0;

    /* A dialog and its button, and an owned popup: which ask as they go. */
    probe_phase("drop");
    if (dialog != NULL) {
        DestroyWindow(dialog);
    }
    if (atom_made != NULL) {
        DestroyWindow(atom_made);
    }
    q100c_pump(100);
    probe_forget_windows(2);
}

static void q100c_phase_nocreate(void)
{
    HWND window;

    probe_phase("nocreate");
    q100c_refuse = HCBT_CREATEWND;
    q100c_refuse_window = NULL;
    SetLastError(Q100C_SENTINEL);
    window = q100c_make("r", WS_OVERLAPPEDWINDOW, NULL, 60, 60, 120, 90, 0);
    q100c_made("made", "r", window, GetLastError());
    SetLastError(Q100C_SENTINEL);
    window = q100c_make("rc", WS_CHILD | WS_VISIBLE, q100c_a, 80, 10, 40, 20, 9);
    q100c_made("made", "rc", window, GetLastError());
    q100c_refuse = -1;
    q100c_pending_count = 0;
    q100c_pump(100);
    probe_forget_windows(2);
}

static void q100c_phase_edit(void)
{
    Q100CChild children[4];
    HWND e;
    HWND f;
    HWND g;

    probe_phase("edit");
    q100c_edit = 1;
    e = q100c_make("e", WS_CHILD | WS_VISIBLE, q100c_a, 5, 5, 40, 20, 11);
    q100c_edit_line("e", e);
    q100c_edit = 2;
    f = q100c_make("f", WS_CHILD | WS_VISIBLE, q100c_a, 50, 5, 40, 20, 12);
    q100c_edit_line("f", f);
    q100c_edit = 0;
    g = q100c_make("g", WS_CHILD | WS_VISIBLE, q100c_a, 95, 5, 40, 20, 13);
    q100c_edit_line("g", g);
    children[0].window = q100c_c;
    children[0].name = "c";
    children[1].window = e;
    children[1].name = "e";
    children[2].window = f;
    children[2].name = "f";
    children[3].window = g;
    children[3].name = "g";
    q100c_chain("sibs", q100c_a, children, 4);
    q100c_tracing = 0;
    if (e != NULL) {
        DestroyWindow(e);
    }
    if (f != NULL) {
        DestroyWindow(f);
    }
    if (g != NULL) {
        DestroyWindow(g);
    }
    q100c_tracing = 1;
    q100c_pump(50);
    probe_forget_windows(2);
}

static void q100c_center(HWND window, long *x, long *y)
{
    RECT rect;

    GetWindowRect(window, &rect);
    *x = (rect.left + rect.right) / 2;
    *y = (rect.top + rect.bottom) / 2 + 10;
}

static void q100c_phase_activate(void)
{
    HWND answer;
    HWND active;
    HWND front;
    long x;
    long y;

    probe_phase("show");
    ShowWindow(q100c_a, SW_SHOW);
    q100c_pump(100);
    q100c_b = q100c_make("b", WS_OVERLAPPEDWINDOW | WS_VISIBLE, NULL, 320, 60, 220, 160, 0);
    probe_name_window(q100c_b, "b");
    q100c_pump(150);

    probe_phase("activate");
    answer = SetActiveWindow(q100c_a);
    q100c_pump(100);
    active = GetActiveWindow();
    probe_start("act");
    probe_str("c", "set_a");
    probe_window("r", answer);
    probe_window("now", active);
    probe_end();
    SetForegroundWindow(q100c_b);
    q100c_pump(100);
    active = GetActiveWindow();
    probe_start("act");
    probe_str("c", "fg_b");
    probe_window("now", active);
    probe_end();
    q100c_center(q100c_a, &x, &y);
    probe_trace_mouse(1);
    probe_in_click(x, y);
    q100c_pump(250);
    probe_trace_mouse(0);
    active = GetActiveWindow();
    probe_start("act");
    probe_str("c", "click_a");
    probe_window("now", active);
    probe_end();

    probe_phase("noact");
    q100c_refuse = HCBT_ACTIVATE;
    q100c_refuse_window = q100c_b;
    answer = SetActiveWindow(q100c_b);
    q100c_pump(100);
    active = GetActiveWindow();
    front = GetForegroundWindow();
    probe_start("act");
    probe_str("c", "set_b");
    probe_window("r", answer);
    probe_window("now", active);
    probe_window("fg", front);
    probe_end();
    q100c_center(q100c_b, &x, &y);
    probe_trace_mouse(1);
    probe_in_click(x, y);
    q100c_pump(250);
    probe_trace_mouse(0);
    active = GetActiveWindow();
    front = GetForegroundWindow();
    probe_start("act");
    probe_str("c", "click_b");
    probe_window("now", active);
    probe_window("fg", front);
    probe_end();
    q100c_refuse = -1;
    q100c_refuse_window = NULL;
    SetActiveWindow(q100c_a);
    q100c_pump(100);
}

static void q100c_phase_focus(void)
{
    HWND answer;
    HWND focus;

    probe_phase("focus");
    answer = SetFocus(q100c_c);
    focus = GetFocus();
    probe_start("foc");
    probe_str("c", "set_c");
    probe_window("r", answer);
    probe_window("now", focus);
    probe_end();
    q100c_refuse = HCBT_SETFOCUS;
    q100c_refuse_window = NULL;
    SetLastError(Q100C_SENTINEL);
    answer = SetFocus(q100c_a);
    focus = GetFocus();
    probe_start("foc");
    probe_str("c", "refuse_a");
    probe_window("r", answer);
    probe_window("now", focus);
    q100c_error("e", GetLastError());
    probe_end();
    q100c_refuse = -1;
    SetFocus(q100c_a);
    q100c_pump(50);
}

typedef struct Q100CShow
{
    int command;
    const char *name;
} Q100CShow;

/* From the normal state, then minimized, then maximized, ending normal. */
static const Q100CShow q100c_shows[] = {
    {SW_SHOWNORMAL, "nrm_nrm"},
    {SW_SHOW, "nrm_show"},
    {SW_SHOWNOACTIVATE, "nrm_noact"},
    {SW_SHOWNA, "nrm_na"},
    {SW_RESTORE, "nrm_restore"},
    {SW_HIDE, "nrm_hide"},
    {SW_SHOW, "hid_show"},
    {SW_MINIMIZE, "nrm_min"},
    {SW_SHOWNORMAL, "min_nrm"},
    {SW_SHOWMINIMIZED, "nrm_showmin"},
    {SW_SHOWNOACTIVATE, "min_noact"},
    {SW_SHOWMINNOACTIVE, "nrm_minna"},
    {SW_SHOW, "min_show"},
    {SW_RESTORE, "min_restore"},
    {SW_SHOWMAXIMIZED, "nrm_max"},
    {SW_SHOWNORMAL, "max_nrm"},
    {SW_SHOWMAXIMIZED, "nrm_max2"},
    {SW_RESTORE, "max_restore"},
    {SW_SHOWMAXIMIZED, "nrm_max3"},
    {SW_MINIMIZE, "max_min"},
    {SW_RESTORE, "min_back"},
    {SW_SHOWNORMAL, "end_nrm"},
};

typedef struct Q100CCommand
{
    WPARAM command;
    const char *name;
} Q100CCommand;

static const Q100CCommand q100c_commands[] = {
    {SC_MINIMIZE, "sc_min"}, {SC_RESTORE, "sc_restore"}, {SC_MAXIMIZE, "sc_max"},
    {SC_RESTORE, "sc_back"}, {SC_CLOSE, "sc_close"},
};

static void q100c_phase_minmax(void)
{
    DWORD index;
    DWORD answer;

    for (index = 0; index < sizeof(q100c_shows) / sizeof(q100c_shows[0]); index++) {
        probe_phase(q100c_shows[index].name);
        answer = (DWORD) ShowWindow(q100c_a, q100c_shows[index].command);
        q100c_pump(60);
        q100c_state("show", q100c_shows[index].name, answer, q100c_a);
    }
    for (index = 0; index < sizeof(q100c_commands) / sizeof(q100c_commands[0]); index++) {
        probe_phase(q100c_commands[index].name);
        answer = (DWORD) SendMessageA(q100c_a, WM_SYSCOMMAND, q100c_commands[index].command, 0);
        q100c_pump(60);
        q100c_state("sc", q100c_commands[index].name, answer, q100c_a);
    }

    probe_phase("nominmax");
    q100c_refuse = HCBT_MINMAX;
    q100c_refuse_window = NULL;
    answer = (DWORD) ShowWindow(q100c_a, SW_MINIMIZE);
    q100c_pump(60);
    q100c_state("show", "no_min", answer, q100c_a);
    answer = (DWORD) ShowWindow(q100c_a, SW_SHOWMAXIMIZED);
    q100c_pump(60);
    q100c_state("show", "no_max", answer, q100c_a);
    q100c_refuse = HCBT_SYSCOMMAND;
    answer = (DWORD) SendMessageA(q100c_a, WM_SYSCOMMAND, SC_MAXIMIZE, 0);
    q100c_pump(60);
    q100c_state("sc", "no_sc_max", answer, q100c_a);
    q100c_refuse = -1;
    ShowWindow(q100c_a, SW_SHOWNORMAL);
    SetActiveWindow(q100c_a);
    q100c_pump(100);
}

/* Types the script into the loop the main thread is in, a key every 300 ms, ours in front. */
static DWORD WINAPI q100c_typist(LPVOID unused)
{
    DWORD index;
    BYTE scan;

    (void) unused;
    for (index = 0; index < q100c_script_length; index++) {
        Sleep(300);
        if (!probe_in_front()) {
            q100c_missed++;
            continue;
        }
        scan = (BYTE) MapVirtualKeyA(q100c_script[index], 0);
        keybd_event(q100c_script[index], scan, 0, 0);
        keybd_event(q100c_script[index], scan, KEYEVENTF_KEYUP, 0);
        q100c_typed++;
    }
    return 0;
}

static void q100c_loop(const char *tag, WPARAM command, const BYTE *keys, DWORD count)
{
    RECT before;
    RECT after;
    HANDLE typist;
    DWORD id;
    DWORD index;

    for (index = 0; index < count && index < sizeof(q100c_script); index++) {
        q100c_script[index] = keys[index];
    }
    q100c_script_length = index;
    q100c_typed = 0;
    q100c_missed = 0;
    GetWindowRect(q100c_a, &before);
    typist = CreateThread(NULL, 0, q100c_typist, NULL, 0, &id);
    probe_in_watch(5000);
    SendMessageA(q100c_a, WM_SYSCOMMAND, command, 0);
    probe_in_watch_off();
    if (typist != NULL) {
        q100c_wait(typist, 4000);
        CloseHandle(typist);
    }
    q100c_pump(150);
    GetWindowRect(q100c_a, &after);
    probe_start("loop");
    probe_str("c", tag);
    probe_rect("before", &before);
    probe_rect("after", &after);
    probe_u32("typed", q100c_typed);
    probe_u32("miss", q100c_missed);
    probe_u32("wd", probe_in_watch_fired());
    probe_end();
    SetWindowPos(q100c_a, NULL, before.left, before.top, before.right - before.left,
                 before.bottom - before.top, SWP_NOZORDER | SWP_NOACTIVATE);
    q100c_pump(100);
}

static void q100c_phase_move(void)
{
    static const BYTE move_keys[] = {VK_RIGHT, VK_RIGHT, VK_DOWN, VK_RETURN};
    static const BYTE size_keys[] = {VK_RIGHT, VK_RIGHT, VK_RETURN};
    static const BYTE refused_keys[] = {VK_RIGHT, VK_RETURN};

    SetForegroundWindow(q100c_a);
    q100c_pump(100);
    probe_phase("move");
    q100c_loop("move", SC_MOVE, move_keys, sizeof(move_keys));
    probe_phase("size");
    q100c_loop("size", SC_SIZE, size_keys, sizeof(size_keys));
    probe_phase("nomove");
    q100c_refuse = HCBT_MOVESIZE;
    q100c_refuse_window = NULL;
    q100c_loop("nomove", SC_MOVE, refused_keys, sizeof(refused_keys));
    q100c_refuse = -1;
    probe_in_park();
}

static void q100c_gone_line(const char *tag, const char *what, DWORD answer, HWND first,
                            HWND second, HWND third)
{
    DWORD one = (DWORD) (first != NULL && IsWindow(first));
    DWORD two = (DWORD) (second != NULL && IsWindow(second));
    DWORD three = (DWORD) (third != NULL && IsWindow(third));

    probe_start(tag);
    probe_str("c", what);
    probe_u32("r", answer);
    probe_u32("w1", one);
    probe_u32("w2", two);
    probe_u32("w3", three);
    probe_end();
}

static void q100c_phase_destroy(void)
{
    HWND t;
    HWND tc;
    HWND to;
    HWND u;
    HWND v;
    HWND vc;
    DWORD answer;

    probe_forget_windows(3);
    q100c_tracing = 0;
    t = q100c_make("t", WS_OVERLAPPEDWINDOW, NULL, 80, 80, 160, 120, 0);
    tc = q100c_make("tc", WS_CHILD | WS_VISIBLE, t, 5, 5, 40, 20, 21);
    to = q100c_make("to", WS_POPUP | WS_CAPTION, t, 100, 100, 120, 80, 0);
    q100c_tracing = 1;
    probe_name_window(t, "t");
    probe_name_window(tc, "tc");
    probe_name_window(to, "to");
    probe_phase("destroy");
    answer = (DWORD) DestroyWindow(t);
    q100c_pump(50);
    q100c_gone_line("gone", "family", answer, t, tc, to);

    probe_forget_windows(3);
    q100c_tracing = 0;
    u = q100c_make("u", WS_OVERLAPPEDWINDOW, NULL, 90, 90, 160, 120, 0);
    v = q100c_make("v", WS_OVERLAPPEDWINDOW, NULL, 100, 100, 160, 120, 0);
    vc = q100c_make("vc", WS_CHILD | WS_VISIBLE, v, 5, 5, 40, 20, 22);
    q100c_tracing = 1;
    probe_name_window(u, "u");
    probe_name_window(v, "v");
    probe_name_window(vc, "vc");
    probe_phase("nodestroy");
    q100c_refuse = HCBT_DESTROYWND;
    q100c_refuse_window = u;
    SetLastError(Q100C_SENTINEL);
    answer = (DWORD) DestroyWindow(u);
    probe_start("gone2");
    probe_str("c", "refused");
    probe_u32("r", answer);
    q100c_error("e", GetLastError());
    probe_u32("alive", (DWORD) IsWindow(u));
    probe_end();
    q100c_refuse_window = vc;
    answer = (DWORD) DestroyWindow(v);
    q100c_pump(50);
    q100c_gone_line("gone", "kid_refused", answer, v, vc, NULL);
    q100c_refuse = -1;
    q100c_refuse_window = NULL;
    q100c_tracing = 0;
    if (IsWindow(u)) {
        DestroyWindow(u);
    }
    if (IsWindow(vc)) {
        DestroyWindow(vc);
    }
    if (IsWindow(v)) {
        DestroyWindow(v);
    }
    q100c_tracing = 1;
    q100c_pump(50);
    probe_forget_windows(3);
}

static void q100c_phase_input(void)
{
    long x;
    long y;
    RECT rect;

    SetForegroundWindow(q100c_a);
    SetFocus(q100c_a);
    q100c_pump(100);
    GetWindowRect(q100c_a, &rect);
    x = rect.left + 150;
    y = rect.top + 100;
    probe_phase("input");
    probe_trace_mouse(1);
    probe_in_click(x, y);
    q100c_pump(200);
    probe_trace_mouse(0);
    probe_in_key('A');
    q100c_pump(200);
    probe_in_park();
    q100c_pump(100);
}

static const char *q100c_kind_name(DWORD kind)
{
    switch (kind) {
    case 'C':
        return "C";
    case 'K':
        return "K";
    case 'M':
        return "M";
    default:
        return "W";
    }
}

static void q100c_phase_kid(void)
{
    PROCESS_INFORMATION process;
    DWORD code;
    DWORD index;
    const Q100CKidRecord *record;

    probe_phase("kid");
    probe_zero(q100c_share, sizeof(*q100c_share));
    q100c_share->main = q100c_a;
    if (!probe_spawn_self(Q100C_KID_KEYS, &process)) {
        probe_start("kid");
        probe_str("spawn", "failed");
        probe_end();
        return;
    }
    code = q100c_kid_end(&process, 9000);
    probe_start("kid");
    probe_hex("code", code);
    probe_u32("stage", q100c_share->kid_stage);
    probe_u32("cbt", q100c_share->kid_cbt);
    probe_u32("kb", q100c_share->kid_keyboard);
    probe_u32("ms", q100c_share->kid_mouse);
    probe_u32("miss", q100c_share->kid_misses);
    probe_u32("n", q100c_share->kid_count);
    probe_end();
    for (index = 0; index < q100c_share->kid_count && index < Q100C_KID_RECORDS; index++) {
        record = &q100c_share->kid[index];
        probe_start("ks");
        probe_u32("i", index);
        probe_str("k", q100c_kind_name(record->kind));
        probe_hex("c", record->code);
        probe_hex("w", record->wparam);
        probe_hex("l", record->lparam);
        probe_end();
    }
    SetForegroundWindow(q100c_a);
    q100c_pump(150);
}

static void q100c_run_cbt(void)
{
    DWORD error;
    BOOL undone;

    SetLastError(Q100C_SENTINEL);
    q100c_hook = SetWindowsHookExA(WH_CBT, (HOOKPROC) q100c_cbt, NULL, GetCurrentThreadId());
    error = GetLastError();
    probe_start("hook");
    probe_set("h", q100c_hook);
    q100c_error("e", error);
    probe_end();
    if (q100c_hook == NULL) {
        return;
    }
    q100c_tracing = 1;
    q100c_phase_create();
    q100c_phase_nocreate();
    q100c_phase_edit();
    q100c_phase_activate();
    q100c_phase_focus();
    q100c_phase_minmax();
    q100c_phase_move();
    q100c_phase_destroy();
    q100c_phase_input();
    q100c_phase_kid();
    probe_phase("unhook");
    q100c_tracing = 0;
    SetLastError(Q100C_SENTINEL);
    undone = UnhookWindowsHookEx(q100c_hook);
    error = GetLastError();
    probe_start("unhook");
    probe_u32("r", (DWORD) undone);
    q100c_error("e", error);
    probe_u32("calls", q100c_hook_calls);
    probe_end();
    DestroyWindow(q100c_b);
    DestroyWindow(q100c_a);
    q100c_pump(100);
}

/* ---- the child whose hooks throw a key and a click away ------------------------------------ */

static HHOOK q100c_kid_hooks[3];

static void q100c_kid_note(DWORD kind, DWORD code, DWORD wparam, DWORD lparam)
{
    Q100CKidRecord *record;

    if (q100c_share->kid_count < Q100C_KID_RECORDS) {
        record = &q100c_share->kid[q100c_share->kid_count];
        record->kind = kind;
        record->code = code;
        record->wparam = wparam;
        record->lparam = lparam;
    }
    q100c_share->kid_count++;
}

static LRESULT CALLBACK q100c_kid_cbt(int code, WPARAM wparam, LPARAM lparam)
{
    DWORD detail = 0;

    if (code == HCBT_CLICKSKIPPED && lparam != 0) {
        detail = (DWORD) ((const MOUSEHOOKSTRUCT *) lparam)->wHitTestCode;
    } else if (code == HCBT_KEYSKIPPED) {
        detail = (DWORD) lparam;
    }
    q100c_kid_note('C', (DWORD) code, (DWORD) wparam, detail);
    return CallNextHookEx(q100c_kid_hooks[0], code, wparam, lparam);
}

/* Z goes nowhere; every other key goes on. */
static LRESULT CALLBACK q100c_kid_keyboard(int code, WPARAM wparam, LPARAM lparam)
{
    q100c_kid_note('K', (DWORD) code, (DWORD) wparam, (DWORD) lparam);
    if (code == HC_ACTION && wparam == 'Z') {
        return 1;
    }
    return CallNextHookEx(q100c_kid_hooks[1], code, wparam, lparam);
}

/* The left button's press and release go nowhere. */
static LRESULT CALLBACK q100c_kid_mouse(int code, WPARAM wparam, LPARAM lparam)
{
    DWORD hit = 0;

    if (lparam != 0) {
        hit = (DWORD) ((const MOUSEHOOKSTRUCT *) lparam)->wHitTestCode;
    }
    if (wparam != WM_MOUSEMOVE && wparam != WM_NCMOUSEMOVE) {
        q100c_kid_note('M', (DWORD) code, (DWORD) wparam, hit);
    }
    if (code == HC_ACTION && (wparam == WM_LBUTTONDOWN || wparam == WM_LBUTTONUP)) {
        return 1;
    }
    return CallNextHookEx(q100c_kid_hooks[2], code, wparam, lparam);
}

static LRESULT CALLBACK q100c_kid_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if ((message >= WM_KEYFIRST && message <= WM_KEYLAST) || message == WM_LBUTTONDOWN ||
        message == WM_LBUTTONUP) {
        q100c_kid_note('W', message, (DWORD) wparam, 0);
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static int q100c_kid_front(HWND window)
{
    return GetForegroundWindow() == window;
}

static void q100c_kid_key(HWND window, BYTE vk)
{
    BYTE scan = (BYTE) MapVirtualKeyA(vk, 0);

    if (!q100c_kid_front(window)) {
        q100c_share->kid_misses++;
        return;
    }
    keybd_event(vk, scan, 0, 0);
    keybd_event(vk, scan, KEYEVENTF_KEYUP, 0);
}

static void q100c_kid_click(HWND window)
{
    RECT rect;
    POINT point;
    DWORD x;
    DWORD y;

    GetWindowRect(window, &rect);
    point.x = (rect.left + rect.right) / 2;
    point.y = (rect.top + rect.bottom) / 2 + 10;
    if (WindowFromPoint(point) != window) {
        q100c_share->kid_misses++;
        return;
    }
    x = ((DWORD) point.x * 65536 + 32768) / 640;
    y = ((DWORD) point.y * 65536 + 32768) / 480;
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, x, y, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static void q100c_key_kid(void)
{
    WNDCLASSA wc;
    HWND window;
    DWORD thread = GetCurrentThreadId();

    q100c_share = (Q100CShare *) q100c_map(Q100C_SHARE_NAME, Q100C_SHARE_SIZE);
    if (q100c_share == NULL) {
        ExitProcess(Q100C_CODE | 0x10);
    }
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q100c_kid_proc;
    wc.hInstance = q100c_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = Q100C_KID_CLASS;
    RegisterClassA(&wc);
    window = CreateWindowExA(0, Q100C_KID_CLASS, "Q100 k", WS_OVERLAPPED | WS_CAPTION, 330, 250,
                             220, 140, NULL, NULL, q100c_instance, NULL);
    ShowWindow(window, SW_SHOW);
    SetForegroundWindow(window);
    q100c_pump(200);
    q100c_share->kid_stage = 1;
    q100c_kid_hooks[0] = SetWindowsHookExA(WH_CBT, (HOOKPROC) q100c_kid_cbt, NULL, thread);
    q100c_share->kid_cbt = (DWORD) (q100c_kid_hooks[0] != NULL);
    q100c_share->kid_stage = 2;
    q100c_kid_hooks[1] =
        SetWindowsHookExA(WH_KEYBOARD, (HOOKPROC) q100c_kid_keyboard, NULL, thread);
    q100c_share->kid_keyboard = (DWORD) (q100c_kid_hooks[1] != NULL);
    q100c_share->kid_stage = 3;
    q100c_kid_hooks[2] = SetWindowsHookExA(WH_MOUSE, (HOOKPROC) q100c_kid_mouse, NULL, thread);
    q100c_share->kid_mouse = (DWORD) (q100c_kid_hooks[2] != NULL);
    q100c_share->kid_stage = 4;
    q100c_kid_note('W', 0xFFFF, 'Z', 0);
    q100c_kid_key(window, 'Z');
    q100c_pump(300);
    q100c_kid_note('W', 0xFFFF, 'Y', 0);
    q100c_kid_key(window, 'Y');
    q100c_pump(300);
    q100c_kid_note('W', 0xFFFF, 0x201, 0);
    q100c_kid_click(window);
    q100c_pump(300);
    if (q100c_kid_hooks[2] != NULL) {
        UnhookWindowsHookEx(q100c_kid_hooks[2]);
    }
    if (q100c_kid_hooks[1] != NULL) {
        UnhookWindowsHookEx(q100c_kid_hooks[1]);
    }
    if (q100c_kid_hooks[0] != NULL) {
        UnhookWindowsHookEx(q100c_kid_hooks[0]);
    }
    q100c_share->kid_stage = 5;
    if (q100c_share->main != NULL && IsWindow(q100c_share->main)) {
        SetForegroundWindow(q100c_share->main);
    }
    q100c_pump(100);
    DestroyWindow(window);
    q100c_pump(50);
    ExitProcess(Q100C_CODE | 0x01);
}

/* ---- Q100CBTG: the hook for every thread ------------------------------------------------ */

static Q100CHookShare *q100c_hook_share;
static HWND q100c_gw;
static DWORD q100c_hook_pid;
static DWORD q100c_pm_pid;

static const char *q100c_who(DWORD pid)
{
    if (pid == GetCurrentProcessId()) {
        return "self";
    }
    if (pid == q100c_hook_pid) {
        return "hk";
    }
    if (pid == q100c_share->tg_pid[1]) {
        return "tg";
    }
    if (pid == q100c_share->tg_pid[2]) {
        return "tg2";
    }
    if (pid == q100c_pm_pid) {
        return "pm";
    }
    return "other";
}

static const char *q100c_global_window(HWND window)
{
    if (window == NULL) {
        return "null";
    }
    if (window == q100c_gw) {
        return "gw";
    }
    if (window == q100c_a) {
        return "gm";
    }
    if (window == q100c_share->tg_window[1]) {
        return "tw";
    }
    if (window == q100c_share->tg_window[2]) {
        return "tw2";
    }
    return "other";
}

static void q100c_drop_window(const char *name)
{
    q100c_gw = CreateWindowExA(0, Q100C_CLASS, name, WS_OVERLAPPED | WS_CAPTION, 60, 260, 160, 90,
                               NULL, NULL, q100c_instance, NULL);
    ShowWindow(q100c_gw, SW_SHOWNOACTIVATE);
    q100c_pump(100);
    DestroyWindow(q100c_gw);
    q100c_pump(100);
}

/* inc dword [count]; mov eax, [esp+4]; mov [last], eax; xor eax, eax; ret 12 */
static void q100c_stub(BYTE *code, DWORD count_at, DWORD last_at)
{
    DWORD index = 0;

    code[index++] = 0xFF;
    code[index++] = 0x05;
    code[index++] = (BYTE) count_at;
    code[index++] = (BYTE) (count_at >> 8);
    code[index++] = (BYTE) (count_at >> 16);
    code[index++] = (BYTE) (count_at >> 24);
    code[index++] = 0x8B;
    code[index++] = 0x44;
    code[index++] = 0x24;
    code[index++] = 0x04;
    code[index++] = 0xA3;
    code[index++] = (BYTE) last_at;
    code[index++] = (BYTE) (last_at >> 8);
    code[index++] = (BYTE) (last_at >> 16);
    code[index++] = (BYTE) (last_at >> 24);
    code[index++] = 0x33;
    code[index++] = 0xC0;
    code[index++] = 0xC2;
    code[index++] = 0x0C;
    code[index] = 0x00;
}

static void q100c_global_null(void)
{
    BYTE *view = (BYTE *) q100c_map(Q100C_STUB_NAME, Q100C_SHARE_SIZE);
    volatile DWORD *count;
    volatile DWORD *last;
    HHOOK hook;
    DWORD error;
    DWORD before;
    DWORD idle;
    DWORD own;
    BOOL undone;

    probe_phase("gnull");
    if (view == NULL) {
        probe_start("gnull");
        probe_str("map", "failed");
        probe_end();
        return;
    }
    count = (volatile DWORD *) (view + 0x40);
    last = (volatile DWORD *) (view + 0x44);
    *count = 0;
    *last = 0xFFFFFFFFUL;
    q100c_stub(view, (DWORD) count, (DWORD) last);
    SetLastError(Q100C_SENTINEL);
    hook = SetWindowsHookExA(WH_CBT, (HOOKPROC) (DWORD) view, NULL, 0);
    error = GetLastError();
    probe_start("gnull");
    probe_set("h", hook);
    q100c_error("e", error);
    probe_end();
    if (hook == NULL) {
        return;
    }
    before = *count;
    q100c_pump(300);
    idle = *count - before;
    before = *count;
    q100c_drop_window("gn");
    own = *count - before;
    SetLastError(Q100C_SENTINEL);
    undone = UnhookWindowsHookEx(hook);
    error = GetLastError();
    probe_start("gnull2");
    probe_u32("idle", idle);
    probe_u32("own", own);
    probe_hex("last", *last);
    probe_u32("un", (DWORD) undone);
    q100c_error("ue", error);
    probe_end();
}

static DWORD q100c_target(const char *word)
{
    PROCESS_INFORMATION process;

    if (!probe_spawn_self(word, &process)) {
        return 0xFFFFFFFFUL;
    }
    return q100c_kid_end(&process, 8000);
}

static void q100c_global_lines(void)
{
    DWORD index;
    DWORD count = q100c_hook_share->count;
    DWORD attaches = q100c_hook_share->attach_count;
    const Q100CHookRecord *record;

    for (index = 0; index < attaches && index < Q100C_HOOK_ATTACHES; index++) {
        probe_start("gatt");
        probe_u32("i", index);
        probe_str("who", q100c_who(q100c_hook_share->attaches[index]));
        probe_end();
    }
    for (index = 0; index < count && index < Q100C_RECORD_LINES; index++) {
        record = &q100c_hook_share->records[index];
        probe_start("grec");
        probe_u32("i", index);
        probe_str("who", q100c_who(record->pid));
        probe_u32("c", record->code);
        if (record->code == HCBT_SYSCOMMAND || record->code == HCBT_KEYSKIPPED ||
            record->code == HCBT_CLICKSKIPPED || record->code == HCBT_QS) {
            probe_hex("w", record->wparam);
        } else {
            probe_str("w", q100c_global_window((HWND) record->wparam));
        }
        probe_end();
    }
    probe_start("gsum");
    probe_u32("n", count);
    probe_u32("drop", q100c_hook_share->dropped);
    probe_u32("att", attaches);
    probe_end();
}

static void q100c_global_dll(void)
{
    PROCESS_INFORMATION process;
    HANDLE ready = CreateEventA(NULL, TRUE, FALSE, Q100C_READY_NAME);
    HANDLE unhook = CreateEventA(NULL, TRUE, FALSE, Q100C_UNHOOK_NAME);
    HANDLE done = CreateEventA(NULL, TRUE, FALSE, Q100C_DONE_NAME);
    HANDLE waits[2];
    DWORD code;
    DWORD result;
    DWORD started;
    DWORD target_code = 0;
    DWORD after_code = 0;
    int up = 0;
    HWND pm = FindWindowA("Progman", NULL);

    probe_phase("gdll");
    q100c_hook_share = (Q100CHookShare *) q100c_map(Q100C_HOOK_SHARE_NAME, Q100C_SHARE_SIZE);
    if (q100c_hook_share == NULL || ready == NULL || unhook == NULL || done == NULL) {
        probe_start("gdll");
        probe_str("setup", "failed");
        probe_end();
        return;
    }
    probe_zero(q100c_hook_share, sizeof(*q100c_hook_share));
    if (pm != NULL) {
        GetWindowThreadProcessId(pm, &q100c_pm_pid);
    }
    if (!probe_spawn_self(Q100C_KID_HOOK, &process)) {
        probe_start("gdll");
        probe_str("spawn", "failed");
        probe_end();
        return;
    }
    q100c_hook_pid = process.dwProcessId;
    waits[0] = ready;
    waits[1] = process.hProcess;
    started = GetTickCount();
    for (;;) {
        result = MsgWaitForMultipleObjects(2, waits, FALSE, 50, QS_ALLINPUT);
        if (result == WAIT_OBJECT_0) {
            up = 1;
            break;
        }
        if (result == WAIT_OBJECT_0 + 1 || GetTickCount() - started >= 8000) {
            break;
        }
        q100c_pump(0);
    }
    if (up && q100c_share->hk_hook != 0) {
        q100c_drop_window("gw");
        target_code = q100c_target(Q100C_KID_TARGET);
        q100c_pump(300);
    }
    SetEvent(unhook);
    q100c_wait(done, 3000);
    if (up && q100c_share->hk_hook != 0) {
        q100c_pump(200);
        after_code = q100c_target(Q100C_KID_AFTER);
    }
    code = q100c_kid_end(&process, 3000);
    probe_start("ghk");
    probe_u32("up", (DWORD) up);
    probe_u32("stage", q100c_share->hk_stage);
    probe_u32("load", q100c_share->hk_loaded);
    probe_u32("proc", q100c_share->hk_proc);
    probe_u32("h", (DWORD) (q100c_share->hk_hook != 0));
    q100c_error("e", q100c_share->hk_error);
    probe_hex("code", code);
    probe_end();
    probe_start("ghk2");
    probe_u32("un", q100c_share->hk_unhook);
    q100c_error("ue", q100c_share->hk_unerror);
    probe_hex("tcode", target_code);
    probe_hex("acode", after_code);
    probe_end();
    probe_start("gtg");
    probe_u32("st1", q100c_share->tg_stage[1]);
    probe_u32("dll1", q100c_share->tg_dll[1]);
    probe_u32("gone1", q100c_share->tg_dll_after[1]);
    probe_u32("st2", q100c_share->tg_stage[2]);
    probe_u32("dll2", q100c_share->tg_dll[2]);
    probe_u32("self", (DWORD) (GetModuleHandleA(Q100C_DLL) != NULL));
    probe_end();
    q100c_global_lines();
    CloseHandle(ready);
    CloseHandle(unhook);
    CloseHandle(done);
}

/* The child that holds the hook for every thread, with Q100HOOK.DLL as its module. */
static void q100c_hook_kid(void)
{
    char path[MAX_PATH + 16];
    HANDLE unhook;
    HANDLE ready;
    HANDLE done;
    HMODULE dll;
    FARPROC procedure = NULL;
    HHOOK hook;
    Q100CHookShare *hook_share;

    q100c_share = (Q100CShare *) q100c_map(Q100C_SHARE_NAME, Q100C_SHARE_SIZE);
    hook_share = (Q100CHookShare *) q100c_map(Q100C_HOOK_SHARE_NAME, Q100C_SHARE_SIZE);
    ready = CreateEventA(NULL, TRUE, FALSE, Q100C_READY_NAME);
    unhook = CreateEventA(NULL, TRUE, FALSE, Q100C_UNHOOK_NAME);
    done = CreateEventA(NULL, TRUE, FALSE, Q100C_DONE_NAME);
    if (q100c_share == NULL || hook_share == NULL || ready == NULL || unhook == NULL ||
        done == NULL) {
        ExitProcess(Q100C_CODE | 0x20);
    }
    lstrcpyA(path, q100c_bin);
    lstrcatA(path, "\\");
    lstrcatA(path, Q100C_DLL);
    q100c_share->hk_stage = 1;
    dll = LoadLibraryA(path);
    q100c_share->hk_loaded = (DWORD) (dll != NULL);
    if (dll != NULL) {
        procedure = GetProcAddress(dll, Q100C_DLL_PROC);
    }
    q100c_share->hk_proc = (DWORD) (procedure != NULL);
    q100c_share->hk_error = Q100C_SENTINEL;
    hook = NULL;
    if (procedure != NULL) {
        q100c_share->hk_stage = 2;
        SetLastError(Q100C_SENTINEL);
        hook = SetWindowsHookExA(WH_CBT, (HOOKPROC) procedure, dll, 0);
        q100c_share->hk_error = GetLastError();
        q100c_share->hk_hook = (DWORD) hook;
        hook_share->hook = hook;
    }
    q100c_share->hk_stage = 3;
    SetEvent(ready);
    q100c_wait(unhook, 15000);
    if (hook != NULL) {
        SetLastError(Q100C_SENTINEL);
        q100c_share->hk_unhook = (DWORD) UnhookWindowsHookEx(hook);
        q100c_share->hk_unerror = GetLastError();
    }
    q100c_share->hk_stage = 4;
    SetEvent(done);
    q100c_pump(200);
    ExitProcess(Q100C_CODE | 0x02);
}

/* A third process that makes and drops a window without taking the activation. */
static void q100c_target_kid(DWORD round)
{
    WNDCLASSA wc;
    HWND window;

    q100c_share = (Q100CShare *) q100c_map(Q100C_SHARE_NAME, Q100C_SHARE_SIZE);
    if (q100c_share == NULL) {
        ExitProcess(Q100C_CODE | 0x30);
    }
    q100c_share->tg_pid[round] = GetCurrentProcessId();
    q100c_share->tg_stage[round] = 1;
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = q100c_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = Q100C_KID_CLASS;
    RegisterClassA(&wc);
    window = CreateWindowExA(0, Q100C_KID_CLASS, "Q100 t", WS_OVERLAPPED | WS_CAPTION, 400, 300,
                             160, 90, NULL, NULL, q100c_instance, NULL);
    q100c_share->tg_window[round] = window;
    ShowWindow(window, SW_SHOWNOACTIVATE);
    q100c_pump(150);
    q100c_share->tg_dll[round] = (DWORD) (GetModuleHandleA(Q100C_DLL) != NULL);
    q100c_share->tg_stage[round] = 2;
    DestroyWindow(window);
    q100c_pump(100);
    q100c_share->tg_dll_after[round] = (DWORD) (GetModuleHandleA(Q100C_DLL) != NULL);
    q100c_share->tg_stage[round] = 3;
    ExitProcess(Q100C_CODE | 0x03);
}

static void q100c_run_global(void)
{
    q100c_a = CreateWindowExA(0, Q100C_CLASS, "gm", WS_OVERLAPPEDWINDOW, 40, 40, 240, 170, NULL,
                              NULL, q100c_instance, NULL);
    ShowWindow(q100c_a, SW_SHOW);
    SetForegroundWindow(q100c_a);
    q100c_pump(150);
    probe_zero(q100c_share, sizeof(*q100c_share));
    q100c_share->main = q100c_a;
    q100c_global_null();
    q100c_global_dll();
    probe_phase("gend");
    DestroyWindow(q100c_a);
    q100c_pump(100);
}

/* ---- the entry ------------------------------------------------------------------------ */

void w95t_entry(void)
{
    char depth[8];
    int global;
    const char *id;

    probe_no_fault_box();
    q100c_instance = GetModuleHandleA(NULL);
    q100c_paths();
    if (probe_has_argument(Q100C_KID_KEYS)) {
        q100c_key_kid();
    }
    if (probe_has_argument(Q100C_KID_HOOK)) {
        q100c_hook_kid();
    }
    if (probe_has_argument(Q100C_KID_TARGET)) {
        q100c_target_kid(1);
    }
    if (probe_has_argument(Q100C_KID_AFTER)) {
        q100c_target_kid(2);
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q100C_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q100C_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q100C_DEPTH, "1");
    global = probe_has_argument("/global");
    id = global ? Q100C_GLOBAL_ID : Q100C_ID;
    probe_begin(id);
    probe_in_init(id);
    probe_env("start");
    q100c_share = (Q100CShare *) q100c_map(Q100C_SHARE_NAME, Q100C_SHARE_SIZE);
    probe_check(q100c_share != NULL, "shared block");
    q100c_register();
    probe_check(q100c_atom != 0, "class");
    if (q100c_share != NULL && q100c_atom != 0) {
        if (global) {
            q100c_run_global();
        } else {
            q100c_run_cbt();
        }
    }
    probe_env("end");
    probe_finish();
}
