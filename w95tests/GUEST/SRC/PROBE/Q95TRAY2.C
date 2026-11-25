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
 * Explorer's taskbar seen from a program, for run 11's copy B (the reference
 * with Windows 95's own Explorer as the shell, pruned to what this project's
 * shell shows), with the settings change and StartUp around it. Each entry is
 * a mode of this program with a trace of its own, every phase of it opened
 * by a "case" line.
 *
 * Copy B's first boot, under Program Manager (list RUN11P). Both entries only
 * say "skip" and pass without C:\W95T\COPYB.TXT, the copy's marker:
 *   Q95SPI  (/spi) SystemParametersInfoA setting the work area and the
 *     double-click time with each mix of SPIF_UPDATEINIFILE and
 *     SPIF_SENDCHANGE, and which windows then hear WM_SETTINGCHANGE: this
 *     thread's shown, hidden, child, owned, disabled, minimized and maximized
 *     windows, another thread's, a busy thread's and another process's shown
 *     and hidden ones; sent or posted, with what, during the call or after,
 *     and how long the call takes while one window's thread sleeps 2.5 s.
 *     Then the work area set to NULL, past the screen and empty. The work
 *     area, the double-click time and the double-click speed WIN.INI and the
 *     registry keep are put back as found.
 *   Q95STUP (/startup), the boot's last entry: two StartUp shortcuts to this
 *     program, made with IShellLinkA and read back: "/peer A" with more
 *     arguments and a start folder, "/peer B" set to run minimized.
 * Copy B's second boot, Explorer's first start: the shortcuts start /peer A
 * and /peer B. A StartUp program has no output handle, so each makes
 * C:\W95T\RESULTS\STARTUP\Q95PEERA.TXT (or B) its standard output before its
 * first line (traces Q95PEERA, Q95PEERB). They make no window, since the
 * band's "Click here to begin" stops at its first button, and write when they
 * started, their command line, folder and startup information, when the
 * tray, Progman and each foreground window appeared, and StuckRects at once
 * and 30 s later; the one that ends last deletes the shortcuts.
 * Copy B's capture boot (list RUN11E). Each entry passes with "absent" where
 * there is no Shell_TrayWnd (Program Manager), and with "skip" without the
 * marker:
 *   Q95LNCH (/launch) Notepad started from Start by keys (Ctrl+Esc, P, A, N),
 *     from the Run box, by this program while its window is active and while
 *     the tray is, each then closed with Alt+F4: who is active after, a's
 *     messages, the stack. RunMRU is put back.
 *   Q95PRES (/press) a task button pressed, held 0.3 s and released, for the
 *     inactive window's button, the active one's and a minimized one's, twice:
 *     a's and b's messages, and a timeline of the activation messages, the
 *     foreground and the pressed button around the press.
 *   Q95MALL (/minall) Minimize All Windows from the band's menu with windows
 *     lacking a minimize box, disabled, minimized, owned, tool and maximized,
 *     then Undo: the order of both, twice, and the menus.
 *   Q95UNDO (/undo) Minimize All, then one window back four ways (its button,
 *     SW_RESTORE, SW_SHOWNOACTIVATE, Alt+Tab), then the band's menu: whether
 *     Undo is offered and what it brings back.
 *   Q95BTNS (/buttons) which windows get a button: an empty title, a title set
 *     later, owned with WS_EX_APPWINDOW, owned without it, captionless popups,
 *     tool windows with and without WS_EX_APPWINDOW, a window shown later.
 *   Q95TIPS (/tips), Q95TIP25 (/tip250), Q95TIP90 (/tip900) the tooltips'
 *     delays at the double-click time found (500), 250 and 900: Start's tip
 *     shown and popped, the clock's and a button's shown, tool to tool, the
 *     pointer leaving, and (at the time found) a press; TTM_GETDELAYTIME of
 *     every tooltip; this program's own tooltips, one made before the change
 *     and one after; at 250 the Open box's toolbar tip, a folder's toolbar
 *     made after the change. The time found is put back.
 *   Q95SMAL (/small) Alt+Tab with one window and with two, Shift and a quick
 *     tap, from a driver thread; the switch window read and its pictures.
 *   Q95CUR  (/cursor), Q95CURW (/curways) the app-starting cursor as this
 *     program's own thread sees it: a launcher window under the pointer
 *     samples GetCursor on its timer and logs each WM_SETCURSOR, while peers
 *     start by CreateProcessA (at GetMessage at once, after 3 s, with no
 *     window, a console program), WinExec, ShellExecuteA, the Run box and
 *     STARTF_FORCEOFFFEEDBACK/ONFEEDBACK.
 *   Q95ZOOMT (/zoomtime) DrawAnimatedRects(IDANI_CAPTION) and the minimize,
 *     restore and maximize of its own window, each timed, twice.
 *   Q95ICON (/icons) one, two and three notification icons: the band's, the
 *     buttons', the notification area's and the clock's rectangles, a
 *     picture each, which icon answers where, each callback; the middle one
 *     deleted; NIM_DELETE for each on every path.
 *   Q95APPB (/appbars) two application bars at the right edge and one at the
 *     bottom: QUERYPOS, SETPOS, the work area, the callbacks; each removed,
 *     the work area and the taskbar put back.
 *
 * Children (/q95k and a role) never write a line: the settings child (spi)
 * reports to a mailbox window, the cursor peers (g0, g3) post when shown and
 * at their first GetMessage, the windowless peer (nw) only sets an event. A
 * process that finds the variable Q95TDEPTH but no role ends at once. No
 * process of this program ends while it owns the active window.
 *
 * Only the main thread writes lines; the other threads and processes keep
 * what they see for it. Keys meant for Explorer's windows go out from a
 * driver thread while the main thread pumps, and only while the foreground
 * window is this program's or the shell's (else "fgmiss" and the sequence
 * stops); Alt+F4 only to the window it is meant for. Times are elapsed
 * milliseconds, from timeGetTime where WINMM has it ("clk" says which).
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "PROBESH.H"
#include "W95X.H"

#define Q95_PROGRAM "Q95TRAY2"
#define Q95_CODE 0x95000000UL
#define Q95_DEPTH "Q95TDEPTH"
#define Q95_KID "/q95k"
#define Q95_MARKER "C:\\W95T\\COPYB.TXT"

/* The children's roles, the word after /q95k. */
#define Q95_ROLE_SPI "spi"
#define Q95_ROLE_G0 "g0"
#define Q95_ROLE_G3 "g3"
#define Q95_ROLE_NW "nw"

/* Q95ACT2 has the W95T_Q95 names; these are this program's own. */
#define Q95_CLASS "W95T_QT2"
#define Q95_SPI_CLASS "W95T_QT2S"
#define Q95_BOX_CLASS "W95T_QT2M"
#define Q95_LAUNCH_CLASS "W95T_QT2L"
#define Q95_PEER_CLASS "W95T_QT2P"
#define Q95_NOTE_CLASS "W95T_QT2N"
#define Q95_TRAY_CLASS "Shell_TrayWnd"
#define Q95_SWITCH_CLASS "#32771"
#define Q95_MENU_CLASS "#32768"
#define Q95_DIALOG_CLASS "#32770"
#define Q95_TIP_CLASS "tooltips_class32"

/* Private messages. */
#define Q95_BYE (WM_USER + 0x195)
#define Q95_BUSY (WM_USER + 0x196)
#define Q95_RX (WM_USER + 0x197)
#define Q95_READY (WM_USER + 0x198)
#define Q95_SHOWN (WM_USER + 0x199)
#define Q95_KID_UP (WM_USER + 0x19A)
#define Q95_NI_CALLBACK (WM_USER + 0x1A0)
#define Q95_AB_CALLBACK (WM_USER + 0x1A8)

/* Timeline entries that are not messages. */
#define Q95_EV_FG 0xF001
#define Q95_EV_MARK 0xF002
#define Q95_EV_CUR 0xF003

/* Past this a part is skipped with a "late" line: TSTRUN ends an entry at 60 s, PROBEIN at 50. */
#define Q95_LATE_MS 30000
#define Q95_SETTLE_MS 200
#define Q95_SEND_MS 1000
#define Q95_MENU_MS 1500
#define Q95_KID_WAIT_MS 6000
#define Q95_KID_LIFE_MS 45000
#define Q95_PEER_LIFE_MS 9000
#define Q95_PEER_WATCH_MS 30000
#define Q95_PEER_POLL_MS 250
#define Q95_SPI_AFTER_MS 400
#define Q95_BUSY_MS 2500
#define Q95_BUSY_AFTER_MS 3500
#define Q95_CUR_CAP_MS 7000
#define Q95_CUR_QUIET_MS 1200
#define Q95_CUR_TIMER_MS 50
#define Q95_G3_SLEEP_MS 3000
#define Q95_NW_LIFE_MS 5000
#define Q95_PRESS_HOLD_MS 300
#define Q95_PRESS_AFTER_MS 700
#define Q95_DRIVE_CAP_MS 20000

#define Q95_NAMES 16
#define Q95_TEXT 64
#define Q95_EVENTS 200
#define Q95_RXS 160
#define Q95_STEPS_HELD 6
#define Q95_OBS 24
#define Q95_GRABS 4
#define Q95_GRAB_WINDOWS 8
#define Q95_VALUES 24
#define Q95_VALUE_DATA 256
#define Q95_TIPS 16
#define Q95_SAMPLES 220
#define Q95_SETS 160
#define Q95_FG_CHANGES 24
#define Q95_ICONS 3

/* Where this program's structures live in probe_shared()'s page, clear of PROBESH's. */
#define Q95_AT_ITEM 1024
#define Q95_AT_TEXT 1536
#define Q95_AT_RECT 1792
#define Q95_AT_TEXT_MAX 200

/* ---- Windows 95's names the 1994 headers predate ------------------------------------- */

#ifndef WM_SETTINGCHANGE
#define WM_SETTINGCHANGE WM_WININICHANGE
#endif
#ifndef WS_EX_APPWINDOW
#define WS_EX_APPWINDOW 0x00040000L
#endif
#ifndef SPI_SETWORKAREA
#define SPI_SETWORKAREA 0x002F
#endif
#ifndef SPI_GETMINIMIZEDMETRICS
#define SPI_GETMINIMIZEDMETRICS 0x002B
#endif
#ifndef IDANI_OPEN
#define IDANI_OPEN 1
#define IDANI_CLOSE 2
#define IDANI_CAPTION 3
#endif
#ifndef SC_MINIMIZE
#define SC_MINIMIZE 0xF020
#endif
#ifndef NIM_ADD
#define NIM_ADD 0x00000000
#define NIM_MODIFY 0x00000001
#define NIM_DELETE 0x00000002
#define NIF_MESSAGE 0x00000001
#define NIF_ICON 0x00000002
#define NIF_TIP 0x00000004
#endif
#ifndef ABM_NEW
#define ABM_NEW 0x00000000
#define ABM_REMOVE 0x00000001
#define ABM_QUERYPOS 0x00000002
#define ABM_SETPOS 0x00000003
#define ABM_GETSTATE 0x00000004
#define ABM_GETTASKBARPOS 0x00000005
#define ABE_LEFT 0
#define ABE_TOP 1
#define ABE_RIGHT 2
#define ABE_BOTTOM 3
#endif

/* COMCTL32's messages, as Explorer's and this program's controls answer them. */
#define Q95_TCM_GETITEMCOUNT 0x1304
#define Q95_TCM_GETITEMA 0x1305
#define Q95_TCM_GETCURSEL 0x130B
#define Q95_TCIF_TEXT 0x0001
#define Q95_TCIF_PARAM 0x0008
#define Q95_TTM_ACTIVATE 0x0401
#define Q95_TTM_ADDTOOLA 0x0404
#define Q95_TTM_GETDELAYTIME 0x0415
#define Q95_TTDT_RESHOW 1
#define Q95_TTDT_AUTOPOP 2
#define Q95_TTDT_INITIAL 3
#define Q95_TTF_IDISHWND 0x0001
#define Q95_TTF_SUBCLASS 0x0010
#define Q95_TTS_ALWAYSTIP 0x01
#define Q95_TB_GETITEMRECT 0x041D
#define Q95_TB_BUTTONCOUNT 0x0418
#define Q95_MN_GETHMENU 0x01E1
#define Q95_OFN_HIDEREADONLY 0x00000004UL
#define Q95_OFN_NOCHANGEDIR 0x00000008UL
#define Q95_OFN_EXPLORER 0x00080000UL

/* ---- types ---------------------------------------------------------------------------- */

typedef DWORD(WINAPI *Q95TimeGetTime)(void);
typedef BOOL(WINAPI *Q95SetDoubleClick)(UINT ms);
typedef BOOL(WINAPI *Q95Animate)(HWND window, int how, CONST RECT *from, CONST RECT *to);
typedef HINSTANCE(WINAPI *Q95ShellExecute)(HWND owner, LPCSTR verb, LPCSTR file, LPCSTR parameters,
                                           LPCSTR directory, INT show);
typedef void(WINAPI *Q95InitControls)(void);
typedef BOOL(WINAPI *Q95OpenName)(void *open);

typedef struct Q95Guid
{
    DWORD d1;
    WORD d2;
    WORD d3;
    BYTE d4[8];
} Q95Guid;

typedef LONG(WINAPI *Q95CoInitialize)(LPVOID reserved);
typedef void(WINAPI *Q95CoUninitialize)(void);
typedef LONG(WINAPI *Q95CoCreate)(const Q95Guid *clsid, LPVOID outer, DWORD context,
                                  const Q95Guid *iid, LPVOID *object);
typedef LONG(WINAPI *Q95MethodText)(LPVOID self, LPCSTR text);
typedef LONG(WINAPI *Q95MethodGetText)(LPVOID self, LPSTR text, int size);
typedef LONG(WINAPI *Q95MethodGetPath)(LPVOID self, LPSTR text, int size, void *find, DWORD flags);
typedef LONG(WINAPI *Q95MethodInt)(LPVOID self, int value);
typedef LONG(WINAPI *Q95MethodGetInt)(LPVOID self, int *value);
typedef LONG(WINAPI *Q95MethodQuery)(LPVOID self, const Q95Guid *iid, LPVOID *object);
typedef ULONG(WINAPI *Q95MethodRelease)(LPVOID self);
typedef LONG(WINAPI *Q95MethodSave)(LPVOID self, const WORD *name, BOOL remember);
typedef LONG(WINAPI *Q95MethodLoad)(LPVOID self, const WORD *name, DWORD mode);

typedef struct Q95NotifyData
{
    DWORD cbSize;
    HWND hWnd;
    UINT uID;
    UINT uFlags;
    UINT uCallbackMessage;
    HICON hIcon;
    char szTip[64];
} Q95NotifyData;

typedef struct Q95AppBarData
{
    DWORD cbSize;
    HWND hWnd;
    UINT uCallbackMessage;
    UINT uEdge;
    RECT rc;
    LPARAM lParam;
} Q95AppBarData;

typedef BOOL(WINAPI *Q95NotifyIcon)(DWORD message, Q95NotifyData *data);
typedef UINT(WINAPI *Q95AppBar)(DWORD message, Q95AppBarData *data);

/* TOOLINFOA as COMCTL32 4.00 first had it (cbSize 40). */
typedef struct Q95ToolInfo
{
    UINT cbSize;
    UINT uFlags;
    HWND hwnd;
    UINT uId;
    RECT rect;
    HINSTANCE hinst;
    LPSTR lpszText;
} Q95ToolInfo;

/* OPENFILENAMEA, 76 bytes; COMMDLG.H stays out of a lean build. */
typedef struct Q95OpenFile
{
    DWORD lStructSize;
    HWND hwndOwner;
    HINSTANCE hInstance;
    LPCSTR lpstrFilter;
    LPSTR lpstrCustomFilter;
    DWORD nMaxCustFilter;
    DWORD nFilterIndex;
    LPSTR lpstrFile;
    DWORD nMaxFile;
    LPSTR lpstrFileTitle;
    DWORD nMaxFileTitle;
    LPCSTR lpstrInitialDir;
    LPCSTR lpstrTitle;
    DWORD Flags;
    WORD nFileOffset;
    WORD nFileExtension;
    LPCSTR lpstrDefExt;
    LPARAM lCustData;
    void *lpfnHook;
    LPCSTR lpTemplateName;
} Q95OpenFile;

typedef struct Q95Name
{
    HWND window;
    const char *name;
} Q95Name;

/* One timeline entry: a message one of this program's windows got, or a sample. */
typedef struct Q95Event
{
    DWORD t;
    const char *who;
    UINT message;
    DWORD value;
} Q95Event;

/* A WM_SETTINGCHANGE one of the settings windows heard. */
typedef struct Q95Rx
{
    char who;
    char kind;
    char ism;
    char during;
    char lp;
    long t;
    DWORD wparam;
    char text[25];
} Q95Rx;

/* The driver's steps. */
#define Q95_OP_END 0
#define Q95_OP_DOWN 1
#define Q95_OP_UP 2
#define Q95_OP_TAP 3
#define Q95_OP_CHORD 4
#define Q95_OP_TYPE 5
#define Q95_OP_WAIT 6
#define Q95_OP_FG 7
#define Q95_OP_MENUS 8
#define Q95_OP_OBS 9
#define Q95_OP_GRAB 10
#define Q95_OP_MARK 11
#define Q95_OP_NOMENU 12

/*
 * One step: a key (vk, with mod held round it for a chord), a wait, a wait for
 * the foreground window's class (text) or for n open menus (vk), an
 * observation or a grab named text. A key step with text goes out only while
 * the foreground window is of that class.
 */
typedef struct Q95Step
{
    BYTE op;
    BYTE vk;
    BYTE mod;
    DWORD ms;
    const char *text;
} Q95Step;

typedef struct Q95Obs
{
    const char *tag;
    DWORD t;
    char fg[25];
    char fgp;
    int miss;
    BYTE vk;
    int menus;
    int sw_found;
    int sw_visible;
    RECT sw_rect;
    DWORD sw_style;
    DWORD sw_ex;
    long sw_length;
    char sw_text[25];
    int grab;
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

typedef struct Q95Value
{
    char name[32];
    DWORD type;
    DWORD size;
    int kept;
    BYTE data[Q95_VALUE_DATA];
} Q95Value;

/* A tooltip window this program watches: Explorer's or its own. */
typedef struct Q95TipWindow
{
    HWND window;
    int ours;
    int visible;
    RECT rect;
} Q95TipWindow;

typedef struct Q95Mode
{
    const char *word;
    const char *id;
    void (*run)(void);
} Q95Mode;

/* ---- the program's state ---------------------------------------------------------------- */

static const char *q95_id = Q95_PROGRAM;
static HINSTANCE q95_instance;
static DWORD q95_started;
static DWORD q95_main_tid;
static Q95TimeGetTime q95_mm;
static Q95SetDoubleClick q95_set_dblclk;
static HMODULE q95_shell;

static HWND q95_tray;
static DWORD q95_tray_pid;
static HWND q95_tabs;
static BYTE *q95_page;

static Q95Name q95_names[Q95_NAMES];
static DWORD q95_name_count;
static int q95_tracing;
static int q95_noting;
static char q95_text[Q95_TEXT];
static char q95_line[128];

static Q95Event q95_events[Q95_EVENTS];
static DWORD q95_event_count;
static DWORD q95_event_lost;
static DWORD q95_event_base;

/* The driver thread and what it saw. */
static const Q95Step *q95_steps;
static HANDLE q95_drive_thread;
static volatile LONG q95_drive_stop;
static volatile LONG q95_drive_done;
static DWORD q95_drive_t0;
static DWORD q95_drive_enter;
static DWORD q95_drive_enter_tick;
static BYTE q95_held[Q95_STEPS_HELD];
static DWORD q95_held_count;
static Q95Obs q95_obs[Q95_OBS];
static DWORD q95_obs_count;
static Q95Grab q95_grabs[Q95_GRABS];
static DWORD q95_grab_count;
static BYTE q95_bmp_head[54];

/* A key's values, saved and put back. */
static Q95Value q95_values[Q95_VALUES];
static DWORD q95_value_count;
static int q95_key_existed;
static const char *q95_key_path;
static char q95_value_names[Q95_VALUES][32];

/* Q95SPI's windows, threads and records. */
static CRITICAL_SECTION q95_rx_lock;
static Q95Rx q95_rx[Q95_RXS];
static DWORD q95_rx_count;
static DWORD q95_rx_lost;
static volatile LONG q95_in_call;
static DWORD q95_call_tick;
static HWND q95_spi_t;
static HWND q95_spi_b;
static HANDLE q95_spi_ready;
static volatile LONG q95_t_dispatching;
static volatile LONG q95_b_dispatching;
static DWORD q95_spi_t_tid;
static DWORD q95_spi_b_tid;
static HWND q95_box;
static HWND q95_kid_box;
static int q95_kid_dispatching;
static volatile LONG q95_kid_up;

/* Q95CUR's launcher and its records. */
static HWND q95_launcher;
static int q95_sampling;
static DWORD q95_sample_t0;
static char q95_samples[Q95_SAMPLES];
static WORD q95_sample_ms[Q95_SAMPLES];
static DWORD q95_sample_count;
static DWORD q95_timer_ticks;
static DWORD q95_nudge_at;
static long q95_nudge_x;
static long q95_nudge_y;
static WORD q95_set_ms[Q95_SETS];
static BYTE q95_set_hit[Q95_SETS];
static char q95_set_pre[Q95_SETS];
static char q95_set_post[Q95_SETS];
static BYTE q95_set_nudged[Q95_SETS];
static DWORD q95_set_count;
static DWORD q95_peer_shown;
static DWORD q95_peer_ready;
static HCURSOR q95_arrow;
static HCURSOR q95_starting;
static HCURSOR q95_wait;

/* Q95TIPS's tooltips. */
static Q95TipWindow q95_tips[Q95_TIPS];
static DWORD q95_tip_count;
static DWORD q95_double_found;
static int q95_double_changed;
static HWND q95_tip_base;

/* Q95ICON's and Q95APPB's callbacks. */
static UINT q95_cb_message[Q95_EVENTS / 4];
static DWORD q95_cb_wparam[Q95_EVENTS / 4];
static DWORD q95_cb_lparam[Q95_EVENTS / 4];
static DWORD q95_cb_t[Q95_EVENTS / 4];
static DWORD q95_cb_count;
static DWORD q95_cb_base;

/* ---- time, the pump and the budget ------------------------------------------------------ */

/* Milliseconds, from WINMM's timeGetTime where it is, else GetTickCount (13-16 ms steps). */
static DWORD q95_now(void)
{
    return q95_mm != NULL ? q95_mm() : GetTickCount();
}

static void q95_pump_pending(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        probe_ms_dispatch(&message);
    }
}

