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
 * Menus by level, the second round: what Q82MENU (run 9) left open, each
 * part aimed at a rule our menus still hold as PROVISIONAL. Six entries share
 * this program, each with its own trace:
 *
 *   Q96MENU2 (/menu2, also the default): how wide a popup is when owner-drawn
 *     items stand beside text items (owner widths 20-120 beside texts of about
 *     30, 55 and 95 pixels, a tab part, a check, a popup item, both orders),
 *     against draw2 as Q82MDRW drew it (85 pixels, held masked); MN_GETHMENU
 *     sent to the system's hidden #32768, and where GetWindow's walk and
 *     EnumWindows put it; a bar narrowed from 400 to 60 pixels, with
 *     MF_MENUBREAK and a right-justified item; texts of 126 to 1000
 *     characters read back; GetMenuDefaultItem on a popup default;
 *     CheckMenuRadioItem across a menu and its submenu; what an owner-drawn
 *     item keeps of the data it was appended with, and what becomes of a
 *     submenu taken away; and the pictures of a radio bullet, a grayed
 *     submenu's arrow and HiliteMenuItem on a bar.
 *   Q96MENU3 (/menu3): submenus that fit on neither side and neither above
 *     nor below, a level opened from one, a bar's popup at x 620; Left at the
 *     third and second level, Right and Left across a popup's columns,
 *     MNC_EXECUTE at the second and third level; the last error at each of
 *     TrackPopupMenuEx's messages, and whether its level-1 window is made
 *     again for each call.
 *   Q96HOVR (/hover2): the hover delay with the pointer's arrival moved 0-50
 *     ms after an edge of the 55 ms timer tick, found by a thread timer, each
 *     offset twice; and Down, Right, Enter and Escape pressed before the delay
 *     is up.
 *   Q96HOVX (/hover3): an open child level while the pointer rests on a
 *     sibling for 0-500 ms on its way into the child, each wait twice, and on
 *     its way back to the child's own item.
 *   Q96THRD (/thread2), with the entries that may leave a box: a second
 *     thread's menu bar opened while the first thread's menu is open, the
 *     other way round, and after the second thread activates its window.
 *   Q96RISK (/risk2), last of all: children (/q96kid N, N in hex) that load
 *     menu templates of 4 to 64 KB placed to end on the last byte of committed
 *     memory, insert a MFT_STRING item with no text, give an item no text
 *     with SetMenuItemInfoA, and ask GetMenuItemInfoA with cbSize 0x1000. A
 *     child answers through a named mapping and its exit code, never through
 *     a line, ends itself after 4 s, and is ended after 5 s. Q82RISK's last
 *     two children never ran what they were named for: it wrote the child's
 *     number in decimal and read it in hex, so 10 and 11 were 16 and 17, the
 *     default case, and its textnull and bigsize lines hold that case's
 *     answer.
 *
 * Window a (W95T_Q96, WS_OVERLAPPEDWINDOW, 20,20 320x240) has Q82MENU's bar,
 * trees and ids, so the lines both programs write read alike: menu handles in
 * traced messages are tokens (an mtok line names each), menu windows are pN
 * (the system's own is sys), and pixels are CRCs only; the shots (M96xx) stay
 * in the guest. The width cases, the hover phases and the last-error phases
 * trace no messages: their own lines say what was seen, so nothing is written
 * while a delay is timed.
 *
 * Lines of this probe's own, beside Q82MENU's (bind, mtok, lvh, lv, lv2, im,
 * ir, hl, pc, end, endt, tpm, omi, omi2, odi, nxm, stuck, late, left):
 *   hid    the system's hidden #32768: visibility, thread, owner, parent,
 *          MN_GETHMENU's answer;
 *   gw/ew  GetWindow's walk from the top and EnumWindows' order as a pattern
 *          (M or m a shown or hidden #32768, A window a, E window e, T or t
 *          another topmost window, O or o any other), with the places of the
 *          first hidden and first shown #32768 and of a;
 *   wd     a width case's level: window and client size, item count;
 *   wdi    each item: GetMenuItemRect's width and height; an owner-drawn
 *          item's WM_MEASUREITEM values coming in and going out and its first
 *          WM_DRAWITEM rectangle; a text item's extent, its tab part's, and
 *          its ink columns and rows inside the item;
 *   wdx    a text's extent in the menu font from SPI and in WM_DRAWITEM's DC;
 *   mf     the menu font SPI_GETNONCLIENTMETRICS gives;  we  a quiet loop;
 *   pcr    the CRC of part of a menu item, or of a bar item;  hil  an answer;
 *   bw/bi  a narrowed bar: frame, client, and each item's rectangle and hit;
 *   lt     a long text read back by GetMenuStringA and GetMenuItemInfoA;
 *   dfp    GetMenuDefaultItem by position and by command with flags 0-3;
 *   rx/rxs CheckMenuRadioItem across menus, and each item's state after;
 *   gi/gi2 GetMenuItemInfoA, as Q82MENU writes them;  ods  GetMenuStringA;
 *   rsub   a submenu taken away: still a menu, its items, DestroyMenu;
 *   err    the last error at the start of a message, wherever it changed;
 *   tw     TrackPopupMenuEx's level-1 window, kept or made again;
 *   clk    the clocks' steps;  grid  the timer tick's intervals;
 *   hph    a hover sample: offset from the edge, the select, the open, the
 *          close;  hk  a key before the delay;  hs  a sibling crossed;
 *   hev    each menu message's time in a hover phase;  hvx  how it went;
 *   t2e    the second thread's messages;  t2s  what its first idle saw;
 *   kmap   the children's mapping;  kid  a child's exit and marks;
 *   tpl/tpl2/tnull/tnull2/tset/big/big2/big3  what it answered.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "PROBESH.H"
#include "W95X.H"

/* ---- identity, modes and times ------------------------------------------------- */

#define Q96_MENU2_ID "Q96MENU2"
#define Q96_MENU3_ID "Q96MENU3"
#define Q96_HOVER_ID "Q96HOVR"
#define Q96_CROSS_ID "Q96HOVX"
#define Q96_THREAD_ID "Q96THRD"
#define Q96_RISK_ID "Q96RISK"
#define Q96_MENU3_WORD "/menu3"
#define Q96_HOVER_WORD "/hover2"
#define Q96_CROSS_WORD "/hover3"
#define Q96_THREAD_WORD "/thread2"
#define Q96_RISK_WORD "/risk2"
#define Q96_KID_WORD "/q96kid"

#define Q96_MODE_MENU2 0
#define Q96_MODE_MENU3 1
#define Q96_MODE_HOVER 2
#define Q96_MODE_CROSS 3
#define Q96_MODE_THREAD 4
#define Q96_MODE_RISK 5

#define Q96_SENTINEL 0x9696
#define Q96_FILL 0xCDCDCDCDUL

/* Past this, a phase is skipped with a "late" line: TSTRUN ends an entry at 60 s. */
#define Q96_LATE_MS 30000
#define Q96_STEP_MS 1500
#define Q96_LOOP_START_MS 1500
#define Q96_PHASE_MS 6000
#define Q96_SETTLE_MS 200
#define Q96_QUICK_MS 40
#define Q96_REPEAT_MS 1000
#define Q96_QUIT_MS 150

/* Armed only while a step waits: the loop dispatches it, so a wait is checked
 * again even when no idle comes. A pause or a quit ticks faster. */
#define Q96_POLL_TIMER 0x96
#define Q96_POLL_TICK_MS 250
#define Q96_POLL_FAST_MS 50

#define Q96_MENU_CLASS "#32768"
#define Q96_CLASS "W95T_Q96"
#define Q96_CLASS_E "W95T_Q96E"
#define Q96_CLASS_B "W95T_Q96B"
#define Q96_TEXT 40
#define Q96_ITEMS_MAX 48

/* ---- what Windows 95 has and the 1994 headers do not ----------------------------- */

#define Q96_WM_NEXTMENU 0x0213
#define Q96_MN_GETHMENU 0x01E1
#define Q96_MNC_EXECUTE 2
#define Q96_MFT_OWNERDRAW 0x00000100UL
#define Q96_MFT_RADIOCHECK 0x00000200UL
#define Q96_MFS_GRAYED 0x00000003UL
#define Q96_MFS_CHECKED 0x00000008UL
#define Q96_MIIM_ALL 0x3F
#define Q96_TPM_RETURNCMD 0x0100
#define Q96_SPI_GETNONCLIENTMETRICS 0x0029
#define Q96_MENUEX_POPUP 0x01
#define Q96_MENUEX_END 0x80

/* MDINEXTMENU, which WM_NEXTMENU's lParam points at. */
typedef struct Q96NextMenu
{
    HMENU in;
    HMENU next;
    HWND window;
} Q96NextMenu;

/* NONCLIENTMETRICSA, for the menu font. */
typedef struct Q96Metrics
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
} Q96Metrics;

typedef BOOL(WINAPI *Q96InfoGet)(HMENU menu, UINT item, BOOL by_position, MENUITEMINFOA *info);
typedef BOOL(WINAPI *Q96InfoSet)(HMENU menu, UINT item, BOOL by_position,
                                 const MENUITEMINFOA *info);
typedef UINT(WINAPI *Q96DefaultGet)(HMENU menu, UINT by_position, UINT flags);
typedef BOOL(WINAPI *Q96DefaultSet)(HMENU menu, UINT item, UINT by_position);
typedef BOOL(WINAPI *Q96Radio)(HMENU menu, UINT first, UINT last, UINT check, UINT flags);
typedef BOOL(WINAPI *Q96ItemRect)(HWND window, HMENU menu, UINT item, RECT *rect);
typedef int(WINAPI *Q96FromPoint)(HWND window, HMENU menu, POINT point);
typedef BOOL(WINAPI *Q96Hilite)(HWND window, HMENU menu, UINT item, UINT flags);
typedef DWORD(WINAPI *Q96HelpGet)(HMENU menu);
typedef HMENU(WINAPI *Q96Indirect)(const void *data);
typedef BOOL(WINAPI *Q96TrackEx)(HMENU menu, UINT flags, int x, int y, HWND window,
                                 TPMPARAMS *params);
typedef LRESULT(WINAPI *Q96Smto)(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
                                 UINT flags, UINT timeout, LPDWORD result);
typedef DWORD(WINAPI *Q96Clock)(void);

/* ---- the calls taken by name, as Q82MENU takes them ----------------------------- */

typedef struct Q96Bind
{
    const char *name;
    FARPROC proc;
} Q96Bind;

#define Q96_B_GETINFO 0
#define Q96_B_SETINFO 1
#define Q96_B_INSERT 2
#define Q96_B_DEFGET 3
#define Q96_B_DEFSET 4
#define Q96_B_RADIO 5
#define Q96_B_RECT 6
#define Q96_B_POINT 7
#define Q96_B_HILITE 8
#define Q96_B_HELPGET 9
#define Q96_B_INDIRECT 10
#define Q96_B_TRACKEX 11
#define Q96_B_SMTO 12
#define Q96_BINDS 13

static Q96Bind q96_binds[Q96_BINDS] = {
    {"GetMenuItemInfoA", NULL},     {"SetMenuItemInfoA", NULL},    {"InsertMenuItemA", NULL},
    {"GetMenuDefaultItem", NULL},   {"SetMenuDefaultItem", NULL},  {"CheckMenuRadioItem", NULL},
    {"GetMenuItemRect", NULL},      {"MenuItemFromPoint", NULL},   {"HiliteMenuItem", NULL},
    {"GetMenuContextHelpId", NULL}, {"LoadMenuIndirectA", NULL},   {"TrackPopupMenuEx", NULL},
    {"SendMessageTimeoutA", NULL},
};

#define q96_getinfo ((Q96InfoGet) q96_binds[Q96_B_GETINFO].proc)
#define q96_setinfo ((Q96InfoSet) q96_binds[Q96_B_SETINFO].proc)
#define q96_insert ((Q96InfoSet) q96_binds[Q96_B_INSERT].proc)
#define q96_defget ((Q96DefaultGet) q96_binds[Q96_B_DEFGET].proc)
#define q96_defset ((Q96DefaultSet) q96_binds[Q96_B_DEFSET].proc)
#define q96_radio ((Q96Radio) q96_binds[Q96_B_RADIO].proc)
#define q96_item_rect ((Q96ItemRect) q96_binds[Q96_B_RECT].proc)
#define q96_from_point ((Q96FromPoint) q96_binds[Q96_B_POINT].proc)
#define q96_hilite ((Q96Hilite) q96_binds[Q96_B_HILITE].proc)
#define q96_helpget ((Q96HelpGet) q96_binds[Q96_B_HELPGET].proc)
#define q96_indirect ((Q96Indirect) q96_binds[Q96_B_INDIRECT].proc)
#define q96_track_ex ((Q96TrackEx) q96_binds[Q96_B_TRACKEX].proc)
#define q96_smto ((Q96Smto) q96_binds[Q96_B_SMTO].proc)

/* ---- the menus, by index; a token names one in a traced message ------------------ */

#define M_BAR 1
#define M_FILE 2
#define M_OPEN 3
#define M_MORE 4
#define M_EDIT 5
#define M_DRAW 6
#define M_DRAW2 7
#define M_LONG 8
#define M_BRK 9
#define M_T1 10
#define M_T2 11
#define M_T3 12
#define M_SYS 13
#define M_CASE 14
#define M_RB 15
#define M_GA 16
#define M_LTP 17
#define M_NT 18
#define M_WIDE 19
#define M_TALL 20
#define M_HUGE 21
#define M_BOTH 22
#define M_SMALL 23
#define M_BRK2 24
#define M_GBAR 25
#define M_GO 26
#define M_RUN 27
#define Q96_MENUS 28

#define Q96_MENU_TOKEN(index) (0x00A00001UL | ((DWORD) (index) << 8))
#define Q96_MENU_OTHER 0x00A0FF01UL
#define Q96_POPUP_TOKEN(slot) (0x00B00001UL | ((DWORD) (slot) << 8))
#define Q96_POPUP_OTHER 0x00B0FF01UL

static const char *const q96_menu_names[Q96_MENUS] = {
    "none", "bar",  "file", "open", "more", "edit",  "draw", "draw2", "long", "brk",
    "t1",   "t2",   "t3",   "sys",  "case", "rb",    "ga",   "ltp",   "nt",   "wide",
    "tall", "huge", "both", "small", "brk2", "gbar", "go",   "run",
};

static HMENU q96_menus[Q96_MENUS];

/* ---- the scripts --------------------------------------------------------------- */

#define Q96_OP_END 0
#define Q96_OP_WAIT 1
#define Q96_OP_DUMP 2
#define Q96_OP_KEY 3
#define Q96_OP_SHOT 4
#define Q96_OP_PC 5
#define Q96_OP_GO 6
#define Q96_OP_CENTRES 7
#define Q96_OP_WIDTH 8
#define Q96_OP_WAITHL 9
#define Q96_OP_PAUSE 10
#define Q96_OP_QUIT 11
#define Q96_OP_PCR 12
#define Q96_OP_WALK 13
#define Q96_OP_GO2 14
#define Q96_OP_WAIT2 15
#define Q96_OP_STOP2 16
#define Q96_OP_WAIT2END 17
#define Q96_OP_TWREC 18

typedef struct Q96Step
{
    BYTE op;
    BYTE a;
    BYTE b;
    BYTE c;
} Q96Step;

/* S_WAIT counts this thread's shown menu windows; S_PAUSE is in tens of ms. */
#define S_END {Q96_OP_END, 0, 0, 0}
#define S_WAIT(levels) {Q96_OP_WAIT, levels, 0, 0}
#define S_DUMP(m1, m2, m3) {Q96_OP_DUMP, m1, m2, m3}
#define S_KEY(vk) {Q96_OP_KEY, vk, 0, 0}
#define S_SHOT(index) {Q96_OP_SHOT, index, 0, 0}
#define S_PC {Q96_OP_PC, 0, 0, 0}
#define S_GO {Q96_OP_GO, 0, 0, 0}
#define S_CENTRES {Q96_OP_CENTRES, 0, 0, 0}
#define S_WIDTH(level) {Q96_OP_WIDTH, level, 0, 0}
#define S_WAITHL(menu, item) {Q96_OP_WAITHL, menu, item, 0}
#define S_PAUSE(tens) {Q96_OP_PAUSE, tens, 0, 0}
#define S_QUIT {Q96_OP_QUIT, 0, 0, 0}
#define S_PCR(menu, part) {Q96_OP_PCR, menu, part, 0}
#define S_WALK {Q96_OP_WALK, 0, 0, 0}
#define S_GO2(how) {Q96_OP_GO2, how, 0, 0}
#define S_WAIT2 {Q96_OP_WAIT2, 0, 0, 0}
#define S_STOP2 {Q96_OP_STOP2, 0, 0, 0}
#define S_WAIT2END {Q96_OP_WAIT2END, 0, 0, 0}
#define S_TWREC(slot) {Q96_OP_TWREC, slot, 0, 0}

#define Q96_SHOT_R1 0
#define Q96_SHOT_R2 1
#define Q96_SHOT_G1 2
#define Q96_SHOT_G2 3
#define Q96_SHOT_N1 4
#define Q96_SHOT_N2 5
#define Q96_SHOT_N3 6
#define Q96_SHOT_E1 7
#define Q96_SHOT_E2 8

static const char *const q96_shot_names[] = {"M96R1", "M96R2", "M96G1", "M96G2", "M96N1",
                                             "M96N2", "M96N3", "M96E1", "M96E2"};

/* ---- state ------------------------------------------------------------------------ */

static const char *q96_id = Q96_MENU2_ID;
static int q96_mode;
static DWORD q96_started;
static HINSTANCE q96_instance;
static HWND q96_a;
static HWND q96_e;
static HWND q96_b;
static DWORD q96_main_tid;

/* The system's own #32768, hidden when no menu is open, found at the start. */
static HWND q96_system;

/* Every #32768 window seen, named pN in the order first seen; a handle seen
 * again after its window went names a new one. */
#define Q96_POPUPS 64
static HWND q96_popup_hwnd[Q96_POPUPS];
static BYTE q96_popup_alive[Q96_POPUPS];
static BYTE q96_popup_mute[Q96_POPUPS];
static char q96_popup_name[Q96_POPUPS][4];
static DWORD q96_popup_count;

/* One enumeration: the #32768 windows and a, front to back; the shown menu
 * windows of this thread, which are its levels, and of every thread. */
#define Q96_SEEN 32
static HWND q96_seen[Q96_SEEN];
static BYTE q96_seen_menu[Q96_SEEN];
static DWORD q96_seen_count;
static HWND q96_visible_list[Q96_SEEN];
static DWORD q96_visible;
static DWORD q96_visible_all;

/* The phase and its script. */
static const char *q96_phase_name = "start";
static const Q96Step *q96_script;
static DWORD q96_step;
static DWORD q96_step_since;
static DWORD q96_step_ms;
static int q96_aborted;
static DWORD q96_abort_tick;
static DWORD q96_abort_rounds;
static DWORD q96_dumps;
static DWORD q96_dumped;
static DWORD q96_phase_start;
static DWORD q96_quit_tick;
static int q96_trace_on = 1;
static int q96_trace_idle = 1;
static int q96_poll_on = 1;
static int q96_poll_armed;
static int q96_menuchar_mode;
static int q96_first_idle;
static DWORD q96_named;
static char q96_tag[24];

/* What the window procedure saw. */
static DWORD q96_enters;
static DWORD q96_exits;
static DWORD q96_exit_tick;
static DWORD q96_idles;
static DWORD q96_command;
static DWORD q96_commands;

/* ---- the screen as a DIB, for CRCs and ink ------------------------------------------ */

static HBITMAP q96_section;
static HDC q96_memory;
static BYTE *q96_bits;
static DWORD q96_stride;
static long q96_width;
static long q96_height;

/* ---- small helpers ------------------------------------------------------------------- */

static void q96_arm(void)
{
    SetLastError(Q96_SENTINEL);
}

static void q96_err(const char *key, DWORD error)
{
    if (error == Q96_SENTINEL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

static void q96_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

static int q96_too_late(const char *phase)
{
    if (GetTickCount() - q96_started < Q96_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static DWORD q96_cat(char *text, DWORD length, DWORD cap, const char *more)
{
    DWORD index;

    for (index = 0; more[index] != '\0' && length + 1 < cap; index++) {
        text[length] = more[index];
        length++;
    }
    text[length] = '\0';
    return length;
}

static DWORD q96_cat_u32(char *text, DWORD length, DWORD cap, DWORD value)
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

static DWORD q96_cat_s32(char *text, DWORD length, DWORD cap, long value)
{
    if (value < 0) {
        length = q96_cat(text, length, cap, "-");
        return q96_cat_u32(text, length, cap, (DWORD) 0 - (DWORD) value);
    }
    return q96_cat_u32(text, length, cap, (DWORD) value);
}

/* Upper-case hex without leading zeros, as probe_argument_hex() reads it back. */
static DWORD q96_cat_hex(char *text, DWORD length, DWORD cap, DWORD value)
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

static void q96_pump(DWORD ms)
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

static void q96_pump_quiet(DWORD ms)
{
    probe_quiet++;
    q96_pump(ms);
    probe_quiet--;
}

static void q96_bind(int quiet)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    DWORD index;
    DWORD found = 0;

    for (index = 0; index < Q96_BINDS; index++) {
        q96_binds[index].proc = user != NULL ? GetProcAddress(user, q96_binds[index].name) : NULL;
        if (q96_binds[index].proc != NULL) {
            found++;
        }
    }
    if (quiet) {
        return;
    }
    probe_start("bind");
    probe_u32("n", found);
    probe_u32("miss", Q96_BINDS - found);
    probe_end();
    for (index = 0; index < Q96_BINDS; index++) {
        if (q96_binds[index].proc == NULL) {
            q96_missing("bind", q96_binds[index].name);
        }
    }
}

/* ---- the clock: timeGetTime where WINMM has it, else GetTickCount ---------------------- */

static Q96Clock q96_clock;

static DWORD q96_now(void)
{
    return q96_clock != NULL ? q96_clock() : GetTickCount();
}

/* Taken by name from a WINMM loaded for it, so a system without one still runs the probe. */
static void q96_clock_bind(void)
{
    HMODULE winmm = LoadLibraryA("WINMM.DLL");

    q96_clock = winmm != NULL ? (Q96Clock) GetProcAddress(winmm, "timeGetTime") : NULL;
}

/* ---- names and tokens ----------------------------------------------------------------- */

static int q96_menu_index(HMENU menu)
{
    int index;

    if (menu == NULL) {
        return 0;
    }
    for (index = 1; index < Q96_MENUS; index++) {
        if (q96_menus[index] == menu) {
            return index;
        }
    }
    return -1;
}

static DWORD q96_menu_token(HMENU menu)
{
    int index = q96_menu_index(menu);

    if (index == 0) {
        return 0;
    }
    return index > 0 ? Q96_MENU_TOKEN(index) : Q96_MENU_OTHER;
}

static const char *q96_menu_name(HMENU menu)
{
    int index = q96_menu_index(menu);

    if (index == 0) {
        return "null";
    }
    return index > 0 ? q96_menu_names[index] : "other";
}

/* A menu handle some call answered: 0, one of the probe's by name, another menu, or none. */
static const char *q96_menu_answer(DWORD answer)
{
    if (answer == 0) {
        return "0";
    }
    if (q96_menu_index((HMENU) answer) > 0) {
        return q96_menu_name((HMENU) answer);
    }
    return IsMenu((HMENU) answer) ? "set" : "bad";
}

static int q96_popup_find(HWND window)
{
    DWORD slot;

    for (slot = 0; slot < q96_popup_count; slot++) {
        if (q96_popup_alive[slot] && q96_popup_hwnd[slot] == window) {
            return (int) slot;
        }
    }
    return -1;
}

static const char *q96_wname(HWND window)
{
    int slot;

    if (window == NULL) {
        return "null";
    }
    if (window == q96_a) {
        return "a";
    }
    if (window == q96_e) {
        return "e";
    }
    if (window == q96_b) {
        return "b";
    }
    if (window == q96_system) {
        return "sys";
    }
    if (window == GetDesktopWindow()) {
        return "desk";
    }
    slot = q96_popup_find(window);
    return slot >= 0 ? q96_popup_name[slot] : "other";
}

/* A window in a traced message: a menu window's token, or a itself, which the trace names. */
static DWORD q96_window_token(HWND window)
{
    int slot;

    if (window == NULL || window == q96_a) {
        return (DWORD) window;
    }
    slot = q96_popup_find(window);
    return slot >= 0 ? Q96_POPUP_TOKEN(slot) : Q96_POPUP_OTHER;
}

static const char *q96_thread_of(HWND window)
{
    DWORD pid = 0;
    DWORD tid = GetWindowThreadProcessId(window, &pid);

    if (tid == GetCurrentThreadId()) {
        return "own";
    }
    return pid == GetCurrentProcessId() ? "proc" : "other";
}

static int q96_is_menu_window(HWND window)
{
    char name[16];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, Q96_MENU_CLASS) == 0;
}

static void q96_names(void)
{
    DWORD slot;

    for (slot = 0; slot < Q96_POPUPS; slot++) {
        DWORD length = q96_cat(q96_popup_name[slot], 0, sizeof(q96_popup_name[slot]), "p");

        q96_cat_u32(q96_popup_name[slot], length, sizeof(q96_popup_name[slot]), slot);
    }
}

static void q96_tokens(void)
{
    int index;

    for (index = 1; index < Q96_MENUS; index++) {
        if (q96_menus[index] != NULL) {
            probe_start("mtok");
            probe_hex("v", Q96_MENU_TOKEN(index));
            probe_str("n", q96_menu_names[index]);
            probe_end();
        }
    }
}

/* ---- the #32768 windows ---------------------------------------------------------------- */

typedef struct Q96Count
{
    DWORD thread;
    DWORD count;
} Q96Count;

static BOOL CALLBACK q96_count_one(HWND window, LPARAM parameter)
{
    Q96Count *count = (Q96Count *) parameter;

    if (IsWindowVisible(window) && q96_is_menu_window(window) &&
        (count->thread == 0 || GetWindowThreadProcessId(window, NULL) == count->thread)) {
        count->count++;
    }
    return TRUE;
}

/* Shown menu windows of every thread; any thread may ask, since nothing is sent. */
static DWORD q96_count_all(void)
{
    Q96Count count;

    count.thread = 0;
    count.count = 0;
    EnumWindows(q96_count_one, (LPARAM) &count);
    return count.count;
}

/* Shown menu windows of the calling thread: its menu's levels. */
static DWORD q96_count_own(void)
{
    Q96Count count;

    count.thread = GetCurrentThreadId();
    count.count = 0;
    EnumWindows(q96_count_one, (LPARAM) &count);
    return count.count;
}

static BOOL CALLBACK q96_seen_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q96_seen_count >= Q96_SEEN) {
        return FALSE;
    }
    if (window == q96_a) {
        q96_seen[q96_seen_count] = window;
        q96_seen_menu[q96_seen_count] = 0;
        q96_seen_count++;
    } else if (q96_is_menu_window(window)) {
        q96_seen[q96_seen_count] = window;
        q96_seen_menu[q96_seen_count] = 1;
        q96_seen_count++;
    }
    return TRUE;
}

