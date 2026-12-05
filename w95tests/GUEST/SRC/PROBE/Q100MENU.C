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
 * Menus by level, the third round: what Q96MENU2's entries (run 11) left
 * open, each part aimed at a rule our menus hold as PROVISIONAL or one run 11
 * showed to be wrong without showing what is right. Seven entries share this
 * program, each with its own trace:
 *
 *   Q100MENU (/mmain, also the default): whose thread and process the hidden
 *     system #32768 is, beside the desktop's, the hidden #32771's, Program
 *     Manager's and this program's, by GetWindowThreadProcessId and
 *     Toolhelp's process list (Q96MENU2 saw only "not this program's"); how
 *     small SetWindowPos and CreateWindowExA make a window of eleven styles,
 *     its WM_GETMINMAXINFO left to Windows, answered 1 by 1 (Q96MENU2's
 *     window e stayed 112 wide) or 200 by 150, with the size
 *     WM_WINDOWPOSCHANGING brought and the size it took back from
 *     DefWindowProcA; the last error LoadMenuIndirectA leaves for version 0
 *     and MENUEX templates of 72 bytes to 4.4 KB, in this program's data and
 *     ending on the last committed byte of a page, here and in a child
 *     (Q96RISK's children all read 0 after templates of 3.9 KB and more,
 *     Q82MEX's 72 and 360 bytes in its data kept the error).
 *   Q100MGRY (/mgray): Enter, a click and a resting pointer on a grayed popup
 *     item and on one with MF_DISABLED alone, Right on the latter, Enter on a
 *     grayed and on a disabled command (Q96MENU2: Right on a grayed popup
 *     item sends WM_INITMENUPOPUP and opens nothing); HiliteMenuItem on menus
 *     that are not the window's bar: a hidden popup of the bar, a free popup,
 *     another window's bar, and a shown level, TrackPopupMenuEx's and the
 *     bar's, with what the level shows and where the next key goes.
 *   Q100MLVL (/mlevel): the inherited left. Q96MENU3's level that fit on
 *     neither side went to x 0 and its child went right, which two rules
 *     explain; here a level that went left cleanly has a child that fits
 *     only on the right, and another one a child that fits on both sides,
 *     each with a fourth level under it. Then the pointer moved off every
 *     level: from a bar's level, from two levels, after a keyboard selection,
 *     and from TrackPopupMenuEx's one and two levels, each twice (Q96HOVX
 *     saw the bar item selected again once, by chance).
 *   Q100MHOV (/mhover): with Open's child shown and the pointer on Open, the
 *     pointer on Save, a sibling, for 50, 75, 100 and 150 ms and back onto
 *     Open, each twice: whether and when the child closes and opens again
 *     (Q96HOVX went back after 300 ms only, after Save's close was due).
 *   Q100MTHR (/mthread), with the programs that may leave a box: SC_KEYMENU
 *     sent to a focus child of the active window and to a child without the
 *     focus, and to a second thread's window which that thread made its
 *     active window while the first thread's stays in front; a second
 *     thread's TrackPopupMenuEx, its window never activated, while the first
 *     thread's bar menu is open, and the other way round, for two menu loops
 *     at once (Q96THRD's second loop opened only by activation, which ended
 *     the first).
 *   Q100MORD (/morder), in the very last block: the order of the hidden
 *     #32768 and #32771 in GetWindow's walk and EnumWindows at the start,
 *     after a bar menu, after Alt+Tab shows #32771 (Escape before Alt goes
 *     up, so nothing is switched), after a bar menu and Alt+Tab again, and
 *     after TrackPopupMenuEx (Q96MENU2 found #32768 first, Q92END #32771).
 *   Q100MFNT (/mfont), on a throwaway copy, since it changes the menu font
 *     for the whole system: the width cases and draw2 again under MS Sans
 *     Serif of 10 and of 12 points, set with SPI_SETNONCLIENTMETRICS, then
 *     the metrics found put back (Q96MENU2 measured 8 points only, so whether
 *     the pixels around a label and an owner-drawn item scale with the font
 *     is open).
 *
 * Window a (W95T_Q100M, WS_OVERLAPPEDWINDOW, 20,20 320x240) has Q82MENU's
 * File and Edit, and Draw with draw2 where the font entry needs it, so the
 * lines read as Q82MENU's and Q96MENU2's: menu handles in traced messages are
 * tokens (an mtok line names each), menu windows are pN (the system's own is
 * sys, Alt+Tab's sw), and pixels are CRCs only; no screenshot is taken.
 *
 * Lines of this probe's own, beside Q96MENU2's (bind, mtok, lvh, lv, lv2, im,
 * ir, hl, pc, pcr, end, endt, tpm, we, wd, wdi, wdx, mf, gw, ew, hid, hev,
 * hvx, clk, t2e, t2s, stuck, late, left, noloop, toolong):
 *   who    a window's thread and process, each as the first window listed
 *          with the same one, and the process's file name and thread count;
 *   met    the system's tracking and menu metrics;
 *   ms     a window of a style made 60 by 10: as made, and by SetWindowPos;
 *   ldt    a template loaded here: its size, the answer, the last error;
 *   ldk    the same in a child;  kid  the child's exit and marks;
 *   hil    HiliteMenuItem: the answer, the last error, item states;
 *   hst    each item's state;  fg  the foreground, active and focus windows;
 *   sw     the switch window as Alt+Tab showed it and after Escape;
 *   hb     a sample of the pointer on a sibling and back;
 *   t2a    the second thread's SetActiveWindow and what it saw after;
 *   t2t    the second thread's TrackPopupMenuEx answer and last error;
 *   spi    SPI_SETNONCLIENTMETRICS's answer;  mt  the menu metrics in a font;
 *   rest   whether the metrics read back as they were found.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

/* ---- identity, modes and times ------------------------------------------------- */

#define Q100_MAIN_ID "Q100MENU"
#define Q100_GRAY_ID "Q100MGRY"
#define Q100_LEVEL_ID "Q100MLVL"
#define Q100_HOVER_ID "Q100MHOV"
#define Q100_THREAD_ID "Q100MTHR"
#define Q100_ORDER_ID "Q100MORD"
#define Q100_FONT_ID "Q100MFNT"
/* Q100MENU's list line names it, but nothing tests it: no other word means Q100MENU. */
#define Q100_MAIN_WORD "/mmain"
#define Q100_GRAY_WORD "/mgray"
#define Q100_LEVEL_WORD "/mlevel"
#define Q100_HOVER_WORD "/mhover"
#define Q100_THREAD_WORD "/mthread"
#define Q100_ORDER_WORD "/morder"
#define Q100_FONT_WORD "/mfont"
#define Q100_KID_WORD "/q100kid"

#define Q100_MODE_MAIN 0
#define Q100_MODE_GRAY 1
#define Q100_MODE_LEVEL 2
#define Q100_MODE_HOVER 3
#define Q100_MODE_THREAD 4
#define Q100_MODE_ORDER 5
#define Q100_MODE_FONT 6

#define Q100_SENTINEL 0x6464

/* Past this, a phase is skipped with a "late" line: TSTRUN ends an entry at 60 s. */
#define Q100_LATE_MS 30000
#define Q100_STEP_MS 1500
#define Q100_LOOP_START_MS 1500
#define Q100_PHASE_MS 6000
#define Q100_SETTLE_MS 200
#define Q100_QUICK_MS 40
#define Q100_REPEAT_MS 1000
#define Q100_QUIT_MS 150

/* Armed only while a step waits: the loop dispatches it, so a wait is checked
 * again even when no idle comes. A pause or a quit ticks faster. */
#define Q100_POLL_TIMER 0x64
#define Q100_POLL_TICK_MS 250
#define Q100_POLL_FAST_MS 50

#define Q100_MENU_CLASS "#32768"
#define Q100_SWITCH_CLASS "#32771"
#define Q100_CLASS "W95T_Q100M"
#define Q100_CLASS_M "W95T_Q100E"
#define Q100_CLASS_B "W95T_Q100B"
#define Q100_ITEMS_MAX 48

/* ---- what Windows 95 has and the 1994 headers do not ----------------------------- */

#define Q100_MN_GETHMENU 0x01E1
#define Q100_TPM_RETURNCMD 0x0100
#define Q100_SPI_GETNONCLIENTMETRICS 0x0029
#define Q100_SPI_SETNONCLIENTMETRICS 0x002A
#define Q100_SPIF_SENDCHANGE 0x0002
#define Q100_SM_CXMENUCHECK 71
#define Q100_SM_CYMENUCHECK 72
#define Q100_MENUEX_POPUP 0x01
#define Q100_MENUEX_END 0x80
#define Q100_TH32CS_SNAPPROCESS 0x00000002UL

/* NONCLIENTMETRICSA, for the menu font. */
typedef struct Q100Metrics
{
    UINT cbSize;
    int iBorderWidth;
    int iScrollWidth;
    int iScrollHeight;
    int iCaptionWidth;
    int iCaptionHeight;
    LOGFONTA lfCaptionFont;
    int iSmCaptionWidth;
    int iSmCaptionHeight;
    LOGFONTA lfSmCaptionFont;
    int iMenuWidth;
    int iMenuHeight;
    LOGFONTA lfMenuFont;
    LOGFONTA lfStatusFont;
    LOGFONTA lfMessageFont;
} Q100Metrics;

/* PROCESSENTRY32 as Windows 95's KERNEL32 fills it. */
typedef struct Q100Process
{
    DWORD dwSize;
    DWORD cntUsage;
    DWORD th32ProcessID;
    DWORD th32DefaultHeapID;
    DWORD th32ModuleID;
    DWORD cntThreads;
    DWORD th32ParentProcessID;
    LONG pcPriClassBase;
    DWORD dwFlags;
    char szExeFile[MAX_PATH];
} Q100Process;

typedef BOOL(WINAPI *Q100ItemRect)(HWND window, HMENU menu, UINT item, RECT *rect);
typedef int(WINAPI *Q100FromPoint)(HWND window, HMENU menu, POINT point);
typedef BOOL(WINAPI *Q100Hilite)(HWND window, HMENU menu, UINT item, UINT flags);
typedef HMENU(WINAPI *Q100Indirect)(const void *data);
typedef BOOL(WINAPI *Q100TrackEx)(HMENU menu, UINT flags, int x, int y, HWND window,
                                  TPMPARAMS *params);
typedef LRESULT(WINAPI *Q100Smto)(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
                                  UINT flags, UINT timeout, LPDWORD result);
typedef HANDLE(WINAPI *Q100Snapshot)(DWORD flags, DWORD process);
typedef BOOL(WINAPI *Q100ProcessWalk)(HANDLE snapshot, Q100Process *entry);
typedef DWORD(WINAPI *Q100Clock)(void);

/* ---- the calls taken by name, as Q96MENU2 takes them ----------------------------- */

typedef struct Q100Bind
{
    const char *dll;
    const char *name;
    FARPROC proc;
} Q100Bind;

#define Q100_B_RECT 0
#define Q100_B_POINT 1
#define Q100_B_HILITE 2
#define Q100_B_INDIRECT 3
#define Q100_B_TRACKEX 4
#define Q100_B_SMTO 5
#define Q100_B_SNAPSHOT 6
#define Q100_B_PFIRST 7
#define Q100_B_PNEXT 8
#define Q100_BINDS 9

static Q100Bind q100_binds[Q100_BINDS] = {
    {"USER32.DLL", "GetMenuItemRect", NULL},
    {"USER32.DLL", "MenuItemFromPoint", NULL},
    {"USER32.DLL", "HiliteMenuItem", NULL},
    {"USER32.DLL", "LoadMenuIndirectA", NULL},
    {"USER32.DLL", "TrackPopupMenuEx", NULL},
    {"USER32.DLL", "SendMessageTimeoutA", NULL},
    {"KERNEL32.DLL", "CreateToolhelp32Snapshot", NULL},
    {"KERNEL32.DLL", "Process32First", NULL},
    {"KERNEL32.DLL", "Process32Next", NULL},
};

#define q100_item_rect ((Q100ItemRect) q100_binds[Q100_B_RECT].proc)
#define q100_from_point ((Q100FromPoint) q100_binds[Q100_B_POINT].proc)
#define q100_hilite ((Q100Hilite) q100_binds[Q100_B_HILITE].proc)
#define q100_indirect ((Q100Indirect) q100_binds[Q100_B_INDIRECT].proc)
#define q100_track_ex ((Q100TrackEx) q100_binds[Q100_B_TRACKEX].proc)
#define q100_smto ((Q100Smto) q100_binds[Q100_B_SMTO].proc)
#define q100_snapshot ((Q100Snapshot) q100_binds[Q100_B_SNAPSHOT].proc)
#define q100_process_first ((Q100ProcessWalk) q100_binds[Q100_B_PFIRST].proc)
#define q100_process_next ((Q100ProcessWalk) q100_binds[Q100_B_PNEXT].proc)

/* ---- the menus, by index; a token names one in a traced message ------------------ */

#define M_BAR 1
#define M_FILE 2
#define M_OPEN 3
#define M_MORE 4
#define M_EDIT 5
#define M_T1 6
#define M_T2 7
#define M_T3 8
#define M_SYS 9
#define M_GA 10
#define M_CASE 11
#define M_DRAW 12
#define M_DRAW2 13
#define M_LV1 14
#define M_LV2 15
#define M_LV3 16
#define M_LV4 17
#define M_LW1 18
#define M_LW2 19
#define M_LW3 20
#define M_LW4 21
#define M_FREE 22
#define M_EBAR 23
#define M_GBAR 24
#define M_GO 25
#define M_RUN 26
#define M_GS1 27
#define M_GS2 28
#define M_GS3 29
#define Q100_MENUS 30

#define Q100_MENU_TOKEN(index) (0x00A00001UL | ((DWORD) (index) << 8))
#define Q100_MENU_OTHER 0x00A0FF01UL
#define Q100_POPUP_TOKEN(slot) (0x00B00001UL | ((DWORD) (slot) << 8))
#define Q100_POPUP_OTHER 0x00B0FF01UL

static const char *const q100_menu_names[Q100_MENUS] = {
    "none", "bar", "file", "open", "more", "edit", "t1",   "t2",  "t3",
    "sys",  "ga",  "case", "draw", "draw2", "lv1", "lv2",  "lv3", "lv4",
    "lw1",  "lw2", "lw3",  "lw4",  "free", "ebar", "gbar", "go",  "run",
    "gs1",  "gs2", "gs3",
};

static HMENU q100_menus[Q100_MENUS];

/* ---- the scripts --------------------------------------------------------------- */

#define Q100_OP_END 0
#define Q100_OP_WAIT 1
#define Q100_OP_DUMP 2
#define Q100_OP_KEY 3
#define Q100_OP_PC 4
#define Q100_OP_GO 5
#define Q100_OP_WIDTH 6
#define Q100_OP_WAITHL 7
#define Q100_OP_PAUSE 8
#define Q100_OP_QUIT 9
#define Q100_OP_WALK 10
#define Q100_OP_GO2 11
#define Q100_OP_WAIT2 12
#define Q100_OP_STOP2 13
#define Q100_OP_WAIT2END 14
#define Q100_OP_CLICK 15
#define Q100_OP_MOVE 16
#define Q100_OP_OUT 17
#define Q100_OP_HILITE 18
#define Q100_OP_STATES 19

typedef struct Q100Step
{
    BYTE op;
    BYTE a;
    BYTE b;
    BYTE c;
} Q100Step;

/*
 * S_WAIT counts this thread's shown menu windows; S_PAUSE is in tens of ms;
 * S_CLICK, S_MOVE and S_HILITE name a menu, an item and a level (or a flag);
 * S_OUT puts the pointer on a point of a's client that no level covers.
 */
#define S_END {Q100_OP_END, 0, 0, 0}
#define S_WAIT(levels) {Q100_OP_WAIT, levels, 0, 0}
#define S_DUMP(m1, m2, m3) {Q100_OP_DUMP, m1, m2, m3}
#define S_KEY(vk) {Q100_OP_KEY, vk, 0, 0}
#define S_PC {Q100_OP_PC, 0, 0, 0}
#define S_GO {Q100_OP_GO, 0, 0, 0}
#define S_WIDTH(level) {Q100_OP_WIDTH, level, 0, 0}
#define S_WAITHL(menu, item) {Q100_OP_WAITHL, menu, item, 0}
#define S_PAUSE(tens) {Q100_OP_PAUSE, tens, 0, 0}
#define S_QUIT {Q100_OP_QUIT, 0, 0, 0}
#define S_WALK {Q100_OP_WALK, 0, 0, 0}
#define S_GO2(how) {Q100_OP_GO2, how, 0, 0}
#define S_WAIT2 {Q100_OP_WAIT2, 0, 0, 0}
#define S_STOP2 {Q100_OP_STOP2, 0, 0, 0}
#define S_WAIT2END {Q100_OP_WAIT2END, 0, 0, 0}
#define S_CLICK(menu, item, level) {Q100_OP_CLICK, menu, item, level}
#define S_MOVE(menu, item, level) {Q100_OP_MOVE, menu, item, level}
#define S_OUT(which) {Q100_OP_OUT, which, 0, 0}
#define S_HILITE(menu, item, on) {Q100_OP_HILITE, menu, item, on}
#define S_STATES(menu) {Q100_OP_STATES, menu, 0, 0}

/* ---- state ------------------------------------------------------------------------ */

static const char *q100_id = Q100_MAIN_ID;
static int q100_mode;
static DWORD q100_started;
static HINSTANCE q100_instance;
static HWND q100_a;
static HWND q100_e;
static HWND q100_b;
static HWND q100_c;
static HWND q100_d;
static DWORD q100_main_tid;

/* The system's own #32768, hidden when no menu is open, and Alt+Tab's #32771. */
static HWND q100_system;
static HWND q100_switch;

/* Every #32768 window seen, named pN in the order first seen; a handle seen
 * again after its window went names a new one. */
#define Q100_POPUPS 64
static HWND q100_popup_hwnd[Q100_POPUPS];
static BYTE q100_popup_alive[Q100_POPUPS];
static BYTE q100_popup_mute[Q100_POPUPS];
static char q100_popup_name[Q100_POPUPS][4];
static DWORD q100_popup_count;

/* One enumeration: the #32768 windows and a, front to back; the shown menu
 * windows of this thread, which are its levels, and of every thread. */
#define Q100_SEEN 32
static HWND q100_seen[Q100_SEEN];
static BYTE q100_seen_menu[Q100_SEEN];
static DWORD q100_seen_count;
static HWND q100_visible_list[Q100_SEEN];
static DWORD q100_visible;
static DWORD q100_visible_all;

/* The phase and its script. */
static const char *q100_phase_name = "start";
static const Q100Step *q100_script;
static DWORD q100_step;
static DWORD q100_step_since;
static DWORD q100_step_ms;
static int q100_aborted;
static DWORD q100_abort_tick;
static DWORD q100_abort_rounds;
static DWORD q100_dumps;
static DWORD q100_dumped;
static DWORD q100_phase_start;
static DWORD q100_quit_tick;
static int q100_trace_on = 1;
static int q100_trace_idle = 1;
static int q100_poll_on = 1;
static int q100_poll_armed;
static int q100_first_idle;
static DWORD q100_named;
static char q100_tag[24];

/* What the window procedure saw. */
static DWORD q100_enters;
static DWORD q100_exits;
static DWORD q100_exit_tick;
static DWORD q100_idles;
static DWORD q100_command;
static DWORD q100_commands;

/* ---- the screen as a DIB, for CRCs and ink ------------------------------------------ */

static HBITMAP q100_section;
static HDC q100_memory;
static BYTE *q100_bits;
static DWORD q100_stride;
static long q100_width;
static long q100_height;

/* ---- small helpers ------------------------------------------------------------------- */

static void q100_arm(void)
{
    SetLastError(Q100_SENTINEL);
}

static void q100_err(const char *key, DWORD error)
{
    if (error == Q100_SENTINEL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

static void q100_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

static int q100_too_late(const char *phase)
{
    if (GetTickCount() - q100_started < Q100_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static DWORD q100_cat(char *text, DWORD length, DWORD cap, const char *more)
{
    DWORD index;

    for (index = 0; more[index] != '\0' && length + 1 < cap; index++) {
        text[length] = more[index];
        length++;
    }
    text[length] = '\0';
    return length;
}

static DWORD q100_cat_u32(char *text, DWORD length, DWORD cap, DWORD value)
{
    char digits[11];
    DWORD count = 0;

    do {
        digits[count] = (char) ('0' + value % 10);
        value /= 10;
        count++;
    } while (value != 0 && count < 10);
    while (count > 0 && length + 1 < cap) {
        count--;
        text[length] = digits[count];
        length++;
    }
    text[length] = '\0';
    return length;
}

static DWORD q100_cat_s32(char *text, DWORD length, DWORD cap, long value)
{
    if (value < 0) {
        length = q100_cat(text, length, cap, "-");
        return q100_cat_u32(text, length, cap, (DWORD) 0 - (DWORD) value);
    }
    return q100_cat_u32(text, length, cap, (DWORD) value);
}

/* Upper-case hex without leading zeros, as probe_argument_hex() reads it back. */
static DWORD q100_cat_hex(char *text, DWORD length, DWORD cap, DWORD value)
{
    static const char table[] = "0123456789ABCDEF";
    char digits[8];
    DWORD count = 0;

    do {
        digits[count] = table[value & 0xF];
        value >>= 4;
        count++;
    } while (value != 0 && count < 8);
    while (count > 0 && length + 1 < cap) {
        count--;
        text[length] = digits[count];
        length++;
    }
    text[length] = '\0';
    return length;
}

static void q100_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
}

static void q100_pump_quiet(DWORD ms)
{
    probe_quiet++;
    q100_pump(ms);
    probe_quiet--;
}

static void q100_bind(int quiet)
{
    DWORD index;
    DWORD found = 0;

    for (index = 0; index < Q100_BINDS; index++) {
        HMODULE module = GetModuleHandleA(q100_binds[index].dll);

        q100_binds[index].proc =
            module != NULL ? GetProcAddress(module, q100_binds[index].name) : NULL;
        if (q100_binds[index].proc != NULL) {
            found++;
        }
    }
    if (quiet) {
        return;
    }
    probe_start("bind");
    probe_u32("n", found);
    probe_u32("miss", Q100_BINDS - found);
    probe_end();
    for (index = 0; index < Q100_BINDS; index++) {
        if (q100_binds[index].proc == NULL) {
            q100_missing("bind", q100_binds[index].name);
        }
    }
}

/* ---- the clock: timeGetTime where WINMM has it, else GetTickCount ---------------------- */

static Q100Clock q100_clock;

static DWORD q100_now(void)
{
    return q100_clock != NULL ? q100_clock() : GetTickCount();
}

/* Taken by name from a WINMM loaded for it, so a system without one still runs the probe. */
static void q100_clock_bind(void)
{
    HMODULE winmm = LoadLibraryA("WINMM.DLL");

    q100_clock = winmm != NULL ? (Q100Clock) GetProcAddress(winmm, "timeGetTime") : NULL;
}

/* ---- names and tokens ----------------------------------------------------------------- */

static int q100_menu_index(HMENU menu)
{
    int index;

    if (menu == NULL) {
        return 0;
    }
    for (index = 1; index < Q100_MENUS; index++) {
        if (q100_menus[index] == menu) {
            return index;
        }
    }
    return -1;
}

static DWORD q100_menu_token(HMENU menu)
{
    int index = q100_menu_index(menu);

    if (index == 0) {
        return 0;
    }
    return index > 0 ? Q100_MENU_TOKEN(index) : Q100_MENU_OTHER;
}

static const char *q100_menu_name(HMENU menu)
{
    int index = q100_menu_index(menu);

    if (index == 0) {
        return "null";
    }
    return index > 0 ? q100_menu_names[index] : "other";
}

/* A menu handle some call answered: 0, one of the probe's by name, another menu, or none. */
static const char *q100_menu_answer(DWORD answer)
{
    if (answer == 0) {
        return "0";
    }
    if (q100_menu_index((HMENU) answer) > 0) {
        return q100_menu_name((HMENU) answer);
    }
    return IsMenu((HMENU) answer) ? "set" : "bad";
}

static int q100_popup_find(HWND window)
{
    DWORD slot;

    for (slot = 0; slot < q100_popup_count; slot++) {
        if (q100_popup_alive[slot] && q100_popup_hwnd[slot] == window) {
            return (int) slot;
        }
    }
    return -1;
}

static const char *q100_wname(HWND window)
{
    int slot;

    if (window == NULL) {
        return "null";
    }
    if (window == q100_a) {
        return "a";
    }
    if (window == q100_e) {
        return "e";
    }
    if (window == q100_b) {
        return "b";
    }
    if (window == q100_c) {
        return "c";
    }
    if (window == q100_d) {
        return "d";
    }
    if (window == q100_system) {
        return "sys";
    }
    if (window == q100_switch) {
        return "sw";
    }
    if (window == GetDesktopWindow()) {
        return "desk";
    }
    slot = q100_popup_find(window);
    return slot >= 0 ? q100_popup_name[slot] : "other";
}

/* A window in a traced message: a menu window's token, or a itself, which the trace names. */
static DWORD q100_window_token(HWND window)
{
    int slot;

    if (window == NULL || window == q100_a) {
        return (DWORD) window;
    }
    slot = q100_popup_find(window);
    return slot >= 0 ? Q100_POPUP_TOKEN(slot) : Q100_POPUP_OTHER;
}

static const char *q100_thread_of(HWND window)
{
    DWORD pid = 0;
    DWORD tid = GetWindowThreadProcessId(window, &pid);

    if (tid == GetCurrentThreadId()) {
        return "own";
    }
    return pid == GetCurrentProcessId() ? "proc" : "other";
}

static int q100_is_class(HWND window, const char *wanted)
{
    char name[16];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, wanted) == 0;
}

static int q100_is_menu_window(HWND window)
{
    return q100_is_class(window, Q100_MENU_CLASS);
}

static void q100_names(void)
{
    DWORD slot;

    for (slot = 0; slot < Q100_POPUPS; slot++) {
        DWORD length = q100_cat(q100_popup_name[slot], 0, sizeof(q100_popup_name[slot]), "p");

        q100_cat_u32(q100_popup_name[slot], length, sizeof(q100_popup_name[slot]), slot);
    }
}

static void q100_tokens(void)
{
    int index;

    for (index = 1; index < Q100_MENUS; index++) {
        if (q100_menus[index] != NULL) {
            probe_start("mtok");
            probe_hex("v", Q100_MENU_TOKEN(index));
            probe_str("n", q100_menu_names[index]);
            probe_end();
        }
    }
}

/* ---- the #32768 windows ---------------------------------------------------------------- */

typedef struct Q100Count
{
    DWORD thread;
    DWORD count;
} Q100Count;

static BOOL CALLBACK q100_count_one(HWND window, LPARAM parameter)
{
    Q100Count *count = (Q100Count *) parameter;

    if (IsWindowVisible(window) && q100_is_menu_window(window) &&
        (count->thread == 0 || GetWindowThreadProcessId(window, NULL) == count->thread)) {
        count->count++;
    }
    return TRUE;
}

/* Shown menu windows of every thread; any thread may ask, since nothing is sent. */
static DWORD q100_count_all(void)
{
    Q100Count count;

    count.thread = 0;
    count.count = 0;
    EnumWindows(q100_count_one, (LPARAM) &count);
    return count.count;
}

/* Shown menu windows of the calling thread: its menu's levels. */
static DWORD q100_count_own(void)
{
    Q100Count count;

    count.thread = GetCurrentThreadId();
    count.count = 0;
    EnumWindows(q100_count_one, (LPARAM) &count);
    return count.count;
}

static BOOL CALLBACK q100_seen_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q100_seen_count >= Q100_SEEN) {
        return FALSE;
    }
    if (window == q100_a) {
        q100_seen[q100_seen_count] = window;
        q100_seen_menu[q100_seen_count] = 0;
        q100_seen_count++;
    } else if (q100_is_menu_window(window)) {
        q100_seen[q100_seen_count] = window;
        q100_seen_menu[q100_seen_count] = 1;
        q100_seen_count++;
    }
    return TRUE;
}

/* The main thread's view: every menu window front to back, named, and the shown ones. */
static void q100_refresh(void)
{
    DWORD self = GetCurrentThreadId();
    DWORD index;
    DWORD slot;

    q100_seen_count = 0;
    EnumWindows(q100_seen_one, 0);
    for (slot = 0; slot < q100_popup_count; slot++) {
        int still = 0;

        for (index = 0; index < q100_seen_count; index++) {
            if (q100_seen_menu[index] && q100_seen[index] == q100_popup_hwnd[slot]) {
                still = 1;
            }
        }
        if (!still) {
            q100_popup_alive[slot] = 0;
        }
    }
    for (index = 0; index < q100_seen_count; index++) {
        if (q100_seen_menu[index] && q100_popup_find(q100_seen[index]) < 0 &&
            q100_popup_count < Q100_POPUPS) {
            q100_popup_hwnd[q100_popup_count] = q100_seen[index];
            q100_popup_alive[q100_popup_count] = 1;
            q100_popup_mute[q100_popup_count] = 0;
            q100_popup_count++;
        }
    }
    q100_visible = 0;
    q100_visible_all = 0;
    for (index = 0; index < q100_seen_count; index++) {
        if (q100_seen_menu[index] && IsWindowVisible(q100_seen[index])) {
            q100_visible_all++;
            if (GetWindowThreadProcessId(q100_seen[index], NULL) == self) {
                q100_visible_list[q100_visible] = q100_seen[index];
                q100_visible++;
            }
        }
    }
}

/* Level 1 is this thread's shown menu window furthest back. */
static HWND q100_level_window(DWORD level)
{
    if (level < 1 || level > q100_visible) {
        return NULL;
    }
    return q100_visible_list[q100_visible - level];
}

/* MN_GETHMENU, bounded in time for a window of another thread. */
static int q100_ask_menu(HWND window, DWORD *answer)
{
    *answer = 0;
    if (q100_smto != NULL) {
        return q100_smto(window, Q100_MN_GETHMENU, 0, 0, SMTO_ABORTIFHUNG, 250, answer) != 0;
    }
    if (GetWindowThreadProcessId(window, NULL) == GetCurrentThreadId()) {
        *answer = (DWORD) SendMessageA(window, Q100_MN_GETHMENU, 0, 0);
        return 1;
    }
    return 0;
}

static void q100_lv_lines(const char *tag, HWND window, DWORD rank)
{
    RECT rect;
    DWORD style = (DWORD) GetWindowLongA(window, GWL_STYLE);
    DWORD ex = (DWORD) GetWindowLongA(window, GWL_EXSTYLE);
    DWORD class_style = (DWORD) GetClassLongA(window, GCL_STYLE);
    HWND owner = GetWindow(window, GW_OWNER);
    const char *relation = q100_thread_of(window);
    int visible = IsWindowVisible(window) != 0;
    DWORD answer;
    int asked = -1;
    int slot = q100_popup_find(window);

    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    /*
     * Only a showing menu window holds a menu to answer with: a hidden one is
     * asked by the hid lines alone, and one that once failed to answer is not
     * asked again, since each try may cost the whole timeout.
     */
    if (visible && (slot < 0 || !q100_popup_mute[slot])) {
        asked = q100_ask_menu(window, &answer);
        if (!asked && slot >= 0) {
            q100_popup_mute[slot] = 1;
        }
    }
    probe_start("lv");
    probe_str("f", tag);
    probe_str("w", q100_wname(window));
    probe_u32("z", rank);
    probe_u32("v", (DWORD) visible);
    probe_rect("rc", &rect);
    if (asked < 0) {
        probe_str("hm", visible ? "mute" : "-");
    } else {
        probe_str("hm", asked ? q100_menu_answer(answer) : "fail");
    }
    probe_end();
    probe_start("lv2");
    probe_str("f", tag);
    probe_str("w", q100_wname(window));
    probe_hex("st", style);
    probe_hex("ex", ex);
    probe_str("own", q100_wname(owner));
    probe_str("th", relation);
    probe_hex("cs", class_style);
    probe_end();
}

/* Up to three items' states as four hex digits each, "0080,0610,0000". */
static void q100_states_text(HMENU menu, int first, char *text, DWORD cap)
{
    static const char table[] = "0123456789ABCDEF";
    int count = GetMenuItemCount(menu);
    DWORD length = 0;
    int item;

    text[0] = '\0';
    for (item = first; item < first + 3 && item < count; item++) {
        DWORD state = GetMenuState(menu, (UINT) item, MF_BYPOSITION);
        int shift;

        if (item > first) {
            length = q100_cat(text, length, cap, ",");
        }
        for (shift = 12; shift >= 0 && length + 1 < cap; shift -= 4) {
            text[length] = table[(state >> shift) & 0xF];
            length++;
        }
        text[length] = '\0';
    }
    if (text[0] == '\0') {
        q100_cat(text, 0, cap, "-");
    }
}

/* Each item's state, first to sixth, whatever was dumped before. */
static void q100_states_line(const char *tag, int index)
{
    char first[24];
    char second[24];
    HMENU menu = q100_menus[index];

    q100_states_text(menu, 0, first, sizeof(first));
    q100_states_text(menu, 3, second, sizeof(second));
    probe_start("hst");
    probe_str("f", tag);
    probe_str("m", q100_menu_names[index]);
    probe_s32("n", (long) GetMenuItemCount(menu));
    probe_str("s", first);
    probe_str("t", second);
    probe_end();
}

static void q100_items(const char *tag, int index)
{
    HMENU menu = q100_menus[index];
    int count = GetMenuItemCount(menu);
    int item;

    if (q100_dumped & (1UL << index)) {
        long lit = -1;

        for (item = 0; item < count && item < Q100_ITEMS_MAX; item++) {
            if (GetMenuState(menu, (UINT) item, MF_BYPOSITION) & MF_HILITE) {
                lit = item;
                break;
            }
        }
        probe_start("hl");
        probe_str("f", tag);
        probe_str("m", q100_menu_names[index]);
        probe_s32("i", lit);
        probe_end();
        return;
    }
    q100_dumped |= 1UL << index;
    probe_start("im");
    probe_str("f", tag);
    probe_str("m", q100_menu_names[index]);
    probe_s32("n", (long) count);
    probe_end();
    if (q100_item_rect == NULL) {
        q100_missing("ir", "GetMenuItemRect");
        return;
    }
    for (item = 0; item < count && item < Q100_ITEMS_MAX; item++) {
        RECT rect;
        BOOL result;
        long hit = -2;
        UINT state;

        probe_zero(&rect, sizeof(rect));
        result = q100_item_rect(q100_a, menu, (UINT) item, &rect);
        if (result && q100_from_point != NULL) {
            POINT point;

            point.x = (rect.left + rect.right) / 2;
            point.y = (rect.top + rect.bottom) / 2;
            hit = (long) q100_from_point(q100_a, menu, point);
        }
        state = GetMenuState(menu, (UINT) item, MF_BYPOSITION);
        probe_start("ir");
        probe_str("f", tag);
        probe_str("m", q100_menu_names[index]);
        probe_s32("i", (long) item);
        probe_u32("r", (DWORD) result);
        probe_rect("rc", &rect);
        probe_s32("hit", hit);
        probe_hex("st", state);
        probe_end();
    }
}

/* Every menu window, front to back, then the items of up to three menus. */
static void q100_dump(const char *tag, const BYTE *menus)
{
    DWORD index;
    long rank_a = -1;
    DWORD count = 0;

    q100_refresh();
    for (index = 0; index < q100_seen_count; index++) {
        if (q100_seen_menu[index]) {
            count++;
        } else {
            rank_a = (long) index;
        }
    }
    probe_start("lvh");
    probe_str("f", tag);
    probe_u32("n", count);
    probe_u32("v", q100_visible_all);
    probe_s32("za", rank_a);
    probe_end();
    for (index = 0; index < q100_seen_count; index++) {
        if (q100_seen_menu[index]) {
            q100_lv_lines(tag, q100_seen[index], index);
        }
    }
    for (index = 0; menus != NULL && index < 3; index++) {
        if (menus[index] != 0) {
            q100_items(tag, menus[index]);
        }
    }
}

static void q100_dump_none(const char *tag)
{
    q100_dump(tag, NULL);
}

static void q100_make_tag(void)
{
    DWORD length = 0;

    q100_dumps++;
    length = q100_cat(q100_tag, length, sizeof(q100_tag), q100_phase_name);
    length = q100_cat(q100_tag, length, sizeof(q100_tag), ".");
    q100_cat_u32(q100_tag, length, sizeof(q100_tag), q100_dumps);
}

/* ---- pixels: the screen once, then CRCs and ink of parts of it ------------------------- */

static int q100_capture(void)
{
    HDC screen = GetDC(NULL);
    BITMAPINFO info;
    void *bits = NULL;

    if (q100_section == NULL) {
        q100_width = GetSystemMetrics(SM_CXSCREEN);
        q100_height = GetSystemMetrics(SM_CYSCREEN);
        q100_stride = ((DWORD) q100_width * 3 + 3) & ~3UL;
        probe_zero(&info, sizeof(info));
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = q100_width;
        info.bmiHeader.biHeight = q100_height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 24;
        info.bmiHeader.biCompression = BI_RGB;
        q100_section = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
        q100_memory = CreateCompatibleDC(screen);
        q100_bits = (BYTE *) bits;
        if (q100_section != NULL && q100_memory != NULL) {
            SelectObject(q100_memory, q100_section);
        }
    }
    if (q100_section == NULL || q100_memory == NULL || q100_bits == NULL) {
        ReleaseDC(NULL, screen);
        return 0;
    }
    BitBlt(q100_memory, 0, 0, (int) q100_width, (int) q100_height, screen, 0, 0, SRCCOPY);
    GdiFlush();
    ReleaseDC(NULL, screen);
    return 1;
}

static void q100_clip(const RECT *area, RECT *rect)
{
    rect->left = area->left < 0 ? 0 : area->left;
    rect->top = area->top < 0 ? 0 : area->top;
    rect->right = area->right > q100_width ? q100_width : area->right;
    rect->bottom = area->bottom > q100_height ? q100_height : area->bottom;
}

/* Rows top to bottom, each pixel as B,G,R, as PROBESH counts a window. */
static DWORD q100_crc_rect(const RECT *area)
{
    RECT rect;
    DWORD crc = 0;
    long y;

    q100_clip(area, &rect);
    for (y = rect.top; y < rect.bottom && rect.right > rect.left; y++) {
        const BYTE *row =
            q100_bits + (DWORD) (q100_height - 1 - y) * q100_stride + (DWORD) rect.left * 3;

        crc = probe_crc32(crc, row, (DWORD) (rect.right - rect.left) * 3);
    }
    return crc;
}

/* Each of this thread's shown levels as a CRC. */
static void q100_pc_lines(const char *name)
{
    DWORD level;

    q100_refresh();
    if (!q100_capture()) {
        return;
    }
    for (level = 1; level <= q100_visible; level++) {
        HWND window = q100_level_window(level);
        RECT rect;

        probe_zero(&rect, sizeof(rect));
        GetWindowRect(window, &rect);
        probe_start("pc");
        probe_str("f", name);
        probe_u32("l", level);
        probe_str("w", q100_wname(window));
        probe_rect("rc", &rect);
        probe_hex("crc", q100_crc_rect(&rect));
        probe_end();
    }
}

/*
 * The columns of @p area holding anything but the menu's colour, as runs from
 * the area's left ("3-9,21-50": four empty columns end a run; at most four
 * runs), and the first and last such rows. A label, its tab part, a check and
 * an arrow each make a run of their own. Reads what q100_capture() took.
 */
static void q100_ink(const RECT *area, char *runs, DWORD cap, long *top, long *bottom)
{
    DWORD colour = GetSysColor(COLOR_MENU);
    BYTE blue = (BYTE) (colour >> 16);
    BYTE green = (BYTE) (colour >> 8);
    BYTE red = (BYTE) colour;
    RECT rect;
    long x;
    long start = -1;
    long last = -1;
    DWORD length = 0;
    DWORD made = 0;

    q100_clip(area, &rect);
    *top = -1;
    *bottom = -1;
    runs[0] = '\0';
    for (x = rect.left; x <= rect.right; x++) {
        int inked = 0;
        long y;

        for (y = rect.top; y < rect.bottom && x < rect.right; y++) {
            const BYTE *pixel =
                q100_bits + (DWORD) (q100_height - 1 - y) * q100_stride + (DWORD) x * 3;

            if (pixel[0] != blue || pixel[1] != green || pixel[2] != red) {
                long row = y - area->top;

                inked = 1;
                if (*top < 0 || row < *top) {
                    *top = row;
                }
                if (row > *bottom) {
                    *bottom = row;
                }
            }
        }
        if (inked && start < 0) {
            start = x;
        } else if (start >= 0 && (x == rect.right || (inked && x - last > 4))) {
            if (made < 4) {
                if (made > 0) {
                    length = q100_cat(runs, length, cap, ",");
                }
                length = q100_cat_s32(runs, length, cap, start - area->left);
                length = q100_cat(runs, length, cap, "-");
                length = q100_cat_s32(runs, length, cap, last - area->left);
            }
            made++;
            start = inked ? x : -1;
        }
        if (inked) {
            last = x;
        }
    }
    if (runs[0] == '\0') {
        q100_cat(runs, 0, cap, "none");
    }
}

static void q100_release_capture(void)
{
    if (q100_memory != NULL) {
        DeleteDC(q100_memory);
        q100_memory = NULL;
    }
    if (q100_section != NULL) {
        DeleteObject(q100_section);
        q100_section = NULL;
    }
}

/* Each item of a window's bar as a CRC, with its state: HiliteMenuItem's drawing. */
static void q100_bar_crc(const char *tag, HWND window, int index)
{
    HMENU bar = q100_menus[index];
    int count = GetMenuItemCount(bar);
    int item;

    if (q100_item_rect == NULL || window == NULL || !q100_capture()) {
        return;
    }
    for (item = 0; item < count && item < 8; item++) {
        RECT rect;

        probe_zero(&rect, sizeof(rect));
        if (!q100_item_rect(window, bar, (UINT) item, &rect)) {
            continue;
        }
        probe_start("pcr");
        probe_str("f", tag);
        probe_str("w", q100_wname(window));
        probe_u32("i", (DWORD) item);
        probe_rect("rc", &rect);
        probe_hex("crc", q100_crc_rect(&rect));
        probe_hex("st", GetMenuState(bar, (UINT) item, MF_BYPOSITION));
        probe_end();
    }
}

/* ---- where an item is --------------------------------------------------------------------- */

/*
 * An item's place on the screen. A bar's items come back from GetMenuItemRect
 * in screen coordinates; a popup's in its own client coordinates offset by
 * the client origin of the window passed (82:47-50), so they are moved onto
 * the level's own client origin.
 */
static int q100_item_screen(int index, DWORD level, int item, RECT *out)
{
    HMENU menu = q100_menus[index];
    HWND window = NULL;
    RECT rect;
    POINT owner;
    POINT inside;

    probe_zero(&rect, sizeof(rect));
    if (q100_item_rect == NULL || !q100_item_rect(q100_a, menu, (UINT) item, &rect)) {
        return 0;
    }
    if (index == M_BAR) {
        *out = rect;
        return 1;
    }
    q100_refresh();
    window = q100_level_window(level);
    if (window == NULL) {
        return 0;
    }
    owner.x = 0;
    owner.y = 0;
    inside.x = 0;
    inside.y = 0;
    ClientToScreen(q100_a, &owner);
    ClientToScreen(window, &inside);
    out->left = rect.left - owner.x + inside.x;
    out->top = rect.top - owner.y + inside.y;
    out->right = rect.right - owner.x + inside.x;
    out->bottom = rect.bottom - owner.y + inside.y;
    return 1;
}

/* An item's middle; without GetMenuItemRect, equal rows inside the level's window. */
static int q100_item_point(int index, int item, DWORD level, POINT *point)
{
    RECT rect;
    RECT frame;
    HWND window;
    int count;
    long row;

    if (q100_item_screen(index, level, item, &rect)) {
        point->x = (rect.left + rect.right) / 2;
        point->y = (rect.top + rect.bottom) / 2;
        return 1;
    }
    if (index == M_BAR) {
        GetWindowRect(q100_a, &rect);
        point->x = rect.left + 16 + 40 * item;
        point->y = rect.top + 31;
        return 1;
    }
    q100_refresh();
    window = q100_level_window(level);
    count = GetMenuItemCount(q100_menus[index]);
    if (window == NULL || count <= 0) {
        return 0;
    }
    GetWindowRect(window, &frame);
    row = (frame.bottom - frame.top - 6) / count;
    point->x = (frame.left + frame.right) / 2;
    point->y = frame.top + 3 + row * item + row / 2;
    return 1;
}

/* A click only where this process's window or a menu window is. */
static int q100_click_at(long x, long y)
{
    POINT point;
    HWND window;
    DWORD pid = 0;
    int ok = 0;

    point.x = x;
    point.y = y;
    probe_quiet++;
    window = WindowFromPoint(point);
    probe_quiet--;
    if (window != NULL) {
        GetWindowThreadProcessId(window, &pid);
        ok = pid == GetCurrentProcessId() || q100_is_menu_window(window);
    }
    if (!ok || !probe_in_front()) {
        probe_start("inmiss");
        probe_point("pt", x, y);
        probe_str("w", q100_wname(window));
        probe_end();
        return 0;
    }
    probe_in_click_any(x, y);
    return 1;
}

static void q100_click_item(int index, int item, DWORD level)
{
    POINT point;

    if (!q100_item_point(index, item, level, &point)) {
        q100_missing("click", q100_menu_names[index]);
        return;
    }
    q100_click_at(point.x, point.y);
}

static void q100_move_item(int index, int item, DWORD level)
{
    POINT point;

    if (!q100_item_point(index, item, level, &point)) {
        q100_missing("move", q100_menu_names[index]);
        return;
    }
    probe_in_move(point.x, point.y);
}

/*
 * A point of a's client that no level this probe opens covers: its
 * bottom-right corner (0) or its bottom-left (1). The bar's levels open
 * under File at the left of a, TrackPopupMenuEx's at 100,100, all above.
 * Q100MHOV's click there ends its loop.
 */
static void q100_out_point(DWORD which, POINT *point)
{
    RECT rect;

    GetClientRect(q100_a, &rect);
    point->x = which == 0 ? rect.right - 20 : rect.left + 20;
    point->y = rect.bottom - 20;
    ClientToScreen(q100_a, point);
}

static void q100_escape_all(void)
{
    DWORD round;

    for (round = 0; round < 4; round++) {
        probe_in_key(VK_ESCAPE);
    }
}

/* ---- the width cases (Q100MFNT) ----------------------------------------------------------- */

/*
 * Q96MENU2's width cases, those that decide the rule: each is a popup of
 * owner-drawn items (K_OD: as wide as the value, 15 high; K_Q82: Q82MDRW's
 * data, E0 48x12 and E1 54x17) and text items (K_TX: a text of the table
 * below), opened alone, so that its width is that of these items only. Item
 * i has the id 3000 + 8 * case + i.
 */
#define Q100_K_OD 1
#define Q100_K_TX 2
#define Q100_K_Q82 3
#define Q100_F_CHECK 1
#define Q100_F_POPUP 2
#define Q100_CASE_ITEMS 4
#define Q100_OD_DATA 0x64000000UL
#define Q100_OD_HEIGHT 15UL

typedef struct Q100Item
{
    BYTE kind;
    BYTE flags;
    WORD value;
} Q100Item;

typedef struct Q100Case
{
    const char *name;
    DWORD count;
    Q100Item items[Q100_CASE_ITEMS];
} Q100Case;

#define Q100_T_PLAIN 0
#define Q100_T_A 1
#define Q100_T_B 2
#define Q100_T_C 3
#define Q100_T_TAB 4
#define Q100_TEXTS 5

/* About 30, 55 and 95 pixels in MS Sans Serif 8; each is measured and written down. */
static const char *const q100_item_texts[Q100_TEXTS] = {
    "&Plain", "Abcdef", "Abcdefghijk", "Abcdefghijklmnopqrs", "Abcdef\tCtrl+X",
};
static const char *const q100_label_texts[Q100_TEXTS] = {
    "Plain", "Abcdef", "Abcdefghijk", "Abcdefghijklmnopqrs", "Abcdef",
};
static const char *const q100_accel_texts[Q100_TEXTS] = {"", "", "", "", "Ctrl+X"};
static long q100_label_mf[Q100_TEXTS];
static long q100_accel_mf[Q100_TEXTS];
static long q100_label_dc[Q100_TEXTS];
static long q100_accel_dc[Q100_TEXTS];
static long q100_height_mf;
static long q100_height_dc;
static int q100_dc_measured;

#define OD(width) {Q100_K_OD, 0, width}
#define ODF(width, flags) {Q100_K_OD, flags, width}
#define TX(text) {Q100_K_TX, 0, text}
#define TXF(text, flags) {Q100_K_TX, flags, text}
#define Q82D(value, flags) {Q100_K_Q82, flags, value}

/* draw2 first, as Q82MDRW had it; d2b, the same, opens in the bar as its submenu did. */
static const Q100Case q100_cases[] = {
    {"d2", 3, {Q82D(0, 0), Q82D(1, Q100_F_CHECK), TX(Q100_T_PLAIN)}},
    {"d2n", 3, {Q82D(0, 0), Q82D(1, 0), TX(Q100_T_PLAIN)}},
    {"o20", 1, {OD(20)}},
    {"o120", 1, {OD(120)}},
    {"xa", 1, {TX(Q100_T_A)}},
    {"xb", 1, {TX(Q100_T_B)}},
    {"xc", 1, {TX(Q100_T_C)}},
    {"g20a", 2, {OD(20), TX(Q100_T_A)}},
    {"g60a", 2, {OD(60), TX(Q100_T_A)}},
    {"g60b", 2, {OD(60), TX(Q100_T_B)}},
    {"g60c", 2, {OD(60), TX(Q100_T_C)}},
    {"g100a", 2, {OD(100), TX(Q100_T_A)}},
    {"g100b", 2, {OD(100), TX(Q100_T_B)}},
    {"g100c", 2, {OD(100), TX(Q100_T_C)}},
    {"g120c", 2, {OD(120), TX(Q100_T_C)}},
    {"r100b", 2, {TX(Q100_T_B), OD(100)}},
    {"k", 1, {TX(Q100_T_TAB)}},
    {"k40", 2, {OD(40), TX(Q100_T_TAB)}},
    {"k100", 2, {OD(100), TX(Q100_T_TAB)}},
    {"two", 3, {OD(30), OD(110), TX(Q100_T_B)}},
    {"c60b", 2, {OD(60), TXF(Q100_T_B, Q100_F_CHECK)}},
    {"p60b", 2, {OD(60), TXF(Q100_T_B, Q100_F_POPUP)}},
    {"d2b", 3, {Q82D(0, 0), Q82D(1, Q100_F_CHECK), TX(Q100_T_PLAIN)}},
};

#define Q100_CASES (sizeof(q100_cases) / sizeof(q100_cases[0]))
#define Q100_CASE_D2B (Q100_CASES - 1)

typedef struct Q100Drawn
{
    DWORD in_w;
    DWORD in_h;
    DWORD out_w;
    DWORD out_h;
    DWORD measures;
    DWORD draws;
    RECT rc;
} Q100Drawn;

static Q100Drawn q100_drawn[Q100_CASE_ITEMS];
static DWORD q100_case;
static UINT q100_case_base;
static HMENU q100_case_menu;
static const char *q100_case_name = "-";

/* The menu font as SPI gives it, kept selected into a memory DC for the labels' extents. */
static HDC q100_font_dc;
static HFONT q100_font;
static HGDIOBJ q100_font_old;

static void q100_extents_in(HDC dc, long *labels, long *accels, long *height)
{
    DWORD index;

    for (index = 0; index < Q100_TEXTS; index++) {
        SIZE size;

        size.cx = -1;
        size.cy = -1;
        GetTextExtentPoint32A(dc, q100_label_texts[index], lstrlenA(q100_label_texts[index]),
                              &size);
        labels[index] = size.cx;
        *height = size.cy;
        accels[index] = 0;
        if (q100_accel_texts[index][0] != '\0') {
            GetTextExtentPoint32A(dc, q100_accel_texts[index], lstrlenA(q100_accel_texts[index]),
                                  &size);
            accels[index] = size.cx;
        }
    }
}

static void q100_font_free(void)
{
    if (q100_font_dc != NULL && q100_font_old != NULL) {
        SelectObject(q100_font_dc, q100_font_old);
    }
    if (q100_font != NULL) {
        DeleteObject(q100_font);
    }
    if (q100_font_dc != NULL) {
        DeleteDC(q100_font_dc);
    }
    q100_font_dc = NULL;
    q100_font = NULL;
    q100_font_old = NULL;
}

/*
 * The menu font as SPI_GETNONCLIENTMETRICS gives it now, selected into a
 * memory DC, with the metrics a menu's layout may follow: the "base" is the
 * width of the 52 letters over 52, as dialog units are reckoned, which
 * Q96MENU2's fit needed (6 for MS Sans Serif 8, where tmAveCharWidth is 5).
 */
static void q100_menu_font(const char *tag)
{
    static Q100Metrics metrics;
    static const char letters[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    HDC screen = GetDC(NULL);
    TEXTMETRICA text;
    SIZE size;
    DWORD check;
    BOOL got;

    q100_font_free();
    probe_zero(&metrics, sizeof(metrics));
    metrics.cbSize = sizeof(metrics);
    got = SystemParametersInfoA(Q100_SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0);
    q100_font_dc = CreateCompatibleDC(screen);
    if (got) {
        q100_font = CreateFontIndirectA(&metrics.lfMenuFont);
    }
    if (q100_font_dc != NULL && q100_font != NULL) {
        q100_font_old = SelectObject(q100_font_dc, q100_font);
    }
    ReleaseDC(NULL, screen);
    probe_zero(&text, sizeof(text));
    size.cx = -1;
    size.cy = -1;
    if (q100_font_dc != NULL) {
        q100_extents_in(q100_font_dc, q100_label_mf, q100_accel_mf, &q100_height_mf);
        GetTextMetricsA(q100_font_dc, &text);
        GetTextExtentPoint32A(q100_font_dc, letters, 52, &size);
    }
    probe_start("mf");
    probe_str("f", tag);
    probe_u32("spi", (DWORD) got);
    probe_s32("lh", got ? metrics.lfMenuFont.lfHeight : 0);
    probe_s32("lw", got ? metrics.lfMenuFont.lfWeight : 0);
    probe_s32("mh", got ? metrics.iMenuHeight : 0);
    probe_s32("mw", got ? metrics.iMenuWidth : 0);
    probe_str("face", got ? metrics.lfMenuFont.lfFaceName : "-");
    probe_end();
    check = GetMenuCheckMarkDimensions();
    probe_start("mt");
    probe_str("f", tag);
    probe_s32("tmh", text.tmHeight);
    probe_s32("tma", text.tmAveCharWidth);
    probe_s32("tmm", text.tmMaxCharWidth);
    probe_s32("ext", text.tmExternalLeading);
    probe_s32("ab", size.cx);
    probe_s32("base", size.cx >= 0 ? (size.cx + 26) / 52 : -1);
    probe_s32("cym", GetSystemMetrics(SM_CYMENU));
    probe_s32("ck", GetSystemMetrics(Q100_SM_CXMENUCHECK));
    probe_s32("cyk", GetSystemMetrics(Q100_SM_CYMENUCHECK));
    probe_hex("cmd", check);
    probe_end();
}

static void q100_text_lines(void)
{
    DWORD index;

    for (index = 0; index < Q100_TEXTS; index++) {
        probe_start("wdx");
        probe_u32("t", index);
        probe_str("s", q100_label_texts[index]);
        probe_s32("mf", q100_label_mf[index]);
        probe_s32("dc", q100_dc_measured ? q100_label_dc[index] : -1);
        probe_s32("amf", q100_accel_mf[index]);
        probe_s32("adc", q100_dc_measured ? q100_accel_dc[index] : -1);
        probe_s32("h", q100_height_mf);
        probe_s32("hdc", q100_dc_measured ? q100_height_dc : -1);
        probe_end();
    }
}

/* The data an owner-drawn item of a case carries: its width and height, or Q82MDRW's step. */
static DWORD q100_case_data(const Q100Item *spec)
{
    return spec->kind == Q100_K_OD ? Q100_OD_DATA | (Q100_OD_HEIGHT << 16) | spec->value
                                   : 0xE0UL + spec->value;
}

/* A case's popup; item i has the id 3000 + 8 * index + i, whatever case is being read. */
static HMENU q100_case_build(DWORD index)
{
    const Q100Case *one = &q100_cases[index];
    HMENU menu = CreatePopupMenu();
    UINT base = 3000 + index * 8;
    DWORD item;

    for (item = 0; item < one->count && menu != NULL; item++) {
        const Q100Item *spec = &one->items[item];
        UINT id = base + item;
        UINT flags = (spec->flags & Q100_F_CHECK) ? MF_CHECKED : 0;

        if (spec->kind == Q100_K_TX && (spec->flags & Q100_F_POPUP)) {
            HMENU inner = CreatePopupMenu();

            AppendMenuA(inner, MF_STRING, id + 4, "Inner");
            AppendMenuA(menu, MF_STRING | MF_POPUP | flags, (UINT) inner,
                        q100_item_texts[spec->value]);
        } else if (spec->kind == Q100_K_TX) {
            AppendMenuA(menu, MF_STRING | flags, id, q100_item_texts[spec->value]);
        } else {
            AppendMenuA(menu, MF_OWNERDRAW | flags, id, (LPCSTR) q100_case_data(spec));
        }
    }
    return menu;
}

/*
 * The record of the case's owner-drawn item with this id and data. A popup
 * item's itemID is its submenu's handle, which may fall among the ids, so the
 * data must match as well.
 */
static Q100Drawn *q100_drawn_slot(UINT id, DWORD data)
{
    const Q100Case *one = &q100_cases[q100_case];
    DWORD item;

    if (q100_case_base == 0 || id < q100_case_base || id >= q100_case_base + Q100_CASE_ITEMS) {
        return NULL;
    }
    item = id - q100_case_base;
    if (item >= one->count || one->items[item].kind == Q100_K_TX ||
        q100_case_data(&one->items[item]) != data) {
        return NULL;
    }
    return &q100_drawn[item];
}

static void q100_width_item(const Q100Case *one, HWND window, int item)
{
    const Q100Item *spec = &one->items[item];
    const Q100Drawn *drawn = &q100_drawn[item];
    RECT rect;
    RECT screen;
    POINT owner;
    POINT inside;
    BOOL got = FALSE;

    probe_zero(&rect, sizeof(rect));
    if (q100_item_rect != NULL) {
        got = q100_item_rect(q100_a, q100_case_menu, (UINT) item, &rect);
    }
    owner.x = 0;
    owner.y = 0;
    inside.x = 0;
    inside.y = 0;
    ClientToScreen(q100_a, &owner);
    ClientToScreen(window, &inside);
    screen.left = rect.left - owner.x + inside.x;
    screen.top = rect.top - owner.y + inside.y;
    screen.right = rect.right - owner.x + inside.x;
    screen.bottom = rect.bottom - owner.y + inside.y;
    probe_start("wdi");
    probe_str("f", q100_case_name);
    probe_u32("i", (DWORD) item);
    if (spec->kind == Q100_K_TX) {
        char runs[32];
        long top;
        long bottom;

        q100_ink(&screen, runs, sizeof(runs), &top, &bottom);
        probe_str("k", (spec->flags & Q100_F_POPUP) ? "txp" : "tx");
        probe_s32("v", q100_label_mf[spec->value]);
        probe_s32("a", q100_accel_mf[spec->value]);
        probe_u32("r", (DWORD) got);
        probe_s32("x", rect.left - owner.x);
        probe_s32("w", rect.right - rect.left);
        probe_s32("h", rect.bottom - rect.top);
        probe_str("ink", runs);
        probe_point("rows", top, bottom);
    } else {
        probe_str("k", "od");
        probe_u32("m", drawn->measures);
        probe_point("in", (long) drawn->in_w, (long) drawn->in_h);
        probe_point("out", (long) drawn->out_w, (long) drawn->out_h);
        probe_u32("d", drawn->draws);
        probe_rect("dr", &drawn->rc);
        probe_s32("w", rect.right - rect.left);
        probe_s32("h", rect.bottom - rect.top);
    }
    probe_end();
}

/* The case's level: its window and each item, the screen read once for the text's ink. */
static void q100_width_lines(DWORD level)
{
    const Q100Case *one = &q100_cases[q100_case];
    HWND window;
    RECT frame;
    RECT client;
    int count = GetMenuItemCount(q100_case_menu);
    int item;

    q100_refresh();
    window = q100_level_window(level);
    probe_zero(&frame, sizeof(frame));
    probe_zero(&client, sizeof(client));
    if (window != NULL) {
        GetWindowRect(window, &frame);
        GetClientRect(window, &client);
    }
    probe_start("wd");
    probe_str("f", q100_case_name);
    probe_u32("lv", level);
    probe_str("w", q100_wname(window));
    probe_s32("ww", frame.right - frame.left);
    probe_s32("wh", frame.bottom - frame.top);
    probe_s32("cw", client.right);
    probe_s32("ch", client.bottom);
    probe_s32("n", (long) count);
    probe_end();
    if (window == NULL || !q100_capture()) {
        return;
    }
    for (item = 0; item < count && item < Q100_CASE_ITEMS; item++) {
        q100_width_item(one, window, item);
    }
}

/* ---- the hidden system windows and the window order --------------------------------------- */

#define Q100_WALK_MAX 512
static HWND q100_walk_list[Q100_WALK_MAX];
static DWORD q100_walk_count;

static BOOL CALLBACK q100_walk_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q100_walk_count < Q100_WALK_MAX) {
        q100_walk_list[q100_walk_count] = window;
        q100_walk_count++;
    }
    return TRUE;
}

/*
 * M or m a shown or hidden #32768, S or s #32771, A window a, B window b, T
 * or t another topmost window, O or o any other.
 */
static char q100_walk_code(HWND window)
{
    int visible = IsWindowVisible(window) != 0;
    DWORD ex;

    if (q100_is_menu_window(window)) {
        return visible ? 'M' : 'm';
    }
    if (q100_is_class(window, Q100_SWITCH_CLASS)) {
        return visible ? 'S' : 's';
    }
    if (window == q100_a) {
        return 'A';
    }
    if (window == q100_b) {
        return 'B';
    }
    ex = (DWORD) GetWindowLongA(window, GWL_EXSTYLE);
    if (ex & WS_EX_TOPMOST) {
        return visible ? 'T' : 't';
    }
    return visible ? 'O' : 'o';
}

/* The pattern of the first 24 windows, and where the first #32768, #32771 and a are. */
static void q100_walk_line(const char *tag, const char *kind)
{
    char pattern[25];
    long menu = -1;
    long swit = -1;
    long at_a = -1;
    DWORD index;

    for (index = 0; index < q100_walk_count; index++) {
        char code = q100_walk_code(q100_walk_list[index]);

        if (index < 24) {
            pattern[index] = code;
        }
        if ((code == 'm' || code == 'M') && menu < 0) {
            menu = (long) index;
        }
        if ((code == 's' || code == 'S') && swit < 0) {
            swit = (long) index;
        }
        if (code == 'A') {
            at_a = (long) index;
        }
    }
    pattern[q100_walk_count < 24 ? q100_walk_count : 24] = '\0';
    probe_start(kind);
    probe_str("f", tag);
    probe_u32("n", q100_walk_count);
    probe_s32("im", menu);
    probe_s32("is", swit);
    probe_s32("ia", at_a);
    probe_str("p", pattern);
    probe_end();
}

/* GetWindow from the desktop's first child down, then EnumWindows, each as a pattern. */
static void q100_walk(const char *tag)
{
    HWND window = GetWindow(GetDesktopWindow(), GW_CHILD);

    q100_walk_count = 0;
    while (window != NULL && q100_walk_count < Q100_WALK_MAX) {
        q100_walk_list[q100_walk_count] = window;
        q100_walk_count++;
        window = GetWindow(window, GW_HWNDNEXT);
    }
    q100_walk_line(tag, "gw");
    q100_walk_count = 0;
    EnumWindows(q100_walk_one, 0);
    q100_walk_line(tag, "ew");
}

static BOOL CALLBACK q100_find_one(HWND window, LPARAM parameter)
{
    DWORD *count = (DWORD *) parameter;

    if (q100_is_menu_window(window)) {
        (*count)++;
        if (q100_system == NULL && !IsWindowVisible(window)) {
            q100_system = window;
        }
    }
    return TRUE;
}

/*
 * With no menu open, the one #32768 there is the system's (82:17-19); Alt+Tab's
 * #32771 is kept hidden between switches (Q84SWCH's sw lines), so FindWindowA
 * finds it whether it shows or not.
 */
static void q100_find_system(void)
{
    DWORD count = 0;

    q100_system = NULL;
    EnumWindows(q100_find_one, (LPARAM) &count);
    q100_switch = FindWindowA(Q100_SWITCH_CLASS, NULL);
    probe_start("hid");
    probe_str("f", "find");
    probe_u32("n", count);
    probe_set("sys", q100_system);
    probe_set("sw", q100_switch);
    probe_end();
}

/* The system's window asked what menu it holds, whether it shows one or not. */
static void q100_hidden(const char *tag)
{
    HWND window = q100_system;
    DWORD answer = 0;
    DWORD pid = 0;
    DWORD tid;
    RECT rect;
    int asked;

    if (window == NULL || !IsWindow(window)) {
        q100_missing("hid", tag);
        return;
    }
    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    tid = GetWindowThreadProcessId(window, &pid);
    asked = q100_ask_menu(window, &answer);
    probe_start("hid");
    probe_str("f", tag);
    probe_u32("v", (DWORD) (IsWindowVisible(window) != 0));
    probe_str("tid", tid == 0 ? "0" : tid == GetCurrentThreadId() ? "own" : "set");
    probe_str("pid", pid == 0 ? "0" : pid == GetCurrentProcessId() ? "own" : "set");
    probe_str("own", q100_wname(GetWindow(window, GW_OWNER)));
    probe_str("par", q100_wname(GetParent(window)));
    probe_rect("rc", &rect);
    probe_str("hm", asked ? q100_menu_answer(answer) : "fail");
    probe_end();
}

/*
 * Whose thread and process each window is, every value written as the place
 * of the first window in the list with the same one (so "t=0" on the desktop
 * says it is the system #32768's thread), "z" for 0 and "x" for a window not
 * there; the process's file and threads from Toolhelp's snapshot. The last
 * entry is this thread itself.
 */
#define Q100_WHO 5

static const char *const q100_who_names[Q100_WHO] = {"sys", "desk", "sw", "pm", "self"};

static void q100_exe_of(DWORD pid, char *name, DWORD cap, long *threads)
{
    static Q100Process entry;
    HANDLE snapshot;
    BOOL more;

    q100_cat(name, 0, cap, "-");
    *threads = -1;
    if (pid == 0 || q100_snapshot == NULL || q100_process_first == NULL ||
        q100_process_next == NULL) {
        return;
    }
    snapshot = q100_snapshot(Q100_TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE || snapshot == NULL) {
        q100_cat(name, 0, cap, "nosnap");
        return;
    }
    probe_zero(&entry, sizeof(entry));
    entry.dwSize = sizeof(entry);
    for (more = q100_process_first(snapshot, &entry); more;
         more = q100_process_next(snapshot, &entry)) {
        if (entry.th32ProcessID == pid) {
            const char *file = entry.szExeFile;
            DWORD index;

            for (index = 0; entry.szExeFile[index] != '\0'; index++) {
                if (entry.szExeFile[index] == '\\' || entry.szExeFile[index] == '/') {
                    file = entry.szExeFile + index + 1;
                }
            }
            q100_cat(name, 0, cap, file);
            *threads = (long) entry.cntThreads;
            break;
        }
        entry.dwSize = sizeof(entry);
    }
    CloseHandle(snapshot);
}

static void q100_who_value(const char *key, const DWORD *values, DWORD index, int present)
{
    DWORD first;

    if (!present) {
        probe_str(key, "x");
        return;
    }
    if (values[index] == 0) {
        probe_str(key, "z");
        return;
    }
    for (first = 0; first < index && values[first] != values[index]; first++) {
    }
    probe_u32(key, first);
}

static void q100_who_lines(const char *tag)
{
    HWND windows[Q100_WHO];
    DWORD tids[Q100_WHO];
    DWORD pids[Q100_WHO];
    int present[Q100_WHO];
    DWORD index;

    windows[0] = q100_system;
    windows[1] = GetDesktopWindow();
    windows[2] = q100_switch;
    windows[3] = FindWindowA("Progman", NULL);
    windows[4] = NULL;
    for (index = 0; index < Q100_WHO; index++) {
        tids[index] = 0;
        pids[index] = 0;
        present[index] = windows[index] != NULL && IsWindow(windows[index]);
        if (index == Q100_WHO - 1) {
            tids[index] = GetCurrentThreadId();
            pids[index] = GetCurrentProcessId();
            present[index] = 1;
        } else if (present[index]) {
            tids[index] = GetWindowThreadProcessId(windows[index], &pids[index]);
        }
    }
    for (index = 0; index < Q100_WHO; index++) {
        char exe[24];
        long threads;

        q100_exe_of(present[index] ? pids[index] : 0, exe, sizeof(exe), &threads);
        probe_start("who");
        probe_str("f", tag);
        probe_str("w", q100_who_names[index]);
        q100_who_value("t", tids, index, present[index]);
        q100_who_value("p", pids, index, present[index]);
        probe_u32("v", (DWORD) (present[index] && index < Q100_WHO - 1 &&
                                IsWindowVisible(windows[index]) != 0));
        probe_str("x", exe);
        probe_s32("n", threads);
        probe_end();
    }
}

/* ---- the hover world (Q100MHOV) --------------------------------------------------------- */

typedef struct Q100Event
{
    DWORD time;
    UINT message;
    DWORD wparam;
    DWORD menu;
} Q100Event;

#define Q100_EVENTS 200
static Q100Event q100_events[Q100_EVENTS];
static DWORD q100_event_count;
static int q100_event_on;
static DWORD q100_base;

#define Q100_SAMPLES 12
static HANDLE q100_hv_event;
static volatile LONG q100_hv_quit;
static volatile LONG q100_hv_done;
static POINT q100_hv_file[4];
static POINT q100_hv_out;
static DWORD q100_hv_misses;
static const char *q100_hv_stop = "-";
static long q100_s_asked[Q100_SAMPLES];
static long q100_s_ready[Q100_SAMPLES];
static DWORD q100_s_move[Q100_SAMPLES];
static DWORD q100_s_second[Q100_SAMPLES];
static long q100_s_drop[Q100_SAMPLES];
static long q100_s_rise[Q100_SAMPLES];
static long q100_s_hl1[Q100_SAMPLES];
static long q100_s_hl2[Q100_SAMPLES];
static long q100_s_end[Q100_SAMPLES];
static DWORD q100_sample_count;

/* The first thread's part, at an idle: level 1's points, then the go. */
static void q100_hv_go(void)
{
    DWORD item;

    for (item = 0; item < 4; item++) {
        if (!q100_item_point(M_FILE, (int) item, 1, &q100_hv_file[item])) {
            q100_hv_stop = "points";
        }
    }
    q100_out_point(0, &q100_hv_out);
    SetEvent(q100_hv_event);
}

/* ---- the second thread's world (Q100MTHR) --------------------------------------------- */

#define Q100_GO (WM_USER + 0x164)
#define Q100_STOP (WM_USER + 0x165)
#define Q100_QUITB (WM_USER + 0x166)
#define Q100_GO_ACTIVE 1
#define Q100_GO_TRACK 2
#define Q100_T2_GUARD_TIMER 0x61
#define Q100_T2_STOP_TIMER 0x62
#define Q100_T2_EVENTS 64

static Q100Event q100_t2_events[Q100_T2_EVENTS];
static volatile LONG q100_t2_event_count;
static volatile LONG q100_t2_idle;
static volatile LONG q100_t2_enters;
static volatile LONG q100_t2_exits;
static volatile LONG q100_t2_guards;
static volatile LONG q100_t2_log;
static volatile LONG q100_t2_snapped;
static volatile LONG q100_t2_returned;
static DWORD q100_t2_base;
static DWORD q100_t2_all;
static DWORD q100_t2_shown;
static BYTE q100_t2_flags[4];

/* What the second thread saw: SetActiveWindow's answer and the windows after it. */
static HWND q100_t2_prev;
static HWND q100_t2_active;
static HWND q100_t2_focus;
static HWND q100_t2_front;
static DWORD q100_t2_tpm;
static DWORD q100_t2_tpm_error;
static DWORD q100_t2_how;

/* ---- the switch window's driver (Q100MORD) ------------------------------------------------ */

static volatile LONG q100_sw_done;
static const char *q100_sw_stop = "-";
static HWND q100_sw_window;
static RECT q100_sw_rect;
static DWORD q100_sw_seen;
static DWORD q100_sw_after;
static HWND q100_sw_front;

/* ---- the script, run at each idle ---------------------------------------------------------- */

static void q100_abort(const char *why)
{
    probe_start("stuck");
    probe_str("f", q100_phase_name);
    probe_u32("s", q100_step);
    probe_u32("op", q100_script != NULL ? q100_script[q100_step].op : 0);
    probe_u32("lv", q100_count_own());
    probe_str("why", why);
    probe_end();
    q100_aborted = 1;
    q100_abort_tick = GetTickCount();
    q100_abort_rounds = 1;
    q100_escape_all();
}

static void q100_next(void)
{
    q100_step++;
    q100_step_since = GetTickCount();
}

static void q100_poll_arm(DWORD ms)
{
    if (q100_poll_on && !q100_poll_armed && q100_a != NULL) {
        SetTimer(q100_a, Q100_POLL_TIMER, ms, NULL);
        q100_poll_armed = 1;
    }
}

static void q100_poll_disarm(void)
{
    if (q100_poll_armed) {
        KillTimer(q100_a, Q100_POLL_TIMER);
        q100_poll_armed = 0;
    }
}

/* HiliteMenuItem for a window, with its line; Q100MGRY's cases call it outside loops too. */
static void q100_hil(const char *tag, HWND window, int index, UINT item, int on);

/*
 * One step after another while the loop runs. No step holds a button down:
 * a click goes down and up at once and the step after it waits, since the
 * loop dispatches this program's timers and a held press would be read in
 * the middle of its gesture.
 */
static void q100_drive(void)
{
    for (;;) {
        const Q100Step *step;
        DWORD now;

        /* Only inside a loop: a poll timer that comes due after one ended does nothing. */
        if (q100_script == NULL || q100_exits >= q100_enters) {
            return;
        }
        now = GetTickCount();
        if (q100_aborted) {
            /* A loop that outlives its Escapes gets more, a few times. */
            if (now - q100_abort_tick >= Q100_REPEAT_MS && q100_abort_rounds < 4) {
                q100_abort_tick = now;
                q100_abort_rounds++;
                q100_escape_all();
            }
            return;
        }
        step = &q100_script[q100_step];
        if (now - q100_step_since > q100_step_ms) {
            q100_abort(step->op == Q100_OP_END ? "end" : "time");
            return;
        }
        switch (step->op) {
            case Q100_OP_END:
                q100_poll_arm(Q100_POLL_TICK_MS);
                return;

            case Q100_OP_WAIT:
                if (q100_count_own() != step->a) {
                    q100_poll_arm(Q100_POLL_TICK_MS);
                    return;
                }
                q100_next();
                break;

            case Q100_OP_DUMP:
                q100_make_tag();
                q100_dump(q100_tag, &step->a);
                q100_next();
                break;

            case Q100_OP_KEY:
                q100_next();
                probe_in_key(step->a);
                return;

            case Q100_OP_PC:
                q100_make_tag();
                q100_pc_lines(q100_tag);
                q100_next();
                break;

            case Q100_OP_GO:
                q100_hv_go();
                q100_next();
                break;

            case Q100_OP_WIDTH:
                q100_width_lines(step->a);
                q100_next();
                break;

            case Q100_OP_WAITHL:
                if (!(GetMenuState(q100_menus[step->a], step->b, MF_BYPOSITION) & MF_HILITE)) {
                    q100_poll_arm(Q100_POLL_FAST_MS);
                    return;
                }
                q100_next();
                break;

            case Q100_OP_PAUSE:
                if (now - q100_step_since < (DWORD) step->a * 10) {
                    q100_poll_arm(Q100_POLL_FAST_MS);
                    return;
                }
                q100_next();
                break;

            case Q100_OP_QUIT:
                /* Escape until the loop ends, one a step apart: each closes a level. */
                if (now - q100_quit_tick >= Q100_QUIT_MS) {
                    q100_quit_tick = now;
                    probe_in_key(VK_ESCAPE);
                }
                q100_poll_arm(Q100_POLL_FAST_MS);
                return;

            case Q100_OP_WALK:
                q100_make_tag();
                q100_walk(q100_tag);
                q100_next();
                break;

            case Q100_OP_GO2:
                q100_t2_idle = 0;
                q100_t2_returned = 0;
                PostMessageA(q100_b, Q100_GO, step->a, 0);
                q100_next();
                break;

            case Q100_OP_WAIT2:
                if (!q100_t2_idle && !q100_t2_returned && now - q100_step_since < 1500) {
                    q100_poll_arm(Q100_POLL_FAST_MS);
                    return;
                }
                q100_next();
                break;

            case Q100_OP_STOP2:
                PostMessageA(q100_b, Q100_STOP, 0, 0);
                q100_next();
                break;

            case Q100_OP_WAIT2END:
                if (q100_t2_exits < q100_t2_enters && now - q100_step_since < 1500) {
                    q100_poll_arm(Q100_POLL_FAST_MS);
                    return;
                }
                q100_next();
                break;

            case Q100_OP_CLICK:
                q100_next();
                q100_click_item(step->a, step->b, step->c);
                return;

            case Q100_OP_MOVE:
                q100_next();
                q100_move_item(step->a, step->b, step->c);
                return;

            case Q100_OP_OUT: {
                POINT point;

                q100_next();
                q100_out_point(step->a, &point);
                probe_in_move(point.x, point.y);
                return;
            }

            case Q100_OP_HILITE:
                q100_make_tag();
                q100_hil(q100_tag, q100_a, step->a, step->b, step->c);
                q100_next();
                break;

            case Q100_OP_STATES:
                q100_make_tag();
                q100_states_line(q100_tag, step->a);
                q100_next();
                break;

            default:
                q100_abort("op");
                return;
        }
    }
}

/* ---- the window procedures ----------------------------------------------------------------- */

static void q100_measure_line(const char *tag, const MEASUREITEMSTRUCT *item)
{
    int index = q100_menu_index((HMENU) item->itemID);

    probe_start(tag);
    probe_u32("t", item->CtlType);
    probe_u32("cid", item->CtlID);
    if (index > 0) {
        probe_str("item", q100_menu_names[index]);
    } else {
        probe_u32("item", item->itemID);
    }
    probe_u32("w", item->itemWidth);
    probe_u32("h", item->itemHeight);
    probe_hex("d", item->itemData);
    probe_end();
}

static void q100_draw_line(const DRAWITEMSTRUCT *item)
{
    int index = q100_menu_index((HMENU) item->itemID);

    probe_start("odi");
    probe_str("m", q100_menu_name((HMENU) item->hwndItem));
    if (index > 0) {
        probe_str("item", q100_menu_names[index]);
    } else {
        probe_u32("item", item->itemID);
    }
    probe_u32("act", item->itemAction);
    probe_u32("st", item->itemState);
    probe_rect("rc", &item->rcItem);
    probe_hex("d", item->itemData);
    probe_set("dc", item->hDC);
    probe_end();
}

/* Sizes by item data: this probe's (width and height in it) or Q82MDRW's (a step each). */
static void q100_measure(MEASUREITEMSTRUCT *item)
{
    DWORD data = item->itemData;

    if ((data & 0xFF000000UL) == Q100_OD_DATA) {
        item->itemWidth = data & 0xFFF;
        item->itemHeight = (data >> 16) & 0xFF;
    } else {
        DWORD step = data & 0xF;

        item->itemWidth = 48 + step * 6;
        item->itemHeight = 12 + step * 5;
    }
}

/* Q82MDRW's drawing, no text: a fill, a frame and a box coloured by the state. */
static void q100_draw(const DRAWITEMSTRUCT *item)
{
    RECT rect;
    RECT box;
    HBRUSH brush;
    COLORREF colour;
    int selected = (item->itemState & ODS_SELECTED) != 0;

    rect.left = item->rcItem.left;
    rect.top = item->rcItem.top;
    rect.right = item->rcItem.right;
    rect.bottom = item->rcItem.bottom;
    FillRect(item->hDC, &rect, (HBRUSH) (selected ? COLOR_HIGHLIGHT + 1 : COLOR_MENU + 1));
    rect.left += 2;
    rect.top += 2;
    rect.right -= 2;
    rect.bottom -= 2;
    FrameRect(item->hDC, &rect, (HBRUSH) GetStockObject(BLACK_BRUSH));
    box.left = rect.left + 3;
    box.top = (rect.top + rect.bottom) / 2 - 3;
    box.right = box.left + 6;
    box.bottom = box.top + 6;
    if (item->itemState & ODS_CHECKED) {
        colour = RGB(0, 0, 128);
    } else if (item->itemState & (ODS_GRAYED | ODS_DISABLED)) {
        colour = RGB(128, 0, 0);
    } else {
        colour = RGB(0, 128, 0);
    }
    brush = CreateSolidBrush(colour);
    FillRect(item->hDC, &box, brush);
    DeleteObject(brush);
}

static void q100_trace(char kind, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
        case WM_INITMENU:
        case WM_INITMENUPOPUP:
            probe_trace(kind, window, message, q100_menu_token((HMENU) wparam), lparam);
            break;

        case WM_MENUSELECT:
        case WM_MENUCHAR:
            probe_trace(kind, window, message, wparam, q100_menu_token((HMENU) lparam));
            break;

        case WM_ENTERIDLE:
            q100_refresh();
            probe_trace(kind, window, message, wparam, q100_window_token((HWND) lparam));
            break;

        case WM_MEASUREITEM:
            probe_trace(kind, window, message, wparam, lparam != 0);
            if (lparam != 0) {
                q100_measure_line("omi", (const MEASUREITEMSTRUCT *) lparam);
            }
            break;

        case WM_DRAWITEM:
            probe_trace(kind, window, message, wparam, lparam != 0);
            if (lparam != 0) {
                q100_draw_line((const DRAWITEMSTRUCT *) lparam);
            }
            break;

        default:
            probe_trace_x(kind, window, message, wparam, lparam);
            break;
    }
}