static void q95_pump(DWORD ms)
{
    DWORD start = GetTickCount();

    for (;;) {
        q95_pump_pending();
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static int q95_late(const char *what)
{
    if (GetTickCount() - q95_started < Q95_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void q95_case(const char *tag)
{
    probe_start("case");
    probe_str("c", tag);
    probe_u32("ds", (GetTickCount() - q95_started + 50) / 100);
    probe_end();
}

static void q95_error(const char *key, DWORD error)
{
    if (error == 0x9595UL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

static void q95_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static int q95_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

/* ---- windows: names, classes, who is who ------------------------------------------------ */

static void q95_name(HWND window, const char *name)
{
    DWORD index;

    if (window == NULL) {
        return;
    }
    for (index = 0; index < q95_name_count; index++) {
        if (q95_names[index].window == window) {
            q95_names[index].name = name;
            probe_name_window(window, name);
            return;
        }
    }
    if (q95_name_count < Q95_NAMES) {
        q95_names[q95_name_count].window = window;
        q95_names[q95_name_count].name = name;
        q95_name_count++;
    }
    probe_name_window(window, name);
}

static const char *q95_name_of(HWND window)
{
    DWORD index;

    if (window == NULL) {
        return NULL;
    }
    for (index = 0; index < q95_name_count; index++) {
        if (q95_names[index].window == window) {
            return q95_names[index].name;
        }
    }
    return NULL;
}

static void q95_class_of(HWND window, char *text, int size)
{
    text[0] = '\0';
    if (window != NULL) {
        GetClassNameA(window, text, size);
    }
}

static int q95_is_class(HWND window, const char *name)
{
    char text[32];

    q95_class_of(window, text, sizeof(text));
    return window != NULL && lstrcmpA(text, name) == 0;
}

static DWORD q95_pid_of(HWND window)
{
    DWORD pid = 0;

    if (window != NULL) {
        GetWindowThreadProcessId(window, &pid);
    }
    return pid;
}

static int q95_ours(HWND window)
{
    return window != NULL && q95_pid_of(window) == GetCurrentProcessId();
}

/* Whose a window is: s this program, e the shell, o another process, n none. */
static char q95_whose(HWND window)
{
    DWORD pid;

    if (window == NULL) {
        return 'n';
    }
    pid = q95_pid_of(window);
    if (pid == GetCurrentProcessId()) {
        return 's';
    }
    if (pid != 0 && pid == q95_tray_pid) {
        return 'e';
    }
    return 'o';
}

/* A window as a field: its name here, else its class, else "null". */
static void q95_who(const char *key, HWND window)
{
    const char *name = q95_name_of(window);

    if (window == NULL) {
        probe_str(key, "null");
        return;
    }
    if (name != NULL) {
        probe_str(key, name);
        return;
    }
    q95_class_of(window, q95_text, sizeof(q95_text));
    probe_short_text(key, q95_text[0] != '\0' ? q95_text : "noclass");
}

/* The same as text, for the records other threads keep. */
static void q95_who_text(HWND window, char *text, DWORD size)
{
    const char *name = q95_name_of(window);

    if (window == NULL) {
        q95_copy(text, "null", size);
    } else if (name != NULL) {
        q95_copy(text, name, size);
    } else {
        q95_class_of(window, text, (int) size);
        if (text[0] == '\0') {
            q95_copy(text, "noclass", size);
        }
    }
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
    char text[12];
    DWORD used = 0;
    DWORD index;

    do {
        digits[used++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0 && used < sizeof(digits));
    for (index = 0; index < used; index++) {
        text[index] = digits[used - 1 - index];
    }
    text[used] = '\0';
    q95_put(line, length, cap, text);
}

/* A long text in up to three fields of 24 characters, key0 to key2; "more=1" past them. */
static void q95_fields(const char *key, const char *text)
{
    static const char *const suffix[] = {"0", "1", "2"};
    char piece[25];
    char name[12];
    DWORD length = (DWORD) lstrlenA(text);
    DWORD field;
    DWORD at;

    for (field = 0; field < 3; field++) {
        if (field != 0 && field * 24 >= length) {
            break;
        }
        for (at = 0; at < 24 && field * 24 + at < length; at++) {
            piece[at] = text[field * 24 + at];
            if (piece[at] == '|' || piece[at] == ';' || piece[at] < ' ') {
                piece[at] = '_';
            }
        }
        piece[at] = '\0';
        q95_copy(name, key, 8);
        lstrcatA(name, suffix[field]);
        probe_str(name, at != 0 ? piece : "-");
    }
    if (length > 72) {
        probe_u32("more", 1);
    }
}

/* The short token a well-known window of anyone else's gets in a stack line. */
static const char *q95_token(const char *class_name)
{
    if (lstrcmpA(class_name, Q95_TRAY_CLASS) == 0) {
        return "T";
    }
    if (lstrcmpA(class_name, "Progman") == 0) {
        return "P";
    }
    if (lstrcmpA(class_name, "Notepad") == 0) {
        return "N";
    }
    if (lstrcmpA(class_name, Q95_SWITCH_CLASS) == 0) {
        return "W";
    }
    if (lstrcmpA(class_name, Q95_MENU_CLASS) == 0) {
        return "M";
    }
    if (lstrcmpA(class_name, Q95_DIALOG_CLASS) == 0) {
        return "D";
    }
    if (lstrcmpA(class_name, "tty") == 0) {
        return "C";
    }
    if (lstrcmpA(class_name, Q95_TIP_CLASS) == 0) {
        return "X";
    }
    return NULL;
}

/* A window as a timeline token: its name, a well-known class's letter, o another, - none. */
static const char *q95_token_of(HWND window)
{
    const char *name = q95_name_of(window);
    const char *known;
    char text[32];

    if (window == NULL) {
        return "-";
    }
    if (name != NULL) {
        return name;
    }
    q95_class_of(window, text, sizeof(text));
    known = q95_token(text);
    return known != NULL ? known : "o";
}

/*
 * The shown top-level windows from the top: this program's by name (a suffix
 * "_" when minimized), T Shell_TrayWnd, P Progman, N Notepad, W #32771, M
 * #32768, D #32770, C tty, X tooltips_class32, and "+n" for n others.
 */
static void q95_stack_line(const char *tag, const char *when)
{
    HWND window = GetTopWindow(NULL);
    DWORD length = 0;
    DWORD others = 0;
    DWORD guard = 0;

    q95_line[0] = '\0';
    while (window != NULL && guard < 400) {
        guard++;
        if (IsWindowVisible(window)) {
            const char *name = q95_name_of(window);
            const char *known = NULL;

            if (name == NULL) {
                q95_class_of(window, q95_text, sizeof(q95_text));
                known = q95_token(q95_text);
            }
            if (name == NULL && known == NULL) {
                others++;
            } else {
                if (others != 0) {
                    q95_put(q95_line, &length, sizeof(q95_line), "+");
                    q95_put_number(q95_line, &length, sizeof(q95_line), others);
                    q95_put(q95_line, &length, sizeof(q95_line), ".");
                    others = 0;
                }
                q95_put(q95_line, &length, sizeof(q95_line), name != NULL ? name : known);
                if (IsIconic(window)) {
                    q95_put(q95_line, &length, sizeof(q95_line), "_");
                }
                q95_put(q95_line, &length, sizeof(q95_line), ".");
            }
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
    probe_str("c", tag);
    probe_str("w", when);
    q95_fields("z", q95_line[0] != '\0' ? q95_line : "-");
    probe_end();
}

/* GetForegroundWindow, and this thread's active and focus windows; then the stack. */
static void q95_state_line(const char *tag, const char *when)
{
    HWND front = GetForegroundWindow();
    HWND active = GetActiveWindow();
    HWND focus = GetFocus();
    char whose[2];

    whose[0] = q95_whose(front);
    whose[1] = '\0';
    probe_start("st");
    probe_str("c", tag);
    probe_str("w", when);
    q95_who("fg", front);
    probe_str("p", whose);
    q95_who("act", active);
    q95_who("foc", focus);
    probe_end();
    q95_stack_line(tag, when);
}

/* How one of this program's windows is: shown, minimized, maximized, enabled, where. */
static void q95_window_line(const char *tag, const char *when, const char *name, HWND window)
{
    RECT rect;

    probe_start("w");
    probe_str("c", tag);
    probe_str("at", when);
    probe_str("w", name);
    probe_u32("live", (DWORD) (IsWindow(window) != 0));
    if (IsWindow(window)) {
        GetWindowRect(window, &rect);
        probe_u32("v", (DWORD) (IsWindowVisible(window) != 0));
        probe_u32("i", (DWORD) (IsIconic(window) != 0));
        probe_u32("x", (DWORD) (IsZoomed(window) != 0));
        probe_u32("en", (DWORD) (IsWindowEnabled(window) != 0));
        probe_rect("rc", &rect);
    }
    probe_end();
}

/* Other programs' shown windows, which would change what the shell does with ours. */
static DWORD q95_other_count;
static char q95_other_classes[3][25];

static BOOL CALLBACK q95_other_one(HWND window, LPARAM parameter)
{
    char whose = q95_whose(window);

    (void) parameter;
    if (!IsWindowVisible(window) || whose == 's' || whose == 'e') {
        return TRUE;
    }
    if (q95_other_count < 3) {
        q95_class_of(window, q95_other_classes[q95_other_count], 25);
    }
    q95_other_count++;
    return TRUE;
}

static void q95_others_line(const char *tag)
{
    q95_other_count = 0;
    EnumWindows((WNDENUMPROC) q95_other_one, 0);
    probe_start("others");
    probe_str("c", tag);
    probe_u32("n", q95_other_count);
    if (q95_other_count > 0) {
        probe_short_text("c0", q95_other_classes[0]);
    }
    if (q95_other_count > 1) {
        probe_short_text("c1", q95_other_classes[1]);
    }
    if (q95_other_count > 2) {
        probe_short_text("c2", q95_other_classes[2]);
    }
    probe_end();
}

/* ---- the timeline ------------------------------------------------------------------------ */

static void q95_events_start(void)
{
    q95_event_count = 0;
    q95_event_lost = 0;
    q95_event_base = q95_now();
}

static void q95_event(const char *who, UINT message, DWORD value)
{
    Q95Event *event;

    if (q95_event_count >= Q95_EVENTS) {
        q95_event_lost++;
        return;
    }
    event = &q95_events[q95_event_count++];
    event->t = q95_now() - q95_event_base;
    event->who = who;
    event->message = message;
    event->value = value;
}

/* The messages a timeline keeps, with the part of wParam that says something. */
static void q95_note(HWND window, UINT message, WPARAM wparam)
{
    const char *who;
    DWORD value = (DWORD) wparam;

    if (!q95_noting) {
        return;
    }
    switch (message) {
        case WM_ACTIVATE:
            value = LOWORD(wparam);
            break;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            value = wparam != 0 ? 1 : 0;
            break;
        case WM_SYSCOMMAND:
            value = (DWORD) wparam & 0xFFF0UL;
            break;
        case WM_NCACTIVATE:
        case WM_ACTIVATEAPP:
        case WM_SIZE:
        case WM_SHOWWINDOW:
        case WM_CANCELMODE:
            break;
        default:
            return;
    }
    who = q95_name_of(window);
    q95_event(who != NULL ? who : "?", message, value);
}

static void q95_events_print(const char *tag)
{
    DWORD index;

    for (index = 0; index < q95_event_count; index++) {
        const Q95Event *event = &q95_events[index];
        const char *name = probe_message_name(event->message);

        probe_start("ev");
        probe_str("c", tag);
        probe_u32("i", index);
        probe_u32("t", event->t);
        probe_str("w", event->who);
        if (event->message == Q95_EV_FG) {
            probe_str("m", "fg");
        } else if (event->message == Q95_EV_MARK) {
            probe_str("m", "mark");
        } else if (event->message == Q95_EV_CUR) {
            probe_str("m", "cur");
        } else if (name != NULL) {
            probe_str("m", name);
        } else {
            probe_hex("m", event->message);
        }
        probe_hex("v", event->value);
        probe_end();
    }
    probe_start("evn");
    probe_str("c", tag);
    probe_u32("n", q95_event_count);
    probe_u32("lost", q95_event_lost);
    probe_end();
}

/* ---- the tray, its children and the band's buttons ------------------------------------------ */

typedef struct Q95Seek
{
    const char *class_name;
    HWND found;
} Q95Seek;

static BOOL CALLBACK q95_kid_one(HWND window, LPARAM parameter)
{
    Q95Seek *seek = (Q95Seek *) parameter;

    if (q95_is_class(window, seek->class_name)) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

/* The first descendant of a class, or NULL; any thread may ask. */
static HWND q95_kid(HWND parent, const char *class_name)
{
    Q95Seek seek;

    seek.class_name = class_name;
    seek.found = NULL;
    if (parent != NULL) {
        EnumChildWindows(parent, (WNDENUMPROC) q95_kid_one, (LPARAM) &seek);
    }
    return seek.found;
}

static int q95_tray_bind(void)
{
    q95_tray = FindWindowA(Q95_TRAY_CLASS, NULL);
    q95_tray_pid = q95_pid_of(q95_tray);
    q95_tabs = q95_kid(q95_tray, "SysTabControl32");
    q95_page = probe_shared();
    return q95_tray != NULL;
}

/* A message to a window that may be another process's, given up after a second. */
static DWORD q95_send(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *answered)
{
    DWORD result = 0;
    int ok;

    ok = window != NULL && SendMessageTimeoutA(window, message, wparam, lparam, SMTO_ABORTIFHUNG,
                                               Q95_SEND_MS, &result) != 0;
    if (answered != NULL) {
        *answered = ok;
    }
    return ok ? result : 0;
}

static void q95_rect_of(HWND window, RECT *rect)
{
    SetRect(rect, 0, 0, 0, 0);
    if (window != NULL) {
        GetWindowRect(window, rect);
    }
}

/* The tray's and its children's rectangles, on two lines. */
static void q95_tray_lines(const char *tag)
{
    RECT tray;
    RECT band;
    RECT tabs;
    RECT notify;
    RECT clock;

    q95_rect_of(q95_tray, &tray);
    q95_rect_of(q95_kid(q95_tray, "MSTaskSwWClass"), &band);
    q95_rect_of(q95_tabs, &tabs);
    q95_rect_of(q95_kid(q95_tray, "TrayNotifyWnd"), &notify);
    q95_rect_of(q95_kid(q95_tray, "TrayClockWClass"), &clock);
    probe_start("trr");
    probe_str("c", tag);
    probe_rect("tr", &tray);
    probe_rect("band", &band);
    probe_rect("tabs", &tabs);
    probe_end();
    probe_start("trn");
    probe_str("c", tag);
    probe_rect("ntf", &notify);
    probe_rect("clk", &clock);
    probe_end();
}

static long q95_task_count(void)
{
    int answered;
    DWORD count = q95_send(q95_tabs, Q95_TCM_GETITEMCOUNT, 0, 0, &answered);

    return answered ? (long) count : -1;
}

static long q95_task_current(void)
{
    int answered;
    DWORD current = q95_send(q95_tabs, Q95_TCM_GETCURSEL, 0, 0, &answered);

    return answered ? (long) current : -2;
}

/* A button's text and item data, through the shared page; 0 when it does not answer. */
static int q95_task_item(long index, char *text, DWORD size, DWORD *param)
{
    BYTE *item;
    int answered;
    DWORD ok;
    DWORD at;

    text[0] = '\0';
    *param = 0;
    if (q95_page == NULL || q95_tabs == NULL) {
        return 0;
    }
    item = q95_page + Q95_AT_ITEM;
    for (at = 0; at < Q95_AT_TEXT - Q95_AT_ITEM; at++) {
        item[at] = 0;
    }
    /* TC_ITEMA: mask, two reserved words, pszText, cchTextMax, iImage, then the item's data. */
    *(DWORD *) (item + 0) = Q95_TCIF_TEXT | Q95_TCIF_PARAM;
    *(DWORD *) (item + 12) = (DWORD) (q95_page + Q95_AT_TEXT);
    *(DWORD *) (item + 16) = Q95_AT_TEXT_MAX;
    q95_page[Q95_AT_TEXT] = '\0';
    ok = q95_send(q95_tabs, Q95_TCM_GETITEMA, (WPARAM) index, (LPARAM) item, &answered);
    if (!answered || ok == 0) {
        return 0;
    }
    q95_page[Q95_AT_TEXT + Q95_AT_TEXT_MAX - 1] = '\0';
    q95_copy(text, (const char *) (q95_page + Q95_AT_TEXT), size);
    *param = *(DWORD *) (item + 24);
    return 1;
}

/* The button of one of this program's windows: by its item data, else by its title. */
static long q95_task_of(HWND window)
{
    char title[Q95_TEXT];
    char text[Q95_TEXT];
    long count = q95_task_count();
    long index;
    DWORD param;

    title[0] = '\0';
    GetWindowTextA(window, title, sizeof(title));
    for (index = 0; index < count; index++) {
        if (q95_task_item(index, text, sizeof(text), &param) && param == (DWORD) window) {
            return index;
        }
    }
    for (index = 0; index < count && title[0] != '\0'; index++) {
        if (q95_task_item(index, text, sizeof(text), &param) && lstrcmpA(text, title) == 0) {
            return index;
        }
    }
    return -1;
}

/* What a button's item data names: one of this program's windows, another window, or none. */
static void q95_param_field(const char *key, DWORD param)
{
    if (param == 0) {
        probe_str(key, "0");
    } else if (q95_name_of((HWND) param) != NULL) {
        probe_str(key, q95_name_of((HWND) param));
    } else if (IsWindow((HWND) param)) {
        q95_class_of((HWND) param, q95_text, sizeof(q95_text));
        probe_short_text(key, q95_text);
    } else {
        probe_str(key, "x");
    }
}

/* The band's buttons: count, the pressed one, and each one's place, window and text. */
static void q95_task_lines(const char *tag)
{
    long count = q95_task_count();
    long current = q95_task_current();
    long index;
    char text[Q95_TEXT];
    DWORD param;
    RECT rect;

    /* Asked before the line starts: a send can bring in a message a window traces. */
    probe_start("tb");
    probe_str("c", tag);
    probe_s32("n", count);
    probe_s32("cur", current);
    probe_end();
    for (index = 0; index < count && index < 16; index++) {
        SetRect(&rect, 0, 0, 0, 0);
        probe_task_rect((DWORD) index, &rect);
        q95_task_item(index, text, sizeof(text), &param);
        probe_start("tbi");
        probe_str("c", tag);
        probe_s32("i", index);
        probe_rect("r", &rect);
        q95_param_field("w", param);
        probe_short_text("tx", text);
        probe_end();
    }
}

/* ---- input aimed at the shell's windows --------------------------------------------------- */

static void q95_vk(BYTE vk, int up)
{
    BYTE scan = (BYTE) MapVirtualKeyA(vk, 0);
    DWORD flags = up ? KEYEVENTF_KEYUP : 0;

    if (vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN || vk == VK_HOME ||
        vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT || vk == VK_INSERT || vk == VK_DELETE) {
        flags |= KEYEVENTF_EXTENDEDKEY;
    }
    keybd_event(vk, scan, flags, 0);
}

/* The pointer to a screen point as a mouse moves it, so that hover and tooltips see it. */
static void q95_move(long x, long y)
{
    DWORD width = (DWORD) GetSystemMetrics(SM_CXSCREEN);
    DWORD height = (DWORD) GetSystemMetrics(SM_CYSCREEN);
    DWORD dx = ((DWORD) x * 65536UL + width - 1) / width;
    DWORD dy = ((DWORD) y * 65536UL + height - 1) / height;

    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, dx, dy, 0, 0);
    Sleep(20);
}

static int q95_left_held;

static void q95_left(int up)
{
    mouse_event(up ? MOUSEEVENTF_LEFTUP : MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    q95_left_held = !up;
}

static void q95_click_at(long x, long y)
{
    q95_move(x, y);
    q95_left(0);
    q95_left(1);
}

static void q95_right_at(long x, long y)
{
    q95_move(x, y);
    mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
}

static void q95_point_line(const char *tag, long x, long y)
{
    POINT got;

    GetCursorPos(&got);
    probe_start("at");
    probe_str("c", tag);
    probe_point("want", x, y);
    probe_point("got", got.x, got.y);
    probe_end();
}

/* Whether keys may go out now: the foreground window is this program's or the shell's. */
static int q95_keys_allowed(void)
{
    char whose = q95_whose(GetForegroundWindow());

    return whose == 's' || whose == 'e';
}

/* ---- menus the shell opens ----------------------------------------------------------------- */

static BOOL CALLBACK q95_menu_one(HWND window, LPARAM parameter)
{
    DWORD *count = (DWORD *) parameter;

    if (IsWindowVisible(window) && q95_is_class(window, Q95_MENU_CLASS)) {
        (*count)++;
    }
    return TRUE;
}

/* How many menus are open, anyone's; any thread may ask. */
static DWORD q95_menus_open(void)
{
    DWORD count = 0;

    EnumWindows((WNDENUMPROC) q95_menu_one, (LPARAM) &count);
    return count;
}

/* Waits, pumping, for at least @p count open menus; answers whether they came. */
static int q95_menus_wait(DWORD count, DWORD ms)
{
    DWORD start = GetTickCount();

    while (q95_menus_open() < count) {
        if (GetTickCount() - start >= ms) {
            return 0;
        }
        q95_pump(20);
    }
    return 1;
}

/* An item's text without its '&' marks, compared with a name's length of it, ignoring case. */
static int q95_menu_text_is(const char *text, const char *name)
{
    char plain[64];
    DWORD in;
    DWORD out = 0;
    DWORD length = (DWORD) lstrlenA(name);

    for (in = 0; text[in] != '\0' && out + 1 < sizeof(plain); in++) {
        if (text[in] != '&') {
            plain[out] = text[in];
            out++;
        }
    }
    plain[out] = '\0';
    if (out < length) {
        return 0;
    }
    plain[length] = '\0';
    return lstrcmpiA(plain, name) == 0;
}

/* The first open menu's items: id, state and text. */
static void q95_menu_lines(const char *tag)
{
    HMENU menu = probe_menu_handle(0);
    int count = menu != NULL ? GetMenuItemCount(menu) : -1;
    int item;
    char text[64];

    probe_start("mn");
    probe_str("c", tag);
    probe_u32("open", q95_menus_open());
    probe_s32("n", (long) count);
    probe_end();
    for (item = 0; item < count && item < 16; item++) {
        text[0] = '\0';
        GetMenuStringA(menu, (UINT) item, text, sizeof(text), MF_BYPOSITION);
        probe_start("mni");
        probe_str("c", tag);
        probe_u32("i", (DWORD) item);
        probe_s32("id", (long) (int) GetMenuItemID(menu, item));
        probe_hex("st", GetMenuState(menu, (UINT) item, MF_BYPOSITION));
        probe_short_text("tx", text);
        probe_end();
    }
}

/* The first open menu's item that reads @p name, clicked; 0 when there is none. */
static int q95_menu_pick(const char *tag, const char *name)
{
    HMENU menu = probe_menu_handle(0);
    int count = menu != NULL ? GetMenuItemCount(menu) : 0;
    int item;
    char text[64];
    RECT rect;

    for (item = 0; item < count; item++) {
        text[0] = '\0';
        GetMenuStringA(menu, (UINT) item, text, sizeof(text), MF_BYPOSITION);
        if (q95_menu_text_is(text, name) && probe_menu_item_rect(0, (DWORD) item, &rect)) {
            q95_click_at((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
            probe_start("pick");
            probe_str("c", tag);
            probe_short_text("it", name);
            probe_u32("i", (DWORD) item);
            probe_end();
            return 1;
        }
    }
    probe_start("pickmiss");
    probe_str("c", tag);
    probe_short_text("it", name);
    probe_end();
    return 0;
}

/* Every open menu let go with Esc, only while the shell or this program is in front. */
static void q95_menus_close(void)
{
    DWORD guard = 0;

    while (q95_menus_open() > 0 && guard < 6) {
        guard++;
        if (!q95_keys_allowed()) {
            probe_start("fgmiss");
            probe_str("c", "menus");
            probe_end();
            return;
        }
        q95_vk(VK_ESCAPE, 0);
        q95_vk(VK_ESCAPE, 1);
        q95_pump(150);
    }
}

/*
 * The band's own menu, by a right click on the band past its last button
 * (SHOTS' ShotsTaskAt -1), or, when the buttons fill the band (four or more),
 * on the tray's own strip between the band and the notification area, which
 * opens the same menu; answers whether a menu came up.
 */
static int q95_band_menu(const char *tag)
{
    RECT last;
    RECT band;
    RECT notify;
    long index = 0;
    long right = -1;
    long x;
    long y;

    q95_rect_of(q95_kid(q95_tray, "MSTaskSwWClass"), &band);
    q95_rect_of(q95_kid(q95_tray, "TrayNotifyWnd"), &notify);
    y = (band.top + band.bottom) / 2;
    while (index < 32 && probe_task_rect((DWORD) index, &last)) {
        right = last.right;
        index++;
    }
    if (right < 0) {
        x = band.left + 300;
    } else if (band.right - right > 24) {
        x = right + 12;
    } else if (notify.left > band.right + 1) {
        x = (band.right + notify.left) / 2;
    } else {
        x = band.right + 1;
    }
    q95_right_at(x, y);
    q95_point_line(tag, x, y);
    return q95_menus_wait(1, Q95_MENU_MS);
}

/* ---- a key's values saved and put back ------------------------------------------------------- */

static DWORD q95_value_names_of(HKEY key)
{
    DWORD count = 0;
    DWORD index;

    for (index = 0; count < Q95_VALUES; index++) {
        DWORD name_size = sizeof(q95_value_names[0]);
        DWORD type = 0;

        if (RegEnumValueA(key, index, q95_value_names[count], &name_size, NULL, &type, NULL,
                          NULL) != ERROR_SUCCESS) {
            break;
        }
        count++;
    }
    return count;
}

static void q95_key_save(const char *path)
{
    HKEY key;
    DWORD count;
    DWORD index;

    q95_key_path = path;
    q95_value_count = 0;
    q95_key_existed = RegOpenKeyExA(HKEY_CURRENT_USER, path, 0, KEY_ALL_ACCESS, &key) ==
                      ERROR_SUCCESS;
    if (q95_key_existed) {
        count = q95_value_names_of(key);
        for (index = 0; index < count; index++) {
            Q95Value *one = &q95_values[q95_value_count++];

            q95_copy(one->name, q95_value_names[index], sizeof(one->name));
            one->size = sizeof(one->data);
            one->kept = RegQueryValueExA(key, one->name, NULL, &one->type, one->data,
                                         &one->size) == ERROR_SUCCESS;
        }
        RegCloseKey(key);
    }
    probe_start("keysave");
    probe_u32("existed", (DWORD) q95_key_existed);
    probe_u32("n", q95_value_count);
    probe_end();
}

/* The key as q95_key_save found it: values it lacked go, the kept ones are written back. */
static int q95_key_restore(void)
{
    HKEY key;
    DWORD count;
    DWORD index;
    DWORD saved;
    DWORD dropped = 0;
    DWORD written = 0;
    DWORD kept = 0;

    if (q95_key_path == NULL) {
        return 1;
    }
    if (!q95_key_existed) {
        LONG gone = RegDeleteKeyA(HKEY_CURRENT_USER, q95_key_path);

        probe_start("keyrestore");
        probe_u32("existed", 0);
        probe_u32("deleted", (DWORD) (gone == ERROR_SUCCESS));
        probe_u32("restored", 1);
        probe_end();
        q95_key_path = NULL;
        return 1;
    }
    if (RegOpenKeyExA(HKEY_CURRENT_USER, q95_key_path, 0, KEY_ALL_ACCESS, &key) != ERROR_SUCCESS) {
        probe_start("keyrestore");
        probe_str("open", "fail");
        probe_u32("restored", 0);
        probe_end();
        q95_key_path = NULL;
        return 0;
    }
    count = q95_value_names_of(key);
    for (index = 0; index < count; index++) {
        int found = 0;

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
        Q95Value *one = &q95_values[saved];

        if (one->kept) {
            kept++;
            if (RegSetValueExA(key, one->name, 0, one->type, one->data, one->size) ==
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
    q95_key_path = NULL;
    return written == kept;
}

/* ---- the screen, taken by the driver ---------------------------------------------------- */

static void q95_put_le(BYTE *at, DWORD value, DWORD bytes)
{
    DWORD index;

    for (index = 0; index < bytes; index++) {
        at[index] = (BYTE) (value >> (8 * index));
    }
}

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
    whole = WriteFile(file, q95_bmp_head, sizeof(q95_bmp_head), &written, NULL) &&
            written == sizeof(q95_bmp_head);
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

/* This program's shown top-level windows and any shown #32771, front to back. */
static BOOL CALLBACK q95_grab_one(HWND window, LPARAM parameter)
{
    Q95Grab *grab = q95_grab_target;
    Q95ShotWindow *one;
    RECT rect;

    (void) parameter;
    if (!IsWindowVisible(window) || grab->count >= Q95_GRAB_WINDOWS) {
        return TRUE;
    }
    if (!q95_ours(window) && !q95_is_class(window, Q95_SWITCH_CLASS)) {
        return TRUE;
    }
    one = &grab->windows[grab->count++];
    q95_who_text(window, one->name, sizeof(one->name));
    GetWindowRect(window, &one->rect);
    rect = one->rect;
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

/* PROBESH's shot, kept for the main thread to print: a driver writes no line. */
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
        q95_put_le(q95_bmp_head, 0x4D42, 2);
        q95_put_le(q95_bmp_head + 2, sizeof(q95_bmp_head) + size, 4);
        q95_put_le(q95_bmp_head + 6, 0, 4);
        q95_put_le(q95_bmp_head + 10, sizeof(q95_bmp_head), 4);
        q95_put_le(q95_bmp_head + 14, sizeof(BITMAPINFOHEADER), 4);
        q95_put_le(q95_bmp_head + 18, (DWORD) width, 4);
        q95_put_le(q95_bmp_head + 22, (DWORD) height, 4);
        q95_put_le(q95_bmp_head + 26, 1, 2);
        q95_put_le(q95_bmp_head + 28, 24, 2);
        q95_put_le(q95_bmp_head + 30, BI_RGB, 4);
        q95_put_le(q95_bmp_head + 34, size, 4);
        grab->file = q95_write_bmp(name, (const BYTE *) bits, size);
        SetRect(&whole, 0, 0, (int) width, (int) height);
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

/* ---- the driver thread: keys for the shell's windows while the main thread pumps ------- */

static void q95_drive_hold(BYTE vk)
{
    if (q95_held_count < Q95_STEPS_HELD) {
        q95_held[q95_held_count++] = vk;
    }
    q95_vk(vk, 0);
}

static void q95_drive_free(BYTE vk)
{
    DWORD index;
    DWORD kept = 0;

    for (index = 0; index < q95_held_count; index++) {
        if (q95_held[index] != vk) {
            q95_held[kept++] = q95_held[index];
        }
    }
    q95_held_count = kept;
    q95_vk(vk, 1);
}

static void q95_drive_free_all(void)
{
    while (q95_held_count > 0) {
        q95_held_count--;
        q95_vk(q95_held[q95_held_count], 1);
    }
}

static int q95_switch_shown(void)
{
    HWND window = FindWindowA(Q95_SWITCH_CLASS, NULL);

    return window != NULL && IsWindowVisible(window);
}

/* A key may go out: the foreground window is of the class asked, or this program's, the shell's
 * or the switch window. */
static int q95_drive_may(const char *class_name)
{
    HWND front = GetForegroundWindow();

    if (class_name != NULL) {
        return q95_is_class(front, class_name);
    }
    return q95_keys_allowed() || q95_switch_shown();
}

static void q95_observe(const char *tag, int miss, BYTE vk, int grab)
{
    Q95Obs *obs;
    HWND front = GetForegroundWindow();
    HWND sw = FindWindowA(Q95_SWITCH_CLASS, NULL);
    DWORD answer = 0;

    if (q95_obs_count >= Q95_OBS) {
        return;
    }
    obs = &q95_obs[q95_obs_count];
    probe_zero(obs, sizeof(*obs));
    obs->tag = tag;
    obs->t = q95_now() - q95_drive_t0;
    obs->miss = miss;
    obs->vk = vk;
    obs->grab = grab;
    q95_who_text(front, obs->fg, sizeof(obs->fg));
    obs->fgp = q95_whose(front);
    obs->menus = (int) q95_menus_open();
    obs->sw_length = -1;
    if (sw != NULL) {
        obs->sw_found = 1;
        obs->sw_visible = IsWindowVisible(sw) != 0;
        GetWindowRect(sw, &obs->sw_rect);
        obs->sw_style = (DWORD) GetWindowLongA(sw, GWL_STYLE);
        obs->sw_ex = (DWORD) GetWindowLongA(sw, GWL_EXSTYLE);
        /* A short wait: the switch window's thread may be this program's main one, in its loop. */
        if (obs->sw_visible &&
            SendMessageTimeoutA(sw, WM_GETTEXT, sizeof(obs->sw_text), (LPARAM) obs->sw_text,
                                SMTO_ABORTIFHUNG, 300, &answer) != 0) {
            obs->sw_length = (long) answer;
        }
        obs->sw_text[sizeof(obs->sw_text) - 1] = '\0';
    }
    q95_obs_count++;
}

/* Waits for the foreground window's class; 0 when it did not come or the drive was stopped. */
static int q95_drive_wait_front(const char *class_name, DWORD ms)
{
    DWORD start = GetTickCount();

    while (!q95_is_class(GetForegroundWindow(), class_name)) {
        if (q95_drive_stop || GetTickCount() - start >= ms) {
            return 0;
        }
        Sleep(20);
    }
    return 1;
}

static int q95_drive_wait_menus(DWORD count, DWORD ms, int at_most)
{
    DWORD start = GetTickCount();

    for (;;) {
        DWORD open = q95_menus_open();

        if (at_most ? open <= count : open >= count) {
            return 1;
        }
        if (q95_drive_stop || GetTickCount() - start >= ms) {
            return 0;
        }
        Sleep(20);
    }
}

static void q95_drive_sleep(DWORD ms)
{
    DWORD start = GetTickCount();

    while (!q95_drive_stop && GetTickCount() - start < ms) {
        Sleep(10);
    }
}

/* Typing, each character as its key with Shift where the layout wants it, into the shell's box. */
static int q95_drive_type(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        SHORT key = VkKeyScanA(text[index]);
        BYTE vk = (BYTE) (key & 0xFF);
        int shift = (key & 0x100) != 0;

        if (q95_drive_stop || q95_whose(GetForegroundWindow()) != 'e') {
            q95_observe("type", 1, vk, -1);
            return 0;
        }
        if (shift) {
            q95_drive_hold(VK_SHIFT);
        }
        q95_vk(vk, 0);
        q95_vk(vk, 1);
        if (shift) {
            q95_drive_free(VK_SHIFT);
        }
        Sleep(15);
    }
    return 1;
}

/* One step; 0 stops the sequence. */
static int q95_drive_step(const Q95Step *step)
{
    switch (step->op) {
        case Q95_OP_DOWN:
            if (!q95_drive_may(step->text)) {
                q95_observe("down", 1, step->vk, -1);
                return 0;
            }
            q95_drive_hold(step->vk);
            return 1;
        case Q95_OP_UP:
            q95_drive_free(step->vk);
            return 1;
        case Q95_OP_TAP:
            if (!q95_drive_may(step->text)) {
                q95_observe("tap", 1, step->vk, -1);
                return 0;
            }
            if (step->vk == VK_RETURN) {
                q95_drive_enter = q95_now();
                q95_drive_enter_tick = GetTickCount();
            }
            q95_vk(step->vk, 0);
            q95_vk(step->vk, 1);
            return 1;
        case Q95_OP_CHORD:
            if (!q95_drive_may(step->text)) {
                q95_observe("chord", 1, step->vk, -1);
                return 0;
            }
            q95_drive_hold(step->mod);
            Sleep(30);
            q95_vk(step->vk, 0);
            q95_vk(step->vk, 1);
            Sleep(30);
            q95_drive_free(step->mod);
            return 1;
        case Q95_OP_TYPE:
            return q95_drive_type(step->text);
        case Q95_OP_WAIT:
            q95_drive_sleep(step->ms);
            return !q95_drive_stop;
        case Q95_OP_FG:
            if (!q95_drive_wait_front(step->text, step->ms)) {
                q95_observe("fgwait", 1, 0, -1);
                return 0;
            }
            return 1;
        case Q95_OP_MENUS:
            if (!q95_drive_wait_menus(step->vk, step->ms, 0)) {
                q95_observe("menuwait", 1, 0, -1);
                return 0;
            }
            return 1;
        case Q95_OP_NOMENU:
            q95_drive_wait_menus(0, step->ms, 1);
            return 1;
        case Q95_OP_OBS:
            q95_observe(step->text, 0, 0, -1);
            return 1;
        case Q95_OP_GRAB:
            if (q95_grab_count < Q95_GRABS) {
                q95_grab(&q95_grabs[q95_grab_count], step->text);
                q95_observe(step->text, 0, 0, (int) q95_grab_count);
                q95_grab_count++;
            }
            return 1;
        case Q95_OP_MARK:
            q95_observe(step->text, 0, 0, -1);
            return 1;
        default:
            return 0;
    }
}

static DWORD WINAPI q95_driver(LPVOID parameter)
{
    const Q95Step *step;

    (void) parameter;
    for (step = q95_steps; step->op != Q95_OP_END && !q95_drive_stop; step++) {
        if (!q95_drive_step(step)) {
            break;
        }
    }
    q95_drive_free_all();
    q95_drive_done = 1;
    return 0;
}

/* The driver run to its end while this thread pumps; whatever it holds let go at the cap. */
static void q95_drive_run(const char *tag, const Q95Step *steps, DWORD cap)
{
    DWORD start = GetTickCount();
    DWORD id;

    q95_steps = steps;
    q95_drive_stop = 0;
    q95_drive_done = 0;
    q95_obs_count = 0;
    q95_grab_count = 0;
    q95_held_count = 0;
    q95_drive_enter = 0;
    q95_drive_t0 = q95_now();
    q95_drive_thread = CreateThread(NULL, 0, q95_driver, NULL, 0, &id);
    if (q95_drive_thread == NULL) {
        probe_start("drive");
        probe_str("c", tag);
        probe_str("thread", "0");
        probe_end();
        return;
    }
    while (!q95_drive_done) {
        q95_pump_pending();
        if (GetTickCount() - start >= cap) {
            q95_drive_stop = 1;
        }
        if (GetTickCount() - start >= cap + 3000) {
            break;
        }
        Sleep(10);
    }
    q95_pump_pending();
    WaitForSingleObject(q95_drive_thread, 2000);
    CloseHandle(q95_drive_thread);
    q95_drive_thread = NULL;
}

/* What the driver saw, its misses and its pictures. */
static void q95_drive_print(const char *tag)
{
    DWORD index;
    DWORD shot;
    char whose[2];

    for (index = 0; index < q95_obs_count; index++) {
        const Q95Obs *obs = &q95_obs[index];

        whose[0] = obs->fgp;
        whose[1] = '\0';
        probe_start(obs->miss ? "fgmiss" : "ob");
        probe_str("c", tag);
        probe_str("f", obs->tag);
        probe_u32("t", obs->t);
        probe_short_text("fg", obs->fg);
        probe_str("p", whose);
        probe_u32("mn", (DWORD) obs->menus);
        if (obs->miss) {
            probe_hex("vk", obs->vk);
        }
        probe_end();
        if (obs->sw_found) {
            probe_start("obs");
            probe_str("c", tag);
            probe_str("f", obs->tag);
            probe_u32("vis", (DWORD) obs->sw_visible);
            probe_rect("rc", &obs->sw_rect);
            probe_hex("st", obs->sw_style);
            probe_hex("ex", obs->sw_ex);
            probe_s32("len", obs->sw_length);
            probe_end();
            if (obs->sw_length > 0) {
                probe_start("obt");
                probe_str("c", tag);
                probe_str("f", obs->tag);
                probe_short_text("tx", obs->sw_text);
                probe_end();
            }
        }
        if (obs->grab >= 0 && (DWORD) obs->grab < q95_grab_count) {
            const Q95Grab *grab = &q95_grabs[obs->grab];

            probe_start("grab");
            probe_str("c", tag);
            probe_str("f", grab->name);
            probe_u32("taken", (DWORD) grab->taken);
            probe_u32("file", (DWORD) grab->file);
            probe_hex("crc", grab->crc);
            probe_end();
            for (shot = 0; shot < grab->count; shot++) {
                probe_start("grabw");
                probe_str("f", grab->name);
                probe_short_text("w", grab->windows[shot].name);
                probe_rect("r", &grab->windows[shot].rect);
                probe_hex("crc", grab->windows[shot].crc);
                probe_end();
            }
        }
    }
    probe_start("drv");
    probe_str("c", tag);
    probe_u32("n", q95_obs_count);
    probe_u32("stop", (DWORD) q95_drive_stop);
    probe_u32("done", (DWORD) q95_drive_done);
    probe_end();
}

/* ---- window procedures ------------------------------------------------------------------ */

/*
 * The windows most entries make: traced while q95_tracing, kept on the timeline
 * while q95_noting.
 */
static LRESULT CALLBACK q95_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = q95_tracing && probe_quiet == 0 && message != WM_TIMER && message != 0x0118;
    LRESULT result;

    q95_note(window, message, wparam);
    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

/* A WM_SETTINGCHANGE one of Q95SPI's windows heard, from whichever thread owns it. */
static void q95_rx_note(HWND window, char kind, WPARAM wparam, LPARAM lparam)
{
    const char *name = q95_name_of(window);
    Q95Rx *rx;

    EnterCriticalSection(&q95_rx_lock);
    if (q95_rx_count < Q95_RXS) {
        rx = &q95_rx[q95_rx_count++];
        rx->who = name != NULL ? name[0] : '?';
        rx->kind = kind;
        rx->ism = (char) (InSendMessage() != 0 ? '1' : '0');
        rx->during = (char) (q95_in_call != 0 ? '1' : '0');
        rx->t = (long) (GetTickCount() - q95_call_tick);
        rx->wparam = (DWORD) wparam;
        rx->text[0] = '\0';
        if (lparam == 0) {
            rx->lp = '0';
        } else if (!IsBadStringPtrA((LPCSTR) lparam, 64)) {
            rx->lp = 's';
            q95_copy(rx->text, (const char *) lparam, sizeof(rx->text));
        } else {
            rx->lp = 'x';
        }
    } else {
        q95_rx_lost++;
    }
    LeaveCriticalSection(&q95_rx_lock);
}

static LRESULT CALLBACK q95_spi_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    DWORD thread = GetCurrentThreadId();
    int main_thread = thread == q95_main_tid;
    char kind = 'S';
    LRESULT result;

    if (main_thread) {
        kind = probe_ms_enter();
    } else if (thread == q95_spi_t_tid) {
        kind = q95_t_dispatching ? 'D' : 'S';
    } else if (thread == q95_spi_b_tid) {
        kind = q95_b_dispatching ? 'D' : 'S';
    }
    if (message == WM_SETTINGCHANGE) {
        q95_rx_note(window, kind, wparam, lparam);
    }
    if (message == Q95_BUSY) {
        Sleep((DWORD) wparam);
        result = 0;
    } else if (message == Q95_BYE) {
        DestroyWindow(window);
        PostQuitMessage(0);
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (main_thread) {
        probe_ms_leave();
    }
    return result;
}

/* The main thread's mailbox: the settings child's reports and its arrival. */
static LRESULT CALLBACK q95_box_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == Q95_RX) {
        DWORD flags = HIWORD(wparam);
        Q95Rx *rx;

        EnterCriticalSection(&q95_rx_lock);
        if (q95_rx_count < Q95_RXS) {
            rx = &q95_rx[q95_rx_count++];
            rx->who = (flags & 4) != 0 ? 'q' : 'p';
            rx->kind = (flags & 8) != 0 ? 'D' : 'S';
            rx->ism = (flags & 1) != 0 ? '1' : '0';
            rx->during = '-';
            rx->t = (long) ((DWORD) lparam - q95_call_tick);
            rx->wparam = LOWORD(wparam);
            rx->lp = (flags & 2) != 0 ? 'x' : '0';
            rx->text[0] = '\0';
        } else {
            q95_rx_lost++;
        }
        LeaveCriticalSection(&q95_rx_lock);
        return 0;
    }
    if (message == Q95_KID_UP) {
        q95_kid_up = 1;
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static char q95_cursor_code(HCURSOR cursor)
{
    if (cursor == NULL) {
        return 'n';
    }
    if (cursor == q95_arrow) {
        return 'a';
    }
    if (cursor == q95_starting) {
        return 's';
    }
    if (cursor == q95_wait) {
        return 'w';
    }
    return 'o';
}

static char q95_mouse_code(UINT message)
{
    switch (message) {
        case 0:
            return '0';
        case WM_MOUSEMOVE:
            return 'm';
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
            return 'd';
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
            return 'u';
        default:
            return 'o';
    }
}

/*
 * Q95CUR's launcher, under the pointer: its timer samples GetCursor, which
 * answers this thread's cursor (Q83ACT's samples under Program Manager stayed
 * the hourglass this thread started with, the pointer being elsewhere), and
 * every second tick nudges the pointer a pixel, so that WM_SETCURSOR comes.
 */
static LRESULT CALLBACK q95_launch_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_TIMER && wparam == 7) {
        if (q95_sampling && q95_sample_count < Q95_SAMPLES) {
            q95_samples[q95_sample_count] = q95_cursor_code(GetCursor());
            q95_sample_ms[q95_sample_count] = (WORD) (GetTickCount() - q95_sample_t0);
            q95_sample_count++;
        }
        q95_timer_ticks++;
        if (q95_sampling && (q95_timer_ticks & 1) == 0) {
            q95_nudge_at = GetTickCount();
            q95_move(q95_nudge_x + (long) ((q95_timer_ticks >> 1) & 1), q95_nudge_y);
        }
        return 0;
    }
    if (message == WM_SETCURSOR) {
        char pre = q95_cursor_code(GetCursor());
        LRESULT result = DefWindowProcA(window, message, wparam, lparam);

        if (q95_sampling && q95_set_count < Q95_SETS) {
            q95_set_ms[q95_set_count] = (WORD) (GetTickCount() - q95_sample_t0);
            q95_set_hit[q95_set_count] = (BYTE) LOWORD(lparam);
            q95_set_pre[q95_set_count] = pre;
            q95_set_post[q95_set_count] = q95_cursor_code(GetCursor());
            q95_set_nudged[q95_set_count] =
                (BYTE) (q95_mouse_code(HIWORD(lparam)) | (GetTickCount() - q95_nudge_at < 60 ? 0x80
                                                                                             : 0));
            q95_set_count++;
        }
        return result;
    }
    if (message == Q95_SHOWN) {
        if (q95_sampling && q95_peer_shown == 0) {
            q95_peer_shown = (DWORD) lparam - q95_sample_t0 + 1;
        }
        return 0;
    }
    if (message == Q95_READY) {
        if (q95_sampling && q95_peer_ready == 0) {
            q95_peer_ready = (DWORD) lparam - q95_sample_t0 + 1;
        }
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* The tray's callbacks to Q95ICON's and Q95APPB's windows. */
static LRESULT CALLBACK q95_note_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message >= Q95_NI_CALLBACK && message < Q95_AB_CALLBACK + 8) {
        if (q95_cb_count < sizeof(q95_cb_message) / sizeof(q95_cb_message[0])) {
            q95_cb_message[q95_cb_count] = message;
            q95_cb_wparam[q95_cb_count] = (DWORD) wparam;
            q95_cb_lparam[q95_cb_count] = (DWORD) lparam;
            q95_cb_t[q95_cb_count] = q95_now() - q95_cb_base;
            q95_cb_count++;
        }
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q95_register(const char *name, WNDPROC proc)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q95_instance;
    wc.hIcon = LoadIconA(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static HWND q95_window(const char *class_name, const char *title, DWORD ex_style, DWORD style,
                       long x, long y, long width, long height, HWND owner)
{
    return CreateWindowExA(ex_style, class_name, title, style, (int) x, (int) y, (int) width,
                           (int) height, owner, NULL, q95_instance, NULL);
}

/* ---- the children ---------------------------------------------------------------------- */

static LRESULT CALLBACK q95_kid_spi_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_SETTINGCHANGE && q95_kid_box != NULL) {
        DWORD flags = 0;

        if (InSendMessage()) {
            flags |= 1;
        }
        if (lparam != 0) {
            flags |= 2;
        }
        if (GetWindowLongA(window, GWL_USERDATA) == 1) {
            flags |= 4;
        }
        if (q95_kid_dispatching) {
            flags |= 8;
        }
        PostMessageA(q95_kid_box, Q95_RX, MAKEWPARAM(LOWORD(wparam), flags),
                     (LPARAM) GetTickCount());
    }
    if (message == WM_TIMER) {
        KillTimer(window, 1);
        DestroyWindow(window);
        return 0;
    }
    if (message == WM_DESTROY && GetWindowLongA(window, GWL_USERDATA) == 0) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/*
 * Q95SPI's other process: a shown window p and a hidden one q, each reporting
 * what it hears to the parent's mailbox; it goes when p is closed, or after
 * 45 s should the parent have died. p is never active.
 */
static void q95_kid_spi(void)
{
    HWND shown;
    HWND hidden;
    MSG message;

    q95_register(Q95_PEER_CLASS, q95_kid_spi_proc);
    q95_kid_box = FindWindowA(Q95_BOX_CLASS, NULL);
    shown = q95_window(Q95_PEER_CLASS, "Q95 p", 0, WS_OVERLAPPEDWINDOW, 440, 330, 160, 90, NULL);
    hidden = q95_window(Q95_PEER_CLASS, "Q95 q", 0, WS_OVERLAPPEDWINDOW, 440, 330, 160, 90, NULL);
    if (shown == NULL || hidden == NULL || q95_kid_box == NULL) {
        ExitProcess(Q95_CODE | 0xE1);
    }
    SetWindowLongA(hidden, GWL_USERDATA, 1);
    ShowWindow(shown, SW_SHOWNOACTIVATE);
    SetTimer(shown, 1, Q95_KID_LIFE_MS, NULL);
    PostMessageA(q95_kid_box, Q95_KID_UP, 0, 0);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        q95_kid_dispatching = 1;
        DispatchMessageA(&message);
        q95_kid_dispatching = 0;
    }
    if (IsWindow(hidden)) {
        DestroyWindow(hidden);
    }
    ExitProcess(Q95_CODE | 0x01);
}

static LRESULT CALLBACK q95_peer_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_TIMER) {
        KillTimer(window, 1);
        DestroyWindow(window);
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/*
 * A cursor peer: its window shown, then its first GetMessage at once (g0) or
 * after 3 s (g3), each moment posted to the launcher with its tick count. It
 * goes when closed, or after 9 s.
 */
static void q95_kid_gui(int late)
{
    HWND launcher = FindWindowA(Q95_LAUNCH_CLASS, NULL);
    HWND window;
    MSG message;

    q95_register(Q95_PEER_CLASS, q95_peer_proc);
    window = q95_window(Q95_PEER_CLASS, late ? "Q95 g3" : "Q95 g0", 0, WS_OVERLAPPEDWINDOW, 20,
                        20, 220, 120, NULL);
    if (window == NULL) {
        ExitProcess(Q95_CODE | 0xE2);
    }
    ShowWindow(window, SW_SHOWNORMAL);
    UpdateWindow(window);
    if (launcher != NULL) {
        PostMessageA(launcher, Q95_SHOWN, 0, (LPARAM) GetTickCount());
    }
    if (late) {
        Sleep(Q95_G3_SLEEP_MS);
    }
    SetTimer(window, 1, Q95_PEER_LIFE_MS, NULL);
    if (launcher != NULL) {
        PostMessageA(launcher, Q95_READY, 0, (LPARAM) GetTickCount());
    }
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    ExitProcess(Q95_CODE | (late ? 0x03UL : 0x02UL));
}

/* The windowless peer: no call into USER at all, only an event set as it starts. */
static void q95_kid_nowin(void)
{
    HANDLE event = CreateEventA(NULL, TRUE, FALSE, "Q95CURNW");

    if (event != NULL) {
        SetEvent(event);
    }
    Sleep(Q95_NW_LIFE_MS);
    if (event != NULL) {
        CloseHandle(event);
    }
    ExitProcess(Q95_CODE | 0x04);
}

static void q95_child(void)
{
    if (probe_has_argument(Q95_KID " " Q95_ROLE_NW)) {
        q95_kid_nowin();
    }
    if (probe_has_argument(Q95_KID " " Q95_ROLE_SPI)) {
        q95_kid_spi();
    }
    if (probe_has_argument(Q95_KID " " Q95_ROLE_G0)) {
        q95_kid_gui(0);
    }
    if (probe_has_argument(Q95_KID " " Q95_ROLE_G3)) {
        q95_kid_gui(1);
    }
    ExitProcess(Q95_CODE | 0xE0);
}

/* ---- the entries' common start ---------------------------------------------------------- */

static void q95_bind(void)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    HMODULE mm = LoadLibraryA("WINMM.DLL");

    q95_mm = mm != NULL ? (Q95TimeGetTime) GetProcAddress(mm, "timeGetTime") : NULL;
    q95_set_dblclk = (Q95SetDoubleClick) GetProcAddress(user, "SetDoubleClickTime");
    q95_shell = LoadLibraryA("SHELL32.DLL");
    probe_start("bind");
    probe_str("clk", q95_mm != NULL ? "mm" : "tick");
    probe_u32("sdc", (DWORD) (q95_set_dblclk != NULL));
    probe_u32("shell", (DWORD) (q95_shell != NULL));
    probe_end();
}

/*
 * An entry for copy B's capture boot: "absent" and nothing else without
 * Explorer's tray, "skip" without the copy's marker when it changes state.
 * Answers whether the entry goes on.
 */
static int q95_explorer_begin(int changes_state)
{
    probe_in_init(q95_id);
    probe_env("start");
    q95_bind();
    if (!q95_tray_bind()) {
        probe_start("tray");
        probe_str("found", "absent");
        probe_end();
        return 0;
    }
    if (changes_state && !q95_exists(Q95_MARKER)) {
        probe_start("skip");
        probe_str("why", "nocopyb");
        probe_end();
        return 0;
    }
    probe_start("tray");
    probe_str("found", "s");
    probe_u32("tabs", (DWORD) (q95_tabs != NULL));
    probe_u32("page", (DWORD) (q95_page != NULL));
    probe_end();
    q95_tray_lines("start");
    q95_others_line("start");
    return 1;
}

/* What follows a word on the command line, or NULL. */
static const char *q95_after(const char *word)
{
    const char *command = GetCommandLineA();
    DWORD index;

    if (command == NULL) {
        return NULL;
    }
    for (index = 0; command[index] != '\0'; index++) {
        DWORD length = 0;

        while (word[length] != '\0' && command[index + length] == word[length]) {
            length++;
        }
        if (word[length] == '\0') {
            return command + index + length;
        }
    }
    return NULL;
}

/* A long text on up to three lines of three 24-character fields (key0..key8). */
static void q95_long_lines(const char *tag, const char *key, const char *text)
{
    static const char digits[] = "012345678";
    DWORD length = (DWORD) lstrlenA(text);
    DWORD line;
    DWORD field;
    char piece[25];
    char name[8];
    DWORD at;

    for (line = 0; line < 3; line++) {
        if (line != 0 && line * 72 >= length) {
            break;
        }
        probe_start(tag);
        probe_u32("l", line);
        for (field = 0; field < 3; field++) {
            DWORD from = line * 72 + field * 24;

            if (field != 0 && from >= length) {
                break;
            }
            for (at = 0; at < 24 && from + at < length; at++) {
                piece[at] = text[from + at];
                if (piece[at] == '|' || piece[at] == ';' || piece[at] < ' ') {
                    piece[at] = '_';
                }
            }
            piece[at] = '\0';
            q95_copy(name, key, 6);
            name[lstrlenA(name) + 1] = '\0';
            name[lstrlenA(name)] = digits[line * 3 + field];
            probe_str(name, at != 0 ? piece : "-");
        }
        probe_end();
    }
}

static void q95_hex_text(char *text, const BYTE *data, DWORD count)
{
    static const char table[] = "0123456789ABCDEF";
    DWORD index;

    for (index = 0; index < count; index++) {
        text[index * 2] = table[data[index] >> 4];
        text[index * 2 + 1] = table[data[index] & 0xF];
    }
    text[count * 2] = '\0';
}

/* A value's bytes, 36 to a line as three fields of 12. */
static void q95_bytes_lines(const char *tag, const char *at, const BYTE *data, DWORD size)
{
    static const char *const keys[3] = {"h0", "h1", "h2"};
    char text[25];
    DWORD offset;
    DWORD field;

    for (offset = 0; offset < size; offset += 36) {
        probe_start(tag);
        probe_str("at", at);
        probe_u32("o", offset);
        for (field = 0; field < 3 && offset + field * 12 < size; field++) {
            DWORD count = size - (offset + field * 12);

            if (count > 12) {
                count = 12;
            }
            q95_hex_text(text, data + offset + field * 12, count);
            probe_str(keys[field], text);
        }
        probe_end();
    }
}

/* ---- Q95SPI: WM_SETTINGCHANGE ------------------------------------------------------------ */

#define Q95_AREA_NONE 0
#define Q95_AREA_SMALL 1
#define Q95_AREA_FOUND 2
#define Q95_AREA_NULL 3
#define Q95_AREA_OUT 4
#define Q95_AREA_EMPTY 5
#define Q95_SPIF_BOTH (SPIF_UPDATEINIFILE | SPIF_SENDCHANGE)
#define Q95_MOUSE_KEY "Control Panel\\Mouse"
#define Q95_SPEED "DoubleClickSpeed"

typedef struct Q95SpiCase
{
    const char *tag;
    UINT action;
    UINT value;
    int area;
    UINT flags;
    int busy;
} Q95SpiCase;

/* Each change is followed by its undoing with the same flags; value 0 is the time found. */
static const Q95SpiCase q95_spi_cases[] = {
    {"wa", SPI_SETWORKAREA, 0, Q95_AREA_SMALL, Q95_SPIF_BOTH, 0},
    {"wa0", SPI_SETWORKAREA, 0, Q95_AREA_FOUND, Q95_SPIF_BOTH, 0},
    {"was", SPI_SETWORKAREA, 0, Q95_AREA_SMALL, SPIF_SENDCHANGE, 0},
    {"was0", SPI_SETWORKAREA, 0, Q95_AREA_FOUND, SPIF_SENDCHANGE, 0},
    {"wau", SPI_SETWORKAREA, 0, Q95_AREA_SMALL, SPIF_UPDATEINIFILE, 0},
    {"wau0", SPI_SETWORKAREA, 0, Q95_AREA_FOUND, SPIF_UPDATEINIFILE, 0},
    {"wan", SPI_SETWORKAREA, 0, Q95_AREA_SMALL, 0, 0},
    {"wan0", SPI_SETWORKAREA, 0, Q95_AREA_FOUND, 0, 0},
    {"dc", SPI_SETDOUBLECLICKTIME, 600, Q95_AREA_NONE, Q95_SPIF_BOTH, 0},
    {"dc0", SPI_SETDOUBLECLICKTIME, 0, Q95_AREA_NONE, Q95_SPIF_BOTH, 0},
    {"dcs", SPI_SETDOUBLECLICKTIME, 600, Q95_AREA_NONE, SPIF_SENDCHANGE, 0},
    {"dcs0", SPI_SETDOUBLECLICKTIME, 0, Q95_AREA_NONE, SPIF_SENDCHANGE, 0},
    {"dcu", SPI_SETDOUBLECLICKTIME, 600, Q95_AREA_NONE, SPIF_UPDATEINIFILE, 0},
    {"dcu0", SPI_SETDOUBLECLICKTIME, 0, Q95_AREA_NONE, SPIF_UPDATEINIFILE, 0},
    {"dcn", SPI_SETDOUBLECLICKTIME, 600, Q95_AREA_NONE, 0, 0},
    {"dcn0", SPI_SETDOUBLECLICKTIME, 0, Q95_AREA_NONE, 0, 0},
    {"busy", SPI_SETDOUBLECLICKTIME, 600, Q95_AREA_NONE, Q95_SPIF_BOTH, 1},
    {"busy0", SPI_SETDOUBLECLICKTIME, 0, Q95_AREA_NONE, Q95_SPIF_BOTH, 0},
    {"busyb", SPI_SETDOUBLECLICKTIME, 600, Q95_AREA_NONE, Q95_SPIF_BOTH, 1},
    {"busyb0", SPI_SETDOUBLECLICKTIME, 0, Q95_AREA_NONE, Q95_SPIF_BOTH, 0},
    {"wnull", SPI_SETWORKAREA, 0, Q95_AREA_NULL, 0, 0},
    {"wnull0", SPI_SETWORKAREA, 0, Q95_AREA_FOUND, 0, 0},
    {"wout", SPI_SETWORKAREA, 0, Q95_AREA_OUT, 0, 0},
    {"wout0", SPI_SETWORKAREA, 0, Q95_AREA_FOUND, 0, 0},
    {"wempty", SPI_SETWORKAREA, 0, Q95_AREA_EMPTY, 0, 0},
    {"wempty0", SPI_SETWORKAREA, 0, Q95_AREA_FOUND, 0, 0},
};

static const char *const q95_area_names[] = {"-", "small", "found", "null", "out", "empty"};

static RECT q95_spi_work;
static DWORD q95_spi_dblclk;
static HWND q95_spi_x;
static HWND q95_spi_m;
static char q95_speed_reg[32];
static DWORD q95_speed_reg_type;
static int q95_speed_reg_had;
static char q95_speed_ini[32];
static int q95_speed_ini_had;

static void q95_speed_read(char *reg, DWORD *type, int *reg_had, char *ini, int *ini_had)
{
    HKEY key;
    DWORD size = 32;

    reg[0] = '\0';
    *type = 0;
    *reg_had = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q95_MOUSE_KEY, 0, KEY_READ, &key) == ERROR_SUCCESS) {
        *reg_had = RegQueryValueExA(key, Q95_SPEED, NULL, type, (BYTE *) reg, &size) ==
                   ERROR_SUCCESS;
        reg[31] = '\0';
        RegCloseKey(key);
    }
    GetProfileStringA("windows", Q95_SPEED, "\001", ini, 32);
    *ini_had = ini[0] != '\001';
    if (!*ini_had) {
        ini[0] = '\0';
    }
}

static void q95_speed_line(const char *when)
{
    char reg[32];
    char ini[32];
    DWORD type;
    int reg_had;
    int ini_had;

    q95_speed_read(reg, &type, &reg_had, ini, &ini_had);
    probe_start("speed");
    probe_str("at", when);
    probe_u32("reg", (DWORD) reg_had);
    probe_u32("t", type);
    probe_short_text("rv", reg_had ? reg : "-");
    probe_u32("ini", (DWORD) ini_had);
    probe_short_text("iv", ini_had ? ini : "-");
    probe_end();
}

/* The double-click speed WIN.INI and the registry kept, as found; answers whether they are so. */
static int q95_speed_restore(void)
{
    char reg[32];
    char ini[32];
    DWORD type;
    int reg_had;
    int ini_had;
    HKEY key;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q95_MOUSE_KEY, 0, KEY_ALL_ACCESS, &key) == ERROR_SUCCESS) {
        if (q95_speed_reg_had) {
            RegSetValueExA(key, Q95_SPEED, 0, q95_speed_reg_type, (const BYTE *) q95_speed_reg,
                           (DWORD) lstrlenA(q95_speed_reg) + 1);
        } else {
            RegDeleteValueA(key, Q95_SPEED);
        }
        RegCloseKey(key);
    }
    WriteProfileStringA("windows", Q95_SPEED, q95_speed_ini_had ? q95_speed_ini : NULL);
    q95_speed_read(reg, &type, &reg_had, ini, &ini_had);
    return reg_had == q95_speed_reg_had && ini_had == q95_speed_ini_had &&
           (!reg_had || lstrcmpA(reg, q95_speed_reg) == 0) &&
           (!ini_had || lstrcmpA(ini, q95_speed_ini) == 0);
}

static DWORD WINAPI q95_spi_thread(LPVOID parameter)
{
    int busy = (int) (DWORD) parameter;
    HWND window;
    MSG message;

    window = q95_window(Q95_SPI_CLASS, busy ? "Q95 b" : "Q95 t", 0, WS_OVERLAPPEDWINDOW,
                        busy ? 240 : 20, 160, 200, 110, NULL);
    if (window != NULL) {
        ShowWindow(window, SW_SHOWNOACTIVATE);
    }
    if (busy) {
        q95_spi_b = window;
    } else {
        q95_spi_t = window;
    }
    SetEvent(q95_spi_ready);
    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        if (busy) {
            q95_b_dispatching = 1;
        } else {
            q95_t_dispatching = 1;
        }
        DispatchMessageA(&message);
        q95_b_dispatching = 0;
        q95_t_dispatching = 0;
    }
    return 0;
}

static HANDLE q95_spi_start_thread(int busy, DWORD *tid)
{
    HANDLE thread;

    ResetEvent(q95_spi_ready);
    thread = CreateThread(NULL, 0, q95_spi_thread, (LPVOID) (DWORD) busy, 0, tid);
    if (thread != NULL) {
        WaitForSingleObject(q95_spi_ready, 5000);
    }
    return thread;
}

static void q95_thread_end(HANDLE thread, HWND window)
{
    DWORD start = GetTickCount();

    if (window != NULL && IsWindow(window)) {
        PostMessageA(window, Q95_BYE, 0, 0);
    }
    if (thread == NULL) {
        return;
    }
    while (WaitForSingleObject(thread, 20) != WAIT_OBJECT_0 && GetTickCount() - start < 5000) {
        q95_pump_pending();
    }
    CloseHandle(thread);
}

/*
 * One line for each window that heard the change, then the ones that did
 * not. The records stay locked meanwhile: a late arrival waits for the lines.
 */
static void q95_rx_lines(const char *tag)
{
    static const char order[] = "ahcodmxtbpq";
    DWORD count;
    DWORD lost;
    DWORD index;
    DWORD letter;
    char none[16];
    DWORD silent = 0;
    char text[2];

    EnterCriticalSection(&q95_rx_lock);
    count = q95_rx_count;
    lost = q95_rx_lost;
    for (letter = 0; order[letter] != '\0'; letter++) {
        const Q95Rx *first = NULL;
        DWORD heard = 0;

        for (index = 0; index < count; index++) {
            if (q95_rx[index].who == order[letter]) {
                if (first == NULL) {
                    first = &q95_rx[index];
                }
                heard++;
            }
        }
        if (first == NULL) {
            none[silent++] = order[letter];
            continue;
        }
        text[1] = '\0';
        probe_start("rx");
        probe_str("c", tag);
        text[0] = order[letter];
        probe_str("w", text);
        probe_u32("n", heard);
        probe_s32("t", first->t);
        text[0] = first->kind;
        probe_str("k", text);
        text[0] = first->ism;
        probe_str("ism", text);
        text[0] = first->during;
        probe_str("in", text);
        probe_hex("wp", first->wparam);
        text[0] = first->lp;
        probe_str("lp", text);
        if (first->lp == 's') {
            probe_short_text("lt", first->text);
        }
        probe_end();
    }
    LeaveCriticalSection(&q95_rx_lock);
    none[silent] = '\0';
    probe_start("rxnone");
    probe_str("c", tag);
    probe_str("w", silent != 0 ? none : "-");
    probe_u32("n", count);
    probe_u32("lost", lost);
    probe_end();
}

static void q95_spi_case(const Q95SpiCase *one)
{
    RECT asked;
    RECT work;
    RECT maximized;
    void *pointer = NULL;
    UINT value = one->value;
    BOOL answer;
    DWORD error;
    DWORD start;
    DWORD elapsed;

    switch (one->area) {
        case Q95_AREA_SMALL:
            SetRect(&asked, 0, 0, 640, 400);
            pointer = &asked;
            break;
        case Q95_AREA_FOUND:
            asked = q95_spi_work;
            pointer = &asked;
            break;
        case Q95_AREA_OUT:
            SetRect(&asked, -10, -10, 700, 500);
            pointer = &asked;
            break;
        case Q95_AREA_EMPTY:
            SetRect(&asked, 10, 10, 10, 10);
            pointer = &asked;
            break;
        default:
            break;
    }
    if (one->action == SPI_SETDOUBLECLICKTIME && value == 0) {
        value = q95_spi_dblclk;
    }
    if (one->busy && q95_spi_b != NULL) {
        PostMessageA(q95_spi_b, Q95_BUSY, Q95_BUSY_MS, 0);
        Sleep(150);
    }
    EnterCriticalSection(&q95_rx_lock);
    q95_rx_count = 0;
    q95_rx_lost = 0;
    LeaveCriticalSection(&q95_rx_lock);
    q95_case(one->tag);
    q95_call_tick = GetTickCount();
    start = q95_now();
    q95_in_call = 1;
    SetLastError(0x9595);
    answer = SystemParametersInfoA(one->action, value, pointer, one->flags);
    error = GetLastError();
    q95_in_call = 0;
    elapsed = q95_now() - start;
    q95_pump(one->busy ? Q95_BUSY_AFTER_MS : Q95_SPI_AFTER_MS);
    SetRect(&work, -1, -1, -1, -1);
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    probe_start("spi");
    probe_str("c", one->tag);
    probe_u32("a", one->action);
    probe_u32("v", value);
    probe_str("ar", q95_area_names[one->area]);
    probe_u32("fl", one->flags);
    probe_u32("r", (DWORD) answer);
    q95_error("err", error);
    probe_u32("el", elapsed);
    probe_end();
    probe_start("spiw");
    probe_str("c", one->tag);
    probe_rect("wa", &work);
    probe_u32("dbl", GetDoubleClickTime());
    if (q95_spi_x != NULL && one->action == SPI_SETWORKAREA) {
        GetWindowRect(q95_spi_x, &maximized);
        probe_rect("xr", &maximized);
        probe_u32("xz", (DWORD) (IsZoomed(q95_spi_x) != 0));
        GetWindowRect(q95_spi_m, &maximized);
        probe_rect("mr", &maximized);
    }
    probe_end();
    q95_rx_lines(one->tag);
}

static void q95_spi(void)
{
    HWND a;
    HWND h;
    HWND c;
    HWND o;
    HWND d;
    HWND m;
    HANDLE t_thread;
    HANDLE b_thread;
    PROCESS_INFORMATION process;
    BOOL spawned;
    DWORD start;
    DWORD index;
    DWORD code = 0;
    RECT work;
    int restored;
    int speed_back;

    probe_in_init(q95_id);
    probe_env("start");
    q95_bind();
    if (!q95_exists(Q95_MARKER)) {
        probe_start("skip");
        probe_str("why", "nocopyb");
        probe_end();
        return;
    }
    InitializeCriticalSection(&q95_rx_lock);
    q95_spi_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    SetRect(&q95_spi_work, -1, -1, -1, -1);
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &q95_spi_work, 0);
    q95_spi_dblclk = GetDoubleClickTime();
    q95_speed_read(q95_speed_reg, &q95_speed_reg_type, &q95_speed_reg_had, q95_speed_ini,
                   &q95_speed_ini_had);
    probe_start("found");
    probe_rect("wa", &q95_spi_work);
    probe_u32("dbl", q95_spi_dblclk);
    probe_end();
    q95_speed_line("pre");

    q95_register(Q95_SPI_CLASS, q95_spi_proc);
    q95_register(Q95_BOX_CLASS, q95_box_proc);
    q95_box = q95_window(Q95_BOX_CLASS, "Q95 box", 0, WS_POPUP, 0, 0, 10, 10, NULL);
    a = q95_window(Q95_SPI_CLASS, "Q95 a", 0, WS_OVERLAPPEDWINDOW, 20, 20, 200, 110, NULL);
    h = q95_window(Q95_SPI_CLASS, "Q95 h", 0, WS_OVERLAPPEDWINDOW, 20, 20, 200, 110, NULL);
    c = q95_window(Q95_SPI_CLASS, "Q95 c", 0, WS_CHILD | WS_VISIBLE, 10, 10, 60, 30, a);
    o = q95_window(Q95_SPI_CLASS, "Q95 o", 0, WS_POPUP | WS_CAPTION | WS_SYSMENU, 60, 60, 160, 80,
                   a);
    d = q95_window(Q95_SPI_CLASS, "Q95 d", 0, WS_OVERLAPPEDWINDOW | WS_DISABLED, 240, 20, 200, 110,
                   NULL);
    m = q95_window(Q95_SPI_CLASS, "Q95 m", 0, WS_OVERLAPPEDWINDOW, 460, 20, 160, 100, NULL);
    q95_spi_x = q95_window(Q95_SPI_CLASS, "Q95 x", 0, WS_OVERLAPPEDWINDOW, 300, 200, 200, 110,
                           NULL);
    q95_name(a, "a");
    q95_name(h, "h");
    q95_name(c, "c");
    q95_name(o, "o");
    q95_name(d, "d");
    q95_name(m, "m");
    q95_name(q95_spi_x, "x");
    q95_spi_m = m;
    ShowWindow(q95_spi_x, SW_SHOWMAXIMIZED);
    ShowWindow(a, SW_SHOWNORMAL);
    ShowWindow(o, SW_SHOWNA);
    ShowWindow(d, SW_SHOWNOACTIVATE);
    ShowWindow(m, SW_SHOWMINNOACTIVE);
    SetForegroundWindow(a);
    t_thread = q95_spi_start_thread(0, &q95_spi_t_tid);
    b_thread = q95_spi_start_thread(1, &q95_spi_b_tid);
    q95_name(q95_spi_t, "t");
    q95_name(q95_spi_b, "b");
    q95_kid_up = 0;
    spawned = probe_spawn_self(Q95_KID " " Q95_ROLE_SPI, &process);
    start = GetTickCount();
    while (spawned && !q95_kid_up && GetTickCount() - start < Q95_KID_WAIT_MS) {
        q95_pump(20);
    }
    q95_pump(Q95_SETTLE_MS);
    probe_start("setup");
    probe_set("a", a);
    probe_set("h", h);
    probe_set("c", c);
    probe_set("o", o);
    probe_set("d", d);
    probe_set("m", m);
    probe_set("x", q95_spi_x);
    probe_set("t", q95_spi_t);
    probe_set("b", q95_spi_b);
    probe_u32("kid", (DWORD) q95_kid_up);
    probe_end();
    q95_window_line("setup", "pre", "x", q95_spi_x);
    q95_window_line("setup", "pre", "m", m);

    for (index = 0; index < sizeof(q95_spi_cases) / sizeof(q95_spi_cases[0]); index++) {
        const Q95SpiCase *one = &q95_spi_cases[index];
        int undoing = one->action == SPI_SETWORKAREA ? one->area == Q95_AREA_FOUND
                                                     : one->value == 0;

        /* An undoing always runs; a change only while there is time. */
        if (!undoing && q95_late(one->tag)) {
            continue;
        }
        q95_spi_case(one);
    }

    /* Put back what the cases may have left. */
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    if (!EqualRect(&work, &q95_spi_work)) {
        SystemParametersInfoA(SPI_SETWORKAREA, 0, &q95_spi_work, 0);
    }
    if (GetDoubleClickTime() != q95_spi_dblclk) {
        SystemParametersInfoA(SPI_SETDOUBLECLICKTIME, q95_spi_dblclk, NULL, 0);
    }
    speed_back = q95_speed_restore();
    q95_speed_line("post");
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    restored = EqualRect(&work, &q95_spi_work) && GetDoubleClickTime() == q95_spi_dblclk &&
               speed_back;
    probe_start("restore");
    probe_rect("wa", &work);
    probe_u32("dbl", GetDoubleClickTime());
    probe_u32("speed", (DWORD) speed_back);
    probe_u32("restored", (DWORD) restored);
    probe_end();

    if (spawned) {
        HWND kid = FindWindowA(Q95_PEER_CLASS, "Q95 p");

        if (kid != NULL) {
            PostMessageA(kid, WM_CLOSE, 0, 0);
        }
        start = GetTickCount();
        while (WaitForSingleObject(process.hProcess, 20) != WAIT_OBJECT_0 &&
               GetTickCount() - start < 5000) {
            q95_pump_pending();
        }
        if (WaitForSingleObject(process.hProcess, 0) != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 2000);
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("kidend");
    probe_hex("code", code);
    probe_end();
    q95_thread_end(t_thread, q95_spi_t);
    q95_thread_end(b_thread, q95_spi_b);
    DestroyWindow(o);
    DestroyWindow(a);
    DestroyWindow(h);
    DestroyWindow(d);
    DestroyWindow(m);
    DestroyWindow(q95_spi_x);
    DestroyWindow(q95_box);
    q95_pump(100);
    CloseHandle(q95_spi_ready);
}

/* ---- Q95STUP: the StartUp shortcuts ------------------------------------------------------ */

static const Q95Guid q95_clsid_link = {0x00021401UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Q95Guid q95_iid_link = {0x000214EEUL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const Q95Guid q95_iid_file = {0x0000010BUL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

#define Q95_FOLDERS_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Shell Folders"
#define Q95_STUCK_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StuckRects"
#define Q95_RUNMRU_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RunMRU"
#define Q95_PEER_DIR "C:\\W95T\\RESULTS\\STARTUP"
#define Q95_LINK_A "\\Q95 peer A.lnk"
#define Q95_LINK_B "\\Q95 peer B.lnk"

static Q95CoCreate q95_co_create;
static WORD q95_wide[MAX_PATH];
static char q95_folder[MAX_PATH];
static char q95_path[MAX_PATH];

static void q95_widen(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0' && index + 1 < MAX_PATH; index++) {
        q95_wide[index] = (WORD) (BYTE) text[index];
    }
    q95_wide[index] = 0;
}

/* StartUp as Shell Folders names it, else where Windows 95 keeps it. */
static int q95_startup_folder(void)
{
    HKEY key;
    DWORD type = 0;
    DWORD size = sizeof(q95_folder);
    int from_key = 0;

    q95_folder[0] = '\0';
    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q95_FOLDERS_KEY, 0, KEY_READ, &key) == ERROR_SUCCESS) {
        from_key = RegQueryValueExA(key, "Startup", NULL, &type, (BYTE *) q95_folder, &size) ==
                       ERROR_SUCCESS &&
                   type == REG_SZ && q95_folder[0] != '\0';
        RegCloseKey(key);
    }
    if (!from_key) {
        q95_copy(q95_folder, "C:\\WINDOWS\\Start Menu\\Programs\\StartUp", sizeof(q95_folder));
    }
    return from_key;
}

static void q95_link_path(const char *name)
{
    q95_copy(q95_path, q95_folder, sizeof(q95_path) - 24);
    lstrcatA(q95_path, name);
}

/* One shortcut, made as Windows 95 makes them: IShellLinkA, then IPersistFile::Save. */
static LONG q95_link_make(const char *target, const char *arguments, const char *directory,
                          int show)
{
    LPVOID link = NULL;
    LPVOID persist = NULL;
    LONG saved = -1;
    LPVOID *methods;
    LPVOID *file_methods;

    if (q95_co_create == NULL) {
        return -2;
    }
    if (q95_co_create(&q95_clsid_link, NULL, 1, &q95_iid_link, &link) != 0 || link == NULL) {
        return -3;
    }
    methods = *(LPVOID **) link;
    ((Q95MethodText) methods[20])(link, target);
    if (arguments != NULL) {
        ((Q95MethodText) methods[11])(link, arguments);
    }
    if (directory != NULL) {
        ((Q95MethodText) methods[9])(link, directory);
    }
    if (show != 0) {
        ((Q95MethodInt) methods[15])(link, show);
    }
    if (((Q95MethodQuery) methods[0])(link, &q95_iid_file, &persist) == 0 && persist != NULL) {
        file_methods = *(LPVOID **) persist;
        q95_widen(q95_path);
        saved = ((Q95MethodSave) file_methods[6])(persist, q95_wide, TRUE);
        ((Q95MethodRelease) file_methods[2])(persist);
    }
    ((Q95MethodRelease) methods[2])(link);
    return saved;
}

/* A shortcut read back through IShellLinkA: its target, arguments, folder and show command. */
static void q95_link_read(const char *tag)
{
    static char target[MAX_PATH];
    static char arguments[MAX_PATH];
    static char directory[MAX_PATH];
    static WIN32_FIND_DATAA find;
    LPVOID link = NULL;
    LPVOID persist = NULL;
    LONG loaded = -1;
    int show = -1;
    LPVOID *methods;
    LPVOID *file_methods;
    HANDLE file;
    DWORD size = 0xFFFFFFFFUL;

    target[0] = '\0';
    arguments[0] = '\0';
    directory[0] = '\0';
    file = CreateFileA(q95_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        size = GetFileSize(file, NULL);
        CloseHandle(file);
    }
    if (q95_co_create != NULL &&
        q95_co_create(&q95_clsid_link, NULL, 1, &q95_iid_link, &link) == 0 && link != NULL) {
        methods = *(LPVOID **) link;
        if (((Q95MethodQuery) methods[0])(link, &q95_iid_file, &persist) == 0 && persist != NULL) {
            file_methods = *(LPVOID **) persist;
            q95_widen(q95_path);
            loaded = ((Q95MethodLoad) file_methods[5])(persist, q95_wide, 0);
            ((Q95MethodRelease) file_methods[2])(persist);
        }
        if (loaded == 0) {
            ((Q95MethodGetPath) methods[3])(link, target, MAX_PATH, &find, 0);
            ((Q95MethodGetText) methods[10])(link, arguments, MAX_PATH);
            ((Q95MethodGetText) methods[8])(link, directory, MAX_PATH);
            ((Q95MethodGetInt) methods[14])(link, &show);
        }
        ((Q95MethodRelease) methods[2])(link);
    }
    probe_start("lnkr");
    probe_str("f", tag);
    probe_hex("hr", (DWORD) loaded);
    probe_s32("show", (long) show);
    probe_s32("size", (long) size);
    probe_end();
    q95_long_lines("lnkp", "p", target[0] != '\0' ? target : "-");
    q95_long_lines("lnka", "a", arguments[0] != '\0' ? arguments : "-");
    q95_long_lines("lnkd", "d", directory[0] != '\0' ? directory : "-");
}

static void q95_folder_list(void)
{
    static WIN32_FIND_DATAA found;
    HANDLE search;
    DWORD count = 0;

    q95_copy(q95_path, q95_folder, sizeof(q95_path) - 8);
    lstrcatA(q95_path, "\\*.*");
    search = FindFirstFileA(q95_path, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (found.cFileName[0] != '.' && count < 8) {
                probe_start("sfi");
                probe_u32("i", count);
                probe_short_text("n", found.cFileName);
                probe_u32("size", found.nFileSizeLow);
                probe_end();
                count++;
            }
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    probe_start("sfn");
    probe_u32("n", count);
    probe_end();
}

static void q95_startup(void)
{
    HMODULE ole;
    Q95CoInitialize co_initialize;
    Q95CoUninitialize co_uninitialize;
    char target[MAX_PATH];
    int from_key;
    LONG made;

    probe_in_init(q95_id);
    probe_env("start");
    if (!q95_exists(Q95_MARKER)) {
        probe_start("skip");
        probe_str("why", "nocopyb");
        probe_end();
        return;
    }
    from_key = q95_startup_folder();
    probe_start("sf");
    probe_str("src", from_key ? "reg" : "default");
    probe_u32("there", (DWORD) q95_exists(q95_folder));
    probe_end();
    q95_long_lines("sfp", "p", q95_folder);
    if (!q95_exists(q95_folder)) {
        CreateDirectoryA(q95_folder, NULL);
    }
    CreateDirectoryA("C:\\W95T\\RESULTS", NULL);
    CreateDirectoryA(Q95_PEER_DIR, NULL);
    DeleteFileA(Q95_PEER_DIR "\\Q95PEERA.TXT");
    DeleteFileA(Q95_PEER_DIR "\\Q95PEERB.TXT");
    target[0] = '\0';
    GetModuleFileNameA(NULL, target, sizeof(target));
    ole = LoadLibraryA("OLE32.DLL");
    co_initialize = ole != NULL ? (Q95CoInitialize) GetProcAddress(ole, "CoInitialize") : NULL;
    co_uninitialize =
        ole != NULL ? (Q95CoUninitialize) GetProcAddress(ole, "CoUninitialize") : NULL;
    q95_co_create = ole != NULL ? (Q95CoCreate) GetProcAddress(ole, "CoCreateInstance") : NULL;
    probe_start("ole");
    probe_u32("lib", (DWORD) (ole != NULL));
    probe_u32("init", (DWORD) (co_initialize != NULL));
    probe_u32("create", (DWORD) (q95_co_create != NULL));
    probe_end();
    if (co_initialize != NULL) {
        co_initialize(NULL);
    }
    q95_link_path(Q95_LINK_A);
    made = q95_link_make(target, "/peer A one  two", Q95_PEER_DIR, 0);
    probe_start("lnk");
    probe_str("f", "A");
    probe_hex("hr", (DWORD) made);
    probe_end();
    q95_link_read("A");
    q95_link_path(Q95_LINK_B);
    made = q95_link_make(target, "/peer B", NULL, SW_SHOWMINNOACTIVE);
    probe_start("lnk");
    probe_str("f", "B");
    probe_hex("hr", (DWORD) made);
    probe_end();
    q95_link_read("B");
    if (co_uninitialize != NULL) {
        co_uninitialize();
    }
    q95_folder_list();
}

/* ---- the StartUp peers ------------------------------------------------------------------ */

static void q95_stuck_lines(const char *when)
{
    static BYTE data[128];
    HKEY key;
    DWORD size = sizeof(data);
    DWORD type = 0;
    LONG got;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q95_STUCK_KEY, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        probe_start("stuck");
        probe_str("at", when);
        probe_u32("key", 0);
        probe_end();
        return;
    }
    got = RegQueryValueExA(key, "Settings", NULL, &type, data, &size);
    RegCloseKey(key);
    probe_start("stuck");
    probe_str("at", when);
    probe_u32("key", 1);
    probe_s32("got", got);
    probe_u32("t", type);
    probe_u32("n", got == ERROR_SUCCESS ? size : 0);
    probe_end();
    if (got == ERROR_SUCCESS) {
        q95_bytes_lines("stuckx", when, data, size < sizeof(data) ? size : sizeof(data));
    }
}

static void q95_handle_field(const char *key, HANDLE handle)
{
    if (handle == NULL) {
        probe_str(key, "null");
    } else if (handle == INVALID_HANDLE_VALUE) {
        probe_str(key, "inv");
    } else {
        probe_str(key, "set");
    }
}

typedef struct Q95Seen
{
    const char *what;
    DWORD there;
    DWORD shown;
} Q95Seen;

/*
 * A StartUp peer (A or B): it writes into its own file, makes no window,
 * watches the shell come up for 30 s and reads StuckRects at both ends. The
 * peer that ends second (or alone) deletes both shortcuts.
 */
static void q95_peer(void)
{
    static const char *const kinds[] = {"tray", "pm", "tabs"};
    static char path[64];
    static char directory[MAX_PATH];
    static DWORD front_at[Q95_FG_CHANGES];
    static char front_class[Q95_FG_CHANGES][25];
    static char front_whose[Q95_FG_CHANGES];
    Q95Seen seen[3];
    STARTUPINFOA startup;
    const char *rest = q95_after("/peer");
    char which = 'A';
    DWORD started = GetTickCount();
    HANDLE out_before = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE file;
    HANDLE alive;
    HANDLE done_mine;
    HANDLE done_other;
    DWORD front_count = 0;
    long buttons;
    HWND last_front = (HWND) 1;
    DWORD index;
    int last = 0;
    const char *how = "-";

    while (rest != NULL && *rest == ' ') {
        rest++;
    }
    if (rest != NULL && (*rest == 'B' || *rest == 'b')) {
        which = 'B';
    }
    lstrcpyA(path, Q95_PEER_DIR "\\Q95PEERA.TXT");
    path[lstrlenA(path) - 5] = which;
    CreateDirectoryA("C:\\W95T\\RESULTS", NULL);
    CreateDirectoryA(Q95_PEER_DIR, NULL);
    file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        ExitProcess(Q95_CODE | 0xE5);
    }
    /* A StartUp program has no output handle: the file is made the one. */
    SetStdHandle(STD_OUTPUT_HANDLE, file);
    q95_id = which == 'B' ? "Q95PEERB" : "Q95PEERA";
    probe_begin(q95_id);
    probe_start("tick");
    probe_u32("t", started);
    probe_end();
    probe_env("start");
    q95_long_lines("cmd", "c", GetCommandLineA());
    directory[0] = '\0';
    GetCurrentDirectoryA(sizeof(directory), directory);
    q95_long_lines("dir", "d", directory);
    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    GetStartupInfoA(&startup);
    probe_start("si");
    probe_hex("fl", startup.dwFlags);
    probe_u32("sw", startup.wShowWindow);
    probe_point("xy", (long) startup.dwX, (long) startup.dwY);
    probe_point("wh", (long) startup.dwXSize, (long) startup.dwYSize);
    q95_handle_field("in", startup.hStdInput);
    q95_handle_field("out", startup.hStdOutput);
    q95_handle_field("so", out_before);
    probe_end();
    q95_long_lines("sit", "t", startup.lpTitle != NULL ? startup.lpTitle : "(null)");

    alive = CreateEventA(NULL, TRUE, FALSE, which == 'B' ? "Q95PEERLIVEB" : "Q95PEERLIVEA");
    done_mine = CreateEventA(NULL, TRUE, FALSE, which == 'B' ? "Q95PEERDONEB" : "Q95PEERDONEA");
    done_other = CreateEventA(NULL, TRUE, FALSE, which == 'B' ? "Q95PEERDONEA" : "Q95PEERDONEB");
    q95_stuck_lines("start");

    for (index = 0; index < 3; index++) {
        seen[index].what = kinds[index];
        seen[index].there = 0;
        seen[index].shown = 0;
    }
    while (GetTickCount() - started < Q95_PEER_WATCH_MS) {
        HWND tray = FindWindowA(Q95_TRAY_CLASS, NULL);
        HWND manager = FindWindowA("Progman", NULL);
        HWND tabs = q95_kid(tray, "SysTabControl32");
        HWND front = GetForegroundWindow();
        DWORD now = GetTickCount() - started + 1;
        HWND watched[3];

        if (tray != NULL && q95_tray_pid == 0) {
            q95_tray_pid = q95_pid_of(tray);
        }
        watched[0] = tray;
        watched[1] = manager;
        watched[2] = tabs;
        for (index = 0; index < 3; index++) {
            if (watched[index] != NULL && seen[index].there == 0) {
                seen[index].there = now;
            }
            if (watched[index] != NULL && IsWindowVisible(watched[index]) &&
                seen[index].shown == 0) {
                seen[index].shown = now;
            }
        }
        if (front != last_front && front_count < Q95_FG_CHANGES) {
            front_at[front_count] = now;
            q95_who_text(front, front_class[front_count], 25);
            front_whose[front_count] = q95_whose(front);
            front_count++;
            last_front = front;
        }
        Sleep(Q95_PEER_POLL_MS);
    }
    for (index = 0; index < 3; index++) {
        probe_start("seen");
        probe_str("w", seen[index].what);
        probe_s32("there", (long) seen[index].there - 1);
        probe_s32("shown", (long) seen[index].shown - 1);
        probe_end();
    }
    for (index = 0; index < front_count; index++) {
        char whose[2];

        whose[0] = front_whose[index];
        whose[1] = '\0';
        probe_start("fgc");
        probe_u32("i", index);
        probe_u32("t", front_at[index] - 1);
        probe_short_text("fg", front_class[index]);
        probe_str("p", whose);
        probe_end();
    }
    q95_tray_bind();
    buttons = q95_task_count();
    probe_start("tabs");
    probe_s32("n", buttons);
    probe_end();
    q95_tray_lines("late");
    q95_stuck_lines("late");
    probe_env("late");

    /* The second to end, or one alone, deletes the shortcuts. */
    if (done_mine != NULL) {
        SetEvent(done_mine);
    }
    if (done_other != NULL && WaitForSingleObject(done_other, 0) == WAIT_OBJECT_0) {
        last = 1;
        how = "after";
    } else {
        HANDLE other;
        DWORD error;

        SetLastError(0);
        other = CreateEventA(NULL, TRUE, FALSE, which == 'B' ? "Q95PEERLIVEA" : "Q95PEERLIVEB");
        error = GetLastError();
        if (other != NULL) {
            CloseHandle(other);
        }
        if (error != ERROR_ALREADY_EXISTS) {
            last = 1;
            how = "alone";
        }
    }
    probe_start("last");
    probe_u32("r", (DWORD) last);
    probe_str("how", how);
    probe_end();
    if (last) {
        DWORD error;
        BOOL gone;

        q95_startup_folder();
        q95_link_path(Q95_LINK_A);
        SetLastError(0x9595);
        gone = DeleteFileA(q95_path);
        error = GetLastError();
        probe_start("del");
        probe_str("f", "A");
        probe_u32("ok", (DWORD) (gone != 0));
        q95_error("err", gone ? 0x9595UL : error);
        probe_end();
        q95_link_path(Q95_LINK_B);
        SetLastError(0x9595);
        gone = DeleteFileA(q95_path);
        error = GetLastError();
        probe_start("del");
        probe_str("f", "B");
        probe_u32("ok", (DWORD) (gone != 0));
        q95_error("err", gone ? 0x9595UL : error);
        probe_end();
    }
    if (alive != NULL) {
        CloseHandle(alive);
    }
    probe_finish();
}

/* ---- what the shell may have left: menus, its boxes, Notepad ---------------------------- */

static BOOL CALLBACK q95_shell_box_one(HWND window, LPARAM parameter)
{
    DWORD *count = (DWORD *) parameter;

    if (IsWindowVisible(window) && q95_is_class(window, Q95_DIALOG_CLASS) &&
        q95_whose(window) == 'e') {
        PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
        (*count)++;
    }
    return TRUE;
}

static void q95_shell_tidy(const char *tag)
{
    DWORD menus = q95_menus_open();
    DWORD boxes = 0;

    if (menus != 0) {
        q95_menus_close();
    }
    EnumWindows((WNDENUMPROC) q95_shell_box_one, (LPARAM) &boxes);
    if (boxes != 0) {
        q95_pump(300);
    }
    probe_start("tidy");
    probe_str("c", tag);
    probe_u32("mn", menus);
    probe_u32("box", boxes);
    probe_end();
}

/* Notepad gone: closed if it is still there, ended if it will not close. */
static void q95_notepad_gone(const char *tag)
{
    HWND notepad = FindWindowA("Notepad", NULL);
    DWORD start = GetTickCount();
    DWORD closed = 0;
    DWORD killed = 0;

    if (notepad != NULL) {
        PostMessageA(notepad, WM_CLOSE, 0, 0);
        closed = 1;
    }
    while (FindWindowA("Notepad", NULL) != NULL && GetTickCount() - start < 3000) {
        q95_pump(50);
    }
    notepad = FindWindowA("Notepad", NULL);
    if (notepad != NULL) {
        HANDLE process = OpenProcess(PROCESS_TERMINATE, FALSE, q95_pid_of(notepad));

        if (process != NULL) {
            TerminateProcess(process, 0x95);
            CloseHandle(process);
            killed = 1;
        }
    }
    probe_start("np");
    probe_str("c", tag);
    probe_u32("closed", closed);
    probe_u32("killed", killed);
    probe_end();
}

/* ---- Q95LNCH: launched from the shell, then Alt+F4 ---------------------------------------- */

static HWND q95_a;
static HWND q95_b;

/* Notepad up, then closed by Alt+F4, the foreground read three times after. */
static const Q95Step q95_steps_close[] = {
    {Q95_OP_FG, 0, 0, 8000, "Notepad"},
    {Q95_OP_WAIT, 0, 0, 700, NULL},
    {Q95_OP_OBS, 0, 0, 0, "up"},
    {Q95_OP_CHORD, VK_F4, VK_MENU, 0, "Notepad"},
    {Q95_OP_WAIT, 0, 0, 150, NULL},
    {Q95_OP_OBS, 0, 0, 0, "a150"},
    {Q95_OP_WAIT, 0, 0, 450, NULL},
    {Q95_OP_OBS, 0, 0, 0, "a600"},
    {Q95_OP_WAIT, 0, 0, 900, NULL},
    {Q95_OP_OBS, 0, 0, 0, "a1500"},
    {Q95_OP_END, 0, 0, 0, NULL},
};

/* Start, Programs, Accessories, Notepad by their letters, as boot 2's cursor burst does. */
static const Q95Step q95_steps_start[] = {
    {Q95_OP_CHORD, VK_ESCAPE, VK_CONTROL, 0, NULL},
    {Q95_OP_MENUS, 1, 0, 2500, NULL},
    {Q95_OP_WAIT, 0, 0, 300, NULL},
    {Q95_OP_OBS, 0, 0, 0, "menu"},
    {Q95_OP_TAP, 'P', 0, 0, NULL},
    {Q95_OP_MENUS, 2, 0, 2500, NULL},
    {Q95_OP_WAIT, 0, 0, 300, NULL},
    {Q95_OP_TAP, 'A', 0, 0, NULL},
    {Q95_OP_MENUS, 3, 0, 2500, NULL},
    {Q95_OP_WAIT, 0, 0, 300, NULL},
    {Q95_OP_OBS, 0, 0, 0, "acc"},
    {Q95_OP_TAP, 'N', 0, 0, NULL},
    {Q95_OP_FG, 0, 0, 8000, "Notepad"},
    {Q95_OP_WAIT, 0, 0, 700, NULL},
    {Q95_OP_OBS, 0, 0, 0, "up"},
    {Q95_OP_CHORD, VK_F4, VK_MENU, 0, "Notepad"},
    {Q95_OP_WAIT, 0, 0, 150, NULL},
    {Q95_OP_OBS, 0, 0, 0, "a150"},
    {Q95_OP_WAIT, 0, 0, 450, NULL},
    {Q95_OP_OBS, 0, 0, 0, "a600"},
    {Q95_OP_WAIT, 0, 0, 900, NULL},
    {Q95_OP_OBS, 0, 0, 0, "a1500"},
    {Q95_OP_END, 0, 0, 0, NULL},
};

/* Start, Run..., "notepad", Enter. */
static const Q95Step q95_steps_runbox[] = {
    {Q95_OP_CHORD, VK_ESCAPE, VK_CONTROL, 0, NULL},
    {Q95_OP_MENUS, 1, 0, 2500, NULL},
    {Q95_OP_WAIT, 0, 0, 300, NULL},
    {Q95_OP_TAP, 'R', 0, 0, NULL},
    {Q95_OP_FG, 0, 0, 4000, Q95_DIALOG_CLASS},
    {Q95_OP_WAIT, 0, 0, 500, NULL},
    {Q95_OP_OBS, 0, 0, 0, "box"},
    {Q95_OP_TYPE, 0, 0, 0, "notepad"},
    {Q95_OP_WAIT, 0, 0, 300, NULL},
    {Q95_OP_TAP, VK_RETURN, 0, 0, Q95_DIALOG_CLASS},
    {Q95_OP_FG, 0, 0, 8000, "Notepad"},
    {Q95_OP_WAIT, 0, 0, 700, NULL},
    {Q95_OP_OBS, 0, 0, 0, "up"},
    {Q95_OP_CHORD, VK_F4, VK_MENU, 0, "Notepad"},
    {Q95_OP_WAIT, 0, 0, 150, NULL},
    {Q95_OP_OBS, 0, 0, 0, "a150"},
    {Q95_OP_WAIT, 0, 0, 450, NULL},
    {Q95_OP_OBS, 0, 0, 0, "a600"},
    {Q95_OP_WAIT, 0, 0, 900, NULL},
    {Q95_OP_OBS, 0, 0, 0, "a1500"},
    {Q95_OP_END, 0, 0, 0, NULL},
};

#define Q95_LAUNCH_KEYS 0
#define Q95_LAUNCH_EXEC 1
#define Q95_LAUNCH_TRAY 2

/*
 * One launch: a active, then Notepad started by the keys alone, by WinExec
 * from here, or by WinExec once the band's menu made the tray active; then
 * Alt+F4 to Notepad, and who is active after (window.c:484-530).
 */
static void q95_launch_case(const char *tag, const Q95Step *steps, int how)
{
    UINT exec = 0;

    q95_case(tag);
    SetForegroundWindow(q95_a);
    q95_pump(400);
    q95_state_line(tag, "pre");
    if (how == Q95_LAUNCH_TRAY) {
        if (q95_band_menu(tag)) {
            q95_menus_close();
            q95_pump(300);
        }
        q95_state_line(tag, "tray");
    }
    probe_phase(tag);
    q95_tracing = 1;
    if (how != Q95_LAUNCH_KEYS) {
        exec = WinExec("NOTEPAD.EXE", SW_SHOWNORMAL);
    }
    q95_drive_run(tag, steps, Q95_DRIVE_CAP_MS);
    q95_pump(100);
    q95_tracing = 0;
    probe_phase("idle");
    if (how != Q95_LAUNCH_KEYS) {
        probe_start("exec");
        probe_str("c", tag);
        probe_u32("ok", (DWORD) (exec > 31));
        probe_end();
    }
    q95_drive_print(tag);
    q95_state_line(tag, "post");
    q95_task_lines(tag);
    q95_notepad_gone(tag);
    q95_shell_tidy(tag);
}

static void q95_launch(void)
{
    int saved = 0;

    if (!q95_explorer_begin(1)) {
        return;
    }
    q95_register(Q95_CLASS, q95_proc);
    q95_a = q95_window(Q95_CLASS, "Q95 launch a", 0, WS_OVERLAPPEDWINDOW, 120, 60, 260, 160, NULL);
    q95_name(q95_a, "a");
    ShowWindow(q95_a, SW_SHOWNORMAL);
    SetForegroundWindow(q95_a);
    q95_pump(Q95_SETTLE_MS);
    q95_task_lines("setup");
    if (!q95_late("own")) {
        q95_launch_case("own", q95_steps_close, Q95_LAUNCH_EXEC);
    }
    if (!q95_late("start")) {
        q95_launch_case("start", q95_steps_start, Q95_LAUNCH_KEYS);
    }
    if (!q95_late("run")) {
        q95_key_save(Q95_RUNMRU_KEY);
        saved = 1;
        q95_launch_case("run", q95_steps_runbox, Q95_LAUNCH_KEYS);
    }
    if (!q95_late("tray")) {
        q95_launch_case("tray", q95_steps_close, Q95_LAUNCH_TRAY);
    }
    if (saved) {
        q95_key_restore();
    }
    DestroyWindow(q95_a);
    q95_pump(100);
}

/* ---- Q95PRES: a task button pressed, held and let go -------------------------------------- */

/* The foreground sampled into the timeline while this thread pumps. */
static void q95_press_sample(DWORD ms, HWND *last)
{
    DWORD start = q95_now();

    while (q95_now() - start < ms) {
        HWND front;

        q95_pump_pending();
        front = GetForegroundWindow();
        if (front != *last) {
            *last = front;
            q95_event(q95_token_of(front), Q95_EV_FG, 0);
        }
        Sleep(5);
    }
}

/*
 * The button of @p target pressed for 0.3 s (after minimizing it first when
 * asked): a's and b's messages traced, and a timeline of their activation
 * messages, the foreground and the band's pressed button around the press
 * (tray.c:542-550, :607-625, :729-733; Explorer answers MA_NOACTIVATE in the
 * band, so the tray should never be in front).
 */
static void q95_press_case(const char *tag, HWND target, int minimize_first)
{
    long index;
    RECT rect;
    long x;
    long y;
    long before;
    long held;
    long after;
    HWND last = (HWND) 1;

    q95_case(tag);
    if (minimize_first) {
        ShowWindow(target, SW_MINIMIZE);
        q95_pump(700);
    }
    index = q95_task_of(target);
    if (index < 0 || !probe_task_rect((DWORD) index, &rect)) {
        probe_start("pressmiss");
        probe_str("c", tag);
        probe_s32("i", index);
        probe_end();
        return;
    }
    x = (rect.left + rect.right) / 2;
    y = (rect.top + rect.bottom) / 2;
    q95_state_line(tag, "pre");
    q95_move(x, y);
    q95_pump(80);
    q95_point_line(tag, x, y);
    before = q95_task_current();
    probe_phase(tag);
    q95_events_start();
    q95_noting = 1;
    q95_tracing = 1;
    q95_event("down", Q95_EV_MARK, 0);
    q95_left(0);
    q95_press_sample(Q95_PRESS_HOLD_MS / 2, &last);
    held = q95_task_current();
    q95_event("held", Q95_EV_CUR, (DWORD) held);
    q95_press_sample(Q95_PRESS_HOLD_MS / 2, &last);
    q95_event("up", Q95_EV_MARK, 0);
    q95_left(1);
    q95_press_sample(Q95_PRESS_AFTER_MS, &last);
    q95_tracing = 0;
    q95_noting = 0;
    probe_phase("idle");
    after = q95_task_current();
    q95_events_print(tag);
    probe_start("cur");
    probe_str("c", tag);
    probe_s32("i", index);
    probe_s32("b", before);
    probe_s32("h", held);
    probe_s32("a", after);
    probe_end();
    q95_state_line(tag, "post");
    q95_window_line(tag, "post", q95_name_of(target), target);
}

static void q95_press(void)
{
    static const char *const tags[2][3] = {{"pa1", "pc1", "pm1"}, {"pa2", "pc2", "pm2"}};
    DWORD round;

    if (!q95_explorer_begin(0)) {
        return;
    }
    q95_register(Q95_CLASS, q95_proc);
    q95_a = q95_window(Q95_CLASS, "Q95 press a", 0, WS_OVERLAPPEDWINDOW, 40, 40, 220, 140, NULL);
    q95_b = q95_window(Q95_CLASS, "Q95 press b", 0, WS_OVERLAPPEDWINDOW, 300, 40, 220, 140, NULL);
    q95_name(q95_a, "a");
    q95_name(q95_b, "b");
    ShowWindow(q95_a, SW_SHOWNORMAL);
    ShowWindow(q95_b, SW_SHOWNORMAL);
    SetForegroundWindow(q95_b);
    q95_pump(Q95_SETTLE_MS * 2);
    q95_task_lines("setup");
    for (round = 0; round < 2; round++) {
        if (q95_late(tags[round][0])) {
            break;
        }
        if (IsIconic(q95_a)) {
            ShowWindow(q95_a, SW_RESTORE);
        }
        SetForegroundWindow(q95_b);
        q95_pump(400);
        /* b active: a's button (A03); then a's own, a active (A04); then a minimized (A07). */
        q95_press_case(tags[round][0], q95_a, 0);
        q95_press_case(tags[round][1], q95_a, 0);
        q95_press_case(tags[round][2], q95_a, 1);
    }
    if (IsIconic(q95_a)) {
        ShowWindow(q95_a, SW_RESTORE);
    }
    q95_shell_tidy("end");
    DestroyWindow(q95_b);
    DestroyWindow(q95_a);
    q95_pump(100);
}

/* ---- Q95MALL and Q95UNDO: Minimize All and its undoing ------------------------------------ */

#define Q95_MALL 8

static HWND q95_m[Q95_MALL];
static const char *const q95_mall_names[Q95_MALL] = {"n1", "n2", "nx", "nd",
                                                      "ni", "no", "nt", "nm"};
static const char *const q95_undo_names[Q95_MALL] = {"u1", "u2", "u3", "u4",
                                                      "u5", "u6", "u7", "u8"};
static const char *const *q95_m_names = q95_mall_names;

static void q95_minall_lines(const char *tag, const char *when, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        q95_window_line(tag, when, q95_m_names[index], q95_m[index]);
    }
}

/* Back as made: n1-nt shown and normal, ni minimized, nm maximized, n1 active. */
static void q95_minall_reset(DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        HWND window = q95_m[index];

        if (window == NULL) {
            continue;
        }
        if (index == 4) {
            if (!IsIconic(window)) {
                ShowWindow(window, SW_SHOWMINNOACTIVE);
            }
        } else if (index == 7) {
            if (!IsZoomed(window)) {
                ShowWindow(window, IsIconic(window) ? SW_RESTORE : SW_SHOWMAXIMIZED);
            }
            if (!IsZoomed(window)) {
                ShowWindow(window, SW_SHOWMAXIMIZED);
            }
        } else if (IsIconic(window) || !IsWindowVisible(window)) {
            ShowWindow(window, IsIconic(window) ? SW_RESTORE : SW_SHOWNA);
        }
    }
    if (q95_m[0] != NULL) {
        SetForegroundWindow(q95_m[0]);
    }
    q95_pump(400);
}

/* Q95MALL's eight kinds, or (plain) Q95UNDO's ordinary windows. */
static void q95_minall_make(DWORD count, int plain)
{
    static const long places[Q95_MALL][2] = {{20, 20},  {220, 20},  {420, 20},  {20, 140},
                                             {220, 140}, {420, 140}, {20, 260}, {220, 260}};
    static const char *const titles[Q95_MALL] = {"Q95 n1", "Q95 n2", "Q95 nx", "Q95 nd",
                                                  "Q95 ni", "Q95 no", "Q95 nt", "Q95 nm"};
    static const char *const plain_titles[3] = {"Q95 u1", "Q95 u2", "Q95 u3"};
    DWORD index;

    q95_m_names = plain ? q95_undo_names : q95_mall_names;
    for (index = 0; index < count; index++) {
        DWORD style = WS_OVERLAPPEDWINDOW;
        DWORD ex = 0;
        HWND owner = NULL;
        const char *title = plain && index < 3 ? plain_titles[index] : titles[index];

        if (!plain && index == 2) {
            style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME;
        } else if (!plain && index == 3) {
            style |= WS_DISABLED;
        } else if (!plain && index == 5) {
            style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
            owner = q95_m[0];
        } else if (!plain && index == 6) {
            ex = WS_EX_TOOLWINDOW;
        }
        q95_m[index] = q95_window(Q95_CLASS, title, ex, style, places[index][0],
                                  places[index][1], 180, 100, owner);
        q95_name(q95_m[index], q95_m_names[index]);
        ShowWindow(q95_m[index], SW_SHOWNOACTIVATE);
    }
    if (count > 4) {
        ShowWindow(q95_m[4], SW_SHOWMINNOACTIVE);
    }
    if (count > 7) {
        ShowWindow(q95_m[7], SW_SHOWMAXIMIZED);
    }
    SetForegroundWindow(q95_m[0]);
    q95_pump(Q95_SETTLE_MS * 2);
}

static void q95_minall_destroy(DWORD count)
{
    DWORD index;

    for (index = count; index > 0; index--) {
        if (q95_m[index - 1] != NULL) {
            DestroyWindow(q95_m[index - 1]);
            q95_m[index - 1] = NULL;
        }
    }
    q95_pump(100);
}

/* The band's menu opened and one of its items chosen; the messages after kept on a timeline. */
static int q95_band_choose(const char *tag, const char *item, DWORD after_ms)
{
    int chosen;

    if (!q95_band_menu(tag)) {
        probe_start("nomenu");
        probe_str("c", tag);
        probe_end();
        q95_shell_tidy(tag);
        return 0;
    }
    q95_menu_lines(tag);
    q95_noting = 1;
    chosen = q95_menu_pick(tag, item);
    if (!chosen) {
        q95_menus_close();
    }
    q95_pump(after_ms);
    q95_noting = 0;
    return chosen;
}

/*
 * Minimize All Windows from the band's menu, then its Undo, with windows of
 * every kind (tray.c:339): the messages' order on a timeline, how each
 * window is left, and the menu with Undo in it.
 */
static void q95_minall(void)
{
    static const char *const tags[2][2] = {{"min1", "undo1"}, {"min2", "undo2"}};
    DWORD round;

    if (!q95_explorer_begin(1)) {
        return;
    }
    q95_register(Q95_CLASS, q95_proc);
    q95_minall_make(Q95_MALL, 0);
    q95_task_lines("setup");
    q95_minall_lines("setup", "pre", Q95_MALL);
    for (round = 0; round < 2; round++) {
        if (q95_late(tags[round][0])) {
            break;
        }
        q95_case(tags[round][0]);
        q95_events_start();
        q95_band_choose(tags[round][0], "Minimize All Windows", 2500);
        q95_events_print(tags[round][0]);
        q95_minall_lines(tags[round][0], "post", Q95_MALL);
        q95_state_line(tags[round][0], "post");
        q95_task_lines(tags[round][0]);
        q95_case(tags[round][1]);
        q95_events_start();
        q95_band_choose(tags[round][1], "Undo", 2500);
        q95_events_print(tags[round][1]);
        q95_minall_lines(tags[round][1], "post", Q95_MALL);
        q95_state_line(tags[round][1], "post");
        q95_shell_tidy(tags[round][1]);
        q95_minall_reset(Q95_MALL);
    }
    q95_minall_reset(Q95_MALL);
    q95_minall_lines("end", "pre", Q95_MALL);
    q95_minall_destroy(Q95_MALL);
}

static const Q95Step q95_steps_alttab[] = {
    {Q95_OP_DOWN, VK_MENU, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 150, NULL},
    {Q95_OP_TAP, VK_TAB, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 600, NULL},
    {Q95_OP_OBS, 0, 0, 0, "tab"},
    {Q95_OP_UP, VK_MENU, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 700, NULL},
    {Q95_OP_OBS, 0, 0, 0, "up"},
    {Q95_OP_END, 0, 0, 0, NULL},
};

#define Q95_WAY_BUTTON 0
#define Q95_WAY_RESTORE 1
#define Q95_WAY_NOACTIVATE 2
#define Q95_WAY_ALTTAB 3

/*
 * Minimize All, then n2 back one way, then the band's menu: whether it still
 * offers Undo, and what Undo brings back after a window came back by itself
 * (tray.c:259).
 */
static void q95_undo_way(const char *tag, int way)
{
    long index;
    RECT rect;

    q95_case(tag);
    q95_minall_reset(3);
    q95_events_start();
    if (!q95_band_choose(tag, "Minimize All Windows", 1200)) {
        q95_events_print(tag);
        return;
    }
    q95_minall_lines(tag, "min", 3);
    q95_event("way", Q95_EV_MARK, (DWORD) way);
    q95_noting = 1;
    switch (way) {
        case Q95_WAY_BUTTON:
            index = q95_task_of(q95_m[1]);
            if (index >= 0 && probe_task_rect((DWORD) index, &rect)) {
                q95_click_at((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
            }
            break;
        case Q95_WAY_RESTORE:
            ShowWindow(q95_m[1], SW_RESTORE);
            break;
        case Q95_WAY_NOACTIVATE:
            ShowWindow(q95_m[1], SW_SHOWNOACTIVATE);
            break;
        default:
            q95_drive_run(tag, q95_steps_alttab, 6000);
            break;
    }
    q95_pump(700);
    q95_noting = 0;
    if (way == Q95_WAY_ALTTAB) {
        q95_drive_print(tag);
    }
    q95_minall_lines(tag, "way", 3);
    q95_state_line(tag, "way");
    q95_event("menu", Q95_EV_MARK, 0);
    q95_band_choose(tag, "Undo", 1200);
    q95_events_print(tag);
    q95_minall_lines(tag, "undo", 3);
    q95_state_line(tag, "undo");
    q95_shell_tidy(tag);
}

static void q95_undo(void)
{
    static const char *const tags[4] = {"button", "restore", "noact", "alttab"};
    DWORD way;

    if (!q95_explorer_begin(1)) {
        return;
    }
    q95_register(Q95_CLASS, q95_proc);
    q95_minall_make(3, 1);
    q95_task_lines("setup");
    for (way = 0; way < 4; way++) {
        if (q95_late(tags[way])) {
            break;
        }
        q95_undo_way(tags[way], (int) way);
    }
    q95_minall_reset(3);
    q95_minall_lines("end", "pre", 3);
    q95_minall_destroy(3);
}

/* ---- Q95BTNS: which windows get a button ------------------------------------------------- */

#define Q95_BTNS 10

static HWND q95_bt[Q95_BTNS];
static const char *const q95_bt_names[Q95_BTNS] = {"b1", "b2", "b3", "b4", "b5",
                                                    "b6", "b7", "b8", "b9", "b10"};

/* The band after a change: how many buttons, and which is the window's, by its data or title. */
static void q95_button_readout(const char *tag, HWND window)
{
    char text[Q95_TEXT];
    DWORD param = 0;
    long count;
    long index;

    q95_pump(500);
    count = q95_task_count();
    index = window != NULL ? q95_task_of(window) : -1;
    text[0] = '\0';
    if (index >= 0) {
        q95_task_item(index, text, sizeof(text), &param);
    }
    probe_start("btn");
    probe_str("c", tag);
    probe_s32("n", count);
    probe_s32("i", index);
    q95_param_field("w", param);
    probe_short_text("tx", text);
    probe_end();
}

static HWND q95_button_window(DWORD slot, const char *title, DWORD ex, DWORD style, HWND owner)
{
    long x = 20 + (long) (slot % 4) * 155;
    long y = 20 + (long) (slot / 4) * 95;
    HWND window = q95_window(Q95_CLASS, title, ex, style, x, y, 150, 70, owner);

    q95_bt[slot] = window;
    q95_name(window, q95_bt_names[slot]);
    return window;
}

/*
 * A window gets a button when shown, unowned and no tool window, and (our
 * rule) titled (tray.c:187): each kind made and shown, and what the band
 * then holds.
 */
static void q95_buttons(void)
{
    DWORD index;

    if (!q95_explorer_begin(0)) {
        return;
    }
    q95_register(Q95_CLASS, q95_proc);
    q95_task_lines("pre");
    q95_case("kinds");
    ShowWindow(q95_button_window(0, "Q95 plain", 0, WS_OVERLAPPEDWINDOW, NULL), SW_SHOWNOACTIVATE);
    q95_button_readout("plain", q95_bt[0]);
    ShowWindow(q95_button_window(1, "", 0, WS_OVERLAPPEDWINDOW, NULL), SW_SHOWNOACTIVATE);
    q95_button_readout("empty", q95_bt[1]);
    ShowWindow(q95_button_window(2, "", 0, WS_OVERLAPPEDWINDOW, NULL), SW_SHOWNOACTIVATE);
    q95_button_readout("later0", q95_bt[2]);
    SetWindowTextA(q95_bt[2], "Q95 later");
    q95_button_readout("later1", q95_bt[2]);
    ShowWindow(q95_button_window(3, "Q95 appwin", WS_EX_APPWINDOW, WS_OVERLAPPEDWINDOW, q95_bt[0]),
               SW_SHOWNOACTIVATE);
    q95_button_readout("appw", q95_bt[3]);
    ShowWindow(q95_button_window(4, "Q95 owned", 0, WS_OVERLAPPEDWINDOW, q95_bt[0]),
               SW_SHOWNOACTIVATE);
    q95_button_readout("owned", q95_bt[4]);
    ShowWindow(q95_button_window(5, "Q95 popup", 0, WS_POPUP | WS_BORDER, NULL), SW_SHOWNOACTIVATE);
    q95_button_readout("popup", q95_bt[5]);
    ShowWindow(q95_button_window(6, "", 0, WS_POPUP | WS_BORDER, NULL), SW_SHOWNOACTIVATE);
    q95_button_readout("popupn", q95_bt[6]);
    ShowWindow(q95_button_window(7, "Q95 tool", WS_EX_TOOLWINDOW, WS_OVERLAPPEDWINDOW, NULL),
               SW_SHOWNOACTIVATE);
    q95_button_readout("tool", q95_bt[7]);
    ShowWindow(q95_button_window(8, "Q95 toolapp", WS_EX_TOOLWINDOW | WS_EX_APPWINDOW,
                                 WS_OVERLAPPEDWINDOW, NULL),
               SW_SHOWNOACTIVATE);
    q95_button_readout("toolapp", q95_bt[8]);
    q95_button_window(9, "Q95 shown late", 0, WS_OVERLAPPEDWINDOW, NULL);
    q95_button_readout("hidden", q95_bt[9]);
    ShowWindow(q95_bt[9], SW_SHOWNOACTIVATE);
    q95_button_readout("shown", q95_bt[9]);
    q95_case("changes");
    SetWindowTextA(q95_bt[0], "");
    q95_button_readout("retitle0", q95_bt[0]);
    SetWindowTextA(q95_bt[0], "Q95 plain");
    q95_button_readout("retitle1", q95_bt[0]);
    ShowWindow(q95_bt[0], SW_HIDE);
    q95_button_readout("hide", q95_bt[0]);
    ShowWindow(q95_bt[0], SW_SHOWNOACTIVATE);
    q95_button_readout("reshow", q95_bt[0]);
    q95_task_lines("all");
    probe_shot("Q95BT1", q95_tray_pid);
    q95_case("gone");
    for (index = Q95_BTNS; index > 0; index--) {
        if (q95_bt[index - 1] != NULL) {
            DestroyWindow(q95_bt[index - 1]);
            q95_bt[index - 1] = NULL;
            q95_button_readout(q95_bt_names[index - 1], NULL);
        }
    }
}

/* ---- Q95TIPS, Q95TIP25, Q95TIP90: the tooltips' delays ---------------------------------- */

#define Q95_TIP_POP 1
#define Q95_TIP_PRESS 2
#define Q95_TIP_STAY 4

static POINT q95_tip_home;
static DWORD q95_tip_slowest;
static HWND q95_tool1;
static HWND q95_tool2;
static HWND q95_own1;
static HWND q95_own2;

static BOOL CALLBACK q95_tip_one(HWND window, LPARAM parameter)
{
    char whose;

    (void) parameter;
    if (q95_tip_count >= Q95_TIPS || !q95_is_class(window, Q95_TIP_CLASS)) {
        return TRUE;
    }
    whose = q95_whose(window);
    if (whose == 'e' || whose == 's') {
        q95_tips[q95_tip_count].window = window;
        q95_tips[q95_tip_count].ours = whose == 's';
        q95_tip_count++;
    }
    return TRUE;
}

/* The shell's tooltips and this program's, in the order EnumWindows gives them. */
static void q95_tips_find(void)
{
    q95_tip_count = 0;
    EnumWindows((WNDENUMPROC) q95_tip_one, 0);
}

static void q95_tips_snap(void)
{
    DWORD index;

    for (index = 0; index < q95_tip_count; index++) {
        q95_tips[index].visible = IsWindowVisible(q95_tips[index].window) != 0;
        GetWindowRect(q95_tips[index].window, &q95_tips[index].rect);
    }
}

/* A tooltip shown since the snapshot, or moved while shown: its index, else -1. */
static long q95_tip_changed(void)
{
    DWORD index;
    RECT rect;

    for (index = 0; index < q95_tip_count; index++) {
        if (IsWindowVisible(q95_tips[index].window)) {
            GetWindowRect(q95_tips[index].window, &rect);
            if (!q95_tips[index].visible || !EqualRect(&rect, &q95_tips[index].rect)) {
                return (long) index;
            }
        }
    }
    return -1;
}

/* Milliseconds from t0 until a tooltip shows (pumping), or -1 by the cap. */
static long q95_tip_wait_show(DWORD t0, DWORD cap, long *which)
{
    for (;;) {
        long found;

        q95_pump_pending();
        found = q95_tip_changed();
        if (found >= 0) {
            *which = found;
            return (long) (q95_now() - t0);
        }
        if (q95_now() - t0 >= cap) {
            *which = -1;
            return -1;
        }
        Sleep(5);
    }
}

/* Milliseconds from t0 until the tooltip hides (pumping), or -1 by the cap. */
static long q95_tip_wait_hide(long which, DWORD t0, DWORD cap)
{
    if (which < 0) {
        return -1;
    }
    for (;;) {
        q95_pump_pending();
        if (!IsWindowVisible(q95_tips[which].window)) {
            return (long) (q95_now() - t0);
        }
        if (q95_now() - t0 >= cap) {
            return -1;
        }
        Sleep(5);
    }
}

/* The pointer home, no tooltip up, and long enough after for a fresh initial delay. */
static void q95_tips_settle(void)
{
    DWORD start = GetTickCount();
    DWORD index;
    int any = 1;

    q95_move(q95_tip_home.x, q95_tip_home.y);
    while (any && GetTickCount() - start < 12 * q95_tip_slowest + 2000) {
        any = 0;
        q95_pump_pending();
        for (index = 0; index < q95_tip_count; index++) {
            if (IsWindowVisible(q95_tips[index].window)) {
                any = 1;
            }
        }
        if (any) {
            Sleep(20);
        }
    }
    q95_pump(GetDoubleClickTime() + 300);
}

static void q95_tip_text(const char *tag, long which)
{
    char text[64];
    DWORD length = 0;

    text[0] = '\0';
    if (which >= 0) {
        SendMessageTimeoutA(q95_tips[which].window, WM_GETTEXT, sizeof(text), (LPARAM) text,
                            SMTO_ABORTIFHUNG, 500, &length);
    }
    text[sizeof(text) - 1] = '\0';
    probe_start("tipt");
    probe_str("c", tag);
    probe_s32("w", which);
    probe_u32("len", length);
    probe_short_text("tx", text);
    probe_end();
}

/*
 * The pointer from home (or, with STAY, from the tool it is on) to a tool:
 * when a tooltip shows; with POP when it goes by itself; with PRESS a press
 * there, when it goes, and whether it comes back (tray.c:96: shown after the
 * double-click time, gone ten times that later, PROVISIONAL).
 */
static long q95_tip_measure(const char *tag, long x, long y, DWORD how)
{
    DWORD dbl = GetDoubleClickTime();
    DWORD slow = dbl > q95_tip_slowest ? dbl : q95_tip_slowest;
    DWORD t0;
    DWORD t1;
    long which = -1;
    long again_which = -1;
    long show;
    long gone = -2;
    long hide = -2;
    long again = -2;
    RECT rect;

    q95_case(tag);
    if ((how & Q95_TIP_STAY) == 0) {
        q95_tips_settle();
    }
    q95_tips_snap();
    t0 = q95_now();
    q95_move(x, y);
    show = q95_tip_wait_show(t0, 3 * slow + 1500, &which);
    SetRect(&rect, 0, 0, 0, 0);
    if (which >= 0) {
        GetWindowRect(q95_tips[which].window, &rect);
    }
    if (which >= 0 && (how & Q95_TIP_POP) != 0) {
        gone = q95_tip_wait_hide(which, t0, (DWORD) show + 12 * slow + 2500);
        if (gone >= 0) {
            gone -= show;
        }
    }
    if (which >= 0 && (how & Q95_TIP_PRESS) != 0) {
        t1 = q95_now();
        q95_left(0);
        hide = q95_tip_wait_hide(which, t1, 1500);
        q95_pump(200);
        q95_left(1);
        q95_tips_snap();
        t1 = q95_now();
        again = q95_tip_wait_show(t1, 2 * slow + 800, &again_which);
    }
    probe_start("tip");
    probe_str("c", tag);
    probe_u32("d", dbl);
    probe_s32("sh", show);
    probe_s32("w", which);
    probe_s32("pop", gone);
    probe_s32("hd", hide);
    probe_s32("ag", again);
    probe_end();
    probe_start("tipr");
    probe_str("c", tag);
    probe_rect("rc", &rect);
    probe_end();
    q95_point_line(tag, x, y);
    if (which >= 0 && (how & (Q95_TIP_POP | Q95_TIP_PRESS)) == 0) {
        q95_tip_text(tag, which);
    }
    return which;
}

/* From a tool whose tip is up back home: when the tip goes. */
static void q95_tip_leave(const char *tag, long which)
{
    DWORD t0;
    long hide;

    q95_case(tag);
    t0 = q95_now();
    q95_move(q95_tip_home.x, q95_tip_home.y);
    hide = q95_tip_wait_hide(which, t0, 2000);
    probe_start("tipl");
    probe_str("c", tag);
    probe_s32("w", which);
    probe_s32("hd", hide);
    probe_end();
}

/* Every tooltip found: whose, its owner, and TTM_GETDELAYTIME's three answers. */
static void q95_tips_lines(const char *tag)
{
    DWORD index;

    for (index = 0; index < q95_tip_count; index++) {
        HWND window = q95_tips[index].window;
        HWND owner = GetWindow(window, GW_OWNER);
        int answered;
        DWORD initial = q95_send(window, Q95_TTM_GETDELAYTIME, Q95_TTDT_INITIAL, 0, &answered);
        DWORD autopop = q95_send(window, Q95_TTM_GETDELAYTIME, Q95_TTDT_AUTOPOP, 0, NULL);
        DWORD reshow = q95_send(window, Q95_TTM_GETDELAYTIME, Q95_TTDT_RESHOW, 0, NULL);

        probe_start("tw");
        probe_str("c", tag);
        probe_u32("i", index);
        probe_str("p", q95_tips[index].ours ? "s" : "e");
        q95_who("own", owner);
        probe_u32("v", (DWORD) (IsWindowVisible(window) != 0));
        probe_hex("st", (DWORD) GetWindowLongA(window, GWL_STYLE));
        probe_end();
        probe_start("dly");
        probe_str("c", tag);
        probe_u32("i", index);
        probe_u32("ok", (DWORD) answered);
        probe_u32("in", initial);
        probe_u32("ap", autopop);
        probe_u32("rs", reshow);
        probe_end();
    }
}

/* A tooltip of this program's own, its one tool a child window of the base (TTF_SUBCLASS). */
static HWND q95_own_tip(HWND tool, const char *text, const char *tag)
{
    Q95ToolInfo info;
    HWND tip = CreateWindowExA(WS_EX_TOPMOST, Q95_TIP_CLASS, NULL, WS_POPUP | Q95_TTS_ALWAYSTIP,
                               CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                               q95_tip_base, NULL, q95_instance, NULL);
    LRESULT added = 0;

    if (tip != NULL) {
        probe_zero(&info, sizeof(info));
        info.cbSize = sizeof(info);
        info.uFlags = Q95_TTF_IDISHWND | Q95_TTF_SUBCLASS;
        info.hwnd = q95_tip_base;
        info.uId = (UINT) tool;
        info.lpszText = (LPSTR) text;
        added = SendMessageA(tip, Q95_TTM_ADDTOOLA, 0, (LPARAM) &info);
    }
    probe_start("own");
    probe_str("c", tag);
    probe_u32("made", (DWORD) (tip != NULL));
    probe_u32("added", (DWORD) added);
    probe_u32("dbl", GetDoubleClickTime());
    probe_end();
    return tip;
}

/* The Open box's toolbar tip, read by a thread while this one is in the box's loop. */
static volatile LONG q95_ob_state;
static long q95_ob_show;
static long q95_ob_pop;
static RECT q95_ob_rect;
static char q95_ob_text[64];
static DWORD q95_ob_tips;

typedef struct Q95ObSeek
{
    HWND found;
    HWND tips[8];
    DWORD count;
} Q95ObSeek;

/* This program's shown box, and its tooltips but the two it made itself. */
static BOOL CALLBACK q95_ob_one(HWND window, LPARAM parameter)
{
    Q95ObSeek *seek = (Q95ObSeek *) parameter;

    if (!q95_ours(window)) {
        return TRUE;
    }
    if (q95_is_class(window, Q95_TIP_CLASS)) {
        if (window != q95_own1 && window != q95_own2 && seek->count < 8) {
            seek->tips[seek->count++] = window;
        }
        return TRUE;
    }
    if (IsWindowVisible(window) && q95_is_class(window, Q95_DIALOG_CLASS) && seek->found == NULL) {
        seek->found = window;
    }
    return TRUE;
}

static DWORD WINAPI q95_ob_driver(LPVOID parameter)
{
    DWORD dbl = (DWORD) parameter;
    Q95ObSeek seek;
    HWND toolbar;
    DWORD start = GetTickCount();
    DWORD t0;
    DWORD index;
    DWORD count;
    RECT rect;
    POINT home;
    long which = -1;

    seek.found = NULL;
    seek.count = 0;
    while (seek.found == NULL && GetTickCount() - start < 6000) {
        seek.count = 0;
        EnumWindows((WNDENUMPROC) q95_ob_one, (LPARAM) &seek);
        if (seek.found == NULL) {
            Sleep(50);
        }
    }
    if (seek.found == NULL) {
        q95_ob_state = 1;
        return 0;
    }
    Sleep(800);
    seek.count = 0;
    EnumWindows((WNDENUMPROC) q95_ob_one, (LPARAM) &seek);
    q95_ob_tips = seek.count;
    toolbar = q95_kid(seek.found, "ToolbarWindow32");
    SetRect(&q95_ob_rect, 0, 0, 0, 0);
    count = 0;
    SendMessageTimeoutA(toolbar, Q95_TB_BUTTONCOUNT, 0, 0, SMTO_ABORTIFHUNG, 500, &count);
    for (index = 0; index < count && index < 12; index++) {
        DWORD ok = 0;

        SetRect(&rect, 0, 0, 0, 0);
        SendMessageTimeoutA(toolbar, Q95_TB_GETITEMRECT, index, (LPARAM) &rect, SMTO_ABORTIFHUNG,
                            500, &ok);
        if (ok != 0 && rect.right - rect.left > 12) {
            MapWindowPoints(toolbar, NULL, (POINT *) &rect, 2);
            q95_ob_rect = rect;
            break;
        }
    }
    if (q95_ob_rect.right == 0 || seek.count == 0) {
        q95_ob_state = 2;
    } else {
        home.x = 8;
        home.y = 8;
        ClientToScreen(seek.found, &home);
        q95_move(home.x, home.y);
        Sleep(dbl + 400);
        t0 = q95_now();
        q95_move((q95_ob_rect.left + q95_ob_rect.right) / 2,
                 (q95_ob_rect.top + q95_ob_rect.bottom) / 2);
        while (which < 0 && q95_now() - t0 < 3 * dbl + 1500) {
            for (index = 0; index < seek.count; index++) {
                if (IsWindowVisible(seek.tips[index])) {
                    which = (long) index;
                }
            }
            if (which < 0) {
                Sleep(5);
            }
        }
        q95_ob_show = which >= 0 ? (long) (q95_now() - t0) : -1;
        if (which >= 0) {
            DWORD length = 0;

            SendMessageTimeoutA(seek.tips[which], WM_GETTEXT, sizeof(q95_ob_text),
                                (LPARAM) q95_ob_text, SMTO_ABORTIFHUNG, 500, &length);
            q95_ob_text[sizeof(q95_ob_text) - 1] = '\0';
            while (IsWindowVisible(seek.tips[which]) && q95_now() - t0 < 12 * dbl + 4000) {
                Sleep(5);
            }
            q95_ob_pop = IsWindowVisible(seek.tips[which])
                             ? -1
                             : (long) (q95_now() - t0) - q95_ob_show;
        }
        q95_move(home.x, home.y);
        q95_ob_state = 3;
    }
    /* The time found back now, should the box refuse to go and the deadline end the process. */
    if (q95_set_dblclk != NULL) {
        q95_set_dblclk(q95_double_found);
    }
    PostMessageA(seek.found, WM_COMMAND, IDCANCEL, 0);
    start = GetTickCount();
    while (IsWindow(seek.found) && GetTickCount() - start < 3000) {
        Sleep(50);
    }
    if (IsWindow(seek.found)) {
        PostMessageA(seek.found, WM_CLOSE, 0, 0);
    }
    return 0;
}

static void q95_open_box(DWORD dbl)
{
    static char file[MAX_PATH];
    Q95OpenFile open;
    HMODULE dialogs = LoadLibraryA("COMDLG32.DLL");
    Q95OpenName open_name =
        dialogs != NULL ? (Q95OpenName) GetProcAddress(dialogs, "GetOpenFileNameA") : NULL;
    HANDLE thread;
    DWORD id;
    BOOL answer = FALSE;

    q95_case("obox");
    if (open_name == NULL) {
        probe_start("obox");
        probe_str("r", "missing");
        probe_end();
        return;
    }
    probe_zero(&open, sizeof(open));
    file[0] = '\0';
    open.lStructSize = sizeof(open);
    open.hwndOwner = q95_tip_base;
    open.lpstrFilter = "Text Documents\0*.txt\0All Files\0*.*\0";
    open.nFilterIndex = 1;
    open.lpstrFile = file;
    open.nMaxFile = sizeof(file);
    open.lpstrInitialDir = "C:\\W95T";
    open.Flags = Q95_OFN_EXPLORER | Q95_OFN_HIDEREADONLY | Q95_OFN_NOCHANGEDIR;
    q95_ob_state = 0;
    q95_ob_show = -2;
    q95_ob_pop = -2;
    q95_ob_text[0] = '\0';
    thread = CreateThread(NULL, 0, q95_ob_driver, (LPVOID) dbl, 0, &id);
    if (thread != NULL) {
        answer = open_name(&open);
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
    }
    probe_start("obox");
    probe_u32("r", (DWORD) answer);
    probe_u32("st", (DWORD) q95_ob_state);
    probe_u32("tips", q95_ob_tips);
    probe_u32("d", dbl);
    probe_s32("sh", q95_ob_show);
    probe_s32("pop", q95_ob_pop);
    probe_rect("rc", &q95_ob_rect);
    probe_end();
    probe_start("oboxt");
    probe_short_text("tx", q95_ob_text);
    probe_end();
}

static void q95_center_of(HWND window, long *x, long *y)
{
    RECT rect;

    q95_rect_of(window, &rect);
    *x = (rect.left + rect.right) / 2;
    *y = (rect.top + rect.bottom) / 2;
}

/* One tooltip entry: at the time found, or at @p wanted (put back after). */
static void q95_tips_run(DWORD wanted)
{
    HMODULE comctl;
    Q95InitControls init = NULL;
    long start_x;
    long start_y;
    long clock_x;
    long clock_y;
    long index;
    RECT rect;
    RECT base_button;
    RECT other_button;
    int have_base;
    int have_other;
    long which;
    int restored;

    if (!q95_explorer_begin(wanted != 0)) {
        return;
    }
    q95_double_found = GetDoubleClickTime();
    q95_tip_slowest = q95_double_found;
    comctl = LoadLibraryA("COMCTL32.DLL");
    if (comctl != NULL) {
        init = (Q95InitControls) GetProcAddress(comctl, (LPCSTR) 17);
    }
    if (init != NULL) {
        init();
    }
    q95_register(Q95_CLASS, q95_proc);
    q95_tip_base = q95_window(Q95_CLASS, "Q95 tips", 0, WS_OVERLAPPEDWINDOW, 150, 90, 340, 240,
                              NULL);
    q95_b = q95_window(Q95_CLASS, "Q95 tips b", 0, WS_OVERLAPPEDWINDOW, 150, 340, 200, 90, NULL);
    q95_tool1 = q95_window(Q95_CLASS, "", 0, WS_CHILD | WS_VISIBLE | WS_BORDER, 20, 20, 120, 40,
                           q95_tip_base);
    q95_tool2 = q95_window(Q95_CLASS, "", 0, WS_CHILD | WS_VISIBLE | WS_BORDER, 180, 20, 120, 40,
                           q95_tip_base);
    q95_name(q95_tip_base, "base");
    q95_name(q95_b, "b");
    q95_name(q95_tool1, "t1");
    q95_name(q95_tool2, "t2");
    ShowWindow(q95_b, SW_SHOWNOACTIVATE);
    ShowWindow(q95_tip_base, SW_SHOWNORMAL);
    SetForegroundWindow(q95_tip_base);
    q95_pump(Q95_SETTLE_MS);
    q95_tip_home.x = 160;
    q95_tip_home.y = 150;
    ClientToScreen(q95_tip_base, &q95_tip_home);
    probe_start("comctl");
    probe_u32("lib", (DWORD) (comctl != NULL));
    probe_u32("init", (DWORD) (init != NULL));
    probe_end();
    q95_own1 = comctl != NULL ? q95_own_tip(q95_tool1, "Q95 own tip one", "own1") : NULL;
    if (wanted != 0) {
        if (q95_set_dblclk == NULL) {
            probe_start("sdc");
            probe_str("r", "missing");
            probe_end();
        } else {
            q95_set_dblclk(wanted);
            q95_double_changed = 1;
            if (wanted > q95_tip_slowest) {
                q95_tip_slowest = wanted;
            }
        }
    }
    probe_start("dbl");
    probe_u32("found", q95_double_found);
    probe_u32("now", GetDoubleClickTime());
    probe_end();
    q95_own2 = comctl != NULL && wanted != 0 ? q95_own_tip(q95_tool2, "Q95 own tip two", "own2")
                                             : NULL;
    q95_tips_find();
    q95_tips_lines("tw");
    q95_task_lines("setup");

    q95_center_of(q95_kid(q95_tray, "Button"), &start_x, &start_y);
    q95_center_of(q95_kid(q95_tray, "TrayClockWClass"), &clock_x, &clock_y);
    index = q95_task_of(q95_tip_base);
    have_base = index >= 0 && probe_task_rect((DWORD) index, &base_button);
    index = q95_task_of(q95_b);
    have_other = index >= 0 && probe_task_rect((DWORD) index, &other_button);

    q95_tip_measure("start", start_x, start_y, Q95_TIP_POP);
    if (wanted == 0 && !q95_late("start2")) {
        q95_tip_measure("start2", start_x, start_y, Q95_TIP_POP);
    }
    if (!q95_late("clock")) {
        q95_tip_measure("clock", clock_x, clock_y, wanted == 0 ? Q95_TIP_PRESS : 0);
    }
    if (!q95_late("c2s")) {
        q95_tip_measure("c2s0", clock_x, clock_y, 0);
        q95_tip_measure("c2s", start_x, start_y, Q95_TIP_STAY);
    }
    if (have_base && have_other && !q95_late("btn")) {
        q95_tip_measure("btn", (base_button.left + base_button.right) / 2,
                        (base_button.top + base_button.bottom) / 2, 0);
        which = q95_tip_measure("b2b", (other_button.left + other_button.right) / 2,
                                (other_button.top + other_button.bottom) / 2, Q95_TIP_STAY);
        if (which >= 0 && wanted != 900) {
            q95_tip_leave("leave", which);
        }
    }
    if (wanted == 0 && have_base && !q95_late("bpress")) {
        q95_tip_measure("bpress", (base_button.left + base_button.right) / 2,
                        (base_button.top + base_button.bottom) / 2, Q95_TIP_PRESS);
    }
    if (q95_own1 != NULL && !q95_late("own1")) {
        q95_rect_of(q95_tool1, &rect);
        q95_tip_measure("own1", (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2,
                        wanted == 250 ? Q95_TIP_POP : 0);
    }
    if (q95_own2 != NULL && !q95_late("own2")) {
        q95_rect_of(q95_tool2, &rect);
        q95_tip_measure("own2", (rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2,
                        wanted == 250 ? Q95_TIP_POP : 0);
    }
    if (wanted == 250 && !q95_late("obox")) {
        q95_open_box(wanted);
    }
    q95_move(q95_tip_home.x, q95_tip_home.y);
    if (q95_double_changed && q95_set_dblclk != NULL) {
        q95_set_dblclk(q95_double_found);
    }
    restored = GetDoubleClickTime() == q95_double_found;
    probe_start("restore");
    probe_u32("dbl", GetDoubleClickTime());
    probe_u32("restored", (DWORD) restored);
    probe_end();
    q95_shell_tidy("end");
    if (q95_own2 != NULL) {
        DestroyWindow(q95_own2);
    }
    if (q95_own1 != NULL) {
        DestroyWindow(q95_own1);
    }
    DestroyWindow(q95_b);
    DestroyWindow(q95_tip_base);
    q95_pump(100);
}

static void q95_tips_found(void)
{
    q95_tips_run(0);
}

static void q95_tips_fast(void)
{
    q95_tips_run(250);
}

static void q95_tips_slow(void)
{
    q95_tips_run(900);
}

/* ---- Q95SMAL: Alt+Tab with one window and with two ----------------------------------------- */

static const Q95Step q95_steps_one[] = {
    {Q95_OP_DOWN, VK_MENU, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 150, NULL},
    {Q95_OP_TAP, VK_TAB, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 700, NULL},
    {Q95_OP_OBS, 0, 0, 0, "tab1"},
    {Q95_OP_GRAB, 0, 0, 0, "Q95SM1"},
    {Q95_OP_TAP, VK_TAB, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 500, NULL},
    {Q95_OP_OBS, 0, 0, 0, "tab2"},
    {Q95_OP_UP, VK_MENU, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 700, NULL},
    {Q95_OP_OBS, 0, 0, 0, "up"},
    {Q95_OP_END, 0, 0, 0, NULL},
};

static const Q95Step q95_steps_two[] = {
    {Q95_OP_DOWN, VK_MENU, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 150, NULL},
    {Q95_OP_TAP, VK_TAB, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 700, NULL},
    {Q95_OP_OBS, 0, 0, 0, "tab1"},
    {Q95_OP_GRAB, 0, 0, 0, "Q95SM2"},
    {Q95_OP_UP, VK_MENU, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 700, NULL},
    {Q95_OP_OBS, 0, 0, 0, "up"},
    {Q95_OP_END, 0, 0, 0, NULL},
};

static const Q95Step q95_steps_wrap[] = {
    {Q95_OP_DOWN, VK_MENU, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 150, NULL},
    {Q95_OP_TAP, VK_TAB, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 500, NULL},
    {Q95_OP_OBS, 0, 0, 0, "tab1"},
    {Q95_OP_TAP, VK_TAB, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 500, NULL},
    {Q95_OP_OBS, 0, 0, 0, "tab2"},
    {Q95_OP_GRAB, 0, 0, 0, "Q95SM3"},
    {Q95_OP_UP, VK_MENU, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 700, NULL},
    {Q95_OP_OBS, 0, 0, 0, "up"},
    {Q95_OP_END, 0, 0, 0, NULL},
};

static const Q95Step q95_steps_shift[] = {
    {Q95_OP_DOWN, VK_MENU, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 150, NULL},
    {Q95_OP_DOWN, VK_SHIFT, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 100, NULL},
    {Q95_OP_TAP, VK_TAB, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 600, NULL},
    {Q95_OP_OBS, 0, 0, 0, "tab1"},
    {Q95_OP_GRAB, 0, 0, 0, "Q95SM4"},
    {Q95_OP_UP, VK_SHIFT, 0, 0, NULL},
    {Q95_OP_UP, VK_MENU, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 700, NULL},
    {Q95_OP_OBS, 0, 0, 0, "up"},
    {Q95_OP_END, 0, 0, 0, NULL},
};

static const Q95Step q95_steps_quick[] = {
    {Q95_OP_DOWN, VK_MENU, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 100, NULL},
    {Q95_OP_TAP, VK_TAB, 0, 0, NULL},
    {Q95_OP_UP, VK_MENU, 0, 0, NULL},
    {Q95_OP_WAIT, 0, 0, 700, NULL},
    {Q95_OP_OBS, 0, 0, 0, "up"},
    {Q95_OP_END, 0, 0, 0, NULL},
};

/* The keys from a driver: Windows 95 may run Alt+Tab's loop inside this thread's own pump. */
static void q95_small_case(const char *tag, const Q95Step *steps)
{
    q95_case(tag);
    q95_state_line(tag, "pre");
    probe_phase(tag);
    q95_tracing = 1;
    q95_drive_run(tag, steps, 8000);
    q95_pump(200);
    q95_tracing = 0;
    probe_phase("idle");
    q95_drive_print(tag);
    q95_state_line(tag, "post");
}

/* Alt+Tab with one window and with two: copy A always has more (gui_switch.c:37). */
static void q95_small(void)
{
    if (!q95_explorer_begin(0)) {
        return;
    }
    q95_register(Q95_CLASS, q95_proc);
    q95_a = q95_window(Q95_CLASS, "Q95 small a", 0, WS_OVERLAPPEDWINDOW, 60, 60, 240, 150, NULL);
    q95_name(q95_a, "a");
    ShowWindow(q95_a, SW_SHOWNORMAL);
    SetForegroundWindow(q95_a);
    q95_pump(Q95_SETTLE_MS * 2);
    q95_small_case("one", q95_steps_one);
    q95_b = q95_window(Q95_CLASS, "Q95 small b", 0, WS_OVERLAPPEDWINDOW, 340, 60, 240, 150, NULL);
    q95_name(q95_b, "b");
    ShowWindow(q95_b, SW_SHOWNOACTIVATE);
    SetForegroundWindow(q95_a);
    q95_pump(Q95_SETTLE_MS * 2);
    if (!q95_late("two")) {
        q95_small_case("two", q95_steps_two);
    }
    if (!q95_late("wrap")) {
        q95_small_case("wrap", q95_steps_wrap);
    }
    if (!q95_late("shift")) {
        SetForegroundWindow(q95_a);
        q95_pump(300);
        q95_small_case("shift", q95_steps_shift);
    }
    if (!q95_late("quick")) {
        SetForegroundWindow(q95_a);
        q95_pump(300);
        q95_small_case("quick", q95_steps_quick);
    }
    DestroyWindow(q95_b);
    DestroyWindow(q95_a);
    q95_pump(100);
}

/* ---- Q95CUR, Q95CURW: the app-starting cursor ------------------------------------------------ */

#define Q95_HOW_CREATE 'c'
#define Q95_HOW_OFF 'f'
#define Q95_HOW_ON 'n'
#define Q95_HOW_EXEC 'w'
#define Q95_HOW_SHELL 's'
#define Q95_HOW_RUN 'm'
#define Q95_CONSOLE "C:\\W95T\\OUT\\BIN\\C14HELLO.EXE"

static char q95_command[MAX_PATH + 32];
static char q95_self[MAX_PATH];
static PROCESS_INFORMATION q95_cur_process;
static int q95_cur_have_process;
static HANDLE q95_cur_event;

/* Start, Run..., this program's path and role typed, Enter: the shell starts it. */
static const Q95Step q95_steps_cur_run[] = {
    {Q95_OP_CHORD, VK_ESCAPE, VK_CONTROL, 0, NULL},
    {Q95_OP_MENUS, 1, 0, 2500, NULL},
    {Q95_OP_WAIT, 0, 0, 300, NULL},
    {Q95_OP_TAP, 'R', 0, 0, NULL},
    {Q95_OP_FG, 0, 0, 4000, Q95_DIALOG_CLASS},
    {Q95_OP_WAIT, 0, 0, 400, NULL},
    {Q95_OP_TYPE, 0, 0, 0, q95_command},
    {Q95_OP_WAIT, 0, 0, 300, NULL},
    {Q95_OP_TAP, VK_RETURN, 0, 0, Q95_DIALOG_CLASS},
    {Q95_OP_END, 0, 0, 0, NULL},
};

/* Starts the peer of @p role (or the program @p exe) one of the ways; answers whether it went. */
static int q95_cur_launch(char how, const char *role, const char *exe)
{
    STARTUPINFOA startup;
    Q95ShellExecute shell_execute =
        q95_shell != NULL ? (Q95ShellExecute) GetProcAddress(q95_shell, "ShellExecuteA") : NULL;
    char parameters[32];

    q95_cur_have_process = 0;
    lstrcpyA(parameters, Q95_KID " ");
    lstrcatA(parameters, role != NULL ? role : "");
    if (exe != NULL) {
        q95_copy(q95_command, exe, sizeof(q95_command));
    } else {
        q95_copy(q95_command, q95_self, MAX_PATH);
        lstrcatA(q95_command, " ");
        lstrcatA(q95_command, parameters);
    }
    switch (how) {
        case Q95_HOW_CREATE:
        case Q95_HOW_OFF:
        case Q95_HOW_ON:
            probe_zero(&startup, sizeof(startup));
            startup.cb = sizeof(startup);
            if (how == Q95_HOW_OFF) {
                startup.dwFlags = STARTF_FORCEOFFFEEDBACK;
            } else if (how == Q95_HOW_ON) {
                startup.dwFlags = STARTF_FORCEONFEEDBACK;
            }
            q95_cur_have_process =
                CreateProcessA(exe != NULL ? exe : q95_self, q95_command, NULL, NULL, FALSE, 0,
                               NULL, NULL, &startup, &q95_cur_process) != 0;
            return q95_cur_have_process;
        case Q95_HOW_EXEC:
            return WinExec(q95_command, SW_SHOWNORMAL) > 31;
        case Q95_HOW_SHELL:
            return shell_execute != NULL &&
                   (DWORD) shell_execute(q95_launcher, "open", q95_self, parameters, NULL,
                                         SW_SHOWNORMAL) > 32;
        default:
            return 0;
    }
}

/* Samples as runs: "a5s20" is five arrows, then twenty app-starting cursors. */
static void q95_runs(const char *samples, DWORD count, char *out, DWORD cap)
{
    DWORD length = 0;
    DWORD index = 0;
    char head[2];

    out[0] = '\0';
    head[1] = '\0';
    while (index < count) {
        DWORD run = 1;

        while (index + run < count && samples[index + run] == samples[index]) {
            run++;
        }
        head[0] = samples[index];
        q95_put(out, &length, cap, head);
        q95_put_number(out, &length, cap, run);
        index += run;
    }
}

static void q95_cur_print(const char *tag, char how, int ok, DWORD go, DWORD event_at,
                          DWORD exit_at)
{
    static char runs[100];
    static char posts[Q95_SETS + 1];
    char text[2];
    long first_s = -1;
    long last_s = -1;
    long first_w = -1;
    long last_w = -1;
    DWORD unprompted = 0;
    DWORD shown = 0;
    DWORD index;

    for (index = 0; index < q95_sample_count; index++) {
        if (q95_samples[index] == 's') {
            if (first_s < 0) {
                first_s = q95_sample_ms[index];
            }
            last_s = q95_sample_ms[index];
        }
        if (q95_samples[index] == 'w') {
            if (first_w < 0) {
                first_w = q95_sample_ms[index];
            }
            last_w = q95_sample_ms[index];
        }
    }
    text[0] = how;
    text[1] = '\0';
    probe_start("cur");
    probe_str("c", tag);
    probe_str("m", text);
    probe_u32("ok", (DWORD) ok);
    probe_u32("n", q95_sample_count);
    probe_u32("go", go);
    probe_s32("s0", first_s);
    probe_s32("s1", last_s);
    probe_s32("w0", first_w);
    probe_s32("w1", last_w);
    probe_end();
    probe_start("curp");
    probe_str("c", tag);
    probe_s32("shown", (long) q95_peer_shown - 1);
    probe_s32("rdy", (long) q95_peer_ready - 1);
    probe_s32("ev", (long) event_at - 1);
    probe_s32("ex", (long) exit_at - 1);
    probe_s32("end", q95_sample_count != 0 ? (long) q95_sample_ms[q95_sample_count - 1] : -1);
    probe_end();
    q95_runs(q95_samples, q95_sample_count, runs, sizeof(runs));
    probe_start("curs");
    probe_str("c", tag);
    q95_fields("seq", runs[0] != '\0' ? runs : "-");
    probe_end();
    for (index = 0; index < q95_set_count; index++) {
        posts[index] = q95_set_post[index];
        if ((q95_set_nudged[index] & 0x80) == 0) {
            unprompted++;
        }
    }
    q95_runs(posts, q95_set_count, runs, sizeof(runs));
    probe_start("sc");
    probe_str("c", tag);
    probe_u32("n", q95_set_count);
    probe_u32("un", unprompted);
    probe_end();
    probe_start("scs");
    probe_str("c", tag);
    q95_fields("seq", runs[0] != '\0' ? runs : "-");
    probe_end();
    /* The WM_SETCURSORs no nudge asked for, and the first one that changed the cursor. */
    for (index = 0; index < q95_set_count && shown < 4; index++) {
        if ((q95_set_nudged[index] & 0x80) != 0 && q95_set_pre[index] == q95_set_post[index]) {
            continue;
        }
        text[0] = (char) (q95_set_nudged[index] & 0x7F);
        probe_start("scu");
        probe_str("c", tag);
        probe_u32("i", index);
        probe_u32("t", q95_set_ms[index]);
        probe_u32("hit", q95_set_hit[index]);
        probe_str("m", text);
        probe_u32("nud", (DWORD) ((q95_set_nudged[index] & 0x80) != 0));
        text[0] = q95_set_pre[index];
        probe_str("pre", text);
        text[0] = q95_set_post[index];
        probe_str("post", text);
        probe_end();
        shown++;
    }
}

/* The peer closed with the launcher active again first; ended if it does not go. */
static void q95_cur_cleanup(const char *tag, const char *role)
{
    DWORD start = GetTickCount();
    DWORD code = 0;
    HWND peer = NULL;
    HWND console;

    SetForegroundWindow(q95_launcher);
    q95_pump(100);
    if (role != NULL && lstrcmpA(role, Q95_ROLE_G0) == 0) {
        peer = FindWindowA(Q95_PEER_CLASS, "Q95 g0");
    } else if (role != NULL && lstrcmpA(role, Q95_ROLE_G3) == 0) {
        peer = FindWindowA(Q95_PEER_CLASS, "Q95 g3");
    }
    if (peer != NULL) {
        PostMessageA(peer, WM_CLOSE, 0, 0);
    }
    if (q95_cur_have_process) {
        while (WaitForSingleObject(q95_cur_process.hProcess, 20) != WAIT_OBJECT_0 &&
               GetTickCount() - start < 6000) {
            q95_pump_pending();
        }
        if (WaitForSingleObject(q95_cur_process.hProcess, 0) != WAIT_OBJECT_0) {
            TerminateProcess(q95_cur_process.hProcess, 0xDEAD);
            WaitForSingleObject(q95_cur_process.hProcess, 2000);
        }
        GetExitCodeProcess(q95_cur_process.hProcess, &code);
        CloseHandle(q95_cur_process.hThread);
        CloseHandle(q95_cur_process.hProcess);
        q95_cur_have_process = 0;
    } else {
        while ((FindWindowA(Q95_PEER_CLASS, "Q95 g0") != NULL ||
                FindWindowA(Q95_PEER_CLASS, "Q95 g3") != NULL) &&
               GetTickCount() - start < 4000) {
            q95_pump(50);
        }
    }
    console = FindWindowA("tty", NULL);
    if (console != NULL && IsWindowVisible(console) && q95_whose(console) == 'o') {
        PostMessageA(console, WM_CLOSE, 0, 0);
    }
    probe_start("curend");
    probe_str("c", tag);
    probe_hex("code", code);
    probe_u32("left", (DWORD) (FindWindowA(Q95_PEER_CLASS, NULL) != NULL));
    probe_u32("tty", (DWORD) (console != NULL));
    probe_end();
}

static void q95_cur_run(const char *tag, char how, const char *role, const char *exe)
{
    DWORD start;
    DWORD go;
    DWORD event_at = 0;
    DWORD exit_at = 0;
    int ok;

    q95_case(tag);
    if (exe != NULL && !q95_exists(exe)) {
        probe_start("curmiss");
        probe_str("c", tag);
        probe_end();
        return;
    }
    SetForegroundWindow(q95_launcher);
    q95_move(q95_nudge_x, q95_nudge_y);
    q95_pump(400);
    q95_sample_count = 0;
    q95_set_count = 0;
    q95_peer_shown = 0;
    q95_peer_ready = 0;
    if (q95_cur_event != NULL) {
        ResetEvent(q95_cur_event);
    }
    q95_sample_t0 = GetTickCount();
    q95_sampling = 1;
    q95_pump(300);
    go = GetTickCount() - q95_sample_t0;
    if (how == Q95_HOW_RUN) {
        q95_cur_launch(how, role, exe);
        q95_drive_enter_tick = 0;
        q95_drive_run(tag, q95_steps_cur_run, 12000);
        ok = q95_drive_enter != 0;
        if (ok) {
            go = q95_drive_enter_tick - q95_sample_t0;
        }
    } else {
        ok = q95_cur_launch(how, role, exe);
    }
    start = GetTickCount();
    for (;;) {
        DWORD now;
        DWORD quiet_since = q95_sample_t0;
        DWORD index;

        q95_pump_pending();
        now = GetTickCount();
        if (q95_cur_event != NULL && event_at == 0 &&
            WaitForSingleObject(q95_cur_event, 0) == WAIT_OBJECT_0) {
            event_at = now - q95_sample_t0 + 1;
        }
        if (q95_cur_have_process && exit_at == 0 &&
            WaitForSingleObject(q95_cur_process.hProcess, 0) == WAIT_OBJECT_0) {
            exit_at = now - q95_sample_t0 + 1;
        }
        for (index = 0; index < q95_sample_count; index++) {
            if (q95_samples[index] != 'a') {
                quiet_since = q95_sample_t0 + q95_sample_ms[index];
            }
        }
        if (now - start >= Q95_CUR_CAP_MS) {
            break;
        }
        if (now - start >= 1500 && now - quiet_since >= Q95_CUR_QUIET_MS &&
            (!ok || q95_peer_ready != 0 || event_at != 0 || exit_at != 0)) {
            break;
        }
        Sleep(10);
    }
    q95_sampling = 0;
    if (how == Q95_HOW_RUN) {
        q95_drive_print(tag);
    }
    q95_cur_print(tag, how, ok, go, event_at, exit_at);
    q95_cur_cleanup(tag, role);
}

/* The launcher: a window under the pointer, its timer sampling 20 times a second. */
static void q95_cursor_begin(void)
{
    RECT rect;

    q95_arrow = LoadCursorA(NULL, IDC_ARROW);
    q95_starting = LoadCursorA(NULL, IDC_APPSTARTING);
    q95_wait = LoadCursorA(NULL, IDC_WAIT);
    q95_self[0] = '\0';
    GetModuleFileNameA(NULL, q95_self, sizeof(q95_self));
    q95_cur_event = CreateEventA(NULL, TRUE, FALSE, "Q95CURNW");
    q95_register(Q95_LAUNCH_CLASS, q95_launch_proc);
    q95_launcher = q95_window(Q95_LAUNCH_CLASS, "Q95 launcher", 0, WS_OVERLAPPEDWINDOW, 360, 40,
                              270, 260, NULL);
    q95_name(q95_launcher, "L");
    ShowWindow(q95_launcher, SW_SHOWNORMAL);
    SetForegroundWindow(q95_launcher);
    GetWindowRect(q95_launcher, &rect);
    q95_nudge_x = (rect.left + rect.right) / 2;
    q95_nudge_y = (rect.top + rect.bottom) / 2;
    q95_move(q95_nudge_x, q95_nudge_y);
    SetTimer(q95_launcher, 7, Q95_CUR_TIMER_MS, NULL);
    q95_pump(500);
    probe_start("cl");
    probe_rect("rc", &rect);
    probe_point("pt", q95_nudge_x, q95_nudge_y);
    probe_u32("self", (DWORD) (q95_self[0] != '\0'));
    probe_u32("ev", (DWORD) (q95_cur_event != NULL));
    probe_end();
}

static void q95_cursor_end(void)
{
    KillTimer(q95_launcher, 7);
    DestroyWindow(q95_launcher);
    q95_pump(100);
    if (q95_cur_event != NULL) {
        CloseHandle(q95_cur_event);
    }
}

/* CreateProcessA: GetMessage at once (twice), after 3 s, no window, a console program. */
static void q95_cursor(void)
{
    if (!q95_explorer_begin(0)) {
        return;
    }
    q95_cursor_begin();
    q95_cur_run("g0a", Q95_HOW_CREATE, Q95_ROLE_G0, NULL);
    if (!q95_late("g3")) {
        q95_cur_run("g3", Q95_HOW_CREATE, Q95_ROLE_G3, NULL);
    }
    if (!q95_late("nw")) {
        q95_cur_run("nw", Q95_HOW_CREATE, Q95_ROLE_NW, NULL);
    }
    if (!q95_late("con")) {
        q95_cur_run("con", Q95_HOW_CREATE, NULL, Q95_CONSOLE);
    }
    if (!q95_late("g0b")) {
        q95_cur_run("g0b", Q95_HOW_CREATE, Q95_ROLE_G0, NULL);
    }
    q95_cursor_end();
}

/* WinExec, ShellExecuteA, the Run box, and CreateProcessA forcing the feedback off and on. */
static void q95_curways(void)
{
    int saved = 0;

    if (!q95_explorer_begin(1)) {
        return;
    }
    q95_cursor_begin();
    q95_cur_run("we", Q95_HOW_EXEC, Q95_ROLE_G0, NULL);
    if (!q95_late("se")) {
        q95_cur_run("se", Q95_HOW_SHELL, Q95_ROLE_G0, NULL);
    }
    if (!q95_late("run")) {
        q95_key_save(Q95_RUNMRU_KEY);
        saved = 1;
        q95_cur_run("run", Q95_HOW_RUN, Q95_ROLE_G0, NULL);
        q95_shell_tidy("run");
    }
    if (!q95_late("off")) {
        q95_cur_run("off", Q95_HOW_OFF, Q95_ROLE_G0, NULL);
    }
    if (!q95_late("onnw")) {
        q95_cur_run("onnw", Q95_HOW_ON, Q95_ROLE_NW, NULL);
    }
    if (saved) {
        q95_key_restore();
    }
    q95_cursor_end();
}

/* ---- Q95ZOOMT: how long the zoom takes ------------------------------------------------------ */

#define Q95_Z_DAR 0
#define Q95_Z_SHOW 1
#define Q95_Z_SYS 2

typedef struct Q95ZoomCase
{
    const char *tag;
    int kind;
    int arg;
    int distant;
} Q95ZoomCase;

/* Each timed case twice where it can be; the window's state carries from one to the next. */
static const Q95ZoomCase q95_zoom_cases[] = {
    {"darL1", Q95_Z_DAR, IDANI_CAPTION, 1}, {"darL2", Q95_Z_DAR, IDANI_CAPTION, 1},
    {"darS1", Q95_Z_DAR, IDANI_CAPTION, 0}, {"darS2", Q95_Z_DAR, IDANI_CAPTION, 0},
    {"dar1", Q95_Z_DAR, IDANI_OPEN, 1},     {"dar2", Q95_Z_DAR, IDANI_CLOSE, 1},
    {"min1", Q95_Z_SHOW, SW_MINIMIZE, 0},   {"res1", Q95_Z_SHOW, SW_RESTORE, 0},
    {"min2", Q95_Z_SHOW, SW_MINIMIZE, 0},   {"res2", Q95_Z_SHOW, SW_RESTORE, 0},
    {"scmin", Q95_Z_SYS, SC_MINIMIZE, 0},   {"scres", Q95_Z_SYS, SC_RESTORE, 0},
    {"minna", Q95_Z_SHOW, SW_SHOWMINNOACTIVE, 0}, {"resna", Q95_Z_SHOW, SW_SHOWNOACTIVATE, 0},
    {"max", Q95_Z_SHOW, SW_MAXIMIZE, 0},    {"maxmin", Q95_Z_SHOW, SW_MINIMIZE, 0},
    {"maxres", Q95_Z_SHOW, SW_RESTORE, 0},  {"unmax", Q95_Z_SHOW, SW_RESTORE, 0},
};

static void q95_zoom_settings(HWND window, RECT *button)
{
    HKEY key;
    char text[16];
    DWORD size = sizeof(text);
    DWORD type = 0;
    int had = 0;
    MINIMIZEDMETRICS metrics;
    long index = q95_task_of(window);

    text[0] = '\0';
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Control Panel\\Desktop\\WindowMetrics", 0, KEY_READ,
                      &key) == ERROR_SUCCESS) {
        had = RegQueryValueExA(key, "MinAnimate", NULL, &type, (BYTE *) text, &size) ==
              ERROR_SUCCESS;
        text[sizeof(text) - 1] = '\0';
        RegCloseKey(key);
    }
    probe_zero(&metrics, sizeof(metrics));
    metrics.cbSize = sizeof(metrics);
    SystemParametersInfoA(SPI_GETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
    SetRect(button, 2, 456, 56, 478);
    if (index >= 0) {
        probe_task_rect((DWORD) index, button);
    }
    probe_start("zs");
    probe_u32("ma", (DWORD) had);
    probe_short_text("mv", had ? text : "-");
    probe_hex("arr", (DWORD) metrics.iArrange);
    probe_s32("btn", index);
    probe_rect("br", button);
    probe_end();
}

static void q95_zoom(void)
{
    Q95Animate animate;
    HWND window;
    RECT button;
    RECT from;
    RECT to;
    RECT rect;
    DWORD index;

    if (!q95_explorer_begin(0)) {
        return;
    }
    animate = (Q95Animate) GetProcAddress(GetModuleHandleA("USER32.DLL"), "DrawAnimatedRects");
    q95_register(Q95_CLASS, q95_proc);
    window = q95_window(Q95_CLASS, "Q95 zoom", 0, WS_OVERLAPPEDWINDOW, 200, 120, 240, 160, NULL);
    q95_name(window, "z");
    ShowWindow(window, SW_SHOWNORMAL);
    SetForegroundWindow(window);
    q95_pump(Q95_SETTLE_MS * 2);
    q95_zoom_settings(window, &button);
    for (index = 0; index < sizeof(q95_zoom_cases) / sizeof(q95_zoom_cases[0]); index++) {
        const Q95ZoomCase *one = &q95_zoom_cases[index];
        DWORD start;
        DWORD elapsed;
        long answer = -1;

        if (q95_late(one->tag)) {
            break;
        }
        q95_case(one->tag);
        if (!IsIconic(window)) {
            SetForegroundWindow(window);
        }
        q95_pump(300);
        GetWindowRect(window, &from);
        to = button;
        if (!one->distant) {
            to = from;
            OffsetRect(&to, 8, 8);
        }
        start = q95_now();
        if (one->kind == Q95_Z_DAR) {
            answer = animate != NULL ? (long) animate(window, one->arg, &from, &to) : -2;
        } else if (one->kind == Q95_Z_SHOW) {
            answer = (long) ShowWindow(window, one->arg);
        } else {
            answer = (long) SendMessageA(window, WM_SYSCOMMAND, (WPARAM) one->arg, 0);
        }
        elapsed = q95_now() - start;
        q95_pump(300);
        GetWindowRect(window, &rect);
        probe_start("zt");
        probe_str("c", one->tag);
        probe_u32("el", elapsed);
        probe_s32("r", answer);
        probe_u32("i", (DWORD) (IsIconic(window) != 0));
        probe_u32("x", (DWORD) (IsZoomed(window) != 0));
        probe_rect("rc", &rect);
        probe_end();
    }
    if (IsIconic(window) || IsZoomed(window)) {
        ShowWindow(window, SW_RESTORE);
    }
    q95_state_line("end", "post");
    DestroyWindow(window);
    q95_pump(100);
}

/* ---- Q95ICON: notification icons ----------------------------------------------------------- */

static Q95NotifyIcon q95_notify;
static HWND q95_ni_window;
static HICON q95_icons_made[Q95_ICONS];
static int q95_icon_in[Q95_ICONS];
static long q95_map_x0[Q95_ICONS + 1];
static long q95_map_x1[Q95_ICONS + 1];

static HICON q95_make_icon(COLORREF colour)
{
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP mask = CreateBitmap(16, 16, 1, 1, NULL);
    HBITMAP image = CreateCompatibleBitmap(screen, 16, 16);
    HBRUSH brush = CreateSolidBrush(colour);
    HGDIOBJ old;
    ICONINFO info;
    HICON icon = NULL;
    RECT rect;

    if (dc != NULL && mask != NULL && image != NULL && brush != NULL) {
        SetRect(&rect, 2, 2, 14, 14);
        old = SelectObject(dc, mask);
        PatBlt(dc, 0, 0, 16, 16, WHITENESS);
        FillRect(dc, &rect, (HBRUSH) GetStockObject(BLACK_BRUSH));
        SelectObject(dc, image);
        PatBlt(dc, 0, 0, 16, 16, BLACKNESS);
        FillRect(dc, &rect, brush);
        SelectObject(dc, old);
        probe_zero(&info, sizeof(info));
        info.fIcon = TRUE;
        info.hbmMask = mask;
        info.hbmColor = image;
        icon = CreateIconIndirect(&info);
    }
    if (brush != NULL) {
        DeleteObject(brush);
    }
    if (image != NULL) {
        DeleteObject(image);
    }
    if (mask != NULL) {
        DeleteObject(mask);
    }
    if (dc != NULL) {
        DeleteDC(dc);
    }
    ReleaseDC(NULL, screen);
    return icon;
}

static void q95_icon_call(const char *tag, DWORD message, UINT id)
{
    Q95NotifyData data;
    BOOL answer;
    DWORD error;

    probe_zero(&data, sizeof(data));
    data.cbSize = sizeof(data);
    data.hWnd = q95_ni_window;
    data.uID = id;
    data.uFlags = message == NIM_DELETE ? 0 : (NIF_MESSAGE | NIF_ICON | NIF_TIP);
    data.uCallbackMessage = Q95_NI_CALLBACK;
    data.hIcon = q95_icons_made[id - 1];
    lstrcpyA(data.szTip, "Q95 icon 0");
    data.szTip[9] = (char) ('0' + id);
    SetLastError(0x9595);
    answer = q95_notify(message, &data);
    error = GetLastError();
    if (answer && message == NIM_ADD) {
        q95_icon_in[id - 1] = 1;
    }
    if (answer && message == NIM_DELETE) {
        q95_icon_in[id - 1] = 0;
    }
    q95_pump(400);
    probe_start("ni");
    probe_str("c", tag);
    probe_u32("m", message);
    probe_u32("id", id);
    probe_hex("r", (DWORD) answer);
    q95_error("err", error);
    probe_end();
}

/* Every icon this program may still have in the tray deleted, whatever happened before. */
static void q95_icons_gone(const char *tag)
{
    UINT id;

    for (id = 1; id <= Q95_ICONS; id++) {
        if (q95_icon_in[id - 1]) {
            q95_icon_call(tag, NIM_DELETE, id);
        }
    }
}

static void q95_icon_state(const char *tag, const char *shot)
{
    q95_tray_lines(tag);
    q95_task_lines(tag);
    if (shot != NULL) {
        probe_shot(shot, q95_tray_pid);
    }
}

/* Which icon answers a pointer at each x across the notification area, as runs of x. */
static void q95_icon_map(const char *tag)
{
    RECT notify;
    RECT clock;
    long x;
    long y;
    long run_id = 0;
    long run_x0 = 0;
    long last_x = 0;
    long id;

    for (id = 0; id <= Q95_ICONS; id++) {
        q95_map_x0[id] = -1;
        q95_map_x1[id] = -1;
    }
    q95_rect_of(q95_kid(q95_tray, "TrayNotifyWnd"), &notify);
    q95_rect_of(q95_kid(q95_tray, "TrayClockWClass"), &clock);
    y = (notify.top + notify.bottom) / 2;
    for (x = notify.left + 1; x < clock.left; x += 3) {
        DWORD before = q95_cb_count;
        DWORD index;

        id = 0;
        q95_move(x, y);
        q95_pump(40);
        for (index = before; index < q95_cb_count; index++) {
            if (q95_cb_message[index] == Q95_NI_CALLBACK && q95_cb_lparam[index] == WM_MOUSEMOVE &&
                q95_cb_wparam[index] <= Q95_ICONS) {
                id = (long) q95_cb_wparam[index];
            }
        }
        if (id != run_id) {
            if (run_id != 0) {
                probe_start("nim");
                probe_str("c", tag);
                probe_s32("id", run_id);
                probe_s32("x0", run_x0);
                probe_s32("x1", last_x);
                probe_end();
                q95_map_x0[run_id] = run_x0;
                q95_map_x1[run_id] = last_x;
            }
            run_id = id;
            run_x0 = x;
        }
        last_x = x;
    }
    if (run_id != 0) {
        probe_start("nim");
        probe_str("c", tag);
        probe_s32("id", run_id);
        probe_s32("x0", run_x0);
        probe_s32("x1", last_x);
        probe_end();
        q95_map_x0[run_id] = run_x0;
        q95_map_x1[run_id] = last_x;
    }
    probe_start("nimn");
    probe_str("c", tag);
    probe_s32("y", y);
    probe_s32("from", notify.left + 1);
    probe_s32("to", clock.left - 1);
    probe_end();
    q95_move(320, 200);
    q95_pump(100);
}

static void q95_callback_lines(const char *tag)
{
    DWORD index;

    for (index = 0; index < q95_cb_count && index < 24; index++) {
        const char *name = probe_message_name((UINT) q95_cb_lparam[index]);

        probe_start("cb");
        probe_str("c", tag);
        probe_u32("i", index);
        probe_u32("t", q95_cb_t[index]);
        probe_hex("msg", q95_cb_message[index] - WM_USER);
        probe_u32("w", q95_cb_wparam[index]);
        if (name != NULL) {
            probe_str("l", name);
        } else {
            probe_hex("l", q95_cb_lparam[index]);
        }
        probe_end();
    }
    probe_start("cbn");
    probe_str("c", tag);
    probe_u32("n", q95_cb_count);
    probe_end();
    q95_cb_count = 0;
}

/* A move, a click, a right click and a double click on one icon: what its window is told. */
static void q95_icon_clicks(const char *tag, UINT id)
{
    long x;
    long y;
    RECT notify;

    if (q95_map_x0[id] < 0) {
        probe_start("nimiss");
        probe_str("c", tag);
        probe_u32("id", id);
        probe_end();
        return;
    }
    q95_rect_of(q95_kid(q95_tray, "TrayNotifyWnd"), &notify);
    x = (q95_map_x0[id] + q95_map_x1[id]) / 2;
    y = (notify.top + notify.bottom) / 2;
    q95_cb_count = 0;
    q95_cb_base = q95_now();
    q95_move(x, y);
    q95_pump(200);
    q95_left(0);
    q95_left(1);
    q95_pump(GetDoubleClickTime() + 200);
    mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
    q95_pump(GetDoubleClickTime() + 200);
    q95_left(0);
    q95_left(1);
    q95_left(0);
    q95_left(1);
    q95_pump(GetDoubleClickTime() + 200);
    q95_point_line(tag, x, y);
    q95_callback_lines(tag);
    q95_shell_tidy(tag);
}

/*
 * One, two and three icons, then the middle one deleted: the notification
 * area, the clock, the band and its buttons each time (tray.c:882), a picture
 * of each, which icon answers where, and every callback (notify.c:15).
 */
static void q95_icons(void)
{
    static const COLORREF colours[Q95_ICONS] = {RGB(0, 160, 0), RGB(200, 0, 0), RGB(0, 0, 200)};
    HWND owners[4];
    DWORD index;
    UINT id;

    if (!q95_explorer_begin(1)) {
        return;
    }
    q95_notify = q95_shell != NULL ? (Q95NotifyIcon) GetProcAddress(q95_shell, "Shell_NotifyIconA")
                                   : NULL;
    if (q95_notify == NULL) {
        probe_start("ni");
        probe_str("r", "missing");
        probe_end();
        return;
    }
    q95_register(Q95_NOTE_CLASS, q95_note_proc);
    q95_register(Q95_CLASS, q95_proc);
    q95_ni_window = q95_window(Q95_NOTE_CLASS, "Q95 icons", 0, WS_POPUP, 0, 0, 10, 10, NULL);
    q95_name(q95_ni_window, "nw");
    for (index = 0; index < 4; index++) {
        static const char *const titles[4] = {"Q95 i1", "Q95 i2", "Q95 i3", "Q95 i4"};
        static const char *const names[4] = {"i1", "i2", "i3", "i4"};

        owners[index] = q95_window(Q95_CLASS, titles[index], 0, WS_OVERLAPPEDWINDOW,
                                   20 + (long) index * 150, 20, 140, 70, NULL);
        q95_name(owners[index], names[index]);
        ShowWindow(owners[index], SW_SHOWNOACTIVATE);
    }
    for (id = 0; id < Q95_ICONS; id++) {
        q95_icons_made[id] = q95_make_icon(colours[id]);
        q95_icon_in[id] = 0;
    }
    SetForegroundWindow(owners[0]);
    q95_cb_count = 0;
    q95_cb_base = q95_now();
    q95_pump(Q95_SETTLE_MS * 2);
    q95_icon_state("i0", "Q95I0");
    for (id = 1; id <= Q95_ICONS; id++) {
        static const char *const tags[Q95_ICONS] = {"i1", "i2", "i3"};
        static const char *const shots[Q95_ICONS] = {"Q95I1", "Q95I2", "Q95I3"};

        if (q95_late(tags[id - 1])) {
            break;
        }
        q95_case(tags[id - 1]);
        q95_icon_call(tags[id - 1], NIM_ADD, id);
        q95_icon_state(tags[id - 1], shots[id - 1]);
        q95_icon_map(tags[id - 1]);
        q95_callback_lines(tags[id - 1]);
    }
    if (!q95_late("clicks")) {
        q95_case("clicks");
        q95_icon_clicks("clicks", 1);
    }
    if (q95_icon_in[1] && q95_map_x0[2] >= 0 && !q95_late("tip")) {
        RECT notify;

        q95_case("tip");
        q95_rect_of(q95_kid(q95_tray, "TrayNotifyWnd"), &notify);
        q95_move((q95_map_x0[2] + q95_map_x1[2]) / 2, (notify.top + notify.bottom) / 2);
        q95_pump(GetDoubleClickTime() * 2 + 300);
        probe_tip_lines("Q95I2T");
        q95_move(320, 200);
        q95_pump(200);
    }
    q95_case("d2");
    if (q95_icon_in[1]) {
        q95_icon_call("d2", NIM_DELETE, 2);
        q95_icon_state("d2", NULL);
        if (!q95_late("d2map")) {
            q95_icon_map("d2");
        }
        q95_callback_lines("d2");
    }
    q95_case("d13");
    q95_icons_gone("d13");
    q95_icon_state("d13", "Q95I4");
    q95_callback_lines("d13");
    for (id = 0; id < Q95_ICONS; id++) {
        if (q95_icons_made[id] != NULL) {
            DestroyIcon(q95_icons_made[id]);
        }
    }
    for (index = 0; index < 4; index++) {
        DestroyWindow(owners[index]);
    }
    DestroyWindow(q95_ni_window);
    q95_pump(100);
}

/* ---- Q95APPB: application bars ------------------------------------------------------------- */

static Q95AppBar q95_appbar;
static HWND q95_bars[3];
static int q95_bar_in[3];
static const char *const q95_bar_names[3] = {"r1", "r2", "b1"};

static void q95_bar_callbacks(const char *tag)
{
    DWORD index;

    for (index = 0; index < q95_cb_count && index < 24; index++) {
        DWORD bar = q95_cb_message[index] - Q95_AB_CALLBACK;

        probe_start("abn");
        probe_str("c", tag);
        probe_str("b", bar < 3 ? q95_bar_names[bar] : "?");
        probe_u32("w", q95_cb_wparam[index]);
        probe_hex("l", q95_cb_lparam[index]);
        probe_end();
    }
    q95_cb_count = 0;
}

static void q95_work_line(const char *tag, RECT *work)
{
    SetRect(work, -1, -1, -1, -1);
    SystemParametersInfoA(SPI_GETWORKAREA, 0, work, 0);
    probe_start("wa");
    probe_str("c", tag);
    probe_rect("rc", work);
    probe_end();
}

static UINT q95_bar_call(const char *tag, DWORD message, int bar, UINT edge, RECT *rect)
{
    Q95AppBarData data;
    UINT answer;
    DWORD error;

    probe_zero(&data, sizeof(data));
    data.cbSize = sizeof(data);
    data.hWnd = bar >= 0 ? q95_bars[bar] : NULL;
    data.uCallbackMessage = Q95_AB_CALLBACK + (bar >= 0 ? (UINT) bar : 0);
    data.uEdge = edge;
    if (rect != NULL) {
        data.rc = *rect;
    }
    SetLastError(0x9595);
    answer = q95_appbar(message, &data);
    error = GetLastError();
    if (rect != NULL) {
        *rect = data.rc;
    }
    if (bar >= 0 && message == ABM_NEW && answer != 0) {
        q95_bar_in[bar] = 1;
    }
    if (bar >= 0 && message == ABM_REMOVE) {
        q95_bar_in[bar] = 0;
    }
    q95_pump(250);
    probe_start("ab");
    probe_str("c", tag);
    probe_str("b", bar >= 0 ? q95_bar_names[bar] : "-");
    probe_u32("m", message);
    probe_hex("r", answer);
    q95_error("err", error);
    probe_rect("rc", &data.rc);
    probe_end();
    q95_bar_callbacks(tag);
    return answer;
}

/* A bar asks for an edge, takes what it is given, and stands there. */
static void q95_bar_place(const char *tag, int bar, UINT edge, long left, long top, long right,
                          long bottom)
{
    RECT rect;

    SetRect(&rect, (int) left, (int) top, (int) right, (int) bottom);
    q95_bar_call(tag, ABM_QUERYPOS, bar, edge, &rect);
    q95_bar_call(tag, ABM_SETPOS, bar, edge, &rect);
    MoveWindow(q95_bars[bar], rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
               TRUE);
    ShowWindow(q95_bars[bar], SW_SHOWNOACTIVATE);
    q95_pump(250);
    q95_bar_callbacks(tag);
}

static void q95_bars_gone(const char *tag)
{
    int bar;

    for (bar = 0; bar < 3; bar++) {
        if (q95_bar_in[bar]) {
            q95_bar_call(tag, ABM_REMOVE, bar, ABE_RIGHT, NULL);
            ShowWindow(q95_bars[bar], SW_HIDE);
        }
    }
}

/*
 * Two bars at the right edge, then one at the bottom over the taskbar
 * (notify.c:137: other bars not stood aside for, PROVISIONAL): what QUERYPOS
 * and SETPOS give, the work area, who is told; then each removed, and the
 * work area and the taskbar as they were.
 */
static void q95_appbars(void)
{
    RECT work_found;
    RECT tray_found;
    RECT work;
    RECT tray;
    RECT rect;
    int bar;
    int restored;

    if (!q95_explorer_begin(1)) {
        return;
    }
    q95_appbar =
        q95_shell != NULL ? (Q95AppBar) GetProcAddress(q95_shell, "SHAppBarMessage") : NULL;
    if (q95_appbar == NULL) {
        probe_start("ab");
        probe_str("r", "missing");
        probe_end();
        return;
    }
    q95_register(Q95_NOTE_CLASS, q95_note_proc);
    for (bar = 0; bar < 3; bar++) {
        q95_bars[bar] = q95_window(Q95_NOTE_CLASS, q95_bar_names[bar],
                                   WS_EX_TOOLWINDOW | WS_EX_TOPMOST, WS_POPUP | WS_BORDER, 0, 0, 20,
                                   20, NULL);
        q95_name(q95_bars[bar], q95_bar_names[bar]);
        q95_bar_in[bar] = 0;
    }
    q95_cb_count = 0;
    q95_cb_base = q95_now();
    q95_case("pre");
    q95_work_line("pre", &work_found);
    q95_rect_of(q95_tray, &tray_found);
    SetRect(&rect, 0, 0, 0, 0);
    q95_bar_call("pre", ABM_GETTASKBARPOS, 0, 0, &rect);
    q95_bar_call("pre", ABM_GETSTATE, 0, 0, NULL);
    q95_case("new");
    for (bar = 0; bar < 3; bar++) {
        q95_bar_call("new", ABM_NEW, bar, bar < 2 ? ABE_RIGHT : ABE_BOTTOM, NULL);
    }
    q95_case("r1");
    q95_bar_place("r1", 0, ABE_RIGHT, 620, 0, 640, 480);
    q95_work_line("r1", &work);
    q95_case("r2");
    q95_bar_place("r2", 1, ABE_RIGHT, 620, 0, 640, 480);
    q95_work_line("r2", &work);
    q95_case("b1");
    q95_bar_place("b1", 2, ABE_BOTTOM, 0, 440, 640, 480);
    q95_work_line("b1", &work);
    q95_tray_lines("b1");
    probe_shot("Q95AB1", q95_tray_pid);
    if (!q95_late("rem1")) {
        q95_case("rem1");
        q95_bar_call("rem1", ABM_REMOVE, 0, ABE_RIGHT, NULL);
        ShowWindow(q95_bars[0], SW_HIDE);
        q95_pump(300);
        q95_bar_callbacks("rem1");
        q95_work_line("rem1", &work);
        SetRect(&rect, 620, 0, 640, 480);
        q95_bar_call("rem1", ABM_QUERYPOS, 1, ABE_RIGHT, &rect);
    }
    q95_case("rem");
    q95_bars_gone("rem");
    q95_pump(300);
    q95_work_line("end", &work);
    q95_rect_of(q95_tray, &tray);
    restored = EqualRect(&work, &work_found) && EqualRect(&tray, &tray_found);
    probe_start("restore");
    probe_rect("wa", &work);
    probe_rect("tr", &tray);
    probe_u32("restored", (DWORD) restored);
    probe_end();
    for (bar = 0; bar < 3; bar++) {
        DestroyWindow(q95_bars[bar]);
    }
    q95_pump(100);
}

/* ---- the entry ------------------------------------------------------------------------------- */

/* No mode word is a substring of another, so the order they are asked in does not matter. */
static const Q95Mode q95_modes[] = {
    {"/spi", "Q95SPI", q95_spi},
    {"/startup", "Q95STUP", q95_startup},
    {"/launch", "Q95LNCH", q95_launch},
    {"/press", "Q95PRES", q95_press},
    {"/minall", "Q95MALL", q95_minall},
    {"/undo", "Q95UNDO", q95_undo},
    {"/buttons", "Q95BTNS", q95_buttons},
    {"/tips", "Q95TIPS", q95_tips_found},
    {"/tip250", "Q95TIP25", q95_tips_fast},
    {"/tip900", "Q95TIP90", q95_tips_slow},
    {"/small", "Q95SMAL", q95_small},
    {"/cursor", "Q95CUR", q95_cursor},
    {"/curways", "Q95CURW", q95_curways},
    {"/zoomtime", "Q95ZOOMT", q95_zoom},
    {"/icons", "Q95ICON", q95_icons},
    {"/appbars", "Q95APPB", q95_appbars},
};

/* Whatever an entry still holds let go, the double-click time put back, and the verdict. */
static void q95_finish(void)
{
    if (q95_left_held) {
        q95_left(1);
    }
    if (q95_double_changed && q95_set_dblclk != NULL &&
        GetDoubleClickTime() != q95_double_found) {
        q95_set_dblclk(q95_double_found);
    }
    probe_env("end");
    probe_finish();
}

void w95t_entry(void)
{
    char depth[8];
    DWORD index;

    probe_no_fault_box();
    q95_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(Q95_KID)) {
        q95_child();
    }
    if (probe_has_argument("/peer")) {
        q95_peer();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q95_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q95_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q95_DEPTH, "1");
    for (index = 0; index < sizeof(q95_modes) / sizeof(q95_modes[0]); index++) {
        if (probe_has_argument(q95_modes[index].word)) {
            q95_id = q95_modes[index].id;
            q95_started = GetTickCount();
            q95_main_tid = GetCurrentThreadId();
            probe_begin(q95_id);
            q95_modes[index].run();
            q95_finish();
        }
    }
    ExitProcess(Q95_CODE | 0xEF);
}