/* The main thread's view: every menu window front to back, named, and the shown ones. */
static void q96_refresh(void)
{
    DWORD self = GetCurrentThreadId();
    DWORD index;
    DWORD slot;

    q96_seen_count = 0;
    EnumWindows(q96_seen_one, 0);
    for (slot = 0; slot < q96_popup_count; slot++) {
        int still = 0;

        for (index = 0; index < q96_seen_count; index++) {
            if (q96_seen_menu[index] && q96_seen[index] == q96_popup_hwnd[slot]) {
                still = 1;
            }
        }
        if (!still) {
            q96_popup_alive[slot] = 0;
        }
    }
    for (index = 0; index < q96_seen_count; index++) {
        if (q96_seen_menu[index] && q96_popup_find(q96_seen[index]) < 0 &&
            q96_popup_count < Q96_POPUPS) {
            q96_popup_hwnd[q96_popup_count] = q96_seen[index];
            q96_popup_alive[q96_popup_count] = 1;
            q96_popup_mute[q96_popup_count] = 0;
            q96_popup_count++;
        }
    }
    q96_visible = 0;
    q96_visible_all = 0;
    for (index = 0; index < q96_seen_count; index++) {
        if (q96_seen_menu[index] && IsWindowVisible(q96_seen[index])) {
            q96_visible_all++;
            if (GetWindowThreadProcessId(q96_seen[index], NULL) == self) {
                q96_visible_list[q96_visible] = q96_seen[index];
                q96_visible++;
            }
        }
    }
}

/* Level 1 is this thread's shown menu window furthest back. */
static HWND q96_level_window(DWORD level)
{
    if (level < 1 || level > q96_visible) {
        return NULL;
    }
    return q96_visible_list[q96_visible - level];
}

/* MN_GETHMENU, bounded in time for a window of another thread. */
static int q96_ask_menu(HWND window, DWORD *answer)
{
    *answer = 0;
    if (q96_smto != NULL) {
        return q96_smto(window, Q96_MN_GETHMENU, 0, 0, SMTO_ABORTIFHUNG, 250, answer) != 0;
    }
    if (GetWindowThreadProcessId(window, NULL) == GetCurrentThreadId()) {
        *answer = (DWORD) SendMessageA(window, Q96_MN_GETHMENU, 0, 0);
        return 1;
    }
    return 0;
}

static void q96_lv_lines(const char *tag, HWND window, DWORD rank)
{
    RECT rect;
    DWORD style = (DWORD) GetWindowLongA(window, GWL_STYLE);
    DWORD ex = (DWORD) GetWindowLongA(window, GWL_EXSTYLE);
    DWORD class_style = (DWORD) GetClassLongA(window, GCL_STYLE);
    HWND owner = GetWindow(window, GW_OWNER);
    const char *relation = q96_thread_of(window);
    int visible = IsWindowVisible(window) != 0;
    DWORD answer;
    int asked = -1;
    int slot = q96_popup_find(window);

    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    /*
     * Only a showing menu window holds a menu to answer with: a hidden one is
     * asked by the hid lines alone, and one that once failed to answer is not
     * asked again, since each try may cost the whole timeout.
     */
    if (visible && (slot < 0 || !q96_popup_mute[slot])) {
        asked = q96_ask_menu(window, &answer);
        if (!asked && slot >= 0) {
            q96_popup_mute[slot] = 1;
        }
    }
    probe_start("lv");
    probe_str("f", tag);
    probe_str("w", q96_wname(window));
    probe_u32("z", rank);
    probe_u32("v", (DWORD) visible);
    probe_rect("rc", &rect);
    if (asked < 0) {
        probe_str("hm", visible ? "mute" : "-");
    } else {
        probe_str("hm", asked ? q96_menu_answer(answer) : "fail");
    }
    probe_end();
    probe_start("lv2");
    probe_str("f", tag);
    probe_str("w", q96_wname(window));
    probe_hex("st", style);
    probe_hex("ex", ex);
    probe_str("own", q96_wname(owner));
    probe_str("th", relation);
    probe_hex("cs", class_style);
    probe_end();
}

static void q96_items(const char *tag, int index)
{
    HMENU menu = q96_menus[index];
    int count = GetMenuItemCount(menu);
    int item;

    if (q96_dumped & (1UL << index)) {
        long lit = -1;

        for (item = 0; item < count && item < Q96_ITEMS_MAX; item++) {
            if (GetMenuState(menu, (UINT) item, MF_BYPOSITION) & MF_HILITE) {
                lit = item;
                break;
            }
        }
        probe_start("hl");
        probe_str("f", tag);
        probe_str("m", q96_menu_names[index]);
        probe_s32("i", lit);
        probe_end();
        return;
    }
    q96_dumped |= 1UL << index;
    probe_start("im");
    probe_str("f", tag);
    probe_str("m", q96_menu_names[index]);
    probe_s32("n", (long) count);
    probe_end();
    if (q96_item_rect == NULL) {
        q96_missing("ir", "GetMenuItemRect");
        return;
    }
    for (item = 0; item < count && item < Q96_ITEMS_MAX; item++) {
        RECT rect;
        BOOL result;
        long hit = -2;
        UINT state;

        probe_zero(&rect, sizeof(rect));
        result = q96_item_rect(q96_a, menu, (UINT) item, &rect);
        if (result && q96_from_point != NULL) {
            POINT point;

            point.x = (rect.left + rect.right) / 2;
            point.y = (rect.top + rect.bottom) / 2;
            hit = (long) q96_from_point(q96_a, menu, point);
        }
        state = GetMenuState(menu, (UINT) item, MF_BYPOSITION);
        probe_start("ir");
        probe_str("f", tag);
        probe_str("m", q96_menu_names[index]);
        probe_s32("i", (long) item);
        probe_u32("r", (DWORD) result);
        probe_rect("rc", &rect);
        probe_s32("hit", hit);
        probe_hex("st", state);
        probe_end();
    }
}

/* Every menu window, front to back, then the items of up to three menus. */
static void q96_dump(const char *tag, const BYTE *menus)
{
    DWORD index;
    long rank_a = -1;
    DWORD count = 0;

    q96_refresh();
    for (index = 0; index < q96_seen_count; index++) {
        if (q96_seen_menu[index]) {
            count++;
        } else {
            rank_a = (long) index;
        }
    }
    probe_start("lvh");
    probe_str("f", tag);
    probe_u32("n", count);
    probe_u32("v", q96_visible_all);
    probe_s32("za", rank_a);
    probe_end();
    for (index = 0; index < q96_seen_count; index++) {
        if (q96_seen_menu[index]) {
            q96_lv_lines(tag, q96_seen[index], index);
        }
    }
    for (index = 0; menus != NULL && index < 3; index++) {
        if (menus[index] != 0) {
            q96_items(tag, menus[index]);
        }
    }
}

static void q96_dump_none(const char *tag)
{
    q96_dump(tag, NULL);
}

static void q96_make_tag(void)
{
    DWORD length = 0;

    q96_dumps++;
    length = q96_cat(q96_tag, length, sizeof(q96_tag), q96_phase_name);
    length = q96_cat(q96_tag, length, sizeof(q96_tag), ".");
    q96_cat_u32(q96_tag, length, sizeof(q96_tag), q96_dumps);
}

/* ---- pixels: the screen once, then CRCs and ink of parts of it ------------------------- */

static int q96_capture(void)
{
    HDC screen = GetDC(NULL);
    BITMAPINFO info;
    void *bits = NULL;

    if (q96_section == NULL) {
        q96_width = GetSystemMetrics(SM_CXSCREEN);
        q96_height = GetSystemMetrics(SM_CYSCREEN);
        q96_stride = ((DWORD) q96_width * 3 + 3) & ~3UL;
        probe_zero(&info, sizeof(info));
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = q96_width;
        info.bmiHeader.biHeight = q96_height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 24;
        info.bmiHeader.biCompression = BI_RGB;
        q96_section = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
        q96_memory = CreateCompatibleDC(screen);
        q96_bits = (BYTE *) bits;
        if (q96_section != NULL && q96_memory != NULL) {
            SelectObject(q96_memory, q96_section);
        }
    }
    if (q96_section == NULL || q96_memory == NULL || q96_bits == NULL) {
        ReleaseDC(NULL, screen);
        return 0;
    }
    BitBlt(q96_memory, 0, 0, (int) q96_width, (int) q96_height, screen, 0, 0, SRCCOPY);
    GdiFlush();
    ReleaseDC(NULL, screen);
    return 1;
}

static void q96_clip(const RECT *area, RECT *rect)
{
    rect->left = area->left < 0 ? 0 : area->left;
    rect->top = area->top < 0 ? 0 : area->top;
    rect->right = area->right > q96_width ? q96_width : area->right;
    rect->bottom = area->bottom > q96_height ? q96_height : area->bottom;
}

/* Rows top to bottom, each pixel as B,G,R, as PROBESH counts a window. */
static DWORD q96_crc_rect(const RECT *area)
{
    RECT rect;
    DWORD crc = 0;
    long y;

    q96_clip(area, &rect);
    for (y = rect.top; y < rect.bottom && rect.right > rect.left; y++) {
        const BYTE *row =
            q96_bits + (DWORD) (q96_height - 1 - y) * q96_stride + (DWORD) rect.left * 3;

        crc = probe_crc32(crc, row, (DWORD) (rect.right - rect.left) * 3);
    }
    return crc;
}

/* Each of this thread's shown levels as a CRC. */
static void q96_pc_lines(const char *name)
{
    DWORD level;

    q96_refresh();
    if (!q96_capture()) {
        return;
    }
    for (level = 1; level <= q96_visible; level++) {
        HWND window = q96_level_window(level);
        RECT rect;

        probe_zero(&rect, sizeof(rect));
        GetWindowRect(window, &rect);
        probe_start("pc");
        probe_str("f", name);
        probe_u32("l", level);
        probe_str("w", q96_wname(window));
        probe_rect("rc", &rect);
        probe_hex("crc", q96_crc_rect(&rect));
        probe_end();
    }
}

static void q96_shoot(const char *name)
{
    q96_pc_lines(name);
    probe_shot(name, 0);
}

/*
 * The columns of @p area holding anything but the menu's colour, as runs from
 * the area's left ("3-9,21-50": four empty columns end a run; at most four
 * runs), and the first and last such rows. A label, its tab part, a check and
 * an arrow each make a run of their own. Reads what q96_capture() took.
 */
static void q96_ink(const RECT *area, char *runs, DWORD cap, long *top, long *bottom)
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

    q96_clip(area, &rect);
    *top = -1;
    *bottom = -1;
    runs[0] = '\0';
    for (x = rect.left; x <= rect.right; x++) {
        int inked = 0;
        long y;

        for (y = rect.top; y < rect.bottom && x < rect.right; y++) {
            const BYTE *pixel =
                q96_bits + (DWORD) (q96_height - 1 - y) * q96_stride + (DWORD) x * 3;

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
                    length = q96_cat(runs, length, cap, ",");
                }
                length = q96_cat_s32(runs, length, cap, start - area->left);
                length = q96_cat(runs, length, cap, "-");
                length = q96_cat_s32(runs, length, cap, last - area->left);
            }
            made++;
            start = inked ? x : -1;
        }
        if (inked) {
            last = x;
        }
    }
    if (runs[0] == '\0') {
        q96_cat(runs, 0, cap, "none");
    }
}

static void q96_release_capture(void)
{
    if (q96_memory != NULL) {
        DeleteDC(q96_memory);
        q96_memory = NULL;
    }
    if (q96_section != NULL) {
        DeleteObject(q96_section);
        q96_section = NULL;
    }
}

/* ---- where an item is --------------------------------------------------------------------- */

/*
 * An item's place on the screen. A bar's items come back from GetMenuItemRect
 * in screen coordinates; a popup's in its own client coordinates offset by
 * the client origin of the window passed (82:47-50), so they are moved onto
 * the level's own client origin.
 */
static int q96_item_screen(int index, DWORD level, int item, RECT *out)
{
    HMENU menu = q96_menus[index];
    HWND window = NULL;
    RECT rect;
    POINT owner;
    POINT inside;

    probe_zero(&rect, sizeof(rect));
    if (q96_item_rect == NULL || !q96_item_rect(q96_a, menu, (UINT) item, &rect)) {
        return 0;
    }
    if (index == M_BAR) {
        *out = rect;
        return 1;
    }
    q96_refresh();
    window = q96_level_window(level);
    if (window == NULL) {
        return 0;
    }
    owner.x = 0;
    owner.y = 0;
    inside.x = 0;
    inside.y = 0;
    ClientToScreen(q96_a, &owner);
    ClientToScreen(window, &inside);
    out->left = rect.left - owner.x + inside.x;
    out->top = rect.top - owner.y + inside.y;
    out->right = rect.right - owner.x + inside.x;
    out->bottom = rect.bottom - owner.y + inside.y;
    return 1;
}

/* An item's middle; without GetMenuItemRect, equal rows inside the level's window. */
static int q96_item_point(int index, int item, DWORD level, POINT *point)
{
    RECT rect;
    RECT frame;
    HWND window;
    int count;
    long row;

    if (q96_item_screen(index, level, item, &rect)) {
        point->x = (rect.left + rect.right) / 2;
        point->y = (rect.top + rect.bottom) / 2;
        return 1;
    }
    if (index == M_BAR) {
        GetWindowRect(q96_a, &rect);
        point->x = rect.left + 16 + 40 * item;
        point->y = rect.top + 31;
        return 1;
    }
    q96_refresh();
    window = q96_level_window(level);
    count = GetMenuItemCount(q96_menus[index]);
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
static int q96_click_at(long x, long y)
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
        ok = pid == GetCurrentProcessId() || q96_is_menu_window(window);
    }
    if (!ok || !probe_in_front()) {
        probe_start("inmiss");
        probe_point("pt", x, y);
        probe_str("w", q96_wname(window));
        probe_end();
        return 0;
    }
    probe_in_click_any(x, y);
    return 1;
}

static void q96_click_item(int index, int item, DWORD level)
{
    POINT point;

    if (!q96_item_point(index, item, level, &point)) {
        q96_missing("click", q96_menu_names[index]);
        return;
    }
    q96_click_at(point.x, point.y);
}

/* A point of a's client, clear of every menu this probe opens. */
static void q96_out_point(POINT *point)
{
    RECT rect;

    GetClientRect(q96_a, &rect);
    point->x = rect.right - 20;
    point->y = rect.bottom - 20;
    ClientToScreen(q96_a, point);
}

static void q96_escape_all(void)
{
    DWORD round;

    for (round = 0; round < 4; round++) {
        probe_in_key(VK_ESCAPE);
    }
}

/* ---- the width cases (Q96MENU2) ----------------------------------------------------------- */

/*
 * Each case is a popup of owner-drawn items (K_OD: as wide as the value, 15
 * high; K_Q82: Q82MDRW's data, E0 48x12 and E1 54x17) and text items (K_TX: a
 * text of the table below), opened alone, so that its width is that of these
 * items only. Item i has the id q96_case_base + i.
 */
#define Q96_K_OD 1
#define Q96_K_TX 2
#define Q96_K_Q82 3
#define Q96_F_CHECK 1
#define Q96_F_POPUP 2
#define Q96_CASE_ITEMS 4
#define Q96_OD_DATA 0x96000000UL
#define Q96_OD_HEIGHT 15UL

typedef struct Q96Item
{
    BYTE kind;
    BYTE flags;
    WORD value;
} Q96Item;

typedef struct Q96Case
{
    const char *name;
    DWORD count;
    Q96Item items[Q96_CASE_ITEMS];
} Q96Case;

#define Q96_T_PLAIN 0
#define Q96_T_A 1
#define Q96_T_B 2
#define Q96_T_C 3
#define Q96_T_TAB 4
#define Q96_TEXTS 5

/* About 30, 55 and 95 pixels in MS Sans Serif 8; each is measured and written down. */
static const char *const q96_item_texts[Q96_TEXTS] = {
    "&Plain", "Abcdef", "Abcdefghijk", "Abcdefghijklmnopqrs", "Abcdef\tCtrl+X",
};
static const char *const q96_label_texts[Q96_TEXTS] = {
    "Plain", "Abcdef", "Abcdefghijk", "Abcdefghijklmnopqrs", "Abcdef",
};
static const char *const q96_accel_texts[Q96_TEXTS] = {"", "", "", "", "Ctrl+X"};
static long q96_label_mf[Q96_TEXTS];
static long q96_accel_mf[Q96_TEXTS];
static long q96_label_dc[Q96_TEXTS];
static long q96_accel_dc[Q96_TEXTS];
static long q96_height_mf;
static long q96_height_dc;
static int q96_dc_measured;

#define OD(width) {Q96_K_OD, 0, width}
#define ODF(width, flags) {Q96_K_OD, flags, width}
#define TX(text) {Q96_K_TX, 0, text}
#define TXF(text, flags) {Q96_K_TX, flags, text}
#define Q82D(value, flags) {Q96_K_Q82, flags, value}

/* draw2 first, as Q82MDRW had it; d2b, the same, opens in the bar as its submenu did. */
static const Q96Case q96_cases[] = {
    {"d2", 3, {Q82D(0, 0), Q82D(1, Q96_F_CHECK), TX(Q96_T_PLAIN)}},
    {"d2n", 3, {Q82D(0, 0), Q82D(1, 0), TX(Q96_T_PLAIN)}},
    {"d2p", 3, {Q82D(0, 0), Q82D(1, 0), TXF(Q96_T_PLAIN, Q96_F_CHECK)}},
    {"o20", 1, {OD(20)}},
    {"o120", 1, {OD(120)}},
    {"o60c", 1, {ODF(60, Q96_F_CHECK)}},
    {"xa", 1, {TX(Q96_T_A)}},
    {"xb", 1, {TX(Q96_T_B)}},
    {"xc", 1, {TX(Q96_T_C)}},
    {"g20a", 2, {OD(20), TX(Q96_T_A)}},
    {"g20b", 2, {OD(20), TX(Q96_T_B)}},
    {"g20c", 2, {OD(20), TX(Q96_T_C)}},
    {"g40a", 2, {OD(40), TX(Q96_T_A)}},
    {"g40b", 2, {OD(40), TX(Q96_T_B)}},
    {"g40c", 2, {OD(40), TX(Q96_T_C)}},
    {"g60a", 2, {OD(60), TX(Q96_T_A)}},
    {"g60b", 2, {OD(60), TX(Q96_T_B)}},
    {"g60c", 2, {OD(60), TX(Q96_T_C)}},
    {"g80a", 2, {OD(80), TX(Q96_T_A)}},
    {"g80b", 2, {OD(80), TX(Q96_T_B)}},
    {"g80c", 2, {OD(80), TX(Q96_T_C)}},
    {"g100a", 2, {OD(100), TX(Q96_T_A)}},
    {"g100b", 2, {OD(100), TX(Q96_T_B)}},
    {"g100c", 2, {OD(100), TX(Q96_T_C)}},
    {"g120a", 2, {OD(120), TX(Q96_T_A)}},
    {"g120b", 2, {OD(120), TX(Q96_T_B)}},
    {"g120c", 2, {OD(120), TX(Q96_T_C)}},
    {"r40b", 2, {TX(Q96_T_B), OD(40)}},
    {"r100b", 2, {TX(Q96_T_B), OD(100)}},
    {"k40", 2, {OD(40), TX(Q96_T_TAB)}},
    {"k100", 2, {OD(100), TX(Q96_T_TAB)}},
    {"k", 1, {TX(Q96_T_TAB)}},
    {"two", 3, {OD(30), OD(110), TX(Q96_T_B)}},
    {"c60b", 2, {OD(60), TXF(Q96_T_B, Q96_F_CHECK)}},
    {"p60b", 2, {OD(60), TXF(Q96_T_B, Q96_F_POPUP)}},
    {"d2b", 3, {Q82D(0, 0), Q82D(1, Q96_F_CHECK), TX(Q96_T_PLAIN)}},
};

#define Q96_CASES (sizeof(q96_cases) / sizeof(q96_cases[0]))
#define Q96_CASE_D2B (Q96_CASES - 1)

typedef struct Q96Drawn
{
    DWORD in_w;
    DWORD in_h;
    DWORD out_w;
    DWORD out_h;
    DWORD measures;
    DWORD draws;
    RECT rc;
} Q96Drawn;

static Q96Drawn q96_drawn[Q96_CASE_ITEMS];
static DWORD q96_case;
static UINT q96_case_base;
static HMENU q96_case_menu;