/* The hover phases' record of the menu's messages, written by this thread alone. */
static void q100_event_note(UINT message, WPARAM wparam, LPARAM lparam)
{
    Q100Event *event;

    if (!q100_event_on || q100_event_count >= Q100_EVENTS) {
        return;
    }
    if (message != WM_MENUSELECT && message != WM_INITMENUPOPUP &&
        message != WM_ENTERMENULOOP && message != WM_EXITMENULOOP) {
        return;
    }
    event = &q100_events[q100_event_count];
    event->time = q100_now();
    event->message = message;
    event->wparam = (DWORD) wparam;
    event->menu = 0;
    if (message == WM_MENUSELECT) {
        event->menu = (DWORD) q100_menu_index((HMENU) lparam);
    } else if (message == WM_INITMENUPOPUP) {
        event->menu = (DWORD) q100_menu_index((HMENU) wparam);
        event->wparam = (DWORD) lparam;
    }
    q100_event_count++;
}

static LRESULT q100_answer(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
        case WM_ENTERIDLE:
            /* Whichever of this probe's windows a loop names as its owner. */
            if (wparam == MSGF_MENU) {
                q100_drive();
            }
            return 0;

        case WM_TIMER:
            if (wparam == Q100_POLL_TIMER) {
                q100_poll_disarm();
                q100_drive();
                return 0;
            }
            break;

        case WM_ENTERMENULOOP:
            q100_enters++;
            break;

        case WM_EXITMENULOOP:
            q100_exits++;
            q100_exit_tick = GetTickCount();
            break;

        case WM_COMMAND:
            q100_command = LOWORD(wparam);
            q100_commands++;
            return 0;

        case WM_MEASUREITEM:
            if (lparam != 0 && ((MEASUREITEMSTRUCT *) lparam)->CtlType == ODT_MENU) {
                MEASUREITEMSTRUCT *item = (MEASUREITEMSTRUCT *) lparam;
                Q100Drawn *slot = q100_drawn_slot(item->itemID, item->itemData);

                if (slot != NULL && slot->measures == 0) {
                    slot->in_w = item->itemWidth;
                    slot->in_h = item->itemHeight;
                }
                q100_measure(item);
                if (slot != NULL) {
                    if (slot->measures == 0) {
                        slot->out_w = item->itemWidth;
                        slot->out_h = item->itemHeight;
                    }
                    slot->measures++;
                }
                return TRUE;
            }
            break;

        case WM_DRAWITEM:
            if (lparam != 0 && ((DRAWITEMSTRUCT *) lparam)->CtlType == ODT_MENU) {
                const DRAWITEMSTRUCT *item = (const DRAWITEMSTRUCT *) lparam;
                Q100Drawn *slot = q100_drawn_slot(item->itemID, item->itemData);

                /* The font Windows draws menus in, as its own DC holds it. */
                if (!q100_dc_measured) {
                    q100_extents_in(item->hDC, q100_label_dc, q100_accel_dc, &q100_height_dc);
                    q100_dc_measured = 1;
                }
                if (slot != NULL) {
                    if (slot->draws == 0) {
                        slot->rc.left = item->rcItem.left;
                        slot->rc.top = item->rcItem.top;
                        slot->rc.right = item->rcItem.right;
                        slot->rc.bottom = item->rcItem.bottom;
                    }
                    slot->draws++;
                }
                q100_draw(item);
                return TRUE;
            }
            break;

        case WM_CLOSE:
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT paint;

            BeginPaint(window, &paint);
            EndPaint(window, &paint);
            return 0;
        }

        default:
            break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static int q100_traced_window(HWND window)
{
    return window == q100_a || window == q100_e || window == q100_c || window == q100_d;
}

