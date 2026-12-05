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
 * Activation and the shell's roles: what run 11's Q95ACT2, Q95OWN, Q95ACT3,
 * Q95HOOK2 and Q95ARRG left open (A1). Four entries share this program, each
 * with its own trace:
 *
 *   Q100ACT (/act3): who takes the activation when the active window a is
 *     destroyed or hidden after the window active before it, the peer's p,
 *     is gone, with right under a another process's normal window (nu),
 *     another thread's (nt), a disabled window of this thread's (nd) or of
 *     another process's (nx): the next window down, this process's first,
 *     this thread's topmost (s2) or this thread's own active window before
 *     a (s, activated before p each time)? Then which window counts as
 *     "active before" across threads (ab): s active, then t (another
 *     thread's), then a, with u (the peer's, never active) and s2 (this
 *     thread's, never active) right under a, and a destroyed, hidden or
 *     minimized: t, the foreground before, s, this thread's own before, s2
 *     or u?
 *   Q100SYSM (/popmenu): WM_POPUPSYSTEMMENU (0x0313) given to Notepad (a 4.0
 *     program) and to this program's window (a 3.10 program's to Windows 95):
 *     posted, sent by SendMessageCallbackA from another process (the child
 *     /q100mkid, as Explorer sends it), and sent so between
 *     SendMessageA(0x401, 0) and (0x401, 1) to the sender's own window;
 *     Notepad in front and behind. Which item is the default (run 9's A05
 *     showed Maximize, Q95ACT3's posts Close), the menu's items and place, and
 *     when the callback comes. The child reads the open menu and ends it with
 *     WM_CANCELMODE, then two posted Escapes, then Escape typed with the
 *     menu's owner in front ("ended" 1, 2, 3; 4 still open): on run 12's
 *     rehearsal neither of the first two ended Windows 95's menu loop, and the
 *     probe sat in it until its deadline. Copy T3 runs it (list RUN12R),
 *     before Q100RISK;
 *   Q100RSH (/hook3), in the very last block: RegisterShellHook (SHELL32
 *     #181) type 2's answer for Program Manager before any type-3 holder,
 *     while a child holds type 3, after that child ended holding it, and
 *     after one that gave it up first; Q95HOOK2's x3show again (a window
 *     registered for type 3 twice, another, and a child's), where no
 *     HSHELL_WINDOWCREATED came, then with each registration dropped in
 *     turn, two type-1 registrations of one window and a single type 3;
 *     and a fresh window registered as type 2 alone while a window is made,
 *     shown, minimized, restored and destroyed: what it hears, how often;
 *   Q100ARRG (/arrange3), in the very last block: ArrangeIconicWindows on the
 *     desktop with ARW_HIDE set and Program Manager's icon on the screen,
 *     with none, one and two of this program's windows iconic: its answer,
 *     and whether Program Manager's icon moves.
 *
 * Lines carried over from Q95ACT2: "st" (GetForegroundWindow, GetActiveWindow
 * and GetFocus by letter or class), "z" (the stack from the top: letters,
 * "-" hidden, "_" minimized; P Progman, C tty; "+n" other visible windows),
 * "case", "hkreg", "hka", "hkr", "hkn", "mm", "mmset", "aic", "aicw", "pmw",
 * "restore". New: "peer", "kid" (the helpers), "mc", "mw", "mh", "mi" and
 * "mcb" (a 0x0313 case, its menu window, menu, items and the callback).
 *
 * State: ARW_HIDE is set without saving it and put back; Program Manager is
 * made the shell window again (type 0, then 2) and its icon its place; Notepad
 * is closed, untouched. Each logs restored=1. No process of this probe ends
 * while one of its windows is active: Windows 95 would then tell the shell
 * window to activate itself, and Program Manager would leave its icon.
 * Children never write a line; only the first thread writes lines.
 */

#include "PROBEIN.H"
#include "PROBEPX.H"
#include "W95X.H"

#define ACT_ID "Q100ACT"
#define SYSM_ID "Q100SYSM"
#define RSH_ID "Q100RSH"
#define ARRG_ID "Q100ARRG"

/* No mode word holds another, and no child's word holds a mode's. */
#define ACT_W_ACT "/act3"
#define ACT_W_POP "/popmenu"
#define ACT_W_HOOK "/hook3"
#define ACT_W_ARRANGE "/arrange3"
#define ACT_W_PEER "/q100peer"
#define ACT_W_MENU_KID "/q100mkid"
#define ACT_W_HOOK_KID "/q100hkid"

#define ACT_DEPTH "Q100ADEPTH"
#define ACT_CODE 0xA4000000UL
#define ACT_SHARE_NAME "Q100ASHR"
#define ACT_SHARE_SIZE 4096
#define ACT_SENTINEL 0xA4A4UL

#define ACT_CLASS "W95T_Q100A"
#define ACT_THREAD_CLASS "W95T_Q100AT"
#define ACT_PEER_CLASS "W95T_Q100AP"
#define ACT_CTL_CLASS "W95T_Q100AC"
#define ACT_RECV_CLASS "W95T_Q100AR"

#define ACT_DO (WM_USER + 0x1B0)
#define ACT_BRACKET 0x0401
#define ACT_WM_POPUPSYSTEMMENU 0x0313
#define ACT_MN_GETHMENU 0x01E1
#define ACT_POPUP_X 200
#define ACT_POPUP_Y 300

#define ACT_SETTLE_MS 150
#define ACT_STEP_MS 60
#define ACT_AFTER_MS 300
#define ACT_DROP_MS 100
#define ACT_LATE_MS 27000
#define ACT_KID_LIFE_MS 30000

/* The 1994 headers predate these. */
#ifndef SPI_SETMINIMIZEDMETRICS
#define SPI_SETMINIMIZEDMETRICS 0x002C
#endif
#ifndef MF_DEFAULT
#define MF_DEFAULT 0x00001000L
#endif
#define ACT_ARW_HIDE 0x0008
#define ACT_HSHELL_GETMINRECT 5

typedef BOOL(WINAPI *ActShellHook)(HWND window, DWORD type);
typedef UINT(WINAPI *ActDefaultItem)(HMENU menu, UINT by_position, UINT flags);
typedef VOID(CALLBACK *ActSendAsyncProc)(HWND window, UINT message, DWORD data, LRESULT result);
typedef BOOL(WINAPI *ActSendCallback)(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
                                      ActSendAsyncProc callback, DWORD data);

/* What the peer's, the menu child's and the hook children's windows and answers were. */
#define ACT_MENU_ITEMS 9

typedef struct ActItem
{
    DWORD id;
    DWORD state;
    char text[25];
} ActItem;

typedef struct ActShare
{
    /* The peer. */
    volatile DWORD peer_ready;
    volatile DWORD peer_control;
    volatile DWORD peer_u;
    volatile DWORD peer_x;
    volatile DWORD peer_p;
    volatile DWORD peer_done;
    /* The menu child: one case at a time. */
    volatile DWORD menu_ready;
    volatile DWORD menu_go;
    volatile DWORD menu_done;
    volatile DWORD menu_quit;
    DWORD menu_target;
    DWORD menu_how;
    DWORD menu_bracket;
    DWORD menu_sent;
    DWORD menu_error;
    DWORD menu_found;
    DWORD menu_own;
    DWORD menu_front;
    RECT menu_rect;
    DWORD menu_has;
    long menu_count;
    long menu_def_cmd;
    long menu_def_pos;
    DWORD menu_items;
    ActItem item[ACT_MENU_ITEMS];
    DWORD menu_ended;
    DWORD menu_called;
    DWORD menu_result;
    DWORD menu_waited;
    /* The hook children. */
    volatile DWORD hook_ready;
    volatile DWORD hook_window;
    volatile DWORD hook_answer;
    volatile DWORD hook_order;
    volatile DWORD hook_gone_answer;
} ActShare;

static const char *act_id = ACT_ID;
static HINSTANCE act_instance;
static DWORD act_started;
static DWORD act_main_tid;
static ActShare *act_share;
static ActShellHook act_shell_hook;
static ActDefaultItem act_default_item;
static ActSendCallback act_send_callback;
static char act_text[32];
static char act_line[100];

/* ---- helpers --------------------------------------------------------------------------------- */

static void act_pump(DWORD ms)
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

static int act_late(const char *what)
{
    if (GetTickCount() - act_started < ACT_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void act_error(const char *key, DWORD error)
{
    if (error == ACT_SENTINEL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

static ActShare *act_map(void)
{
    HANDLE mapping = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0,
                                        ACT_SHARE_SIZE, ACT_SHARE_NAME);

    if (mapping == NULL) {
        return NULL;
    }
    return (ActShare *) MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0);
}

static void act_register(const char *name, WNDPROC proc)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = act_instance;
    wc.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static HWND act_window(const char *title, DWORD style, long x, long y, long width, long height)
{
    return CreateWindowA(ACT_CLASS, title, style, (int) x, (int) y, (int) width, (int) height, NULL,
                         NULL, act_instance, NULL);
}

static void act_bind(void)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    HMODULE shell = LoadLibraryA("SHELL32.DLL");

    act_default_item = (ActDefaultItem) GetProcAddress(user, "GetMenuDefaultItem");
    act_send_callback = (ActSendCallback) GetProcAddress(user, "SendMessageCallbackA");
    act_shell_hook = shell != NULL ? (ActShellHook) GetProcAddress(shell, (LPCSTR) 181) : NULL;
}

/* A child that ends by itself, ended past @p ms, never while it is in front. */
static DWORD act_kid_wait(HANDLE process, DWORD ms, HWND fallback, int *killed)
{
    DWORD start = GetTickCount();
    DWORD code = 0;

    *killed = 0;
    if (process == NULL) {
        return 0;
    }
    while (WaitForSingleObject(process, 20) != WAIT_OBJECT_0) {
        act_pump(0);
        if (GetTickCount() - start >= ms) {
            if (fallback != NULL) {
                SetForegroundWindow(fallback);
                act_pump(50);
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

/* ---- names: one letter a window ---------------------------------------------------------------
 */

#define ACT_NAMES 16

typedef struct ActName
{
    HWND window;
    char name;
} ActName;

static ActName act_names[ACT_NAMES];
static DWORD act_name_count;

static void act_name(HWND window, char name)
{
    DWORD index;

    for (index = 0; index < act_name_count; index++) {
        if (act_names[index].name == name) {
            act_names[index].window = window;
            return;
        }
    }
    if (act_name_count < ACT_NAMES) {
        act_names[act_name_count].window = window;
        act_names[act_name_count].name = name;
        act_name_count++;
    }
}

static char act_name_of(HWND window)
{
    DWORD index;

    if (window == NULL) {
        return '\0';
    }
    for (index = 0; index < act_name_count; index++) {
        if (act_names[index].window == window) {
            return act_names[index].name;
        }
    }
    return '\0';
}

static HWND act_by_name(char name)
{
    DWORD index;

    for (index = 0; index < act_name_count; index++) {
        if (act_names[index].name == name) {
            return act_names[index].window;
        }
    }
    return NULL;
}

/* A window as text: its letter, else its class, else "null". */
static void act_who(const char *key, HWND window)
{
    char name = act_name_of(window);

    if (window == NULL) {
        probe_str(key, "null");
        return;
    }
    if (name != '\0') {
        act_text[0] = name;
        act_text[1] = '\0';
        probe_str(key, act_text);
        return;
    }
    act_text[0] = '\0';
    GetClassNameA(window, act_text, sizeof(act_text) - 1);
    probe_str(key, act_text[0] != '\0' ? act_text : "noclass");
}

/* A long text in up to three fields of 24 characters, key0 to key2; "more=1" past them. */
static void act_fields(const char *key, const char *text)
{
    static const char *const suffix[] = {"0", "1", "2"};
    char piece[25];
    char name[8];
    DWORD length = (DWORD) lstrlenA(text);
    DWORD field;
    DWORD at;

    for (field = 0; field < 3; field++) {
        if (field != 0 && field * 24 >= length) {
            break;
        }
        for (at = 0; at < 24 && field * 24 + at < length; at++) {
            piece[at] = text[field * 24 + at];
        }
        piece[at] = '\0';
        lstrcpyA(name, key);
        lstrcatA(name, suffix[field]);
        probe_str(name, at != 0 ? piece : "-");
    }
    if (length > 72) {
        probe_u32("more", 1);
    }
}

static void act_put(DWORD *length, const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0' && *length + 1 < sizeof(act_line); index++) {
        act_line[*length] = text[index];
        (*length)++;
    }
    act_line[*length] = '\0';
}

/* The stack of top-level windows from the top, as Q95ACT2's "z" line. */
static void act_stack_line(const char *tag, const char *when)
{
    HWND window = GetTopWindow(NULL);
    DWORD length = 0;
    DWORD others = 0;
    DWORD guard = 0;
    char token[4];

    act_line[0] = '\0';
    while (window != NULL && guard < 400) {
        char name = act_name_of(window);
        char known = '\0';

        guard++;
        if (name == '\0' && IsWindowVisible(window)) {
            act_text[0] = '\0';
            GetClassNameA(window, act_text, sizeof(act_text) - 1);
            if (lstrcmpA(act_text, "Progman") == 0) {
                known = 'P';
            } else if (lstrcmpA(act_text, "tty") == 0) {
                known = 'C';
            } else {
                others++;
            }
        }
        if (name != '\0' || known != '\0') {
            if (others != 0) {
                token[0] = '+';
                token[1] = (char) ('0' + (others > 9 ? 9 : others));
                token[2] = '.';
                token[3] = '\0';
                act_put(&length, token);
                others = 0;
            }
            token[0] = name != '\0' ? name : known;
            token[1] = '\0';
            token[2] = '\0';
            if (!IsWindowVisible(window)) {
                token[1] = '-';
            } else if (IsIconic(window)) {
                token[1] = '_';
            }
            act_put(&length, token);
            act_put(&length, ".");
        }
        window = GetWindow(window, GW_HWNDNEXT);
    }
    /* Other windows below the last named one, as "+n" at the end. */
    if (others != 0) {
        token[0] = '+';
        token[1] = (char) ('0' + (others > 9 ? 9 : others));
        token[2] = '\0';
        act_put(&length, token);
    } else if (length != 0) {
        act_line[length - 1] = '\0';
    }
    probe_start("z");
    probe_str("c", tag);
    probe_str("w", when);
    act_fields("z", act_line[0] != '\0' ? act_line : "-");
    probe_end();
}

static void act_state_line(const char *tag, const char *when)
{
    HWND front = GetForegroundWindow();
    HWND active = GetActiveWindow();
    HWND focus = GetFocus();

    probe_start("st");
    probe_str("c", tag);
    probe_str("w", when);
    act_who("fg", front);
    act_who("act", active);
    act_who("foc", focus);
    probe_end();
    act_stack_line(tag, when);
}

/* Stacks windows from the top by their letters, never activating one. */
static void act_stack(const char *order)
{
    HWND previous = NULL;
    DWORD index;

    for (index = 0; order[index] != '\0'; index++) {
        HWND window = act_by_name(order[index]);

        if (order[index] == '.' || window == NULL) {
            continue;
        }
        SetWindowPos(window, previous != NULL ? previous : HWND_TOP, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        previous = window;
    }
}

/* ---- the shell hook and the minimized metrics ---------------------------------------------- */

static void act_register_line(const char *tag, HWND window, DWORD type)
{
    BOOL answer;
    DWORD error;

    if (act_shell_hook == NULL) {
        probe_start("hkreg");
        probe_str("f", tag);
        probe_str("r", "nofn");
        probe_end();
        return;
    }
    SetLastError(ACT_SENTINEL);
    answer = act_shell_hook(window, type);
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
    act_error("err", error);
    probe_end();
}

/* A hook child's answer, as act_register_line writes one. */
static void act_kid_answer_line(const char *tag, DWORD type, DWORD answer, HWND window)
{
    probe_start("hkreg");
    probe_str("f", tag);
    probe_u32("t", type);
    if (window != NULL && (answer & 0xFFFF) == ((DWORD) window & 0xFFFF)) {
        probe_str("r", "hwnd");
    } else {
        probe_s32("r", (long) answer);
    }
    probe_end();
}

/* Program Manager made the shell window again: type 0, then type 2. */
static void act_tidy_shell(void)
{
    HWND manager = FindWindowA("Progman", NULL);

    if (act_shell_hook == NULL) {
        return;
    }
    if (manager != NULL) {
        act_register_line("pm", manager, 0);
        act_register_line("pm", manager, 2);
    }
    probe_start("restore");
    probe_str("what", "shell");
    probe_u32("restored", (DWORD) (manager != NULL));
    probe_end();
}

static MINIMIZEDMETRICS act_metrics_saved;
static int act_metrics_known;

static int act_metrics_get(MINIMIZEDMETRICS *metrics)
{
    probe_zero(metrics, sizeof(*metrics));
    metrics->cbSize = sizeof(*metrics);
    return SystemParametersInfoA(SPI_GETMINIMIZEDMETRICS, sizeof(*metrics), metrics, 0) != 0;
}

/* Only iArrange changes; nothing is written to the registry or broadcast. */
static void act_metrics_set(const char *when, int arrange)
{
    MINIMIZEDMETRICS metrics;
    BOOL answer;

    metrics.cbSize = sizeof(metrics);
    metrics.iWidth = act_metrics_saved.iWidth;
    metrics.iHorzGap = act_metrics_saved.iHorzGap;
    metrics.iVertGap = act_metrics_saved.iVertGap;
    metrics.iArrange = arrange;
    answer = SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
    probe_start("mmset");
    probe_str("w", when);
    probe_hex("arr", (DWORD) arrange);
    probe_u32("r", (DWORD) (answer != 0));
    probe_end();
}

static void act_hide_minimized(void)
{
    act_metrics_known = act_metrics_get(&act_metrics_saved);
    probe_start("mm");
    probe_u32("r", (DWORD) act_metrics_known);
    probe_hex("arr", act_metrics_known ? (DWORD) act_metrics_saved.iArrange : 0);
    probe_end();
    if (act_metrics_known) {
        act_metrics_set("hide", act_metrics_saved.iArrange | ACT_ARW_HIDE);
    }
}

static void act_metrics_back(void)
{
    MINIMIZEDMETRICS metrics;
    int same;

    if (act_metrics_known && act_metrics_get(&metrics) &&
        metrics.iArrange != act_metrics_saved.iArrange) {
        act_metrics_set("back", act_metrics_saved.iArrange);
    }
    same = act_metrics_known && act_metrics_get(&metrics) &&
           metrics.iArrange == act_metrics_saved.iArrange;
    probe_start("restore");
    probe_str("what", "metrics");
    probe_u32("restored", (DWORD) same);
    probe_end();
}

static LRESULT CALLBACK act_plain_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

/* ======================================================================================== */
/* Q100ACT: the activation fallback                                                          */
/* ======================================================================================== */

#define ACT_PEER_MAKE 1
#define ACT_PEER_DESTROY 2
#define ACT_PEER_BYE 3

#define ACT_GO_DESTROY 0
#define ACT_GO_HIDE 1
#define ACT_GO_MINIMIZE 2

static HWND act_peer_p;
static HWND act_peer_u;
static HWND act_peer_x;
static HWND act_peer_control;
static HANDLE act_peer_process;
static HWND act_t;
static HANDLE act_t_thread;
static HANDLE act_t_ready;

static void act_peer_make_p(void)
{
    if (act_peer_p != NULL && IsWindow(act_peer_p)) {
        DestroyWindow(act_peer_p);
    }
    act_peer_p = CreateWindowA(ACT_PEER_CLASS, "Q100 p", WS_OVERLAPPEDWINDOW, 440, 20, 180, 120,
                               NULL, NULL, act_instance, NULL);
    if (act_peer_p != NULL) {
        ShowWindow(act_peer_p, SW_SHOWNOACTIVATE);
    }
    act_share->peer_p = (DWORD) act_peer_p;
}

/* The peer's hidden window takes the parent's orders and says when each is done. */
static LRESULT CALLBACK act_peer_control_proc(HWND window, UINT message, WPARAM wparam,
                                              LPARAM lparam)
{
    if (message == ACT_DO) {
        switch (wparam) {
        case ACT_PEER_MAKE:
            act_peer_make_p();
            break;
        case ACT_PEER_DESTROY:
            if (act_peer_p != NULL) {
                DestroyWindow(act_peer_p);
            }
            act_peer_p = NULL;
            act_share->peer_p = 0;
            break;
        case ACT_PEER_BYE:
            if (act_peer_p != NULL && IsWindow(act_peer_p)) {
                DestroyWindow(act_peer_p);
            }
            DestroyWindow(act_peer_u);
            DestroyWindow(act_peer_x);
            DestroyWindow(window);
            PostQuitMessage(0);
            break;
        default:
            break;
        }
        act_share->peer_done = (DWORD) wparam;
        return 0;
    }
    if (message == WM_TIMER) {
        KillTimer(window, 1);
        PostMessageA(window, ACT_DO, ACT_PEER_BYE, 0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/*
 * The peer: u (normal, never active), x (disabled) and p, made again, or
 * destroyed, when told. It ends when told, or after 30 s should the parent
 * have died.
 */
static void act_peer(void)
{
    MSG message;
    HWND control;

    act_share = act_map();
    if (act_share == NULL) {
        ExitProcess(ACT_CODE | 0x1EF);
    }
    act_register(ACT_PEER_CLASS, act_plain_proc);
    act_register(ACT_CTL_CLASS, act_peer_control_proc);
    control = CreateWindowA(ACT_CTL_CLASS, "Q100 pc", WS_POPUP, 0, 0, 10, 10, NULL, NULL,
                            act_instance, NULL);
    if (control == NULL) {
        ExitProcess(ACT_CODE | 0x1EE);
    }
    SetTimer(control, 1, ACT_KID_LIFE_MS, NULL);
    act_peer_u = CreateWindowA(ACT_PEER_CLASS, "Q100 u", WS_OVERLAPPEDWINDOW, 240, 300, 180, 100,
                               NULL, NULL, act_instance, NULL);
    act_peer_x = CreateWindowA(ACT_PEER_CLASS, "Q100 x", WS_OVERLAPPEDWINDOW | WS_DISABLED, 460,
                               300, 160, 100, NULL, NULL, act_instance, NULL);
    ShowWindow(act_peer_u, SW_SHOWNOACTIVATE);
    ShowWindow(act_peer_x, SW_SHOWNOACTIVATE);
    act_peer_make_p();
    act_share->peer_u = (DWORD) act_peer_u;
    act_share->peer_x = (DWORD) act_peer_x;
    act_share->peer_control = (DWORD) control;
    act_share->peer_ready = 1;
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    ExitProcess(ACT_CODE | 0x101);
}

static int act_peer_do(DWORD action)
{
    DWORD start = GetTickCount();

    if (act_peer_control == NULL) {
        return 0;
    }
    act_share->peer_done = 0;
    PostMessageA(act_peer_control, ACT_DO, action, 0);
    while (act_share->peer_done != action && GetTickCount() - start < 1500) {
        act_pump(10);
    }
    act_peer_p = (HWND) act_share->peer_p;
    act_name(act_peer_p, 'p');
    return act_share->peer_done == action;
}

static void act_peer_start(void)
{
    PROCESS_INFORMATION process;
    DWORD start;
    BOOL spawned;

    act_share->peer_ready = 0;
    spawned = probe_spawn_self(ACT_W_PEER, &process);
    start = GetTickCount();
    while (spawned && !act_share->peer_ready && GetTickCount() - start < 6000) {
        act_pump(20);
    }
    if (spawned) {
        act_peer_process = process.hProcess;
        CloseHandle(process.hThread);
    }
    if (act_share->peer_ready) {
        act_peer_control = (HWND) act_share->peer_control;
        act_peer_u = (HWND) act_share->peer_u;
        act_peer_x = (HWND) act_share->peer_x;
        act_peer_p = (HWND) act_share->peer_p;
    }
    act_name(act_peer_u, 'u');
    act_name(act_peer_x, 'x');
    act_name(act_peer_p, 'p');
    probe_start("peer");
    probe_u32("spawned", (DWORD) (spawned != 0));
    probe_u32("ready", (DWORD) act_share->peer_ready);
    probe_end();
}

/* The peer goes only once none of its windows is active. */
static void act_peer_end(HWND fallback)
{
    HWND front = GetForegroundWindow();
    DWORD code;
    int killed = 0;

    if (front != NULL && (front == act_peer_p || front == act_peer_u || front == act_peer_x) &&
        fallback != NULL) {
        SetForegroundWindow(fallback);
        act_pump(50);
    }
    if (act_peer_control != NULL) {
        PostMessageA(act_peer_control, ACT_DO, ACT_PEER_BYE, 0);
    }
    code = act_kid_wait(act_peer_process, 5000, fallback, &killed);
    act_peer_process = NULL;
    probe_start("peerend");
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
    act_name(NULL, 'p');
    act_name(NULL, 'u');
    act_name(NULL, 'x');
}

static DWORD WINAPI act_t_main(LPVOID parameter)
{
    MSG message;

    (void) parameter;
    act_t = CreateWindowA(ACT_THREAD_CLASS, "Q100 t", WS_OVERLAPPEDWINDOW, 240, 20, 200, 120, NULL,
                          NULL, act_instance, NULL);
    if (act_t != NULL) {
        ShowWindow(act_t, SW_SHOWNOACTIVATE);
    }
    SetEvent(act_t_ready);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    if (act_t != NULL) {
        DestroyWindow(act_t);
    }
    return 0;
}

static LRESULT CALLBACK act_thread_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == ACT_DO) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void act_go(int go, HWND window)
{
    if (go == ACT_GO_DESTROY) {
        DestroyWindow(window);
    } else if (go == ACT_GO_HIDE) {
        ShowWindow(window, SW_HIDE);
    } else {
        ShowWindow(window, SW_MINIMIZE);
    }
}

static const char *act_go_name(int go)
{
    return go == ACT_GO_DESTROY ? "destroy" : go == ACT_GO_HIDE ? "hide" : "minimize";
}

typedef struct ActCase
{
    const char *name;
    const char *lay;
    int go;
} ActCase;

/*
 * Under a, right below it: u, the peer's normal window (nu); t, the other
 * thread's (nt); d, this thread's disabled one (nd); x, the peer's disabled
 * one (nx). Below them the next candidates differ, so that the next window
 * down, this process's first, this thread's topmost (s2, never active) and
 * this thread's active window before a (s) each name another.
 */
static const ActCase act_cases[] = {
    {"nu_d", "a.u.t.s2.s", ACT_GO_DESTROY},   {"nu_h", "a.u.t.s2.s", ACT_GO_HIDE},
    {"nt_d", "a.t.u.s2.s", ACT_GO_DESTROY},   {"nt_h", "a.t.u.s2.s", ACT_GO_HIDE},
    {"nd_d", "a.d.u.t.s2.s", ACT_GO_DESTROY}, {"nd_h", "a.d.u.t.s2.s", ACT_GO_HIDE},
    {"nx_d", "a.x.u.t.s2.s", ACT_GO_DESTROY}, {"nx_h", "a.x.u.t.s2.s", ACT_GO_HIDE},
};

static HWND act_a;
static HWND act_s;
static HWND act_s2;
static HWND act_d;

/* s2's letter in a lay is '2'. */
static void act_lay(const char *lay, char *out, DWORD size)
{
    DWORD index;
    DWORD used = 0;

    for (index = 0; lay[index] != '\0' && used + 1 < size; index++) {
        if (lay[index] == 's' && lay[index + 1] == '2') {
            out[used++] = '2';
            index++;
        } else {
            out[used++] = lay[index];
        }
    }
    out[used] = '\0';
}

/* One case: p made fresh, active, then a; the stack set; p destroyed by the peer; a goes. */
static void act_case(const ActCase *one)
{
    char order[24];

    if (act_late(one->name)) {
        return;
    }
    act_peer_do(ACT_PEER_MAKE);
    act_a = act_window("Q100 a", WS_OVERLAPPEDWINDOW, 240, 170, 200, 120);
    act_name(act_a, 'a');
    ShowWindow(act_a, SW_SHOWNOACTIVATE);
    /* s is this thread's active window before a, whatever the last case left. */
    SetForegroundWindow(act_s);
    act_pump(ACT_STEP_MS);
    if (act_peer_p != NULL) {
        SetForegroundWindow(act_peer_p);
        act_pump(ACT_STEP_MS);
    }
    SetForegroundWindow(act_a);
    act_pump(ACT_STEP_MS);
    act_lay(one->lay, order, sizeof(order));
    act_stack(order);
    act_pump(ACT_SETTLE_MS);
    probe_start("case");
    probe_str("c", one->name);
    probe_str("act", act_go_name(one->go));
    probe_str("lay", one->lay);
    probe_end();
    act_state_line(one->name, "pre");
    act_peer_do(ACT_PEER_DESTROY);
    act_pump(ACT_DROP_MS);
    act_state_line(one->name, "mid");
    act_go(one->go, act_a);
    act_pump(ACT_AFTER_MS);
    act_state_line(one->name, "post");
    if (IsWindow(act_a)) {
        DestroyWindow(act_a);
    }
    act_a = NULL;
    act_name(NULL, 'a');
    act_pump(ACT_DROP_MS);
}

/*
 * The window active before a across threads: s active, then t, then a; u
 * and s2, never active, right under a, so that t (the foreground before a),
 * s (this thread's active window before a), s2 (this thread's topmost) and
 * u (the next window down) each name another.
 */
static void act_before_case(const char *tag, int go)
{
    static const char lay[] = "a.u.2.t.s";

    if (act_late(tag)) {
        return;
    }
    act_a = act_window("Q100 a", WS_OVERLAPPEDWINDOW, 240, 170, 200, 120);
    act_name(act_a, 'a');
    ShowWindow(act_a, SW_SHOWNOACTIVATE);
    SetForegroundWindow(act_s);
    act_pump(ACT_STEP_MS);
    SetForegroundWindow(act_t);
    act_pump(ACT_STEP_MS);
    SetForegroundWindow(act_a);
    act_pump(ACT_STEP_MS);
    act_stack(lay);
    act_pump(ACT_SETTLE_MS);
    probe_start("case");
    probe_str("c", tag);
    probe_str("act", act_go_name(go));
    probe_str("lay", "a.u.s2.t.s");
    probe_end();
    act_state_line(tag, "pre");
    act_go(go, act_a);
    act_pump(ACT_AFTER_MS);
    act_state_line(tag, "post");
    if (IsWindow(act_a)) {
        DestroyWindow(act_a);
    }
    act_a = NULL;
    act_name(NULL, 'a');
    act_pump(ACT_DROP_MS);
}

static void act_entry(void)
{
    DWORD index;

    act_register(ACT_CLASS, act_plain_proc);
    act_register(ACT_THREAD_CLASS, act_thread_proc);
    act_s = act_window("Q100 s", WS_OVERLAPPEDWINDOW, 20, 20, 200, 120);
    act_s2 = act_window("Q100 s2", WS_OVERLAPPEDWINDOW, 20, 160, 200, 100);
    act_d = act_window("Q100 d", WS_OVERLAPPEDWINDOW | WS_DISABLED, 20, 300, 200, 100);
    act_name(act_s, 's');
    act_name(act_s2, '2');
    act_name(act_d, 'd');
    ShowWindow(act_s, SW_SHOWNORMAL);
    SetForegroundWindow(act_s);
    ShowWindow(act_s2, SW_SHOWNOACTIVATE);
    ShowWindow(act_d, SW_SHOWNOACTIVATE);
    probe_in_park();
    act_t_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    act_t_thread = CreateThread(NULL, 0, act_t_main, NULL, 0, NULL);
    if (act_t_thread != NULL) {
        WaitForSingleObject(act_t_ready, 5000);
    }
    act_name(act_t, 't');
    act_peer_start();
    act_pump(ACT_SETTLE_MS);
    probe_start("setup");
    probe_set("s", act_s);
    probe_set("s2", act_s2);
    probe_set("d", act_d);
    probe_set("t", act_t);
    probe_set("u", act_peer_u);
    probe_set("x", act_peer_x);
    probe_end();
    act_state_line("setup", "pre");
    for (index = 0; index < sizeof(act_cases) / sizeof(act_cases[0]); index++) {
        act_case(&act_cases[index]);
    }
    act_before_case("ab_d", ACT_GO_DESTROY);
    act_before_case("ab_h", ACT_GO_HIDE);
    act_before_case("ab_n", ACT_GO_MINIMIZE);
    SetForegroundWindow(act_s);
    act_pump(ACT_STEP_MS);
    act_peer_end(act_s);
    if (act_t != NULL) {
        PostMessageA(act_t, ACT_DO, 0, 0);
    }
    if (act_t_thread != NULL) {
        WaitForSingleObject(act_t_thread, 3000);
        CloseHandle(act_t_thread);
    }
    CloseHandle(act_t_ready);
    DestroyWindow(act_d);
    DestroyWindow(act_s2);
    DestroyWindow(act_s);
    act_pump(ACT_DROP_MS);
}

/* ======================================================================================== */
/* Q100SYSM: 0x0313 from another process                                                      */
/* ======================================================================================== */

#define SYSM_HOW_POST 0
#define SYSM_HOW_CALLBACK 1
#define SYSM_NOTEPAD "C:\\WINDOWS\\NOTEPAD.EXE"

static volatile DWORD sysm_called;
static volatile DWORD sysm_result;

static VOID CALLBACK sysm_callback(HWND window, UINT message, DWORD data, LRESULT result)
{
    (void) window;
    (void) message;
    (void) data;
    sysm_called++;
    sysm_result = (DWORD) result;
}

typedef struct SysmSeek
{
    HWND found;
} SysmSeek;

static BOOL CALLBACK sysm_seek_menu(HWND window, LPARAM parameter)
{
    SysmSeek *seek = (SysmSeek *) parameter;
    char name[8];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (lstrcmpA(name, "#32768") == 0 && IsWindowVisible(window)) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

static void sysm_kid_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}

/* Escape pressed and let go as the keyboard sends it. The child never calls probe_in_init, whose
 * key helpers keep a lock. */
static void sysm_kid_escape(void)
{
    keybd_event(VK_ESCAPE, 0x01, 0, 0);
    keybd_event(VK_ESCAPE, 0x01, KEYEVENTF_KEYUP, 0);
    Sleep(50);
}

/* The open menu, read: its window, place, items' states and texts, and its default. */
static void sysm_kid_read(HWND menu_window, HWND target)
{
    DWORD result = 0;
    HMENU menu = NULL;
    long count;
    long index;
    char text[64];

    act_share->menu_found = 1;
    GetWindowRect(menu_window, &act_share->menu_rect);
    act_share->menu_own =
        GetWindowThreadProcessId(menu_window, NULL) == GetWindowThreadProcessId(target, NULL);
    act_share->menu_front = GetForegroundWindow() == target;
    if (SendMessageTimeoutA(menu_window, ACT_MN_GETHMENU, 0, 0, SMTO_ABORTIFHUNG, 1000, &result) !=
        0) {
        menu = (HMENU) result;
    }
    act_share->menu_has = menu != NULL;
    count = menu != NULL ? (long) GetMenuItemCount(menu) : -1;
    act_share->menu_count = count;
    act_share->menu_def_cmd = -2;
    act_share->menu_def_pos = -2;
    if (menu != NULL && act_default_item != NULL) {
        act_share->menu_def_cmd = (long) act_default_item(menu, FALSE, 0);
        act_share->menu_def_pos = (long) act_default_item(menu, TRUE, 0);
    }
    act_share->menu_items = 0;
    for (index = 0; menu != NULL && index < count && index < ACT_MENU_ITEMS; index++) {
        ActItem *item = &act_share->item[index];
        DWORD at;

        item->id = GetMenuItemID(menu, (int) index);
        item->state = GetMenuState(menu, (UINT) index, MF_BYPOSITION);
        probe_zero(text, sizeof(text));
        GetMenuStringA(menu, (UINT) index, text, sizeof(text) - 1, MF_BYPOSITION);
        for (at = 0; at < 24 && text[at] != '\0'; at++) {
            item->text[at] = text[at] == '\t' ? '_' : text[at];
        }
        item->text[at] = '\0';
        act_share->menu_items++;
    }
}

/*
 * The menu child: for each case, 0x0313 to the target, posted or sent with
 * SendMessageCallbackA, perhaps inside Explorer's bracket; the menu read once
 * it shows; then WM_CANCELMODE sent to the target, Escape posted to the menu
 * if that does not end it; and the callback waited for.
 */
static void sysm_kid(void)
{
    DWORD start = GetTickCount();
    DWORD seen = 0;
    DWORD began;
    DWORD result;
    HWND own;
    HWND target;
    SysmSeek seek;

    act_share = act_map();
    if (act_share == NULL) {
        ExitProcess(ACT_CODE | 0x2EF);
    }
    act_bind();
    act_register(ACT_CLASS, act_plain_proc);
    /* The send can stand between two SendMessageA(0x401) to a window of the sender's own. */
    own = act_window("Q100 kw", WS_POPUP, 0, 0, 10, 10);
    act_share->menu_ready = 1;
    while (!act_share->menu_quit && GetTickCount() - start < ACT_KID_LIFE_MS) {
        sysm_kid_pump();
        if (act_share->menu_go == seen) {
            Sleep(10);
            continue;
        }
        seen = act_share->menu_go;
        target = (HWND) act_share->menu_target;
        sysm_called = 0;
        sysm_result = 0;
        act_share->menu_found = 0;
        act_share->menu_ended = 0;
        if (act_share->menu_bracket) {
            SendMessageA(own, ACT_BRACKET, 0, 0);
        }
        SetLastError(ACT_SENTINEL);
        if (act_share->menu_how == SYSM_HOW_POST) {
            act_share->menu_sent = (DWORD) PostMessageA(target, ACT_WM_POPUPSYSTEMMENU, 0,
                                                        MAKELPARAM(ACT_POPUP_X, ACT_POPUP_Y));
        } else if (act_send_callback != NULL) {
            act_share->menu_sent = (DWORD) act_send_callback(target, ACT_WM_POPUPSYSTEMMENU, 0,
                                                             MAKELPARAM(ACT_POPUP_X, ACT_POPUP_Y),
                                                             sysm_callback, 0x13);
        } else {
            act_share->menu_sent = 0xFFFFFFFEUL;
        }
        act_share->menu_error = GetLastError();
        if (act_share->menu_bracket) {
            SendMessageA(own, ACT_BRACKET, 1, 0);
        }
        began = GetTickCount();
        seek.found = NULL;
        while (seek.found == NULL && GetTickCount() - began < 1500) {
            sysm_kid_pump();
            Sleep(20);
            EnumWindows((WNDENUMPROC) sysm_seek_menu, (LPARAM) &seek);
        }
        act_share->menu_waited = GetTickCount() - began;
        if (seek.found != NULL) {
            Sleep(150);
            sysm_kid_read(seek.found, target);
            result = 0;
            act_share->menu_ended = SendMessageTimeoutA(target, WM_CANCELMODE, 0, 0,
                                                        SMTO_ABORTIFHUNG, 1500, &result) != 0
                                        ? 1
                                        : 0;
            Sleep(200);
            if (IsWindowVisible(seek.found)) {
                PostMessageA(seek.found, WM_KEYDOWN, VK_ESCAPE, 0x00010001L);
                PostMessageA(seek.found, WM_KEYDOWN, VK_ESCAPE, 0x00010001L);
                act_share->menu_ended = 2;
                Sleep(300);
            }
            if (IsWindowVisible(seek.found)) {
                SetForegroundWindow(target);
                sysm_kid_escape();
                sysm_kid_escape();
                act_share->menu_ended = 3;
                Sleep(300);
            }
            if (IsWindowVisible(seek.found)) {
                act_share->menu_ended = 4;
            }
        }
        began = GetTickCount();
        while (act_share->menu_how != SYSM_HOW_POST && sysm_called == 0 &&
               GetTickCount() - began < 1500) {
            sysm_kid_pump();
            Sleep(20);
        }
        act_share->menu_called = sysm_called;
        act_share->menu_result = sysm_result;
        act_share->menu_done = seen;
    }
    DestroyWindow(own);
    ExitProcess(ACT_CODE | 0x201);
}

static void sysm_case(const char *tag, HWND target, char who, DWORD how, DWORD bracket, HWND front)
{
    DWORD start;
    DWORD index;
    char text[2];
    static DWORD sequence;

    if (act_late(tag)) {
        return;
    }
    if (target == NULL || !IsWindow(target)) {
        probe_start("mc");
        probe_str("c", tag);
        probe_str("r", "notarget");
        probe_end();
        return;
    }
    SetForegroundWindow(front);
    act_pump(ACT_SETTLE_MS);
    text[0] = who;
    text[1] = '\0';
    probe_start("mc");
    probe_str("c", tag);
    probe_str("tgt", text);
    probe_str("how", how == SYSM_HOW_POST ? "post" : "callback");
    probe_u32("br", bracket);
    probe_hex("st", (DWORD) GetWindowLongA(target, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(target, GWL_EXSTYLE));
    act_who("fg", GetForegroundWindow());
    probe_end();
    sequence++;
    act_share->menu_target = (DWORD) target;
    act_share->menu_how = how;
    act_share->menu_bracket = bracket;
    act_share->menu_done = 0;
    act_share->menu_go = sequence;
    start = GetTickCount();
    /* This thread pumps: its own window's menu loop runs here, read and ended by the child. */
    while (act_share->menu_done != sequence && GetTickCount() - start < 6000) {
        act_pump(10);
    }
    act_pump(ACT_SETTLE_MS);
    probe_start("mw");
    probe_str("c", tag);
    probe_u32("done", (DWORD) (act_share->menu_done == sequence));
    probe_hex("sent", act_share->menu_sent);
    act_error("err", act_share->menu_error);
    probe_u32("found", act_share->menu_found);
    if (act_share->menu_found) {
        probe_rect("r", &act_share->menu_rect);
        probe_u32("own", act_share->menu_own);
        probe_u32("front", act_share->menu_front);
    }
    probe_end();
    if (act_share->menu_found && act_share->menu_has) {
        probe_start("mh");
        probe_str("c", tag);
        probe_s32("cnt", act_share->menu_count);
        if (act_default_item == NULL) {
            probe_str("dfc", "nofn");
        } else {
            probe_s32("dfc", act_share->menu_def_cmd);
            probe_s32("dfp", act_share->menu_def_pos);
        }
        probe_end();
        for (index = 0; index < act_share->menu_items && index < ACT_MENU_ITEMS; index++) {
            const ActItem *item = &act_share->item[index];

            probe_start("mi");
            probe_str("c", tag);
            probe_u32("i", index);
            probe_hex("id", item->id);
            probe_hex("st", item->state);
            probe_str("tx", item->text[0] != '\0' ? item->text : "-");
            probe_end();
        }
    }
    probe_start("mcb");
    probe_str("c", tag);
    probe_u32("ended", act_share->menu_ended);
    probe_u32("called", act_share->menu_called);
    probe_hex("r", act_share->menu_result);
    probe_end();
    act_state_line(tag, "post");
}

typedef struct SysmSeekNote
{
    DWORD pid;
    HWND found;
} SysmSeekNote;

static BOOL CALLBACK sysm_seek_notepad(HWND window, LPARAM parameter)
{
    SysmSeekNote *seek = (SysmSeekNote *) parameter;
    char name[12];
    DWORD pid = 0;

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    GetWindowThreadProcessId(window, &pid);
    if (pid == seek->pid && IsWindowVisible(window) && lstrcmpA(name, "Notepad") == 0) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

static void sysm_entry(void)
{
    PROCESS_INFORMATION notepad;
    PROCESS_INFORMATION kid;
    STARTUPINFOA startup;
    SysmSeekNote seek;
    HWND home;
    HWND note = NULL;
    DWORD start;
    DWORD code;
    BOOL started;
    int killed = 0;
    static char command[MAX_PATH];

    act_register(ACT_CLASS, act_plain_proc);
    home = act_window("Q100 w", WS_OVERLAPPEDWINDOW, 40, 40, 260, 180);
    act_name(home, 'w');
    ShowWindow(home, SW_SHOWNORMAL);
    SetForegroundWindow(home);
    probe_in_park();
    act_pump(ACT_SETTLE_MS);
    probe_start("bind");
    probe_u32("cb", (DWORD) (act_send_callback != NULL));
    probe_u32("dfi", (DWORD) (act_default_item != NULL));
    probe_end();
    lstrcpyA(command, SYSM_NOTEPAD);
    probe_zero(&startup, sizeof(startup));
    probe_zero(&notepad, sizeof(notepad));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_SHOWNORMAL;
    started =
        CreateProcessA(SYSM_NOTEPAD, command, NULL, NULL, FALSE, 0, NULL, NULL, &startup, &notepad);
    if (started) {
        WaitForInputIdle(notepad.hProcess, 5000);
        seek.pid = notepad.dwProcessId;
        seek.found = NULL;
        start = GetTickCount();
        while (seek.found == NULL && GetTickCount() - start < 5000) {
            EnumWindows((WNDENUMPROC) sysm_seek_notepad, (LPARAM) &seek);
            if (seek.found == NULL) {
                act_pump(100);
            }
        }
        note = seek.found;
        CloseHandle(notepad.hThread);
    }
    act_name(note, 'n');
    act_share->menu_ready = 0;
    act_share->menu_quit = 0;
    act_share->menu_go = 0;
    probe_zero(&kid, sizeof(kid));
    if (!probe_spawn_self(ACT_W_MENU_KID, &kid)) {
        kid.hProcess = NULL;
    } else {
        CloseHandle(kid.hThread);
    }
    start = GetTickCount();
    while (kid.hProcess != NULL && !act_share->menu_ready && GetTickCount() - start < 5000) {
        act_pump(20);
    }
    probe_start("set");
    probe_u32("np", (DWORD) (note != NULL));
    probe_u32("kid", (DWORD) act_share->menu_ready);
    probe_end();
    if (act_share->menu_ready) {
        sysm_case("pw_post", home, 'w', SYSM_HOW_POST, 0, home);
        sysm_case("pw_cb", home, 'w', SYSM_HOW_CALLBACK, 0, home);
        sysm_case("pw_cbb", home, 'w', SYSM_HOW_CALLBACK, 1, home);
        if (note != NULL) {
            sysm_case("pn_post", note, 'n', SYSM_HOW_POST, 0, note);
            sysm_case("pn_cb", note, 'n', SYSM_HOW_CALLBACK, 0, note);
            sysm_case("pn_cbb", note, 'n', SYSM_HOW_CALLBACK, 1, note);
            sysm_case("pn_cbi", note, 'n', SYSM_HOW_CALLBACK, 1, home);
        }
    }
    act_share->menu_quit = 1;
    SetForegroundWindow(home);
    act_pump(ACT_SETTLE_MS);
    code = act_kid_wait(kid.hProcess, 3000, home, &killed);
    probe_start("kid");
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
    if (started) {
        /* Notepad goes behind this program's window, untouched, so nothing asks to save. */
        if (note != NULL && IsWindow(note)) {
            PostMessageA(note, WM_CLOSE, 0, 0);
        }
        code = act_kid_wait(notepad.hProcess, 5000, home, &killed);
        probe_start("restore");
        probe_str("what", "notepad");
        probe_hex("code", code);
        probe_u32("killed", (DWORD) killed);
        probe_u32("restored", (DWORD) (FindWindowA("Notepad", NULL) == NULL));
        probe_end();
    }
    DestroyWindow(home);
    act_pump(ACT_DROP_MS);
}

/* ======================================================================================== */
/* Q100RSH: RegisterShellHook's types                                                         */
/* ======================================================================================== */

#define RSH_ARRIVALS 32
#define RSH_KID_TYPE3 1
#define RSH_KID_GIVE 2

typedef struct RshArrival
{
    char to;
    char kind;
    UINT message;
    WPARAM code;
    LPARAM lparam;
    WORD rect_window;
    short rect[4];
    int has_rect;
} RshArrival;

static RshArrival rsh_arrivals[RSH_ARRIVALS];
static DWORD rsh_arrival_count;
static DWORD rsh_lost;
static int rsh_depth;
static int rsh_dispatching;
static UINT rsh_msg_shellhook;
static UINT rsh_msg_created;
static UINT rsh_msg_destroyed;
static UINT rsh_msg_activate;
static HWND rsh_r;
static HWND rsh_r2;
static HWND rsh_g;
static HWND rsh_x;

/* GETMINRECT's lParam: a flat pointer to a window's 16-bit handle and a 16-bit RECT. */
static int rsh_min_rect(UINT message, WPARAM code, LPARAM lparam)
{
    return message == rsh_msg_shellhook && (code & 0x7FFF) == ACT_HSHELL_GETMINRECT &&
           lparam != 0 && !IsBadReadPtr((const void *) lparam, 12);
}

static LRESULT CALLBACK rsh_recv_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result = 0;

    rsh_depth++;
    if (message >= 0xC000 && message <= 0xFFFF) {
        if (rsh_arrival_count < RSH_ARRIVALS) {
            RshArrival *arrival = &rsh_arrivals[rsh_arrival_count];

            arrival->to = window == rsh_r ? 'r' : window == rsh_r2 ? 'q' : 'g';
            arrival->kind = rsh_dispatching && rsh_depth == 1 ? 'D' : 'S';
            arrival->message = message;
            arrival->code = wparam;
            arrival->lparam = lparam;
            arrival->has_rect = 0;
            if (rsh_min_rect(message, wparam, lparam)) {
                const WORD *words = (const WORD *) lparam;

                arrival->has_rect = 1;
                arrival->rect_window = words[0];
                arrival->rect[0] = (short) words[2];
                arrival->rect[1] = (short) words[3];
                arrival->rect[2] = (short) words[4];
                arrival->rect[3] = (short) words[5];
                arrival->lparam = 0;
            }
            rsh_arrival_count++;
        } else {
            rsh_lost++;
        }
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    rsh_depth--;
    return result;
}

static void rsh_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            rsh_dispatching = 1;
            DispatchMessageA(&message);
            rsh_dispatching = 0;
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static const char *rsh_label(DWORD value)
{
    if (value == 0) {
        return "0";
    }
    if (HIWORD(value) != 0 && value != (DWORD) rsh_x && value != (DWORD) rsh_r &&
        value != (DWORD) rsh_r2 && value != (DWORD) rsh_g) {
        return "hi";
    }
    if ((value & 0xFFFF) == ((DWORD) rsh_x & 0xFFFF) && rsh_x != NULL) {
        return "x";
    }
    if ((value & 0xFFFF) == ((DWORD) rsh_r & 0xFFFF) && rsh_r != NULL) {
        return "r";
    }
    if ((value & 0xFFFF) == ((DWORD) rsh_g & 0xFFFF) && rsh_g != NULL) {
        return "g";
    }
    if ((DWORD) GetDesktopWindow() == value) {
        return "desk";
    }
    act_text[0] = '\0';
    GetClassNameA((HWND) value, act_text, sizeof(act_text) - 1);
    if (lstrcmpA(act_text, "Progman") == 0) {
        return "pm";
    }
    if (lstrcmpA(act_text, "tty") == 0) {
        return "con";
    }
    return IsWindow((HWND) value) ? "other" : "gone";
}

static void rsh_message_label(const char *key, UINT message)
{
    if (message == rsh_msg_shellhook) {
        probe_str(key, "sh");
    } else if (message == rsh_msg_created) {
        probe_str(key, "owc");
    } else if (message == rsh_msg_destroyed) {
        probe_str(key, "owd");
    } else if (message == rsh_msg_activate) {
        probe_str(key, "asw");
    } else {
        probe_hex(key, message);
    }
}

static void rsh_print(const char *step)
{
    DWORD index;
    RECT rect;
    char text[2];

    rsh_pump(ACT_SETTLE_MS);
    for (index = 0; index < rsh_arrival_count && index < RSH_ARRIVALS; index++) {
        const RshArrival *arrival = &rsh_arrivals[index];

        probe_start("hka");
        probe_str("s", step);
        text[0] = arrival->to == 'q' ? '2' : arrival->to;
        text[1] = '\0';
        probe_str("to", arrival->to == 'q' ? "r2" : text);
        text[0] = arrival->kind;
        probe_str("k", text);
        rsh_message_label("m", arrival->message);
        probe_hex("c", (DWORD) arrival->code);
        probe_str("l", arrival->has_rect ? "rect" : rsh_label((DWORD) arrival->lparam));
        probe_end();
        if (arrival->has_rect) {
            rect.left = arrival->rect[0];
            rect.top = arrival->rect[1];
            rect.right = arrival->rect[2];
            rect.bottom = arrival->rect[3];
            probe_start("hkr");
            probe_str("s", step);
            probe_str("w", rsh_label(arrival->rect_window));
            probe_rect("rc", &rect);
            probe_end();
        }
    }
    probe_start("hkn");
    probe_str("s", step);
    probe_u32("n", rsh_arrival_count);
    probe_u32("lost", rsh_lost);
    probe_end();
    rsh_arrival_count = 0;
    rsh_lost = 0;
}

/* x made, shown, perhaps minimized and restored, then destroyed; what each step brought. */
static void rsh_events(const char *tag, int minimize)
{
    char step[16];
    HWND front = GetForegroundWindow();

    rsh_arrival_count = 0;
    rsh_lost = 0;
    lstrcpyA(step, tag);
    lstrcatA(step, "make");
    rsh_x = act_window("Q100 x", WS_OVERLAPPEDWINDOW, 60, 260, 200, 120);
    act_name(rsh_x, 'x');
    rsh_print(step);
    lstrcpyA(step, tag);
    lstrcatA(step, "show");
    ShowWindow(rsh_x, SW_SHOW);
    rsh_print(step);
    if (minimize) {
        lstrcpyA(step, tag);
        lstrcatA(step, "min");
        ShowWindow(rsh_x, SW_MINIMIZE);
        rsh_print(step);
        lstrcpyA(step, tag);
        lstrcatA(step, "rest");
        ShowWindow(rsh_x, SW_RESTORE);
        rsh_print(step);
    }
    lstrcpyA(step, tag);
    lstrcatA(step, "kill");
    DestroyWindow(rsh_x);
    rsh_x = NULL;
    rsh_print(step);
    act_name(NULL, 'x');
    if (front != NULL && IsWindow(front)) {
        SetForegroundWindow(front);
        rsh_pump(ACT_STEP_MS);
    }
}

/* The hook child: a hidden window that asks for type 3, then drops it or ends holding it. */
static void rsh_kid(void)
{
    DWORD start = GetTickCount();
    HWND window;
    DWORD order = 0;
    MSG message;

    act_share = act_map();
    if (act_share == NULL) {
        ExitProcess(ACT_CODE | 0x3EF);
    }
    act_bind();
    act_register(ACT_CLASS, act_plain_proc);
    window = act_window("Q100 k3", WS_POPUP, 0, 0, 10, 10);
    act_share->hook_answer =
        act_shell_hook != NULL && window != NULL ? (DWORD) act_shell_hook(window, 3) : 0xFFFFFFFFUL;
    act_share->hook_window = (DWORD) window;
    act_share->hook_ready = 1;
    while (GetTickCount() - start < ACT_KID_LIFE_MS) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        order = act_share->hook_order;
        if (order != 0) {
            break;
        }
        Sleep(20);
    }
    if (order == RSH_KID_GIVE && act_shell_hook != NULL) {
        act_share->hook_gone_answer = (DWORD) act_shell_hook(window, 0);
    }
    /* Ended holding type 3 unless told to give it up; the window is never shown or active. */
    ExitProcess(ACT_CODE | (0x300 + order));
}

static HANDLE rsh_kid_start(const char *tag)
{
    PROCESS_INFORMATION process;
    DWORD start;

    act_share->hook_ready = 0;
    act_share->hook_order = 0;
    act_share->hook_window = 0;
    act_share->hook_answer = 0;
    act_share->hook_gone_answer = 0;
    if (!probe_spawn_self(ACT_W_HOOK_KID, &process)) {
        probe_start("kid");
        probe_str("c", tag);
        probe_str("r", "nospawn");
        probe_end();
        return NULL;
    }
    CloseHandle(process.hThread);
    start = GetTickCount();
    while (!act_share->hook_ready && GetTickCount() - start < 4000) {
        rsh_pump(20);
    }
    act_kid_answer_line(tag, 3, act_share->hook_answer, (HWND) act_share->hook_window);
    return process.hProcess;
}

static void rsh_kid_end(const char *tag, HANDLE process, DWORD order)
{
    DWORD code;
    int killed = 0;

    act_share->hook_order = order;
    code = act_kid_wait(process, 3000, NULL, &killed);
    rsh_pump(ACT_SETTLE_MS);
    probe_start("kid");
    probe_str("c", tag);
    probe_str("end", order == RSH_KID_GIVE ? "gave" : "held");
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    if (order == RSH_KID_GIVE) {
        probe_s32("r0", (long) act_share->hook_gone_answer);
    }
    probe_end();
}

/* Program Manager's type 2, asked again: type 0 first. */
static void rsh_pm_type2(const char *tag)
{
    HWND manager = FindWindowA("Progman", NULL);

    if (manager == NULL) {
        probe_start("hkreg");
        probe_str("f", tag);
        probe_str("r", "nopm");
        probe_end();
        return;
    }
    act_register_line(tag, manager, 0);
    act_register_line(tag, manager, 2);
}

static void rsh_types_part(void)
{
    HANDLE kid;

    rsh_pm_type2("pm_a");
    kid = rsh_kid_start("k3a");
    rsh_pm_type2("pm_b");
    if (kid != NULL) {
        rsh_kid_end("k3a", kid, RSH_KID_TYPE3);
    }
    rsh_pm_type2("pm_c");
    kid = rsh_kid_start("k3b");
    if (kid != NULL) {
        rsh_kid_end("k3b", kid, RSH_KID_GIVE);
    }
    rsh_pm_type2("pm_d");
    act_register_line("g", rsh_g, 2);
    act_register_line("g", rsh_g, 0);
}

/*
 * Q95HOOK2's x3 again (r type 3 twice, r2 type 3, a child's type 3), where
 * no HSHELL_WINDOWCREATED came; then each registration dropped in turn, two
 * type-1 registrations of one window, and a single type 3.
 */
static void rsh_created_part(void)
{
    HANDLE kid;

    act_register_line("r", rsh_r, 3);
    act_register_line("r", rsh_r, 4);
    act_register_line("r", rsh_r, 3);
    act_register_line("r2", rsh_r2, 3);
    act_register_line("r", rsh_r, 4);
    kid = rsh_kid_start("k3x");
    act_register_line("r", rsh_r, 4);
    rsh_events("x3", 0);
    act_register_line("r", rsh_r, 0);
    rsh_events("x3r", 0);
    act_register_line("r2", rsh_r2, 0);
    rsh_events("x3g", 0);
    if (kid != NULL) {
        rsh_kid_end("k3x", kid, RSH_KID_GIVE);
    }
    act_register_line("r", rsh_r, 0);
    rsh_events("x0", 0);
    if (!act_late("t11")) {
        act_register_line("r", rsh_r, 1);
        act_register_line("r", rsh_r, 1);
        rsh_events("t11", 0);
        act_register_line("r", rsh_r, 0);
        act_register_line("r", rsh_r, 0);
    }
    if (!act_late("t3s")) {
        act_register_line("r", rsh_r, 3);
        rsh_events("t3s", 0);
        act_register_line("r", rsh_r, 3);
        rsh_events("t33", 0);
        act_register_line("r", rsh_r, 0);
        act_register_line("r", rsh_r, 0);
    }
}

/* A fresh window registered for type 2 alone: what a window made, shown, minimized, restored and
 * destroyed brings it. */
static void rsh_lone_part(void)
{
    HWND lone = CreateWindowA(ACT_RECV_CLASS, "Q100 g2", WS_OVERLAPPEDWINDOW, 20, 120, 120, 80,
                              NULL, NULL, act_instance, NULL);
    HWND previous = rsh_g;

    rsh_g = lone;
    act_register_line("g2", lone, 2);
    rsh_events("t2", 1);
    act_register_line("g2", lone, 0);
    rsh_print("t2off");
    rsh_g = previous;
    DestroyWindow(lone);
}

static void rsh_entry(void)
{
    HWND front;

    act_register(ACT_CLASS, act_plain_proc);
    act_register(ACT_RECV_CLASS, rsh_recv_proc);
    rsh_msg_shellhook = RegisterWindowMessageA("SHELLHOOK");
    rsh_msg_created = RegisterWindowMessageA("OTHERWINDOWCREATED");
    rsh_msg_destroyed = RegisterWindowMessageA("OTHERWINDOWDESTROYED");
    rsh_msg_activate = RegisterWindowMessageA("ACTIVATESHELLWINDOW");
    front = act_window("Q100 f", WS_OVERLAPPEDWINDOW, 380, 240, 220, 140);
    rsh_r = CreateWindowA(ACT_RECV_CLASS, "Q100 r", WS_OVERLAPPEDWINDOW, 20, 20, 120, 80, NULL,
                          NULL, act_instance, NULL);
    rsh_r2 = CreateWindowA(ACT_RECV_CLASS, "Q100 r2", WS_OVERLAPPEDWINDOW, 160, 20, 120, 80, NULL,
                           NULL, act_instance, NULL);
    rsh_g = CreateWindowA(ACT_RECV_CLASS, "Q100 g", WS_OVERLAPPEDWINDOW, 300, 20, 120, 80, NULL,
                          NULL, act_instance, NULL);
    act_name(front, 'f');
    act_name(rsh_r, 'r');
    act_name(rsh_r2, 'q');
    act_name(rsh_g, 'g');
    ShowWindow(front, SW_SHOWNORMAL);
    SetForegroundWindow(front);
    probe_in_park();
    rsh_pump(ACT_SETTLE_MS);
    probe_start("hkmsg");
    probe_u32("reg", (DWORD) (rsh_msg_shellhook >= 0xC000));
    probe_u32("fn", (DWORD) (act_shell_hook != NULL));
    probe_end();
    if (act_shell_hook != NULL && rsh_r != NULL && rsh_r2 != NULL && rsh_g != NULL) {
        act_hide_minimized();
        probe_phase("types");
        rsh_types_part();
        probe_phase("created");
        if (!act_late("created")) {
            rsh_created_part();
        }
        probe_phase("lone");
        if (!act_late("lone")) {
            rsh_lone_part();
        }
        probe_phase("tidy");
        act_register_line("r", rsh_r, 0);
        act_register_line("r2", rsh_r2, 0);
        act_metrics_back();
    }
    act_tidy_shell();
    DestroyWindow(rsh_g);
    DestroyWindow(rsh_r2);
    DestroyWindow(rsh_r);
    DestroyWindow(front);
    rsh_pump(ACT_DROP_MS);
}

/* ======================================================================================== */
/* Q100ARRG: ArrangeIconicWindows with one and two icons of ours                              */
/* ======================================================================================== */

static HWND arrg_icons[2];

static void arrg_icon_line(const char *tag, DWORD index)
{
    RECT rect;
    WINDOWPLACEMENT place;
    HWND window = arrg_icons[index];

    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    probe_zero(&place, sizeof(place));
    place.length = sizeof(place);
    GetWindowPlacement(window, &place);
    probe_start("aicw");
    probe_str("f", tag);
    probe_str("w", index == 0 ? "i1" : "i2");
    probe_rect("rc", &rect);
    probe_u32("i", (DWORD) (IsIconic(window) != 0));
    probe_u32("v", (DWORD) (IsWindowVisible(window) != 0));
    probe_point("min", place.ptMinPosition.x, place.ptMinPosition.y);
    probe_end();
}

static void arrg_pm_line(const char *tag, HWND manager)
{
    RECT rect;

    probe_start("pmw");
    probe_str("f", tag);
    probe_u32("found", (DWORD) (manager != NULL));
    if (manager != NULL) {
        GetWindowRect(manager, &rect);
        probe_rect("rc", &rect);
        probe_u32("i", (DWORD) (IsIconic(manager) != 0));
    }
    probe_end();
}

/* Program Manager's icon back where it was found, should the arrangement have moved it. */
static int arrg_pm_back(HWND manager, const RECT *before)
{
    RECT after;

    if (manager == NULL || !IsWindow(manager)) {
        return 1;
    }
    GetWindowRect(manager, &after);
    if (after.left == before->left && after.top == before->top) {
        return 1;
    }
    SetWindowPos(manager, NULL, before->left, before->top, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    GetWindowRect(manager, &after);
    return after.left == before->left && after.top == before->top;
}

static void arrg_count(const char *tag, DWORD ours, HWND manager, const RECT *before)
{
    char pre[12];
    UINT answer;
    DWORD error;
    DWORD index;
    int moved;
    RECT now;

    lstrcpyA(pre, tag);
    lstrcatA(pre, "pre");
    for (index = 0; index < ours; index++) {
        arrg_icon_line(pre, index);
    }
    arrg_pm_line(pre, manager);
    SetLastError(ACT_SENTINEL);
    answer = ArrangeIconicWindows(GetDesktopWindow());
    error = GetLastError();
    act_pump(ACT_SETTLE_MS);
    probe_start("aic");
    probe_str("f", tag);
    probe_u32("r", answer);
    act_error("err", error);
    probe_u32("ours", ours);
    probe_end();
    for (index = 0; index < ours; index++) {
        arrg_icon_line(tag, index);
    }
    arrg_pm_line(tag, manager);
    moved = 0;
    if (manager != NULL) {
        GetWindowRect(manager, &now);
        moved = now.left != before->left || now.top != before->top;
    }
    probe_start("restore");
    probe_str("what", "pmicon");
    probe_str("f", tag);
    probe_u32("moved", (DWORD) moved);
    probe_u32("restored", (DWORD) arrg_pm_back(manager, before));
    probe_end();
}

static void arrg_entry(void)
{
    HWND manager = FindWindowA("Progman", NULL);
    HWND front;
    RECT before;

    act_register(ACT_CLASS, act_plain_proc);
    front = act_window("Q100 a", WS_OVERLAPPEDWINDOW, 40, 60, 220, 140);
    ShowWindow(front, SW_SHOWNORMAL);
    SetForegroundWindow(front);
    probe_in_park();
    act_pump(ACT_SETTLE_MS);
    SetRect(&before, 0, 0, 0, 0);
    if (manager != NULL) {
        GetWindowRect(manager, &before);
    }
    probe_start("pm");
    probe_u32("found", (DWORD) (manager != NULL));
    probe_u32("icon", (DWORD) (manager != NULL && IsIconic(manager)));
    probe_rect("rc", &before);
    probe_end();
    act_hide_minimized();
    arrg_icons[0] = act_window("Q100 i1", WS_OVERLAPPEDWINDOW, 300, 60, 160, 100);
    arrg_icons[1] = act_window("Q100 i2", WS_OVERLAPPEDWINDOW, 320, 80, 160, 100);
    ShowWindow(arrg_icons[0], SW_SHOWNOACTIVATE);
    ShowWindow(arrg_icons[1], SW_SHOWNOACTIVATE);
    act_pump(ACT_SETTLE_MS);
    arrg_count("a0", 0, manager, &before);
    ShowWindow(arrg_icons[0], SW_SHOWMINNOACTIVE);
    act_pump(ACT_SETTLE_MS);
    arrg_count("a1", 1, manager, &before);
    ShowWindow(arrg_icons[1], SW_SHOWMINNOACTIVE);
    act_pump(ACT_SETTLE_MS);
    arrg_count("a2", 2, manager, &before);
    DestroyWindow(arrg_icons[1]);
    DestroyWindow(arrg_icons[0]);
    act_metrics_back();
    act_pump(ACT_SETTLE_MS);
    probe_start("restore");
    probe_str("what", "pmicon");
    probe_str("f", "end");
    probe_u32("restored", (DWORD) arrg_pm_back(manager, &before));
    probe_end();
    DestroyWindow(front);
    act_pump(ACT_DROP_MS);
}

/* ======================================================================================== */
/* The entry                                                                                  */
/* ======================================================================================== */

static void act_begin(const char *id)
{
    act_id = id;
    probe_begin(id);
    probe_in_init(id);
    probe_env("start");
}

void w95t_entry(void)
{
    char depth[8];

    probe_no_fault_box();
    act_instance = GetModuleHandleA(NULL);
    act_started = GetTickCount();
    act_main_tid = GetCurrentThreadId();
    if (probe_has_argument(ACT_W_PEER)) {
        act_peer();
    }
    if (probe_has_argument(ACT_W_MENU_KID)) {
        sysm_kid();
    }
    if (probe_has_argument(ACT_W_HOOK_KID)) {
        rsh_kid();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(ACT_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(ACT_CODE | 0xED);
    }
    SetEnvironmentVariableA(ACT_DEPTH, "1");
    act_bind();
    act_share = act_map();
    if (probe_has_argument(ACT_W_ACT)) {
        act_begin(ACT_ID);
    } else if (probe_has_argument(ACT_W_POP)) {
        act_begin(SYSM_ID);
    } else if (probe_has_argument(ACT_W_HOOK)) {
        act_begin(RSH_ID);
    } else if (probe_has_argument(ACT_W_ARRANGE)) {
        act_begin(ARRG_ID);
    } else {
        act_begin(ACT_ID);
        probe_start("mode");
        probe_str("r", "none");
        probe_end();
        probe_check(0, "mode");
        probe_env("end");
        probe_finish();
    }
    if (act_share == NULL) {
        probe_start("share");
        probe_str("r", "none");
        probe_end();
        probe_check(0, "share");
    } else if (probe_has_argument(ACT_W_ACT)) {
        act_entry();
    } else if (probe_has_argument(ACT_W_POP)) {
        sysm_entry();
    } else if (probe_has_argument(ACT_W_HOOK)) {
        rsh_entry();
    } else {
        arrg_entry();
    }
    probe_env("end");
    probe_finish();
}