static void q96_extents_in(HDC dc, long *labels, long *accels, long *height)
{
    DWORD index;

    for (index = 0; index < Q96_TEXTS; index++) {
        SIZE size;

        size.cx = -1;
        size.cy = -1;
        GetTextExtentPoint32A(dc, q96_label_texts[index], lstrlenA(q96_label_texts[index]),
                              &size);
        labels[index] = size.cx;
        *height = size.cy;
        accels[index] = 0;
        if (q96_accel_texts[index][0] != '\0') {
            GetTextExtentPoint32A(dc, q96_accel_texts[index], lstrlenA(q96_accel_texts[index]),
                                  &size);
            accels[index] = size.cx;
        }
    }
}

/* The menu font as SPI_GETNONCLIENTMETRICS gives it, measured in a memory DC. */
static void q96_menu_font(void)
{
    static Q96Metrics metrics;
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HFONT font = NULL;
    HGDIOBJ old = NULL;
    BOOL got;

    probe_zero(&metrics, sizeof(metrics));
    metrics.cbSize = sizeof(metrics);
    got = SystemParametersInfoA(Q96_SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0);
    if (got) {
        font = CreateFontIndirectA(&metrics.lfMenuFont);
    }
    if (dc != NULL && font != NULL) {
        old = SelectObject(dc, font);
    }
    if (dc != NULL) {
        q96_extents_in(dc, q96_label_mf, q96_accel_mf, &q96_height_mf);
    }
    if (old != NULL) {
        SelectObject(dc, old);
    }
    if (font != NULL) {
        DeleteObject(font);
    }
    if (dc != NULL) {
        DeleteDC(dc);
    }
    ReleaseDC(NULL, screen);
    probe_start("mf");
    probe_u32("spi", (DWORD) got);
    probe_s32("lh", got ? metrics.lfMenuFont.lfHeight : 0);
    probe_s32("lw", got ? metrics.lfMenuFont.lfWeight : 0);
    probe_s32("mh", got ? metrics.iMenuHeight : 0);
    probe_s32("mw", got ? metrics.iMenuWidth : 0);
    probe_str("face", got ? metrics.lfMenuFont.lfFaceName : "-");
    probe_end();
}

static void q96_text_lines(void)
{
    DWORD index;

    for (index = 0; index < Q96_TEXTS; index++) {
        probe_start("wdx");
        probe_u32("t", index);
        probe_str("s", q96_label_texts[index]);
        probe_s32("mf", q96_label_mf[index]);
        probe_s32("dc", q96_dc_measured ? q96_label_dc[index] : -1);
        probe_s32("amf", q96_accel_mf[index]);
        probe_s32("adc", q96_dc_measured ? q96_accel_dc[index] : -1);
        probe_s32("h", q96_height_mf);
        probe_s32("hdc", q96_dc_measured ? q96_height_dc : -1);
        probe_end();
    }
}

/* The data an owner-drawn item of a case carries: its width and height, or Q82MDRW's step. */
static DWORD q96_case_data(const Q96Item *spec)
{
    return spec->kind == Q96_K_OD ? Q96_OD_DATA | (Q96_OD_HEIGHT << 16) | spec->value
                                  : 0xE0UL + spec->value;
}

/* A case's popup; item i has the id 3000 + 8 * index + i, whatever case is being read. */
static HMENU q96_case_build(DWORD index)
{
    const Q96Case *one = &q96_cases[index];
    HMENU menu = CreatePopupMenu();
    UINT base = 3000 + index * 8;
    DWORD item;

    for (item = 0; item < one->count && menu != NULL; item++) {
        const Q96Item *spec = &one->items[item];
        UINT id = base + item;
        UINT flags = (spec->flags & Q96_F_CHECK) ? MF_CHECKED : 0;

        if (spec->kind == Q96_K_TX && (spec->flags & Q96_F_POPUP)) {
            HMENU inner = CreatePopupMenu();

            AppendMenuA(inner, MF_STRING, id + 4, "Inner");
            AppendMenuA(menu, MF_STRING | MF_POPUP | flags, (UINT) inner,
                        q96_item_texts[spec->value]);
        } else if (spec->kind == Q96_K_TX) {
            AppendMenuA(menu, MF_STRING | flags, id, q96_item_texts[spec->value]);
        } else {
            AppendMenuA(menu, MF_OWNERDRAW | flags, id, (LPCSTR) q96_case_data(spec));
        }
    }
    return menu;
}

/*
 * The record of the case's owner-drawn item with this id and data. A popup
 * item's itemID is its submenu's handle, which may fall among the ids, so the
 * data must match as well.
 */
static Q96Drawn *q96_drawn_slot(UINT id, DWORD data)
{
    const Q96Case *one = &q96_cases[q96_case];
    DWORD item;

    if (q96_case_base == 0 || id < q96_case_base || id >= q96_case_base + Q96_CASE_ITEMS) {
        return NULL;
    }
    item = id - q96_case_base;
    if (item >= one->count || one->items[item].kind == Q96_K_TX ||
        q96_case_data(&one->items[item]) != data) {
        return NULL;
    }
    return &q96_drawn[item];
}

static void q96_width_item(const Q96Case *one, HWND window, int item)
{
    const Q96Item *spec = &one->items[item];
    const Q96Drawn *drawn = &q96_drawn[item];
    RECT rect;
    RECT screen;
    POINT owner;
    POINT inside;
    BOOL got = FALSE;

    probe_zero(&rect, sizeof(rect));
    if (q96_item_rect != NULL) {
        got = q96_item_rect(q96_a, q96_case_menu, (UINT) item, &rect);
    }
    owner.x = 0;
    owner.y = 0;
    inside.x = 0;
    inside.y = 0;
    ClientToScreen(q96_a, &owner);
    ClientToScreen(window, &inside);
    screen.left = rect.left - owner.x + inside.x;
    screen.top = rect.top - owner.y + inside.y;
    screen.right = rect.right - owner.x + inside.x;
    screen.bottom = rect.bottom - owner.y + inside.y;
    probe_start("wdi");
    probe_str("f", one->name);
    probe_u32("i", (DWORD) item);
    if (spec->kind == Q96_K_TX) {
        char runs[32];
        long top;
        long bottom;

        q96_ink(&screen, runs, sizeof(runs), &top, &bottom);
        probe_str("k", (spec->flags & Q96_F_POPUP) ? "txp" : "tx");
        probe_s32("v", q96_label_mf[spec->value]);
        probe_s32("a", q96_accel_mf[spec->value]);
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
static void q96_width_lines(DWORD level)
{
    const Q96Case *one = &q96_cases[q96_case];
    HWND window;
    RECT frame;
    RECT client;
    int count = GetMenuItemCount(q96_case_menu);
    int item;

    q96_refresh();
    window = q96_level_window(level);
    probe_zero(&frame, sizeof(frame));
    probe_zero(&client, sizeof(client));
    if (window != NULL) {
        GetWindowRect(window, &frame);
        GetClientRect(window, &client);
    }
    probe_start("wd");
    probe_str("f", one->name);
    probe_u32("lv", level);
    probe_str("w", q96_wname(window));
    probe_s32("ww", frame.right - frame.left);
    probe_s32("wh", frame.bottom - frame.top);
    probe_s32("cw", client.right);
    probe_s32("ch", client.bottom);
    probe_s32("n", (long) count);
    probe_end();
    if (window == NULL || !q96_capture()) {
        return;
    }
    for (item = 0; item < count && item < Q96_CASE_ITEMS; item++) {
        q96_width_item(one, window, item);
    }
}

/* ---- the hidden system window and the window order (Q96MENU2) --------------------------- */

#define Q96_WALK_MAX 512
static HWND q96_walk_list[Q96_WALK_MAX];
static DWORD q96_walk_count;

static BOOL CALLBACK q96_walk_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q96_walk_count < Q96_WALK_MAX) {
        q96_walk_list[q96_walk_count] = window;
        q96_walk_count++;
    }
    return TRUE;
}

static char q96_walk_code(HWND window)
{
    int visible = IsWindowVisible(window) != 0;
    DWORD ex;

    if (q96_is_menu_window(window)) {
        return visible ? 'M' : 'm';
    }
    if (window == q96_a) {
        return 'A';
    }
    if (window == q96_e) {
        return 'E';
    }
    ex = (DWORD) GetWindowLongA(window, GWL_EXSTYLE);
    if (ex & WS_EX_TOPMOST) {
        return visible ? 'T' : 't';
    }
    return visible ? 'O' : 'o';
}

static void q96_walk_line(const char *tag, const char *kind)
{
    char pattern[25];
    long hidden = -1;
    long shown = -1;
    long at_a = -1;
    DWORD index;

    for (index = 0; index < q96_walk_count; index++) {
        char code = q96_walk_code(q96_walk_list[index]);

        if (index < 24) {
            pattern[index] = code;
        }
        if (code == 'm' && hidden < 0) {
            hidden = (long) index;
        }
        if (code == 'M' && shown < 0) {
            shown = (long) index;
        }
        if (code == 'A') {
            at_a = (long) index;
        }
    }
    pattern[q96_walk_count < 24 ? q96_walk_count : 24] = '\0';
    probe_start(kind);
    probe_str("f", tag);
    probe_u32("n", q96_walk_count);
    probe_s32("im", hidden);
    probe_s32("iM", shown);
    probe_s32("ia", at_a);
    probe_str("p", pattern);
    probe_end();
}

/* GetWindow from the desktop's first child down, then EnumWindows, each as a pattern. */
static void q96_walk(const char *tag)
{
    HWND window = GetWindow(GetDesktopWindow(), GW_CHILD);

    q96_walk_count = 0;
    while (window != NULL && q96_walk_count < Q96_WALK_MAX) {
        q96_walk_list[q96_walk_count] = window;
        q96_walk_count++;
        window = GetWindow(window, GW_HWNDNEXT);
    }
    q96_walk_line(tag, "gw");
    q96_walk_count = 0;
    EnumWindows(q96_walk_one, 0);
    q96_walk_line(tag, "ew");
}

static BOOL CALLBACK q96_find_one(HWND window, LPARAM parameter)
{
    DWORD *count = (DWORD *) parameter;

    if (q96_is_menu_window(window)) {
        (*count)++;
        if (q96_system == NULL && !IsWindowVisible(window)) {
            q96_system = window;
        }
    }
    return TRUE;
}

/* With no menu open, the one #32768 there is the system's (82:17-19). */
static void q96_find_system(void)
{
    DWORD count = 0;

    q96_system = NULL;
    EnumWindows(q96_find_one, (LPARAM) &count);
    probe_start("hid");
    probe_str("f", "find");
    probe_u32("n", count);
    probe_set("sys", q96_system);
    probe_end();
}

/* The system's window asked what menu it holds, whether it shows one or not. */
static void q96_hidden(const char *tag)
{
    HWND window = q96_system;
    DWORD answer = 0;
    DWORD pid = 0;
    DWORD tid;
    RECT rect;
    int asked;

    if (window == NULL || !IsWindow(window)) {
        q96_missing("hid", tag);
        return;
    }
    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    tid = GetWindowThreadProcessId(window, &pid);
    asked = q96_ask_menu(window, &answer);
    probe_start("hid");
    probe_str("f", tag);
    probe_u32("v", (DWORD) (IsWindowVisible(window) != 0));
    probe_str("tid", tid == 0 ? "0" : tid == GetCurrentThreadId() ? "own" : "set");
    probe_str("pid", pid == 0 ? "0" : pid == GetCurrentProcessId() ? "own" : "set");
    probe_str("own", q96_wname(GetWindow(window, GW_OWNER)));
    probe_str("par", q96_wname(GetParent(window)));
    probe_rect("rc", &rect);
    probe_str("hm", asked ? q96_menu_answer(answer) : "fail");
    probe_end();
}

/* ---- parts of items as CRCs (Q96MENU2's pictures) ------------------------------------------ */

/* The left (part 0) or right (part 1) 20 pixels of each item of level 1. */
static void q96_pcr_lines(int index, int part)
{
    HMENU menu = q96_menus[index];
    int count = GetMenuItemCount(menu);
    int item;

    if (!q96_capture()) {
        return;
    }
    for (item = 0; item < count && item < 8; item++) {
        RECT rect;

        if (!q96_item_screen(index, 1, item, &rect)) {
            continue;
        }
        if (part == 0) {
            rect.right = rect.left + 20;
        } else {
            rect.left = rect.right - 20;
        }
        probe_start("pcr");
        probe_str("f", q96_tag);
        probe_u32("i", (DWORD) item);
        probe_str("p", part == 0 ? "l" : "r");
        probe_rect("rc", &rect);
        probe_hex("crc", q96_crc_rect(&rect));
        probe_hex("st", GetMenuState(menu, (UINT) item, MF_BYPOSITION));
        probe_end();
    }
}

/* ---- TrackPopupMenuEx's level-1 window, call by call (Q96MENU3) ------------------------ */

static HWND q96_tw[2];

static void q96_tw_record(DWORD slot)
{
    q96_refresh();
    if (slot < 2) {
        q96_tw[slot] = q96_level_window(1);
    }
}

/* ---- the last error at each message (Q96MENU3) -------------------------------------------- */

#define Q96_ERRS 24
static UINT q96_err_message[Q96_ERRS];
static DWORD q96_err_value[Q96_ERRS];
static DWORD q96_err_seq[Q96_ERRS];
static DWORD q96_err_count;
static DWORD q96_err_messages;
static int q96_err_on;
static int q96_err_wanted;

/* ---- the hover phases' world (Q96HOVR, Q96HOVX) -------------------------------------------- */

typedef struct Q96Event
{
    DWORD time;
    UINT message;
    DWORD wparam;
    DWORD menu;
} Q96Event;

#define Q96_EVENTS 200
static Q96Event q96_events[Q96_EVENTS];
static DWORD q96_event_count;
static int q96_event_on;
static DWORD q96_base;

#define Q96_JOB_PHASE 1
#define Q96_JOB_KEY 2
#define Q96_JOB_CROSS 3
#define Q96_SAMPLES 16
#define Q96_CHANGES 8

static int q96_job;
static BYTE q96_job_key;
static HANDLE q96_hv_event;
static volatile LONG q96_hv_open_ready;
static volatile LONG q96_hv_quit;
static volatile LONG q96_hv_done;
static POINT q96_hv_file[4];
static POINT q96_hv_open[6];
static POINT q96_hv_out;
static DWORD q96_hv_misses;
static const char *q96_hv_stop = "-";
static long q96_s_asked[Q96_SAMPLES];
static BYTE q96_s_back_kind[Q96_SAMPLES];
static DWORD q96_s_edge[Q96_SAMPLES];
static DWORD q96_s_move[Q96_SAMPLES];
static DWORD q96_s_second[Q96_SAMPLES];
static DWORD q96_s_vis[Q96_SAMPLES];
static DWORD q96_s_back[Q96_SAMPLES];
static DWORD q96_s_gone[Q96_SAMPLES];
static long q96_s_drop[Q96_SAMPLES];
static long q96_s_rise[Q96_SAMPLES];
static long q96_s_hl1[Q96_SAMPLES];
static long q96_s_hl2[Q96_SAMPLES];
static long q96_s_end[Q96_SAMPLES];
static DWORD q96_sample_count;
static DWORD q96_change_time[Q96_CHANGES];
static DWORD q96_change_level[Q96_CHANGES];
static DWORD q96_changes;
static DWORD q96_grid[5];
static DWORD q96_grid_count;

/* The first thread's part, at an idle: level 1's points, then the go. */
static void q96_hv_go(void)
{
    DWORD item;

    for (item = 0; item < 4; item++) {
        if (!q96_item_point(M_FILE, (int) item, 1, &q96_hv_file[item])) {
            q96_hv_stop = "points";
        }
    }
    q96_out_point(&q96_hv_out);
    SetEvent(q96_hv_event);
}

static void q96_hv_centres(void)
{
    DWORD item;

    for (item = 0; item < 6; item++) {
        q96_item_point(M_OPEN, (int) item, 2, &q96_hv_open[item]);
    }
    q96_hv_open_ready = 1;
}

/* ---- the second thread's world (Q96THRD) --------------------------------------------- */

#define Q96_GO (WM_USER + 0x196)
#define Q96_STOP (WM_USER + 0x197)
#define Q96_QUITB (WM_USER + 0x198)
#define Q96_T2_GUARD_TIMER 0x61
#define Q96_T2_STOP_TIMER 0x62
#define Q96_T2_EVENTS 64

static Q96Event q96_t2_events[Q96_T2_EVENTS];
static volatile LONG q96_t2_event_count;
static volatile LONG q96_t2_idle;
static volatile LONG q96_t2_enters;
static volatile LONG q96_t2_exits;
static volatile LONG q96_t2_guards;
static volatile LONG q96_t2_log;
static volatile LONG q96_t2_snapped;
static DWORD q96_t2_base;
static DWORD q96_t2_all;
static DWORD q96_t2_shown;
static BYTE q96_t2_flags[4];

/* ---- the script, run at each idle ---------------------------------------------------------- */

static void q96_abort(const char *why)
{
    probe_start("stuck");
    probe_str("f", q96_phase_name);
    probe_u32("s", q96_step);
    probe_u32("op", q96_script != NULL ? q96_script[q96_step].op : 0);
    probe_u32("lv", q96_count_own());
    probe_str("why", why);
    probe_end();
    q96_aborted = 1;
    q96_abort_tick = GetTickCount();
    q96_abort_rounds = 1;
    q96_escape_all();
}

static void q96_next(void)
{
    q96_step++;
    q96_step_since = GetTickCount();
}

static void q96_poll_arm(DWORD ms)
{
    if (q96_poll_on && !q96_poll_armed && q96_a != NULL) {
        SetTimer(q96_a, Q96_POLL_TIMER, ms, NULL);
        q96_poll_armed = 1;
    }
}

static void q96_poll_disarm(void)
{
    if (q96_poll_armed) {
        KillTimer(q96_a, Q96_POLL_TIMER);
        q96_poll_armed = 0;
    }
}

static void q96_drive(void)
{
    for (;;) {
        const Q96Step *step;
        DWORD now;

        /* Only inside a loop: a poll timer that comes due after one ended does nothing. */
        if (q96_script == NULL || q96_exits >= q96_enters) {
            return;
        }
        now = GetTickCount();
        if (q96_aborted) {
            /* A loop that outlives its Escapes gets more, a few times. */
            if (now - q96_abort_tick >= Q96_REPEAT_MS && q96_abort_rounds < 4) {
                q96_abort_tick = now;
                q96_abort_rounds++;
                q96_escape_all();
            }
            return;
        }
        step = &q96_script[q96_step];
        if (now - q96_step_since > q96_step_ms) {
            q96_abort(step->op == Q96_OP_END ? "end" : "time");
            return;
        }
        switch (step->op) {
            case Q96_OP_END:
                q96_poll_arm(Q96_POLL_TICK_MS);
                return;

            case Q96_OP_WAIT:
                if (q96_count_own() != step->a) {
                    q96_poll_arm(Q96_POLL_TICK_MS);
                    return;
                }
                q96_next();
                break;

            case Q96_OP_DUMP:
                q96_make_tag();
                q96_dump(q96_tag, &step->a);
                q96_next();
                break;

            case Q96_OP_KEY:
                q96_next();
                probe_in_key(step->a);
                return;

            case Q96_OP_SHOT:
                q96_shoot(q96_shot_names[step->a]);
                q96_next();
                break;

            case Q96_OP_PC:
                q96_make_tag();
                q96_pc_lines(q96_tag);
                q96_next();
                break;

            case Q96_OP_GO:
                q96_hv_go();
                q96_next();
                break;

            case Q96_OP_CENTRES:
                if (q96_count_own() < 2) {
                    q96_poll_arm(Q96_POLL_TICK_MS);
                    return;
                }
                q96_hv_centres();
                q96_next();
                break;

            case Q96_OP_WIDTH:
                q96_width_lines(step->a);
                q96_next();
                break;

            case Q96_OP_WAITHL:
                if (!(GetMenuState(q96_menus[step->a], step->b, MF_BYPOSITION) & MF_HILITE)) {
                    q96_poll_arm(Q96_POLL_FAST_MS);
                    return;
                }
                q96_next();
                break;

            case Q96_OP_PAUSE:
                if (now - q96_step_since < (DWORD) step->a * 10) {
                    q96_poll_arm(Q96_POLL_FAST_MS);
                    return;
                }
                q96_next();
                break;

            case Q96_OP_QUIT:
                /* Escape until the loop ends, one a step apart: each closes a level. */
                if (now - q96_quit_tick >= Q96_QUIT_MS) {
                    q96_quit_tick = now;
                    probe_in_key(VK_ESCAPE);
                }
                q96_poll_arm(Q96_POLL_FAST_MS);
                return;

            case Q96_OP_PCR:
                q96_make_tag();
                q96_pcr_lines(step->a, step->b);
                q96_next();
                break;

            case Q96_OP_WALK:
                q96_make_tag();
                q96_walk(q96_tag);
                q96_next();
                break;

            case Q96_OP_GO2:
                q96_t2_idle = 0;
                PostMessageA(q96_b, Q96_GO, step->a, 0);
                q96_next();
                break;

            case Q96_OP_WAIT2:
                if (!q96_t2_idle && now - q96_step_since < 1500) {
                    q96_poll_arm(Q96_POLL_FAST_MS);
                    return;
                }
                q96_next();
                break;

            case Q96_OP_STOP2:
                PostMessageA(q96_b, Q96_STOP, 0, 0);
                q96_next();
                break;

            case Q96_OP_WAIT2END:
                if (q96_t2_exits < q96_t2_enters && now - q96_step_since < 1500) {
                    q96_poll_arm(Q96_POLL_FAST_MS);
                    return;
                }
                q96_next();
                break;

            case Q96_OP_TWREC:
                q96_tw_record(step->a);
                q96_next();
                break;

            default:
                q96_abort("op");
                return;
        }
    }
}

/* ---- the window procedure ----------------------------------------------------------------- */

static void q96_measure_line(const char *tag, const MEASUREITEMSTRUCT *item)
{
    int index = q96_menu_index((HMENU) item->itemID);

    probe_start(tag);
    probe_u32("t", item->CtlType);
    probe_u32("cid", item->CtlID);
    if (index > 0) {
        probe_str("item", q96_menu_names[index]);
    } else {
        probe_u32("item", item->itemID);
    }
    probe_u32("w", item->itemWidth);
    probe_u32("h", item->itemHeight);
    probe_hex("d", item->itemData);
    probe_end();
}