/* The procedure of a, of e beside it and of a's children c and d. */
static LRESULT CALLBACK q100_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = q100_trace_on && probe_quiet == 0 && q100_traced_window(window) &&
                 message != WM_TIMER && (message != WM_ENTERIDLE || q100_trace_idle);
    LRESULT result;

    if (window == q100_a) {
        q100_event_note(message, wparam, lparam);
    }
    if (message == WM_ENTERIDLE) {
        q100_idles++;
        if (q100_first_idle) {
            q100_first_idle = 0;
            q100_named = lparam != 0 ? 1 : 2;
        }
    }
    if (traced) {
        q100_trace(kind, window, message, wparam, lparam);
    }
    result = q100_answer(window, message, wparam, lparam);
    if (traced) {
        probe_result(message, result);
        if (message == WM_MEASUREITEM && lparam != 0) {
            q100_measure_line("omi2", (const MEASUREITEMSTRUCT *) lparam);
        }
    }
    probe_ms_leave();
    return result;
}

/*
 * The minimum-size windows' procedure: WM_GETMINMAXINFO left to Windows (0),
 * answered 1 by 1 (1) or 200 by 150 (2); what came in each WM_GETMINMAXINFO,
 * and the size each WM_WINDOWPOSCHANGING brought and took back from
 * DefWindowProcA; the messages' order as letters (G WM_GETMINMAXINFO, N
 * WM_NCCREATE, P a WM_WINDOWPOSCHANGING with a size and p its return, S
 * WM_SIZE). Nothing is traced: the lines say what was seen.
 */
