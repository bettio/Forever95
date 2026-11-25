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
 * Activation, the switching keys and the shell's roles past what Q83ACT and
 * Q84SWCH measured: each case answers a rule our window system still marks
 * PROVISIONAL. Ten entries share this program, each with its own trace:
 *
 *   Q95ACT2 (/act): who is activated when the active window a goes after the
 *     window active before it, p (a peer process's), can no longer take the
 *     activation. Each case activates r (the peer's other window), then p,
 *     then a; the peer destroys, hides, disables or minimizes p, or leaves it
 *     (the control); then a is destroyed, hidden, minimized or CloseWindow'd.
 *     Under a the stack is m (minimized), d (disabled), u (the peer's third
 *     window, never active), t (another thread's), s (this thread's), p and
 *     r, so that the next window in the stack, the next that could take the
 *     activation, this process's first, this thread's first and the window
 *     active before p each name a different window.
 *   Q95OWN (/owner): a going with only a tool window k of this program and
 *     the peer's u and r left, the window active before p gone too; an owned
 *     popup o, made active from s, hidden, minimized, CloseWindow'd or
 *     destroyed with o, t, a and s stacked so that its owner, the window
 *     active before it and the next in the stack differ; a window owning
 *     popups o and q, and h hidden beforehand, minimized and restored by
 *     SW_RESTORE, SC_RESTORE and OpenIcon (SW_PARENTCLOSING, SW_PARENTOPENING).
 *   Q95ACT3 (/act2): g answering WM_WINDOWPOSCHANGING with HWND_BOTTOM or
 *     SWP_NOZORDER (or not at all) as SetForegroundWindow activates it from
 *     below, and as the window activated after it goes; WM_POPUPSYSTEMMENU
 *     (0x0313, what Explorer sends a task button's window) posted to a
 *     normal, maximized, minimized, maximize-boxless, fixed-frame and
 *     captionless window; Alt+Space on a minimized one; WM_SYSCOMMAND
 *     SC_KEYMENU ' ' sent from the window's thread, posted, and sent to a
 *     window with no system menu; the classes #32771 and #32768. A menu is
 *     read from a timer its own loop dispatches, then ended by WM_CANCELMODE.
 *   Q95TYPES (/types): SHELL32's RegisterShellHook (#181) with types 6, 7, 8,
 *     0xFFFF and 0xFFFFFFFF, each asked by a child of its own (/q95kid 1)
 *     after type 5 and again after type 4, whose answers are known, so that an
 *     answer that means nothing shows as the one before it.
 *   Q95SWCH2 (/switch) and Q95SWCH3 (/many): Alt+Tab's box with 3, 4, 6, 7
 *     and 8, then 9, 12 and 15 windows in its list (this program's, TSTRUN's
 *     console and Program Manager's icon): its rectangle and a picture each
 *     (SWN03 to SWN15; SWN09B and SWN15B with the ninth chosen), Esc before
 *     Alt goes up, so that nothing switches; then (/many) Alt+Esc with a
 *     minimized, a disabled and a hidden window next under the active one.
 *     The keys come from a driver thread, as in Q84SWCH.
 *   Q95HOOK2 (/hook2): SHAppBarMessage answered by a Shell_TrayWnd of this
 *     process: cbSize 36, 37, 38, 39, 41, 44 and 0x100, and the RECT the tray
 *     finds at QUERYPOS, SETPOS and GETTASKBARPOS before it writes its own.
 *     Then a child (/q95kid 2) takes Program Manager's roles as Q84HOOK's did,
 *     with ARW_HIDE set: type 3 again for the same window, another and another
 *     process's (a grandchild, /q95kid 3), who hears what and who is told
 *     Ctrl+Esc; a type-2 window's messages, and a grandchild (/q95kid 7) that
 *     ends holding the activation meanwhile; HSHELL_TASKMAN's lParam with the
 *     pointer on a window and in the screen's corner; a window styled as
 *     Explorer's Progman, registered as type 2 and not, activated from below
 *     with ARW_HIDE off and on.
 *   Q95MINR (/minrect): with ARW_HIDE, HSHELL_GETMINRECT to a type-1 window
 *     of another thread and of another process (/q95kid 4) as this thread
 *     minimizes its window by ShowWindow, SetWindowPlacement, SC_MINIMIZE and
 *     CloseWindow, and as a third thread minimizes its own, each restored.
 *   Q95MSLP (/minsleep): the same with the other thread's listener asleep for
 *     5 s as this thread minimizes its window, timed, twice.
 *   Q95ARRG (/arrange): with ARW_HIDE, ArrangeIconicWindows on the desktop
 *     with none, 3, 4 and 6 of this program's windows iconic, beside Program
 *     Manager's icon; a child that ends by ExitProcess (/q95kid 5) and one
 *     ended by TerminateProcess (/q95kid 6) with two windows shown each, and
 *     what a type-1 window of this program hears.
 *
 * Lines carried over: "st" (GetForegroundWindow, GetActiveWindow, GetFocus by
 * name or class), "z" (the stack from the top: this probe's windows by
 * letter, "-" hidden, "_" minimized; T Shell_TrayWnd, P Progman, C tty, W
 * #32771, M #32768, K MSTaskSwWClass; "+n" other visible windows), "aw" (how
 * a window was left), "xm" (activation messages another thread or process
 * posted to the mailbox), "aa", "hkreg", "hka", "hkr", "hkn", "tmk", "mm",
 * "mmset", "sw", "swx", "swt", "fgk", "fgmiss", "shot", "shotw", "keyval",
 * "keysave", "keyrestore", "tmclose", "xmin", "exiter", "ab", "fkr", "fka",
 * "aic", "aicw", "peer", "peerend", "late" (Q84SWCH's three now carry "at",
 * the moment of the step). New ones: "case" and "pw" (a case's set-up and p's
 * state before a goes), "mc", "mw", "mh", "mi", "mtok" (a menu case, the menu
 * windows, the menu, its items, the tokens met), "cls" and "clw" (a class by
 * GetClassInfoA and by an existing window), "gw" (what g changed), "cnt" and
 * "cnto" (a switch step's list by this program's rule, the others in it),
 * "esc" (an Alt+Esc step's x), "fake", "fks" and "fkx" (the tray of this
 * process, the RECT it found, a copy past the structure), "kt" (a type
 * child's type), "g3" and "g3end" (the grandchild), "tml" and "tmp" (what
 * HSHELL_TASKMAN's lParam is; the pointer and what is under it), "pgw" (the
 * Progman-styled window), "lreg" (a listener's registration), "mr" and "sl"
 * (a minimize or restore, timed), "pmw" (Program Manager's icon), "kid",
 * "restore". A menu handle in a traced message is a token, 0x00A0nn01, nn
 * its order of first appearance in the case.
 *
 * State: ARW_HIDE is set without saving it and put back; Program Manager is
 * made the shell window again (type 0, then 2) after every entry that may have
 * taken it; HKCU\...\Taskman is kept and put back in case Task Manager starts;
 * each logs restored=1.
 *
 * Every process of this probe but the exiter hands the activation back before
 * it ends: Windows 95 tells the shell window to activate itself when a
 * process ends owning the active window, and Program Manager would leave its
 * icon; the exiter ends while a window of the hook child's is that shell
 * window. A
 * process that finds Q95DEPTH but no role word ends at once. Children never
 * write a line but the hook children, which write while their parent waits;
 * only a process's first thread writes lines, other threads keep what they
 * see in arrays the first one prints.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

/* ---- identity, modes and times ------------------------------------------------ */

#define Q95_ACT_ID "Q95ACT2"
#define Q95_OWN_ID "Q95OWN"
#define Q95_ACT3_ID "Q95ACT3"
#define Q95_TYPES_ID "Q95TYPES"
#define Q95_SWITCH_ID "Q95SWCH2"
#define Q95_MANY_ID "Q95SWCH3"
#define Q95_HOOK_ID "Q95HOOK2"
#define Q95_MINR_ID "Q95MINR"
#define Q95_MSLP_ID "Q95MSLP"
#define Q95_ARRANGE_ID "Q95ARRG"

/* "/act" is part of "/act2", so "/act2" is asked first. */
#define Q95_W_ACT "/act"
#define Q95_W_ACT2 "/act2"
#define Q95_W_OWNER "/owner"
#define Q95_W_TYPES "/types"
#define Q95_W_SWITCH "/switch"
#define Q95_W_MANY "/many"
#define Q95_W_HOOK2 "/hook2"
#define Q95_W_MINRECT "/minrect"
#define Q95_W_MINSLEEP "/minsleep"
#define Q95_W_ARRANGE "/arrange"
#define Q95_W_PEER "/q95peer"
#define Q95_W_KID "/q95kid"
#define Q95_W_TYPE "/q95type"
#define Q95_DEPTH "Q95DEPTH"
#define Q95_CODE 0x95000000UL

/* The children's roles, after /q95kid. */
#define Q95_KID_TYPES 1
#define Q95_KID_HOOK 2
#define Q95_KID_G3 3
#define Q95_KID_LISTEN 4
#define Q95_KID_EXIT 5
#define Q95_KID_KILLED 6
#define Q95_KID_EXITER 7

#define Q95_CLASS "W95T_Q95"
#define Q95_THREAD_CLASS "W95T_Q95T"
#define Q95_PEER_CLASS "W95T_Q95P"
#define Q95_CTL_CLASS "W95T_Q95C"
#define Q95_BOX_CLASS "W95T_Q95M"
#define Q95_KBOX_CLASS "W95T_Q95N"
#define Q95_RECV_CLASS "W95T_Q95R"
#define Q95_G3_CLASS "W95T_Q95G"
#define Q95_LISTEN_CLASS "W95T_Q95L"
#define Q95_PLAIN_CLASS "W95T_Q95Z"
#define Q95_SHOWN_CLASS "W95T_Q95K"
#define Q95_TRAY_CLASS "Shell_TrayWnd"
#define Q95_SWITCH_CLASS "#32771"
#define Q95_MENU_CLASS "#32768"
#define Q95_TASKMAN_CLASS "MSTaskSwWClass"
#define Q95_TASKMAN_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Taskman"

/* Private messages: the mailbox's, the peer's and the children's. */
#define Q95_MAIL (WM_USER + 0x190)
#define Q95_READY (WM_USER + 0x1B5)
#define Q95_DO (WM_USER + 0x1B6)
#define Q95_DONE (WM_USER + 0x1B7)
#define Q95_BYE (WM_USER + 0x1B8)
#define Q95_SYNC (WM_USER + 0x1B9)
#define Q95_KID_R (WM_USER + 0x1BA)
#define Q95_GMAIL (WM_USER + 0x1BB)
#define Q95_GMAIL2 (WM_USER + 0x1BC)
#define Q95_REG_READY (WM_USER + 0x1BD)
#define Q95_REG_GONE (WM_USER + 0x1BE)
#define Q95_SLEEP (WM_USER + 0x1C1)
#define Q95_UNREG (WM_USER + 0x1C2)
#define Q95_REREG (WM_USER + 0x1C3)
#define Q95_T3_DO (WM_USER + 0x1C4)
#define Q95_GO (WM_USER + 0x1C5)
#define Q95_AB_CALLBACK (WM_USER + 0x1C6)

/* The mailbox's mail: Q95_MAIL + 8 * source + kind. */
#define Q95_SRC_T 0
#define Q95_SRC_P 1
#define Q95_SRC_R 2
#define Q95_SRC_U 3
#define Q95_SOURCES 4
#define Q95_KINDS 5

#define Q95_NAMES 16
#define Q95_MAILS 64
#define Q95_TEXT 32
#define Q95_TOKENS 8
#define Q95_MENU_ITEMS 10
#define Q95_ARRIVALS 48
#define Q95_HOOK_NAMES 16
#define Q95_VALUES 16
#define Q95_OBS 24
#define Q95_GRABS 2
#define Q95_GRAB_WINDOWS 16
#define Q95_SWITCH_WINDOWS 13
#define Q95_ICONS 6
#define Q95_FAKES 4
#define Q95_ICONIC 6

#define Q95_MENU_TIMER 0x95
#define Q95_LIFE_TIMER 1

#define Q95_SETTLE_MS 150
#define Q95_STEP_MS 60
#define Q95_AFTER_MS 300
#define Q95_DROP_MS 100
#define Q95_PEER_WAIT_MS 6000
#define Q95_PEER_DO_MS 1500
#define Q95_PEER_LIFE_MS 45000
#define Q95_LATE_MS 27000
#define Q95_MENU_TICK_MS 350
#define Q95_MENU_PUMP_MS 900
#define Q95_WATCH_MS 4000
#define Q95_KEY_MS 120
#define Q95_SWITCH_MS 700
#define Q95_SWITCH_WATCH_MS 7000
#define Q95_ACK_MS 15000
#define Q95_DRIVER_LIMIT_MS 32000
#define Q95_TYPES_KID_MS 4000
#define Q95_HOOK_PUMP_MS 150
#define Q95_NO_TASKMAN_MS 1500
#define Q95_TASKMAN_GONE_MS 6000
#define Q95_KID_LATE_MS 22000
#define Q95_HOOK_KID_LIMIT_MS 40000
#define Q95_KID_READY_MS 4000
#define Q95_KID_LIFE_MS 30000
#define Q95_SLEEP_MS 5000
#define Q95_T3_WAIT_MS 8000

/* The 1994 headers predate these. */
#ifndef SPI_SETMINIMIZEDMETRICS
#define SPI_SETMINIMIZEDMETRICS 0x002C
#endif
#ifndef MF_DEFAULT
#define MF_DEFAULT 0x00001000L
#endif
#define Q95_IDI_WINLOGO MAKEINTRESOURCE(32517)
#define Q95_ARW_HIDE 0x0008
#define Q95_HSHELL_GETMINRECT 5
#define Q95_HSHELL_TASKMAN 7
#define Q95_WM_POPUPSYSTEMMENU 0x0313
#define Q95_MN_GETHMENU 0x01E1
#define Q95_ABM_QUERYPOS 2
#define Q95_ABM_SETPOS 3
#define Q95_ABM_GETSTATE 4
#define Q95_ABM_GETTASKBARPOS 5
#define Q95_ABE_RIGHT 2
#define Q95_FILL 0xA5

/* What the peer does to p, and what a case does to the window that goes. */
#define Q95_PA_NONE 0
#define Q95_PA_MAKE 1
#define Q95_PA_DESTROY 2
#define Q95_PA_HIDE 3
#define Q95_PA_DISABLE 4
#define Q95_PA_MINIMIZE 5

#define Q95_GO_DESTROY 0
#define Q95_GO_HIDE 1
#define Q95_GO_MINIMIZE 2
#define Q95_GO_CLOSE 3

typedef BOOL(WINAPI *Q95ShellHook)(HWND window, DWORD type);
typedef BOOL(WINAPI *Q95OpenIcon)(HWND window);
typedef WORD(WINAPI *Q95ClassWord)(HWND window, int index);
typedef int(WINAPI *Q95FormatName)(UINT format, LPSTR name, int size);
typedef UINT(WINAPI *Q95DefaultItem)(HMENU menu, UINT by_position, UINT flags);
typedef BOOL(WINAPI *Q95Unregister)(LPCSTR name, HINSTANCE instance);
typedef UINT(WINAPI *Q95AppBar)(DWORD message, void *data);
typedef LRESULT(WINAPI *Q95Smto)(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
                                 UINT flags, UINT timeout, LPDWORD result);

typedef struct Q95Name
{
    HWND window;
    char name;
} Q95Name;

typedef struct Q95Mail
{
    char from;
    UINT message;
    WPARAM wparam;
    LPARAM lparam;
} Q95Mail;

typedef struct Q95Arrival
{
    char kind;
    char to;
    HWND window;
    UINT message;
    WPARAM code;
    LPARAM lparam;
    DWORD at;
    WORD rect_window;
    short rect[4];
    int has_rect;
} Q95Arrival;

typedef struct Q95MenuItem
{
    UINT id;
    UINT state;
    RECT rect;
    int has_rect;
    char text[25];
} Q95MenuItem;

typedef struct Q95MenuRead
{
    int read;
    DWORD windows;
    RECT rect;
    DWORD own;
    DWORD token;
    int system;
    long count;
    long def_cmd;
    long def_pos;
    DWORD items;
    Q95MenuItem item[Q95_MENU_ITEMS];
    DWORD idles;
} Q95MenuRead;

typedef struct Q95Value
{
    char name[32];
    DWORD type;
    DWORD size;
    int kept;
    BYTE data[64];
} Q95Value;

/* ---- the state every mode shares ------------------------------------------------- */

static const char *q95_id = Q95_ACT_ID;
static HINSTANCE q95_instance;
static DWORD q95_started;
static DWORD q95_main_tid;
static int q95_tracing;
/* Q84SWCH's "s=" keys in the "st" and "z" lines, instead of Q83ACT's "c=" and "w=". */
static int q95_step_keys;
static HWND q95_box;

static Q95ShellHook q95_shell_hook;
static Q95OpenIcon q95_open_icon;
static Q95ClassWord q95_class_word;
static Q95FormatName q95_format_name;
static Q95DefaultItem q95_default_item;
static Q95Unregister q95_unregister;
static Q95AppBar q95_appbar;
static Q95Smto q95_smto;

static Q95Name q95_names[Q95_NAMES];
static DWORD q95_name_count;
static char q95_labels[Q95_NAMES][2];

static char q95_text[Q95_TEXT];
static char q95_line[100];

static Q95Mail q95_mails[Q95_MAILS];
static DWORD q95_mail_count;
static DWORD q95_mail_lost;

/* The windows the cases name: this thread's, the other thread's and the peer's. */
static HWND q95_a;
static HWND q95_s;
static HWND q95_t;
static HWND q95_d;
static HWND q95_m;
static HWND q95_k;
static HWND q95_o;
static HWND q95_q;
static HWND q95_h;
static HWND q95_x;
static HWND q95_p;
static HWND q95_r;
static HWND q95_u;
static HWND q95_peer_control;
static HANDLE q95_peer_process;
static DWORD q95_peer_tid;
static volatile DWORD q95_done_mark;

static DWORD q95_t_tid;
static HANDLE q95_t_thread;
static HANDLE q95_t_ready;

/* g, the window that answers WM_WINDOWPOSCHANGING (Q95ACT3), and the cases' b. */
static HWND q95_g;
static HWND q95_b;
static int q95_g_answer;
static int q95_g_armed;
static DWORD q95_g_changed;

/* The menu a case's timer read, and the menu handles it met, as tokens. */
static Q95MenuRead q95_menu;
static HMENU q95_menu_popup;
static int q95_menu_popup_system;
static HMENU q95_tokens[Q95_TOKENS];
static DWORD q95_token_count;
static HWND q95_menu_windows[4];
static DWORD q95_menu_window_count;

/* What the shell hooks' windows hear, and what the children told. */
static UINT q95_msg_shellhook;
static UINT q95_msg_created;
static UINT q95_msg_destroyed;
static UINT q95_msg_activate;
static Q95Arrival q95_arrivals[Q95_ARRIVALS];
static volatile LONG q95_arrival_count;
static DWORD q95_arrival_lost;
static DWORD q95_case_start;
static HWND q95_hook_handles[Q95_HOOK_NAMES];
static const char *q95_hook_labels[Q95_HOOK_NAMES];
static DWORD q95_hook_count;
static HWND q95_kid_windows[4];

static MINIMIZEDMETRICS q95_metrics_saved;
static int q95_metrics_known;

static Q95Value q95_values[Q95_VALUES];
static DWORD q95_value_count;
static int q95_key_existed;
static char q95_value_names[Q95_VALUES][32];

/* ---- helpers ---------------------------------------------------------------------- */

static void q95_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            /* The mailbox is never traced, so its own sends are not counted as D. */
            if (message.hwnd != NULL && message.hwnd == q95_box) {
                DispatchMessageA(&message);
            } else {
                probe_ms_dispatch(&message);
            }
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static int q95_too_late(const char *what, DWORD limit)
{
    if (GetTickCount() - q95_started < limit) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static int q95_ours(HWND window)
{
    DWORD pid = 0;

    if (window == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

static void q95_error_field(DWORD error)
{
    if (error == 0x9595) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static DWORD q95_get32(const BYTE *from)
{
    return (DWORD) from[0] | ((DWORD) from[1] << 8) | ((DWORD) from[2] << 16) |
           ((DWORD) from[3] << 24);
}

static void q95_put32(BYTE *at, DWORD value)
{
    at[0] = (BYTE) value;
    at[1] = (BYTE) (value >> 8);
    at[2] = (BYTE) (value >> 16);
    at[3] = (BYTE) (value >> 24);
}

/* Half seconds, rounded: Windows 95's GetTickCount moves in 55 ms steps. */
static DWORD q95_halves(DWORD ms)
{
    return (ms + 250) / 500;
}

static void q95_register(const char *name, WNDPROC proc, LPCSTR icon)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q95_instance;
    wc.hIcon = icon != NULL ? LoadIconA(NULL, icon) : NULL;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static HWND q95_window(const char *title, DWORD ex_style, DWORD style, long x, long y, long width,
                       long height, HWND owner)
{
    return CreateWindowExA(ex_style, Q95_CLASS, title, style, x, y, width, height, owner, NULL,
                           q95_instance, NULL);
}

static void q95_bind(void)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    HMODULE shell = LoadLibraryA("SHELL32.DLL");

    q95_open_icon = (Q95OpenIcon) GetProcAddress(user, "OpenIcon");
    q95_class_word = (Q95ClassWord) GetProcAddress(user, "GetClassWord");
    q95_format_name = (Q95FormatName) GetProcAddress(user, "GetClipboardFormatNameA");
    q95_default_item = (Q95DefaultItem) GetProcAddress(user, "GetMenuDefaultItem");
    q95_unregister = (Q95Unregister) GetProcAddress(user, "UnregisterClassA");
    q95_smto = (Q95Smto) GetProcAddress(user, "SendMessageTimeoutA");
    q95_shell_hook = shell != NULL ? (Q95ShellHook) GetProcAddress(shell, (LPCSTR) 181) : NULL;
    q95_appbar = shell != NULL ? (Q95AppBar) GetProcAddress(shell, "SHAppBarMessage") : NULL;
}

static void q95_bind_line(void)
{
    probe_start("bind");
    probe_u32("hook", (DWORD) (q95_shell_hook != NULL));
    probe_u32("oi", (DWORD) (q95_open_icon != NULL));
    probe_u32("cw", (DWORD) (q95_class_word != NULL));
    probe_u32("fmt", (DWORD) (q95_format_name != NULL));
    probe_u32("dfi", (DWORD) (q95_default_item != NULL));
    probe_u32("unr", (DWORD) (q95_unregister != NULL));
    probe_u32("ab", (DWORD) (q95_appbar != NULL));
    probe_u32("smto", (DWORD) (q95_smto != NULL));
    probe_end();
}

/* ---- names: one letter a window, for the stack lines and the traces ----------------- */

static void q95_name(HWND window, char name)
{
    DWORD index;

    if (window == NULL) {
        return;
    }
    for (index = 0; index < q95_name_count; index++) {
        if (q95_names[index].name == name) {
            q95_names[index].window = window;
            probe_name_window(window, q95_labels[index]);
            return;
        }
    }
    if (q95_name_count < Q95_NAMES) {
        q95_labels[q95_name_count][0] = name;
        q95_labels[q95_name_count][1] = '\0';
        q95_names[q95_name_count].window = window;
        q95_names[q95_name_count].name = name;
        probe_name_window(window, q95_labels[q95_name_count]);
        q95_name_count++;
    }
}

/* A name whose window is gone names nothing, here and in the trace writer. */
static void q95_unname(char name)
{
    DWORD index;

    for (index = 0; index < q95_name_count; index++) {
        if (q95_names[index].name == name) {
            q95_names[index].window = NULL;
        }
    }
    probe_forget_windows(0);
    for (index = 0; index < q95_name_count; index++) {
        if (q95_names[index].window != NULL) {
            probe_name_window(q95_names[index].window, q95_labels[index]);
        }
    }
}

static char q95_name_of(HWND window)
{
    DWORD index;

    if (window == NULL) {
        return '\0';
    }
    for (index = 0; index < q95_name_count; index++) {
        if (q95_names[index].window == window) {
            return q95_names[index].name;
        }
    }
    return '\0';
}

static void q95_class(HWND window, char *text, DWORD size)
{
    text[0] = '\0';
    if (window != NULL) {
        GetClassNameA(window, text, (int) size);
    }
}

/* The short token a well-known window of anyone else's gets in a stack line. */
static const char *q95_token_of(const char *class_name)
{
    if (lstrcmpA(class_name, "Shell_TrayWnd") == 0) {
        return "T";
    }
    if (lstrcmpA(class_name, "Progman") == 0) {
        return "P";
    }
    if (lstrcmpA(class_name, "tty") == 0) {
        return "C";
    }
    if (lstrcmpA(class_name, Q95_SWITCH_CLASS) == 0) {
        return "W";
    }
    if (lstrcmpA(class_name, Q95_MENU_CLASS) == 0) {
        return "M";
    }
    if (lstrcmpA(class_name, Q95_TASKMAN_CLASS) == 0) {
        return "K";
    }
    return NULL;
}

/* A window as text: its letter, else its class, else "null". */
static void q95_who_text(HWND window, char *text, DWORD size)
{
    char name = q95_name_of(window);

    if (window == NULL) {
        lstrcpyA(text, "null");
        return;
    }
    if (name != '\0') {
        text[0] = name;
        text[1] = '\0';
        return;
    }
    q95_class(window, text, size);
    if (text[0] == '\0') {
        lstrcpyA(text, "noclass");
    }
}

static void q95_who(const char *key, HWND window)
{
    q95_who_text(window, q95_text, sizeof(q95_text));
    probe_str(key, q95_text);
}

static void q95_put(char *line, DWORD *length, DWORD cap, const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0' && *length + 1 < cap; index++) {
        line[*length] = text[index];
        (*length)++;
    }
    line[*length] = '\0';
}

static void q95_put_number(char *line, DWORD *length, DWORD cap, DWORD value)
{
    char digits[12];
    char one[2];
    DWORD used = 0;

    do {
        digits[used++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0 && used < sizeof(digits));
    one[1] = '\0';
    while (used > 0) {
        one[0] = digits[--used];
        q95_put(line, length, cap, one);
    }
}

/* A long text in up to three fields of 24 characters, key0 to key2; "more=1" past them. */
static void q95_fields(const char *key, const char *text)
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

static void q95_tag_keys(const char *tag, const char *when)
{
    if (q95_step_keys) {
        probe_str("s", tag);
    } else {
        probe_str("c", tag);
        probe_str("w", when);
    }
}

/* The stack of top-level windows from the top, as in the header. */
static void q95_stack_line(const char *tag, const char *when)
{
    HWND window = GetTopWindow(NULL);
    DWORD length = 0;
    DWORD others = 0;
    DWORD guard = 0;
    char token[3];

    q95_line[0] = '\0';
    while (window != NULL && guard < 400) {
        char name = q95_name_of(window);
        const char *known = NULL;

        guard++;
        if (name == '\0' && IsWindowVisible(window)) {
            q95_class(window, q95_text, sizeof(q95_text));
            known = q95_token_of(q95_text);
            if (known == NULL) {
                others++;
            }
        }
        if (name != '\0' || known != NULL) {
            if (others != 0) {
                q95_put(q95_line, &length, sizeof(q95_line), "+");
                q95_put_number(q95_line, &length, sizeof(q95_line), others);
                q95_put(q95_line, &length, sizeof(q95_line), ".");
                others = 0;
            }
            token[0] = name != '\0' ? name : known[0];
            token[1] = '\0';
            token[2] = '\0';
            if (!IsWindowVisible(window)) {
                token[1] = '-';
            } else if (IsIconic(window)) {
                token[1] = '_';
            }
            q95_put(q95_line, &length, sizeof(q95_line), token);
            q95_put(q95_line, &length, sizeof(q95_line), ".");
        }
        window = GetWindow(window, GW_HWNDNEXT);
    }
    if (others != 0) {
        q95_put(q95_line, &length, sizeof(q95_line), "+");
        q95_put_number(q95_line, &length, sizeof(q95_line), others);
    } else if (length != 0) {
        length--;
        q95_line[length] = '\0';
    }
    probe_start("z");
    q95_tag_keys(tag, when);
    q95_fields("z", q95_line[0] != '\0' ? q95_line : "-");
    probe_end();
}

static void q95_state_line(const char *tag, const char *when)
{
    HWND front = GetForegroundWindow();
    HWND active = GetActiveWindow();
    HWND focus = GetFocus();

    probe_start("st");
    q95_tag_keys(tag, when);
    q95_who("fg", front);
    q95_who("act", active);
    q95_who("foc", focus);
    probe_end();
    q95_stack_line(tag, when);
}

/* How a window was left: Q83ACT's "aw" line, or "pw" for the peer's p before the action. */
static void q95_left_line(const char *tag, const char *line, char name, HWND window)
{
    RECT rect;
    char text[2];

    text[0] = name;
    text[1] = '\0';
    probe_start(line);
    probe_str("c", tag);
    probe_str("w", text);
    probe_u32("live", (DWORD) (window != NULL && IsWindow(window) != 0));
    if (window != NULL && IsWindow(window)) {
        GetWindowRect(window, &rect);
        probe_u32("vis", (DWORD) (IsWindowVisible(window) != 0));
        probe_u32("icon", (DWORD) (IsIconic(window) != 0));
        probe_u32("en", (DWORD) (IsWindowEnabled(window) != 0));
        probe_rect("rc", &rect);
    }
    probe_end();
}

static const char *q95_thread_name(DWORD thread)
{
    if (thread == 0) {
        return "0";
    }
    if (thread == q95_main_tid) {
        return "main";
    }
    if (thread == q95_t_tid) {
        return "t";
    }
    if (thread == q95_peer_tid) {
        return "p";
    }
    return "other";
}

/* ---- the mail other threads and processes post ------------------------------------- */

static const UINT q95_kinds[Q95_KINDS] = {WM_ACTIVATE, WM_NCACTIVATE, WM_ACTIVATEAPP, WM_SETFOCUS,
                                          WM_KILLFOCUS};
static const char q95_source_names[Q95_SOURCES] = {'t', 'p', 'r', 'u'};

static int q95_kind(UINT message)
{
    int index;

    for (index = 0; index < Q95_KINDS; index++) {
        if (q95_kinds[index] == message) {
            return index;
        }
    }
    return -1;
}

static void q95_mail_reset(void)
{
    q95_mail_count = 0;
    q95_mail_lost = 0;
}

static void q95_mail_lines(const char *tag)
{
    DWORD index;
    char from[2];

    q95_pump(0);
    for (index = 0; index < q95_mail_count; index++) {
        const Q95Mail *mail = &q95_mails[index];

        from[0] = mail->from;
        from[1] = '\0';
        probe_start("xm");
        probe_str("c", tag);
        probe_str("f", from);
        probe_u32("i", index);
        probe_str("m", probe_message_name(mail->message));
        switch (mail->message) {
            case WM_ACTIVATE:
                probe_hex("w", (DWORD) mail->wparam);
                probe_window("l", (HWND) mail->lparam);
                break;
            case WM_ACTIVATEAPP:
                probe_u32("w", (DWORD) mail->wparam);
                probe_str("l", q95_thread_name((DWORD) mail->lparam));
                break;
            case WM_SETFOCUS:
            case WM_KILLFOCUS:
                probe_window("w", (HWND) mail->wparam);
                break;
            default:
                probe_hex("w", (DWORD) mail->wparam);
                probe_hex("l", (DWORD) mail->lparam);
                break;
        }
        probe_end();
    }
    if (q95_mail_lost != 0) {
        probe_start("xmlost");
        probe_str("c", tag);
        probe_u32("n", q95_mail_lost);
        probe_end();
    }
    q95_mail_reset();
}

/* Another thread's or process's window posts its activation messages to the mailbox. */
static void q95_report(HWND box, UINT base, UINT message, WPARAM wparam, LPARAM lparam)
{
    int kind = q95_kind(message);

    if (kind >= 0 && box != NULL) {
        PostMessageA(box, base + (UINT) kind, wparam, lparam);
    }
}

/* ---- menu handles as tokens ----------------------------------------------------------- */

static void q95_tokens_reset(void)
{
    q95_token_count = 0;
}

static DWORD q95_token(HMENU menu)
{
    DWORD index;

    if (menu == NULL) {
        return 0;
    }
    for (index = 0; index < q95_token_count; index++) {
        if (q95_tokens[index] == menu) {
            return 0x00A00001UL | ((index + 1) << 8);
        }
    }
    if (q95_token_count < Q95_TOKENS) {
        q95_tokens[q95_token_count] = menu;
        q95_token_count++;
        return 0x00A00001UL | (q95_token_count << 8);
    }
    return 0x00A0FF01UL;
}

static WPARAM q95_token_w(UINT message, WPARAM wparam)
{
    if (message == WM_INITMENU || message == WM_INITMENUPOPUP) {
        return (WPARAM) q95_token((HMENU) wparam);
    }
    return wparam;
}

static LPARAM q95_token_l(UINT message, LPARAM lparam)
{
    if (message == WM_MENUSELECT || message == WM_MENUCHAR) {
        return (LPARAM) q95_token((HMENU) lparam);
    }
    return lparam;
}

/* ---- the minimized metrics -------------------------------------------------------------- */

static int q95_metrics_get(MINIMIZEDMETRICS *metrics)
{
    probe_zero(metrics, sizeof(*metrics));
    metrics->cbSize = sizeof(*metrics);
    return SystemParametersInfoA(SPI_GETMINIMIZEDMETRICS, sizeof(*metrics), metrics, 0) != 0;
}

static void q95_metrics_line(const char *when)
{
    MINIMIZEDMETRICS metrics;
    int answer = q95_metrics_get(&metrics);

    probe_start("mm");
    probe_str("w", when);
    probe_u32("r", (DWORD) answer);
    probe_s32("wd", (long) metrics.iWidth);
    probe_s32("h", (long) metrics.iHorzGap);
    probe_s32("v", (long) metrics.iVertGap);
    probe_hex("arr", (DWORD) metrics.iArrange);
    probe_u32("sm", (DWORD) GetSystemMetrics(SM_ARRANGE));
    probe_end();
}

/* Only iArrange changes; nothing is written to the registry or broadcast. */
static void q95_metrics_set(const char *when, int arrange)
{
    MINIMIZEDMETRICS metrics;
    BOOL answer;
    DWORD error;

    /* Field by field: a structure's copy would call memcpy, which a raw probe lacks. */
    metrics.cbSize = sizeof(metrics);
    metrics.iWidth = q95_metrics_saved.iWidth;
    metrics.iHorzGap = q95_metrics_saved.iHorzGap;
    metrics.iVertGap = q95_metrics_saved.iVertGap;
    metrics.iArrange = arrange;
    SetLastError(0x9595);
    answer = SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
    error = GetLastError();
    probe_start("mmset");
    probe_str("w", when);
    probe_hex("arr", (DWORD) arrange);
    probe_u32("r", (DWORD) (answer != 0));
    q95_error_field(error);
    probe_end();
}

static void q95_hide_minimized(void)
{
    q95_metrics_known = q95_metrics_get(&q95_metrics_saved);
    q95_metrics_line("start");
    if (q95_metrics_known) {
        q95_metrics_set("hide", q95_metrics_saved.iArrange | Q95_ARW_HIDE);
        q95_metrics_line("hide");
    }
}

/* The metrics as found, whatever happened meanwhile. */
static void q95_metrics_back(const char *when)
{
    MINIMIZEDMETRICS metrics;
    int same;

    if (q95_metrics_known && q95_metrics_get(&metrics) &&
        metrics.iArrange != q95_metrics_saved.iArrange) {
        q95_metrics_set(when, q95_metrics_saved.iArrange);
    }
    q95_metrics_line("end");
    same = q95_metrics_known && q95_metrics_get(&metrics) &&
           metrics.iArrange == q95_metrics_saved.iArrange;
    probe_start("restore");
    probe_str("what", "metrics");
    probe_u32("restored", (DWORD) same);
    probe_end();
}

/* ---- the Task Manager's key, which it writes as it ends --------------------------------- */

static void q95_key_value_line(const char *when, const Q95Value *value)
{
    probe_start("keyval");
    probe_str("when", when);
    probe_str("n", value->name);
    probe_u32("t", value->type);
    probe_u32("len", value->size);
    if (value->type == REG_DWORD && value->size == 4) {
        probe_hex("v", q95_get32(value->data));
    } else {
        probe_hex("crc", probe_crc32(0, value->data, value->size));
    }
    probe_end();
}

static DWORD q95_key_names(HKEY key)
{
    DWORD count = 0;
    DWORD index;

    for (index = 0; count < Q95_VALUES; index++) {
        DWORD size = sizeof(q95_value_names[0]);
        DWORD type = 0;

        if (RegEnumValueA(key, index, q95_value_names[count], &size, NULL, &type, NULL, NULL) !=
            ERROR_SUCCESS) {
            break;
        }
        count++;
    }
    return count;
}

static void q95_key_save(void)
{
    HKEY key;
    DWORD count;
    DWORD index;

    q95_value_count = 0;
    q95_key_existed =
        RegOpenKeyExA(HKEY_CURRENT_USER, Q95_TASKMAN_KEY, 0, KEY_ALL_ACCESS, &key) == ERROR_SUCCESS;
    if (q95_key_existed) {
        count = q95_key_names(key);
        for (index = 0; index < count; index++) {
            Q95Value *value = &q95_values[q95_value_count++];

            lstrcpyA(value->name, q95_value_names[index]);
            value->size = sizeof(value->data);
            value->kept = RegQueryValueExA(key, value->name, NULL, &value->type, value->data,
                                           &value->size) == ERROR_SUCCESS;
            if (value->kept) {
                q95_key_value_line("before", value);
            }
        }
        RegCloseKey(key);
    }
    probe_start("keysave");
    probe_u32("existed", (DWORD) q95_key_existed);
    probe_u32("n", q95_value_count);
    probe_end();
}

/* The key back as it was found: values it lacked go, the kept ones come back. */
static void q95_key_restore(void)
{
    static Q95Value now;
    HKEY key;
    DWORD count;
    DWORD index;
    DWORD saved;
    DWORD dropped = 0;
    DWORD written = 0;
    DWORD kept = 0;

    if (!q95_key_existed) {
        probe_start("keyrestore");
        probe_u32("existed", 0);
        probe_u32("deleted",
                  (DWORD) (RegDeleteKeyA(HKEY_CURRENT_USER, Q95_TASKMAN_KEY) == ERROR_SUCCESS));
        probe_u32("restored", 1);
        probe_end();
        return;
    }
    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q95_TASKMAN_KEY, 0, KEY_ALL_ACCESS, &key) !=
        ERROR_SUCCESS) {
        probe_start("keyrestore");
        probe_str("open", "fail");
        probe_u32("restored", 0);
        probe_end();
        return;
    }
    count = q95_key_names(key);
    for (index = 0; index < count; index++) {
        int found = 0;

        lstrcpyA(now.name, q95_value_names[index]);
        now.size = sizeof(now.data);
        now.type = 0;
        if (RegQueryValueExA(key, now.name, NULL, &now.type, now.data, &now.size) ==
            ERROR_SUCCESS) {
            q95_key_value_line("after", &now);
        }
        for (saved = 0; saved < q95_value_count; saved++) {
            if (lstrcmpiA(q95_values[saved].name, q95_value_names[index]) == 0) {
                found = 1;
            }
        }
        if (!found && RegDeleteValueA(key, q95_value_names[index]) == ERROR_SUCCESS) {
            dropped++;
        }
    }
    for (saved = 0; saved < q95_value_count; saved++) {
        Q95Value *value = &q95_values[saved];

        if (value->kept) {
            kept++;
            if (RegSetValueExA(key, value->name, 0, value->type, value->data, value->size) ==
                ERROR_SUCCESS) {
                written++;
            }
        }
    }
    RegCloseKey(key);
    probe_start("keyrestore");
    probe_u32("existed", 1);
    probe_u32("dropped", dropped);
    probe_u32("written", written);
    probe_u32("restored", (DWORD) (written == kept));
    probe_end();
}

/* WM_CLOSE, then the process waited for, pumping: its window may send to these. */
static void q95_taskman_close(HWND taskman, const char *tag)
{
    DWORD pid = 0;
    HANDLE process;
    DWORD start = GetTickCount();
    DWORD gone = 0;

    GetWindowThreadProcessId(taskman, &pid);
    process = OpenProcess(SYNCHRONIZE, FALSE, pid);
    PostMessageA(taskman, WM_CLOSE, 0, 0);
    while (GetTickCount() - start < Q95_TASKMAN_GONE_MS) {
        q95_pump(20);
        if (process != NULL) {
            if (WaitForSingleObject(process, 0) == WAIT_OBJECT_0) {
                gone = 1;
                break;
            }
        } else if (!IsWindow(taskman)) {
            q95_pump(300);
            gone = 1;
            break;
        }
    }
    if (process != NULL) {
        CloseHandle(process);
    }
    probe_start("tmclose");
    probe_str("s", tag);
    probe_u32("proc", (DWORD) (process != NULL));
    probe_u32("gone", gone);
    probe_u32("win", (DWORD) (IsWindow(taskman) != 0));
    probe_end();
}

/* ---- RegisterShellHook and what its windows hear ------------------------------------------ */

static void q95_shell_messages(void)
{
    q95_msg_shellhook = RegisterWindowMessageA("SHELLHOOK");
    q95_msg_created = RegisterWindowMessageA("OTHERWINDOWCREATED");
    q95_msg_destroyed = RegisterWindowMessageA("OTHERWINDOWDESTROYED");
    q95_msg_activate = RegisterWindowMessageA("ACTIVATESHELLWINDOW");
}

/* A label names one window at a time: a window made again under it takes it over. */
static void q95_hook_name(HWND window, const char *label)
{
    DWORD index;

    if (window == NULL) {
        return;
    }
    for (index = 0; index < q95_hook_count; index++) {
        if (lstrcmpA(q95_hook_labels[index], label) == 0) {
            q95_hook_handles[index] = window;
            return;
        }
    }
    if (q95_hook_count < Q95_HOOK_NAMES) {
        q95_hook_handles[q95_hook_count] = window;
        q95_hook_labels[q95_hook_count] = label;
        q95_hook_count++;
    }
}

/* The label of a window a shell hook named, as 16 bits: the probe's, then the system's. */
static const char *q95_hook_label(DWORD value)
{
    DWORD index;

    if (value == 0) {
        return "0";
    }
    if (HIWORD(value) != 0) {
        return "hi";
    }
    for (index = q95_hook_count; index > 0; index--) {
        if ((DWORD) q95_hook_handles[index - 1] == value) {
            return q95_hook_labels[index - 1];
        }
    }
    if ((DWORD) GetDesktopWindow() == value) {
        return "desk";
    }
    q95_class((HWND) value, q95_text, sizeof(q95_text));
    if (lstrcmpA(q95_text, "Progman") == 0) {
        return "pm";
    }
    if (lstrcmpA(q95_text, Q95_TASKMAN_CLASS) == 0) {
        return "tm";
    }
    if (lstrcmpA(q95_text, Q95_SWITCH_CLASS) == 0) {
        return "sw";
    }
    if (lstrcmpA(q95_text, Q95_MENU_CLASS) == 0) {
        return "mn";
    }
    if (lstrcmpA(q95_text, "tty") == 0) {
        return "con";
    }
    return IsWindow((HWND) value) ? "other" : "gone";
}

static void q95_message_label(const char *key, UINT message)
{
    if (message == q95_msg_shellhook) {
        probe_str(key, "sh");
    } else if (message == q95_msg_created) {
        probe_str(key, "owc");
    } else if (message == q95_msg_destroyed) {
        probe_str(key, "owd");
    } else if (message == q95_msg_activate) {
        probe_str(key, "asw");
    } else if (q95_format_name != NULL && q95_format_name(message, q95_text, 25) > 0) {
        probe_str(key, q95_text);
    } else {
        probe_hex(key, message);
    }
}

static void q95_arrivals_reset(void)
{
    q95_arrival_count = 0;
    q95_arrival_lost = 0;
    q95_case_start = GetTickCount();
}

/* An arrival kept by this process's first thread or by another of its threads. */
static Q95Arrival *q95_arrival_new(char to, char kind, UINT message, WPARAM code, LPARAM lparam)
{
    LONG index = q95_arrival_count;
    Q95Arrival *arrival;

    if (index >= Q95_ARRIVALS) {
        q95_arrival_lost++;
        return NULL;
    }
    arrival = &q95_arrivals[index];
    arrival->to = to;
    arrival->window = NULL;
    arrival->kind = kind;
    arrival->message = message;
    arrival->code = code;
    arrival->lparam = lparam;
    arrival->at = GetTickCount() - q95_case_start;
    arrival->has_rect = 0;
    arrival->rect_window = 0;
    /* The entry is whole before it is counted: the first thread may be reading the count. */
    q95_arrival_count = index + 1;
    return arrival;
}

/* HSHELL_GETMINRECT's lParam: a flat pointer to a window's 16-bit handle and a 16-bit RECT. */
static int q95_min_rect_block(UINT message, WPARAM code, LPARAM lparam)
{
    return message == q95_msg_shellhook && (code & 0x7FFF) == Q95_HSHELL_GETMINRECT &&
           lparam != 0 && !IsBadReadPtr((const void *) lparam, 12);
}

static void q95_arrival_rect(Q95Arrival *arrival, const WORD *words)
{
    if (arrival == NULL) {
        return;
    }
    arrival->has_rect = 1;
    arrival->rect_window = words[0];
    arrival->rect[0] = (short) words[2];
    arrival->rect[1] = (short) words[3];
    arrival->rect[2] = (short) words[4];
    arrival->rect[3] = (short) words[5];
}

static const char *q95_to_label(char to)
{
    switch (to) {
        case 'r':
            return "r";
        case 'q':
            return "r2";
        case 'g':
            return "g3";
        case '1':
            return "l1";
        case '2':
            return "l2";
        case '0':
            return "l0";
        default:
            return "-";
    }
}

static void q95_arrivals_print(const char *step)
{
    LONG count;
    LONG index;
    RECT rect;

    q95_pump(Q95_HOOK_PUMP_MS);
    count = q95_arrival_count;
    for (index = 0; index < count; index++) {
        const Q95Arrival *arrival = &q95_arrivals[index];
        char kind[2];

        kind[0] = arrival->kind;
        kind[1] = '\0';
        probe_start("hka");
        probe_str("s", step);
        if (arrival->to == 'w') {
            q95_who("to", arrival->window);
        } else {
            probe_str("to", q95_to_label(arrival->to));
        }
        probe_str("k", kind);
        q95_message_label("m", arrival->message);
        probe_hex("c", (DWORD) arrival->code);
        if (arrival->has_rect) {
            probe_str("l", "rect");
        } else {
            probe_str("l", q95_hook_label((DWORD) arrival->lparam));
        }
        probe_u32("ah", q95_halves(arrival->at));
        probe_end();
        if (arrival->has_rect) {
            rect.left = arrival->rect[0];
            rect.top = arrival->rect[1];
            rect.right = arrival->rect[2];
            rect.bottom = arrival->rect[3];
            probe_start("hkr");
            probe_str("s", step);
            probe_str("w", q95_hook_label(arrival->rect_window));
            probe_rect("rc", &rect);
            probe_end();
        }
    }
    probe_start("hkn");
    probe_str("s", step);
    probe_u32("n", (DWORD) count);
    probe_u32("lost", q95_arrival_lost);
    probe_end();
    q95_arrivals_reset();
}

static void q95_register_line(const char *tag, HWND window, DWORD type)
{
    BOOL answer;
    DWORD error;

    if (q95_shell_hook == NULL) {
        probe_start("hkreg");
        probe_str("f", tag);
        probe_str("r", "nofn");
        probe_end();
        return;
    }
    SetLastError(0x9595);
    answer = q95_shell_hook(window, type);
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
    q95_error_field(error);
    probe_end();
}

/* Program Manager made the shell window again: type 0, then type 2. */
static void q95_tidy_shell(void)
{
    HWND manager = FindWindowA("Progman", NULL);

    if (q95_shell_hook == NULL) {
        return;
    }
    if (manager != NULL) {
        q95_register_line("pm", manager, 0);
        q95_register_line("pm", manager, 2);
    } else {
        probe_start("hkreg");
        probe_str("f", "pm");
        probe_str("r", "absent");
        probe_end();
    }
    probe_start("restore");
    probe_str("what", "shell");
    probe_u32("restored", (DWORD) (manager != NULL));
    probe_end();
}

/* A dead window a killed child left registered, dropped one role a call. */
static void q95_drop_dead(HWND window)
{
    if (window != NULL && !IsWindow(window) && q95_shell_hook != NULL) {
        q95_register_line("deadr", window, 0);
        q95_register_line("deadr", window, 0);
    }
}

/* An event waited for with this thread's messages pumped: the other side may send to them. */
static void q95_wait_event(HANDLE event, DWORD limit_ms)
{
    DWORD start = GetTickCount();

    while (event != NULL && WaitForSingleObject(event, 20) != WAIT_OBJECT_0 &&
           GetTickCount() - start < limit_ms) {
        q95_pump(0);
    }
}

/* Waits for a child, pumping; past @p limit_ms it is ended, never owning the activation. */
static DWORD q95_wait_child(HANDLE process, DWORD limit_ms, HWND fallback, int *killed)
{
    DWORD start = GetTickCount();
    DWORD code = 0;

    *killed = 0;
    while (WaitForSingleObject(process, 20) != WAIT_OBJECT_0) {
        q95_pump(0);
        if (GetTickCount() - start >= limit_ms) {
            if (fallback != NULL) {
                SetForegroundWindow(fallback);
                q95_pump(50);
            }
            TerminateProcess(process, 0xDEAD);
            WaitForSingleObject(process, 2000);
            *killed = 1;
            break;
        }
    }
    GetExitCodeProcess(process, &code);
    return code;
}

/* ---- procedures ------------------------------------------------------------------------ */

static void q95_on_sync(DWORD step);

/* The window that is to answer WM_WINDOWPOSCHANGING asks for the bottom, or for no z move. */
static void q95_g_answer_pos(WINDOWPOS *pos)
{
    if ((pos->flags & SWP_NOZORDER) != 0) {
        return;
    }
    if (q95_g_answer == 1 && pos->hwndInsertAfter != HWND_BOTTOM) {
        pos->hwndInsertAfter = HWND_BOTTOM;
        q95_g_changed++;
    } else if (q95_g_answer == 2) {
        pos->flags |= SWP_NOZORDER;
        q95_g_changed++;
    }
}

static BOOL CALLBACK q95_menu_collect(HWND window, LPARAM parameter)
{
    char name[16];

    (void) parameter;
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (lstrcmpA(name, Q95_MENU_CLASS) == 0 && IsWindowVisible(window) &&
        q95_menu_window_count < 4) {
        q95_menu_windows[q95_menu_window_count] = window;
        q95_menu_window_count++;
    }
    return TRUE;
}

/*
 * The open menu, read from inside its own loop: its windows, its items'
 * states and places and its default item; then the loop is told to end.
 * Nothing is written here: the case prints it once the loop is over.
 */
static void q95_menu_read(HWND window)
{
    HMENU menu = q95_menu_popup;
    long count;
    long index;

    q95_menu.read = 1;
    q95_menu_window_count = 0;
    EnumWindows((WNDENUMPROC) q95_menu_collect, 0);
    q95_menu.windows = q95_menu_window_count;
    if (q95_menu_window_count != 0) {
        GetWindowRect(q95_menu_windows[0], &q95_menu.rect);
        q95_menu.own =
            (DWORD) (GetWindowThreadProcessId(q95_menu_windows[0], NULL) == GetCurrentThreadId());
        if (menu == NULL) {
            menu = (HMENU) SendMessageA(q95_menu_windows[0], Q95_MN_GETHMENU, 0, 0);
        }
    }
    q95_menu.token = q95_token(menu);
    q95_menu.system = q95_menu_popup_system;
    count = menu != NULL ? (long) GetMenuItemCount(menu) : -1;
    q95_menu.count = count;
    q95_menu.def_cmd = -2;
    q95_menu.def_pos = -2;
    if (menu != NULL && q95_default_item != NULL) {
        q95_menu.def_cmd = (long) q95_default_item(menu, FALSE, 0);
        q95_menu.def_pos = (long) q95_default_item(menu, TRUE, 0);
    }
    q95_menu.items = 0;
    for (index = 0; menu != NULL && index < count && index < Q95_MENU_ITEMS; index++) {
        Q95MenuItem *item = &q95_menu.item[index];
        char text[64];
        DWORD at;

        item->id = GetMenuItemID(menu, (int) index);
        item->state = GetMenuState(menu, (UINT) index, MF_BYPOSITION);
        item->has_rect = GetMenuItemRect(NULL, menu, (UINT) index, &item->rect) != 0;
        if (!item->has_rect) {
            item->has_rect = GetMenuItemRect(window, menu, (UINT) index, &item->rect) != 0;
        }
        probe_zero(text, sizeof(text));
        GetMenuStringA(menu, (UINT) index, text, sizeof(text) - 1, MF_BYPOSITION);
        /* A tab as '_', as SHOTS' shotmi lines show one. */
        for (at = 0; at < 24 && text[at] != '\0'; at++) {
            item->text[at] = text[at] == '\t' ? '_' : text[at];
        }
        item->text[at] = '\0';
        q95_menu.items++;
    }
    SendMessageA(window, WM_CANCELMODE, 0, 0);
}

static LRESULT CALLBACK q95_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    /* WM_ENTERIDLE comes as often as the loop waits, so it is counted, not traced. */
    int traced = q95_tracing && probe_quiet == 0 && message != WM_TIMER && message != 0x0118 &&
                 message != WM_ENTERIDLE;
    LRESULT result;

    if (message == WM_TIMER && wparam == Q95_MENU_TIMER) {
        KillTimer(window, Q95_MENU_TIMER);
        q95_menu_read(window);
        probe_ms_leave();
        return 0;
    }
    /*
     * A registered message's number differs from boot to boot: kept as an
     * arrival under its name instead of traced (a type-2 window hears them).
     */
    if (message >= 0xC000 && message <= 0xFFFF) {
        Q95Arrival *arrival = q95_arrival_new('w', kind, message, wparam, lparam);

        if (arrival != NULL) {
            arrival->window = window;
        }
        traced = 0;
    }
    if (message == WM_ENTERIDLE) {
        q95_menu.idles++;
    }
    if (message == WM_INITMENUPOPUP) {
        q95_menu_popup = (HMENU) wparam;
        q95_menu_popup_system = HIWORD(lparam) != 0;
    }
    if (traced) {
        probe_trace_x(kind, window, message, q95_token_w(message, wparam),
                      q95_token_l(message, lparam));
        if (message == WM_ACTIVATEAPP) {
            probe_start("aa");
            probe_str("l", q95_thread_name((DWORD) lparam));
            probe_end();
        }
    }
    /* Traced as Windows 95 sent it, then answered. */
    if (message == WM_WINDOWPOSCHANGING && window == q95_g && q95_g_armed && lparam != 0) {
        q95_g_answer_pos((WINDOWPOS *) lparam);
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

/* An arrival another process forwarded: the grandchild's (g) or the listener child's (2). */
static Q95Arrival *q95_pending_rect;

static void q95_forwarded(WPARAM flags, LPARAM lparam)
{
    char source = (char) ((DWORD) flags >> 24);
    int rect = ((DWORD) flags & 0x20000UL) != 0;
    Q95Arrival *arrival =
        q95_arrival_new(source, ((DWORD) flags & 0x10000UL) != 0 ? 'S' : 'D', q95_msg_shellhook,
                        (WPARAM) ((DWORD) flags & 0xFFFFUL), rect ? 0 : lparam);

    q95_pending_rect = NULL;
    if (arrival != NULL && rect) {
        arrival->has_rect = 1;
        arrival->rect_window = (WORD) lparam;
        q95_pending_rect = arrival;
    }
}

static HWND q95_kid_window;
static DWORD q95_kid_answer;
static int q95_kid_ready;
static DWORD q95_kid_gone_answer;
static int q95_kid_gone;

/* This thread's mailbox: other threads' and processes' reports, and the driver's checkpoints. */
static LRESULT CALLBACK q95_box_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message >= Q95_MAIL && message < Q95_MAIL + 8 * Q95_SOURCES) {
        DWORD source = (message - Q95_MAIL) / 8;
        DWORD kind = (message - Q95_MAIL) % 8;

        if (kind < Q95_KINDS && q95_mail_count < Q95_MAILS) {
            Q95Mail *mail = &q95_mails[q95_mail_count];

            mail->from = q95_source_names[source];
            mail->message = q95_kinds[kind];
            mail->wparam = wparam;
            mail->lparam = lparam;
            q95_mail_count++;
        } else {
            q95_mail_lost++;
        }
        return 0;
    }
    switch (message) {
        case Q95_READY:
            if (wparam == 'p') {
                q95_p = (HWND) lparam;
            } else if (wparam == 'r') {
                q95_r = (HWND) lparam;
            } else if (wparam == 'u') {
                q95_u = (HWND) lparam;
            } else if (wparam == 'c') {
                q95_peer_control = (HWND) lparam;
            }
            return 0;
        case Q95_DONE:
            q95_done_mark = (DWORD) wparam + 1;
            return 0;
        case Q95_SYNC:
            q95_on_sync((DWORD) wparam);
            return 0;
        case Q95_KID_R:
            q95_kid_windows[wparam & 3] = (HWND) lparam;
            return 0;
        case Q95_REG_READY:
            q95_kid_answer = (DWORD) wparam;
            q95_kid_window = (HWND) lparam;
            q95_kid_ready = 1;
            return 0;
        case Q95_REG_GONE:
            q95_kid_gone_answer = (DWORD) wparam;
            q95_kid_gone = 1;
            return 0;
        case Q95_GMAIL:
            q95_forwarded(wparam, lparam);
            return 0;
        case Q95_GMAIL2:
            if (q95_pending_rect != NULL) {
                q95_pending_rect->rect[0] = (short) LOWORD(wparam);
                q95_pending_rect->rect[1] = (short) HIWORD(wparam);
                q95_pending_rect->rect[2] = (short) LOWORD(lparam);
                q95_pending_rect->rect[3] = (short) HIWORD(lparam);
                q95_pending_rect = NULL;
            }
            return 0;
        default:
            break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static HWND q95_make_box(const char *class_name)
{
    return CreateWindowA(class_name, "Q95 box", WS_POPUP, 0, 0, 10, 10, NULL, NULL, q95_instance,
                         NULL);
}

/* The other thread's window: it posts its activation messages to the mailbox. */
static LRESULT CALLBACK q95_thread_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == Q95_BYE) {
        DestroyWindow(window);
        PostQuitMessage(0);
        return 0;
    }
    q95_report(q95_box, Q95_MAIL + 8 * Q95_SRC_T, message, wparam, lparam);
    return DefWindowProcA(window, message, wparam, lparam);
}

/* The receivers that are not r: Q95HOOK2's second (r2) and Q95ARRG's l0. */
static HWND q95_recv_second;
static HWND q95_recv_l0;

/* A shell hook's window on this process's first thread: what it hears, kept. */
static LRESULT CALLBACK q95_recv_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result = 0;

    if (message >= 0xC000 && message <= 0xFFFF) {
        char to = window == q95_recv_second ? 'q' : window == q95_recv_l0 ? '0' : 'r';
        int rect = q95_min_rect_block(message, wparam, lparam);
        Q95Arrival *arrival = q95_arrival_new(to, kind, message, wparam, rect ? 0 : lparam);

        if (rect) {
            q95_arrival_rect(arrival, (const WORD *) lparam);
        }
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_ms_leave();
    return result;
}

/* Another process's arrival sent on to @p box: two posts when it carries a rectangle. */
static void q95_forward(HWND box, char source, char kind, WPARAM code, LPARAM lparam, int rect)
{
    DWORD flags = ((DWORD) code & 0xFFFFUL) | (kind == 'S' ? 0x10000UL : 0) |
                  (rect ? 0x20000UL : 0) | ((DWORD) (BYTE) source << 24);

    if (box == NULL) {
        return;
    }
    if (rect) {
        const WORD *words = (const WORD *) lparam;

        PostMessageA(box, Q95_GMAIL, (WPARAM) flags, (LPARAM) words[0]);
        PostMessageA(box, Q95_GMAIL2, (WPARAM) MAKELONG(words[2], words[3]),
                     (LPARAM) MAKELONG(words[4], words[5]));
    } else {
        PostMessageA(box, Q95_GMAIL, (WPARAM) flags, lparam);
    }
}

/* ---- the peer: p and r, another process's windows ------------------------------------------ */

static HWND q95_peer_box;
static HWND q95_peer_p;
static HWND q95_peer_r;
static HWND q95_peer_u;

static LRESULT CALLBACK q95_peer_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    UINT base = window == q95_peer_r   ? Q95_MAIL + 8 * Q95_SRC_R
                : window == q95_peer_u ? Q95_MAIL + 8 * Q95_SRC_U
                                       : Q95_MAIL + 8 * Q95_SRC_P;

    q95_report(q95_peer_box, base, message, wparam, lparam);
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q95_peer_make_p(void)
{
    if (q95_peer_p != NULL && IsWindow(q95_peer_p)) {
        DestroyWindow(q95_peer_p);
    }
    q95_peer_p = CreateWindowA(Q95_PEER_CLASS, "Q95 p", WS_OVERLAPPEDWINDOW, 440, 20, 180, 120,
                               NULL, NULL, q95_instance, NULL);
    if (q95_peer_p != NULL) {
        ShowWindow(q95_peer_p, SW_SHOWNOACTIVATE);
    }
    PostMessageA(q95_peer_box, Q95_READY, 'p', (LPARAM) q95_peer_p);
}

static void q95_peer_quit(HWND control)
{
    KillTimer(control, Q95_LIFE_TIMER);
    if (q95_peer_p != NULL && IsWindow(q95_peer_p)) {
        DestroyWindow(q95_peer_p);
    }
    if (q95_peer_r != NULL && IsWindow(q95_peer_r)) {
        DestroyWindow(q95_peer_r);
    }
    if (q95_peer_u != NULL && IsWindow(q95_peer_u)) {
        DestroyWindow(q95_peer_u);
    }
    q95_peer_p = NULL;
    q95_peer_r = NULL;
    q95_peer_u = NULL;
    DestroyWindow(control);
    PostQuitMessage(0);
}

/* The peer's hidden window takes the parent's orders and says when each is done. */
static LRESULT CALLBACK q95_peer_control_proc(HWND window, UINT message, WPARAM wparam,
                                              LPARAM lparam)
{
    if (message == Q95_DO) {
        switch (wparam) {
            case Q95_PA_MAKE:
                q95_peer_make_p();
                break;
            case Q95_PA_DESTROY:
                if (q95_peer_p != NULL) {
                    DestroyWindow(q95_peer_p);
                }
                q95_peer_p = NULL;
                break;
            case Q95_PA_HIDE:
                ShowWindow(q95_peer_p, SW_HIDE);
                break;
            case Q95_PA_DISABLE:
                EnableWindow(q95_peer_p, FALSE);
                break;
            case Q95_PA_MINIMIZE:
                ShowWindow(q95_peer_p, SW_SHOWMINNOACTIVE);
                break;
            default:
                break;
        }
        PostMessageA(q95_peer_box, Q95_DONE, wparam, 0);
        return 0;
    }
    if (message == Q95_BYE || (message == WM_TIMER && wparam == Q95_LIFE_TIMER)) {
        q95_peer_quit(window);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/*
 * The peer: r, u and p, all shown without the activation; p is made again,
 * destroyed, hidden, disabled or minimized when the parent asks. It ends when
 * told, or after 45 s should the parent have died.
 */
static void q95_peer(void)
{
    HWND control;
    MSG message;

    q95_register(Q95_PEER_CLASS, q95_peer_proc, IDI_APPLICATION);
    q95_register(Q95_CTL_CLASS, q95_peer_control_proc, NULL);
    q95_peer_box = FindWindowA(Q95_BOX_CLASS, NULL);
    control = CreateWindowA(Q95_CTL_CLASS, "Q95 c", WS_POPUP, 0, 0, 10, 10, NULL, NULL,
                            q95_instance, NULL);
    if (control == NULL || q95_peer_box == NULL) {
        ExitProcess(Q95_CODE | 0xE1);
    }
    SetTimer(control, Q95_LIFE_TIMER, Q95_PEER_LIFE_MS, NULL);
    q95_peer_r = CreateWindowA(Q95_PEER_CLASS, "Q95 r", WS_OVERLAPPEDWINDOW, 440, 300, 180, 110,
                               NULL, NULL, q95_instance, NULL);
    if (q95_peer_r != NULL) {
        ShowWindow(q95_peer_r, SW_SHOWNOACTIVATE);
    }
    PostMessageA(q95_peer_box, Q95_READY, 'r', (LPARAM) q95_peer_r);
    q95_peer_u = CreateWindowA(Q95_PEER_CLASS, "Q95 u", WS_OVERLAPPEDWINDOW, 240, 300, 180, 100,
                               NULL, NULL, q95_instance, NULL);
    if (q95_peer_u != NULL) {
        ShowWindow(q95_peer_u, SW_SHOWNOACTIVATE);
    }
    PostMessageA(q95_peer_box, Q95_READY, 'u', (LPARAM) q95_peer_u);
    q95_peer_make_p();
    PostMessageA(q95_peer_box, Q95_READY, 'c', (LPARAM) control);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    ExitProcess(Q95_CODE | 0x01);
}

static void q95_peer_start(void)
{
    PROCESS_INFORMATION process;
    BOOL spawned;
    DWORD start;

    q95_p = NULL;
    q95_r = NULL;
    q95_u = NULL;
    q95_peer_control = NULL;
    q95_peer_process = NULL;
    spawned = probe_spawn_self(Q95_W_PEER, &process);
    start = GetTickCount();
    while (spawned &&
           (q95_p == NULL || q95_r == NULL || q95_u == NULL || q95_peer_control == NULL) &&
           GetTickCount() - start < Q95_PEER_WAIT_MS) {
        q95_pump(20);
    }
    probe_start("peer");
    probe_u32("spawned", (DWORD) (spawned != 0));
    probe_u32("ready", (DWORD) (q95_p != NULL && q95_r != NULL && q95_u != NULL &&
                                q95_peer_control != NULL));
    probe_end();
    if (spawned) {
        q95_peer_process = process.hProcess;
        CloseHandle(process.hThread);
    }
    if (q95_r != NULL) {
        q95_peer_tid = GetWindowThreadProcessId(q95_r, NULL);
        q95_name(q95_r, 'r');
    }
    q95_name(q95_u, 'u');
    if (q95_p != NULL) {
        q95_name(q95_p, 'p');
    }
}

/* An order to the peer, waited for; a new p is named again. */
static int q95_peer_do(DWORD action)
{
    DWORD start = GetTickCount();

    if (q95_peer_control == NULL) {
        return 0;
    }
    q95_done_mark = 0;
    PostMessageA(q95_peer_control, Q95_DO, action, 0);
    while (q95_done_mark != action + 1 && GetTickCount() - start < Q95_PEER_DO_MS) {
        q95_pump(10);
    }
    if (action == Q95_PA_MAKE) {
        q95_name(q95_p, 'p');
    } else if (action == Q95_PA_DESTROY) {
        q95_p = NULL;
        q95_unname('p');
    }
    if (q95_done_mark != action + 1) {
        probe_start("peerdo");
        probe_u32("a", action);
        probe_str("r", "late");
        probe_end();
        return 0;
    }
    return 1;
}

/* The peer goes only once neither of its windows is active: see the header. */
static void q95_peer_end(HWND fallback)
{
    DWORD code = 0;
    HWND front = GetForegroundWindow();
    int killed = 0;

    if (front != NULL && (front == q95_p || front == q95_r || front == q95_u) && fallback != NULL) {
        SetForegroundWindow(fallback);
        q95_pump(50);
    }
    if (q95_peer_control != NULL && IsWindow(q95_peer_control)) {
        PostMessageA(q95_peer_control, Q95_BYE, 0, 0);
    }
    if (q95_peer_process != NULL) {
        code = q95_wait_child(q95_peer_process, 5000, fallback, &killed);
        CloseHandle(q95_peer_process);
        q95_peer_process = NULL;
    }
    probe_start("peerend");
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
    q95_p = NULL;
    q95_r = NULL;
    q95_u = NULL;
    q95_peer_control = NULL;
    q95_unname('p');
    q95_unname('r');
    q95_unname('u');
}

/* ---- the other thread ------------------------------------------------------------------- */

static DWORD WINAPI q95_thread(LPVOID parameter)
{
    MSG message;

    (void) parameter;
    q95_t = CreateWindowA(Q95_THREAD_CLASS, "Q95 t", WS_OVERLAPPEDWINDOW, 240, 20, 200, 120, NULL,
                          NULL, q95_instance, NULL);
    if (q95_t != NULL) {
        ShowWindow(q95_t, SW_SHOWNOACTIVATE);
    }
    SetEvent(q95_t_ready);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return 0;
}

static void q95_thread_start(void)
{
    q95_t = NULL;
    q95_t_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    q95_t_thread = CreateThread(NULL, 0, q95_thread, NULL, 0, &q95_t_tid);
    if (q95_t_thread != NULL) {
        q95_wait_event(q95_t_ready, 5000);
    }
    q95_name(q95_t, 't');
}

static void q95_thread_end(void)
{
    DWORD start = GetTickCount();

    if (q95_t != NULL && IsWindow(q95_t)) {
        PostMessageA(q95_t, Q95_BYE, 0, 0);
    }
    if (q95_t_thread != NULL) {
        while (WaitForSingleObject(q95_t_thread, 20) != WAIT_OBJECT_0 &&
               GetTickCount() - start < 5000) {
            q95_pump(0);
        }
        CloseHandle(q95_t_thread);
        q95_t_thread = NULL;
    }
    if (q95_t_ready != NULL) {
        CloseHandle(q95_t_ready);
        q95_t_ready = NULL;
    }
    q95_t = NULL;
    q95_unname('t');
}

/* ---- listeners on other threads and in other processes ------------------------------------ */

/* Set in the listener child: there each arrival is sent on to the parent's mailbox. */
static HWND q95_listen_box;
static HANDLE q95_listen_event;
static volatile DWORD q95_listen_answer;
static HWND q95_l1;
static HANDLE q95_l1_thread;
static DWORD q95_l1_tid;
/* What a listener writes into HSHELL_GETMINRECT's rectangle, as a taskbar writes its button's. */
static short q95_listen_rect[4];

static LRESULT CALLBACK q95_listen_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message != 0 && message == q95_msg_shellhook) {
        int rect = q95_min_rect_block(message, wparam, lparam);
        char kind = InSendMessage() ? 'S' : 'D';

        if (q95_listen_box != NULL) {
            q95_forward(q95_listen_box, '2', kind, wparam, lparam, rect);
        } else {
            Q95Arrival *arrival = q95_arrival_new('1', kind, message, wparam, rect ? 0 : lparam);

            if (rect) {
                q95_arrival_rect(arrival, (const WORD *) lparam);
            }
        }
        if (rect) {
            WORD *words = (WORD *) lparam;

            words[2] = (WORD) q95_listen_rect[0];
            words[3] = (WORD) q95_listen_rect[1];
            words[4] = (WORD) q95_listen_rect[2];
            words[5] = (WORD) q95_listen_rect[3];
        }
        return 1;
    }
    switch (message) {
        case Q95_SLEEP:
            Sleep((DWORD) wparam);
            return 0;
        case Q95_UNREG:
        case Q95_REREG:
            q95_listen_answer =
                q95_shell_hook != NULL
                    ? (DWORD) q95_shell_hook(window, message == Q95_UNREG ? 0UL : 1UL)
                    : 0xFFFFFFFFUL;
            if (q95_listen_event != NULL) {
                SetEvent(q95_listen_event);
            }
            return 0;
        case Q95_BYE:
            if (q95_shell_hook != NULL) {
                q95_shell_hook(window, 0);
            }
            KillTimer(window, Q95_LIFE_TIMER);
            DestroyWindow(window);
            PostQuitMessage(0);
            return 0;
        case WM_TIMER:
            if (wparam == Q95_LIFE_TIMER) {
                PostMessageA(window, Q95_BYE, 0, 0);
                return 0;
            }
            break;
        default:
            break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q95_listen_rect_set(short left, short top, short right, short bottom)
{
    q95_listen_rect[0] = left;
    q95_listen_rect[1] = top;
    q95_listen_rect[2] = right;
    q95_listen_rect[3] = bottom;
}

/* The other thread's listener, l1: type 1, registered by its own thread. */
static DWORD WINAPI q95_l1_main(LPVOID parameter)
{
    MSG message;

    (void) parameter;
    q95_l1 = CreateWindowA(Q95_LISTEN_CLASS, "Q95 l1", WS_OVERLAPPEDWINDOW, 20, 20, 120, 80, NULL,
                           NULL, q95_instance, NULL);
    q95_listen_answer =
        q95_l1 != NULL && q95_shell_hook != NULL ? (DWORD) q95_shell_hook(q95_l1, 1) : 0xFFFFFFFFUL;
    SetEvent(q95_listen_event);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return 0;
}

/* The listener child, l2: type 1, registered here; it sends each arrival on. */
static void q95_kid_listen(void)
{
    HWND window;
    MSG message;
    DWORD answer;

    q95_bind();
    q95_shell_messages();
    q95_register(Q95_LISTEN_CLASS, q95_listen_proc, NULL);
    q95_listen_box = FindWindowA(Q95_BOX_CLASS, NULL);
    q95_listen_rect_set(300, 456, 460, 480);
    window = CreateWindowA(Q95_LISTEN_CLASS, "Q95 l2", WS_OVERLAPPEDWINDOW, 20, 120, 120, 80, NULL,
                           NULL, q95_instance, NULL);
    if (window == NULL || q95_listen_box == NULL) {
        ExitProcess(Q95_CODE | 0xE4);
    }
    SetTimer(window, Q95_LIFE_TIMER, Q95_KID_LIFE_MS, NULL);
    answer = q95_shell_hook != NULL ? (DWORD) q95_shell_hook(window, 1) : 0xFFFFFFFFUL;
    PostMessageA(q95_listen_box, Q95_REG_READY, (WPARAM) answer, (LPARAM) window);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    ExitProcess(Q95_CODE | 0x04);
}

/* ---- the third thread: a window that minimizes itself -------------------------------------- */

static HWND q95_w3;
static HANDLE q95_t3_thread;
static HANDLE q95_t3_done;
static volatile DWORD q95_t3_el;

static LRESULT CALLBACK q95_plain_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == Q95_T3_DO) {
        DWORD start = GetTickCount();

        ShowWindow(window, wparam == 1 ? SW_MINIMIZE : SW_RESTORE);
        q95_t3_el = GetTickCount() - start;
        SetEvent(q95_t3_done);
        return 0;
    }
    if (message == Q95_BYE) {
        DestroyWindow(window);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static DWORD WINAPI q95_t3_main(LPVOID parameter)
{
    MSG message;

    (void) parameter;
    q95_w3 = CreateWindowA(Q95_PLAIN_CLASS, "Q95 w3", WS_OVERLAPPEDWINDOW, 300, 120, 200, 120, NULL,
                           NULL, q95_instance, NULL);
    if (q95_w3 != NULL) {
        ShowWindow(q95_w3, SW_SHOWNOACTIVATE);
    }
    SetEvent(q95_t3_done);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return 0;
}

/* ---- the children that end with their windows shown (Q95ARRG) ----------------------------- */

static HWND q95_shown[2];

static LRESULT CALLBACK q95_shown_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == Q95_GO) {
        /* Both windows are still shown: that is the case. */
        ExitProcess(Q95_CODE | 0x05);
    }
    if (message == WM_TIMER && wparam == Q95_LIFE_TIMER) {
        KillTimer(window, Q95_LIFE_TIMER);
        if (q95_shown[1] != NULL) {
            DestroyWindow(q95_shown[1]);
        }
        if (q95_shown[0] != NULL) {
            DestroyWindow(q95_shown[0]);
        }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/*
 * Two windows shown without the activation, reported to the parent; ended by
 * Q95_GO through ExitProcess, or by the parent's TerminateProcess. Should
 * nobody end it, it destroys them after 30 s.
 */
static void q95_kid_shown(DWORD role)
{
    HWND box = FindWindowA(Q95_BOX_CLASS, NULL);
    MSG message;
    DWORD index;

    q95_register(Q95_SHOWN_CLASS, q95_shown_proc, IDI_APPLICATION);
    for (index = 0; index < 2; index++) {
        q95_shown[index] =
            CreateWindowA(Q95_SHOWN_CLASS, index == 0 ? "Q95 k1" : "Q95 k2", WS_OVERLAPPEDWINDOW,
                          380, 40 + 130 * (long) index, 200, 110, NULL, NULL, q95_instance, NULL);
        if (q95_shown[index] != NULL) {
            ShowWindow(q95_shown[index], SW_SHOWNOACTIVATE);
        }
    }
    if (box == NULL || q95_shown[0] == NULL || q95_shown[1] == NULL) {
        ExitProcess(Q95_CODE | 0xE5);
    }
    SetTimer(q95_shown[0], Q95_LIFE_TIMER, Q95_KID_LIFE_MS, NULL);
    PostMessageA(box, Q95_KID_R, 0, (LPARAM) q95_shown[0]);
    PostMessageA(box, Q95_KID_R, 1, (LPARAM) q95_shown[1]);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    ExitProcess(Q95_CODE | (role == Q95_KID_EXIT ? 0xE6UL : 0xE7UL));
}

/* ---- the grandchild of Q95HOOK2: a task list of another process ------------------------------ */

static HWND q95_g3_box;

static LRESULT CALLBACK q95_g3_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message != 0 && message == q95_msg_shellhook) {
        int rect = q95_min_rect_block(message, wparam, lparam);

        q95_forward(q95_g3_box, 'g', InSendMessage() ? 'S' : 'D', wparam, lparam, rect);
        return 1;
    }
    if (message == Q95_BYE || (message == WM_TIMER && wparam == Q95_LIFE_TIMER)) {
        DWORD answer = q95_shell_hook != NULL ? (DWORD) q95_shell_hook(window, 0) : 0xFFFFFFFFUL;

        KillTimer(window, Q95_LIFE_TIMER);
        PostMessageA(q95_g3_box, Q95_REG_GONE, (WPARAM) answer, 0);
        DestroyWindow(window);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* Registers its own hidden window as type 3 and sends every arrival on to the child. */
static void q95_kid_g3(void)
{
    HWND window;
    MSG message;
    DWORD answer;

    q95_bind();
    q95_shell_messages();
    q95_register(Q95_G3_CLASS, q95_g3_proc, NULL);
    q95_g3_box = FindWindowA(Q95_KBOX_CLASS, NULL);
    window = CreateWindowA(Q95_G3_CLASS, "Q95 g3", WS_OVERLAPPEDWINDOW, 20, 220, 120, 80, NULL,
                           NULL, q95_instance, NULL);
    if (window == NULL || q95_g3_box == NULL) {
        ExitProcess(Q95_CODE | 0xE3);
    }
    SetTimer(window, Q95_LIFE_TIMER, Q95_KID_LIFE_MS, NULL);
    answer = q95_shell_hook != NULL ? (DWORD) q95_shell_hook(window, 3) : 0xFFFFFFFFUL;
    PostMessageA(q95_g3_box, Q95_REG_READY, (WPARAM) answer, (LPARAM) window);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    ExitProcess(Q95_CODE | 0x03);
}

/*
 * Q84HOOK's exiter, now with ARW_HIDE: its window is made active and the
 * process ends holding it, with a window of the hook child's in Program
 * Manager's place, so that the shell window it tells is not Program Manager.
 */
static void q95_kid_exiter(void)
{
    HWND box = FindWindowA(Q95_KBOX_CLASS, NULL);
    HWND window;
    DWORD start;
    MSG message;

    q95_register(Q95_PLAIN_CLASS, DefWindowProcA, IDI_APPLICATION);
    window = CreateWindowA(Q95_PLAIN_CLASS, "Q95 e", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300, 200,
                           180, 110, NULL, NULL, q95_instance, NULL);
    if (window == NULL) {
        ExitProcess(Q95_CODE | 0xE7);
    }
    SetForegroundWindow(window);
    if (box != NULL) {
        PostMessageA(box, Q95_KID_R, 2, (LPARAM) window);
    }
    for (start = GetTickCount(); GetTickCount() - start < 500;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
    ExitProcess(Q95_CODE | (GetForegroundWindow() == window ? 0x07UL : 0x08UL));
}

/* ---- the fake tray of Q95HOOK2 --------------------------------------------------------------- */

typedef struct Q95Fake
{
    HWND from;
    DWORD kind;
    DWORD size;
    DWORD bytes;
    BYTE data[96];
    int seeded;
    DWORD seed[4];
} Q95Fake;

static Q95Fake q95_fakes[Q95_FAKES];
static DWORD q95_fake_count;
static DWORD q95_fake_answer;

/*
 * The tray's own class, in this process: it keeps what SHELL32 sends it, and
 * for the calls that bring a rectangle back reads the RECT it is pointed at
 * before writing its own there (Q85SHL2 wrote it unread).
 */
static LRESULT CALLBACK q95_fake_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_COPYDATA && lparam != 0) {
        const COPYDATASTRUCT *copy = (const COPYDATASTRUCT *) lparam;

        if (q95_fake_count < Q95_FAKES) {
            Q95Fake *fake = &q95_fakes[q95_fake_count];
            DWORD index;

            fake->from = (HWND) wparam;
            fake->kind = copy->dwData;
            fake->size = copy->cbData;
            fake->bytes = copy->cbData < 96 ? copy->cbData : 96;
            fake->seeded = 0;
            if (copy->lpData == NULL) {
                fake->bytes = 0;
            }
            for (index = 0; index < fake->bytes; index++) {
                fake->data[index] = ((const BYTE *) copy->lpData)[index];
            }
            q95_fake_count++;
            if (fake->kind == 0 && fake->bytes >= 44) {
                DWORD asked = q95_get32(fake->data + 36);
                BYTE *shared = (BYTE *) q95_get32(fake->data + 40);

                if (shared != NULL && !IsBadWritePtr(shared, 16) &&
                    (asked == Q95_ABM_QUERYPOS || asked == Q95_ABM_SETPOS ||
                     asked == Q95_ABM_GETTASKBARPOS)) {
                    for (index = 0; index < 4; index++) {
                        fake->seed[index] = q95_get32(shared + 4 * index);
                    }
                    fake->seeded = 1;
                    q95_put32(shared, 11);
                    q95_put32(shared + 4, 22);
                    q95_put32(shared + 8, 333);
                    q95_put32(shared + 12, 444);
                }
            }
        }
        return (LRESULT) q95_fake_answer;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* ---- the cases' shared steps --------------------------------------------------------------- */

static HWND q95_by_name(char name)
{
    switch (name) {
        case 'a':
            return q95_a;
        case 's':
            return q95_s;
        case 't':
            return q95_t;
        case 'd':
            return q95_d;
        case 'm':
            return q95_m;
        case 'k':
            return q95_k;
        case 'o':
            return q95_o;
        case 'q':
            return q95_q;
        case 'h':
            return q95_h;
        case 'x':
            return q95_x;
        case 'p':
            return q95_p;
        case 'r':
            return q95_r;
        case 'u':
            return q95_u;
        case 'g':
            return q95_g;
        case 'b':
            return q95_b;
        default:
            return NULL;
    }
}

/* Stacks the case's windows from the top, never activating one. */
static void q95_stack(const char *order)
{
    HWND previous = NULL;
    DWORD index;

    for (index = 0; order[index] != '\0'; index++) {
        HWND window = q95_by_name(order[index]);

        if (order[index] == '.' || window == NULL) {
            continue;
        }
        /* Owned windows stay where the order puts them, not dragged above their owner. */
        SetWindowPos(window, previous != NULL ? previous : HWND_TOP, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        previous = window;
    }
}

static const char *q95_pa_name(DWORD action)
{
    static const char *const names[] = {"none", "make", "destroy", "hide", "disable", "minimize"};

    return action < 6 ? names[action] : "?";
}

static const char *q95_go_name(int go)
{
    static const char *const names[] = {"destroy", "hide", "minimize", "close"};

    return go >= 0 && go < 4 ? names[go] : "?";
}

static void q95_go(int go, HWND window)
{
    switch (go) {
        case Q95_GO_DESTROY:
            DestroyWindow(window);
            break;
        case Q95_GO_HIDE:
            ShowWindow(window, SW_HIDE);
            break;
        case Q95_GO_MINIMIZE:
            ShowWindow(window, SW_MINIMIZE);
            break;
        default:
            CloseWindow(window);
            break;
    }
}

static void q95_case_line(const char *name, const char *pa, const char *go, char who,
                          const char *lay)
{
    char text[2];

    text[0] = who;
    text[1] = '\0';
    probe_start("case");
    probe_str("c", name);
    probe_str("pa", pa);
    probe_str("act", go);
    probe_str("who", text);
    probe_str("lay", lay);
    probe_end();
}

/* The traced part of a case: the action, then how everything was left. */
static void q95_traced_go(const char *name, int go, char who, HWND window)
{
    q95_mail_reset();
    probe_phase(name);
    q95_tracing = 1;
    q95_go(go, window);
    q95_pump(Q95_AFTER_MS);
    q95_tracing = 0;
    probe_phase("idle");
    q95_state_line(name, "post");
    q95_left_line(name, "aw", who, window);
    q95_mail_lines(name);
}

static void q95_drop(HWND *window, char name)
{
    if (*window != NULL && IsWindow(*window)) {
        DestroyWindow(*window);
    }
    *window = NULL;
    q95_unname(name);
}

static void q95_shared_classes(void)
{
    q95_register(Q95_CLASS, q95_proc, IDI_APPLICATION);
    q95_register(Q95_THREAD_CLASS, q95_thread_proc, IDI_APPLICATION);
    q95_register(Q95_BOX_CLASS, q95_box_proc, NULL);
    q95_box = q95_make_box(Q95_BOX_CLASS);
}

/* ---- Q95ACT2: who takes the activation when the window active before is gone ----------------- */

typedef struct Q95ActCase
{
    const char *name;
    DWORD p_action;
    int go;
} Q95ActCase;

/* The control first: p left as it is takes the activation back (Q83ACT's rule). */
static const Q95ActCase q95_act_cases[] = {
    {"p0_d", Q95_PA_NONE, Q95_GO_DESTROY},   {"pd_d", Q95_PA_DESTROY, Q95_GO_DESTROY},
    {"pd_h", Q95_PA_DESTROY, Q95_GO_HIDE},   {"pd_n", Q95_PA_DESTROY, Q95_GO_MINIMIZE},
    {"pd_c", Q95_PA_DESTROY, Q95_GO_CLOSE},  {"ph_d", Q95_PA_HIDE, Q95_GO_DESTROY},
    {"ph_h", Q95_PA_HIDE, Q95_GO_HIDE},      {"ph_n", Q95_PA_HIDE, Q95_GO_MINIMIZE},
    {"ph_c", Q95_PA_HIDE, Q95_GO_CLOSE},     {"px_d", Q95_PA_DISABLE, Q95_GO_DESTROY},
    {"px_h", Q95_PA_DISABLE, Q95_GO_HIDE},   {"px_n", Q95_PA_DISABLE, Q95_GO_MINIMIZE},
    {"px_c", Q95_PA_DISABLE, Q95_GO_CLOSE},  {"pn_d", Q95_PA_MINIMIZE, Q95_GO_DESTROY},
    {"pn_h", Q95_PA_MINIMIZE, Q95_GO_HIDE},  {"pn_n", Q95_PA_MINIMIZE, Q95_GO_MINIMIZE},
    {"pn_c", Q95_PA_MINIMIZE, Q95_GO_CLOSE},
};

static void q95_act_setup(void)
{
    q95_s = q95_window("Q95 s", 0, WS_OVERLAPPEDWINDOW, 20, 20, 200, 120, NULL);
    q95_d = q95_window("Q95 d", 0, WS_OVERLAPPEDWINDOW | WS_DISABLED, 20, 170, 200, 120, NULL);
    q95_m = q95_window("Q95 m", 0, WS_OVERLAPPEDWINDOW, 460, 170, 160, 100, NULL);
    q95_name(q95_s, 's');
    q95_name(q95_d, 'd');
    q95_name(q95_m, 'm');
    ShowWindow(q95_s, SW_SHOWNOACTIVATE);
    ShowWindow(q95_d, SW_SHOWNOACTIVATE);
    ShowWindow(q95_m, SW_SHOWMINNOACTIVE);
    q95_pump(Q95_SETTLE_MS);
    probe_start("setup");
    probe_set("s", q95_s);
    probe_set("t", q95_t);
    probe_set("d", q95_d);
    probe_set("m", q95_m);
    probe_set("p", q95_p);
    probe_set("r", q95_r);
    probe_set("u", q95_u);
    probe_end();
    q95_state_line("setup", "pre");
}

/*
 * One case: a fresh p from the peer; the activation goes r, p, a, so that p
 * is the window active before a and r the one before p; the stack is set;
 * the peer acts on p; then a goes, traced.
 */
static void q95_act_case(const Q95ActCase *one)
{
    static const char lay[] = "a.m.d.u.t.s.p.r";

    q95_tracing = 0;
    q95_peer_do(Q95_PA_MAKE);
    q95_a = q95_window("Q95 a", 0, WS_OVERLAPPEDWINDOW, 240, 170, 200, 120, NULL);
    q95_name(q95_a, 'a');
    if (q95_r != NULL) {
        SetForegroundWindow(q95_r);
        q95_pump(Q95_STEP_MS);
    }
    if (q95_p != NULL) {
        SetForegroundWindow(q95_p);
        q95_pump(Q95_STEP_MS);
    }
    ShowWindow(q95_a, SW_SHOWNOACTIVATE);
    SetForegroundWindow(q95_a);
    q95_pump(Q95_STEP_MS);
    q95_stack(lay);
    q95_pump(Q95_SETTLE_MS);
    q95_case_line(one->name, q95_pa_name(one->p_action), q95_go_name(one->go), 'a', lay);
    q95_state_line(one->name, "pre");
    if (one->p_action != Q95_PA_NONE) {
        q95_peer_do(one->p_action);
        q95_pump(Q95_DROP_MS);
    }
    q95_left_line(one->name, "pw", 'p', q95_p);
    q95_state_line(one->name, "mid");
    q95_traced_go(one->name, one->go, 'a', q95_a);
    q95_drop(&q95_a, 'a');
    q95_pump(Q95_DROP_MS);
}

static void q95_act_entry(void)
{
    DWORD index;

    q95_shared_classes();
    probe_phase("setup");
    q95_peer_start();
    q95_thread_start();
    q95_act_setup();
    for (index = 0; index < sizeof(q95_act_cases) / sizeof(q95_act_cases[0]); index++) {
        if (q95_too_late(q95_act_cases[index].name, Q95_LATE_MS)) {
            continue;
        }
        q95_act_case(&q95_act_cases[index]);
    }
    q95_peer_end(q95_s);
    q95_thread_end();
    q95_drop(&q95_m, 'm');
    q95_drop(&q95_d, 'd');
    q95_drop(&q95_s, 's');
    DestroyWindow(q95_box);
    q95_pump(Q95_DROP_MS);
}

/* ---- Q95OWN: a tool window alone, an owned popup, and the popups a restore shows ------------- */

/*
 * Only k (a tool window of this program) and the peer's u, p and r are left
 * beside a: x, the window active before p, is destroyed before the case, and
 * p is destroyed by the peer before a goes.
 */
static void q95_only_case(const char *name, int go)
{
    static const char lay[] = "a.k.u.p.r";

    q95_tracing = 0;
    q95_peer_do(Q95_PA_MAKE);
    q95_x = q95_window("Q95 x", 0, WS_OVERLAPPEDWINDOW, 60, 200, 160, 100, NULL);
    q95_name(q95_x, 'x');
    ShowWindow(q95_x, SW_SHOWNORMAL);
    SetForegroundWindow(q95_x);
    q95_pump(Q95_STEP_MS);
    if (q95_p != NULL) {
        SetForegroundWindow(q95_p);
        q95_pump(Q95_STEP_MS);
    }
    q95_a = q95_window("Q95 a", 0, WS_OVERLAPPEDWINDOW, 240, 170, 200, 120, NULL);
    q95_name(q95_a, 'a');
    ShowWindow(q95_a, SW_SHOWNOACTIVATE);
    SetForegroundWindow(q95_a);
    q95_pump(Q95_STEP_MS);
    q95_drop(&q95_x, 'x');
    q95_stack(lay);
    q95_pump(Q95_SETTLE_MS);
    q95_case_line(name, "destroy", q95_go_name(go), 'a', lay);
    q95_state_line(name, "pre");
    q95_peer_do(Q95_PA_DESTROY);
    q95_pump(Q95_DROP_MS);
    q95_state_line(name, "mid");
    q95_traced_go(name, go, 'a', q95_a);
    q95_drop(&q95_a, 'a');
    q95_pump(Q95_DROP_MS);
}

/*
 * The popup o, owned by a, is made active from s: its owner a, the window
 * active before it (s) and the next window in the stack (t) differ.
 */
static void q95_owner_case(const char *name, int go)
{
    static const char lay[] = "o.t.a.s";

    q95_tracing = 0;
    q95_a = q95_window("Q95 a", 0, WS_OVERLAPPEDWINDOW, 240, 170, 200, 120, NULL);
    q95_name(q95_a, 'a');
    ShowWindow(q95_a, SW_SHOWNOACTIVATE);
    SetForegroundWindow(q95_s);
    q95_pump(Q95_STEP_MS);
    q95_o = q95_window("Q95 o", 0, WS_POPUP | WS_CAPTION | WS_SYSMENU, 300, 210, 150, 90, q95_a);
    q95_name(q95_o, 'o');
    ShowWindow(q95_o, SW_SHOWNORMAL);
    SetForegroundWindow(q95_o);
    q95_pump(Q95_STEP_MS);
    q95_stack(lay);
    q95_pump(Q95_SETTLE_MS);
    q95_case_line(name, "none", q95_go_name(go), 'o', lay);
    q95_state_line(name, "pre");
    q95_traced_go(name, go, 'o', q95_o);
    q95_drop(&q95_o, 'o');
    q95_drop(&q95_a, 'a');
    q95_pump(Q95_DROP_MS);
}

#define Q95_RE_SHOW 0
#define Q95_RE_SYSCOMMAND 1
#define Q95_RE_OPENICON 2

static const char *q95_reopen_name(int how)
{
    static const char *const names[] = {"sw_restore", "sc_restore", "openicon"};

    return how >= 0 && how < 3 ? names[how] : "?";
}

static void q95_owned_lines(const char *tag)
{
    q95_left_line(tag, "aw", 'a', q95_a);
    q95_left_line(tag, "aw", 'o', q95_o);
    q95_left_line(tag, "aw", 'q', q95_q);
    q95_left_line(tag, "aw", 'h', q95_h);
}

/*
 * a owns o and q, shown, and h, shown and hidden again before a is minimized:
 * who hears SW_PARENTCLOSING as a is minimized, and SW_PARENTOPENING as it is
 * restored one of three ways, in what order, and which popups show again.
 */
static void q95_reopen_case(const char *name, const char *min_phase, const char *res_phase, int how)
{
    static const char lay[] = "o.q.h.a";

    q95_tracing = 0;
    if (how == Q95_RE_OPENICON && q95_open_icon == NULL) {
        probe_start("case");
        probe_str("c", name);
        probe_str("missing", "OpenIcon");
        probe_end();
        return;
    }
    q95_a = q95_window("Q95 a", 0, WS_OVERLAPPEDWINDOW, 240, 170, 200, 120, NULL);
    q95_name(q95_a, 'a');
    ShowWindow(q95_a, SW_SHOWNORMAL);
    SetForegroundWindow(q95_a);
    q95_o = q95_window("Q95 o", 0, WS_POPUP | WS_CAPTION | WS_SYSMENU, 300, 210, 150, 90, q95_a);
    q95_q = q95_window("Q95 q", 0, WS_POPUP | WS_CAPTION | WS_SYSMENU, 330, 240, 150, 90, q95_a);
    q95_h = q95_window("Q95 h", 0, WS_POPUP | WS_CAPTION | WS_SYSMENU, 360, 270, 150, 90, q95_a);
    q95_name(q95_o, 'o');
    q95_name(q95_q, 'q');
    q95_name(q95_h, 'h');
    ShowWindow(q95_o, SW_SHOWNA);
    ShowWindow(q95_q, SW_SHOWNA);
    ShowWindow(q95_h, SW_SHOWNA);
    ShowWindow(q95_h, SW_HIDE);
    q95_stack(lay);
    q95_pump(Q95_SETTLE_MS);
    q95_case_line(name, "none", q95_reopen_name(how), 'a', lay);
    q95_state_line(name, "pre");

    q95_mail_reset();
    probe_phase(min_phase);
    q95_tracing = 1;
    ShowWindow(q95_a, SW_MINIMIZE);
    q95_pump(Q95_AFTER_MS);
    q95_tracing = 0;
    probe_phase("idle");
    q95_state_line(min_phase, "post");
    q95_owned_lines(min_phase);
    q95_mail_lines(min_phase);

    probe_phase(res_phase);
    q95_tracing = 1;
    switch (how) {
        case Q95_RE_SHOW:
            ShowWindow(q95_a, SW_RESTORE);
            break;
        case Q95_RE_SYSCOMMAND:
            SendMessageA(q95_a, WM_SYSCOMMAND, SC_RESTORE, 0);
            break;
        default:
            q95_open_icon(q95_a);
            break;
    }
    q95_pump(Q95_AFTER_MS);
    q95_tracing = 0;
    probe_phase("idle");
    q95_state_line(res_phase, "post");
    q95_owned_lines(res_phase);
    q95_mail_lines(res_phase);

    q95_drop(&q95_h, 'h');
    q95_drop(&q95_q, 'q');
    q95_drop(&q95_o, 'o');
    q95_drop(&q95_a, 'a');
    q95_pump(Q95_DROP_MS);
}

static void q95_owner_entry(void)
{
    q95_shared_classes();
    probe_phase("setup");
    q95_k =
        CreateWindowExA(WS_EX_TOOLWINDOW, Q95_CLASS, "Q95 k", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                        20, 300, 200, 100, NULL, NULL, q95_instance, NULL);
    q95_name(q95_k, 'k');
    ShowWindow(q95_k, SW_SHOWNOACTIVATE);
    q95_peer_start();
    if (!q95_too_late("o_d", Q95_LATE_MS)) {
        q95_only_case("o_d", Q95_GO_DESTROY);
    }
    if (!q95_too_late("o_n", Q95_LATE_MS)) {
        q95_only_case("o_n", Q95_GO_MINIMIZE);
    }
    if (!q95_too_late("o_h", Q95_LATE_MS)) {
        q95_only_case("o_h", Q95_GO_HIDE);
    }
    q95_peer_end(q95_k);

    q95_thread_start();
    q95_s = q95_window("Q95 s", 0, WS_OVERLAPPEDWINDOW, 20, 20, 200, 120, NULL);
    q95_name(q95_s, 's');
    ShowWindow(q95_s, SW_SHOWNOACTIVATE);
    q95_pump(Q95_SETTLE_MS);
    probe_start("setup");
    probe_set("s", q95_s);
    probe_set("t", q95_t);
    probe_set("k", q95_k);
    probe_end();
    if (!q95_too_late("w_h", Q95_LATE_MS)) {
        q95_owner_case("w_h", Q95_GO_HIDE);
    }
    if (!q95_too_late("w_n", Q95_LATE_MS)) {
        q95_owner_case("w_n", Q95_GO_MINIMIZE);
    }
    if (!q95_too_late("w_c", Q95_LATE_MS)) {
        q95_owner_case("w_c", Q95_GO_CLOSE);
    }
    if (!q95_too_late("w_d", Q95_LATE_MS)) {
        q95_owner_case("w_d", Q95_GO_DESTROY);
    }
    if (!q95_too_late("r_sw", Q95_LATE_MS)) {
        q95_reopen_case("r_sw", "rswm", "rswr", Q95_RE_SHOW);
    }
    if (!q95_too_late("r_sc", Q95_LATE_MS)) {
        q95_reopen_case("r_sc", "rscm", "rscr", Q95_RE_SYSCOMMAND);
    }
    if (!q95_too_late("r_oi", Q95_LATE_MS)) {
        q95_reopen_case("r_oi", "roim", "roir", Q95_RE_OPENICON);
    }
    q95_thread_end();
    q95_drop(&q95_s, 's');
    q95_drop(&q95_k, 'k');
    DestroyWindow(q95_box);
    q95_pump(Q95_DROP_MS);
}

/* ---- Q95ACT3: answers to WM_WINDOWPOSCHANGING, the system menu's ways in, two classes -------- */

#define Q95_G_BY_FOREGROUND 0
#define Q95_G_BY_FALLBACK 1

typedef struct Q95GCase
{
    const char *name;
    int answer;
    int how;
} Q95GCase;

static const Q95GCase q95_g_cases[] = {
    {"g0_f", 0, Q95_G_BY_FOREGROUND}, {"gb_f", 1, Q95_G_BY_FOREGROUND},
    {"gz_f", 2, Q95_G_BY_FOREGROUND}, {"g0_h", 0, Q95_G_BY_FALLBACK},
    {"gb_h", 1, Q95_G_BY_FALLBACK},   {"gz_h", 2, Q95_G_BY_FALLBACK},
};

static void q95_make_b(void)
{
    q95_b = q95_window("Q95 b", 0, WS_OVERLAPPEDWINDOW, 120, 100, 200, 120, NULL);
    q95_name(q95_b, 'b');
    ShowWindow(q95_b, SW_SHOWNOACTIVATE);
}

/*
 * g lies under s and b and is activated from there: by SetForegroundWindow,
 * or as b, activated after it, is destroyed. It answers only while armed, so
 * that the set-up's own placements are not refused.
 */
static void q95_g_case(const Q95GCase *one)
{
    static const char *const answers[] = {"none", "bottom", "nozorder"};

    q95_tracing = 0;
    q95_g = q95_window("Q95 g", 0, WS_OVERLAPPEDWINDOW, 60, 60, 200, 120, NULL);
    q95_name(q95_g, 'g');
    ShowWindow(q95_g, SW_SHOWNOACTIVATE);
    q95_g_answer = one->answer;
    q95_g_armed = 0;
    if (one->how == Q95_G_BY_FOREGROUND) {
        SetForegroundWindow(q95_s);
        q95_pump(Q95_STEP_MS);
        q95_stack("s.b.g");
    } else {
        q95_g_armed = 1;
        SetForegroundWindow(q95_g);
        q95_pump(Q95_STEP_MS);
        SetForegroundWindow(q95_b);
        q95_pump(Q95_STEP_MS);
        q95_g_armed = 0;
        q95_stack("b.s.g");
    }
    q95_pump(Q95_SETTLE_MS);
    probe_start("case");
    probe_str("c", one->name);
    probe_str("ans", answers[one->answer]);
    probe_str("act", one->how == Q95_G_BY_FOREGROUND ? "setfg" : "destroy_b");
    probe_end();
    q95_state_line(one->name, "pre");
    q95_g_changed = 0;
    q95_mail_reset();
    probe_phase(one->name);
    q95_g_armed = 1;
    q95_tracing = 1;
    if (one->how == Q95_G_BY_FOREGROUND) {
        SetForegroundWindow(q95_g);
    } else {
        DestroyWindow(q95_b);
    }
    q95_pump(Q95_AFTER_MS);
    q95_tracing = 0;
    q95_g_armed = 0;
    probe_phase("idle");
    q95_state_line(one->name, "post");
    probe_start("gw");
    probe_str("c", one->name);
    probe_u32("chg", q95_g_changed);
    probe_u32("act", (DWORD) (GetForegroundWindow() == q95_g));
    probe_end();
    q95_g_answer = 0;
    q95_drop(&q95_g, 'g');
    if (one->how == Q95_G_BY_FALLBACK) {
        q95_unname('b');
        q95_make_b();
    }
    q95_pump(Q95_DROP_MS);
}

/* How a menu case opens its menu. */
#define Q95_MENU_POPUP 0
#define Q95_MENU_ALTSPACE 1
#define Q95_MENU_SEND 2
#define Q95_MENU_POST 3

#define Q95_SHOW_NORMAL 0
#define Q95_SHOW_MAX 1
#define Q95_SHOW_MIN 2

typedef struct Q95MenuCase
{
    const char *name;
    DWORD style;
    int show;
    int how;
} Q95MenuCase;

static const Q95MenuCase q95_menu_cases[] = {
    {"m_nrm", WS_OVERLAPPEDWINDOW, Q95_SHOW_NORMAL, Q95_MENU_POPUP},
    {"m_max", WS_OVERLAPPEDWINDOW, Q95_SHOW_MAX, Q95_MENU_POPUP},
    {"m_min", WS_OVERLAPPEDWINDOW, Q95_SHOW_MIN, Q95_MENU_POPUP},
    {"m_nmx", WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX, Q95_SHOW_NORMAL, Q95_MENU_POPUP},
    {"m_fix", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX,
     Q95_SHOW_NORMAL, Q95_MENU_POPUP},
    {"m_ncp", WS_POPUP | WS_THICKFRAME | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX,
     Q95_SHOW_NORMAL, Q95_MENU_POPUP},
    {"k_min", WS_OVERLAPPEDWINDOW, Q95_SHOW_MIN, Q95_MENU_ALTSPACE},
    {"k_snd", WS_OVERLAPPEDWINDOW, Q95_SHOW_NORMAL, Q95_MENU_SEND},
    {"k_pst", WS_OVERLAPPEDWINDOW, Q95_SHOW_NORMAL, Q95_MENU_POST},
    {"k_non", WS_OVERLAPPED | WS_CAPTION | WS_THICKFRAME, Q95_SHOW_NORMAL, Q95_MENU_SEND},
};

/* The point WM_POPUPSYSTEMMENU names, as Explorer's would be a right click on a button. */
#define Q95_POPUP_X 200
#define Q95_POPUP_Y 300

static void q95_menu_lines(const char *tag)
{
    DWORD index;

    probe_start("mw");
    probe_str("c", tag);
    probe_u32("read", (DWORD) q95_menu.read);
    probe_u32("n", q95_menu.windows);
    if (q95_menu.windows != 0) {
        probe_rect("r", &q95_menu.rect);
        probe_u32("own", q95_menu.own);
    }
    probe_u32("idle", (DWORD) (q95_menu.idles != 0));
    probe_end();
    if (!q95_menu.read || q95_menu.count < 0) {
        return;
    }
    probe_start("mh");
    probe_str("c", tag);
    probe_hex("tok", q95_menu.token);
    probe_u32("sys", (DWORD) q95_menu.system);
    probe_s32("cnt", q95_menu.count);
    if (q95_default_item == NULL) {
        probe_str("dfc", "nofn");
    } else {
        probe_s32("dfc", q95_menu.def_cmd);
        probe_s32("dfp", q95_menu.def_pos);
    }
    probe_end();
    for (index = 0; index < q95_menu.items; index++) {
        const Q95MenuItem *item = &q95_menu.item[index];

        probe_start("mi");
        probe_str("c", tag);
        probe_u32("i", index);
        probe_hex("id", item->id);
        probe_hex("st", item->state);
        if (item->has_rect) {
            probe_rect("r", &item->rect);
        } else {
            probe_str("r", "none");
        }
        probe_str("tx", item->text[0] != '\0' ? item->text : "-");
        probe_end();
    }
}

/*
 * One way into the system menu: the window w made, shown and made active
 * (iconic for the minimized cases), the menu opened, read by w's timer from
 * inside its own loop and ended there; PROBEIN's watchdog presses Escape
 * should the loop outlive its timer.
 */
static void q95_menu_case(const Q95MenuCase *one)
{
    static const char *const ways[] = {"popup", "altspace", "send", "post"};
    HWND window;
    DWORD fired = probe_in_watch_fired();

    q95_tracing = 0;
    window = q95_window("Q95 w", 0, one->style, 100, 80, 260, 180, NULL);
    q95_name(window, 'w');
    ShowWindow(window, one->show == Q95_SHOW_MAX ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL);
    if (one->show == Q95_SHOW_MIN) {
        ShowWindow(window, SW_MINIMIZE);
        q95_pump(Q95_STEP_MS);
    }
    SetForegroundWindow(window);
    q95_pump(Q95_SETTLE_MS);
    probe_start("mc");
    probe_str("c", one->name);
    probe_str("how", ways[one->how]);
    probe_hex("st", (DWORD) GetWindowLongA(window, GWL_STYLE));
    probe_u32("icon", (DWORD) (IsIconic(window) != 0));
    probe_u32("max", (DWORD) (IsZoomed(window) != 0));
    probe_end();
    q95_state_line(one->name, "pre");
    probe_zero(&q95_menu, sizeof(q95_menu));
    q95_menu_popup = NULL;
    q95_menu_popup_system = 0;
    q95_tokens_reset();
    SetTimer(window, Q95_MENU_TIMER, Q95_MENU_TICK_MS, NULL);
    probe_in_watch(Q95_WATCH_MS);
    probe_phase(one->name);
    q95_tracing = 1;
    switch (one->how) {
        case Q95_MENU_POPUP:
            PostMessageA(window, Q95_WM_POPUPSYSTEMMENU, 0, MAKELPARAM(Q95_POPUP_X, Q95_POPUP_Y));
            break;
        case Q95_MENU_ALTSPACE:
            probe_in_chord(VK_MENU, VK_SPACE);
            break;
        case Q95_MENU_SEND:
            SendMessageA(window, WM_SYSCOMMAND, SC_KEYMENU, ' ');
            break;
        default:
            PostMessageA(window, WM_SYSCOMMAND, SC_KEYMENU, ' ');
            break;
    }
    q95_pump(Q95_MENU_PUMP_MS);
    q95_tracing = 0;
    probe_phase("idle");
    KillTimer(window, Q95_MENU_TIMER);
    probe_in_watch_off();
    q95_menu_lines(one->name);
    probe_start("mtok");
    probe_str("c", one->name);
    probe_u32("n", q95_token_count);
    probe_u32("wd", probe_in_watch_fired() - fired);
    probe_end();
    q95_state_line(one->name, "post");
    DestroyWindow(window);
    q95_unname('w');
    q95_pump(Q95_DROP_MS);
}

/* A brush as a class holds it: none, a system colour's index plus one, or a brush. */
static void q95_brush_field(const char *key, DWORD brush)
{
    if (brush == 0) {
        probe_str(key, "0");
    } else if (brush <= 31) {
        probe_u32(key, brush);
    } else {
        probe_str(key, "set");
    }
}

static void q95_cursor_field(const char *key, HCURSOR cursor)
{
    if (cursor == NULL) {
        probe_str(key, "0");
    } else if (cursor == LoadCursorA(NULL, IDC_ARROW)) {
        probe_str(key, "arrow");
    } else {
        probe_str(key, "other");
    }
}

/* A system class as GetClassInfoA describes it. */
static void q95_class_info_line(const char *name)
{
    WNDCLASSA wc;
    BOOL answer;
    DWORD error;

    probe_zero(&wc, sizeof(wc));
    SetLastError(0x9595);
    answer = GetClassInfoA(NULL, name, &wc);
    error = GetLastError();
    probe_start("cls");
    probe_str("c", name);
    probe_u32("r", (DWORD) (answer != 0));
    q95_error_field(error);
    if (answer) {
        probe_hex("cs", wc.style);
        probe_set("wp", (const void *) wc.lpfnWndProc);
        probe_s32("ce", (long) wc.cbClsExtra);
        probe_s32("we", (long) wc.cbWndExtra);
        probe_set("ic", (const void *) wc.hIcon);
        q95_cursor_field("cur", wc.hCursor);
        q95_brush_field("br", (DWORD) wc.hbrBackground);
    }
    probe_end();
}

/* The class of an existing window of @p name: its style, extra bytes, atom, cursor and brush. */
static void q95_class_window_line(const char *tag, const char *name)
{
    HWND window = FindWindowA(name, NULL);
    DWORD pid = 0;

    probe_start("clw");
    probe_str("s", tag);
    probe_str("c", name);
    probe_u32("found", (DWORD) (window != NULL));
    if (window != NULL) {
        GetWindowThreadProcessId(window, &pid);
        probe_hex("cs", (DWORD) GetClassLongA(window, GCL_STYLE));
        probe_s32("we", (long) GetClassLongA(window, GCL_CBWNDEXTRA));
        probe_s32("ce", (long) GetClassLongA(window, GCL_CBCLSEXTRA));
        if (q95_class_word != NULL) {
            probe_hex("atom", (DWORD) q95_class_word(window, GCW_ATOM));
        } else {
            probe_str("atom", "nofn");
        }
        q95_cursor_field("cur", (HCURSOR) GetClassLongA(window, GCL_HCURSOR));
        q95_brush_field("br", (DWORD) GetClassLongA(window, GCL_HBRBACKGROUND));
        probe_u32("ours", (DWORD) (pid == GetCurrentProcessId()));
    }
    probe_end();
}

static void q95_act2_entry(void)
{
    DWORD index;

    q95_shared_classes();
    probe_phase("setup");
    q95_class_info_line(Q95_SWITCH_CLASS);
    q95_class_info_line(Q95_MENU_CLASS);
    q95_class_window_line("start", Q95_SWITCH_CLASS);
    q95_s = q95_window("Q95 s", 0, WS_OVERLAPPEDWINDOW, 20, 20, 200, 120, NULL);
    q95_name(q95_s, 's');
    ShowWindow(q95_s, SW_SHOWNORMAL);
    SetForegroundWindow(q95_s);
    q95_make_b();
    q95_pump(Q95_SETTLE_MS);
    q95_state_line("setup", "pre");
    for (index = 0; index < sizeof(q95_g_cases) / sizeof(q95_g_cases[0]); index++) {
        if (q95_too_late(q95_g_cases[index].name, Q95_LATE_MS)) {
            continue;
        }
        q95_g_case(&q95_g_cases[index]);
    }
    q95_drop(&q95_b, 'b');
    q95_drop(&q95_s, 's');
    q95_pump(Q95_DROP_MS);
    for (index = 0; index < sizeof(q95_menu_cases) / sizeof(q95_menu_cases[0]); index++) {
        if (q95_too_late(q95_menu_cases[index].name, Q95_LATE_MS)) {
            continue;
        }
        q95_menu_case(&q95_menu_cases[index]);
    }
    DestroyWindow(q95_box);
    q95_pump(Q95_DROP_MS);
}

/* ---- Q95TYPES: the types RegisterShellHook has no use for, each in a child of its own -------- */

/* The child: r asks for one type after type 5, again after type 4, then gives up what it holds. */
static void q95_kid_types(void)
{
    DWORD type = probe_argument_hex(Q95_W_TYPE);
    HWND box = FindWindowA(Q95_BOX_CLASS, NULL);
    HWND receiver;

    probe_begin(Q95_TYPES_ID);
    q95_bind();
    q95_shell_messages();
    q95_register(Q95_RECV_CLASS, q95_recv_proc, NULL);
    receiver = CreateWindowA(Q95_RECV_CLASS, "Q95 r", WS_OVERLAPPEDWINDOW, 20, 20, 120, 80, NULL,
                             NULL, q95_instance, NULL);
    probe_name_window(receiver, "r");
    if (box != NULL) {
        PostMessageA(box, Q95_KID_R, 1, (LPARAM) receiver);
    }
    probe_start("kt");
    probe_u32("t", type);
    probe_u32("box", (DWORD) (box != NULL));
    probe_u32("fn", (DWORD) (q95_shell_hook != NULL));
    probe_end();
    if (receiver != NULL && q95_shell_hook != NULL) {
        q95_arrivals_reset();
        q95_register_line("r5", receiver, 5);
        q95_register_line("rt", receiver, type);
        q95_register_line("r4", receiver, 4);
        q95_register_line("rt2", receiver, type);
        q95_register_line("r0", receiver, 0);
        q95_arrivals_print("kt");
    }
    if (receiver != NULL) {
        DestroyWindow(receiver);
    }
    q95_pump(50);
    probe_exit(0);
}

static void q95_types_kid(DWORD type)
{
    PROCESS_INFORMATION process;
    char arguments[40];
    DWORD length;
    DWORD code;
    int killed = 0;

    q95_kid_windows[1] = NULL;
    lstrcpyA(arguments, Q95_W_KID " 1 " Q95_W_TYPE " ");
    length = (DWORD) lstrlenA(arguments);
    probe_format_hex(arguments, length, type);
    if (!probe_spawn_self(arguments, &process)) {
        probe_start("kid");
        probe_u32("t", type);
        probe_str("r", "nospawn");
        probe_end();
        return;
    }
    code = q95_wait_child(process.hProcess, Q95_TYPES_KID_MS, q95_a, &killed);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    q95_pump(Q95_SETTLE_MS);
    probe_start("kid");
    probe_u32("t", type);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
    if (killed) {
        q95_drop_dead(q95_kid_windows[1]);
    }
}

static void q95_types_entry(void)
{
    static const DWORD types[] = {6, 7, 8, 0xFFFFUL, 0xFFFFFFFFUL};
    DWORD index;

    q95_shared_classes();
    q95_a = q95_window("Q95 a", 0, WS_OVERLAPPEDWINDOW, 40, 60, 220, 140, NULL);
    q95_name(q95_a, 'a');
    ShowWindow(q95_a, SW_SHOWNORMAL);
    SetForegroundWindow(q95_a);
    probe_in_park();
    q95_pump(Q95_SETTLE_MS);
    for (index = 0; index < sizeof(types) / sizeof(types[0]); index++) {
        if (q95_too_late("type", Q95_LATE_MS)) {
            continue;
        }
        q95_types_kid(types[index]);
    }
    q95_tidy_shell();
    q95_drop(&q95_a, 'a');
    DestroyWindow(q95_box);
    q95_pump(Q95_DROP_MS);
}

/* ---- Q95SWCH2 and Q95SWCH3: Alt+Tab's list by count, Alt+Esc past windows that cannot go ----- */

#define Q95_OBS_SWITCH 1
#define Q95_OBS_FG 2
#define Q95_OBS_MISS 3
#define Q95_OBS_GRAB 4
#define Q95_OBS_CLASS 5
#define Q95_OBS_LATE 6

#define Q95_ESC_NONE 0
#define Q95_ESC_MIN 1
#define Q95_ESC_DIS 2
#define Q95_ESC_HID 3

typedef struct Q95Obs
{
    int kind;
    const char *tag;
    const char *what;
    HWND window;
    RECT rect;
    DWORD style;
    DWORD ex;
    HWND owner;
    DWORD thread;
    DWORD flags;
    DWORD value;
    long length;
    DWORD class_style;
    long wnd_extra;
    long cls_extra;
    DWORD atom;
    char fg[25];
    char text[25];
} Q95Obs;

typedef struct Q95ShotWindow
{
    char name[25];
    RECT rect;
    DWORD crc;
    int off;
} Q95ShotWindow;

typedef struct Q95Grab
{
    const char *name;
    int taken;
    int file;
    DWORD crc;
    DWORD count;
    Q95ShotWindow windows[Q95_GRAB_WINDOWS];
} Q95Grab;

typedef struct Q95Step
{
    const char *tag;
    DWORD count;
    const char *shot;
    DWORD more_tabs;
    const char *shot2;
    int escape;
} Q95Step;

/*
 * The list holds this program's windows, TSTRUN's console and Program
 * Manager's icon, so a count of n is n - 2 windows of this program's. The
 * second picture of a step is taken after more Tabs, with the ninth chosen.
 */
static const Q95Step q95_switch_steps[] = {
    {"n03", 3, "SWN03", 0, NULL, Q95_ESC_NONE}, {"n04", 4, "SWN04", 0, NULL, Q95_ESC_NONE},
    {"n06", 6, "SWN06", 0, NULL, Q95_ESC_NONE}, {"n07", 7, "SWN07", 0, NULL, Q95_ESC_NONE},
    {"n08", 8, "SWN08", 0, NULL, Q95_ESC_NONE},
};

static const Q95Step q95_many_steps[] = {
    {"n09", 9, "SWN09", 7, "SWN09B", Q95_ESC_NONE},  {"n12", 12, "SWN12", 0, NULL, Q95_ESC_NONE},
    {"n15", 15, "SWN15", 7, "SWN15B", Q95_ESC_NONE}, {"emin", 0, NULL, 0, NULL, Q95_ESC_MIN},
    {"edis", 0, NULL, 0, NULL, Q95_ESC_DIS},         {"ehid", 0, NULL, 0, NULL, Q95_ESC_HID},
};

static const Q95Step *q95_steps;
static DWORD q95_step_count;
static HWND q95_switchers[Q95_SWITCH_WINDOWS];
static DWORD q95_switcher_count;
static HANDLE q95_ack;
static DWORD q95_driver_tid;
static volatile LONG q95_driver_stuck;
static volatile LONG q95_driver_stop;
static int q95_class_seen;

static Q95Obs q95_obs[Q95_OBS];
static volatile LONG q95_obs_count;
static Q95Grab q95_grabs[Q95_GRABS];
static BYTE q95_head[54];

static Q95Obs *q95_obs_new(int kind, const char *tag, const char *what)
{
    LONG index = q95_obs_count;
    Q95Obs *obs;

    if (index >= Q95_OBS) {
        return NULL;
    }
    obs = &q95_obs[index];
    probe_zero(obs, sizeof(*obs));
    obs->kind = kind;
    obs->tag = tag;
    obs->what = what;
    /* Whole before it is counted: the first thread reads the count. */
    q95_obs_count = index + 1;
    return obs;
}

static HWND q95_switch_window(void)
{
    HWND window = FindWindowA(Q95_SWITCH_CLASS, NULL);

    return window != NULL && IsWindowVisible(window) ? window : NULL;
}

static void q95_miss(const char *tag, BYTE vk)
{
    Q95Obs *obs = q95_obs_new(Q95_OBS_MISS, tag, "miss");

    if (obs != NULL) {
        obs->value = vk;
        obs->window = GetForegroundWindow();
    }
}

static BYTE q95_scan(BYTE vk)
{
    switch (vk) {
        case VK_TAB:
            return 0x0F;
        case VK_ESCAPE:
            return 0x01;
        case VK_SHIFT:
            return 0x2A;
        case VK_MENU:
            return 0x38;
        default:
            return 0x1D;
    }
}

/* A key held for the watchdog to let go of, only with this process in front. */
static int q95_hold(const char *tag, BYTE vk)
{
    if (!probe_in_front()) {
        q95_miss(tag, vk);
        return 0;
    }
    return probe_in_key_down(vk);
}

/* A key pressed and let go, with this process in front or the switch window up. */
static int q95_tap(const char *tag, BYTE vk)
{
    if (!probe_in_front() && q95_switch_window() == NULL) {
        q95_miss(tag, vk);
        return 0;
    }
    keybd_event(vk, q95_scan(vk), 0, 0);
    keybd_event(vk, q95_scan(vk), KEYEVENTF_KEYUP, 0);
    return 1;
}

static void q95_observe_fg(const char *tag, const char *what)
{
    Q95Obs *obs = q95_obs_new(Q95_OBS_FG, tag, what);

    if (obs != NULL) {
        obs->window = GetForegroundWindow();
        q95_who_text(obs->window, obs->fg, sizeof(obs->fg));
    }
}

/* The switch window as the driver sees it, and once its class. */
static void q95_observe_switch(const char *tag, const char *what)
{
    Q95Obs *obs = q95_obs_new(Q95_OBS_SWITCH, tag, what);
    HWND window = FindWindowA(Q95_SWITCH_CLASS, NULL);
    DWORD pid = 0;
    DWORD answer = 0;

    if (obs == NULL) {
        return;
    }
    q95_who_text(GetForegroundWindow(), obs->fg, sizeof(obs->fg));
    obs->window = window;
    obs->length = -1;
    if (window == NULL) {
        return;
    }
    GetWindowRect(window, &obs->rect);
    obs->style = (DWORD) GetWindowLongA(window, GWL_STYLE);
    obs->ex = (DWORD) GetWindowLongA(window, GWL_EXSTYLE);
    obs->owner = GetWindow(window, GW_OWNER);
    obs->thread = GetWindowThreadProcessId(window, &pid);
    obs->flags = (IsWindowVisible(window) ? 1UL : 0UL) | (pid == GetCurrentProcessId() ? 2UL : 0UL);
    /* A short wait: the window's thread may be this program's first, inside its loop. */
    if (q95_smto != NULL && q95_smto(window, WM_GETTEXT, sizeof(obs->text), (LPARAM) obs->text,
                                     SMTO_ABORTIFHUNG, 300, &answer) != 0) {
        obs->length = (long) answer;
    }
    obs->text[sizeof(obs->text) - 1] = '\0';
    if (!q95_class_seen && IsWindowVisible(window)) {
        Q95Obs *seen = q95_obs_new(Q95_OBS_CLASS, tag, what);

        q95_class_seen = 1;
        if (seen != NULL) {
            seen->class_style = (DWORD) GetClassLongA(window, GCL_STYLE);
            seen->wnd_extra = (long) GetClassLongA(window, GCL_CBWNDEXTRA);
            seen->cls_extra = (long) GetClassLongA(window, GCL_CBCLSEXTRA);
            seen->atom =
                q95_class_word != NULL ? (DWORD) q95_class_word(window, GCW_ATOM) : 0xFFFFFFFFUL;
            seen->value = (DWORD) GetClassLongA(window, GCL_HBRBACKGROUND);
            seen->flags =
                (HCURSOR) GetClassLongA(window, GCL_HCURSOR) == LoadCursorA(NULL, IDC_ARROW) ? 1UL
                                                                                             : 0UL;
        }
    }
}

/* ---- the screen, taken by the driver ------------------------------------------------------ */

static DWORD q95_rect_crc(const BYTE *bits, DWORD stride, long height, const RECT *rect)
{
    DWORD crc = 0;
    long y;

    for (y = rect->top; y < rect->bottom; y++) {
        const BYTE *row = bits + (DWORD) (height - 1 - y) * stride + (DWORD) rect->left * 3;

        crc = probe_crc32(crc, row, (DWORD) (rect->right - rect->left) * 3);
    }
    return crc;
}

static int q95_write_bmp(const char *name, const BYTE *bits, DWORD size)
{
    char path[40];
    DWORD written = 0;
    HANDLE file;
    int whole;

    lstrcpyA(path, "C:\\W95T\\SHOTS\\");
    lstrcatA(path, name);
    lstrcatA(path, ".BMP");
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    whole =
        WriteFile(file, q95_head, sizeof(q95_head), &written, NULL) && written == sizeof(q95_head);
    if (whole) {
        whole = WriteFile(file, bits, size, &written, NULL) && written == size;
    }
    CloseHandle(file);
    return whole;
}

static Q95Grab *q95_grab_target;
static long q95_grab_width;
static long q95_grab_height;
static DWORD q95_grab_stride;
static const BYTE *q95_grab_bits;

/* This process's visible top-level windows and any #32771, front to back. */
static BOOL CALLBACK q95_grab_one(HWND window, LPARAM parameter)
{
    Q95Grab *grab = q95_grab_target;
    char class_name[25];
    Q95ShotWindow *one;
    RECT rect;

    (void) parameter;
    if (!IsWindowVisible(window) || grab->count >= Q95_GRAB_WINDOWS) {
        return TRUE;
    }
    q95_class(window, class_name, sizeof(class_name));
    if (!q95_ours(window) && lstrcmpA(class_name, Q95_SWITCH_CLASS) != 0) {
        return TRUE;
    }
    one = &grab->windows[grab->count];
    grab->count++;
    lstrcpyA(one->name, class_name);
    GetWindowRect(window, &one->rect);
    GetWindowRect(window, &rect);
    if (rect.left < 0) {
        rect.left = 0;
    }
    if (rect.top < 0) {
        rect.top = 0;
    }
    if (rect.right > q95_grab_width) {
        rect.right = q95_grab_width;
    }
    if (rect.bottom > q95_grab_height) {
        rect.bottom = q95_grab_height;
    }
    one->off = !(rect.right > rect.left && rect.bottom > rect.top);
    one->crc = one->off ? 0 : q95_rect_crc(q95_grab_bits, q95_grab_stride, q95_grab_height, &rect);
    return TRUE;
}

/* PROBESH's shot, kept for the first thread to print: the driver writes no line. */
static void q95_grab(Q95Grab *grab, const char *name)
{
    long width = GetSystemMetrics(SM_CXSCREEN);
    long height = GetSystemMetrics(SM_CYSCREEN);
    DWORD stride = ((DWORD) width * 3 + 3) & ~3UL;
    DWORD size = stride * (DWORD) height;
    BITMAPINFO info;
    void *bits = NULL;
    HDC screen = GetDC(NULL);
    HDC memory = CreateCompatibleDC(screen);
    HBITMAP section;
    HGDIOBJ old = NULL;
    RECT whole;

    grab->name = name;
    grab->taken = 0;
    grab->file = 0;
    grab->count = 0;
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    info.bmiHeader.biSizeImage = size;
    section = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    if (section != NULL && memory != NULL && bits != NULL) {
        old = SelectObject(memory, section);
        BitBlt(memory, 0, 0, (int) width, (int) height, screen, 0, 0, SRCCOPY);
        GdiFlush();
        probe_zero(q95_head, sizeof(q95_head));
        q95_head[0] = 'B';
        q95_head[1] = 'M';
        q95_put32(q95_head + 2, sizeof(q95_head) + size);
        q95_put32(q95_head + 10, sizeof(q95_head));
        q95_put32(q95_head + 14, sizeof(BITMAPINFOHEADER));
        q95_put32(q95_head + 18, (DWORD) width);
        q95_put32(q95_head + 22, (DWORD) height);
        q95_head[26] = 1;
        q95_head[28] = 24;
        q95_put32(q95_head + 30, BI_RGB);
        q95_put32(q95_head + 34, size);
        grab->file = q95_write_bmp(name, (const BYTE *) bits, size);
        whole.left = 0;
        whole.top = 0;
        whole.right = width;
        whole.bottom = height;
        grab->crc = q95_rect_crc((const BYTE *) bits, stride, height, &whole);
        grab->taken = 1;
        q95_grab_target = grab;
        q95_grab_width = width;
        q95_grab_height = height;
        q95_grab_stride = stride;
        q95_grab_bits = (const BYTE *) bits;
        EnumWindows((WNDENUMPROC) q95_grab_one, 0);
    }
    if (old != NULL) {
        SelectObject(memory, old);
    }
    if (section != NULL) {
        DeleteObject(section);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    ReleaseDC(NULL, screen);
}

static void q95_observe_grab(const char *tag, DWORD which, const char *name)
{
    Q95Obs *obs;

    q95_grab(&q95_grabs[which], name);
    obs = q95_obs_new(Q95_OBS_GRAB, tag, name);
    if (obs != NULL) {
        obs->value = which;
    }
}

/* ---- the driver: keys, observations, checkpoints ----------------------------------------- */

/* Posts the checkpoint and waits for the first thread to have printed it. */
static int q95_sync(DWORD step)
{
    if (q95_driver_stop) {
        return 0;
    }
    PostMessageA(q95_box, Q95_SYNC, step, 0);
    if (WaitForSingleObject(q95_ack, Q95_ACK_MS) != WAIT_OBJECT_0) {
        q95_driver_stuck = 1;
        return 0;
    }
    return 1;
}

/* Alt held, Tab, the box read and shot, perhaps more Tabs; Esc, then Alt let go. */
static void q95_driver_count(const Q95Step *step)
{
    DWORD index;

    probe_in_watch(Q95_SWITCH_WATCH_MS);
    if (q95_hold(step->tag, VK_MENU)) {
        Sleep(Q95_KEY_MS);
        q95_tap(step->tag, VK_TAB);
        Sleep(Q95_SWITCH_MS);
        q95_observe_switch(step->tag, "tab");
        q95_observe_grab(step->tag, 0, step->shot);
        if (step->more_tabs != 0) {
            for (index = 0; index < step->more_tabs; index++) {
                q95_tap(step->tag, VK_TAB);
                Sleep(Q95_KEY_MS);
            }
            Sleep(Q95_SWITCH_MS);
            q95_observe_switch(step->tag, "tab9");
            q95_observe_grab(step->tag, 1, step->shot2);
        }
        q95_tap("cancel", VK_ESCAPE);
        Sleep(Q95_KEY_MS);
        probe_in_key_up(VK_MENU);
    }
    probe_in_watch_off();
    Sleep(Q95_SWITCH_MS);
    q95_observe_switch(step->tag, "up");
    q95_observe_fg(step->tag, "up");
}

static void q95_driver_escape(const Q95Step *step)
{
    probe_in_watch(Q95_SWITCH_WATCH_MS);
    if (q95_hold(step->tag, VK_MENU)) {
        Sleep(Q95_KEY_MS);
        q95_tap(step->tag, VK_ESCAPE);
        Sleep(Q95_KEY_MS);
        probe_in_key_up(VK_MENU);
    }
    probe_in_watch_off();
    Sleep(Q95_SWITCH_MS);
    q95_observe_fg(step->tag, "up");
}

static DWORD WINAPI q95_driver(LPVOID parameter)
{
    DWORD index;

    (void) parameter;
    for (index = 0; index <= q95_step_count; index++) {
        if (!q95_sync(index)) {
            return 0;
        }
        if (index == q95_step_count) {
            break;
        }
        if (GetTickCount() - q95_started >= Q95_LATE_MS) {
            q95_obs_new(Q95_OBS_LATE, q95_steps[index].tag, "late");
            continue;
        }
        if (q95_steps[index].escape != Q95_ESC_NONE) {
            q95_driver_escape(&q95_steps[index]);
        } else {
            q95_driver_count(&q95_steps[index]);
        }
    }
    return 0;
}

/* ---- the first thread: printing what the driver saw, setting up the next step --------------- */

static void q95_grab_lines(const Q95Grab *grab)
{
    DWORD index;

    probe_start("shot");
    probe_str("f", grab->name);
    probe_u32("file", (DWORD) grab->file);
    if (grab->taken) {
        probe_hex("crc", grab->crc);
    } else {
        probe_str("crc", "none");
    }
    probe_end();
    for (index = 0; index < grab->count; index++) {
        const Q95ShotWindow *one = &grab->windows[index];

        probe_start("shotw");
        probe_str("f", grab->name);
        probe_str("c", one->name);
        probe_rect("r", &one->rect);
        if (one->off) {
            probe_str("crc", "off");
        } else {
            probe_hex("crc", one->crc);
        }
        probe_end();
    }
}

static const char *q95_driver_thread_name(DWORD thread)
{
    if (thread == q95_driver_tid && thread != 0) {
        return "driver";
    }
    return q95_thread_name(thread);
}

static void q95_obs_lines(void)
{
    LONG count = q95_obs_count;
    LONG index;

    for (index = 0; index < count; index++) {
        const Q95Obs *obs = &q95_obs[index];

        switch (obs->kind) {
            case Q95_OBS_SWITCH:
                probe_start("sw");
                probe_str("s", obs->tag);
                probe_str("at", obs->what);
                probe_u32("found", (DWORD) (obs->window != NULL));
                if (obs->window != NULL) {
                    probe_u32("vis", obs->flags & 1);
                    probe_rect("rc", &obs->rect);
                    probe_hex("st", obs->style);
                    probe_hex("ex", obs->ex);
                }
                probe_end();
                probe_start("swx");
                probe_str("s", obs->tag);
                probe_str("at", obs->what);
                probe_str("fg", obs->fg);
                if (obs->window != NULL) {
                    q95_who("own", obs->owner);
                    probe_str("thr", q95_driver_thread_name(obs->thread));
                    probe_str("proc", (obs->flags & 2) != 0 ? "ours" : "other");
                }
                probe_end();
                if (obs->window != NULL) {
                    probe_start("swt");
                    probe_str("s", obs->tag);
                    probe_str("at", obs->what);
                    probe_s32("n", obs->length);
                    if (obs->length > 0) {
                        probe_str("txt", obs->text);
                    }
                    probe_end();
                }
                break;
            case Q95_OBS_FG:
                probe_start("fgk");
                probe_str("s", obs->tag);
                probe_str("fg", obs->fg);
                probe_end();
                break;
            case Q95_OBS_MISS:
                probe_start("fgmiss");
                probe_str("s", obs->tag);
                probe_hex("vk", obs->value);
                q95_who("fg", obs->window);
                probe_end();
                break;
            case Q95_OBS_GRAB:
                q95_grab_lines(&q95_grabs[obs->value]);
                break;
            case Q95_OBS_CLASS:
                probe_start("clw");
                probe_str("s", obs->tag);
                probe_str("c", Q95_SWITCH_CLASS);
                probe_u32("found", 1);
                probe_hex("cs", obs->class_style);
                probe_s32("we", obs->wnd_extra);
                probe_s32("ce", obs->cls_extra);
                if (obs->atom == 0xFFFFFFFFUL) {
                    probe_str("atom", "nofn");
                } else {
                    probe_hex("atom", obs->atom);
                }
                probe_str("cur", obs->flags != 0 ? "arrow" : "other");
                q95_brush_field("br", obs->value);
                probe_end();
                break;
            default:
                probe_start("late");
                probe_str("skipped", obs->tag);
                probe_end();
                break;
        }
    }
    q95_obs_count = 0;
}

static LPCSTR q95_icon_name(DWORD index)
{
    static const WORD icons[Q95_ICONS] = {32512, 32513, 32514, 32515, 32516, 32517};

    return MAKEINTRESOURCE(icons[index % Q95_ICONS]);
}

static void q95_icon_classes(void)
{
    char name[16];
    DWORD index;

    for (index = 0; index < Q95_ICONS; index++) {
        lstrcpyA(name, "W95T_Q95I0");
        name[9] = (char) ('0' + index);
        q95_register(name, q95_proc, q95_icon_name(index));
    }
}

/* Window @p index of the steps': its class gives it one of six icons, its title its number. */
static HWND q95_switcher(DWORD index)
{
    char name[16];
    char title[16];
    DWORD length;

    lstrcpyA(name, "W95T_Q95I0");
    name[9] = (char) ('0' + index % Q95_ICONS);
    lstrcpyA(title, "Q95 w");
    length = (DWORD) lstrlenA(title);
    q95_put_number(title, &length, sizeof(title), index + 1);
    return CreateWindowExA(0, name, title, WS_OVERLAPPEDWINDOW, 20 + 24 * (long) index,
                           20 + 18 * (long) index, 240, 150, NULL, NULL, q95_instance, NULL);
}

/* Exactly @p wanted windows of this program's, w1 at the top and active, the rest under it. */
static void q95_switchers_set(DWORD wanted)
{
    DWORD index;

    while (q95_switcher_count > wanted) {
        q95_switcher_count--;
        DestroyWindow(q95_switchers[q95_switcher_count]);
        q95_switchers[q95_switcher_count] = NULL;
        q95_unname((char) ('a' + q95_switcher_count));
    }
    while (q95_switcher_count < wanted && q95_switcher_count < Q95_SWITCH_WINDOWS) {
        HWND window = q95_switcher(q95_switcher_count);

        q95_switchers[q95_switcher_count] = window;
        q95_name(window, (char) ('a' + q95_switcher_count));
        q95_switcher_count++;
    }
    for (index = 0; index < q95_switcher_count; index++) {
        ShowWindow(q95_switchers[index], SW_SHOWNOACTIVATE);
        if (!IsWindowEnabled(q95_switchers[index])) {
            EnableWindow(q95_switchers[index], TRUE);
        }
        if (IsIconic(q95_switchers[index])) {
            ShowWindow(q95_switchers[index], SW_SHOWNOACTIVATE);
        }
    }
    if (q95_switcher_count != 0) {
        SetForegroundWindow(q95_switchers[0]);
    }
    for (index = 0; index < q95_switcher_count; index++) {
        SetWindowPos(q95_switchers[index], index == 0 ? HWND_TOP : q95_switchers[index - 1], 0, 0,
                     0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
}

static char q95_list_classes[3][25];

/* What the list would hold by the rule our window system follows: counted, others named. */
static BOOL CALLBACK q95_list_one(HWND window, LPARAM parameter)
{
    DWORD *count = (DWORD *) parameter;
    char class_name[25];

    if (!IsWindowVisible(window) || GetWindow(window, GW_OWNER) != NULL ||
        (GetWindowLongA(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) != 0) {
        return TRUE;
    }
    q95_class(window, class_name, sizeof(class_name));
    if (lstrcmpA(class_name, Q95_SWITCH_CLASS) == 0) {
        return TRUE;
    }
    if (!q95_ours(window) && count[1] < 3) {
        lstrcpyA(q95_list_classes[count[1]], class_name);
        count[1]++;
    }
    count[0]++;
    return TRUE;
}

static void q95_count_line(const Q95Step *step)
{
    DWORD counts[2];

    counts[0] = 0;
    counts[1] = 0;
    EnumWindows((WNDENUMPROC) q95_list_one, (LPARAM) counts);
    probe_start("cnt");
    probe_str("s", step->tag);
    probe_u32("n", step->count);
    probe_u32("ours", q95_switcher_count);
    probe_u32("list", counts[0]);
    probe_end();
    probe_start("cnto");
    probe_str("s", step->tag);
    probe_str("o0", counts[1] > 0 ? q95_list_classes[0] : "-");
    probe_str("o1", counts[1] > 1 ? q95_list_classes[1] : "-");
    probe_str("o2", counts[1] > 2 ? q95_list_classes[2] : "-");
    probe_end();
}

/* Alt+Esc's step: a, then x in the state the step names, then b, a active. */
static void q95_escape_setup(const Q95Step *step)
{
    static const char *const states[] = {"none", "minimized", "disabled", "hidden"};
    HWND x;

    q95_switchers_set(3);
    x = q95_switchers[2];
    if (step->escape == Q95_ESC_MIN) {
        ShowWindow(x, SW_SHOWMINNOACTIVE);
    } else if (step->escape == Q95_ESC_DIS) {
        EnableWindow(x, FALSE);
    } else {
        ShowWindow(x, SW_HIDE);
    }
    SetForegroundWindow(q95_switchers[0]);
    SetWindowPos(q95_switchers[0], HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetWindowPos(x, q95_switchers[0], 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetWindowPos(q95_switchers[1], x, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    q95_pump(Q95_SETTLE_MS);
    probe_start("esc");
    probe_str("s", step->tag);
    probe_str("x", states[step->escape]);
    probe_str("lay", "a.c.b");
    probe_end();
}

/* The mailbox's checkpoint: what the driver saw of the last step, then the next one set up. */
static void q95_on_sync(DWORD step)
{
    q95_tracing = 0;
    probe_phase("idle");
    q95_obs_lines();
    if (step > 0) {
        q95_state_line(q95_steps[step - 1].tag, "post");
    }
    /* Should a lone Alt have opened a system menu, the next step starts without it. */
    if (GetActiveWindow() != NULL) {
        SendMessageA(GetActiveWindow(), WM_CANCELMODE, 0, 0);
    }
    if (step < q95_step_count) {
        const Q95Step *next = &q95_steps[step];

        if (next->escape != Q95_ESC_NONE) {
            q95_escape_setup(next);
        } else {
            q95_switchers_set(next->count >= 2 ? next->count - 2 : 0);
            q95_pump(Q95_SETTLE_MS);
            q95_count_line(next);
        }
        /* As Q84SWCH: "pre" before a step, the step's own name after it. */
        q95_state_line("pre", "pre");
        probe_phase(next->tag);
        q95_tracing = 1;
    }
    SetEvent(q95_ack);
}

static void q95_switch_entry(int many)
{
    HANDLE driver;
    HWND before;
    DWORD start;

    q95_step_keys = 1;
    q95_steps = many ? q95_many_steps : q95_switch_steps;
    q95_step_count = many ? sizeof(q95_many_steps) / sizeof(q95_many_steps[0])
                          : sizeof(q95_switch_steps) / sizeof(q95_switch_steps[0]);
    q95_shared_classes();
    q95_icon_classes();
    q95_ack = CreateEventA(NULL, FALSE, FALSE, NULL);
    before = FindWindowA(Q95_SWITCH_CLASS, NULL);
    probe_start("swpre");
    probe_u32("found", (DWORD) (before != NULL));
    probe_u32("vis", (DWORD) (before != NULL && IsWindowVisible(before)));
    probe_end();
    probe_in_park();
    driver = q95_ack != NULL ? CreateThread(NULL, 0, q95_driver, NULL, 0, &q95_driver_tid) : NULL;
    probe_start("driver");
    probe_u32("r", (DWORD) (driver != NULL));
    probe_end();
    start = GetTickCount();
    while (driver != NULL && WaitForSingleObject(driver, 0) != WAIT_OBJECT_0) {
        q95_pump(20);
        if (GetTickCount() - start >= Q95_DRIVER_LIMIT_MS) {
            /* The driver posts nothing more; any key it still held goes up. */
            q95_driver_stop = 1;
            probe_in_key_up(VK_MENU);
            q95_tracing = 0;
            probe_phase("idle");
            probe_start("late");
            probe_str("skipped", "driver");
            probe_end();
            break;
        }
    }
    q95_tracing = 0;
    probe_phase("idle");
    q95_obs_lines();
    if (driver != NULL) {
        CloseHandle(driver);
    }
    probe_start("drv");
    probe_u32("stuck", (DWORD) q95_driver_stuck);
    probe_end();
    q95_switchers_set(0);
    DestroyWindow(q95_box);
    q95_pump(Q95_SETTLE_MS);
    if (q95_ack != NULL) {
        CloseHandle(q95_ack);
    }
}

/* ---- Q95HOOK2: SHAppBarMessage against a tray of this process -------------------------------- */

/* APPBARDATA's 36 bytes, then a fill that shows whatever SHELL32 copies past them. */
static BYTE q95_abd[0x200];

static void q95_fake_lines(void)
{
    DWORD index;

    for (index = 0; index < q95_fake_count; index++) {
        const Q95Fake *fake = &q95_fakes[index];
        const BYTE *data = fake->data;

        probe_start("fkr");
        probe_u32("i", index);
        probe_window("w", fake->from);
        probe_u32("dd", fake->kind);
        probe_u32("cb", fake->size);
        probe_end();
        if (fake->kind == 0 && fake->bytes >= 44) {
            RECT rect;

            SetRect(&rect, (int) q95_get32(data + 16), (int) q95_get32(data + 20),
                    (int) q95_get32(data + 24), (int) q95_get32(data + 28));
            probe_start("fka");
            probe_u32("cb", q95_get32(data));
            probe_window("hw", (HWND) q95_get32(data + 4));
            probe_hex("cbm", q95_get32(data + 8));
            probe_u32("e", q95_get32(data + 12));
            probe_rect("rc", &rect);
            probe_u32("lp", q95_get32(data + 32));
            probe_u32("m", q95_get32(data + 36));
            probe_str("sh", q95_get32(data + 40) == 0 ? "0" : "s");
            probe_u32("hi", (DWORD) (q95_get32(data + 40) >= 0x80000000UL));
            probe_end();
        }
        if (fake->seeded) {
            RECT seed;

            SetRect(&seed, (int) fake->seed[0], (int) fake->seed[1], (int) fake->seed[2],
                    (int) fake->seed[3]);
            probe_start("fks");
            probe_u32("i", index);
            probe_rect("seed", &seed);
            probe_end();
        }
        if (fake->kind == 0 && fake->size != 44) {
            probe_start("fkx");
            probe_u32("i", index);
            probe_u32("cb", fake->size);
            if (fake->bytes >= 48) {
                probe_hex("d44", q95_get32(data + 44));
            }
            if (fake->bytes >= 52) {
                probe_hex("d48", q95_get32(data + 48));
            }
            probe_end();
        }
    }
}

static void q95_appbar_case(const char *tag, DWORD answer_mark, DWORD message, DWORD size,
                            long left, long top, long right, long bottom)
{
    DWORD index;
    UINT answer;
    DWORD error;
    RECT rect;

    for (index = 0; index < sizeof(q95_abd); index++) {
        q95_abd[index] = (BYTE) (index < 36 ? 0 : Q95_FILL);
    }
    q95_put32(q95_abd, size);
    q95_put32(q95_abd + 4, (DWORD) q95_box);
    q95_put32(q95_abd + 8, Q95_AB_CALLBACK);
    q95_put32(q95_abd + 12, Q95_ABE_RIGHT);
    q95_put32(q95_abd + 16, (DWORD) left);
    q95_put32(q95_abd + 20, (DWORD) top);
    q95_put32(q95_abd + 24, (DWORD) right);
    q95_put32(q95_abd + 28, (DWORD) bottom);
    q95_fake_count = 0;
    q95_fake_answer = answer_mark;
    SetLastError(0x9595);
    answer = q95_appbar(message, q95_abd);
    error = GetLastError();
    q95_pump(20);
    SetRect(&rect, (int) q95_get32(q95_abd + 16), (int) q95_get32(q95_abd + 20),
            (int) q95_get32(q95_abd + 24), (int) q95_get32(q95_abd + 28));
    probe_start("ab");
    probe_str("c", tag);
    probe_hex("r", answer);
    /* Q85SHL2's "ab" fields: e=k when the last error was kept. */
    if (error == 0x9595) {
        probe_str("e", "k");
    } else {
        probe_u32("e", error);
    }
    probe_rect("rc", &rect);
    probe_u32("ed", q95_get32(q95_abd + 12));
    probe_window("w", (HWND) q95_get32(q95_abd + 4));
    probe_u32("fk", q95_fake_count);
    probe_end();
    q95_fake_lines();
}

static void q95_appbar_part(void)
{
    HWND fake;

    if (q95_appbar == NULL) {
        probe_start("ab");
        probe_str("missing", "SHAppBarMessage");
        probe_end();
        return;
    }
    if (FindWindowA(Q95_TRAY_CLASS, NULL) != NULL) {
        probe_start("fake");
        probe_str("w", "skip");
        probe_u32("found", 1);
        probe_end();
        return;
    }
    q95_register(Q95_TRAY_CLASS, q95_fake_proc, NULL);
    fake = CreateWindowExA(0, Q95_TRAY_CLASS, "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, q95_instance,
                           NULL);
    probe_name_window(fake, "ft");
    probe_name_window(q95_box, "nw");
    probe_start("fake");
    probe_str("w", fake != NULL ? "s" : "0");
    probe_u32("found", (DWORD) (fake != NULL && FindWindowA(Q95_TRAY_CLASS, NULL) == fake));
    probe_end();
    if (fake != NULL) {
        /* 36 is the structure; 40 was refused unsent (85:241). */
        q95_appbar_case("cb36", 0x951, Q95_ABM_GETSTATE, 36, 0, 0, 0, 480);
        q95_appbar_case("cb37", 0x952, Q95_ABM_GETSTATE, 37, 0, 0, 0, 480);
        q95_appbar_case("cb38", 0x953, Q95_ABM_GETSTATE, 38, 0, 0, 0, 480);
        q95_appbar_case("cb39", 0x954, Q95_ABM_GETSTATE, 39, 0, 0, 0, 480);
        q95_appbar_case("cb41", 0x955, Q95_ABM_GETSTATE, 41, 0, 0, 0, 480);
        q95_appbar_case("cb44", 0x956, Q95_ABM_GETSTATE, 44, 0, 0, 0, 480);
        q95_appbar_case("cb256", 0x957, Q95_ABM_GETSTATE, 0x100, 0, 0, 0, 480);
        /* Each with its own rectangle, so that the one the tray finds names its call. */
        q95_appbar_case("qpos", 0x958, Q95_ABM_QUERYPOS, 36, 1, 2, 3, 4);
        q95_appbar_case("spos", 0x959, Q95_ABM_SETPOS, 36, 5, 6, 7, 8);
        q95_appbar_case("gtp", 0x95A, Q95_ABM_GETTASKBARPOS, 36, 9, 10, 11, 12);
        DestroyWindow(fake);
    }
    if (q95_unregister != NULL) {
        q95_unregister(Q95_TRAY_CLASS, q95_instance);
    }
    probe_start("fake");
    probe_str("w", "gone");
    probe_u32("found", (DWORD) (FindWindowA(Q95_TRAY_CLASS, NULL) != NULL));
    probe_end();
}

/* ---- Q95HOOK2's child: the shell's roles taken, with ARW_HIDE -------------------------------- */

static HWND q95_hk_front;
static HWND q95_hk_u;
static HWND q95_hk_r;
static HWND q95_hk_r2;
static PROCESS_INFORMATION q95_g3_process;
static int q95_g3_spawned;

static void q95_kid_front(void)
{
    SetForegroundWindow(q95_hk_front);
    q95_pump(Q95_SETTLE_MS);
}

static int q95_kid_late(const char *what)
{
    return q95_too_late(what, Q95_KID_LATE_MS);
}

/* A window x made, shown, perhaps retitled, activated, minimized and restored, then destroyed. */
static void q95_events(const char *tag, int full)
{
    static char steps[10][16];
    HWND x;
    DWORD used = 0;

    q95_arrivals_reset();
    lstrcpyA(steps[used], tag);
    lstrcatA(steps[used], "make");
    x = q95_window("Q95 x", 0, WS_OVERLAPPEDWINDOW, 60, 260, 200, 120, NULL);
    q95_hook_name(x, "x");
    q95_name(x, 'x');
    q95_arrivals_print(steps[used++]);
    lstrcpyA(steps[used], tag);
    lstrcatA(steps[used], "show");
    ShowWindow(x, SW_SHOW);
    q95_arrivals_print(steps[used++]);
    if (full) {
        RECT rect;

        lstrcpyA(steps[used], tag);
        lstrcatA(steps[used], "title");
        SetWindowTextA(x, "Q95 x2");
        q95_arrivals_print(steps[used++]);
        lstrcpyA(steps[used], tag);
        lstrcatA(steps[used], "actf");
        SetForegroundWindow(q95_hk_front);
        q95_arrivals_print(steps[used++]);
        lstrcpyA(steps[used], tag);
        lstrcatA(steps[used], "actx");
        SetForegroundWindow(x);
        q95_arrivals_print(steps[used++]);
        lstrcpyA(steps[used], tag);
        lstrcatA(steps[used], "min");
        ShowWindow(x, SW_MINIMIZE);
        q95_arrivals_print(steps[used++]);
        GetWindowRect(x, &rect);
        probe_start("xmin");
        probe_rect("rc", &rect);
        probe_u32("vis", (DWORD) (IsWindowVisible(x) != 0));
        probe_u32("icon", (DWORD) (IsIconic(x) != 0));
        probe_end();
        lstrcpyA(steps[used], tag);
        lstrcatA(steps[used], "rest");
        ShowWindow(x, SW_RESTORE);
        q95_arrivals_print(steps[used++]);
    }
    lstrcpyA(steps[used], tag);
    lstrcatA(steps[used], "kill");
    DestroyWindow(x);
    q95_arrivals_print(steps[used++]);
    q95_unname('x');
    q95_kid_front();
}

/* The grandchild: a task list of another process; its arrivals come back through this mailbox. */
static void q95_g3_start(void)
{
    char arguments[16];
    DWORD start;

    q95_kid_ready = 0;
    q95_kid_window = NULL;
    q95_kid_gone = 0;
    lstrcpyA(arguments, Q95_W_KID " 3");
    q95_g3_spawned = probe_spawn_self(arguments, &q95_g3_process) != 0;
    start = GetTickCount();
    while (q95_g3_spawned && !q95_kid_ready && GetTickCount() - start < Q95_KID_READY_MS) {
        q95_pump(20);
    }
    q95_hook_name(q95_kid_window, "g3");
    probe_start("g3");
    probe_u32("spawn", (DWORD) q95_g3_spawned);
    probe_u32("ready", (DWORD) q95_kid_ready);
    if (q95_kid_ready) {
        if (q95_kid_window != NULL &&
            (q95_kid_answer & 0xFFFF) == ((DWORD) q95_kid_window & 0xFFFF)) {
            probe_str("r", "hwnd");
        } else {
            probe_s32("r", (long) q95_kid_answer);
        }
    }
    probe_end();
}

static void q95_g3_end(void)
{
    DWORD start = GetTickCount();
    DWORD code = 0;
    int killed = 0;

    if (!q95_g3_spawned) {
        return;
    }
    if (q95_kid_window != NULL && IsWindow(q95_kid_window)) {
        PostMessageA(q95_kid_window, Q95_BYE, 0, 0);
    }
    while (!q95_kid_gone && GetTickCount() - start < Q95_KID_READY_MS) {
        q95_pump(20);
    }
    code = q95_wait_child(q95_g3_process.hProcess, Q95_KID_READY_MS, q95_hk_front, &killed);
    CloseHandle(q95_g3_process.hThread);
    CloseHandle(q95_g3_process.hProcess);
    q95_g3_spawned = 0;
    probe_start("g3end");
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    if (q95_kid_gone) {
        probe_s32("r", (long) q95_kid_gone_answer);
    } else {
        probe_str("r", "none");
    }
    probe_end();
}

/* What HSHELL_TASKMAN's lParam is, against every window it might be. */
static void q95_taskman_line(const char *tag, int seen, HWND named, HWND front, HWND under,
                             POINT point)
{
    HWND desk = GetDesktopWindow();
    HWND box = FindWindowA(Q95_SWITCH_CLASS, NULL);
    HWND menu = FindWindowA(Q95_MENU_CLASS, NULL);
    char class_name[25];
    DWORD value = (DWORD) named;

    class_name[0] = '\0';
    if (seen && named != NULL && IsWindow(named)) {
        q95_class(named, class_name, sizeof(class_name));
    }
    probe_start("tml");
    probe_str("s", tag);
    probe_u32("seen", (DWORD) seen);
    if (seen) {
        probe_str("l", q95_hook_label(value));
        probe_str("cls", class_name[0] != '\0' ? class_name : "-");
        probe_u32("desk", (DWORD) (value == (DWORD) desk));
        probe_u32("sw", (DWORD) (box != NULL && value == (DWORD) box));
        probe_u32("mn", (DWORD) (menu != NULL && value == (DWORD) menu));
        probe_u32("fg", (DWORD) (front != NULL && value == (DWORD) front));
        probe_u32("pt", (DWORD) (under != NULL && value == (DWORD) under));
        probe_u32("own", (DWORD) q95_ours(named));
    }
    probe_end();
    probe_start("tmp");
    probe_str("s", tag);
    probe_point("pt", point.x, point.y);
    q95_who("under", under);
    q95_who("fg", front);
    probe_end();
}

/* Ctrl+Esc from f, the pointer where the step put it: Task Manager waited for, the lParam named. */
static void q95_ctrl_escape(const char *tag)
{
    HWND taskman = NULL;
    HWND front;
    HWND under;
    HWND named = NULL;
    POINT point;
    DWORD start;
    DWORD found_at = 0;
    LONG index;
    int seen = 0;

    q95_kid_front();
    front = GetForegroundWindow();
    GetCursorPos(&point);
    probe_quiet++;
    under = WindowFromPoint(point);
    probe_quiet--;
    q95_arrivals_reset();
    probe_phase(tag);
    q95_tracing = 1;
    probe_in_chord(VK_CONTROL, VK_ESCAPE);
    start = GetTickCount();
    while (GetTickCount() - start < Q95_NO_TASKMAN_MS) {
        q95_pump(50);
        taskman = FindWindowA(Q95_TASKMAN_CLASS, NULL);
        if (taskman != NULL) {
            found_at = GetTickCount() - start;
            q95_pump(600);
            break;
        }
    }
    q95_tracing = 0;
    probe_phase("idle");
    probe_start("tmk");
    probe_str("s", tag);
    probe_u32("found", (DWORD) (taskman != NULL));
    probe_u32("half", q95_halves(found_at));
    q95_who("fg", GetForegroundWindow());
    probe_end();
    for (index = 0; index < q95_arrival_count; index++) {
        const Q95Arrival *arrival = &q95_arrivals[index];

        if (arrival->message == q95_msg_shellhook &&
            ((DWORD) arrival->code & 0x7FFF) == Q95_HSHELL_TASKMAN) {
            named = (HWND) arrival->lparam;
            seen = 1;
            break;
        }
    }
    q95_taskman_line(tag, seen, named, front, under, point);
    q95_arrivals_print(tag);
    if (taskman != NULL) {
        q95_taskman_close(taskman, tag);
        q95_arrivals_print("tmgone");
    }
    q95_kid_front();
}

/* A grandchild that ends holding the activation while r is the shell window. */
static void q95_exiter(void)
{
    PROCESS_INFORMATION process;
    char arguments[16];
    DWORD code;
    int killed = 0;

    q95_kid_windows[2] = NULL;
    lstrcpyA(arguments, Q95_W_KID " 7");
    if (!probe_spawn_self(arguments, &process)) {
        probe_start("exiter");
        probe_str("r", "nospawn");
        probe_end();
        return;
    }
    code = q95_wait_child(process.hProcess, 5000, q95_hk_front, &killed);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    q95_pump(300);
    q95_hook_name(q95_kid_windows[2], "e");
    probe_start("exiter");
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_u32("win", (DWORD) (q95_kid_windows[2] != NULL));
    q95_who("fg", GetForegroundWindow());
    q95_who("act", GetActiveWindow());
    probe_end();
    q95_arrivals_print("exit");
}

/* Type 3 again: the same window, another, and another process's. */
static void q95_type3_again(void)
{
    q95_arrivals_reset();
    q95_register_line("r", q95_hk_r, 3);
    q95_register_line("r", q95_hk_r, 4);
    q95_register_line("r", q95_hk_r, 3);
    q95_register_line("r2", q95_hk_r2, 3);
    q95_register_line("r", q95_hk_r, 4);
    q95_arrivals_print("t3x");
    q95_g3_start();
    q95_register_line("r", q95_hk_r, 4);
    q95_events("x3", 0);
    if (!q95_kid_late("ce3x")) {
        q95_ctrl_escape("ce3x");
    }
    q95_register_line("r", q95_hk_r, 0);
    q95_events("x3r", 0);
    q95_register_line("r2", q95_hk_r2, 0);
    q95_events("x3g", 0);
    q95_g3_end();
    q95_register_line("r", q95_hk_r, 4);
}

/* HSHELL_TASKMAN's lParam with the pointer on u, a window of no role, then in the corner. */
static void q95_taskman_part(void)
{
    RECT rect;

    q95_register_line("r", q95_hk_r, 3);
    GetWindowRect(q95_hk_u, &rect);
    probe_in_move((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
    q95_pump(Q95_DROP_MS);
    q95_ctrl_escape("tmu");
    if (!q95_kid_late("tmc")) {
        probe_in_move(639, 0);
        q95_pump(Q95_DROP_MS);
        q95_ctrl_escape("tmc");
    }
    probe_in_park();
    q95_register_line("r", q95_hk_r, 0);
}

/* g, styled as Explorer's Progman, at the bottom, activated by SetForegroundWindow or by y going.
 */
static void q95_progman_case(const char *tag, int fallback)
{
    HWND y = NULL;

    q95_tracing = 0;
    q95_kid_front();
    if (fallback) {
        SetForegroundWindow(q95_g);
        q95_pump(Q95_STEP_MS);
        y = q95_window("Q95 y", 0, WS_OVERLAPPEDWINDOW, 200, 200, 200, 120, NULL);
        q95_name(y, 'y');
        ShowWindow(y, SW_SHOWNORMAL);
        SetForegroundWindow(y);
        q95_pump(Q95_STEP_MS);
    }
    SetWindowPos(q95_g, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    q95_pump(Q95_SETTLE_MS);
    probe_start("case");
    probe_str("c", tag);
    probe_str("act", fallback ? "destroy_y" : "setfg");
    probe_end();
    q95_state_line(tag, "pre");
    q95_arrivals_reset();
    probe_phase(tag);
    q95_tracing = 1;
    if (fallback) {
        DestroyWindow(y);
    } else {
        SetForegroundWindow(q95_g);
    }
    q95_pump(Q95_AFTER_MS);
    q95_tracing = 0;
    probe_phase("idle");
    q95_state_line(tag, "post");
    q95_arrivals_print(tag);
    if (y != NULL) {
        q95_unname('y');
    }
    q95_kid_front();
}

static void q95_progman_part(void)
{
    RECT rect;

    q95_g = CreateWindowExA(WS_EX_TOOLWINDOW, Q95_CLASS, "Q95 g",
                            WS_POPUP | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, 0, 0, 640, 480, NULL,
                            NULL, q95_instance, NULL);
    q95_name(q95_g, 'g');
    q95_hook_name(q95_g, "g");
    ShowWindow(q95_g, SW_SHOWNOACTIVATE);
    SetWindowPos(q95_g, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    q95_pump(Q95_SETTLE_MS);
    GetWindowRect(q95_g, &rect);
    probe_start("pgw");
    probe_hex("st", (DWORD) GetWindowLongA(q95_g, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(q95_g, GWL_EXSTYLE));
    probe_rect("rc", &rect);
    probe_end();
    q95_register_line("g", q95_g, 2);
    if (q95_metrics_known) {
        q95_metrics_set("off", q95_metrics_saved.iArrange);
    }
    q95_progman_case("pg2", 0);
    if (q95_metrics_known) {
        q95_metrics_set("hide", q95_metrics_saved.iArrange | Q95_ARW_HIDE);
    }
    q95_progman_case("pg2h", 0);
    if (!q95_kid_late("pg2y")) {
        q95_progman_case("pg2y", 1);
    }
    q95_register_line("g", q95_g, 0);
    if (!q95_kid_late("pg0h")) {
        q95_progman_case("pg0h", 0);
    }
    q95_drop(&q95_g, 'g');
}

static void q95_kid_hook(void)
{
    HWND parent_box = FindWindowA(Q95_BOX_CLASS, NULL);
    HWND parent_front;

    q95_id = Q95_HOOK_ID;
    q95_started = GetTickCount();
    probe_begin(Q95_HOOK_ID);
    probe_in_init(Q95_HOOK_ID);
    q95_bind();
    q95_shell_messages();
    q95_register(Q95_CLASS, q95_proc, IDI_APPLICATION);
    q95_register(Q95_RECV_CLASS, q95_recv_proc, NULL);
    q95_register(Q95_KBOX_CLASS, q95_box_proc, NULL);
    q95_box = q95_make_box(Q95_KBOX_CLASS);
    q95_hk_front = q95_window("Q95 f", 0, WS_OVERLAPPEDWINDOW, 380, 240, 220, 140, NULL);
    q95_hk_u = q95_window("Q95 u", 0, WS_OVERLAPPEDWINDOW, 40, 300, 160, 100, NULL);
    q95_hk_r = CreateWindowA(Q95_RECV_CLASS, "Q95 r", WS_OVERLAPPEDWINDOW, 20, 20, 120, 80, NULL,
                             NULL, q95_instance, NULL);
    q95_hk_r2 = CreateWindowA(Q95_RECV_CLASS, "Q95 r2", WS_OVERLAPPEDWINDOW, 20, 120, 120, 80, NULL,
                              NULL, q95_instance, NULL);
    q95_recv_second = q95_hk_r2;
    q95_name(q95_hk_front, 'f');
    q95_name(q95_hk_u, 'u');
    q95_name(q95_hk_r, 'r');
    q95_name(q95_hk_r2, 'q');
    q95_hook_name(q95_hk_r, "r");
    q95_hook_name(q95_hk_r2, "r2");
    q95_hook_name(q95_hk_front, "f");
    q95_hook_name(q95_hk_u, "u");
    if (parent_box != NULL) {
        PostMessageA(parent_box, Q95_KID_R, 0, (LPARAM) q95_hk_r);
        PostMessageA(parent_box, Q95_KID_R, 1, (LPARAM) q95_hk_r2);
    }
    ShowWindow(q95_hk_front, SW_SHOWNORMAL);
    ShowWindow(q95_hk_u, SW_SHOWNOACTIVATE);
    q95_kid_front();
    probe_phase("hook");
    probe_start("hkmsg");
    probe_u32("reg", (DWORD) (q95_msg_shellhook >= 0xC000));
    probe_u32("four", (DWORD) (q95_msg_created >= 0xC000 && q95_msg_destroyed >= 0xC000 &&
                               q95_msg_activate >= 0xC000));
    probe_u32("box", (DWORD) (parent_box != NULL));
    probe_u32("fn", (DWORD) (q95_shell_hook != NULL));
    probe_end();
    if (q95_shell_hook != NULL && q95_hk_front != NULL && q95_hk_r != NULL && q95_hk_r2 != NULL) {
        q95_hide_minimized();
        if (!q95_kid_late("t3x")) {
            q95_type3_again();
        }
        if (!q95_kid_late("t2h")) {
            q95_arrivals_reset();
            q95_register_line("r", q95_hk_r, 2);
            q95_events("t2h", 1);
            if (!q95_kid_late("exit")) {
                q95_exiter();
                q95_kid_front();
                q95_arrivals_print("refront");
            }
            q95_register_line("r", q95_hk_r, 0);
            q95_arrivals_print("t2off");
        }
        if (!q95_kid_late("tm")) {
            q95_taskman_part();
        }
        if (!q95_kid_late("pg")) {
            q95_progman_part();
        }
        /* Nothing of this child's stays registered. */
        q95_register_line("r", q95_hk_r, 0);
        q95_register_line("r2", q95_hk_r2, 0);
        q95_metrics_back("back");
    }
    /* The activation back to the parent's window before this child's last one goes. */
    DestroyWindow(q95_hk_r2);
    DestroyWindow(q95_hk_r);
    DestroyWindow(q95_hk_u);
    parent_front = FindWindowA(Q95_CLASS, "Q95 a");
    if (parent_front != NULL) {
        SetForegroundWindow(parent_front);
        q95_pump(Q95_STEP_MS);
    }
    DestroyWindow(q95_hk_front);
    DestroyWindow(q95_box);
    q95_pump(Q95_STEP_MS);
    probe_exit(0);
}

static void q95_hook_entry(void)
{
    PROCESS_INFORMATION process;
    char arguments[16];
    DWORD code = 0;
    DWORD spent;
    int killed = 0;
    HWND taskman;

    q95_shared_classes();
    q95_a = q95_window("Q95 a", 0, WS_OVERLAPPEDWINDOW, 40, 60, 220, 140, NULL);
    q95_name(q95_a, 'a');
    ShowWindow(q95_a, SW_SHOWNORMAL);
    SetForegroundWindow(q95_a);
    probe_in_park();
    q95_pump(Q95_SETTLE_MS);
    q95_key_save();
    q95_metrics_known = q95_metrics_get(&q95_metrics_saved);
    q95_metrics_line("start");
    q95_appbar_part();
    q95_kid_windows[0] = NULL;
    q95_kid_windows[1] = NULL;
    lstrcpyA(arguments, Q95_W_KID " 2");
    /* The child writes its own lines; this one writes nothing until it has ended. */
    if (!probe_spawn_self(arguments, &process)) {
        probe_start("kid");
        probe_str("r", "nospawn");
        probe_end();
    } else {
        spent = GetTickCount() - q95_started;
        code = q95_wait_child(process.hProcess,
                              spent < Q95_HOOK_KID_LIMIT_MS ? Q95_HOOK_KID_LIMIT_MS - spent : 1000,
                              q95_a, &killed);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        q95_pump(Q95_SETTLE_MS);
        probe_start("kid");
        probe_hex("code", code);
        probe_u32("killed", (DWORD) killed);
        probe_end();
    }
    taskman = FindWindowA(Q95_TASKMAN_CLASS, NULL);
    if (taskman != NULL) {
        q95_taskman_close(taskman, "tidy");
    }
    q95_metrics_back("tidy");
    if (killed) {
        q95_drop_dead(q95_kid_windows[0]);
        q95_drop_dead(q95_kid_windows[1]);
    }
    q95_tidy_shell();
    q95_key_restore();
    q95_drop(&q95_a, 'a');
    DestroyWindow(q95_box);
    q95_pump(Q95_DROP_MS);
}

/* ---- Q95MINR: HSHELL_GETMINRECT to listeners elsewhere --------------------------------------- */

#define Q95_MIN_SHOW 0
#define Q95_MIN_PLACE 1
#define Q95_MIN_SYSCOMMAND 2
#define Q95_MIN_CLOSE 3
#define Q95_MIN_THIRD 4

typedef struct Q95MinCase
{
    const char *thread_tag;
    const char *process_tag;
    int how;
} Q95MinCase;

static const Q95MinCase q95_min_cases[] = {
    {"sw1", "sw2", Q95_MIN_SHOW},       {"wp1", "wp2", Q95_MIN_PLACE},
    {"sc1", "sc2", Q95_MIN_SYSCOMMAND}, {"cw1", "cw2", Q95_MIN_CLOSE},
    {"t31", "t32", Q95_MIN_THIRD},
};

static HWND q95_mw;
static PROCESS_INFORMATION q95_l2_process;
static int q95_l2_spawned;
static HWND q95_l2;

/* An order to the third thread, waited for with this thread's messages pumped. */
static void q95_t3_order(WPARAM what)
{
    ResetEvent(q95_t3_done);
    q95_t3_el = 0;
    PostMessageA(q95_w3, Q95_T3_DO, what, 0);
    q95_wait_event(q95_t3_done, Q95_T3_WAIT_MS);
}

static DWORD q95_minimize(int how, HWND window)
{
    DWORD start = GetTickCount();
    WINDOWPLACEMENT place;

    switch (how) {
        case Q95_MIN_SHOW:
            ShowWindow(window, SW_MINIMIZE);
            break;
        case Q95_MIN_PLACE:
            probe_zero(&place, sizeof(place));
            place.length = sizeof(place);
            GetWindowPlacement(window, &place);
            place.showCmd = SW_SHOWMINIMIZED;
            SetWindowPlacement(window, &place);
            break;
        case Q95_MIN_SYSCOMMAND:
            SendMessageA(window, WM_SYSCOMMAND, SC_MINIMIZE, 0);
            break;
        case Q95_MIN_CLOSE:
            CloseWindow(window);
            break;
        default:
            q95_t3_order(1);
            return q95_t3_el;
    }
    return GetTickCount() - start;
}

static void q95_min_line(const char *tag, const char *listener, const char *what, DWORD el,
                         HWND target)
{
    RECT rect;

    GetWindowRect(target, &rect);
    probe_start("mr");
    probe_str("c", tag);
    probe_str("l", listener);
    probe_str("p", what);
    probe_u32("eh", q95_halves(el));
    probe_u32("icon", (DWORD) (IsIconic(target) != 0));
    probe_u32("vis", (DWORD) (IsWindowVisible(target) != 0));
    probe_rect("rc", &rect);
    probe_end();
}

/* A window minimized one way and restored, each with what the listener was told. */
static void q95_min_case(const char *tag, const char *listener, int how)
{
    HWND target = how == Q95_MIN_THIRD ? q95_w3 : q95_mw;
    char phase[12];
    DWORD start;
    DWORD el;

    if (how != Q95_MIN_THIRD) {
        SetForegroundWindow(q95_mw);
        q95_pump(Q95_STEP_MS);
    }
    q95_arrivals_reset();
    el = q95_minimize(how, target);
    q95_pump(Q95_AFTER_MS);
    q95_min_line(tag, listener, "min", el, target);
    lstrcpyA(phase, tag);
    lstrcatA(phase, "m");
    q95_arrivals_print(phase);
    if (how == Q95_MIN_THIRD) {
        q95_t3_order(2);
        el = q95_t3_el;
    } else {
        start = GetTickCount();
        ShowWindow(target, SW_RESTORE);
        el = GetTickCount() - start;
    }
    q95_pump(Q95_AFTER_MS);
    q95_min_line(tag, listener, "res", el, target);
    lstrcpyA(phase, tag);
    lstrcatA(phase, "r");
    q95_arrivals_print(phase);
}

static void q95_listen_line(const char *listener, DWORD type, DWORD answer, HWND window)
{
    probe_start("lreg");
    probe_str("l", listener);
    probe_u32("t", type);
    probe_set("w", window);
    if (window != NULL && (answer & 0xFFFF) == ((DWORD) window & 0xFFFF)) {
        probe_str("r", "hwnd");
    } else {
        probe_s32("r", (long) answer);
    }
    probe_end();
}

static void q95_l1_start(void)
{
    q95_listen_event = CreateEventA(NULL, FALSE, FALSE, NULL);
    q95_listen_rect_set(100, 456, 260, 480);
    q95_l1 = NULL;
    q95_l1_thread =
        q95_listen_event != NULL ? CreateThread(NULL, 0, q95_l1_main, NULL, 0, &q95_l1_tid) : NULL;
    if (q95_l1_thread != NULL) {
        q95_wait_event(q95_listen_event, 5000);
    }
    q95_hook_name(q95_l1, "l1");
    q95_listen_line("l1", 1, q95_listen_answer, q95_l1);
}

/* The other thread's listener told to give up its type, or to take it again. */
static void q95_l1_order(UINT order)
{
    if (q95_l1 == NULL) {
        return;
    }
    ResetEvent(q95_listen_event);
    PostMessageA(q95_l1, order, 0, 0);
    q95_wait_event(q95_listen_event, 3000);
    q95_listen_line("l1", order == Q95_UNREG ? 0UL : 1UL, q95_listen_answer, q95_l1);
}

static void q95_l1_end(void)
{
    if (q95_l1 != NULL && IsWindow(q95_l1)) {
        PostMessageA(q95_l1, Q95_BYE, 0, 0);
    }
    if (q95_l1_thread != NULL) {
        DWORD start = GetTickCount();

        while (WaitForSingleObject(q95_l1_thread, 20) != WAIT_OBJECT_0 &&
               GetTickCount() - start < 3000) {
            q95_pump(0);
        }
        CloseHandle(q95_l1_thread);
        q95_l1_thread = NULL;
    }
    if (q95_listen_event != NULL) {
        CloseHandle(q95_listen_event);
        q95_listen_event = NULL;
    }
    q95_l1 = NULL;
}

static void q95_l2_start(void)
{
    char arguments[16];
    DWORD start;

    q95_kid_ready = 0;
    q95_kid_window = NULL;
    lstrcpyA(arguments, Q95_W_KID " 4");
    q95_l2_spawned = probe_spawn_self(arguments, &q95_l2_process) != 0;
    start = GetTickCount();
    while (q95_l2_spawned && !q95_kid_ready && GetTickCount() - start < Q95_KID_READY_MS) {
        q95_pump(20);
    }
    q95_l2 = q95_kid_window;
    q95_hook_name(q95_l2, "l2");
    q95_listen_line("l2", 1, q95_kid_ready ? q95_kid_answer : 0xFFFFFFFFUL, q95_l2);
}

static void q95_l2_end(void)
{
    DWORD code;
    int killed = 0;

    if (!q95_l2_spawned) {
        return;
    }
    if (q95_l2 != NULL && IsWindow(q95_l2)) {
        PostMessageA(q95_l2, Q95_BYE, 0, 0);
    }
    code = q95_wait_child(q95_l2_process.hProcess, Q95_KID_READY_MS, q95_mw, &killed);
    CloseHandle(q95_l2_process.hThread);
    CloseHandle(q95_l2_process.hProcess);
    q95_l2_spawned = 0;
    probe_start("kid");
    probe_str("s", "l2");
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
    if (killed) {
        q95_drop_dead(q95_l2);
    }
    q95_l2 = NULL;
}

static void q95_t3_start(void)
{
    DWORD id;

    q95_t3_done = CreateEventA(NULL, TRUE, FALSE, NULL);
    q95_w3 = NULL;
    q95_t3_thread = q95_t3_done != NULL ? CreateThread(NULL, 0, q95_t3_main, NULL, 0, &id) : NULL;
    if (q95_t3_thread != NULL) {
        q95_wait_event(q95_t3_done, 5000);
    }
    q95_name(q95_w3, '3');
    q95_hook_name(q95_w3, "w3");
}

static void q95_t3_end(void)
{
    if (q95_w3 != NULL && IsWindow(q95_w3)) {
        PostMessageA(q95_w3, Q95_BYE, 0, 0);
    }
    if (q95_t3_thread != NULL) {
        DWORD start = GetTickCount();

        while (WaitForSingleObject(q95_t3_thread, 20) != WAIT_OBJECT_0 &&
               GetTickCount() - start < 3000) {
            q95_pump(0);
        }
        CloseHandle(q95_t3_thread);
        q95_t3_thread = NULL;
    }
    if (q95_t3_done != NULL) {
        CloseHandle(q95_t3_done);
        q95_t3_done = NULL;
    }
    q95_w3 = NULL;
    q95_unname('3');
}

static void q95_sleep_line(const char *tag, const char *what, DWORD el)
{
    probe_start("sl");
    probe_str("c", tag);
    probe_str("p", what);
    probe_u32("el", el);
    probe_u32("eh", q95_halves(el));
    probe_u32("icon", (DWORD) (IsIconic(q95_mw) != 0));
    probe_end();
}

/* The other thread's listener asleep for 5 s as this thread minimizes its window. */
static void q95_sleep_case(const char *tag)
{
    char phase[12];
    DWORD start;
    DWORD el;

    SetForegroundWindow(q95_mw);
    q95_pump(Q95_STEP_MS);
    q95_arrivals_reset();
    PostMessageA(q95_l1, Q95_SLEEP, Q95_SLEEP_MS, 0);
    q95_pump(Q95_DROP_MS);
    start = GetTickCount();
    ShowWindow(q95_mw, SW_MINIMIZE);
    el = GetTickCount() - start;
    q95_sleep_line(tag, "min", el);
    /* What the listener is told once it wakes counts too. */
    while (GetTickCount() - q95_case_start < Q95_SLEEP_MS + 600) {
        q95_pump(50);
    }
    lstrcpyA(phase, tag);
    lstrcatA(phase, "m");
    q95_arrivals_print(phase);
    start = GetTickCount();
    ShowWindow(q95_mw, SW_RESTORE);
    el = GetTickCount() - start;
    q95_pump(Q95_AFTER_MS);
    q95_sleep_line(tag, "res", el);
    lstrcpyA(phase, tag);
    lstrcatA(phase, "r");
    q95_arrivals_print(phase);
}

/*
 * Q95MINR: each way of minimizing with the listener on another thread, then
 * on another process. Q95MSLP: the other thread's listener asleep, twice.
 */
static void q95_minrect_entry(int sleeping)
{
    DWORD index;

    q95_shared_classes();
    q95_register(Q95_LISTEN_CLASS, q95_listen_proc, NULL);
    q95_register(Q95_PLAIN_CLASS, q95_plain_proc, IDI_APPLICATION);
    q95_shell_messages();
    q95_mw = q95_window("Q95 w", 0, WS_OVERLAPPEDWINDOW, 100, 100, 220, 140, NULL);
    q95_name(q95_mw, 'w');
    q95_hook_name(q95_mw, "w");
    ShowWindow(q95_mw, SW_SHOWNORMAL);
    SetForegroundWindow(q95_mw);
    probe_in_park();
    q95_pump(Q95_SETTLE_MS);
    q95_hide_minimized();
    if (!sleeping) {
        q95_t3_start();
    }
    q95_l1_start();
    if (sleeping) {
        /* Timed cases run twice. */
        if (!q95_too_late("sl1", Q95_LATE_MS)) {
            q95_sleep_case("sl1");
        }
        if (!q95_too_late("sl2", Q95_LATE_MS)) {
            q95_sleep_case("sl2");
        }
    } else {
        for (index = 0; index < sizeof(q95_min_cases) / sizeof(q95_min_cases[0]); index++) {
            if (q95_too_late(q95_min_cases[index].thread_tag, Q95_LATE_MS)) {
                continue;
            }
            q95_min_case(q95_min_cases[index].thread_tag, "l1", q95_min_cases[index].how);
        }
        q95_l1_order(Q95_UNREG);
        q95_l2_start();
        for (index = 0; index < sizeof(q95_min_cases) / sizeof(q95_min_cases[0]); index++) {
            if (q95_too_late(q95_min_cases[index].process_tag, Q95_LATE_MS)) {
                continue;
            }
            q95_min_case(q95_min_cases[index].process_tag, "l2", q95_min_cases[index].how);
        }
        q95_l2_end();
    }
    q95_l1_end();
    q95_t3_end();
    q95_metrics_back("back");
    q95_drop(&q95_mw, 'w');
    DestroyWindow(q95_box);
    q95_pump(Q95_DROP_MS);
}

/* ---- Q95ARRG: ArrangeIconicWindows with ARW_HIDE, and processes that end with windows up ----- */

static HWND q95_iconic[Q95_ICONIC];
static const char *const q95_iconic_names[Q95_ICONIC] = {"i1", "i2", "i3", "i4", "i5", "i6"};

static void q95_icon_line(const char *tag, DWORD index)
{
    RECT rect;
    WINDOWPLACEMENT place;
    HWND window = q95_iconic[index];

    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    probe_zero(&place, sizeof(place));
    place.length = sizeof(place);
    GetWindowPlacement(window, &place);
    probe_start("aicw");
    probe_str("f", tag);
    probe_str("w", q95_iconic_names[index]);
    probe_rect("rc", &rect);
    probe_u32("i", (DWORD) (IsIconic(window) != 0));
    probe_u32("v", (DWORD) (IsWindowVisible(window) != 0));
    probe_point("min", place.ptMinPosition.x, place.ptMinPosition.y);
    probe_end();
}

static void q95_pm_line(const char *tag, HWND manager)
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

/* ArrangeIconicWindows on the desktop with @p ours of this program's windows iconic. */
static void q95_arrange_count(const char *tag, DWORD ours, HWND manager)
{
    char pre[12];
    UINT answer;
    DWORD error;
    DWORD index;

    lstrcpyA(pre, tag);
    lstrcatA(pre, "pre");
    for (index = 0; index < ours; index++) {
        q95_icon_line(pre, index);
    }
    q95_pm_line(pre, manager);
    SetLastError(0x9595);
    answer = ArrangeIconicWindows(GetDesktopWindow());
    error = GetLastError();
    q95_pump(Q95_SETTLE_MS);
    probe_start("aic");
    probe_str("f", tag);
    probe_u32("r", answer);
    q95_error_field(error);
    probe_u32("ours", ours);
    probe_end();
    for (index = 0; index < ours; index++) {
        q95_icon_line(tag, index);
    }
    q95_pm_line(tag, manager);
}

static void q95_arrange_part(HWND manager)
{
    char title[8];
    DWORD index;

    for (index = 0; index < Q95_ICONIC; index++) {
        lstrcpyA(title, "Q95 i1");
        title[5] = (char) ('1' + index);
        q95_iconic[index] = q95_window(title, 0, WS_OVERLAPPEDWINDOW, 300 + 20 * (long) index,
                                       60 + 20 * (long) index, 160, 100, NULL);
        q95_name(q95_iconic[index], (char) ('i' + index));
        ShowWindow(q95_iconic[index], SW_SHOWNOACTIVATE);
    }
    q95_pump(Q95_SETTLE_MS);
    q95_arrange_count("a0", 0, manager);
    for (index = 0; index < Q95_ICONIC; index++) {
        ShowWindow(q95_iconic[index], SW_SHOWMINNOACTIVE);
        if (index == 2 || index == 3 || index == 5) {
            q95_pump(Q95_SETTLE_MS);
            q95_arrange_count(index == 2 ? "a3" : index == 3 ? "a4" : "a6", index + 1, manager);
        }
    }
    for (index = Q95_ICONIC; index > 0; index--) {
        DestroyWindow(q95_iconic[index - 1]);
        q95_iconic[index - 1] = NULL;
        q95_unname((char) ('i' + index - 1));
    }
    q95_pump(Q95_DROP_MS);
}

/* A child with two windows shown, ended by its own ExitProcess or by TerminateProcess. */
static void q95_ending(const char *tag, DWORD role)
{
    PROCESS_INFORMATION process;
    char arguments[16];
    char phase[12];
    DWORD start;
    DWORD code = 0;
    DWORD length;
    int killed = 0;
    HWND front;

    q95_kid_windows[0] = NULL;
    q95_kid_windows[1] = NULL;
    lstrcpyA(arguments, Q95_W_KID " ");
    length = (DWORD) lstrlenA(arguments);
    arguments[length] = (char) ('0' + role);
    arguments[length + 1] = '\0';
    if (!probe_spawn_self(arguments, &process)) {
        probe_start("kid");
        probe_str("s", tag);
        probe_str("r", "nospawn");
        probe_end();
        return;
    }
    start = GetTickCount();
    while ((q95_kid_windows[0] == NULL || q95_kid_windows[1] == NULL) &&
           GetTickCount() - start < Q95_KID_READY_MS) {
        q95_pump(20);
    }
    q95_hook_name(q95_kid_windows[0], "k1");
    q95_hook_name(q95_kid_windows[1], "k2");
    q95_name(q95_kid_windows[0], '1');
    q95_name(q95_kid_windows[1], '2');
    q95_pump(Q95_SETTLE_MS);
    lstrcpyA(phase, tag);
    lstrcatA(phase, "show");
    q95_arrivals_print(phase);
    q95_state_line(tag, "pre");
    /* Never ended while it holds the activation: see the header. */
    front = GetForegroundWindow();
    if (front != NULL && (front == q95_kid_windows[0] || front == q95_kid_windows[1])) {
        SetForegroundWindow(q95_a);
        q95_pump(Q95_STEP_MS);
    }
    if (role == Q95_KID_EXIT) {
        PostMessageA(q95_kid_windows[0], Q95_GO, 0, 0);
        code = q95_wait_child(process.hProcess, Q95_KID_READY_MS, q95_a, &killed);
    } else {
        TerminateProcess(process.hProcess, 0x9595);
        WaitForSingleObject(process.hProcess, 3000);
        GetExitCodeProcess(process.hProcess, &code);
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    q95_pump(Q95_AFTER_MS);
    lstrcpyA(phase, tag);
    lstrcatA(phase, "end");
    q95_arrivals_print(phase);
    probe_start("kid");
    probe_str("s", tag);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_u32("w1", (DWORD) (q95_kid_windows[0] != NULL && IsWindow(q95_kid_windows[0])));
    probe_u32("w2", (DWORD) (q95_kid_windows[1] != NULL && IsWindow(q95_kid_windows[1])));
    probe_end();
    q95_state_line(tag, "post");
    q95_unname('1');
    q95_unname('2');
}

static void q95_arrange_entry(void)
{
    HWND manager;
    RECT before;
    RECT after;
    int moved = 0;
    int back = 0;

    q95_shared_classes();
    q95_register(Q95_RECV_CLASS, q95_recv_proc, NULL);
    q95_shell_messages();
    q95_a = q95_window("Q95 a", 0, WS_OVERLAPPEDWINDOW, 40, 60, 220, 140, NULL);
    q95_name(q95_a, 'a');
    ShowWindow(q95_a, SW_SHOWNORMAL);
    SetForegroundWindow(q95_a);
    probe_in_park();
    q95_pump(Q95_SETTLE_MS);
    manager = FindWindowA("Progman", NULL);
    SetRect(&before, 0, 0, 0, 0);
    if (manager != NULL) {
        GetWindowRect(manager, &before);
    }
    q95_hide_minimized();
    if (!q95_too_late("arrange", Q95_LATE_MS)) {
        q95_arrange_part(manager);
    }
    q95_recv_l0 = CreateWindowA(Q95_RECV_CLASS, "Q95 l0", WS_OVERLAPPEDWINDOW, 20, 20, 120, 80,
                                NULL, NULL, q95_instance, NULL);
    q95_hook_name(q95_recv_l0, "l0");
    q95_register_line("l0", q95_recv_l0, 1);
    q95_arrivals_reset();
    if (!q95_too_late("kx", Q95_LATE_MS)) {
        q95_ending("kx", Q95_KID_EXIT);
    }
    if (!q95_too_late("kt", Q95_LATE_MS)) {
        q95_ending("kt", Q95_KID_KILLED);
    }
    q95_register_line("l0", q95_recv_l0, 0);
    DestroyWindow(q95_recv_l0);
    q95_recv_l0 = NULL;
    q95_metrics_back("back");
    /* Program Manager's icon where it was found, should anything have moved it. */
    if (manager != NULL && IsWindow(manager)) {
        GetWindowRect(manager, &after);
        moved = after.left != before.left || after.top != before.top;
        if (moved) {
            SetWindowPos(manager, NULL, before.left, before.top, 0, 0,
                         SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            GetWindowRect(manager, &after);
            back = after.left == before.left && after.top == before.top;
        }
        probe_start("restore");
        probe_str("what", "pmicon");
        probe_u32("moved", (DWORD) moved);
        probe_u32("restored", (DWORD) (!moved || back));
        probe_end();
    }
    q95_drop(&q95_a, 'a');
    DestroyWindow(q95_box);
    q95_pump(Q95_DROP_MS);
}

/* ---- the entry ---------------------------------------------------------------------------- */

static void q95_begin(const char *id)
{
    q95_id = id;
    q95_started = GetTickCount();
    probe_begin(id);
    probe_in_init(id);
    probe_env("start");
    q95_bind();
    q95_bind_line();
}

static void q95_children(void)
{
    DWORD role = probe_argument_hex(Q95_W_KID);

    switch (role) {
        case Q95_KID_TYPES:
            q95_kid_types();
            break;
        case Q95_KID_HOOK:
            q95_kid_hook();
            break;
        case Q95_KID_G3:
            q95_kid_g3();
            break;
        case Q95_KID_LISTEN:
            q95_kid_listen();
            break;
        case Q95_KID_EXIT:
        case Q95_KID_KILLED:
            q95_kid_shown(role);
            break;
        case Q95_KID_EXITER:
            q95_kid_exiter();
            break;
        default:
            break;
    }
    ExitProcess(Q95_CODE | 0xEF);
}

void w95t_entry(void)
{
    char depth[8];

    probe_no_fault_box();
    q95_instance = GetModuleHandleA(NULL);
    q95_main_tid = GetCurrentThreadId();
    q95_started = GetTickCount();
    if (probe_has_argument(Q95_W_PEER)) {
        q95_peer();
    }
    if (probe_has_argument(Q95_W_KID)) {
        q95_children();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q95_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q95_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q95_DEPTH, "1");
    if (probe_has_argument(Q95_W_ACT2)) {
        q95_begin(Q95_ACT3_ID);
        q95_act2_entry();
    } else if (probe_has_argument(Q95_W_ACT)) {
        q95_begin(Q95_ACT_ID);
        q95_act_entry();
    } else if (probe_has_argument(Q95_W_OWNER)) {
        q95_begin(Q95_OWN_ID);
        q95_owner_entry();
    } else if (probe_has_argument(Q95_W_TYPES)) {
        q95_begin(Q95_TYPES_ID);
        q95_types_entry();
    } else if (probe_has_argument(Q95_W_SWITCH)) {
        q95_begin(Q95_SWITCH_ID);
        q95_switch_entry(0);
    } else if (probe_has_argument(Q95_W_MANY)) {
        q95_begin(Q95_MANY_ID);
        q95_switch_entry(1);
    } else if (probe_has_argument(Q95_W_HOOK2)) {
        q95_begin(Q95_HOOK_ID);
        q95_hook_entry();
    } else if (probe_has_argument(Q95_W_MINRECT)) {
        q95_begin(Q95_MINR_ID);
        q95_minrect_entry(0);
    } else if (probe_has_argument(Q95_W_MINSLEEP)) {
        q95_begin(Q95_MSLP_ID);
        q95_minrect_entry(1);
    } else if (probe_has_argument(Q95_W_ARRANGE)) {
        q95_begin(Q95_ARRANGE_ID);
        q95_arrange_entry();
    } else {
        q95_begin(Q95_ACT_ID);
        probe_start("mode");
        probe_str("r", "none");
        probe_end();
        probe_check(0, "mode");
    }
    probe_env("end");
    probe_finish();
}