static void q96_draw_line(const DRAWITEMSTRUCT *item)
{
    int index = q96_menu_index((HMENU) item->itemID);

    probe_start("odi");
    probe_str("m", q96_menu_name((HMENU) item->hwndItem));
    if (index > 0) {
        probe_str("item", q96_menu_names[index]);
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
static void q96_measure(MEASUREITEMSTRUCT *item)
{
    DWORD data = item->itemData;

    if ((data & 0xFF000000UL) == Q96_OD_DATA) {
        item->itemWidth = data & 0xFFF;
        item->itemHeight = (data >> 16) & 0xFF;
    } else {
        DWORD step = data & 0xF;

        item->itemWidth = 48 + step * 6;
        item->itemHeight = 12 + step * 5;
    }
}

/* Q82MDRW's drawing, no text: a fill, a frame and a box coloured by the state. */
static void q96_draw(const DRAWITEMSTRUCT *item)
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

static void q96_trace(char kind, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
        case WM_INITMENU:
        case WM_INITMENUPOPUP:
            probe_trace(kind, window, message, q96_menu_token((HMENU) wparam), lparam);
            break;

        case WM_MENUSELECT:
        case WM_MENUCHAR:
            probe_trace(kind, window, message, wparam, q96_menu_token((HMENU) lparam));
            break;

        case WM_ENTERIDLE:
            q96_refresh();
            probe_trace(kind, window, message, wparam, q96_window_token((HWND) lparam));
            break;

        case Q96_WM_NEXTMENU:
            probe_trace(kind, window, message, wparam, lparam != 0);
            if (lparam != 0) {
                const Q96NextMenu *next = (const Q96NextMenu *) lparam;

                probe_start("nxm");
                probe_str("in", q96_menu_name(next->in));
                probe_str("nx", q96_menu_name(next->next));
                probe_str("hw", q96_wname(next->window));
                probe_end();
            }
            break;

        case WM_MEASUREITEM:
            probe_trace(kind, window, message, wparam, lparam != 0);
            if (lparam != 0) {
                q96_measure_line("omi", (const MEASUREITEMSTRUCT *) lparam);
            }
            break;

        case WM_DRAWITEM:
            probe_trace(kind, window, message, wparam, lparam != 0);
            if (lparam != 0) {
                q96_draw_line((const DRAWITEMSTRUCT *) lparam);
            }
            break;

        default:
            probe_trace_x(kind, window, message, wparam, lparam);
            break;
    }
}

/*
 * WM_MENUCHAR in Q96MENU3's kx phases: Q in More executes Gamma (2), Q in Open
 * executes Text (0), P in Open executes More (1), a popup item.
 */
static LRESULT q96_menuchar(WPARAM wparam, HMENU menu)
{
    int letter = (int) (LOWORD(wparam) | 0x20);

    if (letter == 'q' && menu == q96_menus[M_MORE]) {
        return MAKELONG(2, Q96_MNC_EXECUTE);
    }
    if (letter == 'q' && menu == q96_menus[M_OPEN]) {
        return MAKELONG(0, Q96_MNC_EXECUTE);
    }
    if (letter == 'p' && menu == q96_menus[M_OPEN]) {
        return MAKELONG(1, Q96_MNC_EXECUTE);
    }
    return -1;
}

/* The hover phases' record of the menu's messages, written by this thread alone. */
static void q96_event_note(UINT message, WPARAM wparam, LPARAM lparam)
{
    Q96Event *event;

    if (!q96_event_on || q96_event_count >= Q96_EVENTS) {
        return;
    }
    if (message != WM_MENUSELECT && message != WM_INITMENUPOPUP &&
        message != WM_ENTERMENULOOP && message != WM_EXITMENULOOP) {
        return;
    }
    event = &q96_events[q96_event_count];
    event->time = q96_now();
    event->message = message;
    event->wparam = (DWORD) wparam;
    event->menu = 0;
    if (message == WM_MENUSELECT) {
        event->menu = (DWORD) q96_menu_index((HMENU) lparam);
    } else if (message == WM_INITMENUPOPUP) {
        event->menu = (DWORD) q96_menu_index((HMENU) wparam);
        event->wparam = (DWORD) lparam;
    }
    q96_event_count++;
}

static LRESULT q96_answer(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
        case WM_ENTERIDLE:
            if (wparam == MSGF_MENU) {
                q96_drive();
            }
            return 0;

        case WM_TIMER:
            if (wparam == Q96_POLL_TIMER) {
                q96_poll_disarm();
                q96_drive();
                return 0;
            }
            break;

        case WM_MENUCHAR:
            if (q96_menuchar_mode) {
                LRESULT answer = q96_menuchar(wparam, (HMENU) lparam);

                if (answer != -1) {
                    return answer;
                }
            }
            break;

        case WM_ENTERMENULOOP:
            q96_enters++;
            break;

        case WM_EXITMENULOOP:
            q96_exits++;
            q96_exit_tick = GetTickCount();
            break;

        case WM_COMMAND:
            q96_command = LOWORD(wparam);
            q96_commands++;
            return 0;

        case WM_MEASUREITEM:
            if (lparam != 0 && ((MEASUREITEMSTRUCT *) lparam)->CtlType == ODT_MENU) {
                MEASUREITEMSTRUCT *item = (MEASUREITEMSTRUCT *) lparam;
                Q96Drawn *slot = q96_drawn_slot(item->itemID, item->itemData);

                if (slot != NULL && slot->measures == 0) {
                    slot->in_w = item->itemWidth;
                    slot->in_h = item->itemHeight;
                }
                q96_measure(item);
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
                Q96Drawn *slot = q96_drawn_slot(item->itemID, item->itemData);

                /* The font Windows draws menus in, as its own DC holds it. */
                if (!q96_dc_measured) {
                    q96_extents_in(item->hDC, q96_label_dc, q96_accel_dc, &q96_height_dc);
                    q96_dc_measured = 1;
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
                q96_draw(item);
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

static LRESULT CALLBACK q96_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    DWORD error = GetLastError();
    char kind = probe_ms_enter();
    int traced = q96_trace_on && probe_quiet == 0 && window == q96_a && message != WM_TIMER &&
                 (message != WM_ENTERIDLE || q96_trace_idle);
    LRESULT result;

    /*
     * The error log: what the last error was as each message came, wherever it
     * is no longer the mark set after the message before, so the message after
     * which the system changed it is named. Our own calls are wiped at the end.
     */
    if (q96_err_on && window == q96_a) {
        q96_err_messages++;
        if (error != Q96_SENTINEL && q96_err_count < Q96_ERRS) {
            q96_err_message[q96_err_count] = message;
            q96_err_value[q96_err_count] = error;
            q96_err_seq[q96_err_count] = q96_err_messages;
            q96_err_count++;
        }
    }
    if (window == q96_a) {
        q96_event_note(message, wparam, lparam);
    }
    if (message == WM_ENTERIDLE) {
        q96_idles++;
        if (q96_first_idle) {
            q96_first_idle = 0;
            q96_named = lparam != 0 ? 1 : 2;
        }
    }
    if (traced) {
        q96_trace(kind, window, message, wparam, lparam);
    }
    result = q96_answer(window, message, wparam, lparam);
    if (traced) {
        probe_result(message, result);
        if (message == WM_MEASUREITEM && lparam != 0) {
            q96_measure_line("omi2", (const MEASUREITEMSTRUCT *) lparam);
        }
    }
    if (q96_err_on && window == q96_a) {
        SetLastError(Q96_SENTINEL);
    }
    probe_ms_leave();
    return result;
}

/* Window e's: no limit on how narrow it may be made, everything else Windows'. */
static LRESULT CALLBACK q96_e_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_GETMINMAXINFO && lparam != 0) {
        MINMAXINFO *limits = (MINMAXINFO *) lparam;

        limits->ptMinTrackSize.x = 1;
        limits->ptMinTrackSize.y = 1;
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* ---- phases --------------------------------------------------------------------------------- */

static void q96_phase_begin(const char *name, const Q96Step *script, DWORD step_ms)
{
    probe_phase(name);
    q96_phase_name = name;
    q96_script = script;
    q96_step = 0;
    q96_step_ms = step_ms;
    q96_step_since = GetTickCount();
    q96_phase_start = q96_step_since;
    q96_aborted = 0;
    q96_abort_rounds = 0;
    q96_quit_tick = 0;
    q96_dumps = 0;
    q96_dumped = 0;
    q96_enters = 0;
    q96_exits = 0;
    q96_idles = 0;
    q96_command = 0;
    q96_commands = 0;
    q96_first_idle = 1;
    q96_named = 0;
}

static void q96_phase_end(void)
{
    DWORD steps = q96_step;

    q96_script = NULL;
    q96_poll_disarm();
    probe_start("end");
    probe_str("f", q96_phase_name);
    probe_u32("s", steps);
    probe_u32("ab", (DWORD) q96_aborted);
    probe_u32("ent", q96_enters);
    probe_u32("ex", q96_exits);
    probe_u32("cmd", q96_command);
    probe_u32("ncmd", q96_commands);
    probe_u32("named", q96_named);
    probe_end();
    probe_start("endt");
    probe_str("f", q96_phase_name);
    probe_u32("idle", q96_idles);
    probe_u32("ms", GetTickCount() - q96_phase_start);
    probe_end();
    q96_make_tag();
    q96_dump_none(q96_tag);
}

/* Until the loop has ended and settled, or never began, or ran too long. */
static void q96_pump_loop(DWORD most)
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
        if (q96_exits > 0 && now - q96_exit_tick >= Q96_SETTLE_MS) {
            return;
        }
        if (q96_enters == 0 && now - start >= Q96_LOOP_START_MS) {
            probe_start("noloop");
            probe_str("f", q96_phase_name);
            probe_end();
            return;
        }
        if (now - start >= most) {
            probe_start("toolong");
            probe_str("f", q96_phase_name);
            probe_end();
            return;
        }
        Sleep(10);
    }
}

/* a in front, and no menu window of this thread left showing from before. */
static void q96_ready(void)
{
    probe_quiet++;
    SetForegroundWindow(q96_a);
    q96_pump(100);
    probe_quiet--;
    if (q96_count_own() != 0) {
        probe_start("left");
        probe_u32("v", q96_count_own());
        probe_end();
        q96_escape_all();
        q96_pump_quiet(300);
    }
    probe_in_park();
}

#define Q96_OPEN_ALT 0
#define Q96_OPEN_CLICK 1

static void q96_bar_phase(const char *name, const Q96Step *script, int how, BYTE key,
                          DWORD step_ms, DWORD most)
{
    if (q96_too_late(name)) {
        return;
    }
    q96_ready();
    q96_phase_begin(name, script, step_ms);
    probe_in_watch(most - 500);
    if (how == Q96_OPEN_ALT) {
        probe_in_chord(VK_MENU, key);
    } else {
        q96_click_item(M_BAR, key, 0);
    }
    q96_pump_loop(most);
    probe_in_watch_off();
    q96_phase_end();
}

static void q96_track_phase(const char *name, const Q96Step *script, int menu, UINT flags, int x,
                            int y)
{
    BOOL result;
    DWORD error;

    if (q96_too_late(name)) {
        return;
    }
    q96_ready();
    q96_phase_begin(name, script, Q96_STEP_MS);
    if (q96_track_ex == NULL) {
        q96_missing("tpm", "TrackPopupMenuEx");
        q96_phase_end();
        return;
    }
    probe_in_watch(Q96_PHASE_MS);
    if (q96_err_wanted) {
        q96_err_count = 0;
        q96_err_messages = 0;
        q96_err_on = 1;
    }
    q96_arm();
    result = q96_track_ex(q96_menus[menu], flags, x, y, q96_a, NULL);
    error = GetLastError();
    q96_err_on = 0;
    probe_in_watch_off();
    q96_pump(Q96_SETTLE_MS);
    probe_start("tpm");
    probe_str("f", name);
    probe_hex("r", (DWORD) result);
    q96_err("e", error);
    probe_u32("named", q96_named);
    probe_end();
    q96_phase_end();
}

/* ---- templates in memory ------------------------------------------------------------------ */

#define Q96_TPL_BYTES 0x11000UL

static DWORD q96_tpl_store[Q96_TPL_BYTES / 4];
static DWORD q96_tpl_length;

static void q96_tpl_begin(void)
{
    probe_zero(q96_tpl_store, sizeof(q96_tpl_store));
    q96_tpl_length = 0;
}

static void q96_tpl_word(DWORD value)
{
    BYTE *bytes = (BYTE *) q96_tpl_store;

    if (q96_tpl_length + 2 <= sizeof(q96_tpl_store)) {
        bytes[q96_tpl_length] = (BYTE) value;
        bytes[q96_tpl_length + 1] = (BYTE) (value >> 8);
    }
    q96_tpl_length += 2;
}

static void q96_tpl_dword(DWORD value)
{
    q96_tpl_word(value & 0xFFFF);
    q96_tpl_word(value >> 16);
}

static void q96_tpl_text(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        q96_tpl_word((BYTE) text[index]);
    }
    q96_tpl_word(0);
}

/* @p length letters a, b, c ... as Unicode, and the terminator. */
static void q96_tpl_letters(DWORD length)
{
    DWORD index;

    for (index = 0; index < length; index++) {
        q96_tpl_word((DWORD) ('a' + index % 26));
    }
    q96_tpl_word(0);
}

static void q96_tpl_align(void)
{
    if (q96_tpl_length & 2) {
        q96_tpl_word(0);
    }
}

/* MENUEX_TEMPLATE_ITEM: type, state, id, resinfo, text, DWORD-aligned, a popup's help id. */
static void q96_tpl_ex(DWORD id, DWORD resinfo, const char *text, DWORD help)
{
    q96_tpl_dword(0);
    q96_tpl_dword(0);
    q96_tpl_dword(id);
    q96_tpl_word(resinfo);
    q96_tpl_text(text);
    q96_tpl_align();
    if (resinfo & Q96_MENUEX_POPUP) {
        q96_tpl_dword(help);
    }
}

/* ---- the menus and window a --------------------------------------------------------------- */

static HMENU q96_popup_of(int index)
{
    q96_menus[index] = CreatePopupMenu();
    return q96_menus[index];
}