static int q100_mm_on;
static int q100_mm_mode;
static DWORD q100_mm_gets;
static POINT q100_mm_in;
static SIZE q100_mm_ask;
static SIZE q100_mm_back;
static char q100_mm_seq[13];
static DWORD q100_mm_seq_length;

static void q100_mm_note(char letter)
{
    if (q100_mm_seq_length + 1 < sizeof(q100_mm_seq)) {
        q100_mm_seq[q100_mm_seq_length] = letter;
        q100_mm_seq_length++;
        q100_mm_seq[q100_mm_seq_length] = '\0';
    }
}

static void q100_mm_reset(void)
{
    q100_mm_gets = 0;
    q100_mm_in.x = -1;
    q100_mm_in.y = -1;
    q100_mm_ask.cx = -1;
    q100_mm_ask.cy = -1;
    q100_mm_back.cx = -1;
    q100_mm_back.cy = -1;
    q100_mm_seq[0] = '\0';
    q100_mm_seq_length = 0;
}

static LRESULT CALLBACK q100_m_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!q100_mm_on) {
        return DefWindowProcA(window, message, wparam, lparam);
    }
    switch (message) {
        case WM_GETMINMAXINFO:
            if (lparam != 0) {
                MINMAXINFO *limits = (MINMAXINFO *) lparam;

                q100_mm_gets++;
                q100_mm_in = limits->ptMinTrackSize;
                q100_mm_note('G');
                if (q100_mm_mode == 1) {
                    limits->ptMinTrackSize.x = 1;
                    limits->ptMinTrackSize.y = 1;
                    return 0;
                }
                if (q100_mm_mode == 2) {
                    limits->ptMinTrackSize.x = 200;
                    limits->ptMinTrackSize.y = 150;
                    return 0;
                }
            }
            break;

        case WM_NCCREATE:
            q100_mm_note('N');
            break;

        case WM_SIZE:
            q100_mm_note('S');
            break;

        case WM_WINDOWPOSCHANGING:
            if (lparam != 0 && !(((WINDOWPOS *) lparam)->flags & SWP_NOSIZE)) {
                WINDOWPOS *position = (WINDOWPOS *) lparam;
                LRESULT result;

                q100_mm_note('P');
                q100_mm_ask.cx = position->cx;
                q100_mm_ask.cy = position->cy;
                result = DefWindowProcA(window, message, wparam, lparam);
                q100_mm_note('p');
                q100_mm_back.cx = position->cx;
                q100_mm_back.cy = position->cy;
                return result;
            }
            break;

        case WM_CLOSE:
            return 0;

        default:
            break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* ---- the second thread (Q100MTHR) ------------------------------------------------------- */

/* The second thread's record of window b's messages: it writes no line. */
static void q100_t2_note(UINT message, WPARAM wparam, LPARAM lparam)
{
    LONG count = q100_t2_event_count;
    Q100Event *event;

    if (!q100_t2_log || count >= Q100_T2_EVENTS) {
        return;
    }
    switch (message) {
        case WM_SYSCOMMAND:
        case WM_ENTERMENULOOP:
        case WM_EXITMENULOOP:
        case WM_INITMENU:
        case WM_INITMENUPOPUP:
        case WM_MENUSELECT:
        case WM_CANCELMODE:
        case 0x0215: /* WM_CAPTURECHANGED */
        case WM_ACTIVATE:
        case WM_ACTIVATEAPP:
        case WM_NCACTIVATE:
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_TIMER:
        case WM_COMMAND:
        case Q100_GO:
        case Q100_STOP:
            break;
        case WM_ENTERIDLE:
            if (q100_t2_snapped) {
                return;
            }
            break;
        default:
            return;
    }
    event = &q100_t2_events[count];
    event->time = GetTickCount();
    event->message = message;
    event->wparam = (DWORD) wparam;
    event->menu = 0;
    if (message == WM_INITMENU || message == WM_INITMENUPOPUP) {
        int index = q100_menu_index((HMENU) wparam);

        event->menu = index > 0 ? (DWORD) index : 0;
    } else if (message == WM_MENUSELECT) {
        int index = q100_menu_index((HMENU) lparam);

        event->menu = index > 0 ? (DWORD) index : 0;
    }
    q100_t2_event_count = count + 1;
}

/* At the second thread's first idle: each shown #32768, whose it is and whom it serves. */
static BOOL CALLBACK q100_t2_snap_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (!q100_is_menu_window(window)) {
        return TRUE;
    }
    q100_t2_all++;
    if (IsWindowVisible(window) && q100_t2_shown < 4) {
        DWORD tid = GetWindowThreadProcessId(window, NULL);
        HWND owner = GetWindow(window, GW_OWNER);
        BYTE flags = 0;

        if (window == q100_system) {
            flags |= 0x01;
        }
        if (tid == q100_main_tid) {
            flags |= 0x02;
        }
        if (tid == GetCurrentThreadId()) {
            flags |= 0x04;
        }
        if (owner == q100_a) {
            flags |= 0x08;
        }
        if (owner == q100_b) {
            flags |= 0x10;
        }
        if (owner == NULL) {
            flags |= 0x20;
        }
        q100_t2_flags[q100_t2_shown] = flags;
        q100_t2_shown++;
    }
    return TRUE;
}

/* Escape twice into the second thread's own queue, where its menu loop reads keys. */
static void q100_t2_escape(HWND window)
{
    DWORD round;

    for (round = 0; round < 2; round++) {
        PostMessageA(window, WM_KEYDOWN, VK_ESCAPE, 0x00010001L);
        PostMessageA(window, WM_KEYUP, VK_ESCAPE, (LPARAM) 0xC0010001UL);
    }
}

/*
 * Window b, the second thread's. Q100_GO with Q100_GO_ACTIVE makes b this
 * thread's active window by SetActiveWindow, notes what the thread sees then,
 * and opens b's bar's Go by SC_KEYMENU ('g'); with Q100_GO_TRACK it opens Go
 * by TrackPopupMenuEx at 420,260, b never activated. Q100_STOP ends a loop
 * with Escapes, then WM_CANCELMODE; a guard does the same after 4 s.
 */
static LRESULT CALLBACK q100_b_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    q100_t2_note(message, wparam, lparam);
    switch (message) {
        case Q100_GO:
            q100_t2_how = (DWORD) wparam;
            if (wparam == Q100_GO_ACTIVE) {
                q100_t2_prev = SetActiveWindow(window);
                q100_t2_active = GetActiveWindow();
                q100_t2_focus = GetFocus();
                q100_t2_front = GetForegroundWindow();
                SendMessageA(window, WM_SYSCOMMAND, SC_KEYMENU, 'g');
            } else if (wparam == Q100_GO_TRACK) {
                q100_arm();
                q100_t2_tpm = q100_track_ex != NULL
                                  ? (DWORD) q100_track_ex(q100_menus[M_GO],
                                                          TPM_LEFTALIGN | Q100_TPM_RETURNCMD, 420,
                                                          260, window, NULL)
                                  : 0xFFFFFFFFUL;
                q100_t2_tpm_error = GetLastError();
            }
            q100_t2_returned = 1;
            return 0;

        case Q100_STOP:
            q100_t2_escape(window);
            SetTimer(window, Q100_T2_STOP_TIMER, 400, NULL);
            return 0;

        case Q100_QUITB:
            DestroyWindow(window);
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        case WM_ENTERMENULOOP:
            q100_t2_enters++;
            q100_t2_idle = 0;
            SetTimer(window, Q100_T2_GUARD_TIMER, 4000, NULL);
            break;

        case WM_EXITMENULOOP:
            q100_t2_exits++;
            KillTimer(window, Q100_T2_GUARD_TIMER);
            KillTimer(window, Q100_T2_STOP_TIMER);
            break;

        case WM_ENTERIDLE:
            if (wparam == MSGF_MENU && !q100_t2_snapped && q100_t2_log) {
                q100_t2_all = 0;
                q100_t2_shown = 0;
                EnumWindows(q100_t2_snap_one, 0);
                q100_t2_snapped = 1;
            }
            q100_t2_idle = 1;
            return 0;

        case WM_TIMER:
            if (wparam == Q100_T2_GUARD_TIMER || wparam == Q100_T2_STOP_TIMER) {
                if (wparam == Q100_T2_GUARD_TIMER) {
                    q100_t2_guards++;
                }
                KillTimer(window, wparam);
                q100_t2_escape(window);
                SendMessageA(window, WM_CANCELMODE, 0, 0);
                return 0;
            }
            break;

        case WM_COMMAND:
        case WM_CLOSE:
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT paint;

            BeginPaint(window, &paint);
            EndPaint(window, &paint);
            return 0;
        }

        default:
            break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static HANDLE q100_t2_ready;

static DWORD WINAPI q100_t2_main(LPVOID parameter)
{
    HMENU go = CreatePopupMenu();
    HMENU run = CreatePopupMenu();
    HMENU bar = CreateMenu();
    MSG message;

    (void) parameter;
    AppendMenuA(go, MF_STRING, 2501, "Go &one");
    AppendMenuA(go, MF_STRING, 2502, "Go &two");
    AppendMenuA(run, MF_STRING, 2511, "Run &a");
    AppendMenuA(bar, MF_POPUP, (UINT) go, "&Go");
    AppendMenuA(bar, MF_POPUP, (UINT) run, "&Run");
    q100_menus[M_GO] = go;
    q100_menus[M_RUN] = run;
    q100_menus[M_GBAR] = bar;
    q100_b = CreateWindowExA(0, Q100_CLASS_B, "Q100B", WS_OVERLAPPEDWINDOW, 360, 20, 260, 200,
                             NULL, bar, q100_instance, NULL);
    if (q100_b != NULL) {
        ShowWindow(q100_b, SW_SHOWNOACTIVATE);
        UpdateWindow(q100_b);
    }
    SetEvent(q100_t2_ready);
    while (q100_b != NULL && GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return 0;
}

static void q100_t2_start(void)
{
    q100_t2_log = 0;
    q100_t2_event_count = 0;
    q100_t2_idle = 0;
    q100_t2_returned = 0;
    q100_t2_snapped = 0;
    q100_t2_all = 0;
    q100_t2_shown = 0;
    q100_t2_prev = NULL;
    q100_t2_active = NULL;
    q100_t2_focus = NULL;
    q100_t2_front = NULL;
    q100_t2_tpm = 0xFFFFFFFEUL;
    q100_t2_tpm_error = 0;
    q100_t2_how = 0;
    probe_zero(q100_t2_flags, sizeof(q100_t2_flags));
    q100_t2_base = GetTickCount();
    q100_t2_log = 1;
}

static void q100_t2_lines(const char *tag)
{
    LONG count = q100_t2_event_count;
    LONG index;

    for (index = 0; index < count && index < Q100_T2_EVENTS; index++) {
        const Q100Event *event = &q100_t2_events[index];
        const char *message = probe_message_name(event->message);

        probe_start("t2e");
        probe_str("f", tag);
        probe_u32("i", (DWORD) index);
        probe_u32("t", event->time - q100_t2_base);
        if (event->message == Q100_GO) {
            probe_str("m", "GO");
        } else if (event->message == Q100_STOP) {
            probe_str("m", "STOP");
        } else if (message != NULL) {
            probe_str("m", message);
        } else {
            probe_hex("m", event->message);
        }
        probe_hex("w", event->wparam);
        probe_str("mn", event->menu > 0 && event->menu < Q100_MENUS
                            ? q100_menu_names[event->menu]
                            : "-");
        probe_end();
    }
    probe_start("t2s");
    probe_str("f", tag);
    probe_u32("ent", (DWORD) q100_t2_enters);
    probe_u32("ex", (DWORD) q100_t2_exits);
    probe_u32("gd", (DWORD) q100_t2_guards);
    probe_u32("snap", (DWORD) q100_t2_snapped);
    probe_u32("all", q100_t2_all);
    probe_u32("vis", q100_t2_shown);
    probe_u32("w0", q100_t2_flags[0]);
    probe_u32("w1", q100_t2_flags[1]);
    probe_u32("w2", q100_t2_flags[2]);
    probe_u32("w3", q100_t2_flags[3]);
    probe_end();
    if (q100_t2_how == Q100_GO_ACTIVE) {
        probe_start("t2a");
        probe_str("f", tag);
        probe_str("prev", q100_wname(q100_t2_prev));
        probe_str("act", q100_wname(q100_t2_active));
        probe_str("foc", q100_wname(q100_t2_focus));
        probe_str("fg", q100_wname(q100_t2_front));
        probe_end();
    } else if (q100_t2_how == Q100_GO_TRACK) {
        probe_start("t2t");
        probe_str("f", tag);
        probe_u32("ret", (DWORD) q100_t2_returned);
        probe_hex("r", q100_t2_tpm);
        q100_err("e", q100_t2_tpm_error);
        probe_end();
    }
}

/* After an order: the second thread's menu, if it is still open, read, ended and read again. */
static void q100_t2_rest(const char *tag)
{
    char at[24];
    DWORD start;
    DWORD length;

    if (q100_t2_exits < q100_t2_enters) {
        length = q100_cat(at, 0, sizeof(at), tag);
        q100_cat(at, length, sizeof(at), ".rest");
        q100_dump_none(at);
        PostMessageA(q100_b, Q100_STOP, 0, 0);
        start = GetTickCount();
        while (q100_t2_exits < q100_t2_enters && GetTickCount() - start < 1500) {
            q100_pump(20);
        }
        q100_cat(at, length, sizeof(at), ".gone");
        q100_dump_none(at);
    }
    q100_t2_log = 0;
    q100_t2_lines(tag);
}

/* The foreground, this thread's active and focus windows, by name. */
static void q100_fg_line(const char *tag)
{
    HWND front = GetForegroundWindow();
    HWND active = GetActiveWindow();
    HWND focus = GetFocus();

    probe_start("fg");
    probe_str("f", tag);
    probe_str("fg", q100_wname(front));
    probe_str("act", q100_wname(active));
    probe_str("foc", q100_wname(focus));
    probe_end();
}

/* ---- phases --------------------------------------------------------------------------------- */

static void q100_phase_begin(const char *name, const Q100Step *script, DWORD step_ms)
{
    probe_phase(name);
    q100_phase_name = name;
    q100_script = script;
    q100_step = 0;
    q100_step_ms = step_ms;
    q100_step_since = GetTickCount();
    q100_phase_start = q100_step_since;
    q100_aborted = 0;
    q100_abort_rounds = 0;
    q100_quit_tick = 0;
    q100_dumps = 0;
    q100_dumped = 0;
    q100_enters = 0;
    q100_exits = 0;
    q100_idles = 0;
    q100_command = 0;
    q100_commands = 0;
    q100_first_idle = 1;
    q100_named = 0;
}

static void q100_phase_end(void)
{
    DWORD steps = q100_step;

    q100_script = NULL;
    q100_poll_disarm();
    probe_start("end");
    probe_str("f", q100_phase_name);
    probe_u32("s", steps);
    probe_u32("ab", (DWORD) q100_aborted);
    probe_u32("ent", q100_enters);
    probe_u32("ex", q100_exits);
    probe_u32("cmd", q100_command);
    probe_u32("ncmd", q100_commands);
    probe_u32("named", q100_named);
    probe_end();
    probe_start("endt");
    probe_str("f", q100_phase_name);
    probe_u32("idle", q100_idles);
    probe_u32("ms", GetTickCount() - q100_phase_start);
    probe_end();
    q100_make_tag();
    q100_dump_none(q100_tag);
}

/* Until the loop has ended and settled, or never began, or ran too long. */
static void q100_pump_loop(DWORD most)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        DWORD now;

        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        now = GetTickCount();
        if (q100_exits > 0 && now - q100_exit_tick >= Q100_SETTLE_MS) {
            return;
        }
        if (q100_enters == 0 && now - start >= Q100_LOOP_START_MS) {
            probe_start("noloop");
            probe_str("f", q100_phase_name);
            probe_end();
            return;
        }
        if (now - start >= most) {
            probe_start("toolong");
            probe_str("f", q100_phase_name);
            probe_end();
            return;
        }
        Sleep(10);
    }
}

/* a in front, and no menu window of this thread left showing from before. */
static void q100_ready(void)
{
    probe_quiet++;
    SetForegroundWindow(q100_a);
    q100_pump(100);
    probe_quiet--;
    if (q100_count_own() != 0) {
        probe_start("left");
        probe_u32("v", q100_count_own());
        probe_end();
        q100_escape_all();
        q100_pump_quiet(300);
    }
    probe_in_park();
}

#define Q100_OPEN_ALT 0
#define Q100_OPEN_CLICK 1

static void q100_bar_phase(const char *name, const Q100Step *script, int how, BYTE key,
                           DWORD step_ms, DWORD most)
{
    if (q100_too_late(name)) {
        return;
    }
    q100_ready();
    q100_phase_begin(name, script, step_ms);
    probe_in_watch(most - 500);
    if (how == Q100_OPEN_ALT) {
        probe_in_chord(VK_MENU, key);
    } else {
        q100_click_item(M_BAR, key, 0);
    }
    q100_pump_loop(most);
    probe_in_watch_off();
    q100_phase_end();
}

static void q100_track_phase(const char *name, const Q100Step *script, int menu, int x, int y)
{
    BOOL result;
    DWORD error;

    if (q100_too_late(name)) {
        return;
    }
    q100_ready();
    q100_phase_begin(name, script, Q100_STEP_MS);
    if (q100_track_ex == NULL) {
        q100_missing("tpm", "TrackPopupMenuEx");
        q100_phase_end();
        return;
    }
    probe_in_watch(Q100_PHASE_MS);
    q100_arm();
    result = q100_track_ex(q100_menus[menu], TPM_LEFTALIGN | Q100_TPM_RETURNCMD, x, y, q100_a,
                           NULL);
    error = GetLastError();
    probe_in_watch_off();
    q100_pump(Q100_SETTLE_MS);
    probe_start("tpm");
    probe_str("f", name);
    probe_hex("r", (DWORD) result);
    q100_err("e", error);
    probe_u32("named", q100_named);
    probe_end();
    q100_phase_end();
}

/* ---- templates in memory ------------------------------------------------------------------ */

#define Q100_TPL_BYTES 0x1400UL

static DWORD q100_tpl_store[Q100_TPL_BYTES / 4];
static DWORD q100_tpl_data[Q100_TPL_BYTES / 4];
static DWORD q100_tpl_length;

static void q100_tpl_begin(void)
{
    probe_zero(q100_tpl_store, sizeof(q100_tpl_store));
    q100_tpl_length = 0;
}

static void q100_tpl_word(DWORD value)
{
    BYTE *bytes = (BYTE *) q100_tpl_store;

    if (q100_tpl_length + 2 <= sizeof(q100_tpl_store)) {
        bytes[q100_tpl_length] = (BYTE) value;
        bytes[q100_tpl_length + 1] = (BYTE) (value >> 8);
    }
    q100_tpl_length += 2;
}

static void q100_tpl_dword(DWORD value)
{
    q100_tpl_word(value & 0xFFFF);
    q100_tpl_word(value >> 16);
}

static void q100_tpl_text(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        q100_tpl_word((BYTE) text[index]);
    }
    q100_tpl_word(0);
}

/* @p length letters a, b, c ... as Unicode, and the terminator. */
static void q100_tpl_letters(DWORD length)
{
    DWORD index;

    for (index = 0; index < length; index++) {
        q100_tpl_word((DWORD) ('a' + index % 26));
    }
    q100_tpl_word(0);
}

static void q100_tpl_align(void)
{
    if (q100_tpl_length & 2) {
        q100_tpl_word(0);
    }
}

/*
 * A version 0 bar of popups "P00", "P01" ... of up to 50 items of 8 letters
 * each, as few as reach @p size bytes (22 bytes an item).
 */
static void q100_tpl_v0(DWORD size)
{
    DWORD child = 4 + 2 * (8 + 1);
    DWORD head = 2 + 2 * 4;
    DWORD items = 1;
    DWORD popups = 1;
    DWORD popup;
    DWORD id = 1;

    for (;;) {
        popups = (items + 49) / 50;
        if (4 + popups * head + items * child >= size || items >= 200) {
            break;
        }
        items++;
    }
    q100_tpl_begin();
    q100_tpl_word(0);
    q100_tpl_word(0);
    for (popup = 0; popup < popups; popup++) {
        DWORD count = items - popup * 50 < 50 ? items - popup * 50 : 50;
        DWORD item;
        char name[4];

        name[0] = 'P';
        name[1] = (char) ('0' + popup / 10);
        name[2] = (char) ('0' + popup % 10);
        name[3] = '\0';
        q100_tpl_word(MF_POPUP | (popup + 1 == popups ? MF_END : 0));
        q100_tpl_text(name);
        for (item = 0; item < count; item++) {
            q100_tpl_word(item + 1 == count ? MF_END : 0);
            q100_tpl_word(id);
            id++;
            q100_tpl_letters(8);
        }
    }
}

/* MENUEX_TEMPLATE_ITEM: type, state, id, resinfo, text, DWORD-aligned, a popup's help id. */
static void q100_tpl_ex(DWORD id, DWORD resinfo, const char *text, DWORD help)
{
    q100_tpl_dword(0);
    q100_tpl_dword(0);
    q100_tpl_dword(id);
    q100_tpl_word(resinfo);
    q100_tpl_text(text);
    q100_tpl_align();
    if (resinfo & Q100_MENUEX_POPUP) {
        q100_tpl_dword(help);
    }
}

/*
 * A MENUEX bar of one popup "&P0" holding as many items "&I" plus 8 letters
 * (32 bytes an item) as reach @p size bytes; its items start right after
 * the header, where wOffset 4 puts them, so the reader's handling of wOffset
 * plays no part.
 */
static void q100_tpl_x(DWORD size)
{
    DWORD items = 1;
    DWORD item;

    while (8 + 28 + items * 32 < size && items < 140) {
        items++;
    }
    q100_tpl_begin();
    q100_tpl_word(1);
    q100_tpl_word(4);
    q100_tpl_dword(900);
    q100_tpl_ex(100, Q100_MENUEX_POPUP | Q100_MENUEX_END, "&P0", 1001);
    for (item = 0; item < items; item++) {
        q100_tpl_dword(0);
        q100_tpl_dword(0);
        q100_tpl_dword(101 + item);
        q100_tpl_word(item + 1 == items ? Q100_MENUEX_END : 0);
        q100_tpl_word('&');
        q100_tpl_word('I');
        q100_tpl_letters(6);
        q100_tpl_align();
    }
}

/* The template where its last byte is the last of committed memory, the next page reserved. */
static const BYTE *q100_tpl_page_end(BYTE **base_out)
{
    DWORD size = q100_tpl_length;
    DWORD pages = (size + 4095) / 4096;
    const BYTE *source = (const BYTE *) q100_tpl_store;
    BYTE *base;
    BYTE *at;
    DWORD index;

    *base_out = NULL;
    if (size == 0 || size > sizeof(q100_tpl_store)) {
        return NULL;
    }
    base = (BYTE *) VirtualAlloc(NULL, (pages + 1) * 4096, MEM_RESERVE, PAGE_NOACCESS);
    if (base == NULL || VirtualAlloc(base, pages * 4096, MEM_COMMIT, PAGE_READWRITE) == NULL) {
        return NULL;
    }
    at = base + pages * 4096 - size;
    for (index = 0; index < size; index++) {
        at[index] = source[index];
    }
    *base_out = base;
    return at;
}

/* The template at the start of an array of this program's own data. */
static const BYTE *q100_tpl_in_data(void)
{
    BYTE *to = (BYTE *) q100_tpl_data;
    const BYTE *from = (const BYTE *) q100_tpl_store;
    DWORD index;

    if (q100_tpl_length == 0 || q100_tpl_length > sizeof(q100_tpl_data)) {
        return NULL;
    }
    for (index = 0; index < q100_tpl_length; index++) {
        to[index] = from[index];
    }
    return to;
}

/* What a load gave: the answer, the last error, the top items and the first popup's. */
typedef struct Q100Load
{
    DWORD size;
    DWORD placed;
    DWORD loaded;
    DWORD error;
    long count;
    long inner;
} Q100Load;

/*
 * A template of @p size bytes, version 0 (@p ex 0) or MENUEX, in this
 * program's data (@p at_end 0) or ending a committed page, loaded by
 * LoadMenuIndirectA with the last error set to a mark first.
 */
static void q100_tpl_load(DWORD size, int ex, int at_end, Q100Load *load)
{
    const BYTE *at;
    BYTE *base = NULL;
    HMENU menu = NULL;

    if (ex) {
        q100_tpl_x(size);
    } else {
        q100_tpl_v0(size);
    }
    load->size = q100_tpl_length;
    load->loaded = 0;
    load->error = 0xFFFFFFFFUL;
    load->count = -1;
    load->inner = -1;
    at = at_end ? q100_tpl_page_end(&base) : q100_tpl_in_data();
    load->placed = at != NULL;
    if (at != NULL && q100_indirect != NULL) {
        q100_arm();
        menu = q100_indirect(at);
        load->error = GetLastError();
        load->loaded = menu != NULL;
    }
    if (menu != NULL) {
        load->count = (long) GetMenuItemCount(menu);
        load->inner = (long) GetMenuItemCount(GetSubMenu(menu, 0));
        DestroyMenu(menu);
    }
    if (base != NULL) {
        VirtualFree(base, 0, MEM_RELEASE);
    }
}

static void q100_tpl_name(char *name, DWORD cap, DWORD size, int ex, int at_end)
{
    DWORD length = q100_cat(name, 0, cap, ex ? "x" : "v");

    length = q100_cat_u32(name, length, cap, size);
    q100_cat(name, length, cap, at_end ? "p" : "d");
}

static void q100_load_line(const char *tag, const char *name, const Q100Load *load)
{
    probe_start(tag);
    probe_str("f", name);
    probe_u32("sz", load->size);
    probe_u32("pl", load->placed);
    probe_u32("r", load->loaded);
    q100_err("e", load->error);
    probe_s32("n", load->count);
    probe_s32("sub", load->inner);
    probe_end();
}