/* File's tree, or TrackPopupMenuEx's with ids 1000 higher, as Q82MENU has them. */
static void q96_build_tree(int first, int second, int third, UINT base)
{
    HMENU more = q96_popup_of(third);
    HMENU open = q96_popup_of(second);
    HMENU file = q96_popup_of(first);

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

static void q96_build_breaks(int index)
{
    static const char *const breaks[9] = {"Alpha", "Bravo", "Charlie", "Delta", "Echo",
                                          "Foxtrot", "Golf",  "Hotel",   "India"};
    HMENU menu = q96_popup_of(index);
    DWORD item;

    for (item = 0; item < 9; item++) {
        UINT flags = MF_STRING;

        if (item == 3) {
            flags |= MF_MENUBREAK;
        } else if (item == 6) {
            flags |= MF_MENUBARBREAK;
        }
        AppendMenuA(menu, flags, 1500 + (index == M_BRK2 ? 100 : 0) + item, breaks[item]);
    }
}

/*
 * Q82MENU's bar: File, Edit, Draw (owner-drawn, its third item a submenu),
 * Long (40 items) and Breaks (three columns). Draw's submenu is width case
 * d2b, draw2 as Q82MDRW built it.
 */
static void q96_build_menus(void)
{
    HMENU menu;
    char text[16];
    DWORD index;

    q96_build_tree(M_FILE, M_OPEN, M_MORE, 1100);
    q96_build_tree(M_T1, M_T2, M_T3, 2100);
    menu = q96_popup_of(M_EDIT);
    AppendMenuA(menu, MF_STRING, 1200, "&Undo");
    AppendMenuA(menu, MF_STRING, 1201, "Cu&t");
    AppendMenuA(menu, MF_STRING, 1202, "&Copy");
    q96_menus[M_DRAW2] = q96_case_build(Q96_CASE_D2B);
    menu = q96_popup_of(M_DRAW);
    AppendMenuA(menu, MF_OWNERDRAW, 1300, (LPCSTR) 0xD0);
    AppendMenuA(menu, MF_OWNERDRAW, 1301, (LPCSTR) 0xD1);
    AppendMenuA(menu, MF_OWNERDRAW | MF_POPUP, (UINT) q96_menus[M_DRAW2], (LPCSTR) 0xD2);
    AppendMenuA(menu, MF_OWNERDRAW | MF_GRAYED | MF_CHECKED, 1303, (LPCSTR) 0xD3);
    menu = q96_popup_of(M_LONG);
    for (index = 0; index < 40; index++) {
        DWORD length = q96_cat(text, 0, sizeof(text), index < 9 ? "Item 0" : "Item ");

        q96_cat_u32(text, length, sizeof(text), index + 1);
        AppendMenuA(menu, MF_STRING, 1400 + index, text);
    }
    q96_build_breaks(M_BRK);
    menu = CreateMenu();
    q96_menus[M_BAR] = menu;
    AppendMenuA(menu, MF_POPUP, (UINT) q96_menus[M_FILE], "&File");
    AppendMenuA(menu, MF_POPUP, (UINT) q96_menus[M_EDIT], "&Edit");
    AppendMenuA(menu, MF_POPUP, (UINT) q96_menus[M_DRAW], "&Draw");
    AppendMenuA(menu, MF_POPUP, (UINT) q96_menus[M_LONG], "&Long");
    AppendMenuA(menu, MF_POPUP, (UINT) q96_menus[M_BRK], "&Breaks");
}

static LRESULT CALLBACK q96_b_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

static void q96_register(void)
{
    WNDCLASSA kind;

    probe_zero(&kind, sizeof(kind));
    kind.lpfnWndProc = q96_proc;
    kind.hInstance = q96_instance;
    kind.hCursor = LoadCursorA(NULL, IDC_ARROW);
    kind.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    kind.lpszClassName = Q96_CLASS;
    RegisterClassA(&kind);
    kind.lpfnWndProc = q96_e_proc;
    kind.lpszClassName = Q96_CLASS_E;
    RegisterClassA(&kind);
    kind.lpfnWndProc = q96_b_proc;
    kind.lpszClassName = Q96_CLASS_B;
    RegisterClassA(&kind);
}

/* Window a with its bar, in front; its system menu its own. */
static int q96_window_a(void)
{
    static const BYTE bar_only[3] = {M_BAR, 0, 0};

    probe_quiet++;
    q96_a = CreateWindowExA(0, Q96_CLASS, "Q96", WS_OVERLAPPEDWINDOW, 20, 20, 320, 240, NULL,
                            q96_menus[M_BAR], q96_instance, NULL);
    if (q96_a != NULL) {
        probe_name_window(q96_a, "a");
        q96_menus[M_SYS] = GetSystemMenu(q96_a, FALSE);
        ShowWindow(q96_a, SW_SHOW);
        UpdateWindow(q96_a);
        SetForegroundWindow(q96_a);
        q96_pump(400);
    }
    probe_quiet--;
    probe_check(q96_a != NULL && q96_menus[M_MORE] != NULL && q96_menus[M_BAR] != NULL,
                "created");
    if (q96_a == NULL) {
        return 0;
    }
    q96_tokens();
    q96_phase_name = "start";
    q96_dumped = 0;
    q96_dump("start", bar_only);
    return 1;
}

static void q96_window_a_end(void)
{
    probe_phase("close");
    probe_quiet++;
    if (q96_a != NULL) {
        DestroyWindow(q96_a);
    }
    q96_pump(200);
    probe_quiet--;
    probe_check(q96_a == NULL || !IsWindow(q96_a), "closed");
    /* The bar went with a; the tree TrackPopupMenuEx showed is this probe's to free. */
    if (q96_menus[M_T1] != NULL) {
        DestroyMenu(q96_menus[M_T1]);
    }
}

/* ---- Q96MENU2: the system's window, the widths ------------------------------------------- */

static const Q96Step q96_s_kopen[] = {
    S_WAIT(1),       S_WALK,          S_DUMP(M_FILE, 0, 0), S_KEY(VK_DOWN), S_WAITHL(M_FILE, 1),
    S_KEY(VK_RIGHT), S_WAIT(2),       S_WALK,               S_QUIT,
};

static const Q96Step q96_s_width[] = {
    S_WAIT(1), S_WIDTH(1), S_KEY(VK_ESCAPE), S_END,
};

/* Alt+D leaves the first item selected; draw2 hangs from the third. */
static const Q96Step q96_s_odraw[] = {
    S_WAIT(1),       S_KEY(VK_DOWN), S_WAITHL(M_DRAW, 1), S_KEY(VK_DOWN), S_WAITHL(M_DRAW, 2),
    S_KEY(VK_RIGHT), S_WAIT(2),      S_WIDTH(2),          S_PC,           S_QUIT,
};

static void q96_case_select(DWORD index, HMENU menu)
{
    q96_case = index;
    q96_case_base = 3000 + index * 8;
    q96_case_menu = menu;
    probe_zero(q96_drawn, sizeof(q96_drawn));
}

/* One case: its popup by TrackPopupMenuEx, read at the first idle, escaped, freed. */
static void q96_width_case(DWORD index)
{
    const Q96Case *one = &q96_cases[index];
    HMENU menu;
    BOOL result = FALSE;
    DWORD error;

    if (q96_too_late(one->name)) {
        return;
    }
    menu = q96_case_build(index);
    q96_case_select(index, menu);
    q96_menus[M_CASE] = menu;
    if (q96_count_own() != 0 || !probe_in_front()) {
        q96_ready();
    }
    q96_phase_begin(one->name, q96_s_width, Q96_STEP_MS);
    probe_in_watch(Q96_PHASE_MS);
    q96_arm();
    if (q96_track_ex != NULL && menu != NULL) {
        result = q96_track_ex(menu, TPM_LEFTALIGN | Q96_TPM_RETURNCMD, 60, 80, q96_a, NULL);
    }
    error = GetLastError();
    probe_in_watch_off();
    q96_pump(Q96_QUICK_MS);
    q96_script = NULL;
    q96_poll_disarm();
    probe_start("we");
    probe_str("f", one->name);
    probe_hex("r", (DWORD) result);
    q96_err("e", error);
    probe_u32("s", q96_step);
    probe_u32("ab", (DWORD) q96_aborted);
    probe_u32("ent", q96_enters);
    probe_u32("ex", q96_exits);
    probe_u32("idle", q96_idles);
    probe_end();
    q96_menus[M_CASE] = NULL;
    q96_case_base = 0;
    if (menu != NULL) {
        DestroyMenu(menu);
    }
}

static void q96_width_grid(void)
{
    DWORD index;

    q96_menu_font();
    q96_trace_on = 0;
    for (index = 0; index < Q96_CASES; index++) {
        if (index != Q96_CASE_D2B) {
            q96_width_case(index);
        }
    }
    /* draw2 again as Q82MDRW opened it: from the bar's Draw, by keys. */
    q96_case_select(Q96_CASE_D2B, q96_menus[M_DRAW2]);
    q96_bar_phase("odraw", q96_s_odraw, Q96_OPEN_ALT, 'D', Q96_STEP_MS, Q96_PHASE_MS);
    q96_case_base = 0;
    q96_trace_on = 1;
    q96_text_lines();
}

/* ---- Q96MENU2: the pictures -------------------------------------------------------------- */

static const Q96Step q96_s_rbul[] = {
    S_WAIT(1),          S_DUMP(M_RB, 0, 0), S_PCR(M_RB, 0),          S_SHOT(Q96_SHOT_R1),
    S_KEY(VK_DOWN),     S_WAITHL(M_RB, 0),  S_PCR(M_RB, 0),          S_SHOT(Q96_SHOT_R2),
    S_QUIT,
};

/* A grayed item may not take the selection: the second Down is given time instead. */
static const Q96Step q96_s_garrow[] = {
    S_WAIT(1),           S_DUMP(M_GA, 0, 0), S_PCR(M_GA, 1),          S_SHOT(Q96_SHOT_G1),
    S_KEY(VK_DOWN),      S_WAITHL(M_GA, 0),  S_KEY(VK_DOWN),          S_PAUSE(30),
    S_DUMP(M_GA, 0, 0),  S_PCR(M_GA, 1),     S_SHOT(Q96_SHOT_G2),     S_KEY(VK_RIGHT),
    S_PAUSE(40),         S_DUMP(0, 0, 0),    S_QUIT,
};

static char q96_radio_text[] = "Radio &four";

/* Two radio items, the first checked by CheckMenuRadioItem; a check; a grayed checked radio. */
static void q96_radio_picture(void)
{
    HMENU menu = q96_popup_of(M_RB);
    MENUITEMINFOA info;

    AppendMenuA(menu, MF_STRING, 1601, "Radio &one");
    AppendMenuA(menu, MF_STRING, 1602, "Radio &two");
    AppendMenuA(menu, MF_STRING | MF_CHECKED, 1603, "&Check three");
    AppendMenuA(menu, MF_STRING | MF_GRAYED, 1604, q96_radio_text);
    AppendMenuA(menu, MF_STRING, 1605, "&Plain five");
    if (q96_radio != NULL) {
        q96_radio(menu, 0, 1, 0, MF_BYPOSITION);
    }
    if (q96_setinfo != NULL) {
        probe_zero(&info, sizeof(info));
        info.cbSize = sizeof(info);
        info.fMask = MIIM_TYPE | MIIM_STATE;
        info.fType = Q96_MFT_RADIOCHECK;
        info.fState = Q96_MFS_CHECKED | Q96_MFS_GRAYED;
        info.dwTypeData = q96_radio_text;
        q96_setinfo(menu, 3, TRUE, &info);
    }
    q96_track_phase("rbul", q96_s_rbul, M_RB, TPM_LEFTALIGN | Q96_TPM_RETURNCMD, 100, 100);
    DestroyMenu(menu);
    q96_menus[M_RB] = NULL;
}

/* Submenus enabled, grayed and only disabled, and a command. */
static void q96_arrow_picture(void)
{
    HMENU menu = q96_popup_of(M_GA);
    HMENU one = CreatePopupMenu();
    HMENU two = CreatePopupMenu();
    HMENU three = CreatePopupMenu();

    AppendMenuA(one, MF_STRING, 1611, "One");
    AppendMenuA(two, MF_STRING, 1612, "Two");
    AppendMenuA(three, MF_STRING, 1613, "Three");
    AppendMenuA(menu, MF_POPUP, (UINT) one, "&Normal sub");
    AppendMenuA(menu, MF_POPUP | MF_GRAYED, (UINT) two, "&Grayed sub");
    AppendMenuA(menu, MF_POPUP | MF_DISABLED, (UINT) three, "&Disabled sub");
    AppendMenuA(menu, MF_STRING, 1614, "&Plain");
    q96_track_phase("garrow", q96_s_garrow, M_GA, TPM_LEFTALIGN | Q96_TPM_RETURNCMD, 100, 100);
    DestroyMenu(menu);
    q96_menus[M_GA] = NULL;
}

/* Each of a's bar items as a CRC, with its state. */
static void q96_bar_crc(const char *tag)
{
    HMENU bar = q96_menus[M_BAR];
    int count = GetMenuItemCount(bar);
    int item;

    if (q96_item_rect == NULL || !q96_capture()) {
        return;
    }
    for (item = 0; item < count && item < 8; item++) {
        RECT rect;

        probe_zero(&rect, sizeof(rect));
        if (!q96_item_rect(q96_a, bar, (UINT) item, &rect)) {
            continue;
        }
        probe_start("pcr");
        probe_str("f", tag);
        probe_u32("i", (DWORD) item);
        probe_str("p", "b");
        probe_rect("rc", &rect);
        probe_hex("crc", q96_crc_rect(&rect));
        probe_hex("st", GetMenuState(bar, (UINT) item, MF_BYPOSITION));
        probe_end();
    }
}

static void q96_hilite_case(const char *tag, UINT item, UINT flags)
{
    BOOL result;
    DWORD error;

    q96_arm();
    result = q96_hilite(q96_a, q96_menus[M_BAR], item, flags);
    error = GetLastError();
    probe_start("hil");
    probe_str("f", tag);
    probe_u32("r", (DWORD) result);
    q96_err("e", error);
    probe_hex("st", GetMenuState(q96_menus[M_BAR], item, MF_BYPOSITION));
    probe_end();
}

/* HiliteMenuItem on a's bar: drawn at once, at DrawMenuBar, or never (menu_info.c's rule). */
static void q96_hilite_picture(void)
{
    if (q96_too_late("hilite")) {
        return;
    }
    probe_phase("hilite");
    if (q96_hilite == NULL) {
        q96_missing("hil", "HiliteMenuItem");
        return;
    }
    q96_ready();
    q96_bar_crc("h0");
    q96_hilite_case("h1", 1, MF_BYPOSITION | MF_HILITE);
    q96_pump(150);
    q96_bar_crc("h1");
    probe_shot("M96H1", 0);
    DrawMenuBar(q96_a);
    q96_pump(150);
    q96_bar_crc("h2");
    probe_shot("M96H2", 0);
    q96_hilite_case("h3", 1, MF_BYPOSITION | MF_UNHILITE);
    q96_pump(150);
    q96_bar_crc("h3");
    DrawMenuBar(q96_a);
    q96_pump(150);
    q96_bar_crc("h4");
}

/* ---- Q96MENU2: long texts ------------------------------------------------------------------ */

static char q96_long[1001];
static char q96_back[1101];

static void q96_long_fill(DWORD length)
{
    DWORD index;

    for (index = 0; index < length && index < 1000; index++) {
        q96_long[index] = (char) ('a' + index % 26);
    }
    q96_long[index] = '\0';
}

/* An item's text read back whole: its length, whether it is the letters given, and cch. */
static void q96_long_line(const char *tag, HMENU menu, UINT item, DWORD length)
{
    MENUITEMINFOA info;
    int got;
    DWORD same = 1;
    DWORD index;
    long full = -2;
    long query = -2;

    probe_zero(q96_back, sizeof(q96_back));
    got = GetMenuStringA(menu, item, q96_back, sizeof(q96_back) - 1, MF_BYPOSITION);
    for (index = 0; got > 0 && index < (DWORD) got; index++) {
        if (q96_back[index] != (char) ('a' + index % 26)) {
            same = 0;
            break;
        }
    }
    if (q96_getinfo != NULL) {
        probe_zero(&info, sizeof(info));
        info.cbSize = sizeof(info);
        info.fMask = MIIM_TYPE;
        info.dwTypeData = q96_back;
        info.cch = sizeof(q96_back) - 1;
        if (q96_getinfo(menu, item, TRUE, &info)) {
            full = (long) info.cch;
        }
        info.dwTypeData = NULL;
        info.cch = 0;
        if (q96_getinfo(menu, item, TRUE, &info)) {
            query = (long) info.cch;
        }
    }
    probe_start("lt");
    probe_str("f", tag);
    probe_u32("n", length);
    probe_s32("r", (long) got);
    probe_u32("same", same);
    probe_s32("cc", full);
    probe_s32("cq", query);
    probe_end();
}

static const Q96Step q96_s_ltpop[] = {
    S_WAIT(1), S_DUMP(M_LTP, 0, 0), S_QUIT,
};

static void q96_long_texts(void)
{
    static const DWORD lengths[7] = {126, 127, 128, 255, 256, 300, 1000};
    HMENU menu = CreatePopupMenu();
    HMENU loaded = NULL;
    MENUITEMINFOA info;
    char tag[12];
    DWORD index;
    int got;

    if (q96_too_late("long")) {
        return;
    }
    probe_phase("long");
    for (index = 0; index < 7; index++) {
        q96_long_fill(lengths[index]);
        AppendMenuA(menu, MF_STRING, 1701 + index, q96_long);
        q96_cat_u32(tag, q96_cat(tag, 0, sizeof(tag), "a"), sizeof(tag), lengths[index]);
        q96_long_line(tag, menu, index, lengths[index]);
    }
    q96_long_fill(300);
    ModifyMenuA(menu, 0, MF_BYPOSITION | MF_STRING, 1710, q96_long);
    q96_long_line("mod300", menu, 0, 300);
    if (q96_insert != NULL) {
        probe_zero(&info, sizeof(info));
        info.cbSize = sizeof(info);
        info.fMask = MIIM_TYPE | MIIM_ID;
        info.wID = 1711;
        info.dwTypeData = q96_long;
        q96_insert(menu, 0, TRUE, &info);
        q96_long_line("ins300", menu, 0, 300);
    }
    q96_long_fill(1000);
    if (q96_setinfo != NULL) {
        probe_zero(&info, sizeof(info));
        info.cbSize = sizeof(info);
        info.fMask = MIIM_TYPE;
        info.dwTypeData = q96_long;
        q96_setinfo(menu, 1, TRUE, &info);
        q96_long_line("set1000", menu, 1, 1000);
    }
    probe_zero(q96_back, sizeof(q96_back));
    got = GetMenuStringA(menu, 1, q96_back, 10, MF_BYPOSITION);
    probe_start("lt");
    probe_str("f", "small");
    probe_u32("n", 1000);
    probe_s32("r", (long) got);
    probe_s32("sl", (long) lstrlenA(q96_back));
    probe_end();
    DestroyMenu(menu);
    /* A version 0 template holding one item of 300 characters. */
    q96_tpl_begin();
    q96_tpl_word(0);
    q96_tpl_word(0);
    q96_tpl_word(MF_END);
    q96_tpl_word(1720);
    q96_tpl_letters(300);
    q96_arm();
    if (q96_indirect != NULL) {
        loaded = q96_indirect(q96_tpl_store);
    }
    if (loaded != NULL) {
        q96_long_line("tpl300", loaded, 0, 300);
        DestroyMenu(loaded);
    } else {
        q96_missing("lt", "tpl300");
    }
    /* A popup holding a 200-character item, opened: how wide its window is. */
    menu = q96_popup_of(M_LTP);
    q96_long_fill(200);
    AppendMenuA(menu, MF_STRING, 1730, "&Short");
    AppendMenuA(menu, MF_STRING, 1731, q96_long);
    q96_track_phase("ltpop", q96_s_ltpop, M_LTP, TPM_LEFTALIGN | Q96_TPM_RETURNCMD, 100, 100);
    DestroyMenu(menu);
    q96_menus[M_LTP] = NULL;
}

/* ---- Q96MENU2: the calls on menus never shown ----------------------------------------------- */

static void q96_default_value(const char *key, UINT value, HMENU sub, HMENU deep)
{
    if (value == (UINT) -1) {
        probe_s32(key, -1);
    } else if (sub != NULL && value == (UINT) sub) {
        probe_str(key, "=s");
    } else if (deep != NULL && value == (UINT) deep) {
        probe_str(key, "=t");
    } else {
        probe_u32(key, value);
    }
}

/* By position (dfp) and by command (dfc), each with the flags 0-3. */
static void q96_default_case(const char *tag, HMENU menu, HMENU sub, HMENU deep)
{
    UINT answers[8];
    char key[3];
    UINT flags;

    for (flags = 0; flags < 4; flags++) {
        answers[flags] = q96_defget(menu, TRUE, flags);
        answers[flags + 4] = q96_defget(menu, FALSE, flags);
    }
    key[2] = '\0';
    probe_start("dfp");
    probe_str("f", tag);
    for (flags = 0; flags < 4; flags++) {
        key[0] = 'p';
        key[1] = (char) ('0' + flags);
        q96_default_value(key, answers[flags], sub, deep);
    }
    probe_end();
    probe_start("dfc");
    probe_str("f", tag);
    for (flags = 0; flags < 4; flags++) {
        key[0] = 'c';
        key[1] = (char) ('0' + flags);
        q96_default_value(key, answers[flags + 4], sub, deep);
    }
    probe_end();
}

/*
 * A menu of D1, D2, a popup S and D4, its default the popup: S with no
 * default, S's default plain, grayed, the popup itself grayed, S's default a
 * popup T with a default, and T with none. Flags 0-3 are GMDI_USEDISABLED and
 * GMDI_GOINTOPOPUPS in each combination (gui_menu.h:276).
 */
static void q96_defaults(void)
{
    static const char *const tags[6] = {"nodef", "subdef", "subgray", "popgray", "deep",
                                        "deepnone"};
    DWORD index;

    probe_phase("default");
    if (q96_defget == NULL || q96_defset == NULL) {
        q96_missing("dfp", "GetMenuDefaultItem");
        return;
    }
    for (index = 0; index < 6; index++) {
        HMENU menu = CreatePopupMenu();
        HMENU sub = CreatePopupMenu();
        HMENU deep = NULL;

        AppendMenuA(sub, MF_STRING, 811, "S1");
        if (index >= 4) {
            deep = CreatePopupMenu();
            AppendMenuA(deep, MF_STRING, 821, "T1");
            AppendMenuA(deep, MF_STRING, 822, "T2");
            AppendMenuA(sub, MF_POPUP, (UINT) deep, "S2");
        } else {
            AppendMenuA(sub, MF_STRING, 812, "S2");
        }
        AppendMenuA(menu, MF_STRING, 801, "D1");
        AppendMenuA(menu, MF_STRING, 802, "D2");
        AppendMenuA(menu, MF_POPUP, (UINT) sub, "D3");
        AppendMenuA(menu, MF_STRING, 804, "D4");
        q96_defset(menu, 2, TRUE);
        if (index != 0) {
            q96_defset(sub, 1, TRUE);
        }
        if (index == 2) {
            EnableMenuItem(sub, 1, MF_BYPOSITION | MF_GRAYED);
        }
        if (index == 3) {
            EnableMenuItem(menu, 2, MF_BYPOSITION | MF_GRAYED);
        }
        if (index == 4) {
            q96_defset(deep, 0, TRUE);
        }
        q96_default_case(tags[index], menu, sub, deep);
        DestroyMenu(menu);
    }
}

typedef struct Q96RadioCase
{
    const char *tag;
    UINT first;
    UINT last;
    UINT check;
    UINT flags;
} Q96RadioCase;

static void q96_radio_states(const char *tag, const char *which, HMENU menu, UINT count)
{
    char key[3];
    UINT item;

    probe_start("rxs");
    probe_str("f", tag);
    probe_str("m", which);
    key[0] = 's';
    key[2] = '\0';
    for (item = 0; item < count; item++) {
        key[1] = (char) ('0' + item);
        probe_hex(key, GetMenuState(menu, item, MF_BYPOSITION));
    }
    probe_end();
}

/*
 * R1 holds 701-703 and a popup R2 of 711-713. By command, the range and the
 * check may lie in R1, in R2 or in both (gui_menu.h:286); by position, the
 * popup item itself may be the check or in the range.
 */
static void q96_radio_cross(void)
{
    static const Q96RadioCase cases[6] = {
        {"sub", 711, 713, 712, MF_BYCOMMAND},  {"span", 701, 713, 712, MF_BYCOMMAND},
        {"chk", 701, 703, 712, MF_BYCOMMAND},  {"rev", 711, 703, 702, MF_BYCOMMAND},
        {"pos", 0, 3, 3, MF_BYPOSITION},       {"posp", 0, 3, 1, MF_BYPOSITION},
    };
    DWORD index;

    probe_phase("radio");
    if (q96_radio == NULL) {
        q96_missing("rx", "CheckMenuRadioItem");
        return;
    }
    for (index = 0; index < 6; index++) {
        HMENU outer = CreatePopupMenu();
        HMENU inner = CreatePopupMenu();
        BOOL result;
        DWORD error;

        AppendMenuA(inner, MF_STRING, 711, "R21");
        AppendMenuA(inner, MF_STRING, 712, "R22");
        AppendMenuA(inner, MF_STRING, 713, "R23");
        AppendMenuA(outer, MF_STRING, 701, "R11");
        AppendMenuA(outer, MF_STRING, 702, "R12");
        AppendMenuA(outer, MF_STRING, 703, "R13");
        AppendMenuA(outer, MF_POPUP, (UINT) inner, "R14");
        q96_arm();
        result = q96_radio(outer, cases[index].first, cases[index].last, cases[index].check,
                           cases[index].flags);
        error = GetLastError();
        probe_start("rx");
        probe_str("f", cases[index].tag);
        probe_u32("r", (DWORD) result);
        q96_err("e", error);
        probe_end();
        q96_radio_states(cases[index].tag, "r1", outer, 4);
        q96_radio_states(cases[index].tag, "r2", inner, 3);
        DestroyMenu(outer);
    }
}

static void q96_fill(MENUITEMINFOA *info)
{
    DWORD *words = (DWORD *) info;
    DWORD index;

    for (index = 0; index < sizeof(*info) / sizeof(DWORD); index++) {
        words[index] = Q96_FILL;
    }
}

static void q96_field(const char *key, DWORD value)
{
    if (value == Q96_FILL) {
        probe_str(key, "-");
    } else {
        probe_hex(key, value);
    }
}

/* A menu in a field: "-" if left alone, a name, "set" for another menu, else the value. */
static void q96_field_menu(const char *key, DWORD value)
{
    if (value == Q96_FILL) {
        probe_str(key, "-");
    } else if (value == 0 || q96_menu_index((HMENU) value) > 0 || IsMenu((HMENU) value)) {
        probe_str(key, q96_menu_answer(value));
    } else {
        probe_hex(key, value);
    }
}

/* GetMenuItemInfoA as Q82MENU writes it: two lines, a field the call left alone "-". */
static void q96_gi(const char *tag, HMENU menu, UINT item, UINT mask, DWORD cch)
{
    MENUITEMINFOA info;
    char text[Q96_TEXT];
    BOOL result = FALSE;
    DWORD error;
    DWORD index;

    for (index = 0; index + 1 < Q96_TEXT; index++) {
        text[index] = '~';
    }
    text[Q96_TEXT - 1] = '\0';
    q96_fill(&info);
    info.cbSize = sizeof(info);
    info.fMask = mask;
    info.dwTypeData = text;
    info.cch = cch;
    q96_arm();
    if (q96_getinfo != NULL) {
        result = q96_getinfo(menu, item, TRUE, &info);
    }
    error = GetLastError();
    probe_start("gi");
    probe_str("f", tag);
    probe_u32("i", item);
    probe_hex("k", mask);
    probe_u32("r", (DWORD) result);
    q96_err("e", error);
    q96_field("t", info.fType);
    q96_field("s", info.fState);
    /* A popup's id may be its submenu's handle, which can be as small as an id. */
    if (info.wID != 0 && info.wID == (UINT) GetSubMenu(menu, (int) item)) {
        probe_str("id", "=sub");
    } else {
        q96_field("id", info.wID);
    }
    probe_end();
    probe_start("gi2");
    probe_str("f", tag);
    probe_u32("i", item);
    q96_field_menu("sub", (DWORD) info.hSubMenu);
    q96_field("d", info.dwItemData);
    if (info.dwTypeData == text) {
        probe_str("tx", text);
    } else {
        q96_field("tv", (DWORD) info.dwTypeData);
    }
    if (info.cch == Q96_FILL) {
        probe_str("cc", "-");
    } else {
        probe_u32("cc", info.cch);
    }
    probe_end();
}

static void q96_string_line(const char *tag, HMENU menu, UINT item)
{
    char text[Q96_TEXT];
    int got;

    probe_zero(text, sizeof(text));
    got = GetMenuStringA(menu, item, text, sizeof(text) - 1, MF_BYPOSITION);
    probe_start("ods");
    probe_str("f", tag);
    probe_u32("i", item);
    probe_s32("sn", (long) got);
    probe_hex("st", GetMenuState(menu, item, MF_BYPOSITION));
    probe_s32("id", (long) GetMenuItemID(menu, (int) item));
    probe_end();
}

static char q96_od_text[] = "X";

/*
 * What an owner-drawn item keeps of the data it came with: appended with data,
 * as a popup, with none, made one by ModifyMenuA and by InsertMenuItemA with a
 * type datum (menu_edit.c:299).
 */
static void q96_od_data(void)
{
    HMENU menu = CreatePopupMenu();
    HMENU sub = CreatePopupMenu();
    MENUITEMINFOA info;
    UINT item;

    probe_phase("oddata");
    AppendMenuA(sub, MF_STRING, 905, "Inner");
    AppendMenuA(menu, MF_OWNERDRAW, 901, (LPCSTR) 0x1234);
    AppendMenuA(menu, MF_OWNERDRAW | MF_POPUP, (UINT) sub, (LPCSTR) 0x2222);
    AppendMenuA(menu, MF_OWNERDRAW, 904, NULL);
    AppendMenuA(menu, MF_STRING, 906, "Text");
    q96_gi("o.app", menu, 0, MIIM_TYPE | MIIM_DATA | MIIM_ID, Q96_TEXT);
    q96_gi("o.app0", menu, 0, MIIM_TYPE, 0);
    q96_gi("o.pop", menu, 1, Q96_MIIM_ALL, Q96_TEXT);
    q96_gi("o.null", menu, 2, MIIM_TYPE | MIIM_DATA, Q96_TEXT);
    for (item = 0; item < 4; item++) {
        q96_string_line("o.str", menu, item);
    }
    ModifyMenuA(menu, 3, MF_BYPOSITION | MF_OWNERDRAW, 907, (LPCSTR) 0x4321);
    q96_gi("o.mod", menu, 3, MIIM_TYPE | MIIM_DATA | MIIM_ID, Q96_TEXT);
    if (q96_insert != NULL) {
        probe_zero(&info, sizeof(info));
        info.cbSize = sizeof(info);
        info.fMask = MIIM_TYPE | MIIM_ID | MIIM_DATA;
        info.fType = Q96_MFT_OWNERDRAW;
        info.wID = 903;
        info.dwItemData = 0x9ABC;
        info.dwTypeData = q96_od_text;
        q96_insert(menu, 99, TRUE, &info);
        q96_gi("o.ins", menu, 4, MIIM_TYPE | MIIM_DATA | MIIM_ID, Q96_TEXT);
        q96_string_line("o.str", menu, 4);
    }
    DestroyMenu(menu);
}

/*
 * Whether a submenu taken from its item is still a menu; freed if it is and
 * no item holds it any more, so that no menu is ever destroyed twice.
 */
static void q96_sub_line(const char *tag, BOOL result, DWORD error, HMENU menu, HMENU old,
                         HMENU other)
{
    int alive = IsMenu(old) != 0;
    long count = alive ? (long) GetMenuItemCount(old) : -2;
    HMENU now = menu != NULL ? GetSubMenu(menu, 1) : NULL;
    long destroyed = -2;

    if (alive && now != old) {
        destroyed = DestroyMenu(old) ? 1 : 0;
    }
    probe_start("rsub");
    probe_str("f", tag);
    probe_u32("r", (DWORD) result);
    q96_err("e", error);
    probe_u32("is", (DWORD) alive);
    probe_s32("n", count);
    probe_s32("dm", destroyed);
    probe_str("now", now == NULL ? "null" : now == old ? "old" : now == other ? "other" : "set");
    probe_s32("id", menu != NULL ? (long) GetMenuItemID(menu, 1) : -2);
    probe_end();
}

/*
 * A popup item's submenu taken away by SetMenuItemInfoA (NULL, another),
 * RemoveMenu, DeleteMenu, ModifyMenuA (to a string, to another popup) and
 * DestroyMenu of its menu (menu_edit.c:439).
 */
static void q96_removed_subs(void)
{
    static const char *const tags[7] = {"setnull", "setother", "remove", "delete",
                                        "modstr",  "modpop",   "destroy"};
    DWORD index;

    probe_phase("removed");
    for (index = 0; index < 7; index++) {
        HMENU menu = CreatePopupMenu();
        HMENU old = CreatePopupMenu();
        HMENU other = NULL;
        MENUITEMINFOA info;
        BOOL result = FALSE;
        DWORD error;

        AppendMenuA(old, MF_STRING, 951, "Old");
        AppendMenuA(menu, MF_STRING, 950, "First");
        AppendMenuA(menu, MF_POPUP, (UINT) old, "Sub");
        if (index == 1 || index == 5) {
            other = CreatePopupMenu();
            AppendMenuA(other, MF_STRING, 953, "Other");
        }
        probe_zero(&info, sizeof(info));
        info.cbSize = sizeof(info);
        info.fMask = MIIM_SUBMENU;
        info.hSubMenu = other;
        q96_arm();
        switch (index) {
            case 0:
            case 1:
                result = q96_setinfo != NULL ? q96_setinfo(menu, 1, TRUE, &info) : FALSE;
                break;
            case 2:
                result = RemoveMenu(menu, 1, MF_BYPOSITION);
                break;
            case 3:
                result = DeleteMenu(menu, 1, MF_BYPOSITION);
                break;
            case 4:
                result = ModifyMenuA(menu, 1, MF_BYPOSITION | MF_STRING, 952, "Plain");
                break;
            case 5:
                result = ModifyMenuA(menu, 1, MF_BYPOSITION | MF_POPUP, (UINT) other, "New");
                break;
            default:
                result = DestroyMenu(menu);
                menu = NULL;
                break;
        }
        error = GetLastError();
        q96_sub_line(tags[index], result, error, menu, old, other);
        if (menu != NULL) {
            DestroyMenu(menu);
        }
        if (other != NULL && IsMenu(other)) {
            DestroyMenu(other);
        }
    }
}

/* ---- Q96MENU2: a bar narrowed ---------------------------------------------------------------- */

static const char *const q96_bar_texts[6] = {"&File", "&Edit", "&View", "&Insert", "F&ormat",
                                             "&Tools"};

/* p: six plain items; r: and a right-justified Help; b: a break before Insert; w: a long item. */
static HMENU q96_narrow_bar(int variant)
{
    HMENU bar = CreateMenu();
    UINT index;

    if (variant == 3) {
        AppendMenuA(bar, MF_STRING, 1900, "&File");
        AppendMenuA(bar, MF_STRING, 1901, "&An extraordinarily long item");
        AppendMenuA(bar, MF_STRING | MF_HELP, 1902, "&Help");
        return bar;
    }
    for (index = 0; index < 6; index++) {
        UINT flags = MF_STRING;

        if (variant == 2 && index == 3) {
            flags |= MF_MENUBREAK;
        }
        AppendMenuA(bar, flags, 1900 + index, q96_bar_texts[index]);
    }
    if (variant >= 1) {
        AppendMenuA(bar, MF_STRING | MF_HELP, 1906, "&Help");
    }
    return bar;
}

static void q96_narrow_at(const char *name, long width)
{
    HMENU bar = GetMenu(q96_e);
    RECT frame;
    RECT client;
    POINT origin;
    char tag[16];
    int count;
    int item;

    SetWindowPos(q96_e, NULL, 0, 0, (int) width, 200, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    q96_pump(30);
    probe_zero(&frame, sizeof(frame));
    probe_zero(&client, sizeof(client));
    origin.x = 0;
    origin.y = 0;
    GetWindowRect(q96_e, &frame);
    GetClientRect(q96_e, &client);
    ClientToScreen(q96_e, &origin);
    q96_cat_u32(tag, q96_cat(tag, q96_cat(tag, 0, sizeof(tag), name), sizeof(tag), "."),
                sizeof(tag), (DWORD) width);
    count = GetMenuItemCount(bar);
    probe_start("bw");
    probe_str("f", tag);
    probe_s32("ww", frame.right - frame.left);
    probe_s32("cx", origin.x - frame.left);
    probe_s32("cy", origin.y - frame.top);
    probe_s32("cw", client.right);
    probe_s32("ch", client.bottom);
    probe_s32("n", (long) count);
    probe_end();
    for (item = 0; item < count && item < 8 && q96_item_rect != NULL; item++) {
        RECT rect;
        BOOL result;
        long hit = -2;

        probe_zero(&rect, sizeof(rect));
        result = q96_item_rect(q96_e, bar, (UINT) item, &rect);
        if (result && q96_from_point != NULL) {
            POINT point;

            point.x = (rect.left + rect.right) / 2;
            point.y = (rect.top + rect.bottom) / 2;
            hit = (long) q96_from_point(q96_e, bar, point);
        }
        probe_start("bi");
        probe_str("f", tag);
        probe_u32("i", (DWORD) item);
        probe_u32("r", (DWORD) result);
        probe_rect("rc", &rect);
        probe_s32("hit", hit);
        probe_end();
    }
}

/* Window e, its bar narrowed from 400 to 60 pixels (gui_menu.c:1048), then gone. */
static void q96_narrow(void)
{
    static const long widths[7] = {400, 300, 220, 160, 120, 90, 60};
    static const long wide_widths[3] = {400, 200, 100};
    static const char *const names[4] = {"p", "r", "b", "w"};
    int variant;

    if (q96_too_late("narrow")) {
        return;
    }
    probe_phase("narrow");
    q96_e = CreateWindowExA(0, Q96_CLASS_E, "Q96E", WS_OVERLAPPEDWINDOW, 40, 60, 400, 200, NULL,
                            q96_narrow_bar(0), q96_instance, NULL);
    if (q96_e == NULL) {
        q96_missing("bw", "window");
        return;
    }
    ShowWindow(q96_e, SW_SHOWNOACTIVATE);
    UpdateWindow(q96_e);
    q96_pump(100);
    for (variant = 0; variant < 4; variant++) {
        DWORD count = variant == 3 ? 3 : 7;
        DWORD index;

        if (variant > 0) {
            HMENU old = GetMenu(q96_e);

            SetMenu(q96_e, q96_narrow_bar(variant));
            if (old != NULL) {
                DestroyMenu(old);
            }
        }
        for (index = 0; index < count; index++) {
            long width = variant == 3 ? wide_widths[index] : widths[index];

            q96_narrow_at(names[variant], width);
            if ((variant == 2 && width == 120) || (variant == 3 && width == 100)) {
                q96_pump(150);
                probe_shot(variant == 2 ? "M96B1" : "M96B2", 0);
            }
        }
    }
    DestroyWindow(q96_e);
    q96_pump(100);
    q96_e = NULL;
}

static void q96_menu2_mode(void)
{
    q96_build_menus();
    q96_find_system();
    if (!q96_window_a()) {
        return;
    }
    q96_hidden("start");
    q96_walk("start");
    q96_bar_phase("kopen", q96_s_kopen, Q96_OPEN_ALT, 'F', Q96_STEP_MS, Q96_PHASE_MS);
    q96_hidden("after");
    q96_walk("after");
    q96_width_grid();
    q96_hidden("grid");
    q96_radio_picture();
    q96_arrow_picture();
    q96_hilite_picture();
    q96_long_texts();
    q96_defaults();
    q96_radio_cross();
    q96_od_data();
    q96_removed_subs();
    q96_narrow();
    q96_hidden("end");
    q96_window_a_end();
}

/* ---- Q96MENU3: where levels go, keys across levels, the last error ---------------------- */

/*
 * TrackPopupMenuEx at 230,190 opens nt: Wide (one item of 34 W's, about 420
 * pixels, and Deeper, a popup), Tall (27 rows, 465 pixels), Huge (40 rows,
 * taller than the screen) and Both (wide and tall). From there none fits to
 * the right nor to the left, and Tall, Huge and Both fit neither below nor
 * above (gui_menu_cascade.h:39).
 */
static void q96_build_neither(void)
{
    HMENU small = q96_popup_of(M_SMALL);
    HMENU wide = q96_popup_of(M_WIDE);
    HMENU tall = q96_popup_of(M_TALL);
    HMENU forty = q96_popup_of(M_HUGE);
    HMENU both = q96_popup_of(M_BOTH);
    HMENU parent = q96_popup_of(M_NT);
    char text[40];
    DWORD index;

    for (index = 0; index < 34; index++) {
        text[index] = 'W';
    }
    text[34] = '\0';
    AppendMenuA(small, MF_STRING, 2301, "&Small");
    AppendMenuA(small, MF_STRING, 2302, "S&maller");
    AppendMenuA(wide, MF_STRING, 2311, text);
    AppendMenuA(wide, MF_POPUP, (UINT) small, "&Deeper");
    AppendMenuA(both, MF_STRING, 2400, text);
    for (index = 0; index < 40; index++) {
        char line[12];

        q96_cat_u32(line, q96_cat(line, 0, sizeof(line), "Row "), sizeof(line), index + 1);
        if (index < 27) {
            AppendMenuA(tall, MF_STRING, 2320 + index, line);
        }
        AppendMenuA(forty, MF_STRING, 2350 + index, line);
        if (index < 26) {
            AppendMenuA(both, MF_STRING, 2401 + index, line);
        }
    }
    AppendMenuA(parent, MF_POPUP, (UINT) wide, "&Wide");
    AppendMenuA(parent, MF_POPUP, (UINT) tall, "&Tall");
    AppendMenuA(parent, MF_POPUP, (UINT) forty, "&Huge");
    AppendMenuA(parent, MF_POPUP, (UINT) both, "&Both");
}

static const Q96Step q96_s_nw[] = {
    S_WAIT(1),           S_KEY(VK_DOWN), S_WAITHL(M_NT, 0),
    S_KEY(VK_RIGHT),     S_WAIT(2),      S_DUMP(M_NT, M_WIDE, 0),
    S_SHOT(Q96_SHOT_N1), S_KEY(VK_DOWN), S_WAITHL(M_WIDE, 1),
    S_KEY(VK_RIGHT),     S_WAIT(3),      S_DUMP(M_NT, M_WIDE, M_SMALL),
    S_QUIT,
};

static const Q96Step q96_s_ntall[] = {
    S_WAIT(1),       S_KEY(VK_DOWN), S_WAITHL(M_NT, 0),       S_KEY(VK_DOWN),
    S_WAITHL(M_NT, 1), S_KEY(VK_RIGHT), S_WAIT(2), S_DUMP(M_NT, M_TALL, 0),
    S_SHOT(Q96_SHOT_N2), S_QUIT,
};

static const Q96Step q96_s_nhuge[] = {
    S_WAIT(1),         S_KEY(VK_DOWN),  S_WAITHL(M_NT, 0), S_KEY(VK_DOWN), S_WAITHL(M_NT, 1),
    S_KEY(VK_DOWN),    S_WAITHL(M_NT, 2), S_KEY(VK_RIGHT), S_WAIT(2),      S_DUMP(M_NT, M_HUGE, 0),
    S_QUIT,
};

static const Q96Step q96_s_nboth[] = {
    S_WAIT(1),         S_KEY(VK_DOWN),    S_WAITHL(M_NT, 0), S_KEY(VK_DOWN),
    S_WAITHL(M_NT, 1), S_KEY(VK_DOWN),    S_WAITHL(M_NT, 2), S_KEY(VK_DOWN),
    S_WAITHL(M_NT, 3), S_KEY(VK_RIGHT),   S_WAIT(2),         S_DUMP(M_NT, M_BOTH, 0),
    S_SHOT(Q96_SHOT_N3), S_QUIT,
};

/* File at x 620 (gui_menu_cascade.h:52): Alt+F leaves New selected; Down to Open, Right. */
static const Q96Step q96_s_kx620[] = {
    S_WAIT(1),       S_DUMP(M_FILE, 0, 0), S_SHOT(Q96_SHOT_E1), S_KEY(VK_DOWN), S_WAITHL(M_FILE, 1),
    S_KEY(VK_RIGHT), S_WAIT(2),            S_DUMP(M_FILE, M_OPEN, 0),            S_QUIT,
};

static const Q96Step q96_s_kx620b[] = {
    S_WAIT(1),       S_DUMP(M_FILE, 0, 0), S_SHOT(Q96_SHOT_E2), S_KEY(VK_DOWN), S_WAITHL(M_FILE, 1),
    S_KEY(VK_RIGHT), S_WAIT(2),            S_DUMP(M_FILE, M_OPEN, 0),            S_QUIT,
};

/* Three levels by keys, then Left at the third, the second and the first. */
static const Q96Step q96_s_kleft[] = {
    S_WAIT(1),         S_KEY(VK_DOWN),  S_WAITHL(M_FILE, 1),   S_KEY(VK_RIGHT),
    S_WAIT(2),         S_KEY(VK_DOWN),  S_WAITHL(M_OPEN, 1),   S_KEY(VK_RIGHT),
    S_WAIT(3),         S_DUMP(M_FILE, M_OPEN, M_MORE),         S_KEY(VK_LEFT),
    S_WAIT(2),         S_DUMP(M_FILE, M_OPEN, 0),              S_KEY(VK_LEFT),
    S_WAIT(1),         S_DUMP(M_FILE, 0, 0),                   S_KEY(VK_LEFT),
    S_PAUSE(40),       S_DUMP(M_SYS, 0, 0),                    S_QUIT,
};

/* Breaks' columns: Right to the second and third, then Right in the last. */
static const Q96Step q96_s_kcol[] = {
    S_WAIT(1),        S_DUMP(M_BRK, 0, 0), S_KEY(VK_RIGHT), S_WAITHL(M_BRK, 3), S_KEY(VK_RIGHT),
    S_WAITHL(M_BRK, 6), S_KEY(VK_RIGHT),  S_PAUSE(40),      S_DUMP(M_BRK, 0, 0), S_QUIT,
};

/* Left in the first column. */
static const Q96Step q96_s_kcol1[] = {
    S_WAIT(1), S_KEY(VK_LEFT), S_PAUSE(40), S_DUMP(M_BRK, 0, 0), S_QUIT,
};

/* The same columns from TrackPopupMenuEx, with no bar to move along. */
static const Q96Step q96_s_tcol[] = {
    S_WAIT(1),          S_KEY(VK_DOWN),       S_WAITHL(M_BRK2, 0), S_KEY(VK_RIGHT),
    S_WAITHL(M_BRK2, 3), S_KEY(VK_RIGHT),     S_WAITHL(M_BRK2, 6), S_KEY(VK_RIGHT),
    S_PAUSE(40),        S_DUMP(M_BRK2, 0, 0), S_KEY(VK_LEFT),      S_PAUSE(30),
    S_DUMP(M_BRK2, 0, 0), S_KEY(VK_LEFT),     S_PAUSE(30),         S_KEY(VK_LEFT),
    S_PAUSE(30),        S_DUMP(M_BRK2, 0, 0), S_QUIT,
};

/* WM_MENUCHAR answered MNC_EXECUTE at the third level, the second, and on a popup item. */
static const Q96Step q96_s_kx3[] = {
    S_WAIT(1), S_KEY('O'), S_WAIT(2),   S_KEY('M'),      S_WAIT(3), S_DUMP(M_FILE, M_OPEN, M_MORE),
    S_KEY('Q'), S_PAUSE(50), S_DUMP(0, 0, 0), S_QUIT,
};

static const Q96Step q96_s_kx2[] = {
    S_WAIT(1), S_KEY('O'), S_WAIT(2), S_DUMP(M_FILE, M_OPEN, 0), S_KEY('Q'), S_PAUSE(50),
    S_DUMP(0, 0, 0), S_QUIT,
};

static const Q96Step q96_s_kx2p[] = {
    S_WAIT(1), S_KEY('O'), S_WAIT(2), S_KEY('P'), S_PAUSE(50), S_DUMP(M_OPEN, M_MORE, 0), S_QUIT,
};

/* TrackPopupMenuEx with level 1 alone, with a second level closed again, and chosen there. */
static const Q96Step q96_s_te1[] = {
    S_WAIT(1), S_KEY(VK_ESCAPE), S_END,
};

static const Q96Step q96_s_te2[] = {
    S_WAIT(1),         S_KEY(VK_DOWN),  S_WAITHL(M_T1, 0), S_KEY(VK_DOWN), S_WAITHL(M_T1, 1),
    S_KEY(VK_RIGHT),   S_WAIT(2),       S_KEY(VK_ESCAPE),  S_WAIT(1),      S_KEY(VK_ESCAPE),
    S_END,
};

static const Q96Step q96_s_te3[] = {
    S_WAIT(1),         S_KEY(VK_DOWN), S_WAITHL(M_T1, 0), S_KEY(VK_DOWN), S_WAITHL(M_T1, 1),
    S_KEY(VK_RIGHT),   S_WAIT(2),      S_KEY(VK_RETURN),  S_END,
};

static const Q96Step q96_s_tw1[] = {
    S_WAIT(1), S_TWREC(0), S_KEY(VK_ESCAPE), S_END,
};

static const Q96Step q96_s_tw2[] = {
    S_WAIT(1), S_TWREC(1), S_KEY(VK_ESCAPE), S_END,
};

static void q96_edge_phase(const char *name, const Q96Step *script, int x, int y)
{
    if (q96_too_late(name)) {
        return;
    }
    probe_quiet++;
    SetWindowPos(q96_a, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    q96_pump(200);
    probe_quiet--;
    q96_bar_phase(name, script, Q96_OPEN_ALT, 'F', Q96_STEP_MS, Q96_PHASE_MS);
    probe_quiet++;
    SetWindowPos(q96_a, NULL, 20, 20, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    q96_pump(200);
    probe_quiet--;
}

/* One TrackPopupMenuEx with the last error read at the start of each message. */
static void q96_error_phase(const char *name, const Q96Step *script)
{
    DWORD index;

    q96_err_wanted = 1;
    q96_trace_on = 0;
    q96_track_phase(name, script, M_T1, TPM_LEFTALIGN | Q96_TPM_RETURNCMD, 100, 100);
    q96_trace_on = 1;
    q96_err_wanted = 0;
    for (index = 0; index < q96_err_count; index++) {
        const char *message = probe_message_name(q96_err_message[index]);

        probe_start("err");
        probe_str("f", name);
        probe_u32("n", q96_err_seq[index]);
        if (message != NULL) {
            probe_str("m", message);
        } else {
            probe_hex("m", q96_err_message[index]);
        }
        q96_err("e", q96_err_value[index]);
        probe_end();
    }
    probe_start("err");
    probe_str("f", name);
    probe_u32("msgs", q96_err_messages);
    probe_u32("seen", q96_err_count);
    probe_end();
}

static void q96_tw_line(const char *tag, DWORD slot)
{
    HWND window = q96_tw[slot];

    probe_start("tw");
    probe_str("f", tag);
    probe_set("rec", window);
    probe_u32("alive", (DWORD) (window != NULL && IsWindow(window)));
    probe_u32("vis", (DWORD) (window != NULL && IsWindowVisible(window)));
    probe_u32("cls", (DWORD) (window != NULL && IsWindow(window) && q96_is_menu_window(window)));
    probe_u32("sys", (DWORD) (window != NULL && window == q96_system));
    probe_u32("same", (DWORD) (q96_tw[0] != NULL && q96_tw[1] == q96_tw[0]));
    probe_end();
}

static void q96_menu3_mode(void)
{
    q96_build_menus();
    q96_build_neither();
    q96_build_breaks(M_BRK2);
    q96_find_system();
    if (!q96_window_a()) {
        return;
    }
    q96_track_phase("nwide", q96_s_nw, M_NT, TPM_LEFTALIGN | Q96_TPM_RETURNCMD, 230, 190);
    q96_track_phase("ntall", q96_s_ntall, M_NT, TPM_LEFTALIGN | Q96_TPM_RETURNCMD, 230, 190);
    q96_track_phase("nhuge", q96_s_nhuge, M_NT, TPM_LEFTALIGN | Q96_TPM_RETURNCMD, 230, 190);
    q96_track_phase("nboth", q96_s_nboth, M_NT, TPM_LEFTALIGN | Q96_TPM_RETURNCMD, 230, 190);
    q96_edge_phase("kx620", q96_s_kx620, 616, 20);
    q96_edge_phase("kx620b", q96_s_kx620b, 616, 400);
    q96_bar_phase("kleft", q96_s_kleft, Q96_OPEN_ALT, 'F', Q96_STEP_MS, Q96_PHASE_MS);
    q96_bar_phase("kcol", q96_s_kcol, Q96_OPEN_ALT, 'B', Q96_STEP_MS, Q96_PHASE_MS);
    q96_bar_phase("kcol1", q96_s_kcol1, Q96_OPEN_ALT, 'B', Q96_STEP_MS, Q96_PHASE_MS);
    q96_track_phase("tcol", q96_s_tcol, M_BRK2, TPM_LEFTALIGN | Q96_TPM_RETURNCMD, 200, 150);
    q96_menuchar_mode = 1;
    q96_bar_phase("kx3", q96_s_kx3, Q96_OPEN_ALT, 'F', Q96_STEP_MS, Q96_PHASE_MS);
    q96_bar_phase("kx2", q96_s_kx2, Q96_OPEN_ALT, 'F', Q96_STEP_MS, Q96_PHASE_MS);
    q96_bar_phase("kx2p", q96_s_kx2p, Q96_OPEN_ALT, 'F', Q96_STEP_MS, Q96_PHASE_MS);
    q96_menuchar_mode = 0;
    q96_error_phase("te1", q96_s_te1);
    q96_error_phase("te2", q96_s_te2);
    q96_error_phase("te3", q96_s_te3);
    q96_tw[0] = NULL;
    q96_tw[1] = NULL;
    q96_track_phase("tw1", q96_s_tw1, M_T1, TPM_LEFTALIGN | Q96_TPM_RETURNCMD, 100, 100);
    q96_tw_line("tw1", 0);
    q96_track_phase("tw2", q96_s_tw2, M_T1, TPM_LEFTALIGN | Q96_TPM_RETURNCMD, 100, 100);
    q96_tw_line("tw2", 1);
    q96_tw_line("tw1b", 0);
    q96_window_a_end();
    DestroyMenu(q96_menus[M_NT]);
    DestroyMenu(q96_menus[M_BRK2]);
}

/* ---- Q96HOVR and Q96HOVX: the pointer moved by a second thread ------------------------ */

static const Q96Step q96_s_hover[] = {
    S_WAIT(1), S_GO, S_CENTRES, S_END,
};

static const Q96Step q96_s_hkey[] = {
    S_WAIT(1), S_GO, S_END,
};

/* The 55 ms ticks of Windows 95's timers, rounded; -1 stays -1. */
static long q96_t55(long ms)
{
    return ms < 0 ? ms : (ms + 27) / 55;
}

static int q96_hv_late(void)
{
    return GetTickCount() - q96_started > Q96_LATE_MS - 2000;
}

static int q96_hv_move(const POINT *point)
{
    if (q96_hv_quit || !probe_in_front()) {
        q96_hv_misses++;
        return 0;
    }
    probe_in_move(point->x, point->y);
    return 1;
}

/* A key as PROBEIN sends it, with no line: only the first thread writes. */
static void q96_hv_key(BYTE vk)
{
    BYTE scan = 0;
    DWORD flags = 0;

    switch (vk) {
        case VK_DOWN:
            scan = 0x50;
            flags = KEYEVENTF_EXTENDEDKEY;
            break;
        case VK_RIGHT:
            scan = 0x4D;
            flags = KEYEVENTF_EXTENDEDKEY;
            break;
        case VK_RETURN:
            scan = 0x1C;
            break;
        case VK_ESCAPE:
            scan = 0x01;
            break;
        default:
            break;
    }
    if (q96_hv_quit || !probe_in_front()) {
        q96_hv_misses++;
        return;
    }
    keybd_event(vk, scan, flags, 0);
    keybd_event(vk, scan, flags | KEYEVENTF_KEYUP, 0);
}

/* Until exactly @p levels menu windows show, or @p ms pass: the time, or 0. */
static DWORD q96_hv_wait(DWORD levels, DWORD ms)
{
    DWORD start = q96_now();

    for (;;) {
        if (q96_count_all() == levels) {
            DWORD now = q96_now();

            return now != 0 ? now : 1;
        }
        if (q96_now() - start >= ms || q96_hv_quit) {
            return 0;
        }
        Sleep(1);
    }
}

/* Until @p ms after @p since: asleep but for the last 20 ms, which are counted out. */
static void q96_hv_until(DWORD since, DWORD ms)
{
    while (!q96_hv_quit && q96_now() - since + 20 < ms) {
        Sleep(1);
    }
    while (!q96_hv_quit && q96_now() - since < ms) {
    }
}

static UINT q96_hv_timer;
static DWORD q96_edge_misses;

/*
 * The next edge of the 55 ms tick: this thread's 1 ms timer comes due at
 * each, so the WM_TIMER that ends the wait came at one. Whatever timer
 * message was waiting is taken first, so the edge is a new one. The queue is
 * asked without a pause, at most 120 ms, so the edge is seen as it comes
 * and a timer that never comes costs one wait, counted.
 */
static DWORD q96_edge(void)
{
    MSG message;
    DWORD start;

    if (q96_hv_timer == 0) {
        return q96_now();
    }
    while (PeekMessageA(&message, NULL, WM_TIMER, WM_TIMER, PM_REMOVE)) {
    }
    start = q96_now();
    while (!q96_hv_quit && q96_now() - start < 120) {
        if (PeekMessageA(&message, NULL, WM_TIMER, WM_TIMER, PM_REMOVE)) {
            return q96_now();
        }
    }
    q96_edge_misses++;
    return q96_now();
}

/* The item a menu shows selected, or -1. GetMenuState sends nothing, so any thread may ask. */
static long q96_lit(int index)
{
    HMENU menu = q96_menus[index];
    int count = GetMenuItemCount(menu);
    int item;

    for (item = 0; item < count && item < Q96_ITEMS_MAX; item++) {
        if (GetMenuState(menu, (UINT) item, MF_BYPOSITION) & MF_HILITE) {
            return item;
        }
    }
    return -1;
}

static void q96_hv_grid(void)
{
    DWORD last = q96_edge();
    DWORD index;

    for (index = 0; index < 5 && !q96_hv_quit; index++) {
        DWORD now = q96_edge();

        q96_grid[index] = now - last;
        last = now;
        q96_grid_count = index + 1;
    }
}

/*
 * From New onto Open, 0-50 ms after an edge of the tick, twice for each
 * offset; the open is timed by the first thread's WM_MENUSELECT and
 * WM_INITMENUPOPUP, then back onto New, which closes it.
 */
static void q96_hv_phase_samples(void)
{
    DWORD k;

    if (!q96_hv_move(&q96_hv_file[0])) {
        q96_hv_stop = "front";
        return;
    }
    Sleep(250);
    for (k = 0; k < 12 && !q96_hv_quit && !q96_hv_late(); k++) {
        long offset = (long) (k % 6) * 10;
        DWORD edge = q96_edge();

        q96_hv_until(edge, (DWORD) offset);
        q96_s_asked[k] = offset;
        q96_s_edge[k] = edge;
        q96_s_move[k] = q96_now();
        if (!q96_hv_move(&q96_hv_file[1])) {
            q96_hv_stop = "front";
            break;
        }
        q96_s_vis[k] = q96_hv_wait(2, 1500);
        Sleep(100);
        q96_s_back[k] = q96_now();
        q96_hv_move(&q96_hv_file[0]);
        q96_s_gone[k] = q96_hv_wait(1, 1500);
        q96_sample_count = k + 1;
        Sleep(100);
    }
}

/* From New onto Open, a key 110 ms later, and the levels shown for the next 700 ms. */
static void q96_hv_key_sample(void)
{
    DWORD start;
    DWORD last;

    if (!q96_hv_move(&q96_hv_file[0])) {
        q96_hv_stop = "front";
        return;
    }
    Sleep(250);
    q96_s_edge[0] = q96_edge();
    q96_s_move[0] = q96_now();
    if (!q96_hv_move(&q96_hv_file[1])) {
        q96_hv_stop = "front";
        return;
    }
    q96_hv_until(q96_s_move[0], 110);
    q96_s_second[0] = q96_now();
    q96_hv_key(q96_job_key);
    start = q96_now();
    last = q96_count_all();
    q96_changes = 0;
    while (q96_now() - start < 700 && !q96_hv_quit) {
        DWORD count = q96_count_all();

        if (count != last) {
            if (q96_changes < Q96_CHANGES) {
                q96_change_time[q96_changes] = q96_now();
                q96_change_level[q96_changes] = count;
                q96_changes++;
            }
            last = count;
        }
        Sleep(1);
    }
    q96_s_end[0] = (long) last;
    q96_s_hl1[0] = q96_lit(M_FILE);
    q96_s_hl2[0] = q96_lit(M_OPEN);
    q96_sample_count = 1;
}

/*
 * With Open's child open and the pointer resting on Open: onto Save, a
 * sibling, for 0-500 ms, then into the child's first item, twice for each
 * wait; then twice onto Save for 300 ms and back onto Open. Whether the child
 * closed (and opened again) in the next 700 ms, and what each level shows
 * selected after.
 */
static void q96_hv_cross_samples(void)
{
    static const long waits[6] = {0, 100, 200, 300, 400, 500};
    DWORD start;
    DWORD k;

    if (!q96_hv_move(&q96_hv_file[1]) || q96_hv_wait(2, 1500) == 0) {
        q96_hv_stop = "open";
        return;
    }
    start = q96_now();
    while (!q96_hv_open_ready && q96_now() - start < 1500 && !q96_hv_quit) {
        Sleep(5);
    }
    if (!q96_hv_open_ready) {
        q96_hv_stop = "centres";
        return;
    }
    Sleep(200);
    for (k = 0; k < 14 && !q96_hv_quit && !q96_hv_late(); k++) {
        int back = k >= 12;
        DWORD moved;
        DWORD last = 2;

        q96_s_asked[k] = back ? 300 : waits[k % 6];
        q96_s_back_kind[k] = (BYTE) back;
        q96_s_drop[k] = -1;
        q96_s_rise[k] = -1;
        moved = q96_now();
        q96_s_move[k] = moved;
        if (!q96_hv_move(&q96_hv_file[2])) {
            q96_hv_stop = "front";
            break;
        }
        q96_hv_until(moved, (DWORD) q96_s_asked[k]);
        q96_s_second[k] = q96_now();
        q96_hv_move(back ? &q96_hv_file[1] : &q96_hv_open[0]);
        start = q96_now();
        while (q96_now() - start < 700 && !q96_hv_quit) {
            DWORD count = q96_count_all();

            if (count < 2 && last >= 2 && q96_s_drop[k] < 0) {
                q96_s_drop[k] = (long) (q96_now() - moved);
            }
            if (count >= 2 && last < 2 && q96_s_drop[k] >= 0 && q96_s_rise[k] < 0) {
                q96_s_rise[k] = (long) (q96_now() - moved);
            }
            last = count;
            Sleep(1);
        }
        q96_s_end[k] = (long) last;
        q96_s_hl1[k] = q96_lit(M_FILE);
        q96_s_hl2[k] = q96_lit(M_OPEN);
        q96_sample_count = k + 1;
        q96_hv_move(&q96_hv_file[1]);
        if (q96_count_all() < 2) {
            q96_hv_wait(2, 1500);
        }
        Sleep(150);
    }
}

/*
 * Moves the pointer while the first thread waits in the menu loop, then a
 * click on a's client ends the loop. It writes no line: the first thread
 * prints what it left.
 */
static DWORD WINAPI q96_hover_thread(LPVOID parameter)
{
    (void) parameter;
    if (WaitForSingleObject(q96_hv_event, 8000) != WAIT_OBJECT_0 || q96_hv_quit) {
        q96_hv_stop = "go";
        q96_hv_done = 1;
        return 0;
    }
    q96_hv_timer = SetTimer(NULL, 0, 1, NULL);
    if (q96_job == Q96_JOB_PHASE) {
        q96_hv_grid();
        q96_hv_phase_samples();
    } else if (q96_job == Q96_JOB_KEY) {
        q96_hv_key_sample();
    } else {
        q96_hv_cross_samples();
    }
    if (q96_hv_timer != 0) {
        KillTimer(NULL, q96_hv_timer);
        q96_hv_timer = 0;
    }
    Sleep(150);
    if (!q96_hv_quit && probe_in_front()) {
        probe_in_click_any(q96_hv_out.x, q96_hv_out.y);
    } else {
        q96_hv_misses++;
    }
    q96_hv_done = 1;
    return 0;
}

/* The first event of a kind for a menu (and a position, unless -1) in [after, before). */
static long q96_find_event(UINT message, DWORD menu, long position, DWORD after, DWORD before,
                           DWORD *time)
{
    DWORD index;

    for (index = 0; index < q96_event_count; index++) {
        const Q96Event *event = &q96_events[index];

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

static void q96_phase_sample_lines(void)
{
    DWORD k;

    probe_start("grid");
    probe_u32("tgt", (DWORD) (q96_clock != NULL));
    probe_u32("n", q96_grid_count);
    probe_u32("d0", q96_grid[0]);
    probe_u32("d1", q96_grid[1]);
    probe_u32("d2", q96_grid[2]);
    probe_u32("d3", q96_grid[3]);
    probe_u32("d4", q96_grid[4]);
    probe_end();
    for (k = 0; k < q96_sample_count; k++) {
        DWORD sel = 0;
        DWORD init = 0;
        long found_sel =
            q96_find_event(WM_MENUSELECT, M_FILE, 1, q96_s_move[k], q96_s_back[k], &sel);
        long found_init = found_sel >= 0 ? q96_find_event(WM_INITMENUPOPUP, M_OPEN, -1, sel,
                                                          q96_s_back[k], &init)
                                         : -1;

        probe_start("hph");
        probe_u32("k", k);
        probe_s32("o", q96_s_asked[k]);
        probe_u32("at", q96_s_move[k] - q96_base);
        probe_s32("ph", (long) (q96_s_move[k] - q96_s_edge[k]));
        probe_s32("sel", found_sel >= 0 ? (long) (sel - q96_s_move[k]) : -1);
        probe_s32("ini", found_init >= 0 ? (long) (init - sel) : -1);
        probe_s32("eg", found_init >= 0 ? (long) (init - q96_s_edge[k]) : -1);
        probe_s32("vis", q96_s_vis[k] != 0 && found_init >= 0 ? (long) (q96_s_vis[k] - init) : -1);
        probe_s32("cl", q96_s_gone[k] != 0 ? (long) (q96_s_gone[k] - q96_s_back[k]) : -1);
        probe_s32("t55", found_init >= 0 ? q96_t55((long) (init - sel)) : -1);
        probe_end();
    }
}

static void q96_key_sample_line(const char *name)
{
    char changes[32];
    DWORD length = 0;
    DWORD index;

    changes[0] = '\0';
    for (index = 0; index < q96_changes; index++) {
        if (index > 0) {
            length = q96_cat(changes, length, sizeof(changes), ",");
        }
        length = q96_cat_u32(changes, length, sizeof(changes),
                             q96_change_time[index] - q96_s_move[0]);
        length = q96_cat(changes, length, sizeof(changes), ":");
        length = q96_cat_u32(changes, length, sizeof(changes), q96_change_level[index]);
    }
    probe_start("hk");
    probe_str("f", name);
    probe_u32("n", q96_sample_count);
    probe_u32("at", q96_s_move[0] - q96_base);
    probe_s32("ph", (long) (q96_s_move[0] - q96_s_edge[0]));
    probe_s32("key", (long) (q96_s_second[0] - q96_s_move[0]));
    probe_str("c", changes[0] != '\0' ? changes : "-");
    probe_s32("end", q96_s_end[0]);
    probe_s32("hl1", q96_s_hl1[0]);
    probe_s32("hl2", q96_s_hl2[0]);
    probe_end();
}

static void q96_cross_sample_lines(void)
{
    DWORD k;

    for (k = 0; k < q96_sample_count; k++) {
        probe_start("hs");
        probe_u32("k", k);
        probe_s32("d", q96_s_asked[k]);
        probe_u32("bk", q96_s_back_kind[k]);
        probe_u32("at", q96_s_move[k] - q96_base);
        probe_s32("dd", (long) (q96_s_second[k] - q96_s_move[k]));
        probe_s32("drop", q96_s_drop[k]);
        probe_s32("rise", q96_s_rise[k]);
        probe_s32("hl1", q96_s_hl1[k]);
        probe_s32("hl2", q96_s_hl2[k]);
        probe_s32("end", q96_s_end[k]);
        probe_end();
    }
}

/* The menu messages the phase saw, each with its time from the phase's start. */
static void q96_event_lines(void)
{
    DWORD index;

    for (index = 0; index < q96_event_count; index++) {
        const Q96Event *event = &q96_events[index];
        const char *message = probe_message_name(event->message);

        probe_start("hev");
        probe_u32("i", index);
        probe_u32("t", event->time - q96_base);
        probe_str("m", message != NULL ? message : "?");
        probe_hex("w", event->wparam);
        probe_str("mn", event->menu < Q96_MENUS ? q96_menu_names[event->menu] : "other");
        probe_end();
    }
}

static void q96_hover_phase(const char *name, int job, BYTE key, DWORD most)
{
    HANDLE thread;
    DWORD id;

    if (q96_too_late(name)) {
        return;
    }
    q96_job = job;
    q96_job_key = key;
    q96_hv_event = CreateEventA(NULL, TRUE, FALSE, NULL);
    q96_hv_open_ready = 0;
    q96_hv_quit = 0;
    q96_hv_done = 0;
    q96_hv_misses = 0;
    q96_hv_stop = "-";
    q96_sample_count = 0;
    q96_changes = 0;
    q96_grid_count = 0;
    q96_event_count = 0;
    q96_edge_misses = 0;
    thread = CreateThread(NULL, 0, q96_hover_thread, NULL, 0, &id);
    /* Nothing of this thread's may run inside the loop while it is timed. */
    q96_trace_on = 0;
    q96_trace_idle = 0;
    q96_poll_on = 0;
    q96_base = q96_now();
    q96_event_on = 1;
    q96_bar_phase(name, job == Q96_JOB_CROSS ? q96_s_hover : q96_s_hkey, Q96_OPEN_CLICK, 0,
                  most - 1000, most);
    q96_event_on = 0;
    q96_poll_on = 1;
    q96_trace_idle = 1;
    q96_trace_on = 1;
    q96_hv_quit = 1;
    if (q96_hv_event != NULL) {
        SetEvent(q96_hv_event);
    }
    if (thread != NULL) {
        WaitForSingleObject(thread, 4000);
        CloseHandle(thread);
    }
    if (q96_hv_event != NULL) {
        CloseHandle(q96_hv_event);
        q96_hv_event = NULL;
    }
    if (job == Q96_JOB_PHASE) {
        q96_phase_sample_lines();
    } else if (job == Q96_JOB_KEY) {
        q96_key_sample_line(name);
    } else {
        q96_cross_sample_lines();
    }
    q96_event_lines();
    probe_start("hvx");
    probe_str("f", name);
    probe_str("stop", q96_hv_stop);
    probe_u32("miss", q96_hv_misses);
    probe_u32("done", (DWORD) q96_hv_done);
    probe_u32("n", q96_sample_count);
    probe_u32("ev", q96_event_count);
    probe_u32("em", q96_edge_misses);
    probe_end();
}

/* How finely each clock moves: up to six steps of each within a second. */
static void q96_clock_steps(int fine, char *text, DWORD cap)
{
    DWORD start = GetTickCount();
    DWORD last = fine ? q96_now() : GetTickCount();
    DWORD found = 0;
    DWORD length = 0;

    text[0] = '\0';
    while (found < 6 && GetTickCount() - start < 1000) {
        DWORD now = fine ? q96_now() : GetTickCount();

        if (now != last) {
            if (found > 0) {
                length = q96_cat(text, length, cap, ",");
            }
            length = q96_cat_u32(text, length, cap, now - last);
            last = now;
            found++;
        }
    }
}

static void q96_clock_lines(void)
{
    char fine[32];
    char coarse[32];

    q96_clock_steps(1, fine, sizeof(fine));
    q96_clock_steps(0, coarse, sizeof(coarse));
    probe_start("clk");
    probe_u32("tgt", (DWORD) (q96_clock != NULL));
    probe_str("c", fine[0] != '\0' ? fine : "-");
    probe_str("g", coarse[0] != '\0' ? coarse : "-");
    probe_end();
}

static void q96_hover_mode(int cross)
{
    q96_clock_bind();
    q96_build_menus();
    q96_find_system();
    if (!q96_window_a()) {
        return;
    }
    q96_clock_lines();
    if (!cross) {
        q96_hover_phase("hph", Q96_JOB_PHASE, 0, 20000);
        q96_hover_phase("hkd", Q96_JOB_KEY, VK_DOWN, 4000);
        q96_hover_phase("hkr", Q96_JOB_KEY, VK_RIGHT, 4000);
        q96_hover_phase("hke", Q96_JOB_KEY, VK_RETURN, 4000);
        q96_hover_phase("hkx", Q96_JOB_KEY, VK_ESCAPE, 4000);
    } else {
        q96_hover_phase("hsx", Q96_JOB_CROSS, 0, 28000);
    }
    q96_window_a_end();
}

/* ---- Q96THRD: a second thread's menu bar ------------------------------------------------- */

/* The second thread's record of window b's messages: it writes no line. */
static void q96_t2_note(UINT message, WPARAM wparam, LPARAM lparam)
{
    LONG count = q96_t2_event_count;
    Q96Event *event;

    if (!q96_t2_log || count >= Q96_T2_EVENTS) {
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
        case Q96_GO:
        case Q96_STOP:
            break;
        case WM_ENTERIDLE:
            if (q96_t2_snapped) {
                return;
            }
            break;
        default:
            return;
    }
    event = &q96_t2_events[count];
    event->time = GetTickCount();
    event->message = message;
    event->wparam = (DWORD) wparam;
    event->menu = 0;
    if (message == WM_INITMENU || message == WM_INITMENUPOPUP) {
        int index = q96_menu_index((HMENU) wparam);

        event->menu = index > 0 ? (DWORD) index : 0;
    } else if (message == WM_MENUSELECT) {
        int index = q96_menu_index((HMENU) lparam);

        event->menu = index > 0 ? (DWORD) index : 0;
    }
    q96_t2_event_count = count + 1;
}

static BOOL CALLBACK q96_t2_snap_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (!q96_is_menu_window(window)) {
        return TRUE;
    }
    q96_t2_all++;
    if (IsWindowVisible(window) && q96_t2_shown < 4) {
        DWORD tid = GetWindowThreadProcessId(window, NULL);
        HWND owner = GetWindow(window, GW_OWNER);
        BYTE flags = 0;

        if (window == q96_system) {
            flags |= 0x01;
        }
        if (tid == q96_main_tid) {
            flags |= 0x02;
        }
        if (tid == GetCurrentThreadId()) {
            flags |= 0x04;
        }
        if (owner == q96_a) {
            flags |= 0x08;
        }
        if (owner == q96_b) {
            flags |= 0x10;
        }
        if (owner == NULL) {
            flags |= 0x20;
        }
        q96_t2_flags[q96_t2_shown] = flags;
        q96_t2_shown++;
    }
    return TRUE;
}

/* Escape twice into the second thread's own queue, where its menu loop reads keys. */
static void q96_t2_escape(HWND window)
{
    DWORD round;

    for (round = 0; round < 2; round++) {
        PostMessageA(window, WM_KEYDOWN, VK_ESCAPE, 0x00010001L);
        PostMessageA(window, WM_KEYUP, VK_ESCAPE, (LPARAM) 0xC0010001UL);
    }
}

/*
 * Window b, the second thread's: Q96_GO opens its bar's Go by SC_KEYMENU
 * ('g'), after activating b when wParam is 1; Q96_STOP ends the loop with
 * Escapes, then WM_CANCELMODE; a guard does the same after 4 s.
 */
static LRESULT CALLBACK q96_b_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    q96_t2_note(message, wparam, lparam);
    switch (message) {
        case Q96_GO:
            if (wparam == 1) {
                SetForegroundWindow(window);
            }
            SendMessageA(window, WM_SYSCOMMAND, SC_KEYMENU, 'g');
            return 0;

        case Q96_STOP:
            q96_t2_escape(window);
            SetTimer(window, Q96_T2_STOP_TIMER, 400, NULL);
            return 0;

        case Q96_QUITB:
            DestroyWindow(window);
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        case WM_ENTERMENULOOP:
            q96_t2_enters++;
            q96_t2_idle = 0;
            SetTimer(window, Q96_T2_GUARD_TIMER, 4000, NULL);
            break;

        case WM_EXITMENULOOP:
            q96_t2_exits++;
            KillTimer(window, Q96_T2_GUARD_TIMER);
            KillTimer(window, Q96_T2_STOP_TIMER);
            break;

        case WM_ENTERIDLE:
            if (wparam == MSGF_MENU && !q96_t2_snapped && q96_t2_log) {
                q96_t2_all = 0;
                q96_t2_shown = 0;
                EnumWindows(q96_t2_snap_one, 0);
                q96_t2_snapped = 1;
            }
            q96_t2_idle = 1;
            return 0;

        case WM_TIMER:
            if (wparam == Q96_T2_GUARD_TIMER || wparam == Q96_T2_STOP_TIMER) {
                if (wparam == Q96_T2_GUARD_TIMER) {
                    q96_t2_guards++;
                }
                KillTimer(window, wparam);
                q96_t2_escape(window);
                SendMessageA(window, WM_CANCELMODE, 0, 0);
                return 0;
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

static HANDLE q96_t2_ready;

static DWORD WINAPI q96_t2_main(LPVOID parameter)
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
    q96_menus[M_GO] = go;
    q96_menus[M_RUN] = run;
    q96_menus[M_GBAR] = bar;
    q96_b = CreateWindowExA(0, Q96_CLASS_B, "Q96B", WS_OVERLAPPEDWINDOW, 360, 20, 260, 200, NULL,
                            bar, q96_instance, NULL);
    if (q96_b != NULL) {
        ShowWindow(q96_b, SW_SHOWNOACTIVATE);
        UpdateWindow(q96_b);
    }
    SetEvent(q96_t2_ready);
    while (q96_b != NULL && GetMessageA(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return 0;
}

static const Q96Step q96_s_thra[] = {
    S_WAIT(1),       S_DUMP(M_FILE, 0, 0), S_GO2(0),        S_WAIT2,         S_DUMP(0, 0, 0),
    S_STOP2,         S_WAIT2END,           S_DUMP(0, 0, 0), S_QUIT,
};

static const Q96Step q96_s_thrb[] = {
    S_WAIT(1), S_DUMP(M_FILE, 0, 0), S_STOP2, S_WAIT2END, S_DUMP(0, 0, 0), S_QUIT,
};

static const Q96Step q96_s_thrc[] = {
    S_WAIT(1),       S_DUMP(M_FILE, 0, 0), S_GO2(1),        S_WAIT2,         S_DUMP(0, 0, 0),
    S_STOP2,         S_WAIT2END,           S_DUMP(0, 0, 0), S_QUIT,
};

static void q96_t2_start(void)
{
    q96_t2_log = 0;
    q96_t2_event_count = 0;
    q96_t2_idle = 0;
    q96_t2_snapped = 0;
    q96_t2_all = 0;
    q96_t2_shown = 0;
    probe_zero(q96_t2_flags, sizeof(q96_t2_flags));
    q96_t2_base = GetTickCount();
    q96_t2_log = 1;
}

static void q96_t2_lines(const char *tag)
{
    LONG count = q96_t2_event_count;
    LONG index;

    for (index = 0; index < count && index < Q96_T2_EVENTS; index++) {
        const Q96Event *event = &q96_t2_events[index];
        const char *message = probe_message_name(event->message);

        probe_start("t2e");
        probe_str("f", tag);
        probe_u32("i", (DWORD) index);
        probe_u32("t", event->time - q96_t2_base);
        if (event->message == Q96_GO) {
            probe_str("m", "GO");
        } else if (event->message == Q96_STOP) {
            probe_str("m", "STOP");
        } else if (message != NULL) {
            probe_str("m", message);
        } else {
            probe_hex("m", event->message);
        }
        probe_hex("w", event->wparam);
        probe_str("mn", event->menu > 0 && event->menu < Q96_MENUS ? q96_menu_names[event->menu]
                                                                    : "-");
        probe_end();
    }
    probe_start("t2s");
    probe_str("f", tag);
    probe_u32("ent", (DWORD) q96_t2_enters);
    probe_u32("ex", (DWORD) q96_t2_exits);
    probe_u32("gd", (DWORD) q96_t2_guards);
    probe_u32("snap", (DWORD) q96_t2_snapped);
    probe_u32("all", q96_t2_all);
    probe_u32("vis", q96_t2_shown);
    probe_u32("w0", q96_t2_flags[0]);
    probe_u32("w1", q96_t2_flags[1]);
    probe_u32("w2", q96_t2_flags[2]);
    probe_u32("w3", q96_t2_flags[3]);
    probe_end();
}

/* After an order: the second thread's menu, if it is still open, read, ended and read again. */
static void q96_t2_rest(const char *tag)
{
    char at[24];
    DWORD start;
    DWORD length;

    if (q96_t2_exits < q96_t2_enters) {
        length = q96_cat(at, 0, sizeof(at), tag);
        q96_cat(at, length, sizeof(at), ".rest");
        q96_dump_none(at);
        PostMessageA(q96_b, Q96_STOP, 0, 0);
        start = GetTickCount();
        while (q96_t2_exits < q96_t2_enters && GetTickCount() - start < 1500) {
            q96_pump(20);
        }
        q96_cat(at, length, sizeof(at), ".gone");
        q96_dump_none(at);
    }
    q96_t2_log = 0;
    q96_t2_lines(tag);
}

/*
 * A: a's menu open, then b's (menu_window.c:23); B: b's open, then a's; C: a's
 * open, then b activated and its menu opened.
 */
static void q96_thread_mode(void)
{
    HANDLE thread;
    DWORD id;
    DWORD start;

    q96_build_menus();
    q96_find_system();
    if (!q96_window_a()) {
        return;
    }
    q96_t2_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    thread = CreateThread(NULL, 0, q96_t2_main, NULL, 0, &id);
    if (thread == NULL || q96_t2_ready == NULL ||
        WaitForSingleObject(q96_t2_ready, 3000) != WAIT_OBJECT_0 || q96_b == NULL) {
        q96_missing("t2", "thread");
    } else {
        probe_name_window(q96_b, "b");
        probe_quiet++;
        SetForegroundWindow(q96_a);
        q96_pump(200);
        probe_quiet--;
        q96_dump_none("t2.start");
        q96_t2_start();
        q96_bar_phase("thra", q96_s_thra, Q96_OPEN_ALT, 'F', 3000, 9000);
        q96_t2_rest("thra");
        if (!q96_too_late("thrb")) {
            q96_t2_start();
            probe_phase("thrb0");
            PostMessageA(q96_b, Q96_GO, 0, 0);
            start = GetTickCount();
            while (!q96_t2_idle && GetTickCount() - start < 1500) {
                q96_pump(20);
            }
            q96_dump_none("thrb.t2");
            q96_bar_phase("thrb", q96_s_thrb, Q96_OPEN_ALT, 'F', 3000, 9000);
            q96_t2_rest("thrb");
        }
        q96_t2_start();
        q96_bar_phase("thrc", q96_s_thrc, Q96_OPEN_ALT, 'F', 3000, 9000);
        q96_t2_rest("thrc");
        probe_quiet++;
        SetForegroundWindow(q96_a);
        q96_pump(200);
        probe_quiet--;
        PostMessageA(q96_b, Q96_QUITB, 0, 0);
    }
    if (thread != NULL) {
        WaitForSingleObject(thread, 2000);
        CloseHandle(thread);
    }
    if (q96_t2_ready != NULL) {
        CloseHandle(q96_t2_ready);
    }
    q96_window_a_end();
}

/* ---- Q96RISK: the children --------------------------------------------------------------- */

/*
 * A child writes what it found into a mapping all of them open by name, slot
 * 1 as it starts and slot 0 as it ends, and exits with the same mark; the
 * parent clears the slots before each. A child that faults leaves its slots
 * half written and its fault as its exit code.
 */
#define Q96_MAP_NAME "W95T_Q96RISK"
#define Q96_MAP_SLOTS 32
#define Q96_KID_MARK 0x96000000UL
#define Q96_KID_GUARD_CODE 0x96DE0000UL
#define Q96_KID_WAIT_MS 5000
#define Q96_KID_LIFE_MS 4000
#define Q96_KID_TEMPLATES 9
#define Q96_KID_TEXTNULL 10
#define Q96_KID_SETNULL 11
#define Q96_KID_BIG 12
#define Q96_KID_BIGNULL 13
#define Q96_KIDS 13

static const char *const q96_kid_names[Q96_KIDS + 1] = {
    "-",   "v0a", "v0b", "v0c",   "v0d",  "v0e", "exa",
    "exb", "exc", "exd", "tnull", "tset", "big", "bignull",
};

/* What each template child aims at, in bytes; v0a-v0e are version 0, exa-exd MENUEX. */
static const DWORD q96_kid_sizes[Q96_KID_TEMPLATES + 1] = {
    0, 3900, 4300, 8192, 16384, 32768, 4300, 16384, 32768, 0x10000,
};

static DWORD *q96_kid_slots;
static DWORD q96_kid_role;
static DWORD *q96_risk_slots;

static void q96_kid_put(DWORD slot, DWORD value)
{
    if (q96_kid_slots != NULL && slot < Q96_MAP_SLOTS) {
        q96_kid_slots[slot] = value;
    }
}

/* Every child ends itself, whatever call it is stuck in. */
static DWORD WINAPI q96_kid_guard(LPVOID parameter)
{
    (void) parameter;
    Sleep(Q96_KID_LIFE_MS);
    ExitProcess(Q96_KID_GUARD_CODE | q96_kid_role);
    return 0;
}

/*
 * A version 0 bar of popups "P00", "P01" ... of up to 50 items each, every
 * item @p letters letters long, as few as reach @p size bytes.
 */
static void q96_tpl_v0(DWORD size, DWORD letters)
{
    DWORD child = 4 + 2 * (letters + 1);
    DWORD head = 2 + 2 * 4;
    DWORD items = 1;
    DWORD popups = 1;
    DWORD popup;
    DWORD id = 1;

    for (;;) {
        popups = (items + 49) / 50;
        if (4 + popups * head + items * child >= size || items >= 2000) {
            break;
        }
        items++;
    }
    q96_tpl_begin();
    q96_tpl_word(0);
    q96_tpl_word(0);
    for (popup = 0; popup < popups; popup++) {
        DWORD count = items - popup * 50 < 50 ? items - popup * 50 : 50;
        DWORD item;
        char name[4];

        name[0] = 'P';
        name[1] = (char) ('0' + popup / 10);
        name[2] = (char) ('0' + popup % 10);
        name[3] = '\0';
        q96_tpl_word(MF_POPUP | (popup + 1 == popups ? MF_END : 0));
        q96_tpl_text(name);
        for (item = 0; item < count; item++) {
            q96_tpl_word(item + 1 == count ? MF_END : 0);
            q96_tpl_word(id);
            id++;
            q96_tpl_letters(letters);
        }
    }
}

/*
 * A MENUEX template whose items start @p gap bytes after its header: wOffset
 * is 4 + gap, so the reader must go past the gap to find them. Its items take
 * 108 bytes: File (help id 1001) with One and Two, and Plain.
 */
static void q96_tpl_gap(DWORD gap)
{
    q96_tpl_begin();
    q96_tpl_word(1);
    q96_tpl_word(4 + gap);
    q96_tpl_dword(900);
    q96_tpl_length += gap;
    q96_tpl_ex(100, Q96_MENUEX_POPUP, "&File", 1001);
    q96_tpl_ex(101, 0, "&One", 0);
    q96_tpl_ex(102, Q96_MENUEX_END, "&Two", 0);
    q96_tpl_ex(110, Q96_MENUEX_END, "&Plain", 0);
}

/* The template where its last byte is the last of committed memory, the next page reserved. */
static const BYTE *q96_tpl_place(void)
{
    DWORD size = q96_tpl_length;
    DWORD pages = (size + 4095) / 4096;
    const BYTE *source = (const BYTE *) q96_tpl_store;
    BYTE *base;
    BYTE *at;
    DWORD index;

    if (size == 0 || size > sizeof(q96_tpl_store)) {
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
    return at;
}

/* LoadMenuIndirectA of a template of 4 to 64 KB (resource.c:327), and what it holds. */
static void q96_kid_template(void)
{
    static char text[512];
    DWORD role = q96_kid_role;
    const BYTE *at;
    HMENU menu;
    DWORD error;
    DWORD total = 0;
    DWORD most = 0;
    DWORD popups = 0;
    long last_id = -2;
    long last_length = -2;
    int count;
    int item;

    if (role <= 5) {
        q96_tpl_v0(q96_kid_sizes[role], role == 5 ? 200 : 30);
    } else if (role == Q96_KID_TEMPLATES) {
        q96_tpl_gap(0xFFF8);
    } else {
        q96_tpl_gap((q96_kid_sizes[role] - 108) & ~3UL);
    }
    q96_kid_put(2, q96_tpl_length);
    at = q96_tpl_place();
    q96_kid_put(3, (DWORD) (at != NULL));
    if (at == NULL || q96_indirect == NULL) {
        return;
    }
    q96_arm();
    menu = q96_indirect(at);
    error = GetLastError();
    q96_kid_put(4, (DWORD) (menu != NULL));
    q96_kid_put(5, error);
    if (menu == NULL) {
        return;
    }
    count = GetMenuItemCount(menu);
    for (item = 0; item < count && item < 64; item++) {
        HMENU sub = GetSubMenu(menu, item);

        if (sub != NULL) {
            int inner = GetMenuItemCount(sub);

            popups++;
            if (inner > 0) {
                total += (DWORD) inner;
                if ((DWORD) inner > most) {
                    most = (DWORD) inner;
                }
                last_id = (long) GetMenuItemID(sub, inner - 1);
                last_length = (long) GetMenuStringA(sub, (UINT) (inner - 1), text,
                                                    sizeof(text) - 1, MF_BYPOSITION);
            }
        } else {
            last_id = (long) GetMenuItemID(menu, item);
            last_length = (long) GetMenuStringA(menu, (UINT) item, text, sizeof(text) - 1,
                                                MF_BYPOSITION);
        }
    }
    q96_kid_put(6, (DWORD) count);
    q96_kid_put(7, total);
    q96_kid_put(8, popups);
    q96_kid_put(9, most);
    q96_kid_put(10, (DWORD) last_id);
    q96_kid_put(11, (DWORD) last_length);
    q96_kid_put(12, q96_helpget != NULL ? q96_helpget(menu) : 0xFFFFFFFFUL);
    q96_kid_put(13, (DWORD) DestroyMenu(menu));
    q96_kid_put(14, (DWORD) IsMenu(menu));
}

/* InsertMenuItemA of a MFT_STRING item with no text, then what the menu still is (82R:22-23). */
static void q96_kid_textnull(void)
{
    static char text[64];
    HMENU menu = CreatePopupMenu();
    MENUITEMINFOA info;
    BOOL result = FALSE;
    DWORD error;
    int count;

    AppendMenuA(menu, MF_STRING, 1, "Kid");
    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = MIIM_TYPE | MIIM_ID;
    info.wID = 2;
    info.dwTypeData = NULL;
    q96_arm();
    if (q96_insert != NULL) {
        result = q96_insert(menu, 1, TRUE, &info);
    }
    error = GetLastError();
    q96_kid_put(2, (DWORD) result);
    q96_kid_put(3, error);
    q96_kid_put(4, (DWORD) GetMenuItemCount(menu));
    q96_kid_put(5, (DWORD) IsMenu(menu));
    q96_kid_put(6, GetMenuItemID(menu, 0));
    q96_kid_put(7, GetMenuItemID(menu, 1));
    probe_zero(text, sizeof(text));
    q96_kid_put(8, (DWORD) GetMenuStringA(menu, 0, text, sizeof(text) - 1, MF_BYPOSITION));
    q96_kid_put(9, GetMenuState(menu, 1, MF_BYPOSITION));
    q96_kid_put(10, (DWORD) AppendMenuA(menu, MF_STRING, 3, "After"));
    count = GetMenuItemCount(menu);
    q96_kid_put(11, (DWORD) count);
    q96_kid_put(12, GetMenuItemID(menu, count - 1));
    q96_kid_put(13, (DWORD) DestroyMenu(menu));
}

/* SetMenuItemInfoA giving an item MFT_STRING with no text, and the item after. */
static void q96_kid_setnull(void)
{
    static char text[64];
    HMENU menu = CreatePopupMenu();
    MENUITEMINFOA info;
    BOOL result = FALSE;
    DWORD error;

    AppendMenuA(menu, MF_STRING, 1, "Kid");
    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = MIIM_TYPE;
    info.dwTypeData = NULL;
    q96_arm();
    if (q96_setinfo != NULL) {
        result = q96_setinfo(menu, 0, TRUE, &info);
    }
    error = GetLastError();
    q96_kid_put(2, (DWORD) result);
    q96_kid_put(3, error);
    q96_kid_put(4, (DWORD) GetMenuItemCount(menu));
    probe_zero(text, sizeof(text));
    q96_kid_put(5, (DWORD) GetMenuStringA(menu, 0, text, sizeof(text) - 1, MF_BYPOSITION));
    q96_kid_put(6, GetMenuState(menu, 0, MF_BYPOSITION));
    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = MIIM_TYPE;
    info.dwTypeData = NULL;
    info.cch = 0;
    info.fType = Q96_FILL;
    if (q96_getinfo != NULL && q96_getinfo(menu, 0, TRUE, &info)) {
        q96_kid_put(7, info.cch);
        q96_kid_put(8, info.fType);
    } else {
        q96_kid_put(7, 0xFFFFFFFFUL);
        q96_kid_put(8, 0xFFFFFFFFUL);
    }
    DestroyMenu(menu);
}

/*
 * GetMenuItemInfoA with cbSize 0x1000, the structure at the start of 8 KB of
 * 0xCD: what it answers, what it wrote into the structure and how far past it
 * (82R:24-25). With a buffer and cch 40, or as Q82RISK meant to, with none.
 */
static void q96_kid_bigsize(int with_buffer)
{
    static char text[64];
    BYTE *region = (BYTE *) VirtualAlloc(NULL, 8192, MEM_COMMIT, PAGE_READWRITE);
    HMENU menu = CreatePopupMenu();
    MENUITEMINFOA *info;
    BOOL result = FALSE;
    DWORD error;
    DWORD first = 0xFFFFFFFFUL;
    DWORD last = 0xFFFFFFFFUL;
    DWORD changed = 0;
    DWORD index;

    AppendMenuA(menu, MF_STRING, 1, "Kid");
    if (region == NULL) {
        q96_kid_put(2, 0xFFFFFFFEUL);
        return;
    }
    for (index = 0; index < 8192; index++) {
        region[index] = 0xCD;
    }
    for (index = 0; index + 1 < sizeof(text); index++) {
        text[index] = '~';
    }
    text[sizeof(text) - 1] = '\0';
    info = (MENUITEMINFOA *) region;
    info->cbSize = 0x1000;
    info->fMask = Q96_MIIM_ALL;
    info->dwTypeData = with_buffer ? text : NULL;
    info->cch = with_buffer ? 40 : 0;
    q96_arm();
    if (q96_getinfo != NULL) {
        result = q96_getinfo(menu, 0, TRUE, info);
    }
    error = GetLastError();
    q96_kid_put(2, (DWORD) result);
    q96_kid_put(3, error);
    q96_kid_put(4, info->cch);
    q96_kid_put(5, info->fType);
    q96_kid_put(6, info->fState);
    q96_kid_put(7, info->wID);
    q96_kid_put(8, (DWORD) info->hSubMenu);
    q96_kid_put(9, info->dwItemData);
    q96_kid_put(10, info->dwTypeData == text ? 1 : info->dwTypeData == NULL ? 0 : 2);
    for (index = sizeof(MENUITEMINFOA); index < 8192; index++) {
        if (region[index] != 0xCD) {
            if (first == 0xFFFFFFFFUL) {
                first = index;
            }
            last = index;
            changed++;
        }
    }
    q96_kid_put(11, first);
    q96_kid_put(12, last);
    q96_kid_put(13, changed);
    q96_kid_put(14, info->cbSize);
    q96_kid_put(15, info->fMask);
    q96_kid_put(16, (DWORD) lstrlenA(text));
    q96_kid_put(17, (DWORD) info->hbmpChecked);
    q96_kid_put(18, (DWORD) info->hbmpUnchecked);
    DestroyMenu(menu);
}

static void q96_kid(DWORD role)
{
    HANDLE map;
    HANDLE guard;
    DWORD id;

    q96_kid_role = role;
    guard = CreateThread(NULL, 0, q96_kid_guard, NULL, 0, &id);
    if (guard != NULL) {
        CloseHandle(guard);
    }
    map = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096, Q96_MAP_NAME);
    if (map != NULL) {
        q96_kid_slots = (DWORD *) MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0);
    }
    q96_kid_put(1, Q96_KID_MARK | role);
    q96_bind(1);
    if (role >= 1 && role <= Q96_KID_TEMPLATES) {
        q96_kid_template();
    } else if (role == Q96_KID_TEXTNULL) {
        q96_kid_textnull();
    } else if (role == Q96_KID_SETNULL) {
        q96_kid_setnull();
    } else if (role == Q96_KID_BIG || role == Q96_KID_BIGNULL) {
        q96_kid_bigsize(role == Q96_KID_BIG);
    }
    q96_kid_put(0, Q96_KID_MARK | role);
    ExitProcess(Q96_KID_MARK | role);
}

/* This program again with "/q96kid N", N in hex; its exit code, and whether it was ended. */
static DWORD q96_kid_run(DWORD role, int *ended)
{
    char arguments[24];
    PROCESS_INFORMATION process;
    DWORD length;
    DWORD code = 0;

    *ended = 0;
    length = q96_cat(arguments, 0, sizeof(arguments), Q96_KID_WORD " ");
    q96_cat_hex(arguments, length, sizeof(arguments), role);
    if (!probe_spawn_self(arguments, &process)) {
        return 0;
    }
    if (WaitForSingleObject(process.hProcess, Q96_KID_WAIT_MS) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, 3000);
        *ended = 1;
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}

static DWORD q96_slot(DWORD index)
{
    return q96_risk_slots != NULL && index < Q96_MAP_SLOTS ? q96_risk_slots[index] : 0xFFFFFFFFUL;
}

static void q96_risk_lines(DWORD role)
{
    const char *name = q96_kid_names[role];

    if (role <= Q96_KID_TEMPLATES) {
        probe_start("tpl");
        probe_str("f", name);
        probe_u32("sz", q96_slot(2));
        probe_u32("pl", q96_slot(3));
        probe_u32("r", q96_slot(4));
        q96_err("e", q96_slot(5));
        probe_s32("n", (long) q96_slot(6));
        probe_u32("sum", q96_slot(7));
        probe_u32("pops", q96_slot(8));
        probe_u32("max", q96_slot(9));
        probe_end();
        probe_start("tpl2");
        probe_str("f", name);
        probe_s32("lid", (long) q96_slot(10));
        probe_s32("tl", (long) q96_slot(11));
        probe_u32("h", q96_slot(12));
        probe_u32("dm", q96_slot(13));
        probe_u32("is", q96_slot(14));
        probe_end();
    } else if (role == Q96_KID_TEXTNULL) {
        probe_start("tnull");
        probe_str("f", name);
        probe_u32("r", q96_slot(2));
        q96_err("e", q96_slot(3));
        probe_s32("n", (long) q96_slot(4));
        probe_u32("is", q96_slot(5));
        probe_s32("id0", (long) q96_slot(6));
        probe_s32("id1", (long) q96_slot(7));
        probe_end();
        probe_start("tnull2");
        probe_str("f", name);
        probe_s32("sl", (long) q96_slot(8));
        probe_hex("st1", q96_slot(9));
        probe_u32("ap", q96_slot(10));
        probe_s32("n2", (long) q96_slot(11));
        probe_s32("idl", (long) q96_slot(12));
        probe_u32("dm", q96_slot(13));
        probe_end();
    } else if (role == Q96_KID_SETNULL) {
        probe_start("tset");
        probe_str("f", name);
        probe_u32("r", q96_slot(2));
        q96_err("e", q96_slot(3));
        probe_s32("n", (long) q96_slot(4));
        probe_s32("sl", (long) q96_slot(5));
        probe_hex("st", q96_slot(6));
        probe_hex("cc", q96_slot(7));
        probe_hex("t", q96_slot(8));
        probe_end();
    } else {
        probe_start("big");
        probe_str("f", name);
        probe_u32("r", q96_slot(2));
        q96_err("e", q96_slot(3));
        probe_hex("cc", q96_slot(4));
        probe_hex("t", q96_slot(5));
        probe_hex("s", q96_slot(6));
        probe_hex("id", q96_slot(7));
        probe_end();
        probe_start("big2");
        probe_str("f", name);
        probe_hex("sub", q96_slot(8));
        probe_hex("d", q96_slot(9));
        probe_hex("ck", q96_slot(17));
        probe_hex("uk", q96_slot(18));
        probe_end();
        probe_start("big3");
        probe_str("f", name);
        probe_u32("tv", q96_slot(10));
        probe_s32("c0", (long) q96_slot(11));
        probe_s32("c1", (long) q96_slot(12));
        probe_u32("nc", q96_slot(13));
        probe_hex("cb", q96_slot(14));
        probe_hex("k", q96_slot(15));
        probe_u32("tl", q96_slot(16));
        probe_end();
    }
}

static void q96_risk_mode(void)
{
    HANDLE map;
    DWORD role;

    probe_phase("kids");
    map = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096, Q96_MAP_NAME);
    q96_risk_slots = map != NULL ? (DWORD *) MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    probe_start("kmap");
    probe_set("v", q96_risk_slots);
    probe_end();
    for (role = 1; role <= Q96_KIDS; role++) {
        DWORD start;
        DWORD code;
        DWORD index;
        int ended;

        if (q96_too_late(q96_kid_names[role])) {
            break;
        }
        for (index = 0; q96_risk_slots != NULL && index < Q96_MAP_SLOTS; index++) {
            q96_risk_slots[index] = 0;
        }
        start = GetTickCount();
        code = q96_kid_run(role, &ended);
        probe_start("kid");
        probe_str("f", q96_kid_names[role]);
        probe_hex("x", code);
        probe_u32("ended", (DWORD) ended);
        probe_u32("s", (GetTickCount() - start + 500) / 1000);
        probe_u32("st", (DWORD) (q96_slot(1) == (Q96_KID_MARK | role)));
        probe_u32("dn", (DWORD) (q96_slot(0) == (Q96_KID_MARK | role)));
        probe_end();
        q96_risk_lines(role);
    }
    if (q96_risk_slots != NULL) {
        UnmapViewOfFile(q96_risk_slots);
    }
    if (map != NULL) {
        CloseHandle(map);
    }
}

/* ---- the entry --------------------------------------------------------------------------- */

void w95t_entry(void)
{
    probe_no_fault_box();
    q96_started = GetTickCount();
    q96_instance = GetModuleHandleA(NULL);
    q96_main_tid = GetCurrentThreadId();
    if (probe_has_argument(Q96_KID_WORD)) {
        q96_kid(probe_argument_hex(Q96_KID_WORD));
    }
    if (probe_has_argument(Q96_RISK_WORD)) {
        q96_id = Q96_RISK_ID;
        q96_mode = Q96_MODE_RISK;
    } else if (probe_has_argument(Q96_THREAD_WORD)) {
        q96_id = Q96_THREAD_ID;
        q96_mode = Q96_MODE_THREAD;
    } else if (probe_has_argument(Q96_CROSS_WORD)) {
        q96_id = Q96_CROSS_ID;
        q96_mode = Q96_MODE_CROSS;
    } else if (probe_has_argument(Q96_HOVER_WORD)) {
        q96_id = Q96_HOVER_ID;
        q96_mode = Q96_MODE_HOVER;
    } else if (probe_has_argument(Q96_MENU3_WORD)) {
        q96_id = Q96_MENU3_ID;
        q96_mode = Q96_MODE_MENU3;
    }
    probe_begin(q96_id);
    probe_in_init(q96_id);
    probe_env("start");
    probe_in_park();
    q96_bind(0);
    q96_names();
    q96_register();
    switch (q96_mode) {
        case Q96_MODE_MENU3:
            q96_menu3_mode();
            break;
        case Q96_MODE_HOVER:
            q96_hover_mode(0);
            break;
        case Q96_MODE_CROSS:
            q96_hover_mode(1);
            break;
        case Q96_MODE_THREAD:
            q96_thread_mode();
            break;
        case Q96_MODE_RISK:
            q96_risk_mode();
            break;
        default:
            q96_menu2_mode();
            break;
    }
    q96_release_capture();
    probe_phase("end");
    probe_in_park();
    probe_env("end");
    probe_check(probe_in_fired() == 0, "presses");
    probe_finish();
}