/*
 * The child's cases: Q82MEX's 360 bytes ending a page and Q96RISK's 3.9 KB
 * in data, and each in the other place, so the child's answers meet the
 * parent's for the same templates.
 */
#define Q100_KID_CASES 4
#define Q100_MAP_NAME "W95T_Q100MENU"
#define Q100_MAP_SLOTS 32
#define Q100_KID_MARK 0x64000000UL
#define Q100_KID_GUARD_CODE 0x64DE0000UL
#define Q100_KID_WAIT_MS 5000
#define Q100_KID_LIFE_MS 4000
#define Q100_KID_TEMPLATES 1

static const DWORD q100_kid_sizes[Q100_KID_CASES] = {360, 360, 3900, 3900};
static const BYTE q100_kid_ends[Q100_KID_CASES] = {1, 0, 1, 0};
static DWORD *q100_kid_slots;
static DWORD q100_kid_role;

static void q100_kid_put(DWORD slot, DWORD value)
{
    if (q100_kid_slots != NULL && slot < Q100_MAP_SLOTS) {
        q100_kid_slots[slot] = value;
    }
}

/* Every child ends itself, whatever call it is stuck in. */
static DWORD WINAPI q100_kid_guard(LPVOID parameter)
{
    (void) parameter;
    Sleep(Q100_KID_LIFE_MS);
    ExitProcess(Q100_KID_GUARD_CODE | q100_kid_role);
    return 0;
}

/*
 * A child (/q100kid N, N written and read in hex) writes slot 1 as it starts
 * and slot 0 as it ends, and six slots a case from slot 2; it writes no line.
 */
static void q100_kid(DWORD role)
{
    HANDLE map;
    HANDLE guard;
    DWORD id;
    DWORD index;

    q100_kid_role = role;
    guard = CreateThread(NULL, 0, q100_kid_guard, NULL, 0, &id);
    if (guard != NULL) {
        CloseHandle(guard);
    }
    map = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096, Q100_MAP_NAME);
    if (map != NULL) {
        q100_kid_slots = (DWORD *) MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0);
    }
    q100_kid_put(1, Q100_KID_MARK | role);
    q100_bind(1);
    if (role == Q100_KID_TEMPLATES) {
        for (index = 0; index < Q100_KID_CASES; index++) {
            Q100Load load;
            DWORD slot = 2 + index * 6;

            q100_tpl_load(q100_kid_sizes[index], 0, q100_kid_ends[index], &load);
            q100_kid_put(slot, load.size);
            q100_kid_put(slot + 1, load.placed);
            q100_kid_put(slot + 2, load.loaded);
            q100_kid_put(slot + 3, load.error);
            q100_kid_put(slot + 4, (DWORD) load.count);
            q100_kid_put(slot + 5, (DWORD) load.inner);
        }
    }
    q100_kid_put(0, Q100_KID_MARK | role);
    ExitProcess(Q100_KID_MARK | role);
}

/* This program again with "/q100kid N", N in hex; its exit code, and whether it was ended. */
static DWORD q100_kid_run(DWORD role, int *ended)
{
    char arguments[24];
    PROCESS_INFORMATION process;
    DWORD length;
    DWORD code = 0;

    *ended = 0;
    length = q100_cat(arguments, 0, sizeof(arguments), Q100_KID_WORD " ");
    q100_cat_hex(arguments, length, sizeof(arguments), role);
    if (!probe_spawn_self(arguments, &process)) {
        return 0;
    }
    if (WaitForSingleObject(process.hProcess, Q100_KID_WAIT_MS) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, 3000);
        *ended = 1;
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}

/* ---- the menus and the windows ------------------------------------------------------------ */

static HMENU q100_popup_of(int index)
{
    q100_menus[index] = CreatePopupMenu();
    return q100_menus[index];
}

/* File's tree, or TrackPopupMenuEx's with ids 1000 higher, as Q82MENU has them. */
static void q100_build_tree(int first, int second, int third, UINT base)
{
    HMENU more = q100_popup_of(third);
    HMENU open = q100_popup_of(second);
    HMENU file = q100_popup_of(first);

    AppendMenuA(more, MF_STRING, base + 20, "&Deep");
    AppendMenuA(more, MF_STRING, base + 21, "D&eeper");
    AppendMenuA(more, MF_STRING, base + 22, "&Gamma");
    AppendMenuA(more, MF_STRING, base + 23, "&Kappa");
    AppendMenuA(more, MF_STRING, base + 24, "&Sigma");
    AppendMenuA(open, MF_STRING, base + 10, "&Text");
    AppendMenuA(open, MF_POPUP, (UINT) more, "&More");
    AppendMenuA(open, MF_STRING, base + 11, "&Last");
    AppendMenuA(open, MF_STRING, base + 12, "&Fourth");
    AppendMenuA(open, MF_STRING, base + 13, "F&ifth");
    AppendMenuA(open, MF_STRING, base + 14, "&Yankee");
    AppendMenuA(file, MF_STRING, base + 0, "&New");
    AppendMenuA(file, MF_POPUP, (UINT) open, "&Open");
    AppendMenuA(file, MF_STRING, base + 2, "&Save");
    AppendMenuA(file, MF_STRING, base + 3, "&Close");
}

/*
 * Q82MENU's File and Edit, and with @p draw Q82MDRW's Draw (owner-drawn, its
 * third item a submenu: width case d2b, draw2 as Q82MDRW built it); the tree
 * TrackPopupMenuEx shows.
 */
static void q100_build_menus(int draw)
{
    HMENU menu;

    q100_build_tree(M_FILE, M_OPEN, M_MORE, 1100);
    q100_build_tree(M_T1, M_T2, M_T3, 2100);
    menu = q100_popup_of(M_EDIT);
    AppendMenuA(menu, MF_STRING, 1200, "&Undo");
    AppendMenuA(menu, MF_STRING, 1201, "Cu&t");
    AppendMenuA(menu, MF_STRING, 1202, "&Copy");
    if (draw) {
        q100_menus[M_DRAW2] = q100_case_build(Q100_CASE_D2B);
        menu = q100_popup_of(M_DRAW);
        AppendMenuA(menu, MF_OWNERDRAW, 1300, (LPCSTR) 0xD0);
        AppendMenuA(menu, MF_OWNERDRAW, 1301, (LPCSTR) 0xD1);
        AppendMenuA(menu, MF_OWNERDRAW | MF_POPUP, (UINT) q100_menus[M_DRAW2], (LPCSTR) 0xD2);
        AppendMenuA(menu, MF_OWNERDRAW | MF_GRAYED | MF_CHECKED, 1303, (LPCSTR) 0xD3);
    }
    menu = CreateMenu();
    q100_menus[M_BAR] = menu;
    AppendMenuA(menu, MF_POPUP, (UINT) q100_menus[M_FILE], "&File");
    AppendMenuA(menu, MF_POPUP, (UINT) q100_menus[M_EDIT], "&Edit");
    if (draw) {
        AppendMenuA(menu, MF_POPUP, (UINT) q100_menus[M_DRAW], "&Draw");
    }
}

static void q100_register(void)
{
    WNDCLASSA kind;

    probe_zero(&kind, sizeof(kind));
    kind.lpfnWndProc = q100_proc;
    kind.hInstance = q100_instance;
    kind.hCursor = LoadCursorA(NULL, IDC_ARROW);
    kind.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    kind.lpszClassName = Q100_CLASS;
    RegisterClassA(&kind);
    kind.lpfnWndProc = q100_m_proc;
    kind.lpszClassName = Q100_CLASS_M;
    RegisterClassA(&kind);
    kind.lpfnWndProc = q100_b_proc;
    kind.lpszClassName = Q100_CLASS_B;
    RegisterClassA(&kind);
}

/* Window a with its bar, in front; its system menu its own; its bar read under @p tag. */
static int q100_window_a(const char *tag)
{
    static const BYTE bar_only[3] = {M_BAR, 0, 0};

    probe_quiet++;
    q100_a = CreateWindowExA(0, Q100_CLASS, "Q100", WS_OVERLAPPEDWINDOW, 20, 20, 320, 240, NULL,
                             q100_menus[M_BAR], q100_instance, NULL);
    if (q100_a != NULL) {
        probe_name_window(q100_a, "a");
        q100_menus[M_SYS] = GetSystemMenu(q100_a, FALSE);
        ShowWindow(q100_a, SW_SHOW);
        UpdateWindow(q100_a);
        SetForegroundWindow(q100_a);
        q100_pump(400);
    }
    probe_quiet--;
    probe_check(q100_a != NULL && q100_menus[M_MORE] != NULL && q100_menus[M_BAR] != NULL,
                "created");
    if (q100_a == NULL) {
        return 0;
    }
    q100_tokens();
    q100_phase_name = tag;
    q100_dumped = 0;
    q100_dump(tag, bar_only);
    return 1;
}

static void q100_window_a_end(void)
{
    probe_phase("close");
    probe_quiet++;
    if (q100_a != NULL) {
        DestroyWindow(q100_a);
    }
    q100_pump(200);
    probe_quiet--;
    probe_check(q100_a == NULL || !IsWindow(q100_a), "closed");
    q100_a = NULL;
    /* The bar went with a; the tree TrackPopupMenuEx showed is this probe's to free. */
    if (q100_menus[M_T1] != NULL) {
        DestroyMenu(q100_menus[M_T1]);
        q100_menus[M_T1] = NULL;
    }
}

/* ---- Q100MENU: whose the hidden windows are, the least sizes, the templates ------------- */

typedef struct Q100Style
{
    const char *name;
    DWORD style;
    DWORD ex;
    BYTE bar;
} Q100Style;

/* Each frame and caption Windows 95 draws, sizable or not, with and without a bar. */
static const Q100Style q100_styles[] = {
    {"ovl", WS_OVERLAPPEDWINDOW, 0, 0},
    {"ovlm", WS_OVERLAPPEDWINDOW, 0, 1},
    {"cap", WS_CAPTION | WS_SYSMENU, 0, 0},
    {"capm", WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, 0, 0},
    {"capn", WS_POPUP | WS_CAPTION, 0, 0},
    {"dlgf", WS_POPUP | WS_CAPTION | WS_SYSMENU, WS_EX_DLGMODALFRAME, 0},
    {"thk", WS_POPUP | WS_THICKFRAME, 0, 0},
    {"thkc", WS_POPUP | WS_THICKFRAME | WS_CAPTION, 0, 0},
    {"bdr", WS_POPUP | WS_BORDER, 0, 0},
    {"pop", WS_POPUP, 0, 0},
    {"tool", WS_OVERLAPPEDWINDOW, WS_EX_TOOLWINDOW, 0},
};

#define Q100_STYLES (sizeof(q100_styles) / sizeof(q100_styles[0]))

static const char *const q100_mm_names[3] = {"d", "1", "b"};

static void q100_mm_line(const char *name, const char *kind, HWND window, int positioned)
{
    RECT rect;
    RECT client;

    probe_zero(&rect, sizeof(rect));
    probe_zero(&client, sizeof(client));
    if (window != NULL) {
        GetWindowRect(window, &rect);
        GetClientRect(window, &client);
    }
    probe_start("ms");
    probe_str("f", name);
    probe_str("k", kind);
    probe_point("got", rect.right - rect.left, rect.bottom - rect.top);
    probe_u32("g", q100_mm_gets);
    probe_point("in", q100_mm_in.x, q100_mm_in.y);
    if (positioned) {
        probe_point("wp", q100_mm_ask.cx, q100_mm_ask.cy);
        probe_point("wq", q100_mm_back.cx, q100_mm_back.cy);
    }
    probe_str("q", q100_mm_seq[0] != '\0' ? q100_mm_seq : "-");
    probe_point("cl", client.right, client.bottom);
    probe_end();
}

/*
 * Each style made 60 by 10 by CreateWindowExA, then 300 by 200 and 60 by 10
 * again by SetWindowPos, its WM_GETMINMAXINFO left alone, answered 1 by 1 or
 * 200 by 150 (defproc.c's on_windowposchanging holds a sizable window to the
 * answer and others to nothing).
 */
static void q100_min_sizes(void)
{
    DWORD style;
    int mode;

    if (q100_too_late("minsize")) {
        return;
    }
    probe_phase("minsize");
    probe_start("met");
    probe_s32("cxmt", GetSystemMetrics(SM_CXMINTRACK));
    probe_s32("cymt", GetSystemMetrics(SM_CYMINTRACK));
    probe_s32("cxmin", GetSystemMetrics(SM_CXMIN));
    probe_s32("cymin", GetSystemMetrics(SM_CYMIN));
    probe_s32("cyc", GetSystemMetrics(SM_CYCAPTION));
    probe_s32("cym", GetSystemMetrics(SM_CYMENU));
    probe_s32("cxf", GetSystemMetrics(SM_CXFRAME));
    probe_s32("cxs", GetSystemMetrics(SM_CXSIZE));
    probe_end();
    for (style = 0; style < Q100_STYLES; style++) {
        for (mode = 0; mode < 3; mode++) {
            const Q100Style *one = &q100_styles[style];
            HMENU bar = NULL;
            HWND window;
            char name[12];
            DWORD length;

            length = q100_cat(name, 0, sizeof(name), one->name);
            length = q100_cat(name, length, sizeof(name), ".");
            q100_cat(name, length, sizeof(name), q100_mm_names[mode]);
            if (one->bar) {
                bar = CreateMenu();
                AppendMenuA(bar, MF_STRING, 1, "&One");
                AppendMenuA(bar, MF_STRING, 2, "&Two");
            }
            q100_mm_mode = mode;
            q100_mm_reset();
            q100_mm_on = 1;
            window = CreateWindowExA(one->ex, Q100_CLASS_M, "Q100E", one->style, 300, 250, 60, 10,
                                     NULL, bar, q100_instance, NULL);
            q100_mm_line(name, "cr", window, 0);
            if (window == NULL) {
                q100_mm_on = 0;
                if (bar != NULL) {
                    DestroyMenu(bar);
                }
                continue;
            }
            ShowWindow(window, SW_SHOWNOACTIVATE);
            UpdateWindow(window);
            SetWindowPos(window, NULL, 0, 0, 300, 200, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            q100_mm_reset();
            SetWindowPos(window, NULL, 0, 0, 60, 10, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            q100_mm_line(name, "sm", window, 1);
            q100_mm_on = 0;
            DestroyWindow(window);
            q100_pump_quiet(20);
        }
    }
}

/*
 * The last error LoadMenuIndirectA leaves (resource.c's "last error kept"):
 * every size in both places, version 0 and MENUEX, the first case again at
 * the end in case a first call differs; then a child does four of them.
 */
static void q100_templates(void)
{
    static const DWORD sizes[6] = {72, 360, 1000, 2000, 3900, 4400};
    HANDLE map;
    DWORD *slots = NULL;
    DWORD start;
    DWORD code;
    DWORD index;
    int ex;
    int at_end;
    int ended;
    Q100Load load;
    char name[12];

    if (q100_too_late("tpl")) {
        return;
    }
    probe_phase("tpl");
    for (ex = 0; ex < 2; ex++) {
        for (index = 0; index < 6; index++) {
            for (at_end = 0; at_end < 2; at_end++) {
                q100_tpl_name(name, sizeof(name), sizes[index], ex, at_end);
                q100_tpl_load(sizes[index], ex, at_end, &load);
                q100_load_line("ldt", name, &load);
            }
        }
    }
    q100_tpl_load(sizes[0], 0, 0, &load);
    q100_load_line("ldt", "v72d.2", &load);
    if (q100_too_late("tplkid")) {
        return;
    }
    map = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096, Q100_MAP_NAME);
    if (map != NULL) {
        slots = (DWORD *) MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0);
    }
    for (index = 0; slots != NULL && index < Q100_MAP_SLOTS; index++) {
        slots[index] = 0;
    }
    start = GetTickCount();
    code = q100_kid_run(Q100_KID_TEMPLATES, &ended);
    probe_start("kid");
    probe_str("f", "tpl");
    probe_hex("x", code);
    probe_u32("ended", (DWORD) ended);
    probe_u32("s", (GetTickCount() - start + 500) / 1000);
    probe_set("map", slots);
    probe_u32("st", (DWORD) (slots != NULL && slots[1] == (Q100_KID_MARK | Q100_KID_TEMPLATES)));
    probe_u32("dn", (DWORD) (slots != NULL && slots[0] == (Q100_KID_MARK | Q100_KID_TEMPLATES)));
    probe_end();
    for (index = 0; slots != NULL && index < Q100_KID_CASES; index++) {
        DWORD slot = 2 + index * 6;

        load.size = slots[slot];
        load.placed = slots[slot + 1];
        load.loaded = slots[slot + 2];
        load.error = slots[slot + 3];
        load.count = (long) slots[slot + 4];
        load.inner = (long) slots[slot + 5];
        q100_tpl_name(name, sizeof(name), q100_kid_sizes[index], 0, q100_kid_ends[index]);
        q100_load_line("ldk", name, &load);
    }
    if (slots != NULL) {
        UnmapViewOfFile(slots);
    }
    if (map != NULL) {
        CloseHandle(map);
    }
}

static void q100_main_mode(void)
{
    q100_find_system();
    q100_hidden("start");
    q100_who_lines("start");
    q100_min_sizes();
    q100_templates();
}

/* ---- Q100MGRY: grayed and disabled popup items, HiliteMenuItem off the bar ------------- */

#define S_DOWN S_KEY(VK_DOWN), S_PAUSE(15)

/* TrackPopupMenuEx opens ga with nothing selected: n Downs select item n - 1. */
static const Q100Step q100_s_gent[] = {
    S_WAIT(1), S_DOWN, S_DOWN, S_DUMP(M_GA, 0, 0), S_KEY(VK_RETURN), S_PAUSE(40),
    S_DUMP(M_GA, 0, 0), S_QUIT,
};

static const Q100Step q100_s_gclk[] = {
    S_WAIT(1), S_DUMP(M_GA, 0, 0), S_CLICK(M_GA, 1, 1), S_PAUSE(60), S_DUMP(M_GA, 0, 0), S_QUIT,
};

static const Q100Step q100_s_ghov[] = {
    S_WAIT(1), S_DUMP(M_GA, 0, 0), S_MOVE(M_GA, 1, 1), S_PAUSE(80), S_DUMP(M_GA, 0, 0), S_QUIT,
};

static const Q100Step q100_s_drgt[] = {
    S_WAIT(1),       S_DOWN,      S_DOWN,             S_DOWN, S_DUMP(M_GA, 0, 0),
    S_KEY(VK_RIGHT), S_PAUSE(40), S_DUMP(M_GA, 0, 0), S_QUIT,
};

static const Q100Step q100_s_dent[] = {
    S_WAIT(1),        S_DOWN,      S_DOWN,             S_DOWN, S_DUMP(M_GA, 0, 0),
    S_KEY(VK_RETURN), S_PAUSE(40), S_DUMP(M_GA, 0, 0), S_QUIT,
};

static const Q100Step q100_s_dclk[] = {
    S_WAIT(1), S_DUMP(M_GA, 0, 0), S_CLICK(M_GA, 2, 1), S_PAUSE(60), S_DUMP(M_GA, 0, 0), S_QUIT,
};

static const Q100Step q100_s_dhov[] = {
    S_WAIT(1), S_DUMP(M_GA, 0, 0), S_MOVE(M_GA, 2, 1), S_PAUSE(80), S_DUMP(M_GA, 0, 0), S_QUIT,
};

static const Q100Step q100_s_dcmd[] = {
    S_WAIT(1),          S_DOWN,           S_DOWN,      S_DOWN,             S_DOWN, S_DOWN,
    S_DUMP(M_GA, 0, 0), S_KEY(VK_RETURN), S_PAUSE(40), S_DUMP(M_GA, 0, 0), S_QUIT,
};

static const Q100Step q100_s_gcmd[] = {
    S_WAIT(1),          S_DOWN, S_DOWN,           S_DOWN,      S_DOWN,             S_DOWN,
    S_DOWN,             S_DUMP(M_GA, 0, 0), S_KEY(VK_RETURN), S_PAUSE(40), S_DUMP(M_GA, 0, 0),
    S_QUIT,
};

/* A shown level: HiliteMenuItem on its third item, where Down goes next, and back. */
static const Q100Step q100_s_hshow[] = {
    S_WAIT(1),        S_PC,         S_HILITE(M_T1, 2, 1), S_PAUSE(20), S_PC,
    S_KEY(VK_DOWN),   S_PAUSE(30),  S_STATES(M_T1),       S_PC,        S_HILITE(M_T1, 2, 0),
    S_PAUSE(20),      S_PC,         S_STATES(M_T1),       S_QUIT,
};

static const Q100Step q100_s_hbar[] = {
    S_WAIT(1),        S_PC,          S_HILITE(M_FILE, 2, 1), S_PAUSE(20), S_PC,
    S_KEY(VK_DOWN),   S_PAUSE(30),   S_STATES(M_FILE),       S_PC,        S_HILITE(M_FILE, 2, 0),
    S_PAUSE(20),      S_PC,          S_STATES(M_FILE),       S_QUIT,
};

/*
 * Submenus enabled, grayed and only disabled, a command, and a command only
 * disabled and one grayed (menu_track.c's open_submenu and choose).
 */
static void q100_build_ga(void)
{
    HMENU menu = q100_popup_of(M_GA);
    HMENU one = q100_popup_of(M_GS1);
    HMENU two = q100_popup_of(M_GS2);
    HMENU three = q100_popup_of(M_GS3);

    AppendMenuA(one, MF_STRING, 1611, "One");
    AppendMenuA(two, MF_STRING, 1612, "Two");
    AppendMenuA(three, MF_STRING, 1613, "Three");
    AppendMenuA(menu, MF_POPUP, (UINT) one, "&Normal sub");
    AppendMenuA(menu, MF_POPUP | MF_GRAYED, (UINT) two, "&Grayed sub");
    AppendMenuA(menu, MF_POPUP | MF_DISABLED, (UINT) three, "&Disabled sub");
    AppendMenuA(menu, MF_STRING, 1614, "&Plain");
    AppendMenuA(menu, MF_STRING | MF_DISABLED, 1615, "Disabled &cmd");
    AppendMenuA(menu, MF_STRING | MF_GRAYED, 1616, "Grayed c&md");
}

/* HiliteMenuItem for @p window, the answer and the menu's first six states after. */
static void q100_hil(const char *tag, HWND window, int index, UINT item, int on)
{
    char first[24];
    char second[24];
    BOOL result = FALSE;
    DWORD error;

    q100_arm();
    if (q100_hilite != NULL) {
        result = q100_hilite(window, q100_menus[index], item,
                             MF_BYPOSITION | (on ? MF_HILITE : MF_UNHILITE));
    }
    error = GetLastError();
    q100_states_text(q100_menus[index], 0, first, sizeof(first));
    q100_states_text(q100_menus[index], 3, second, sizeof(second));
    probe_start("hil");
    probe_str("f", tag);
    probe_str("w", q100_wname(window));
    probe_str("m", q100_menu_names[index]);
    probe_u32("i", item);
    probe_u32("on", (DWORD) on);
    probe_u32("r", (DWORD) result);
    q100_err("e", error);
    probe_str("s", first);
    probe_str("t", second);
    probe_end();
}

/*
 * HiliteMenuItem on menus no window shows as its bar: a's File, hidden; a
 * popup that belongs to nothing; e's bar asked through a and through e; then
 * a shown level from TrackPopupMenuEx and from a's bar (menu_info.c:135; on
 * a's own bar Q96MENU2 saw WM_MENUSELECT first and the item drawn at once).
 */
static void q100_hilite_cases(void)
{
    if (q100_hilite == NULL) {
        q100_missing("hil", "HiliteMenuItem");
        return;
    }
    if (!q100_too_late("hpop")) {
        q100_ready();
        probe_phase("hpop");
        q100_hil("hpop.1", q100_a, M_FILE, 1, 1);
        q100_pump(150);
        q100_hil("hpop.2", q100_a, M_FILE, 1, 0);
        q100_pump(150);
    }
    if (!q100_too_late("hfree")) {
        probe_phase("hfree");
        q100_hil("hfree.1", q100_a, M_FREE, 0, 1);
        q100_pump(150);
        q100_hil("hfree.2", q100_a, M_FREE, 0, 0);
        q100_pump(150);
    }
    if (!q100_too_late("hebar")) {
        probe_quiet++;
        q100_e = CreateWindowExA(0, Q100_CLASS, "Q100E", WS_OVERLAPPEDWINDOW, 360, 20, 260, 120,
                                 NULL, q100_menus[M_EBAR], q100_instance, NULL);
        if (q100_e != NULL) {
            ShowWindow(q100_e, SW_SHOWNOACTIVATE);
            UpdateWindow(q100_e);
        }
        q100_pump(200);
        probe_quiet--;
        if (q100_e == NULL) {
            q100_missing("hil", "window");
        } else {
            probe_name_window(q100_e, "e");
            probe_phase("hebar");
            q100_bar_crc("he.0", q100_e, M_EBAR);
            q100_hil("he.1", q100_a, M_EBAR, 1, 1);
            q100_pump(150);
            q100_bar_crc("he.1", q100_e, M_EBAR);
            q100_hil("he.2", q100_a, M_EBAR, 1, 0);
            q100_pump(150);
            q100_bar_crc("he.2", q100_e, M_EBAR);
            q100_hil("he.3", q100_e, M_EBAR, 1, 1);
            q100_pump(150);
            q100_bar_crc("he.3", q100_e, M_EBAR);
            q100_hil("he.4", q100_e, M_EBAR, 1, 0);
            q100_pump(150);
            q100_bar_crc("he.4", q100_e, M_EBAR);
            probe_quiet++;
            DestroyWindow(q100_e);
            q100_pump(100);
            probe_quiet--;
            q100_menus[M_EBAR] = NULL;
            /* Windows 95 hands a gone window's handle on; a is the one name kept. */
            probe_forget_windows(1);
        }
        q100_e = NULL;
    }
    q100_track_phase("hshow", q100_s_hshow, M_T1, 100, 100);
    q100_bar_phase("hbar", q100_s_hbar, Q100_OPEN_ALT, 'F', Q100_STEP_MS, Q100_PHASE_MS);
}

static void q100_gray_mode(void)
{
    HMENU menu;

    q100_build_menus(0);
    q100_build_ga();
    menu = q100_popup_of(M_FREE);
    AppendMenuA(menu, MF_STRING, 1701, "&Alpha");
    AppendMenuA(menu, MF_STRING, 1702, "&Beta");
    AppendMenuA(menu, MF_STRING, 1703, "&Gamma");
    menu = CreateMenu();
    q100_menus[M_EBAR] = menu;
    AppendMenuA(menu, MF_STRING, 1711, "&One");
    AppendMenuA(menu, MF_STRING, 1712, "&Two");
    AppendMenuA(menu, MF_STRING, 1713, "T&hree");
    q100_find_system();
    if (!q100_window_a("start")) {
        return;
    }
    q100_track_phase("gent", q100_s_gent, M_GA, 100, 100);
    q100_track_phase("gclk", q100_s_gclk, M_GA, 100, 100);
    q100_track_phase("ghov", q100_s_ghov, M_GA, 100, 100);
    q100_track_phase("drgt", q100_s_drgt, M_GA, 100, 100);
    q100_track_phase("dent", q100_s_dent, M_GA, 100, 100);
    q100_track_phase("dclk", q100_s_dclk, M_GA, 100, 100);
    q100_track_phase("dhov", q100_s_dhov, M_GA, 100, 100);
    q100_track_phase("dcmd", q100_s_dcmd, M_GA, 100, 100);
    q100_track_phase("gcmd", q100_s_gcmd, M_GA, 100, 100);
    q100_hilite_cases();
    q100_window_a_end();
    DestroyMenu(q100_menus[M_GA]);
    DestroyMenu(q100_menus[M_FREE]);
    if (q100_menus[M_EBAR] != NULL) {
        DestroyMenu(q100_menus[M_EBAR]);
    }
}

/* ---- Q100MLVL: the inherited left, the pointer off every level ------------------------- */

static char q100_labels[4][96];

/* @p start, then o's until the label is at least @p width pixels in the menu font. */
static void q100_label(char *text, DWORD cap, const char *start, long width)
{
    DWORD length = q100_cat(text, 0, cap, start);

    for (;;) {
        SIZE size;

        size.cx = 0;
        size.cy = 0;
        if (q100_font_dc == NULL ||
            !GetTextExtentPoint32A(q100_font_dc, text, (int) length, &size) ||
            size.cx >= width || length + 2 >= cap) {
            break;
        }
        text[length] = 'o';
        length++;
        text[length] = '\0';
    }
}

/*
 * Two trees of four levels, each level's first item opening the next, the
 * widths set by a long second label (a text-only level is its label plus 42
 * pixels in MS Sans Serif 8). Tree lv from x 400: level 2, 300 wide, fits
 * only on the left and goes there; level 3, 150 wide, fits only on the
 * right. Tree lw from x 470: level 2 the same; level 3, 80 wide, fits on
 * both sides. Level 4 is 80 wide and fits on both sides of either level 3.
 */
static void q100_build_cascades(void)
{
    HMENU lv4 = q100_popup_of(M_LV4);
    HMENU lv3 = q100_popup_of(M_LV3);
    HMENU lv2 = q100_popup_of(M_LV2);
    HMENU lv1 = q100_popup_of(M_LV1);
    HMENU lw4 = q100_popup_of(M_LW4);
    HMENU lw3 = q100_popup_of(M_LW3);
    HMENU lw2 = q100_popup_of(M_LW2);
    HMENU lw1 = q100_popup_of(M_LW1);

    q100_label(q100_labels[0], sizeof(q100_labels[0]), "Second level ", 258);
    q100_label(q100_labels[1], sizeof(q100_labels[1]), "Third ", 108);
    q100_label(q100_labels[2], sizeof(q100_labels[2]), "Fourth ", 38);
    q100_label(q100_labels[3], sizeof(q100_labels[3]), "Third ", 38);
    AppendMenuA(lv4, MF_STRING, 2601, "&Four");
    AppendMenuA(lv4, MF_STRING, 2602, q100_labels[2]);
    AppendMenuA(lv3, MF_POPUP, (UINT) lv4, "&Third");
    AppendMenuA(lv3, MF_STRING, 2611, q100_labels[1]);
    AppendMenuA(lv2, MF_POPUP, (UINT) lv3, "&Deeper");
    AppendMenuA(lv2, MF_STRING, 2621, q100_labels[0]);
    AppendMenuA(lv1, MF_POPUP, (UINT) lv2, "&Away");
    AppendMenuA(lw4, MF_STRING, 2631, "&Four");
    AppendMenuA(lw4, MF_STRING, 2632, q100_labels[2]);
    AppendMenuA(lw3, MF_POPUP, (UINT) lw4, "&Third");
    AppendMenuA(lw3, MF_STRING, 2641, q100_labels[3]);
    AppendMenuA(lw2, MF_POPUP, (UINT) lw3, "&Deeper");
    AppendMenuA(lw2, MF_STRING, 2651, q100_labels[0]);
    AppendMenuA(lw1, MF_POPUP, (UINT) lw2, "&Back");
}

/* Down selects level 1's popup; each Right opens the next level with its first item selected. */
static const Q100Step q100_s_lcl[] = {
    S_WAIT(1),         S_KEY(VK_DOWN), S_WAITHL(M_LV1, 0), S_KEY(VK_RIGHT),    S_WAIT(2),
    S_DUMP(M_LV1, M_LV2, 0), S_KEY(VK_RIGHT), S_WAIT(3),   S_DUMP(M_LV3, 0, 0), S_KEY(VK_RIGHT),
    S_WAIT(4),         S_DUMP(M_LV4, 0, 0), S_QUIT,
};

static const Q100Step q100_s_lboth[] = {
    S_WAIT(1),         S_KEY(VK_DOWN), S_WAITHL(M_LW1, 0), S_KEY(VK_RIGHT),    S_WAIT(2),
    S_DUMP(M_LW1, M_LW2, 0), S_KEY(VK_RIGHT), S_WAIT(3),   S_DUMP(M_LW3, 0, 0), S_KEY(VK_RIGHT),
    S_WAIT(4),         S_DUMP(M_LW4, 0, 0), S_QUIT,
};

/* File opened by a click, Save under the pointer, then the pointer off every level. */
static const Q100Step q100_s_off1[] = {
    S_WAIT(1),   S_MOVE(M_FILE, 2, 1),     S_WAITHL(M_FILE, 2), S_DUMP(M_BAR, M_FILE, 0), S_OUT(0),
    S_PAUSE(50), S_DUMP(M_BAR, M_FILE, 0), S_QUIT,
};

/* Open's child opened by resting on Open, its Last under the pointer, then off. */
static const Q100Step q100_s_off2[] = {
    S_WAIT(1),   S_MOVE(M_FILE, 1, 1), S_WAIT(2), S_MOVE(M_OPEN, 2, 2), S_WAITHL(M_OPEN, 2),
    S_DUMP(M_BAR, M_FILE, M_OPEN), S_OUT(0), S_PAUSE(50), S_DUMP(M_BAR, M_FILE, M_OPEN), S_QUIT,
};

/* File by Alt+F, Open selected by Down, the pointer never on a level, then moved. */
static const Q100Step q100_s_off3[] = {
    S_WAIT(1),   S_KEY(VK_DOWN), S_WAITHL(M_FILE, 1), S_DUMP(M_BAR, M_FILE, 0), S_OUT(0),
    S_PAUSE(50), S_DUMP(M_BAR, M_FILE, 0), S_QUIT,
};

static const Q100Step q100_s_toff1[] = {
    S_WAIT(1),   S_MOVE(M_T1, 2, 1), S_WAITHL(M_T1, 2), S_DUMP(M_T1, 0, 0), S_OUT(0), S_PAUSE(50),
    S_DUMP(M_T1, 0, 0), S_QUIT,
};

static const Q100Step q100_s_toff2[] = {
    S_WAIT(1),   S_MOVE(M_T1, 1, 1), S_WAIT(2), S_MOVE(M_T2, 2, 2), S_WAITHL(M_T2, 2),
    S_DUMP(M_T1, M_T2, 0), S_OUT(0), S_PAUSE(50), S_DUMP(M_T1, M_T2, 0), S_QUIT,
};

static void q100_level_mode(void)
{
    q100_menu_font("lvl");
    q100_build_menus(0);
    q100_build_cascades();
    q100_find_system();
    if (!q100_window_a("start")) {
        return;
    }
    q100_track_phase("lcl", q100_s_lcl, M_LV1, 400, 150);
    q100_track_phase("lboth", q100_s_lboth, M_LW1, 470, 150);
    q100_bar_phase("off1", q100_s_off1, Q100_OPEN_CLICK, 0, Q100_STEP_MS, Q100_PHASE_MS);
    q100_bar_phase("off1b", q100_s_off1, Q100_OPEN_CLICK, 0, Q100_STEP_MS, Q100_PHASE_MS);
    q100_bar_phase("off2", q100_s_off2, Q100_OPEN_CLICK, 0, Q100_STEP_MS, Q100_PHASE_MS);
    q100_bar_phase("off2b", q100_s_off2, Q100_OPEN_CLICK, 0, Q100_STEP_MS, Q100_PHASE_MS);
    q100_bar_phase("off3", q100_s_off3, Q100_OPEN_ALT, 'F', Q100_STEP_MS, Q100_PHASE_MS);
    q100_bar_phase("off3b", q100_s_off3, Q100_OPEN_ALT, 'F', Q100_STEP_MS, Q100_PHASE_MS);
    q100_track_phase("toff1", q100_s_toff1, M_T1, 100, 100);
    q100_track_phase("toff1b", q100_s_toff1, M_T1, 100, 100);
    q100_track_phase("toff2", q100_s_toff2, M_T1, 100, 100);
    q100_track_phase("toff2b", q100_s_toff2, M_T1, 100, 100);
    q100_window_a_end();
    DestroyMenu(q100_menus[M_LV1]);
    DestroyMenu(q100_menus[M_LW1]);
    q100_font_free();
}

/* ---- Q100MHOV: back onto the parent item before the sibling's close ---------------------- */

static const Q100Step q100_s_hover[] = {
    S_WAIT(1), S_GO, S_END,
};

static int q100_hv_late(void)
{
    return GetTickCount() - q100_started > Q100_LATE_MS - 2000;
}

static int q100_hv_move(const POINT *point)
{
    if (q100_hv_quit || !probe_in_front()) {
        q100_hv_misses++;
        return 0;
    }
    probe_in_move(point->x, point->y);
    return 1;
}

/* Until exactly @p levels menu windows show, or @p ms pass: the time, or 0. */
static DWORD q100_hv_wait(DWORD levels, DWORD ms)
{
    DWORD start = q100_now();

    for (;;) {
        if (q100_count_all() == levels) {
            DWORD now = q100_now();

            return now != 0 ? now : 1;
        }
        if (q100_now() - start >= ms || q100_hv_quit) {
            return 0;
        }
        Sleep(1);
    }
}

/* Until @p ms after @p since: asleep but for the last 20 ms, which are counted out. */
static void q100_hv_until(DWORD since, DWORD ms)
{
    while (!q100_hv_quit && q100_now() - since + 20 < ms) {
        Sleep(1);
    }
    while (!q100_hv_quit && q100_now() - since < ms) {
    }
}

/* The item a menu shows selected, or -1. GetMenuState sends nothing, so any thread may ask. */
static long q100_lit(int index)
{
    HMENU menu = q100_menus[index];
    int count = GetMenuItemCount(menu);
    int item;

    for (item = 0; item < count && item < Q100_ITEMS_MAX; item++) {
        if (GetMenuState(menu, (UINT) item, MF_BYPOSITION) & MF_HILITE) {
            return item;
        }
    }
    return -1;
}

/*
 * With Open's child shown and the pointer resting on Open: onto Save for d
 * ms, then back onto Open, the child never entered; whether the child closed
 * and opened again in the next 1100 ms, and what each level shows selected
 * after. Each sample starts with the child shown again.
 */
static void q100_hv_back_samples(void)
{
    static const long waits[8] = {50, 75, 100, 150, 50, 75, 100, 150};
    DWORD k;

    if (!q100_hv_move(&q100_hv_file[1]) || q100_hv_wait(2, 1500) == 0) {
        q100_hv_stop = "open";
        return;
    }
    Sleep(200);
    for (k = 0; k < 8 && !q100_hv_quit && !q100_hv_late(); k++) {
        DWORD moved;
        DWORD start;
        DWORD last = 2;

        q100_s_ready[k] = (long) q100_count_all();
        if (q100_s_ready[k] < 2 && q100_hv_wait(2, 1500) == 0) {
            q100_hv_stop = "reopen";
            break;
        }
        Sleep(100);
        q100_s_asked[k] = waits[k];
        q100_s_drop[k] = -1;
        q100_s_rise[k] = -1;
        moved = q100_now();
        q100_s_move[k] = moved;
        if (!q100_hv_move(&q100_hv_file[2])) {
            q100_hv_stop = "front";
            break;
        }
        q100_hv_until(moved, (DWORD) waits[k]);
        q100_s_second[k] = q100_now();
        q100_hv_move(&q100_hv_file[1]);
        start = q100_now();
        while (q100_now() - start < 1100 && !q100_hv_quit) {
            DWORD count = q100_count_all();

            if (count < 2 && last >= 2 && q100_s_drop[k] < 0) {
                q100_s_drop[k] = (long) (q100_now() - moved);
            }
            if (count >= 2 && last < 2 && q100_s_drop[k] >= 0 && q100_s_rise[k] < 0) {
                q100_s_rise[k] = (long) (q100_now() - moved);
            }
            last = count;
            Sleep(1);
        }
        q100_s_end[k] = (long) last;
        q100_s_hl1[k] = q100_lit(M_FILE);
        q100_s_hl2[k] = q100_lit(M_OPEN);
        q100_sample_count = k + 1;
        Sleep(150);
    }
}

/*
 * Moves the pointer while the first thread waits in the menu loop, then a
 * click on a's client ends the loop. It writes no line: the first thread
 * prints what it left.
 */
static DWORD WINAPI q100_hover_thread(LPVOID parameter)
{
    (void) parameter;
    if (WaitForSingleObject(q100_hv_event, 8000) != WAIT_OBJECT_0 || q100_hv_quit) {
        q100_hv_stop = "go";
        q100_hv_done = 1;
        return 0;
    }
    q100_hv_back_samples();
    Sleep(150);
    if (!q100_hv_quit && probe_in_front()) {
        probe_in_click_any(q100_hv_out.x, q100_hv_out.y);
    } else {
        q100_hv_misses++;
    }
    q100_hv_done = 1;
    return 0;
}

/* The first event of a kind for a menu (and a position, unless -1) in [after, before). */
static long q100_find_event(UINT message, DWORD menu, long position, DWORD after, DWORD before,
                            DWORD *time)
{
    DWORD index;

    for (index = 0; index < q100_event_count; index++) {
        const Q100Event *event = &q100_events[index];

        if (event->message != message || event->menu != menu) {
            continue;
        }
        if ((long) (event->time - after) < 0) {
            continue;
        }
        if (before != 0 && (long) (event->time - before) >= 0) {
            continue;
        }
        if (position >= 0 && LOWORD(event->wparam) != (WORD) position) {
            continue;
        }
        *time = event->time;
        return (long) index;
    }
    return -1;
}

/*
 * Each sample, Save's selection and Open's again found among the messages
 * after the move. WM_MENUSELECT names a command by its id (Save is 1102) and
 * a popup item by its place (Open is 1).
 */
static void q100_back_sample_lines(void)
{
    DWORD k;

    for (k = 0; k < q100_sample_count; k++) {
        DWORD moved = q100_s_move[k];
        DWORD save_time = 0;
        DWORD open_time = 0;
        long save = q100_find_event(WM_MENUSELECT, M_FILE, 1102, moved, moved + 1300, &save_time);
        long open = save >= 0 ? q100_find_event(WM_MENUSELECT, M_FILE, 1, save_time, moved + 1300,
                                                &open_time)
                              : -1;

        probe_start("hb");
        probe_u32("k", k);
        probe_s32("d", q100_s_asked[k]);
        probe_s32("rd", q100_s_ready[k]);
        probe_u32("at", moved - q100_base);
        probe_s32("dd", (long) (q100_s_second[k] - moved));
        probe_s32("sv", save >= 0 ? (long) (save_time - moved) : -1);
        probe_s32("op", open >= 0 ? (long) (open_time - moved) : -1);
        probe_s32("drop", q100_s_drop[k]);
        probe_s32("rise", q100_s_rise[k]);
        probe_s32("hl1", q100_s_hl1[k]);
        probe_s32("hl2", q100_s_hl2[k]);
        probe_s32("end", q100_s_end[k]);
        probe_end();
    }
}

/* The menu messages the phase saw, each with its time from the phase's start. */
static void q100_event_lines(void)
{
    DWORD index;

    for (index = 0; index < q100_event_count; index++) {
        const Q100Event *event = &q100_events[index];
        const char *message = probe_message_name(event->message);

        probe_start("hev");
        probe_u32("i", index);
        probe_u32("t", event->time - q100_base);
        probe_str("m", message != NULL ? message : "?");
        probe_hex("w", event->wparam);
        probe_str("mn", event->menu < Q100_MENUS ? q100_menu_names[event->menu] : "other");
        probe_end();
    }
}

static void q100_hover_phase(const char *name, DWORD most)
{
    HANDLE thread;
    DWORD id;

    if (q100_too_late(name)) {
        return;
    }
    q100_hv_event = CreateEventA(NULL, TRUE, FALSE, NULL);
    q100_hv_quit = 0;
    q100_hv_done = 0;
    q100_hv_misses = 0;
    q100_hv_stop = "-";
    q100_sample_count = 0;
    q100_event_count = 0;
    thread = CreateThread(NULL, 0, q100_hover_thread, NULL, 0, &id);
    /* Nothing of this thread's may run inside the loop while it is timed. */
    q100_trace_on = 0;
    q100_trace_idle = 0;
    q100_poll_on = 0;
    q100_base = q100_now();
    q100_event_on = 1;
    q100_bar_phase(name, q100_s_hover, Q100_OPEN_CLICK, 0, most - 1000, most);
    q100_event_on = 0;
    q100_poll_on = 1;
    q100_trace_idle = 1;
    q100_trace_on = 1;
    q100_hv_quit = 1;
    if (q100_hv_event != NULL) {
        SetEvent(q100_hv_event);
    }
    if (thread != NULL) {
        WaitForSingleObject(thread, 4000);
        CloseHandle(thread);
    }
    if (q100_hv_event != NULL) {
        CloseHandle(q100_hv_event);
        q100_hv_event = NULL;
    }
    q100_back_sample_lines();
    q100_event_lines();
    probe_start("hvx");
    probe_str("f", name);
    probe_str("stop", q100_hv_stop);
    probe_u32("miss", q100_hv_misses);
    probe_u32("done", (DWORD) q100_hv_done);
    probe_u32("n", q100_sample_count);
    probe_u32("ev", q100_event_count);
    probe_u32("tick", (DWORD) (q100_clock == NULL));
    probe_end();
}

/* How finely each clock moves: up to six steps of each within a second. */
static void q100_clock_steps(int fine, char *text, DWORD cap)
{
    DWORD start = GetTickCount();
    DWORD last = fine ? q100_now() : GetTickCount();
    DWORD found = 0;
    DWORD length = 0;

    text[0] = '\0';
    while (found < 6 && GetTickCount() - start < 1000) {
        DWORD now = fine ? q100_now() : GetTickCount();

        if (now != last) {
            if (found > 0) {
                length = q100_cat(text, length, cap, ",");
            }
            length = q100_cat_u32(text, length, cap, now - last);
            last = now;
            found++;
        }
    }
}

static void q100_clock_lines(void)
{
    char fine[32];
    char coarse[32];

    q100_clock_steps(1, fine, sizeof(fine));
    q100_clock_steps(0, coarse, sizeof(coarse));
    probe_start("clk");
    probe_u32("tgt", (DWORD) (q100_clock != NULL));
    probe_u32("tick", (DWORD) (q100_clock == NULL));
    probe_str("c", fine[0] != '\0' ? fine : "-");
    probe_str("g", coarse[0] != '\0' ? coarse : "-");
    probe_end();
}

static void q100_hover_mode(void)
{
    q100_clock_bind();
    q100_build_menus(0);
    q100_find_system();
    if (!q100_window_a("start")) {
        return;
    }
    q100_clock_lines();
    q100_hover_phase("hback", 25000);
    q100_window_a_end();
}

/* ---- Q100MTHR: SC_KEYMENU off the active window, two menu loops at once ------------------ */

static const Q100Step q100_s_km[] = {
    S_WAIT(1), S_DUMP(M_FILE, 0, 0), S_QUIT,
};

/* a's File, then b's Go from the second thread, both read, b's ended, then a's. */
static const Q100Step q100_s_two1[] = {
    S_WAIT(1),   S_DUMP(M_FILE, 0, 0), S_GO2(Q100_GO_TRACK), S_WAIT2,     S_DUMP(0, 0, 0),
    S_PAUSE(30), S_DUMP(0, 0, 0),      S_STOP2,              S_WAIT2END,  S_DUMP(0, 0, 0),
    S_QUIT,
};

/* b's Go open already: a's File, both read, b's ended, then a's. */
static const Q100Step q100_s_two2[] = {
    S_WAIT(1), S_DUMP(M_FILE, 0, 0), S_PAUSE(30), S_DUMP(0, 0, 0), S_STOP2, S_WAIT2END,
    S_DUMP(0, 0, 0), S_QUIT,
};

/*
 * SC_KEYMENU sent to one of a's children while a is active and c has the
 * focus (defproc.c's on_keymenu hands a child's request to its parent).
 */
static void q100_send_phase(const char *name, HWND target)
{
    if (q100_too_late(name)) {
        return;
    }
    if (target == NULL) {
        q100_missing("km", name);
        return;
    }
    q100_ready();
    probe_quiet++;
    SetFocus(q100_c);
    q100_pump(50);
    probe_quiet--;
    q100_fg_line(name);
    q100_phase_begin(name, q100_s_km, Q100_STEP_MS);
    probe_in_watch(Q100_PHASE_MS);
    SendMessageA(target, WM_SYSCOMMAND, SC_KEYMENU, 'f');
    q100_pump_loop(Q100_PHASE_MS);
    probe_in_watch_off();
    q100_phase_end();
}

/*
 * SC_KEYMENU to b after the second thread made b its active window, a still
 * in front (Q96THRD's b, never active, opened nothing; activated, it did).
 */
static void q100_keymenu_active(void)
{
    DWORD start;

    if (q100_too_late("kmb")) {
        return;
    }
    q100_ready();
    q100_fg_line("kmb.0");
    q100_t2_start();
    probe_phase("kmb");
    PostMessageA(q100_b, Q100_GO, Q100_GO_ACTIVE, 0);
    start = GetTickCount();
    while (!q100_t2_idle && !q100_t2_returned && GetTickCount() - start < 1500) {
        q100_pump(20);
    }
    q100_pump(100);
    q100_dump_none("kmb.t2");
    q100_fg_line("kmb.1");
    q100_t2_rest("kmb");
    q100_ready();
    q100_fg_line("kmb.2");
}

/* The second thread's TrackPopupMenuEx first, then a's File by Alt+F. */
static void q100_two_loops_reversed(void)
{
    DWORD start;

    if (q100_too_late("two2")) {
        return;
    }
    q100_ready();
    q100_t2_start();
    probe_phase("two2t");
    PostMessageA(q100_b, Q100_GO, Q100_GO_TRACK, 0);
    start = GetTickCount();
    while (!q100_t2_idle && !q100_t2_returned && GetTickCount() - start < 1500) {
        q100_pump(20);
    }
    q100_dump_none("two2.t2");
    q100_bar_phase("two2", q100_s_two2, Q100_OPEN_ALT, 'F', 3000, 9000);
    q100_t2_rest("two2");
}

static void q100_thread_mode(void)
{
    HANDLE thread;
    DWORD id;

    q100_build_menus(0);
    q100_find_system();
    if (!q100_window_a("start")) {
        return;
    }
    probe_quiet++;
    q100_c = CreateWindowExA(0, Q100_CLASS, "c", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10, 60, 24,
                             q100_a, (HMENU) 101, q100_instance, NULL);
    q100_d = CreateWindowExA(0, Q100_CLASS, "d", WS_CHILD | WS_VISIBLE | WS_BORDER, 80, 10, 60, 24,
                             q100_a, (HMENU) 102, q100_instance, NULL);
    q100_pump(100);
    probe_quiet--;
    if (q100_c != NULL) {
        probe_name_window(q100_c, "c");
    }
    if (q100_d != NULL) {
        probe_name_window(q100_d, "d");
    }
    q100_send_phase("kmc", q100_c);
    q100_send_phase("kmd", q100_d);
    q100_t2_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    thread = CreateThread(NULL, 0, q100_t2_main, NULL, 0, &id);
    if (thread == NULL || q100_t2_ready == NULL ||
        WaitForSingleObject(q100_t2_ready, 3000) != WAIT_OBJECT_0 || q100_b == NULL) {
        q100_missing("t2", "thread");
    } else {
        probe_name_window(q100_b, "b");
        q100_keymenu_active();
        q100_t2_start();
        q100_bar_phase("two1", q100_s_two1, Q100_OPEN_ALT, 'F', 3000, 9000);
        q100_t2_rest("two1");
        q100_two_loops_reversed();
        probe_quiet++;
        SetForegroundWindow(q100_a);
        q100_pump(200);
        probe_quiet--;
        PostMessageA(q100_b, Q100_QUITB, 0, 0);
    }
    if (thread != NULL) {
        WaitForSingleObject(thread, 2000);
        CloseHandle(thread);
    }
    if (q100_t2_ready != NULL) {
        CloseHandle(q100_t2_ready);
    }
    q100_window_a_end();
}

/* ---- Q100MORD: the hidden windows' order after Alt+Tab ---------------------------------- */

static const Q100Step q100_s_walk[] = {
    S_WAIT(1), S_WALK, S_QUIT,
};

/*
 * Alt held, Tab, #32771 waited for, Escape, Alt let go: keys sent by a
 * second thread, since Windows 95 may run its switch loop inside this
 * thread's own message retrieval (Q84SWCH), so the first thread only pumps.
 * Escape before Alt goes up cancels the switch (Q84SWCH's tabesc). It writes
 * no line.
 */
static DWORD WINAPI q100_sw_thread(LPVOID parameter)
{
    DWORD start;
    HWND window;

    (void) parameter;
    if (!probe_in_front()) {
        q100_sw_stop = "front";
        q100_sw_done = 1;
        return 0;
    }
    keybd_event(VK_MENU, 0x38, 0, 0);
    Sleep(80);
    keybd_event(VK_TAB, 0x0F, 0, 0);
    keybd_event(VK_TAB, 0x0F, KEYEVENTF_KEYUP, 0);
    start = GetTickCount();
    while (GetTickCount() - start < 1500) {
        window = FindWindowA(Q100_SWITCH_CLASS, NULL);
        if (window != NULL && IsWindowVisible(window)) {
            q100_sw_seen = GetTickCount() - start + 1;
            q100_sw_window = window;
            GetWindowRect(window, &q100_sw_rect);
            break;
        }
        Sleep(10);
    }
    Sleep(200);
    keybd_event(VK_ESCAPE, 0x01, 0, 0);
    keybd_event(VK_ESCAPE, 0x01, KEYEVENTF_KEYUP, 0);
    Sleep(200);
    window = FindWindowA(Q100_SWITCH_CLASS, NULL);
    q100_sw_after = window != NULL && IsWindowVisible(window) ? 1 : 0;
    keybd_event(VK_MENU, 0x38, KEYEVENTF_KEYUP, 0);
    Sleep(200);
    q100_sw_front = GetForegroundWindow();
    q100_sw_done = 1;
    return 0;
}

static void q100_switch_phase(const char *name)
{
    HANDLE thread;
    DWORD id;
    DWORD start;
    DWORD same;

    if (q100_too_late(name)) {
        return;
    }
    q100_ready();
    probe_phase(name);
    q100_sw_done = 0;
    q100_sw_stop = "-";
    q100_sw_window = NULL;
    q100_sw_seen = 0;
    q100_sw_after = 0;
    q100_sw_front = NULL;
    probe_zero(&q100_sw_rect, sizeof(q100_sw_rect));
    probe_in_watch(5000);
    thread = CreateThread(NULL, 0, q100_sw_thread, NULL, 0, &id);
    start = GetTickCount();
    while (thread != NULL && !q100_sw_done && GetTickCount() - start < 4000) {
        q100_pump(20);
    }
    probe_in_watch_off();
    if (thread != NULL) {
        WaitForSingleObject(thread, 1000);
        CloseHandle(thread);
    }
    if (!q100_sw_done) {
        keybd_event(VK_MENU, 0x38, KEYEVENTF_KEYUP, 0);
    }
    /* 1: the hidden one found at the start; 2: none was found then; 3: another; 0: none. */
    if (q100_sw_window == NULL) {
        same = 0;
    } else if (q100_sw_window == q100_switch) {
        same = 1;
    } else {
        same = q100_switch == NULL ? 2 : 3;
    }
    if (q100_switch == NULL) {
        q100_switch = q100_sw_window;
    }
    q100_pump(150);
    probe_start("sw");
    probe_str("f", name);
    probe_str("stop", q100_sw_stop);
    probe_u32("seen", q100_sw_seen);
    probe_u32("same", same);
    probe_rect("rc", &q100_sw_rect);
    probe_u32("esc", q100_sw_after);
    probe_str("fg", q100_wname(q100_sw_front));
    probe_end();
    q100_fg_line(name);
}

static void q100_order_mode(void)
{
    q100_build_menus(0);
    q100_find_system();
    if (!q100_window_a("start")) {
        return;
    }
    q100_hidden("start");
    q100_who_lines("start");
    q100_walk("start");
    q100_bar_phase("m1", q100_s_walk, Q100_OPEN_ALT, 'F', Q100_STEP_MS, Q100_PHASE_MS);
    q100_walk("m1");
    q100_switch_phase("s1");
    q100_walk("s1");
    q100_bar_phase("m2", q100_s_walk, Q100_OPEN_ALT, 'F', Q100_STEP_MS, Q100_PHASE_MS);
    q100_walk("m2");
    q100_switch_phase("s2");
    q100_walk("s2");
    q100_track_phase("t1", q100_s_walk, M_T1, 100, 100);
    q100_walk("t1");
    q100_who_lines("end");
    q100_window_a_end();
}

/* ---- Q100MFNT: the widths under other menu fonts ---------------------------------------- */

static const Q100Step q100_s_width[] = {
    S_WAIT(1), S_WIDTH(1), S_KEY(VK_ESCAPE), S_END,
};

/* Alt+D leaves the first item selected; draw2 hangs from the third. */
static const Q100Step q100_s_odraw[] = {
    S_WAIT(1),       S_KEY(VK_DOWN), S_WAITHL(M_DRAW, 1), S_KEY(VK_DOWN), S_WAITHL(M_DRAW, 2),
    S_KEY(VK_RIGHT), S_WAIT(2),      S_WIDTH(2),          S_PC,           S_QUIT,
};

typedef struct Q100Font
{
    const char *tag;
    long height;
} Q100Font;

/* MS Sans Serif's 10 and 12 point strikes, 16 and 20 pixels high at 96 dpi. */
static const Q100Font q100_fonts[2] = {{"fa", -13}, {"fb", -16}};

static Q100Metrics q100_found;
static Q100Metrics q100_asked;
static const char *q100_font_tag = "f0";
static char q100_case_names[Q100_CASES][12];

static void q100_copy(void *to, const void *from, DWORD size)
{
    BYTE *target = (BYTE *) to;
    const BYTE *source = (const BYTE *) from;
    DWORD index;

    for (index = 0; index < size; index++) {
        target[index] = source[index];
    }
}

static BOOL q100_metrics_get(Q100Metrics *metrics)
{
    probe_zero(metrics, sizeof(*metrics));
    metrics->cbSize = sizeof(*metrics);
    return SystemParametersInfoA(Q100_SPI_GETNONCLIENTMETRICS, sizeof(*metrics), metrics, 0);
}

/*
 * A case's name with the font's tag, each case its own buffer: the trace
 * writer keeps a phase's name until the next phase's order lines are out.
 */
static void q100_case_select(DWORD index, HMENU menu)
{
    char *name = q100_case_names[index];
    DWORD length = q100_cat(name, 0, sizeof(q100_case_names[index]), q100_font_tag);

    length = q100_cat(name, length, sizeof(q100_case_names[index]), ".");
    q100_cat(name, length, sizeof(q100_case_names[index]), q100_cases[index].name);
    q100_case_name = name;
    q100_case = index;
    q100_case_base = 3000 + index * 8;
    q100_case_menu = menu;
    probe_zero(q100_drawn, sizeof(q100_drawn));
}

/* One case: its popup by TrackPopupMenuEx, read at the first idle, escaped, freed. */
static void q100_width_case(DWORD index)
{
    HMENU menu;
    BOOL result = FALSE;
    DWORD error;

    if (q100_too_late(q100_cases[index].name)) {
        return;
    }
    menu = q100_case_build(index);
    q100_case_select(index, menu);
    q100_menus[M_CASE] = menu;
    if (q100_count_own() != 0 || !probe_in_front()) {
        q100_ready();
    }
    q100_phase_begin(q100_case_names[index], q100_s_width, Q100_STEP_MS);
    probe_in_watch(Q100_PHASE_MS);
    q100_arm();
    if (q100_track_ex != NULL && menu != NULL) {
        result = q100_track_ex(menu, TPM_LEFTALIGN | Q100_TPM_RETURNCMD, 60, 80, q100_a, NULL);
    }
    error = GetLastError();
    probe_in_watch_off();
    q100_pump(Q100_QUICK_MS);
    q100_script = NULL;
    q100_poll_disarm();
    probe_start("we");
    probe_str("f", q100_case_name);
    probe_hex("r", (DWORD) result);
    q100_err("e", error);
    probe_u32("s", q100_step);
    probe_u32("ab", (DWORD) q100_aborted);
    probe_u32("ent", q100_enters);
    probe_u32("ex", q100_exits);
    probe_u32("idle", q100_idles);
    probe_end();
    q100_menus[M_CASE] = NULL;
    q100_case_base = 0;
    if (menu != NULL) {
        DestroyMenu(menu);
    }
}

static void q100_width_grid(void)
{
    char name[12];
    DWORD length;
    DWORD index;

    q100_trace_on = 0;
    q100_dc_measured = 0;
    for (index = 0; index < Q100_CASES; index++) {
        if (index != Q100_CASE_D2B) {
            q100_width_case(index);
        }
    }
    /* draw2 again as Q82MDRW opened it: from the bar's Draw, by keys. */
    q100_case_select(Q100_CASE_D2B, q100_menus[M_DRAW2]);
    length = q100_cat(name, 0, sizeof(name), q100_font_tag);
    q100_cat(name, length, sizeof(name), ".odraw");
    q100_copy(q100_case_names[Q100_CASE_D2B], name, sizeof(name));
    q100_bar_phase(q100_case_names[Q100_CASE_D2B], q100_s_odraw, Q100_OPEN_ALT, 'D', Q100_STEP_MS,
                   Q100_PHASE_MS);
    q100_case_base = 0;
    q100_trace_on = 1;
    q100_text_lines();
}

/* A font's 28 bytes of sizes and flags, then its face up to the end of its name. */
static int q100_font_same(const LOGFONTA *one, const LOGFONTA *two)
{
    const BYTE *left = (const BYTE *) one;
    const BYTE *right = (const BYTE *) two;
    DWORD index;

    for (index = 0; index < 28; index++) {
        if (left[index] != right[index]) {
            return 0;
        }
    }
    return lstrcmpA(one->lfFaceName, two->lfFaceName) == 0;
}

/*
 * Which part of two metrics differs: 0 none, 1 a size, 2 to 6 the caption,
 * small caption, menu, status and message fonts. The bytes after a face's
 * terminator are not compared: nothing says Windows keeps them.
 */
static DWORD q100_metrics_differ(const Q100Metrics *one, const Q100Metrics *two)
{
    if (one->cbSize != two->cbSize || one->iBorderWidth != two->iBorderWidth ||
        one->iScrollWidth != two->iScrollWidth || one->iScrollHeight != two->iScrollHeight ||
        one->iCaptionWidth != two->iCaptionWidth || one->iCaptionHeight != two->iCaptionHeight ||
        one->iSmCaptionWidth != two->iSmCaptionWidth ||
        one->iSmCaptionHeight != two->iSmCaptionHeight || one->iMenuWidth != two->iMenuWidth ||
        one->iMenuHeight != two->iMenuHeight) {
        return 1;
    }
    if (!q100_font_same(&one->lfCaptionFont, &two->lfCaptionFont)) {
        return 2;
    }
    if (!q100_font_same(&one->lfSmCaptionFont, &two->lfSmCaptionFont)) {
        return 3;
    }
    if (!q100_font_same(&one->lfMenuFont, &two->lfMenuFont)) {
        return 4;
    }
    if (!q100_font_same(&one->lfStatusFont, &two->lfStatusFont)) {
        return 5;
    }
    return q100_font_same(&one->lfMessageFont, &two->lfMessageFont) ? 0 : 6;
}

/*
 * Each font set with SPI_SETNONCLIENTMETRICS as the Display applet sets it,
 * every window told, but nothing written to the registry, the metrics found
 * otherwise kept; then the width grid in a new window a; then the metrics
 * found set back the same way and read again.
 */
static void q100_font_mode(void)
{
    BOOL found;
    BOOL set;
    DWORD error;
    DWORD font;
    DWORD differ;

    q100_find_system();
    found = q100_metrics_get(&q100_found);
    q100_menu_font("f0");
    if (!found) {
        q100_missing("spi", "get");
        return;
    }
    for (font = 0; font < 2; font++) {
        const Q100Font *one = &q100_fonts[font];

        if (q100_too_late(one->tag)) {
            break;
        }
        probe_phase(one->tag);
        q100_copy(&q100_asked, &q100_found, sizeof(q100_asked));
        q100_asked.lfMenuFont.lfHeight = one->height;
        q100_asked.lfMenuFont.lfWidth = 0;
        lstrcpyA(q100_asked.lfMenuFont.lfFaceName, "MS Sans Serif");
        q100_arm();
        set = SystemParametersInfoA(Q100_SPI_SETNONCLIENTMETRICS, sizeof(q100_asked), &q100_asked,
                                    Q100_SPIF_SENDCHANGE);
        error = GetLastError();
        q100_pump_quiet(300);
        probe_start("spi");
        probe_str("f", one->tag);
        probe_u32("r", (DWORD) set);
        q100_err("e", error);
        probe_s32("lh", one->height);
        probe_hex("fl", Q100_SPIF_SENDCHANGE);
        probe_end();
        q100_menu_font(one->tag);
        q100_font_tag = one->tag;
        q100_build_menus(1);
        if (!q100_window_a(one->tag)) {
            break;
        }
        q100_width_grid();
        q100_window_a_end();
    }
    q100_font_free();
    probe_phase("back");
    q100_arm();
    set = SystemParametersInfoA(Q100_SPI_SETNONCLIENTMETRICS, sizeof(q100_found), &q100_found,
                                Q100_SPIF_SENDCHANGE);
    error = GetLastError();
    q100_pump_quiet(300);
    found = q100_metrics_get(&q100_asked);
    differ = found ? q100_metrics_differ(&q100_found, &q100_asked) : 7;
    probe_start("rest");
    probe_u32("r", (DWORD) set);
    q100_err("e", error);
    probe_u32("restored", (DWORD) (differ == 0));
    probe_u32("dif", differ);
    probe_end();
    q100_menu_font("back");
    q100_font_free();
}

/* ---- the entry --------------------------------------------------------------------------- */

void w95t_entry(void)
{
    probe_no_fault_box();
    q100_started = GetTickCount();
    q100_instance = GetModuleHandleA(NULL);
    q100_main_tid = GetCurrentThreadId();
    if (probe_has_argument(Q100_KID_WORD)) {
        q100_kid(probe_argument_hex(Q100_KID_WORD));
    }
    if (probe_has_argument(Q100_GRAY_WORD)) {
        q100_id = Q100_GRAY_ID;
        q100_mode = Q100_MODE_GRAY;
    } else if (probe_has_argument(Q100_LEVEL_WORD)) {
        q100_id = Q100_LEVEL_ID;
        q100_mode = Q100_MODE_LEVEL;
    } else if (probe_has_argument(Q100_HOVER_WORD)) {
        q100_id = Q100_HOVER_ID;
        q100_mode = Q100_MODE_HOVER;
    } else if (probe_has_argument(Q100_THREAD_WORD)) {
        q100_id = Q100_THREAD_ID;
        q100_mode = Q100_MODE_THREAD;
    } else if (probe_has_argument(Q100_ORDER_WORD)) {
        q100_id = Q100_ORDER_ID;
        q100_mode = Q100_MODE_ORDER;
    } else if (probe_has_argument(Q100_FONT_WORD)) {
        q100_id = Q100_FONT_ID;
        q100_mode = Q100_MODE_FONT;
    }
    probe_begin(q100_id);
    probe_in_init(q100_id);
    probe_env("start");
    probe_in_park();
    q100_bind(0);
    q100_names();
    q100_register();
    switch (q100_mode) {
        case Q100_MODE_GRAY:
            q100_gray_mode();
            break;
        case Q100_MODE_LEVEL:
            q100_level_mode();
            break;
        case Q100_MODE_HOVER:
            q100_hover_mode();
            break;
        case Q100_MODE_THREAD:
            q100_thread_mode();
            break;
        case Q100_MODE_ORDER:
            q100_order_mode();
            break;
        case Q100_MODE_FONT:
            q100_font_mode();
            break;
        default:
            q100_main_mode();
            break;
    }
    q100_release_capture();
    probe_phase("end");
    probe_in_park();
    probe_env("end");
    probe_check(probe_in_fired() == 0, "presses");
    probe_finish();
}
