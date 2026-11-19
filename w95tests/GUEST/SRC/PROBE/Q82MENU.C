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
 * Menus by level: what Windows 95 shows for each open level of a cascade, in
 * what order it tells the owner, how long it waits before a hovered submenu
 * opens or closes, and what its Ex menu calls and MENUEX templates answer.
 * Four entries share this program, each with its own trace:
 *
 *   Q82MENU (no mode word): cascades two and three levels deep from a menu
 *     bar, by keys (kbar, kenter, kchar) and by the mouse (mclick, mhover),
 *     with the bar near the right and bottom edges (kedge); TrackPopupMenuEx
 *     at the right and bottom edges (tpm_edge), from a Start button's place
 *     with TPM_VERTICAL and an exclusion rectangle (tpm_start), and in eight
 *     placements and argument forms (tc_*).
 *   Q82MDRW (/draw): the hover delays timed by a second thread (hov),
 *     owner-drawn items in a submenu, opened twice (odraw, odraw2), a popup
 *     of 40 items (long), and MF_MENUBREAK and MF_MENUBARBREAK (breaks).
 *   Q82MEX (/ex): GetSystemMetrics and SPI's menu values; a MENUEX template
 *     built here for LoadMenuIndirectA and read back with GetMenuItemInfoA for
 *     each MIIM_ mask, size and buffer; a version 0 template and a bad one;
 *     every Ex menu call with good and bad arguments; a window whose bar holds
 *     the MENUEX menu, a right-justified item and a second row; and REGEDIT's
 *     own menus 103, 104, 106 and 107, read from C:\WINDOWS\REGEDIT.EXE's
 *     resources by this program and loaded with LoadMenuIndirectA.
 *   Q82RISK (/risky), in the tail block: children (/q82kid N) that load
 *     REGEDIT.EXE with LoadLibraryExA(LOAD_LIBRARY_AS_DATAFILE) and with
 *     LoadLibraryA, hand the Ex calls NULL structures and LoadMenuIndirectA a
 *     template that runs off its page, and ask a destroyed menu. A child
 *     answers through its exit code and never writes a line; one still alive
 *     after 5 s is ended.
 *
 * Window a (W95T_Q82, WS_OVERLAPPEDWINDOW, 20,20 320x240) has the bar &File
 * &Edit &Draw &Long &Breaks. File holds New, Open (a submenu of six items, its
 * second item More a submenu of five), Save and Close. TrackPopupMenuEx shows
 * t1, the same tree with ids of its own. Every message a is sent or
 * dispatched is traced but the mouse's, which are counted; a menu handle in
 * INITMENU, INITMENUPOPUP, MENUSELECT and MENUCHAR is printed as its token
 * (0x00A0nn01, an "mtok" line names each; 0x00A0FF01 is a menu of the system's)
 * and a menu window in ENTERIDLE as 0x00B0nn01, pN on the probe's own lines.
 *
 * Every modal loop is driven from inside itself: each WM_ENTERIDLE runs the
 * phase's script, which waits for a number of visible #32768 windows, reads
 * them and queues the next key, click or move. A step that waits past its
 * time, or a loop that outlives its script, gets Escape until it ends
 * ("stuck"); PROBEIN's watchdog presses Escape if no idle comes at all.
 *
 * Lines of this probe's own:
 *   mtok  a menu token's name;       lvh  how many #32768 windows, how many
 *   lv    a #32768 window: z rank among them and a, visible, rectangle, and
 *         MN_GETHMENU's answer;      lv2  its styles, owner, thread, class style;
 *   im/ir a menu's items: GetMenuItemRect, MenuItemFromPoint at the item's
 *         middle, GetMenuState;     hl   the highlighted item, once dumped;
 *   pc    a visible menu window's pixels as a CRC (as PROBESH counts them);
 *   end/endt what a phase did (steps, aborts, loops, the last WM_COMMAND) and
 *         its idles and time;        tpm  TrackPopupMenuEx's answer;
 *   nxm   WM_NEXTMENU's MDINEXTMENU; omi/omi2/odi owner-draw structures;
 *   hov/hcl/hcn/hov3/hvx the hover timings, raw and in 55 ms ticks;
 *   msd   MenuShowDelay;             met/met2 metrics;
 *   gi/gi2 GetMenuItemInfoA (a field the call left alone prints "-");
 *   gm/gs a menu's count, help id and default item, an item's old view;
 *   ins/set/dfi/rad/hil/rct/mfp/bmp/hlp/ldi the Ex calls' answers;
 *   rg/rgm/rgi/rgt/rgh REGEDIT's menus (texts as length and CRC); kid.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "PROBESH.H"
#include "W95X.H"

/* ---- identity, modes and times ------------------------------------------------- */

#define Q82_ID "Q82MENU"
#define Q82_DRAW_ID "Q82MDRW"
#define Q82_EX_ID "Q82MEX"
#define Q82_RISK_ID "Q82RISK"
#define Q82_DRAW_WORD "/draw"
#define Q82_EX_WORD "/ex"
#define Q82_RISKY_WORD "/risky"
#define Q82_KID_WORD "/q82kid"

#define Q82_MODE_MENU 0
#define Q82_MODE_DRAW 1
#define Q82_MODE_EX 2
#define Q82_MODE_RISK 3

#define Q82_SENTINEL 0x8282
#define Q82_FILL 0xCDCDCDCDUL
#define Q82_KID_CODE 0x40000000UL

/* Past this, a phase is skipped with a "late" line: TSTRUN ends an entry at 60 s. */
#define Q82_LATE_MS 30000
#define Q82_STEP_MS 1500
#define Q82_HOVER_STEP_MS 12000
#define Q82_LOOP_START_MS 1500
#define Q82_PHASE_MS 6000
#define Q82_HOVER_PHASE_MS 16000
#define Q82_SETTLE_MS 200
#define Q82_REPEAT_MS 1000
#define Q82_POLL_MS 5
#define Q82_HOVER_WAIT_MS 2000
#define Q82_HOVER_REST_MS 250
#define Q82_HOVER_BRIEF_MS 110
#define Q82_HOVER_WATCH_MS 900
#define Q82_KID_WAIT_MS 5000

/* Armed only while a step waits: the loop dispatches it, so a wait is checked
 * again even when no idle comes. A script that runs as expected never arms it. */
#define Q82_POLL_TIMER 0x82
#define Q82_POLL_TICK_MS 250

#define Q82_MENU_CLASS "#32768"
#define Q82_CLASS "W95T_Q82"
#define Q82_CLASS_E "W95T_Q82E"
#define Q82_TEXT 40
#define Q82_ITEMS_MAX 48

/* ---- what Windows 95 has and the 1994 headers do not ----------------------------- */

#define Q82_WM_NEXTMENU 0x0213
#define Q82_MN_GETHMENU 0x01E1
#define Q82_MNC_CLOSE 1
#define Q82_MNC_EXECUTE 2
#define Q82_MNC_SELECT 3
#define Q82_MFT_BITMAP 0x00000004UL
#define Q82_MFT_MENUBARBREAK 0x00000020UL
#define Q82_MFT_MENUBREAK 0x00000040UL
#define Q82_MFT_OWNERDRAW 0x00000100UL
#define Q82_MFT_RADIOCHECK 0x00000200UL
#define Q82_MFT_SEPARATOR 0x00000800UL
#define Q82_MFT_RIGHTJUSTIFY 0x00004000UL
#define Q82_MFS_GRAYED 0x00000003UL
#define Q82_MFS_CHECKED 0x00000008UL
#define Q82_MFS_HILITE 0x00000080UL
#define Q82_MFS_DEFAULT 0x00001000UL
#define Q82_GMDI_USEDISABLED 1
#define Q82_GMDI_GOINTOPOPUPS 2
#define Q82_MIIM_ALL 0x3F
#define Q82_MIIM_STRING 0x40
#define Q82_MIIM_FTYPE 0x100
#define Q82_TPM_VERTICAL 0x0040
#define Q82_TPM_VCENTERALIGN 0x0010
#define Q82_TPM_BOTTOMALIGN 0x0020
#define Q82_TPM_RETURNCMD 0x0100
#define Q82_SPI_GETMENUSHOWDELAY 0x006A
#define Q82_SM_CXMENUSIZE 54
#define Q82_SM_CYMENUSIZE 55
#define Q82_SM_CXMENUCHECK 71
#define Q82_SM_CYMENUCHECK 72
#define Q82_MENUEX_POPUP 0x01
#define Q82_MENUEX_END 0x80

/* MDINEXTMENU, which WM_NEXTMENU's lParam points at. */
typedef struct Q82NextMenu
{
    HMENU in;
    HMENU next;
    HWND window;
} Q82NextMenu;

typedef BOOL(WINAPI *Q82InfoGet)(HMENU menu, UINT item, BOOL by_position, MENUITEMINFOA *info);
typedef BOOL(WINAPI *Q82InfoSet)(HMENU menu, UINT item, BOOL by_position,
                                 const MENUITEMINFOA *info);
typedef UINT(WINAPI *Q82DefaultGet)(HMENU menu, UINT by_position, UINT flags);
typedef BOOL(WINAPI *Q82DefaultSet)(HMENU menu, UINT item, UINT by_position);
typedef BOOL(WINAPI *Q82Radio)(HMENU menu, UINT first, UINT last, UINT check, UINT flags);
typedef BOOL(WINAPI *Q82ItemRect)(HWND window, HMENU menu, UINT item, RECT *rect);
typedef int(WINAPI *Q82FromPoint)(HWND window, HMENU menu, POINT point);
typedef BOOL(WINAPI *Q82Hilite)(HWND window, HMENU menu, UINT item, UINT flags);
typedef BOOL(WINAPI *Q82Bitmaps)(HMENU menu, UINT item, UINT flags, HBITMAP unchecked,
                                 HBITMAP checked);
typedef LONG(WINAPI *Q82CheckSize)(void);
typedef DWORD(WINAPI *Q82HelpGet)(HMENU menu);
typedef BOOL(WINAPI *Q82HelpSet)(HMENU menu, DWORD id);
typedef HMENU(WINAPI *Q82Indirect)(const void *data);
typedef BOOL(WINAPI *Q82TrackEx)(HMENU menu, UINT flags, int x, int y, HWND window,
                                 TPMPARAMS *params);
typedef LRESULT(WINAPI *Q82Smto)(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
                                 UINT flags, UINT timeout, LPDWORD result);
typedef HMODULE(WINAPI *Q82LoadEx)(LPCSTR name, HANDLE file, DWORD flags);

/* ---- the calls taken by name: this project's kernel lacks most of them --------- */

typedef struct Q82Bind
{
    const char *name;
    const char *label;
    int kernel;
    FARPROC proc;
} Q82Bind;

#define Q82_B_GETINFO 0
#define Q82_B_SETINFO 1
#define Q82_B_INSERT 2
#define Q82_B_DEFGET 3
#define Q82_B_DEFSET 4
#define Q82_B_RADIO 5
#define Q82_B_RECT 6
#define Q82_B_POINT 7
#define Q82_B_HILITE 8
#define Q82_B_BITMAPS 9
#define Q82_B_CHECKSIZE 10
#define Q82_B_HELPGET 11
#define Q82_B_HELPSET 12
#define Q82_B_INDIRECT 13
#define Q82_B_TRACKEX 14
#define Q82_B_SMTO 15
#define Q82_B_LOADEX 16
#define Q82_BINDS 17

/* A label is the name, or a shorter one: a trace value holds 24 characters. */
static Q82Bind q82_binds[Q82_BINDS] = {
    {"GetMenuItemInfoA", "GetMenuItemInfoA", 0, NULL},
    {"SetMenuItemInfoA", "SetMenuItemInfoA", 0, NULL},
    {"InsertMenuItemA", "InsertMenuItemA", 0, NULL},
    {"GetMenuDefaultItem", "GetMenuDefaultItem", 0, NULL},
    {"SetMenuDefaultItem", "SetMenuDefaultItem", 0, NULL},
    {"CheckMenuRadioItem", "CheckMenuRadioItem", 0, NULL},
    {"GetMenuItemRect", "GetMenuItemRect", 0, NULL},
    {"MenuItemFromPoint", "MenuItemFromPoint", 0, NULL},
    {"HiliteMenuItem", "HiliteMenuItem", 0, NULL},
    {"SetMenuItemBitmaps", "SetMenuItemBitmaps", 0, NULL},
    {"GetMenuCheckMarkDimensions", "GetMenuCheckMarkDims", 0, NULL},
    {"GetMenuContextHelpId", "GetMenuContextHelpId", 0, NULL},
    {"SetMenuContextHelpId", "SetMenuContextHelpId", 0, NULL},
    {"LoadMenuIndirectA", "LoadMenuIndirectA", 0, NULL},
    {"TrackPopupMenuEx", "TrackPopupMenuEx", 0, NULL},
    {"SendMessageTimeoutA", "SendMessageTimeoutA", 0, NULL},
    {"LoadLibraryExA", "LoadLibraryExA", 1, NULL},
};

#define q82_getinfo ((Q82InfoGet) q82_binds[Q82_B_GETINFO].proc)
#define q82_setinfo ((Q82InfoSet) q82_binds[Q82_B_SETINFO].proc)
#define q82_insert ((Q82InfoSet) q82_binds[Q82_B_INSERT].proc)
#define q82_defget ((Q82DefaultGet) q82_binds[Q82_B_DEFGET].proc)
#define q82_defset ((Q82DefaultSet) q82_binds[Q82_B_DEFSET].proc)
#define q82_radio ((Q82Radio) q82_binds[Q82_B_RADIO].proc)
#define q82_item_rect ((Q82ItemRect) q82_binds[Q82_B_RECT].proc)
#define q82_from_point ((Q82FromPoint) q82_binds[Q82_B_POINT].proc)
#define q82_hilite ((Q82Hilite) q82_binds[Q82_B_HILITE].proc)
#define q82_bitmaps ((Q82Bitmaps) q82_binds[Q82_B_BITMAPS].proc)
#define q82_checksize ((Q82CheckSize) q82_binds[Q82_B_CHECKSIZE].proc)
#define q82_helpget ((Q82HelpGet) q82_binds[Q82_B_HELPGET].proc)
#define q82_helpset ((Q82HelpSet) q82_binds[Q82_B_HELPSET].proc)
#define q82_indirect ((Q82Indirect) q82_binds[Q82_B_INDIRECT].proc)
#define q82_track_ex ((Q82TrackEx) q82_binds[Q82_B_TRACKEX].proc)
#define q82_smto ((Q82Smto) q82_binds[Q82_B_SMTO].proc)
#define q82_load_ex ((Q82LoadEx) q82_binds[Q82_B_LOADEX].proc)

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
#define M_X 14
#define M_XFILE 15
#define M_XSUB 16
#define M_V0 17
#define M_V0FILE 18
#define M_SCR 19
#define M_SCRSUB 20
#define M_DEF 21
#define M_DEFSUB 22
#define M_RAD 23
#define M_SCRSUB2 24
#define Q82_MENUS 25

#define Q82_MENU_TOKEN(index) (0x00A00001UL | ((DWORD) (index) << 8))
#define Q82_MENU_OTHER 0x00A0FF01UL
#define Q82_POPUP_TOKEN(slot) (0x00B00001UL | ((DWORD) (slot) << 8))
#define Q82_POPUP_OTHER 0x00B0FF01UL

static const char *const q82_menu_names[Q82_MENUS] = {
    "none", "bar",  "file",  "open", "more",  "edit", "draw",  "draw2",
    "long", "brk",  "t1",    "t2",   "t3",    "sys",  "x",     "xfile",
    "xsub", "v0",   "v0file", "scr", "scrsub", "def", "defsub", "rad", "scrsub2",
};

static HMENU q82_menus[Q82_MENUS];

/* ---- the scripts --------------------------------------------------------------- */

#define Q82_OP_END 0
#define Q82_OP_WAIT 1
#define Q82_OP_DUMP 2
#define Q82_OP_KEY 3
#define Q82_OP_CLICK 4
#define Q82_OP_MOVE 5
#define Q82_OP_SHOT 6
#define Q82_OP_OUT 7
#define Q82_OP_GO 8
#define Q82_OP_CENTRES 9

typedef struct Q82Step
{
    BYTE op;
    BYTE a;
    BYTE b;
    BYTE c;
} Q82Step;

#define S_END {Q82_OP_END, 0, 0, 0}
#define S_WAIT(levels) {Q82_OP_WAIT, levels, 0, 0}
#define S_DUMP(m1, m2, m3) {Q82_OP_DUMP, m1, m2, m3}
#define S_KEY(vk) {Q82_OP_KEY, vk, 0, 0}
#define S_CLICK(menu, item, level) {Q82_OP_CLICK, menu, item, level}
#define S_MOVE(menu, item, level) {Q82_OP_MOVE, menu, item, level}
#define S_SHOT(index) {Q82_OP_SHOT, index, 0, 0}
#define S_OUT {Q82_OP_OUT, 0, 0, 0}
#define S_GO {Q82_OP_GO, 0, 0, 0}
#define S_CENTRES {Q82_OP_CENTRES, 0, 0, 0}

static const char *const q82_shot_names[] = {"MN00", "MN01", "MN02", "MN03", "MN04",
                                             "MN05", "MN06", "MN07", "MN08"};

/* Keys: Down to Open, Right into it, Down to More, Right into it, Right past
 * Deep to Edit, Left back, Left past the bar's end, Left past the system
 * menu's, Escape twice. */
static const Q82Step q82_s_kbar[] = {
    S_WAIT(1), S_DUMP(M_FILE, 0, 0),              S_KEY(VK_DOWN),
    S_WAIT(1), S_DUMP(M_FILE, 0, 0),              S_KEY(VK_RIGHT),
    S_WAIT(2), S_DUMP(M_FILE, M_OPEN, 0),         S_KEY(VK_DOWN),
    S_WAIT(2),                                    S_KEY(VK_RIGHT),
    S_WAIT(3), S_DUMP(M_FILE, M_OPEN, M_MORE),    S_KEY(VK_RIGHT),
    S_WAIT(1), S_DUMP(M_EDIT, 0, 0),              S_KEY(VK_LEFT),
    S_WAIT(1), S_DUMP(M_FILE, 0, 0),              S_KEY(VK_LEFT),
    S_WAIT(1), S_DUMP(M_SYS, 0, 0),               S_KEY(VK_LEFT),
    S_WAIT(1), S_DUMP(M_BRK, 0, 0),               S_KEY(VK_ESCAPE),
    S_WAIT(0),                                    S_KEY(VK_ESCAPE),
    S_END,
};

static const Q82Step q82_s_kenter[] = {
    S_WAIT(1), S_KEY(VK_DOWN),
    S_WAIT(1), S_KEY(VK_RIGHT),
    S_WAIT(2), S_KEY(VK_RETURN),
    S_END,
};

/* O and M are mnemonics; Z, X, W and Q are not, and WM_MENUCHAR answers them. */
static const Q82Step q82_s_kchar[] = {
    S_WAIT(1),                                    S_KEY('O'),
    S_WAIT(2),                                    S_KEY('M'),
    S_WAIT(3), S_DUMP(M_FILE, M_OPEN, M_MORE),    S_KEY('Z'),
    S_WAIT(3),                                    S_KEY('X'),
    S_WAIT(3), S_DUMP(M_MORE, 0, 0),              S_KEY('W'),
               S_DUMP(M_OPEN, M_MORE, 0),         S_KEY('Q'),
    S_END,
};

static const Q82Step q82_s_mclick[] = {
    S_WAIT(1), S_DUMP(M_FILE, 0, 0),              S_CLICK(M_FILE, 1, 1),
    S_WAIT(2), S_DUMP(M_FILE, M_OPEN, 0),         S_CLICK(M_OPEN, 1, 2),
    S_WAIT(3), S_DUMP(M_FILE, M_OPEN, M_MORE),    S_CLICK(M_MORE, 0, 3),
    S_END,
};

static const Q82Step q82_s_mhover[] = {
    S_WAIT(1),                                    S_MOVE(M_FILE, 1, 1),
    S_WAIT(2),                                    S_MOVE(M_OPEN, 1, 2),
    S_WAIT(3), S_DUMP(M_FILE, M_OPEN, M_MORE),    S_SHOT(1), S_MOVE(M_FILE, 2, 1),
    S_WAIT(1), S_DUMP(M_FILE, 0, 0),              S_MOVE(M_FILE, 1, 1),
    S_WAIT(2),                                    S_OUT,
    S_END,
};

/* Three levels by keys, read, shot (when @p shot), and closed one by one. */
#define Q82_THREE_LEVELS(m1, m2, m3, shot)                                                 \
    S_WAIT(1), S_DUMP(m1, 0, 0),           S_KEY(VK_DOWN),                                  \
    S_WAIT(1),                             S_KEY(VK_RIGHT),                                 \
    S_WAIT(2), S_DUMP(m1, m2, 0),          S_KEY(VK_DOWN),                                  \
    S_WAIT(2),                             S_KEY(VK_RIGHT),                                 \
    S_WAIT(3), S_DUMP(m1, m2, m3),         S_SHOT(shot), S_KEY(VK_ESCAPE),                  \
    S_WAIT(2),                             S_KEY(VK_ESCAPE),                                \
    S_WAIT(1),                             S_KEY(VK_ESCAPE)

/* A bar menu: Alt+F leaves New selected. */
static const Q82Step q82_s_kedge[] = {
    Q82_THREE_LEVELS(M_FILE, M_OPEN, M_MORE, 4),
    S_WAIT(0), S_KEY(VK_ESCAPE),
    S_END,
};

/* TrackPopupMenuEx selects nothing: the first Down selects New. */
static const Q82Step q82_s_tedge[] = {
    S_WAIT(1), S_KEY(VK_DOWN),
    Q82_THREE_LEVELS(M_T1, M_T2, M_T3, 2),
    S_END,
};

static const Q82Step q82_s_tstart[] = {
    S_WAIT(1), S_KEY(VK_DOWN),
    Q82_THREE_LEVELS(M_T1, M_T2, M_T3, 3),
    S_END,
};

static const Q82Step q82_s_tcase[] = {
    S_WAIT(1), S_DUMP(M_T1, 0, 0), S_KEY(VK_ESCAPE),
    S_END,
};

static const Q82Step q82_s_hov[] = {
    S_WAIT(1), S_DUMP(M_FILE, 0, 0), S_GO,
    S_CENTRES,
    S_END,
};

static const Q82Step q82_s_odraw[] = {
    S_WAIT(1), S_DUMP(M_DRAW, 0, 0),              S_KEY(VK_DOWN),
    S_WAIT(1),                                    S_KEY(VK_DOWN),
    S_WAIT(1),                                    S_KEY(VK_RIGHT),
    S_WAIT(2), S_DUMP(M_DRAW, M_DRAW2, 0),        S_SHOT(5), S_KEY(VK_DOWN),
    S_WAIT(2), S_DUMP(M_DRAW2, 0, 0),             S_KEY(VK_ESCAPE),
    S_WAIT(1),                                    S_KEY(VK_ESCAPE),
    S_WAIT(0),                                    S_KEY(VK_ESCAPE),
    S_END,
};

static const Q82Step q82_s_odraw2[] = {
    S_WAIT(1), S_DUMP(M_DRAW, 0, 0),              S_KEY(VK_ESCAPE),
    S_WAIT(0),                                    S_KEY(VK_ESCAPE),
    S_END,
};

static const Q82Step q82_s_long[] = {
    S_WAIT(1), S_DUMP(M_LONG, 0, 0),              S_SHOT(6), S_KEY(VK_UP),
    S_WAIT(1), S_DUMP(M_LONG, 0, 0),              S_KEY(VK_ESCAPE),
    S_WAIT(0),                                    S_KEY(VK_ESCAPE),
    S_END,
};

static const Q82Step q82_s_breaks[] = {
    S_WAIT(1), S_DUMP(M_BRK, 0, 0), S_SHOT(7), S_KEY(VK_RIGHT),
    S_WAIT(1), S_DUMP(M_BRK, 0, 0), S_KEY(VK_DOWN),
    S_WAIT(1), S_DUMP(M_BRK, 0, 0), S_KEY(VK_LEFT),
    S_WAIT(1), S_DUMP(M_BRK, 0, 0), S_KEY(VK_ESCAPE),
    S_WAIT(0), S_KEY(VK_ESCAPE),    S_END,
};

/* ---- state ------------------------------------------------------------------------ */

static const char *q82_id = Q82_ID;
static int q82_mode;
static DWORD q82_started;
static HINSTANCE q82_instance;
static HWND q82_a;
static HWND q82_e;
static HBITMAP q82_bm_checked;
static HBITMAP q82_bm_unchecked;

/* Every #32768 window seen, named pN in the order first seen; a handle seen
 * again after its window went names a new one. */
#define Q82_POPUPS 64
static HWND q82_popup_hwnd[Q82_POPUPS];
static BYTE q82_popup_alive[Q82_POPUPS];
static BYTE q82_popup_mute[Q82_POPUPS];
static char q82_popup_name[Q82_POPUPS][4];
static DWORD q82_popup_count;

/* One enumeration: the #32768 windows and a, front to back. */
#define Q82_SEEN 32
static HWND q82_seen[Q82_SEEN];
static BYTE q82_seen_menu[Q82_SEEN];
static DWORD q82_seen_count;
static HWND q82_visible_list[Q82_SEEN];
static DWORD q82_visible;

/* The phase and its script. */
static const char *q82_phase_name = "start";
static const Q82Step *q82_script;
static DWORD q82_step;
static DWORD q82_step_since;
static DWORD q82_step_ms;
static int q82_aborted;
static DWORD q82_abort_tick;
static DWORD q82_abort_rounds;
static DWORD q82_dumps;
static DWORD q82_dumped;
static DWORD q82_phase_start;
static int q82_trace_idle = 1;
static int q82_poll_on = 1;
static int q82_poll_armed;
static int q82_menuchar_on;
static int q82_first_idle;
static DWORD q82_named;
static char q82_tag[24];

/* What the window procedure saw; the hover thread reads the ticks. */
static DWORD q82_enters;
static DWORD q82_exits;
static DWORD q82_exit_tick;
static DWORD q82_idles;
static DWORD q82_command;
static DWORD q82_commands;
static volatile DWORD q82_select_tick;
static volatile DWORD q82_selects;
static volatile DWORD q82_init_tick;
static volatile DWORD q82_inits;

/* ---- the hover thread's world (Q82MDRW) --------------------------------------------- */

typedef struct Q82Hover
{
    long sel;
    long init;
    long vis;
} Q82Hover;

static HANDLE q82_hv_event;
static volatile LONG q82_hv_open_ready;
static volatile LONG q82_hv_quit;
static volatile LONG q82_hv_done;
static POINT q82_hv_file[4];
static POINT q82_hv_open[6];
static POINT q82_hv_out;
static Q82Hover q82_hv_opens[3];
static long q82_hv_closes[2];
static DWORD q82_hv_cancel_max;
static Q82Hover q82_hv_deep;
static DWORD q82_hv_misses;
static const char *q82_hv_stop = "-";

/* ---- the screen as a DIB, for CRCs of menu windows ----------------------------------- */

static HBITMAP q82_section;
static HDC q82_memory;
static BYTE *q82_bits;
static DWORD q82_stride;
static long q82_width;
static long q82_height;

/* ---- small helpers ------------------------------------------------------------------- */

static void q82_arm(void)
{
    SetLastError(Q82_SENTINEL);
}

static void q82_err(const char *key, DWORD error)
{
    if (error == Q82_SENTINEL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

static void q82_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

static int q82_too_late(const char *phase)
{
    if (GetTickCount() - q82_started < Q82_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static DWORD q82_cat(char *text, DWORD length, DWORD cap, const char *more)
{
    DWORD index;

    for (index = 0; more[index] != '\0' && length + 1 < cap; index++) {
        text[length] = more[index];
        length++;
    }
    text[length] = '\0';
    return length;
}

static DWORD q82_cat_u32(char *text, DWORD length, DWORD cap, DWORD value)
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

/* The 55 ms ticks of Windows 95's timers, rounded; -1 stays -1. */
static long q82_t55(long ms)
{
    return ms < 0 ? ms : (ms + 27) / 55;
}

static void q82_pump(DWORD ms)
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

static void q82_pump_quiet(DWORD ms)
{
    probe_quiet++;
    q82_pump(ms);
    probe_quiet--;
}

static void q82_bind(void)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    HMODULE kernel = GetModuleHandleA("KERNEL32.DLL");
    DWORD index;
    DWORD found = 0;

    for (index = 0; index < Q82_BINDS; index++) {
        HMODULE module = q82_binds[index].kernel ? kernel : user;

        q82_binds[index].proc =
            module != NULL ? GetProcAddress(module, q82_binds[index].name) : NULL;
        if (q82_binds[index].proc != NULL) {
            found++;
        }
    }
    probe_start("bind");
    probe_u32("n", found);
    probe_u32("miss", Q82_BINDS - found);
    probe_end();
    for (index = 0; index < Q82_BINDS; index++) {
        if (q82_binds[index].proc == NULL) {
            q82_missing("bind", q82_binds[index].label);
        }
    }
}

/* ---- names and tokens ----------------------------------------------------------------- */

static int q82_menu_index(HMENU menu)
{
    int index;

    if (menu == NULL) {
        return 0;
    }
    for (index = 1; index < Q82_MENUS; index++) {
        if (q82_menus[index] == menu) {
            return index;
        }
    }
    return -1;
}

static DWORD q82_menu_token(HMENU menu)
{
    int index = q82_menu_index(menu);

    if (index == 0) {
        return 0;
    }
    return index > 0 ? Q82_MENU_TOKEN(index) : Q82_MENU_OTHER;
}

static const char *q82_menu_name(HMENU menu)
{
    int index = q82_menu_index(menu);

    if (index == 0) {
        return "null";
    }
    return index > 0 ? q82_menu_names[index] : "other";
}

static int q82_popup_find(HWND window)
{
    DWORD slot;

    for (slot = 0; slot < q82_popup_count; slot++) {
        if (q82_popup_alive[slot] && q82_popup_hwnd[slot] == window) {
            return (int) slot;
        }
    }
    return -1;
}

static const char *q82_wname(HWND window)
{
    int slot;

    if (window == NULL) {
        return "null";
    }
    if (window == q82_a) {
        return "a";
    }
    if (window == q82_e) {
        return "e";
    }
    slot = q82_popup_find(window);
    return slot >= 0 ? q82_popup_name[slot] : "other";
}

/* A window in a traced message: a menu window's token, or a itself, which the trace names. */
static DWORD q82_window_token(HWND window)
{
    int slot;

    if (window == NULL || window == q82_a) {
        return (DWORD) window;
    }
    slot = q82_popup_find(window);
    return slot >= 0 ? Q82_POPUP_TOKEN(slot) : Q82_POPUP_OTHER;
}

static const char *q82_thread_of(HWND window)
{
    DWORD pid = 0;
    DWORD tid = GetWindowThreadProcessId(window, &pid);

    if (tid == GetCurrentThreadId()) {
        return "own";
    }
    return pid == GetCurrentProcessId() ? "proc" : "other";
}

static int q82_is_menu_window(HWND window)
{
    char name[16];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, Q82_MENU_CLASS) == 0;
}

/* ---- the #32768 windows ---------------------------------------------------------------- */

static BOOL CALLBACK q82_count_one(HWND window, LPARAM parameter)
{
    if (IsWindowVisible(window) && q82_is_menu_window(window)) {
        (*(DWORD *) parameter)++;
    }
    return TRUE;
}

/* Visible menu windows; any thread may ask, since nothing shared is touched. */
static DWORD q82_count_visible(void)
{
    DWORD count = 0;

    EnumWindows(q82_count_one, (LPARAM) &count);
    return count;
}

static BOOL CALLBACK q82_seen_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q82_seen_count >= Q82_SEEN) {
        return FALSE;
    }
    if (window == q82_a) {
        q82_seen[q82_seen_count] = window;
        q82_seen_menu[q82_seen_count] = 0;
        q82_seen_count++;
    } else if (q82_is_menu_window(window)) {
        q82_seen[q82_seen_count] = window;
        q82_seen_menu[q82_seen_count] = 1;
        q82_seen_count++;
    }
    return TRUE;
}

/* The main thread's view: every menu window front to back, named, and the visible ones. */
static void q82_refresh(void)
{
    DWORD index;
    DWORD slot;

    q82_seen_count = 0;
    EnumWindows(q82_seen_one, 0);
    for (slot = 0; slot < q82_popup_count; slot++) {
        int still = 0;

        for (index = 0; index < q82_seen_count; index++) {
            if (q82_seen_menu[index] && q82_seen[index] == q82_popup_hwnd[slot]) {
                still = 1;
            }
        }
        if (!still) {
            q82_popup_alive[slot] = 0;
        }
    }
    for (index = 0; index < q82_seen_count; index++) {
        if (q82_seen_menu[index] && q82_popup_find(q82_seen[index]) < 0 &&
            q82_popup_count < Q82_POPUPS) {
            q82_popup_hwnd[q82_popup_count] = q82_seen[index];
            q82_popup_alive[q82_popup_count] = 1;
            q82_popup_mute[q82_popup_count] = 0;
            q82_popup_count++;
        }
    }
    q82_visible = 0;
    for (index = 0; index < q82_seen_count; index++) {
        if (q82_seen_menu[index] && IsWindowVisible(q82_seen[index])) {
            q82_visible_list[q82_visible] = q82_seen[index];
            q82_visible++;
        }
    }
}

/* Level 1 is the visible menu window furthest back. */
static HWND q82_level_window(DWORD level)
{
    if (level < 1 || level > q82_visible) {
        return NULL;
    }
    return q82_visible_list[q82_visible - level];
}

/* MN_GETHMENU, bounded in time for a window of another thread. */
static int q82_ask_menu(HWND window, DWORD *answer)
{
    *answer = 0;
    if (q82_smto != NULL) {
        return q82_smto(window, Q82_MN_GETHMENU, 0, 0, SMTO_ABORTIFHUNG, 250, answer) != 0;
    }
    if (GetWindowThreadProcessId(window, NULL) == GetCurrentThreadId()) {
        *answer = (DWORD) SendMessageA(window, Q82_MN_GETHMENU, 0, 0);
        return 1;
    }
    return 0;
}

static void q82_lv_lines(const char *tag, HWND window, DWORD rank)
{
    RECT rect;
    DWORD style = (DWORD) GetWindowLongA(window, GWL_STYLE);
    DWORD ex = (DWORD) GetWindowLongA(window, GWL_EXSTYLE);
    DWORD class_style = (DWORD) GetClassLongA(window, GCL_STYLE);
    HWND owner = GetWindow(window, GW_OWNER);
    const char *relation = q82_thread_of(window);
    int visible = IsWindowVisible(window) != 0;
    DWORD answer;
    int asked = -1;
    int slot = q82_popup_find(window);

    probe_zero(&rect, sizeof(rect));
    GetWindowRect(window, &rect);
    /*
     * Only a showing menu window holds a menu to answer with: a hidden one is
     * not asked, nor one that once failed to answer, since each try may cost
     * the whole timeout.
     */
    if (visible && (slot < 0 || !q82_popup_mute[slot])) {
        asked = q82_ask_menu(window, &answer);
        if (!asked && slot >= 0) {
            q82_popup_mute[slot] = 1;
        }
    }
    probe_start("lv");
    probe_str("f", tag);
    probe_str("w", q82_wname(window));
    probe_u32("z", rank);
    probe_u32("v", (DWORD) visible);
    probe_rect("rc", &rect);
    if (asked < 0) {
        probe_str("hm", visible ? "mute" : "-");
    } else {
        probe_str("hm", asked ? q82_menu_name((HMENU) answer) : "fail");
    }
    probe_end();
    probe_start("lv2");
    probe_str("f", tag);
    probe_str("w", q82_wname(window));
    probe_hex("st", style);
    probe_hex("ex", ex);
    probe_str("own", q82_wname(owner));
    probe_str("th", relation);
    probe_hex("cs", class_style);
    probe_end();
}

static void q82_items(const char *tag, int index)
{
    HMENU menu = q82_menus[index];
    int count = GetMenuItemCount(menu);
    int item;

    if (q82_dumped & (1UL << index)) {
        long lit = -1;

        for (item = 0; item < count && item < Q82_ITEMS_MAX; item++) {
            if (GetMenuState(menu, (UINT) item, MF_BYPOSITION) & MF_HILITE) {
                lit = item;
                break;
            }
        }
        probe_start("hl");
        probe_str("f", tag);
        probe_str("m", q82_menu_names[index]);
        probe_s32("i", lit);
        probe_end();
        return;
    }
    q82_dumped |= 1UL << index;
    probe_start("im");
    probe_str("f", tag);
    probe_str("m", q82_menu_names[index]);
    probe_s32("n", (long) count);
    probe_end();
    if (q82_item_rect == NULL) {
        q82_missing("ir", "GetMenuItemRect");
        return;
    }
    for (item = 0; item < count && item < Q82_ITEMS_MAX; item++) {
        RECT rect;
        BOOL result;
        long hit = -2;
        UINT state;

        probe_zero(&rect, sizeof(rect));
        result = q82_item_rect(q82_a, menu, (UINT) item, &rect);
        if (result && q82_from_point != NULL) {
            POINT point;

            point.x = (rect.left + rect.right) / 2;
            point.y = (rect.top + rect.bottom) / 2;
            hit = (long) q82_from_point(q82_a, menu, point);
        }
        state = GetMenuState(menu, (UINT) item, MF_BYPOSITION);
        probe_start("ir");
        probe_str("f", tag);
        probe_str("m", q82_menu_names[index]);
        probe_s32("i", (long) item);
        probe_u32("r", (DWORD) result);
        probe_rect("rc", &rect);
        probe_s32("hit", hit);
        probe_hex("st", state);
        probe_end();
    }
}

/* Every menu window, front to back, then the items of up to three menus. */
static void q82_dump(const char *tag, const BYTE *menus)
{
    DWORD index;
    long rank_a = -1;
    DWORD count = 0;

    q82_refresh();
    for (index = 0; index < q82_seen_count; index++) {
        if (q82_seen_menu[index]) {
            count++;
        } else {
            rank_a = (long) index;
        }
    }
    probe_start("lvh");
    probe_str("f", tag);
    probe_u32("n", count);
    probe_u32("v", q82_visible);
    probe_s32("za", rank_a);
    probe_end();
    for (index = 0; index < q82_seen_count; index++) {
        if (q82_seen_menu[index]) {
            q82_lv_lines(tag, q82_seen[index], index);
        }
    }
    for (index = 0; menus != NULL && index < 3; index++) {
        if (menus[index] != 0) {
            q82_items(tag, menus[index]);
        }
    }
}

static void q82_dump_none(const char *tag)
{
    q82_dump(tag, NULL);
}

/* ---- pixels: CRCs of the menu windows, then the whole screen into SHOTS ---------------- */

static int q82_capture(void)
{
    HDC screen = GetDC(NULL);
    BITMAPINFO info;
    void *bits = NULL;

    if (q82_section == NULL) {
        q82_width = GetSystemMetrics(SM_CXSCREEN);
        q82_height = GetSystemMetrics(SM_CYSCREEN);
        q82_stride = ((DWORD) q82_width * 3 + 3) & ~3UL;
        probe_zero(&info, sizeof(info));
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = q82_width;
        info.bmiHeader.biHeight = q82_height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 24;
        info.bmiHeader.biCompression = BI_RGB;
        q82_section = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
        q82_memory = CreateCompatibleDC(screen);
        q82_bits = (BYTE *) bits;
        if (q82_section != NULL && q82_memory != NULL) {
            SelectObject(q82_memory, q82_section);
        }
    }
    if (q82_section == NULL || q82_memory == NULL || q82_bits == NULL) {
        ReleaseDC(NULL, screen);
        return 0;
    }
    BitBlt(q82_memory, 0, 0, (int) q82_width, (int) q82_height, screen, 0, 0, SRCCOPY);
    GdiFlush();
    ReleaseDC(NULL, screen);
    return 1;
}

/* Rows top to bottom, each pixel as B,G,R, as PROBESH counts a window. */
static DWORD q82_crc_rect(const RECT *area)
{
    RECT rect;
    DWORD crc = 0;
    long y;

    rect.left = area->left < 0 ? 0 : area->left;
    rect.top = area->top < 0 ? 0 : area->top;
    rect.right = area->right > q82_width ? q82_width : area->right;
    rect.bottom = area->bottom > q82_height ? q82_height : area->bottom;
    for (y = rect.top; y < rect.bottom && rect.right > rect.left; y++) {
        const BYTE *row =
            q82_bits + (DWORD) (q82_height - 1 - y) * q82_stride + (DWORD) rect.left * 3;

        crc = probe_crc32(crc, row, (DWORD) (rect.right - rect.left) * 3);
    }
    return crc;
}

static void q82_shoot(DWORD index)
{
    const char *name = q82_shot_names[index];
    DWORD level;

    q82_refresh();
    if (q82_capture()) {
        for (level = 1; level <= q82_visible; level++) {
            HWND window = q82_level_window(level);
            RECT rect;

            probe_zero(&rect, sizeof(rect));
            GetWindowRect(window, &rect);
            probe_start("pc");
            probe_str("f", name);
            probe_u32("l", level);
            probe_str("w", q82_wname(window));
            probe_rect("rc", &rect);
            probe_hex("crc", q82_crc_rect(&rect));
            probe_end();
        }
    }
    probe_shot(name, 0);
}

static void q82_release_capture(void)
{
    if (q82_memory != NULL) {
        DeleteDC(q82_memory);
        q82_memory = NULL;
    }
    if (q82_section != NULL) {
        DeleteObject(q82_section);
        q82_section = NULL;
    }
}

/* ---- input ----------------------------------------------------------------------------- */

static void q82_centre(const RECT *rect, POINT *point)
{
    point->x = (rect->left + rect->right) / 2;
    point->y = (rect->top + rect->bottom) / 2;
}

static int q82_inside(const RECT *inner, const RECT *outer)
{
    return inner->left >= outer->left && inner->top >= outer->top &&
           inner->right <= outer->right && inner->bottom <= outer->bottom &&
           inner->right > inner->left && inner->bottom > inner->top;
}

/*
 * Where an item is. GetMenuItemRect first, held to the window it should lie
 * in; without it, a bar item is aimed at as Q20MENU aimed at its first, and a
 * popup's items are taken as equal rows inside the window of their level.
 */
static int q82_item_point(int index, int item, DWORD level, POINT *point)
{
    HMENU menu = q82_menus[index];
    RECT rect;
    RECT frame;
    HWND window;
    int count;
    long row;

    probe_zero(&frame, sizeof(frame));
    q82_refresh();
    window = index == M_BAR ? q82_a : q82_level_window(level);
    if (window != NULL) {
        GetWindowRect(window, &frame);
    }
    probe_zero(&rect, sizeof(rect));
    if (q82_item_rect != NULL && q82_item_rect(q82_a, menu, (UINT) item, &rect) &&
        q82_inside(&rect, &frame)) {
        q82_centre(&rect, point);
        return 1;
    }
    if (index == M_BAR) {
        GetWindowRect(q82_a, &rect);
        point->x = rect.left + 16 + 40 * item;
        point->y = rect.top + 31;
        return 1;
    }
    count = GetMenuItemCount(menu);
    if (window == NULL || count <= 0) {
        return 0;
    }
    row = (frame.bottom - frame.top - 6) / count;
    point->x = (frame.left + frame.right) / 2;
    point->y = frame.top + 3 + row * item + row / 2;
    return 1;
}

/* A click only where this process's window or a menu window is. */
static int q82_click_at(long x, long y)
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
        ok = pid == GetCurrentProcessId() || q82_is_menu_window(window);
    }
    if (!ok || !probe_in_front()) {
        probe_start("inmiss");
        probe_point("pt", x, y);
        probe_str("w", q82_wname(window));
        probe_end();
        return 0;
    }
    probe_in_click_any(x, y);
    return 1;
}

static void q82_click_item(int index, int item, DWORD level)
{
    POINT point;

    if (!q82_item_point(index, item, level, &point)) {
        q82_missing("click", q82_menu_names[index]);
        return;
    }
    q82_click_at(point.x, point.y);
}

static void q82_move_item(int index, int item, DWORD level)
{
    POINT point;

    if (!q82_item_point(index, item, level, &point)) {
        q82_missing("move", q82_menu_names[index]);
        return;
    }
    probe_in_move(point.x, point.y);
}

/* A point of a's client, clear of every menu this probe opens. */
static void q82_out_point(POINT *point)
{
    RECT rect;

    GetClientRect(q82_a, &rect);
    point->x = rect.right - 20;
    point->y = rect.bottom - 20;
    ClientToScreen(q82_a, point);
}

/* ---- the hover thread (Q82MDRW) ------------------------------------------------------------ */

static long q82_since(DWORD tick, DWORD start)
{
    return (long) (tick - start) >= 0 ? (long) (tick - start) : -1;
}

/* Until exactly @p levels menu windows show, or @p ms pass: the time, or -1. */
static long q82_hv_wait(DWORD levels, DWORD start, DWORD ms)
{
    for (;;) {
        if (q82_count_visible() == levels) {
            return (long) (GetTickCount() - start);
        }
        if (GetTickCount() - start >= ms || q82_hv_quit) {
            return -1;
        }
        Sleep(Q82_POLL_MS);
    }
}

static int q82_hv_move(const POINT *point)
{
    if (q82_hv_quit || !probe_in_front()) {
        q82_hv_misses++;
        return 0;
    }
    probe_in_move(point->x, point->y);
    return 1;
}

static void q82_hv_open_sample(Q82Hover *sample, const POINT *target, DWORD levels)
{
    DWORD selects = q82_selects;
    DWORD inits = q82_inits;
    DWORD start = GetTickCount();

    sample->sel = -2;
    sample->init = -2;
    sample->vis = -2;
    if (!q82_hv_move(target)) {
        return;
    }
    sample->vis = q82_hv_wait(levels, start, Q82_HOVER_WAIT_MS);
    sample->sel = q82_selects != selects ? q82_since(q82_select_tick, start) : -1;
    sample->init = q82_inits != inits ? q82_since(q82_init_tick, start) : -1;
}

/*
 * Moves the pointer while the first thread waits in the menu loop: onto Open
 * and off it to New twice, timing each open and close; onto Open for less
 * than any delay and on to Save; onto Open again, then onto More in the
 * level it opens; then a click on a's client ends the loop. It writes no
 * line: the first thread prints what it left.
 */
static DWORD WINAPI q82_hover_thread(LPVOID parameter)
{
    DWORD round;
    DWORD start;
    DWORD most = 0;

    (void) parameter;
    if (WaitForSingleObject(q82_hv_event, 8000) != WAIT_OBJECT_0) {
        q82_hv_stop = "go";
        q82_hv_done = 1;
        return 0;
    }
    if (!q82_hv_move(&q82_hv_file[0])) {
        q82_hv_stop = "front";
        q82_hv_done = 1;
        return 0;
    }
    Sleep(Q82_HOVER_REST_MS);
    for (round = 0; round < 2; round++) {
        q82_hv_open_sample(&q82_hv_opens[round], &q82_hv_file[1], 2);
        Sleep(Q82_HOVER_REST_MS);
        start = GetTickCount();
        q82_hv_closes[round] =
            q82_hv_move(&q82_hv_file[0]) ? q82_hv_wait(1, start, Q82_HOVER_WAIT_MS) : -2;
        Sleep(Q82_HOVER_REST_MS);
    }
    q82_hv_move(&q82_hv_file[1]);
    Sleep(Q82_HOVER_BRIEF_MS);
    q82_hv_move(&q82_hv_file[2]);
    start = GetTickCount();
    while (GetTickCount() - start < Q82_HOVER_WATCH_MS && !q82_hv_quit) {
        DWORD count = q82_count_visible();

        if (count > most) {
            most = count;
        }
        Sleep(Q82_POLL_MS);
    }
    q82_hv_cancel_max = most;
    Sleep(Q82_HOVER_REST_MS);
    q82_hv_open_sample(&q82_hv_opens[2], &q82_hv_file[1], 2);
    start = GetTickCount();
    while (!q82_hv_open_ready && GetTickCount() - start < 1500 && !q82_hv_quit) {
        Sleep(Q82_POLL_MS);
    }
    Sleep(Q82_HOVER_REST_MS);
    if (q82_hv_open_ready) {
        q82_hv_open_sample(&q82_hv_deep, &q82_hv_open[1], 3);
    } else {
        q82_hv_stop = "centres";
    }
    Sleep(Q82_HOVER_REST_MS);
    if (!q82_hv_quit && probe_in_front()) {
        probe_in_click_any(q82_hv_out.x, q82_hv_out.y);
    } else {
        q82_hv_misses++;
    }
    q82_hv_done = 1;
    return 0;
}

/* The first thread's part, at an idle: level 1's points, then the go. */
static void q82_hv_go(void)
{
    DWORD item;

    for (item = 0; item < 4; item++) {
        if (!q82_item_point(M_FILE, (int) item, 1, &q82_hv_file[item])) {
            q82_hv_stop = "points";
        }
    }
    q82_out_point(&q82_hv_out);
    SetEvent(q82_hv_event);
}

static void q82_hv_centres(void)
{
    DWORD item;

    for (item = 0; item < 6; item++) {
        q82_item_point(M_OPEN, (int) item, 2, &q82_hv_open[item]);
    }
    q82_hv_open_ready = 1;
}

/* ---- the script, run at each idle ---------------------------------------------------------- */

static void q82_make_tag(void)
{
    DWORD length = 0;

    q82_dumps++;
    length = q82_cat(q82_tag, length, sizeof(q82_tag), q82_phase_name);
    length = q82_cat(q82_tag, length, sizeof(q82_tag), ".");
    q82_cat_u32(q82_tag, length, sizeof(q82_tag), q82_dumps);
}

static void q82_escape_all(void)
{
    DWORD round;

    for (round = 0; round < 4; round++) {
        probe_in_key(VK_ESCAPE);
    }
}

static void q82_abort(const char *why)
{
    probe_start("stuck");
    probe_str("f", q82_phase_name);
    probe_u32("s", q82_step);
    probe_u32("op", q82_script != NULL ? q82_script[q82_step].op : 0);
    probe_u32("lv", q82_count_visible());
    probe_str("why", why);
    probe_end();
    q82_aborted = 1;
    q82_abort_tick = GetTickCount();
    q82_abort_rounds = 1;
    q82_escape_all();
}

static void q82_next(void)
{
    q82_step++;
    q82_step_since = GetTickCount();
}

static void q82_poll_arm(void)
{
    if (q82_poll_on && !q82_poll_armed && q82_a != NULL) {
        SetTimer(q82_a, Q82_POLL_TIMER, Q82_POLL_TICK_MS, NULL);
        q82_poll_armed = 1;
    }
}

static void q82_poll_disarm(void)
{
    if (q82_poll_armed) {
        KillTimer(q82_a, Q82_POLL_TIMER);
        q82_poll_armed = 0;
    }
}

static void q82_drive(void)
{
    for (;;) {
        const Q82Step *step;

        /* Only inside a loop: a poll timer that comes due after one ended does nothing. */
        if (q82_script == NULL || q82_exits >= q82_enters) {
            return;
        }
        if (q82_aborted) {
            /* A loop that outlives its Escapes gets more, a few times. */
            if (GetTickCount() - q82_abort_tick >= Q82_REPEAT_MS && q82_abort_rounds < 4) {
                q82_abort_tick = GetTickCount();
                q82_abort_rounds++;
                q82_escape_all();
            }
            return;
        }
        step = &q82_script[q82_step];
        if (GetTickCount() - q82_step_since > q82_step_ms) {
            q82_abort(step->op == Q82_OP_END ? "end" : "time");
            return;
        }
        switch (step->op) {
            case Q82_OP_END:
                q82_poll_arm();
                return;

            case Q82_OP_WAIT:
                if (q82_count_visible() != step->a) {
                    q82_poll_arm();
                    return;
                }
                q82_next();
                break;

            case Q82_OP_DUMP:
                q82_make_tag();
                q82_dump(q82_tag, &step->a);
                q82_next();
                break;

            case Q82_OP_SHOT:
                q82_shoot(step->a);
                q82_next();
                break;

            case Q82_OP_KEY:
                q82_next();
                probe_in_key(step->a);
                return;

            case Q82_OP_CLICK:
                q82_next();
                q82_click_item(step->a, step->b, step->c);
                return;

            case Q82_OP_MOVE:
                q82_next();
                if (probe_in_front()) {
                    q82_move_item(step->a, step->b, step->c);
                }
                return;

            case Q82_OP_OUT: {
                POINT point;

                q82_next();
                q82_out_point(&point);
                q82_click_at(point.x, point.y);
                return;
            }

            case Q82_OP_GO:
                q82_hv_go();
                q82_next();
                break;

            case Q82_OP_CENTRES:
                if (q82_count_visible() < 2) {
                    q82_poll_arm();
                    return;
                }
                q82_hv_centres();
                q82_next();
                break;

            default:
                q82_abort("op");
                return;
        }
    }
}

/* ---- the window procedure ----------------------------------------------------------------- */

static void q82_measure_line(const char *tag, const MEASUREITEMSTRUCT *item)
{
    int index = q82_menu_index((HMENU) item->itemID);

    probe_start(tag);
    probe_u32("t", item->CtlType);
    probe_u32("cid", item->CtlID);
    if (index > 0) {
        probe_str("item", q82_menu_names[index]);
    } else {
        probe_u32("item", item->itemID);
    }
    probe_u32("w", item->itemWidth);
    probe_u32("h", item->itemHeight);
    probe_hex("d", item->itemData);
    probe_end();
}

static void q82_draw_line(const DRAWITEMSTRUCT *item)
{
    int index = q82_menu_index((HMENU) item->itemID);

    probe_start("odi");
    probe_str("m", q82_menu_name((HMENU) item->hwndItem));
    if (index > 0) {
        probe_str("item", q82_menu_names[index]);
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

/* Sizes by item data: each owner-drawn item its own height. */
static void q82_measure(MEASUREITEMSTRUCT *item)
{
    DWORD step = item->itemData & 0xF;

    item->itemWidth = 48 + step * 6;
    item->itemHeight = 12 + step * 5;
}

/* No text, so the CRC holds only the system's frame and arrow and these boxes. */
static void q82_draw(const DRAWITEMSTRUCT *item)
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

static void q82_trace(char kind, HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
        case WM_INITMENU:
        case WM_INITMENUPOPUP:
            probe_trace(kind, window, message, q82_menu_token((HMENU) wparam), lparam);
            break;

        case WM_MENUSELECT:
        case WM_MENUCHAR:
            probe_trace(kind, window, message, wparam, q82_menu_token((HMENU) lparam));
            break;

        case WM_ENTERIDLE:
            q82_refresh();
            probe_trace(kind, window, message, wparam, q82_window_token((HWND) lparam));
            break;

        case Q82_WM_NEXTMENU:
            probe_trace(kind, window, message, wparam, lparam != 0);
            if (lparam != 0) {
                const Q82NextMenu *next = (const Q82NextMenu *) lparam;

                probe_start("nxm");
                probe_str("in", q82_menu_name(next->in));
                probe_str("nx", q82_menu_name(next->next));
                probe_str("hw", q82_wname(next->window));
                probe_end();
            }
            break;

        case WM_MEASUREITEM:
            probe_trace(kind, window, message, wparam, lparam != 0);
            if (lparam != 0) {
                q82_measure_line("omi", (const MEASUREITEMSTRUCT *) lparam);
            }
            break;

        case WM_DRAWITEM:
            probe_trace(kind, window, message, wparam, lparam != 0);
            if (lparam != 0) {
                q82_draw_line((const DRAWITEMSTRUCT *) lparam);
            }
            break;

        default:
            probe_trace_x(kind, window, message, wparam, lparam);
            break;
    }
}

/* WM_MENUCHAR in kchar: Z ignored, X selects item 1, W closes, Q runs item 0. */
static LRESULT q82_menuchar(WPARAM wparam)
{
    switch (LOWORD(wparam) | 0x20) {
        case 'z':
            return 0;
        case 'x':
            return MAKELONG(1, Q82_MNC_SELECT);
        case 'w':
            return MAKELONG(0, Q82_MNC_CLOSE);
        case 'q':
            return MAKELONG(0, Q82_MNC_EXECUTE);
        default:
            return -1;
    }
}

static LRESULT q82_answer(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
        case WM_ENTERIDLE:
            if (wparam == MSGF_MENU) {
                q82_drive();
            }
            return 0;

        case WM_TIMER:
            if (wparam == Q82_POLL_TIMER) {
                q82_poll_disarm();
                q82_drive();
                return 0;
            }
            break;

        case WM_MENUCHAR:
            if (q82_menuchar_on) {
                LRESULT answer = q82_menuchar(wparam);

                if (answer != -1) {
                    return answer;
                }
            }
            break;

        case WM_MENUSELECT:
            q82_select_tick = GetTickCount();
            q82_selects++;
            break;

        case WM_INITMENUPOPUP:
            q82_init_tick = GetTickCount();
            q82_inits++;
            break;

        case WM_ENTERMENULOOP:
            q82_enters++;
            break;

        case WM_EXITMENULOOP:
            q82_exits++;
            q82_exit_tick = GetTickCount();
            break;

        case WM_COMMAND:
            q82_command = LOWORD(wparam);
            q82_commands++;
            return 0;

        case WM_MEASUREITEM:
            if (lparam != 0 && ((MEASUREITEMSTRUCT *) lparam)->CtlType == ODT_MENU) {
                q82_measure((MEASUREITEMSTRUCT *) lparam);
                return TRUE;
            }
            break;

        case WM_DRAWITEM:
            if (lparam != 0 && ((DRAWITEMSTRUCT *) lparam)->CtlType == ODT_MENU) {
                q82_draw((const DRAWITEMSTRUCT *) lparam);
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

static LRESULT CALLBACK q82_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && window == q82_a && message != WM_TIMER &&
                 (message != WM_ENTERIDLE || q82_trace_idle);
    LRESULT result;

    if (message == WM_ENTERIDLE) {
        q82_idles++;
        if (q82_first_idle) {
            q82_first_idle = 0;
            q82_named = lparam != 0 ? 1 : 2;
        }
    }
    if (traced) {
        q82_trace(kind, window, message, wparam, lparam);
    }
    result = q82_answer(window, message, wparam, lparam);
    if (traced) {
        probe_result(message, result);
        if (message == WM_MEASUREITEM && lparam != 0) {
            q82_measure_line("omi2", (const MEASUREITEMSTRUCT *) lparam);
        }
    }
    probe_ms_leave();
    return result;
}

/* ---- phases --------------------------------------------------------------------------------- */

static void q82_phase_begin(const char *name, const Q82Step *script, DWORD step_ms)
{
    probe_phase(name);
    q82_phase_name = name;
    q82_script = script;
    q82_step = 0;
    q82_step_ms = step_ms;
    q82_step_since = GetTickCount();
    q82_phase_start = q82_step_since;
    q82_aborted = 0;
    q82_abort_rounds = 0;
    q82_dumps = 0;
    q82_dumped = 0;
    q82_enters = 0;
    q82_exits = 0;
    q82_idles = 0;
    q82_command = 0;
    q82_commands = 0;
    q82_first_idle = 1;
    q82_named = 0;
}

static void q82_phase_end(void)
{
    DWORD steps = q82_step;

    q82_script = NULL;
    q82_poll_disarm();
    probe_start("end");
    probe_str("f", q82_phase_name);
    probe_u32("s", steps);
    probe_u32("ab", (DWORD) q82_aborted);
    probe_u32("ent", q82_enters);
    probe_u32("ex", q82_exits);
    probe_u32("cmd", q82_command);
    probe_u32("ncmd", q82_commands);
    probe_u32("named", q82_named);
    probe_end();
    probe_start("endt");
    probe_str("f", q82_phase_name);
    probe_u32("idle", q82_idles);
    probe_u32("ms", GetTickCount() - q82_phase_start);
    probe_end();
    q82_make_tag();
    q82_dump_none(q82_tag);
}

/* Until the loop has ended and settled, or never began, or ran too long. */
static void q82_pump_loop(DWORD most)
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
        if (q82_exits > 0 && now - q82_exit_tick >= Q82_SETTLE_MS) {
            return;
        }
        if (q82_enters == 0 && now - start >= Q82_LOOP_START_MS) {
            probe_start("noloop");
            probe_str("f", q82_phase_name);
            probe_end();
            return;
        }
        if (now - start >= most) {
            probe_start("toolong");
            probe_str("f", q82_phase_name);
            probe_end();
            return;
        }
        Sleep(10);
    }
}

/* a in front, and no menu window left showing from before. */
static void q82_ready(void)
{
    probe_quiet++;
    SetForegroundWindow(q82_a);
    q82_pump(100);
    probe_quiet--;
    if (q82_count_visible() != 0) {
        probe_start("left");
        probe_u32("v", q82_count_visible());
        probe_end();
        q82_escape_all();
        q82_pump_quiet(300);
    }
    probe_in_park();
}

#define Q82_OPEN_ALT 0
#define Q82_OPEN_CLICK 1

static void q82_bar_phase(const char *name, const Q82Step *script, int how, BYTE key,
                          DWORD step_ms, DWORD most)
{
    if (q82_too_late(name)) {
        return;
    }
    q82_ready();
    q82_phase_begin(name, script, step_ms);
    probe_in_watch(most - 500);
    if (how == Q82_OPEN_ALT) {
        probe_in_chord(VK_MENU, key);
    } else {
        q82_click_item(M_BAR, key, 0);
    }
    q82_pump_loop(most);
    probe_in_watch_off();
    q82_phase_end();
}

static void q82_track_phase(const char *name, const Q82Step *script, int menu, UINT flags,
                            int x, int y, TPMPARAMS *params)
{
    BOOL result;
    DWORD error;

    if (q82_too_late(name)) {
        return;
    }
    q82_ready();
    q82_phase_begin(name, script, Q82_STEP_MS);
    if (q82_track_ex == NULL) {
        q82_missing("tpm", "TrackPopupMenuEx");
        q82_phase_end();
        return;
    }
    probe_in_watch(Q82_PHASE_MS);
    q82_arm();
    result = q82_track_ex(q82_menus[menu], flags, x, y, q82_a, params);
    error = GetLastError();
    probe_in_watch_off();
    q82_pump(Q82_SETTLE_MS);
    probe_start("tpm");
    probe_str("f", name);
    probe_hex("r", (DWORD) result);
    q82_err("e", error);
    probe_u32("named", q82_named);
    probe_end();
    q82_phase_end();
}

/* ---- the menus and window a --------------------------------------------------------------- */

static HMENU q82_popup_of(int index)
{
    q82_menus[index] = CreatePopupMenu();
    return q82_menus[index];
}

/* File's tree, or TrackPopupMenuEx's with ids 1000 higher. */
static void q82_build_tree(int first, int second, int third, UINT base)
{
    HMENU more = q82_popup_of(third);
    HMENU open = q82_popup_of(second);
    HMENU file = q82_popup_of(first);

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

static void q82_build_menus(void)
{
    static const char *const breaks[9] = {"Alpha", "Bravo", "Charlie", "Delta", "Echo",
                                          "Foxtrot", "Golf",  "Hotel",   "India"};
    HMENU menu;
    char text[16];
    DWORD index;

    q82_build_tree(M_FILE, M_OPEN, M_MORE, 1100);
    q82_build_tree(M_T1, M_T2, M_T3, 2100);
    menu = q82_popup_of(M_EDIT);
    AppendMenuA(menu, MF_STRING, 1200, "&Undo");
    AppendMenuA(menu, MF_STRING, 1201, "Cu&t");
    AppendMenuA(menu, MF_STRING, 1202, "&Copy");
    menu = q82_popup_of(M_DRAW2);
    AppendMenuA(menu, MF_OWNERDRAW, 1310, (LPCSTR) 0xE0);
    AppendMenuA(menu, MF_OWNERDRAW | MF_CHECKED, 1311, (LPCSTR) 0xE1);
    AppendMenuA(menu, MF_STRING, 1312, "&Plain");
    menu = q82_popup_of(M_DRAW);
    AppendMenuA(menu, MF_OWNERDRAW, 1300, (LPCSTR) 0xD0);
    AppendMenuA(menu, MF_OWNERDRAW, 1301, (LPCSTR) 0xD1);
    AppendMenuA(menu, MF_OWNERDRAW | MF_POPUP, (UINT) q82_menus[M_DRAW2], (LPCSTR) 0xD2);
    AppendMenuA(menu, MF_OWNERDRAW | MF_GRAYED | MF_CHECKED, 1303, (LPCSTR) 0xD3);
    menu = q82_popup_of(M_LONG);
    for (index = 0; index < 40; index++) {
        DWORD length = q82_cat(text, 0, sizeof(text), index < 9 ? "Item 0" : "Item ");
        q82_cat_u32(text, length, sizeof(text), index + 1);
        AppendMenuA(menu, MF_STRING, 1400 + index, text);
    }
    menu = q82_popup_of(M_BRK);
    for (index = 0; index < 9; index++) {
        UINT flags = MF_STRING;

        if (index == 3) {
            flags |= MF_MENUBREAK;
        } else if (index == 6) {
            flags |= MF_MENUBARBREAK;
        }
        AppendMenuA(menu, flags, 1500 + index, breaks[index]);
    }
    menu = CreateMenu();
    q82_menus[M_BAR] = menu;
    AppendMenuA(menu, MF_POPUP, (UINT) q82_menus[M_FILE], "&File");
    AppendMenuA(menu, MF_POPUP, (UINT) q82_menus[M_EDIT], "&Edit");
    AppendMenuA(menu, MF_POPUP, (UINT) q82_menus[M_DRAW], "&Draw");
    AppendMenuA(menu, MF_POPUP, (UINT) q82_menus[M_LONG], "&Long");
    AppendMenuA(menu, MF_POPUP, (UINT) q82_menus[M_BRK], "&Breaks");
}

static void q82_register(void)
{
    WNDCLASSA kind;

    probe_zero(&kind, sizeof(kind));
    kind.lpfnWndProc = q82_proc;
    kind.hInstance = q82_instance;
    kind.hCursor = LoadCursorA(NULL, IDC_ARROW);
    kind.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    kind.lpszClassName = Q82_CLASS;
    RegisterClassA(&kind);
    probe_zero(&kind, sizeof(kind));
    kind.lpfnWndProc = DefWindowProcA;
    kind.hInstance = q82_instance;
    kind.hCursor = LoadCursorA(NULL, IDC_ARROW);
    kind.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    kind.lpszClassName = Q82_CLASS_E;
    RegisterClassA(&kind);
}

static void q82_names(void)
{
    DWORD slot;

    for (slot = 0; slot < Q82_POPUPS; slot++) {
        DWORD length = q82_cat(q82_popup_name[slot], 0, sizeof(q82_popup_name[slot]), "p");

        q82_cat_u32(q82_popup_name[slot], length, sizeof(q82_popup_name[slot]), slot);
    }
}

static void q82_tokens(void)
{
    int index;

    for (index = 1; index < Q82_MENUS; index++) {
        if (q82_menus[index] != NULL) {
            probe_start("mtok");
            probe_hex("v", Q82_MENU_TOKEN(index));
            probe_str("n", q82_menu_names[index]);
            probe_end();
        }
    }
}

/* Window a with its bar, in front; its system menu its own. */
static int q82_window_a(void)
{
    static const BYTE bar_only[3] = {M_BAR, 0, 0};

    q82_build_menus();
    probe_quiet++;
    q82_a = CreateWindowExA(0, Q82_CLASS, "Q82", WS_OVERLAPPEDWINDOW, 20, 20, 320, 240, NULL,
                            q82_menus[M_BAR], q82_instance, NULL);
    if (q82_a != NULL) {
        probe_name_window(q82_a, "a");
        q82_menus[M_SYS] = GetSystemMenu(q82_a, FALSE);
        ShowWindow(q82_a, SW_SHOW);
        UpdateWindow(q82_a);
        SetForegroundWindow(q82_a);
        q82_pump(400);
    }
    probe_quiet--;
    probe_check(q82_a != NULL && q82_menus[M_MORE] != NULL && q82_menus[M_BAR] != NULL,
                "created");
    if (q82_a == NULL) {
        return 0;
    }
    q82_tokens();
    q82_phase_name = "start";
    q82_dumped = 0;
    q82_dump("start", bar_only);
    return 1;
}

static void q82_window_a_end(void)
{
    probe_phase("close");
    probe_quiet++;
    if (q82_a != NULL) {
        DestroyWindow(q82_a);
    }
    q82_pump(200);
    probe_quiet--;
    probe_check(q82_a == NULL || !IsWindow(q82_a), "closed");
    /* The bar went with a; the trees TrackPopupMenuEx showed are this probe's to free. */
    DestroyMenu(q82_menus[M_T1]);
}

/* Moved where its bar's menus must turn at the right and bottom edges, and back. */
static void q82_kedge(void)
{
    if (q82_too_late("kedge")) {
        return;
    }
    probe_quiet++;
    SetWindowPos(q82_a, NULL, 500, 380, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    q82_pump(200);
    probe_quiet--;
    q82_bar_phase("kedge", q82_s_kedge, Q82_OPEN_ALT, 'F', Q82_STEP_MS, Q82_PHASE_MS);
    probe_quiet++;
    SetWindowPos(q82_a, NULL, 20, 20, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    q82_pump(200);
    probe_quiet--;
}

typedef struct Q82Case
{
    const char *name;
    UINT flags;
    int x;
    int y;
    int params;
    UINT size;
    RECT exclude;
} Q82Case;

/* Placements, alignments and TPMPARAMS forms; each read at its first idle and escaped. */
static const Q82Case q82_cases[] = {
    {"tc_vnone", Q82_TPM_VERTICAL, 300, 470, 0, 0, {0, 0, 0, 0}},
    {"tc_vex", Q82_TPM_VERTICAL, 300, 470, 1, sizeof(TPMPARAMS), {250, 460, 350, 480}},
    {"tc_hex", 0, 600, 200, 1, sizeof(TPMPARAMS), {560, 180, 640, 220}},
    {"tc_vbot", Q82_TPM_VERTICAL | Q82_TPM_BOTTOMALIGN, 300, 100, 1, sizeof(TPMPARAMS),
     {250, 100, 350, 120}},
    {"tc_cb0", 0, 300, 200, 1, 0, {280, 180, 320, 220}},
    {"tc_cb24", 0, 300, 200, 1, sizeof(TPMPARAMS) + 4, {280, 180, 320, 220}},
    {"tc_vcen", TPM_CENTERALIGN | Q82_TPM_VCENTERALIGN, 320, 240, 0, 0, {0, 0, 0, 0}},
    {"tc_rbtl", TPM_RIGHTALIGN | Q82_TPM_BOTTOMALIGN, 10, 10, 0, 0, {0, 0, 0, 0}},
};

static void q82_track_cases(void)
{
    static TPMPARAMS params;
    DWORD index;

    for (index = 0; index < sizeof(q82_cases) / sizeof(q82_cases[0]); index++) {
        const Q82Case *one = &q82_cases[index];

        params.cbSize = one->size;
        params.rcExclude.left = one->exclude.left;
        params.rcExclude.top = one->exclude.top;
        params.rcExclude.right = one->exclude.right;
        params.rcExclude.bottom = one->exclude.bottom;
        q82_track_phase(one->name, q82_s_tcase, M_T1, one->flags | Q82_TPM_RETURNCMD, one->x,
                        one->y, one->params ? &params : NULL);
    }
}

static void q82_menu_mode(void)
{
    static TPMPARAMS start;

    if (!q82_window_a()) {
        return;
    }
    q82_bar_phase("kbar", q82_s_kbar, Q82_OPEN_ALT, 'F', Q82_STEP_MS, Q82_PHASE_MS);
    q82_bar_phase("kenter", q82_s_kenter, Q82_OPEN_ALT, 'F', Q82_STEP_MS, Q82_PHASE_MS);
    q82_menuchar_on = 1;
    q82_bar_phase("kchar", q82_s_kchar, Q82_OPEN_ALT, 'F', Q82_STEP_MS, Q82_PHASE_MS);
    q82_menuchar_on = 0;
    /* A click or a move may open a level on the menu's own timer: idles are counted only. */
    q82_trace_idle = 0;
    q82_bar_phase("mclick", q82_s_mclick, Q82_OPEN_CLICK, 0, Q82_STEP_MS, Q82_PHASE_MS);
    q82_bar_phase("mhover", q82_s_mhover, Q82_OPEN_CLICK, 0, Q82_STEP_MS, Q82_PHASE_MS);
    q82_trace_idle = 1;
    q82_track_phase("tpm_edge", q82_s_tedge, M_T1, TPM_LEFTALIGN | Q82_TPM_RETURNCMD, 520, 390,
                    NULL);
    /* A Start button's place on a 640x480 screen with a 28-pixel taskbar. */
    start.cbSize = sizeof(start);
    start.rcExclude.left = 2;
    start.rcExclude.top = 454;
    start.rcExclude.right = 56;
    start.rcExclude.bottom = 476;
    q82_track_phase("tpm_start", q82_s_tstart, M_T1,
                    Q82_TPM_VERTICAL | TPM_LEFTALIGN | Q82_TPM_RETURNCMD, 2, 454, &start);
    q82_track_cases();
    q82_kedge();
    q82_window_a_end();
}

/* ---- Q82MDRW ---------------------------------------------------------------------------- */

static void q82_show_delay(void)
{
    HKEY key;
    char text[16];
    DWORD size = sizeof(text);
    DWORD type = 0;
    UINT value = 0xFFFF;
    BOOL got;
    LONG status;

    q82_arm();
    got = SystemParametersInfoA(Q82_SPI_GETMENUSHOWDELAY, 0, &value, 0);
    probe_zero(text, sizeof(text));
    status = RegOpenKeyExA(HKEY_CURRENT_USER, "Control Panel\\Desktop", 0, KEY_READ, &key);
    if (status == ERROR_SUCCESS) {
        status = RegQueryValueExA(key, "MenuShowDelay", NULL, &type, (BYTE *) text, &size);
        RegCloseKey(key);
    }
    probe_start("msd");
    probe_u32("spi", (DWORD) got);
    probe_u32("v", value);
    probe_s32("rs", status);
    probe_str("reg", status == ERROR_SUCCESS ? text : "-");
    probe_end();
}

static void q82_hover_lines(const char *tag, DWORD round, const Q82Hover *sample)
{
    probe_start(tag);
    probe_u32("k", round);
    probe_s32("sel", sample->sel);
    probe_s32("init", sample->init);
    probe_s32("vis", sample->vis);
    probe_s32("t55", q82_t55(sample->init >= 0 ? sample->init : sample->vis));
    probe_end();
}

static void q82_hover_phase(void)
{
    HANDLE thread;
    DWORD id;
    DWORD round;

    if (q82_too_late("hov")) {
        return;
    }
    q82_hv_event = CreateEventA(NULL, TRUE, FALSE, NULL);
    q82_hv_open_ready = 0;
    q82_hv_quit = 0;
    q82_hv_done = 0;
    thread = CreateThread(NULL, 0, q82_hover_thread, NULL, 0, &id);
    /* Nothing of this thread's may run inside the loop while it is timed. */
    q82_trace_idle = 0;
    q82_poll_on = 0;
    q82_bar_phase("hov", q82_s_hov, Q82_OPEN_CLICK, 0, Q82_HOVER_STEP_MS, Q82_HOVER_PHASE_MS);
    q82_poll_on = 1;
    q82_trace_idle = 1;
    q82_hv_quit = 1;
    SetEvent(q82_hv_event);
    if (thread != NULL) {
        WaitForSingleObject(thread, 4000);
        CloseHandle(thread);
    }
    if (q82_hv_event != NULL) {
        CloseHandle(q82_hv_event);
    }
    for (round = 0; round < 3; round++) {
        q82_hover_lines("hov", round, &q82_hv_opens[round]);
    }
    for (round = 0; round < 2; round++) {
        probe_start("hcl");
        probe_u32("k", round);
        probe_s32("vis", q82_hv_closes[round]);
        probe_s32("t55", q82_t55(q82_hv_closes[round]));
        probe_end();
    }
    probe_start("hcn");
    probe_u32("max", q82_hv_cancel_max);
    probe_end();
    q82_hover_lines("hov3", 0, &q82_hv_deep);
    probe_start("hvx");
    probe_str("stop", q82_hv_stop);
    probe_u32("miss", q82_hv_misses);
    probe_u32("done", (DWORD) q82_hv_done);
    probe_end();
}

static void q82_draw_mode(void)
{
    if (!q82_window_a()) {
        return;
    }
    q82_show_delay();
    q82_hover_phase();
    q82_bar_phase("odraw", q82_s_odraw, Q82_OPEN_ALT, 'D', Q82_STEP_MS, Q82_PHASE_MS);
    q82_bar_phase("odraw2", q82_s_odraw2, Q82_OPEN_ALT, 'D', Q82_STEP_MS, Q82_PHASE_MS);
    q82_bar_phase("long", q82_s_long, Q82_OPEN_ALT, 'L', Q82_STEP_MS, Q82_PHASE_MS);
    q82_bar_phase("breaks", q82_s_breaks, Q82_OPEN_ALT, 'B', Q82_STEP_MS, Q82_PHASE_MS);
    q82_window_a_end();
}

/* ---- templates in memory ------------------------------------------------------------------ */

#define Q82_TEMPLATE_DWORDS 256

static DWORD q82_template_store[Q82_TEMPLATE_DWORDS];
static DWORD q82_template_length;

static void q82_tpl_begin(void)
{
    probe_zero(q82_template_store, sizeof(q82_template_store));
    q82_template_length = 0;
}

static void q82_tpl_word(DWORD value)
{
    BYTE *bytes = (BYTE *) q82_template_store;

    if (q82_template_length + 2 <= sizeof(q82_template_store)) {
        bytes[q82_template_length] = (BYTE) value;
        bytes[q82_template_length + 1] = (BYTE) (value >> 8);
    }
    q82_template_length += 2;
}

static void q82_tpl_dword(DWORD value)
{
    q82_tpl_word(value & 0xFFFF);
    q82_tpl_word(value >> 16);
}

static void q82_tpl_text(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        q82_tpl_word((BYTE) text[index]);
    }
    q82_tpl_word(0);
}

static void q82_tpl_align(void)
{
    if (q82_template_length & 2) {
        q82_tpl_word(0);
    }
}

/* MENUEX_TEMPLATE_ITEM: type, state, id, resinfo, text, DWORD-aligned, a popup's help id. */
static void q82_tpl_ex(DWORD type, DWORD state, DWORD id, DWORD resinfo, const char *text,
                       DWORD help)
{
    q82_tpl_dword(type);
    q82_tpl_dword(state);
    q82_tpl_dword(id);
    q82_tpl_word(resinfo);
    q82_tpl_text(text);
    q82_tpl_align();
    if (resinfo & Q82_MENUEX_POPUP) {
        q82_tpl_dword(help);
    }
}

/* A bar of File (a popup with help id 1001), Plain, and Help right-justified. */
static void q82_build_menuex(DWORD version)
{
    q82_tpl_begin();
    q82_tpl_word(version);
    q82_tpl_word(4);
    q82_tpl_dword(900);
    q82_tpl_ex(0, 0, 100, Q82_MENUEX_POPUP, "&File", 1001);
    q82_tpl_ex(Q82_MFT_RADIOCHECK, Q82_MFS_CHECKED, 101, 0, "&Radio A", 0);
    q82_tpl_ex(Q82_MFT_RADIOCHECK, 0, 102, 0, "Radio &B", 0);
    q82_tpl_ex(Q82_MFT_SEPARATOR, 0, 0, 0, "", 0);
    q82_tpl_ex(0, Q82_MFS_DEFAULT, 103, 0, "&Default", 0);
    q82_tpl_ex(0, Q82_MFS_GRAYED, 104, 0, "&Grayed", 0);
    q82_tpl_ex(0, Q82_MFS_HILITE, 105, 0, "Hi&lite", 0);
    q82_tpl_ex(Q82_MFT_MENUBREAK, 0, 106, 0, "Brea&k", 0);
    q82_tpl_ex(0, 0, 107, Q82_MENUEX_POPUP | Q82_MENUEX_END, "&Sub", 1007);
    q82_tpl_ex(0, 0, 108, Q82_MENUEX_END, "Sub &One", 0);
    q82_tpl_ex(0, 0, 110, 0, "&Plain", 0);
    q82_tpl_ex(Q82_MFT_RIGHTJUSTIFY, 0, 111, Q82_MENUEX_END, "&Help", 0);
}

/* The 1994 form: an option word, an id unless a popup, the text. */
static void q82_build_v0(void)
{
    q82_tpl_begin();
    q82_tpl_word(0);
    q82_tpl_word(0);
    q82_tpl_word(MF_POPUP);
    q82_tpl_text("&File");
    q82_tpl_word(MF_CHECKED);
    q82_tpl_word(201);
    q82_tpl_text("&Open");
    q82_tpl_word(0);
    q82_tpl_word(0);
    q82_tpl_text("");
    q82_tpl_word(MF_GRAYED | MF_END);
    q82_tpl_word(202);
    q82_tpl_text("E&xit");
    q82_tpl_word(MF_HELP | MF_END);
    q82_tpl_word(203);
    q82_tpl_text("&Help");
}

static HMENU q82_load_template(const char *tag)
{
    HMENU menu = NULL;
    DWORD error;

    q82_arm();
    if (q82_indirect != NULL) {
        menu = q82_indirect(q82_template_store);
    }
    error = GetLastError();
    probe_start("ldi");
    probe_str("f", tag);
    probe_u32("len", q82_template_length);
    probe_set("r", menu);
    q82_err("e", error);
    probe_s32("n", menu != NULL ? (long) GetMenuItemCount(menu) : -2);
    probe_u32("is", (DWORD) (menu != NULL && IsMenu(menu)));
    probe_end();
    return menu;
}

/* ---- GetMenuItemInfoA, field by field ------------------------------------------------------ */

static void q82_fill(MENUITEMINFOA *info)
{
    DWORD *words = (DWORD *) info;
    DWORD index;

    for (index = 0; index < sizeof(*info) / sizeof(DWORD); index++) {
        words[index] = Q82_FILL;
    }
}

static void q82_field(const char *key, DWORD value)
{
    if (value == Q82_FILL) {
        probe_str(key, "-");
    } else {
        probe_hex(key, value);
    }
}

/* A count or length: "-" if the call left it, else decimal. */
static void q82_field_dec(const char *key, DWORD value)
{
    if (value == Q82_FILL) {
        probe_str(key, "-");
    } else {
        probe_u32(key, value);
    }
}

/*
 * An item id. A popup's may be its submenu's handle, which is printed as
 * "=sub", never as a value: Windows 95's menu handles can be as small as the
 * ids.
 */
static void q82_field_id(const char *key, DWORD value, HMENU sub)
{
    if (value == Q82_FILL) {
        probe_str(key, "-");
    } else if (value != 0 && sub != NULL && (DWORD) sub != Q82_FILL && value == (DWORD) sub) {
        probe_str(key, "=sub");
    } else {
        probe_hex(key, value);
    }
}

static void q82_field_menu(const char *key, HMENU menu)
{
    if ((DWORD) menu == Q82_FILL) {
        probe_str(key, "-");
    } else if (menu != NULL && q82_menu_index(menu) < 0) {
        probe_str(key, IsMenu(menu) ? "set" : "bad");
    } else {
        probe_str(key, q82_menu_name(menu));
    }
}

static void q82_field_bitmap(const char *key, HBITMAP bitmap)
{
    if ((DWORD) bitmap == Q82_FILL) {
        probe_str(key, "-");
    } else if (bitmap == NULL) {
        probe_str(key, "null");
    } else if (bitmap == q82_bm_checked) {
        probe_str(key, "bmc");
    } else if (bitmap == q82_bm_unchecked) {
        probe_str(key, "bmu");
    } else {
        probe_str(key, "set");
    }
}

/* MFT_BITMAP's type data is a bitmap: named if it is one of this probe's. */
static void q82_field_bitmap_or(const char *key, DWORD value)
{
    if (value != 0 && (value == (DWORD) q82_bm_checked || value == (DWORD) q82_bm_unchecked)) {
        q82_field_bitmap(key, (HBITMAP) value);
    } else {
        q82_field(key, value);
    }
}

/* One call, two lines; a field still holding the fill prints "-". */
static void q82_gi(const char *tag, HMENU menu, UINT item, BOOL by_position, UINT mask, UINT size,
                   DWORD cch)
{
    MENUITEMINFOA info;
    char text[Q82_TEXT];
    BOOL result = FALSE;
    DWORD error;
    DWORD index;
    HMENU reference = by_position && menu != NULL ? GetSubMenu(menu, (int) item) : NULL;

    for (index = 0; index + 1 < Q82_TEXT; index++) {
        text[index] = '~';
    }
    text[Q82_TEXT - 1] = '\0';
    q82_fill(&info);
    info.cbSize = size;
    info.fMask = mask;
    info.dwTypeData = text;
    info.cch = cch;
    q82_arm();
    if (q82_getinfo != NULL) {
        result = q82_getinfo(menu, item, by_position, &info);
    }
    error = GetLastError();
    probe_start("gi");
    probe_str("f", tag);
    probe_u32("i", item);
    probe_u32("p", (DWORD) by_position);
    probe_hex("k", mask);
    probe_u32("cb", size);
    probe_u32("r", (DWORD) result);
    q82_err("e", error);
    q82_field("t", info.fType);
    q82_field("s", info.fState);
    probe_end();
    probe_start("gi2");
    probe_str("f", tag);
    probe_u32("i", item);
    q82_field_id("id", info.wID, reference != NULL ? reference : info.hSubMenu);
    q82_field_menu("sub", info.hSubMenu);
    q82_field_bitmap("ck", info.hbmpChecked);
    q82_field_bitmap("uk", info.hbmpUnchecked);
    q82_field("d", info.dwItemData);
    if (info.dwTypeData == text) {
        probe_str("tx", text);
    } else {
        q82_field_bitmap_or("tv", (DWORD) info.dwTypeData);
    }
    q82_field_dec("cc", info.cch);
    probe_end();
}

static void q82_gi_all(const char *tag, HMENU menu, UINT item)
{
    q82_gi(tag, menu, item, TRUE, Q82_MIIM_ALL, sizeof(MENUITEMINFOA), Q82_TEXT);
}

/* Each of Windows 95's masks alone, none, all, and two of Windows 98's. */
static void q82_gi_masks(const char *tag, HMENU menu, UINT item)
{
    static const UINT masks[] = {0,
                                 MIIM_STATE,
                                 MIIM_ID,
                                 MIIM_SUBMENU,
                                 MIIM_CHECKMARKS,
                                 MIIM_TYPE,
                                 MIIM_DATA,
                                 Q82_MIIM_STRING,
                                 Q82_MIIM_FTYPE};
    DWORD index;

    for (index = 0; index < sizeof(masks) / sizeof(masks[0]); index++) {
        q82_gi(tag, menu, item, TRUE, masks[index], sizeof(MENUITEMINFOA), Q82_TEXT);
    }
}

/* Count, help id and default item, then every item twice over: Ex and old calls. */
static void q82_walk(const char *tag, HMENU menu, int depth)
{
    int count = GetMenuItemCount(menu);
    int item;
    char sub[24];

    probe_start("gm");
    probe_str("f", tag);
    probe_s32("n", (long) count);
    if (q82_helpget != NULL) {
        probe_u32("h", q82_helpget(menu));
    }
    if (q82_defget != NULL) {
        probe_hex("dp", q82_defget(menu, TRUE, 0));
        probe_hex("dc", q82_defget(menu, FALSE, 0));
    }
    probe_end();
    for (item = 0; item < count && item < 16; item++) {
        HMENU child = GetSubMenu(menu, item);
        char text[Q82_TEXT];
        int length;

        q82_gi_all(tag, menu, (UINT) item);
        probe_zero(text, sizeof(text));
        length = GetMenuStringA(menu, (UINT) item, text, sizeof(text) - 1, MF_BYPOSITION);
        probe_start("gs");
        probe_str("f", tag);
        probe_u32("i", (DWORD) item);
        probe_hex("st", GetMenuState(menu, (UINT) item, MF_BYPOSITION));
        q82_field_id("id", (DWORD) GetMenuItemID(menu, item), child);
        probe_s32("sn", (long) length);
        probe_str("sub", child != NULL ? "set" : "null");
        probe_end();
        if (child != NULL && depth < 2) {
            DWORD at = q82_cat(sub, 0, sizeof(sub), tag);

            at = q82_cat(sub, at, sizeof(sub), ".");
            q82_cat_u32(sub, at, sizeof(sub), (DWORD) item);
            q82_walk(sub, child, depth + 1);
        }
    }
}

/* ---- Q82MEX: the Ex calls --------------------------------------------------------------- */

static void q82_metrics(void)
{
    UINT drop = 0xFFFF;
    UINT delay = 0xFFFF;
    BOOL got_drop;
    BOOL got_delay;

    probe_start("met");
    probe_s32("cym", (long) GetSystemMetrics(SM_CYMENU));
    probe_s32("cxck", (long) GetSystemMetrics(Q82_SM_CXMENUCHECK));
    probe_s32("cyck", (long) GetSystemMetrics(Q82_SM_CYMENUCHECK));
    probe_s32("cxsz", (long) GetSystemMetrics(Q82_SM_CXMENUSIZE));
    probe_s32("cysz", (long) GetSystemMetrics(Q82_SM_CYMENUSIZE));
    probe_s32("drop", (long) GetSystemMetrics(SM_MENUDROPALIGNMENT));
    probe_end();
    got_drop = SystemParametersInfoA(SPI_GETMENUDROPALIGNMENT, 0, &drop, 0);
    got_delay = SystemParametersInfoA(Q82_SPI_GETMENUSHOWDELAY, 0, &delay, 0);
    probe_start("met2");
    if (q82_checksize != NULL) {
        probe_hex("ckd", (DWORD) q82_checksize());
    }
    probe_u32("spid", (DWORD) got_drop);
    probe_u32("vd", drop);
    probe_u32("spis", (DWORD) got_delay);
    probe_u32("vs", delay);
    probe_end();
}

/* The MENUEX bar: walked, then each mask, size, buffer and lookup on chosen items. */
static void q82_menuex_read(HMENU menu)
{
    HMENU file;
    HMENU sub;

    q82_menus[M_X] = menu;
    file = GetSubMenu(menu, 0);
    q82_menus[M_XFILE] = file;
    sub = file != NULL ? GetSubMenu(file, 7) : NULL;
    q82_menus[M_XSUB] = sub;
    q82_walk("x", menu, 0);
    q82_gi_masks("xm.f", menu, 0);
    if (file != NULL) {
        q82_gi_masks("xm.ra", file, 0);
        q82_gi_masks("xm.sep", file, 2);
        q82_gi_masks("xm.sub", file, 7);
    }
    q82_gi_masks("xm.help", menu, 2);
    if (file != NULL) {
        static const UINT sizes[] = {0, 43, 45, 48};
        DWORD index;

        for (index = 0; index < sizeof(sizes) / sizeof(sizes[0]); index++) {
            q82_gi("xm.cb", file, 0, TRUE, Q82_MIIM_ALL, sizes[index], Q82_TEXT);
        }
        q82_gi("xm.cch0", file, 0, TRUE, MIIM_TYPE, sizeof(MENUITEMINFOA), 0);
        q82_gi("xm.cch3", file, 0, TRUE, MIIM_TYPE, sizeof(MENUITEMINFOA), 3);
        q82_gi("xm.cch9", file, 0, TRUE, MIIM_TYPE, sizeof(MENUITEMINFOA), 9);
        q82_gi("xm.cmd", file, 101, FALSE, Q82_MIIM_ALL, sizeof(MENUITEMINFOA), Q82_TEXT);
        q82_gi("xm.cmdp", menu, 107, FALSE, Q82_MIIM_ALL, sizeof(MENUITEMINFOA), Q82_TEXT);
        q82_gi("xm.cmdx", file, 999, FALSE, Q82_MIIM_ALL, sizeof(MENUITEMINFOA), Q82_TEXT);
        q82_gi("xm.pos99", file, 99, TRUE, Q82_MIIM_ALL, sizeof(MENUITEMINFOA), Q82_TEXT);
    }
}

static void q82_menuex_phase(void)
{
    HMENU menu;

    probe_phase("mex");
    q82_build_menuex(1);
    menu = q82_load_template("ex");
    if (menu != NULL) {
        q82_menuex_read(menu);
    }

    probe_phase("v0");
    q82_build_v0();
    menu = q82_load_template("v0");
    if (menu != NULL) {
        q82_menus[M_V0] = menu;
        q82_menus[M_V0FILE] = GetSubMenu(menu, 0);
        q82_walk("v0", menu, 0);
    }
    q82_build_menuex(2);
    menu = q82_load_template("ver2");
    if (menu != NULL) {
        DestroyMenu(menu);
    }
}


static void q82_ins(const char *tag, HMENU menu, UINT item, BOOL by_position, UINT size,
                    UINT mask, UINT type, UINT state, UINT id, HMENU sub, LPSTR data)
{
    MENUITEMINFOA info;
    BOOL result = FALSE;
    DWORD error;

    probe_zero(&info, sizeof(info));
    info.cbSize = size;
    info.fMask = mask;
    info.fType = type;
    info.fState = state;
    info.wID = id;
    info.hSubMenu = sub;
    info.hbmpChecked = q82_bm_checked;
    info.hbmpUnchecked = q82_bm_unchecked;
    info.dwItemData = 0xABCD;
    info.dwTypeData = data;
    info.cch = 0;
    q82_arm();
    if (q82_insert != NULL) {
        result = q82_insert(menu, item, by_position, &info);
    }
    error = GetLastError();
    probe_start("ins");
    probe_str("f", tag);
    probe_u32("r", (DWORD) result);
    q82_err("e", error);
    probe_s32("n", menu != NULL ? (long) GetMenuItemCount(menu) : -2);
    probe_end();
}

static void q82_set(const char *tag, HMENU menu, UINT item, BOOL by_position, UINT size,
                    UINT mask, UINT type, UINT state, UINT id, HMENU sub, LPSTR data)
{
    MENUITEMINFOA info;
    BOOL result = FALSE;
    DWORD error;

    probe_zero(&info, sizeof(info));
    info.cbSize = size;
    info.fMask = mask;
    info.fType = type;
    info.fState = state;
    info.wID = id;
    info.hSubMenu = sub;
    info.dwItemData = 0x5E7D;
    info.dwTypeData = data;
    q82_arm();
    if (q82_setinfo != NULL) {
        result = q82_setinfo(menu, item, by_position, &info);
    }
    error = GetLastError();
    probe_start("set");
    probe_str("f", tag);
    probe_u32("r", (DWORD) result);
    q82_err("e", error);
    probe_s32("n", menu != NULL ? (long) GetMenuItemCount(menu) : -2);
    probe_end();
}

#define Q82_ITEM_SIZE sizeof(MENUITEMINFOA)
#define Q82_TYPE_ID (MIIM_TYPE | MIIM_ID)

static void q82_insert_phase(void)
{
    HMENU menu = q82_popup_of(M_SCR);
    HMENU sub = q82_popup_of(M_SCRSUB);
    HMENU other = q82_popup_of(M_SCRSUB2);
    char one[8];
    char renamed[8];

    probe_phase("ins");
    if (q82_insert == NULL) {
        q82_missing("ins", "InsertMenuItemA");
        return;
    }
    AppendMenuA(sub, MF_STRING, 399, "Inner");
    AppendMenuA(other, MF_STRING, 398, "Other");
    lstrcpyA(one, "One");
    lstrcpyA(renamed, "Changed");
    q82_ins("i.pos0", menu, 0, TRUE, Q82_ITEM_SIZE, Q82_TYPE_ID, 0, 0, 301, NULL, one);
    q82_ins("i.pos99", menu, 99, TRUE, Q82_ITEM_SIZE, Q82_TYPE_ID, 0, 0, 302, NULL, "Far");
    q82_ins("i.cmd", menu, 301, FALSE, Q82_ITEM_SIZE, Q82_TYPE_ID, 0, 0, 303, NULL, "Before");
    q82_ins("i.cmdx", menu, 999, FALSE, Q82_ITEM_SIZE, Q82_TYPE_ID, 0, 0, 304, NULL, "Nowhere");
    q82_ins("i.sub", menu, 99, TRUE, Q82_ITEM_SIZE, Q82_TYPE_ID | MIIM_SUBMENU, 0, 0, 305, sub,
            "Sub");
    q82_ins("i.sep", menu, 99, TRUE, Q82_ITEM_SIZE, Q82_TYPE_ID, Q82_MFT_SEPARATOR, 0, 306, NULL,
            NULL);
    q82_ins("i.bmp", menu, 99, TRUE, Q82_ITEM_SIZE, Q82_TYPE_ID, Q82_MFT_BITMAP, 0, 307, NULL,
            (LPSTR) q82_bm_checked);
    q82_ins("i.od", menu, 99, TRUE, Q82_ITEM_SIZE, Q82_TYPE_ID, Q82_MFT_OWNERDRAW, 0, 308, NULL,
            (LPSTR) 0x1234);
    q82_ins("i.state", menu, 99, TRUE, Q82_ITEM_SIZE, Q82_TYPE_ID | MIIM_STATE, 0,
            Q82_MFS_CHECKED | Q82_MFS_DEFAULT, 309, NULL, "Nine");
    q82_ins("i.data", menu, 99, TRUE, Q82_ITEM_SIZE, Q82_TYPE_ID | MIIM_DATA, 0, 0, 310, NULL,
            "Ten");
    q82_ins("i.marks", menu, 99, TRUE, Q82_ITEM_SIZE, Q82_TYPE_ID | MIIM_CHECKMARKS, 0, 0, 311,
            NULL, "Marks");
    q82_ins("i.radio", menu, 99, TRUE, Q82_ITEM_SIZE, Q82_TYPE_ID | MIIM_STATE,
            Q82_MFT_RADIOCHECK, Q82_MFS_CHECKED, 312, NULL, "Radio");
    q82_ins("i.right", menu, 99, TRUE, Q82_ITEM_SIZE, Q82_TYPE_ID, Q82_MFT_RIGHTJUSTIFY, 0, 313,
            NULL, "Right");
    q82_ins("i.mask0", menu, 99, TRUE, Q82_ITEM_SIZE, 0, 0, 0, 315, NULL, "Mask0");
    q82_ins("i.idonly", menu, 99, TRUE, Q82_ITEM_SIZE, MIIM_ID, 0, 0, 316, NULL, "IdOnly");
    q82_ins("i.cb0", menu, 99, TRUE, 0, Q82_TYPE_ID, 0, 0, 317, NULL, "Size0");
    q82_ins("i.cb48", menu, 99, TRUE, 48, Q82_TYPE_ID, 0, 0, 318, NULL, "Size48");
    q82_ins("i.str98", menu, 99, TRUE, Q82_ITEM_SIZE, MIIM_ID | Q82_MIIM_STRING, 0, 0, 319, NULL,
            "Str98");
    q82_ins("i.nullm", NULL, 0, TRUE, Q82_ITEM_SIZE, Q82_TYPE_ID, 0, 0, 320, NULL, "NoMenu");
    q82_walk("scr", menu, 0);

    probe_phase("set");
    if (q82_setinfo == NULL) {
        q82_missing("set", "SetMenuItemInfoA");
        return;
    }
    q82_set("s.text", menu, 0, TRUE, Q82_ITEM_SIZE, MIIM_TYPE, 0, 0, 0, NULL, renamed);
    q82_set("s.gray", menu, 301, FALSE, Q82_ITEM_SIZE, MIIM_STATE, 0, Q82_MFS_GRAYED, 0, NULL,
            NULL);
    q82_set("s.id", menu, 301, FALSE, Q82_ITEM_SIZE, MIIM_ID, 0, 0, 401, NULL, NULL);
    /* Dropped first, then a submenu no other item holds: none is ever held twice. */
    q82_set("s.dropsub", menu, 305, FALSE, Q82_ITEM_SIZE, MIIM_SUBMENU, 0, 0, 0, NULL, NULL);
    q82_set("s.addsub", menu, 401, FALSE, Q82_ITEM_SIZE, MIIM_SUBMENU, 0, 0, 0, other, NULL);
    q82_set("s.data", menu, 310, FALSE, Q82_ITEM_SIZE, MIIM_DATA, 0, 0, 0, NULL, NULL);
    q82_set("s.radio", menu, 309, FALSE, Q82_ITEM_SIZE, MIIM_TYPE, Q82_MFT_RADIOCHECK, 0, 0, NULL,
            "Nine");
    q82_set("s.pos99", menu, 99, TRUE, Q82_ITEM_SIZE, MIIM_STATE, 0, Q82_MFS_GRAYED, 0, NULL,
            NULL);
    q82_set("s.cmdx", menu, 999, FALSE, Q82_ITEM_SIZE, MIIM_STATE, 0, Q82_MFS_GRAYED, 0, NULL,
            NULL);
    q82_set("s.cb0", menu, 0, TRUE, 0, MIIM_STATE, 0, Q82_MFS_CHECKED, 0, NULL, NULL);
    q82_walk("scr2", menu, 0);
}

static void q82_default_line(const char *tag, HMENU menu)
{
    DWORD error;
    UINT by_position;
    UINT by_command;
    UINT used;
    UINT into;

    q82_arm();
    by_position = q82_defget(menu, TRUE, 0);
    error = GetLastError();
    by_command = q82_defget(menu, FALSE, 0);
    used = q82_defget(menu, TRUE, Q82_GMDI_USEDISABLED);
    into = q82_defget(menu, FALSE, Q82_GMDI_GOINTOPOPUPS);
    probe_start("dfi");
    probe_str("f", tag);
    probe_hex("p", by_position);
    q82_err("e", error);
    probe_hex("c", by_command);
    probe_hex("u", used);
    probe_hex("g", into);
    probe_end();
}

static void q82_default_set(const char *tag, HMENU menu, UINT item, UINT by_position)
{
    BOOL result;
    DWORD error;

    q82_arm();
    result = q82_defset(menu, item, by_position);
    error = GetLastError();
    probe_start("dfs");
    probe_str("f", tag);
    probe_u32("r", (DWORD) result);
    q82_err("e", error);
    probe_end();
    q82_default_line(tag, menu);
}

static void q82_default_phase(void)
{
    HMENU menu = q82_popup_of(M_DEF);
    HMENU sub = q82_popup_of(M_DEFSUB);
    UINT index;

    probe_phase("default");
    if (q82_defget == NULL || q82_defset == NULL) {
        q82_missing("dfi", "GetMenuDefaultItem");
        return;
    }
    AppendMenuA(sub, MF_STRING, 551, "Inner1");
    AppendMenuA(sub, MF_STRING, 552, "Inner2");
    AppendMenuA(menu, MF_STRING, 501, "D1");
    AppendMenuA(menu, MF_STRING, 502, "D2");
    AppendMenuA(menu, MF_STRING | MF_GRAYED, 503, "D3");
    AppendMenuA(menu, MF_STRING, 504, "D4");
    AppendMenuA(menu, MF_POPUP, (UINT) sub, "D5");
    q82_default_line("d.none", menu);
    q82_default_set("d.cmd502", menu, 502, FALSE);
    q82_default_set("d.pos2", menu, 2, TRUE);
    q82_default_set("d.subdef", sub, 1, TRUE);
    q82_default_set("d.pos4", menu, 4, TRUE);
    q82_default_set("d.clear", menu, (UINT) -1, TRUE);
    q82_default_set("d.pos99", menu, 99, TRUE);
    q82_default_set("d.cmdx", menu, 999, FALSE);
    q82_default_set("d.cmd504", menu, 504, FALSE);
    q82_default_set("d.null", NULL, 0, TRUE);
    for (index = 0; index < 5; index++) {
        probe_start("dst");
        probe_u32("i", index);
        probe_hex("st", GetMenuState(menu, index, MF_BYPOSITION));
        probe_end();
    }
}

static void q82_radio_states(const char *tag, HMENU menu)
{
    UINT index;

    for (index = 0; index < 5; index++) {
        MENUITEMINFOA info;

        q82_fill(&info);
        info.cbSize = sizeof(info);
        info.fMask = MIIM_TYPE | MIIM_STATE;
        info.dwTypeData = NULL;
        info.cch = 0;
        if (q82_getinfo == NULL || !q82_getinfo(menu, index, TRUE, &info)) {
            info.fType = Q82_FILL;
            info.fState = Q82_FILL;
        }
        probe_start("rst");
        probe_str("f", tag);
        probe_u32("i", index);
        probe_hex("st", GetMenuState(menu, index, MF_BYPOSITION));
        q82_field("t", info.fType);
        q82_field("s", info.fState);
        probe_end();
    }
}

static void q82_radio_case(const char *tag, HMENU menu, UINT first, UINT last, UINT check,
                           UINT flags)
{
    BOOL result;
    DWORD error;

    q82_arm();
    result = q82_radio(menu, first, last, check, flags);
    error = GetLastError();
    probe_start("rad");
    probe_str("f", tag);
    probe_u32("r", (DWORD) result);
    q82_err("e", error);
    probe_end();
    if (menu != NULL) {
        q82_radio_states(tag, menu);
    }
}

static void q82_radio_phase(void)
{
    HMENU menu = q82_popup_of(M_RAD);
    UINT index;

    probe_phase("radio");
    for (index = 0; index < 5; index++) {
        char text[8];

        lstrcpyA(text, "R0");
        text[1] = (char) ('1' + index);
        AppendMenuA(menu, MF_STRING, 601 + index, text);
    }
    if (q82_radio == NULL) {
        q82_missing("rad", "CheckMenuRadioItem");
        return;
    }
    q82_radio_case("r.pos", menu, 0, 4, 2, MF_BYPOSITION);
    q82_radio_case("r.cmd", menu, 601, 605, 604, MF_BYCOMMAND);
    q82_radio_case("r.out", menu, 0, 2, 4, MF_BYPOSITION);
    q82_radio_case("r.back", menu, 3, 1, 2, MF_BYPOSITION);
    q82_radio_case("r.past", menu, 3, 9, 4, MF_BYPOSITION);
    q82_radio_case("r.null", NULL, 0, 4, 1, MF_BYPOSITION);
}

static void q82_bitmap_phase(void)
{
    HMENU menu = q82_menus[M_RAD];
    BOOL result;
    DWORD error;

    probe_phase("bitmaps");
    if (q82_bitmaps == NULL) {
        q82_missing("bmp", "SetMenuItemBitmaps");
        return;
    }
    q82_arm();
    result = q82_bitmaps(menu, 0, MF_BYPOSITION, q82_bm_unchecked, q82_bm_checked);
    error = GetLastError();
    probe_start("bmp");
    probe_str("f", "set");
    probe_u32("r", (DWORD) result);
    q82_err("e", error);
    probe_end();
    q82_gi("b.set", menu, 0, TRUE, MIIM_CHECKMARKS | MIIM_STATE, Q82_ITEM_SIZE, Q82_TEXT);
    q82_arm();
    result = q82_bitmaps(menu, 602, MF_BYCOMMAND, q82_bm_unchecked, NULL);
    error = GetLastError();
    probe_start("bmp");
    probe_str("f", "half");
    probe_u32("r", (DWORD) result);
    q82_err("e", error);
    probe_end();
    q82_gi("b.half", menu, 1, TRUE, MIIM_CHECKMARKS, Q82_ITEM_SIZE, Q82_TEXT);
    q82_arm();
    result = q82_bitmaps(menu, 0, MF_BYPOSITION, NULL, NULL);
    error = GetLastError();
    probe_start("bmp");
    probe_str("f", "clear");
    probe_u32("r", (DWORD) result);
    q82_err("e", error);
    probe_end();
    q82_gi("b.clear", menu, 0, TRUE, MIIM_CHECKMARKS, Q82_ITEM_SIZE, Q82_TEXT);
    q82_arm();
    result = q82_bitmaps(menu, 99, MF_BYPOSITION, q82_bm_unchecked, q82_bm_checked);
    error = GetLastError();
    probe_start("bmp");
    probe_str("f", "pos99");
    probe_u32("r", (DWORD) result);
    q82_err("e", error);
    probe_end();
}

static void q82_help_case(const char *tag, HMENU menu, int set, DWORD id)
{
    BOOL result = TRUE;
    DWORD error = Q82_SENTINEL;
    DWORD answer;
    DWORD answer_error;

    if (set) {
        q82_arm();
        result = q82_helpset(menu, id);
        error = GetLastError();
    }
    q82_arm();
    answer = q82_helpget(menu);
    answer_error = GetLastError();
    probe_start("hlp");
    probe_str("f", tag);
    probe_u32("set", (DWORD) set);
    probe_u32("r", (DWORD) result);
    q82_err("e", error);
    probe_u32("h", answer);
    q82_err("he", answer_error);
    probe_end();
}

static void q82_help_phase(void)
{
    probe_phase("help");
    if (q82_helpget == NULL || q82_helpset == NULL) {
        q82_missing("hlp", "GetMenuContextHelpId");
        return;
    }
    q82_help_case("h.x", q82_menus[M_X], 0, 0);
    q82_help_case("h.xfile", q82_menus[M_XFILE], 0, 0);
    q82_help_case("h.xsub", q82_menus[M_XSUB], 0, 0);
    q82_help_case("h.rad", q82_menus[M_RAD], 0, 0);
    q82_help_case("h.radset", q82_menus[M_RAD], 1, 4321);
    q82_help_case("h.null", NULL, 1, 77);
}

/* Window e: the MENUEX bar with a second row; its items' places and highlights. */
static void q82_bar_e_phase(void)
{
    HMENU bar = q82_menus[M_X];
    int count;
    int item;
    BOOL result;
    DWORD error;

    probe_phase("bar_e");
    if (bar == NULL) {
        return;
    }
    AppendMenuA(bar, MF_STRING | MF_MENUBREAK, 120, "&Second row");
    q82_e = CreateWindowExA(0, Q82_CLASS_E, "Q82E", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 60, 420,
                            200, NULL, bar, q82_instance, NULL);
    if (q82_e == NULL) {
        q82_missing("bar_e", "window");
        return;
    }
    SetForegroundWindow(q82_e);
    q82_pump(300);
    count = GetMenuItemCount(bar);
    for (item = 0; item <= count; item++) {
        RECT rect;
        long hit = -2;

        probe_zero(&rect, sizeof(rect));
        result = FALSE;
        q82_arm();
        if (q82_item_rect != NULL) {
            result = q82_item_rect(q82_e, bar, (UINT) item, &rect);
        }
        error = GetLastError();
        if (result && q82_from_point != NULL) {
            POINT point;

            q82_centre(&rect, &point);
            hit = (long) q82_from_point(q82_e, bar, point);
        }
        probe_start("rct");
        probe_str("f", "e");
        probe_s32("i", (long) item);
        probe_u32("r", (DWORD) result);
        q82_err("e", error);
        probe_rect("rc", &rect);
        probe_s32("hit", hit);
        probe_end();
    }
    if (q82_item_rect != NULL) {
        RECT rect;

        probe_zero(&rect, sizeof(rect));
        q82_arm();
        result = q82_item_rect(NULL, bar, 0, &rect);
        error = GetLastError();
        probe_start("rct");
        probe_str("f", "nowin");
        probe_u32("r", (DWORD) result);
        q82_err("e", error);
        probe_rect("rc", &rect);
        probe_end();
        probe_zero(&rect, sizeof(rect));
        q82_arm();
        result = q82_item_rect(q82_e, q82_menus[M_XFILE], 0, &rect);
        error = GetLastError();
        probe_start("rct");
        probe_str("f", "closed");
        probe_u32("r", (DWORD) result);
        q82_err("e", error);
        probe_rect("rc", &rect);
        probe_end();
    }
    if (q82_from_point != NULL) {
        POINT point;
        long hit;

        point.x = 5;
        point.y = 470;
        q82_arm();
        hit = (long) q82_from_point(q82_e, bar, point);
        error = GetLastError();
        probe_start("mfp");
        probe_str("f", "outside");
        probe_s32("r", hit);
        q82_err("e", error);
        probe_end();
        point.x = 100;
        point.y = 100;
        q82_arm();
        hit = (long) q82_from_point(q82_e, q82_menus[M_XFILE], point);
        error = GetLastError();
        probe_start("mfp");
        probe_str("f", "closed");
        probe_s32("r", hit);
        q82_err("e", error);
        probe_end();
    }
    if (q82_hilite != NULL) {
        static const UINT flags[] = {MF_BYPOSITION | MF_HILITE, MF_BYPOSITION | MF_UNHILITE,
                                     MF_BYCOMMAND | MF_HILITE, MF_BYPOSITION | MF_HILITE};
        static const UINT items[] = {0, 0, 110, 99};
        static const char *const tags[] = {"h.pos", "h.unpos", "h.cmd", "h.pos99"};
        DWORD index;

        for (index = 0; index < 4; index++) {
            q82_arm();
            result = q82_hilite(q82_e, bar, items[index], flags[index]);
            error = GetLastError();
            probe_start("hil");
            probe_str("f", tags[index]);
            probe_u32("r", (DWORD) result);
            q82_err("e", error);
            probe_hex("s0", GetMenuState(bar, 0, MF_BYPOSITION));
            probe_hex("s1", GetMenuState(bar, 1, MF_BYPOSITION));
            probe_end();
        }
        q82_arm();
        result = q82_hilite(q82_e, q82_menus[M_RAD], 0, MF_BYPOSITION | MF_HILITE);
        error = GetLastError();
        probe_start("hil");
        probe_str("f", "h.notbar");
        probe_u32("r", (DWORD) result);
        q82_err("e", error);
        probe_hex("s0", GetMenuState(q82_menus[M_RAD], 0, MF_BYPOSITION));
        probe_end();
        q82_arm();
        result = q82_hilite(NULL, bar, 1, MF_BYPOSITION | MF_HILITE);
        error = GetLastError();
        probe_start("hil");
        probe_str("f", "h.nowin");
        probe_u32("r", (DWORD) result);
        q82_err("e", error);
        probe_hex("s1", GetMenuState(bar, 1, MF_BYPOSITION));
        probe_end();
        q82_hilite(q82_e, bar, 1, MF_BYPOSITION | MF_UNHILITE);
        q82_hilite(q82_e, bar, 110, MF_BYCOMMAND | MF_UNHILITE);
    } else {
        q82_missing("hil", "HiliteMenuItem");
    }
    DrawMenuBar(q82_e);
    q82_pump(200);
    probe_shot(q82_shot_names[8], 0);
}

/* ---- REGEDIT's menus, from the file's own resources ----------------------------------------- */

static DWORD q82_get32(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16) | ((DWORD) at[3] << 24);
}

static DWORD q82_get16(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8);
}

typedef struct Q82Image
{
    const BYTE *data;
    DWORD size;
    DWORD sections;
    DWORD table;
    DWORD resources;
} Q82Image;

/* A resource RVA's place in the file, or 0. */
static DWORD q82_rva_offset(const Q82Image *image, DWORD rva)
{
    DWORD index;

    for (index = 0; index < image->sections; index++) {
        const BYTE *section = image->data + image->table + 40 * index;
        DWORD virtual_size = q82_get32(section + 8);
        DWORD address = q82_get32(section + 12);
        DWORD raw_size = q82_get32(section + 16);
        DWORD raw = q82_get32(section + 20);
        DWORD extent = virtual_size > raw_size ? virtual_size : raw_size;

        if (rva >= address && rva < address + extent && rva - address < raw_size) {
            return raw + (rva - address);
        }
    }
    return 0;
}

static int q82_image_open(Q82Image *image, const BYTE *data, DWORD size)
{
    DWORD pe;
    DWORD optional;
    DWORD optional_size;
    DWORD rva;

    image->data = data;
    image->size = size;
    if (size < 0x40 || data[0] != 'M' || data[1] != 'Z') {
        return 0;
    }
    pe = q82_get32(data + 0x3C);
    if (pe + 24 + 96 + 8 * 3 > size || q82_get32(data + pe) != 0x00004550UL) {
        return 0;
    }
    image->sections = q82_get16(data + pe + 6);
    optional_size = q82_get16(data + pe + 20);
    optional = pe + 24;
    image->table = optional + optional_size;
    if (image->table + 40 * image->sections > size) {
        return 0;
    }
    rva = q82_get32(data + optional + 96 + 8 * 2);
    image->resources = q82_rva_offset(image, rva);
    return image->resources != 0;
}

/* The entry with @p id in the directory at @p directory, an offset from the resources' start. */
static DWORD q82_dir_find(const Q82Image *image, DWORD directory, DWORD id, int any)
{
    const BYTE *base = image->data + image->resources;
    DWORD named;
    DWORD ids;
    DWORD index;

    if (image->resources + directory + 16 > image->size) {
        return 0xFFFFFFFFUL;
    }
    named = q82_get16(base + directory + 12);
    ids = q82_get16(base + directory + 14);
    for (index = 0; index < named + ids; index++) {
        DWORD entry = directory + 16 + 8 * index;
        DWORD name;

        if (image->resources + entry + 8 > image->size) {
            return 0xFFFFFFFFUL;
        }
        name = q82_get32(base + entry);
        if (any || (!(name & 0x80000000UL) && name == id)) {
            return q82_get32(base + entry + 4);
        }
    }
    return 0xFFFFFFFFUL;
}

/* RT_MENU @p id, any language: its bytes in the file, or NULL. */
static const BYTE *q82_menu_resource(const Q82Image *image, DWORD id, DWORD *length)
{
    DWORD type = q82_dir_find(image, 0, 4, 0);
    DWORD name;
    DWORD language;
    DWORD offset;
    const BYTE *entry;

    if (type == 0xFFFFFFFFUL || !(type & 0x80000000UL)) {
        return NULL;
    }
    name = q82_dir_find(image, type & 0x7FFFFFFFUL, id, 0);
    if (name == 0xFFFFFFFFUL || !(name & 0x80000000UL)) {
        return NULL;
    }
    language = q82_dir_find(image, name & 0x7FFFFFFFUL, 0, 1);
    if (language == 0xFFFFFFFFUL || (language & 0x80000000UL) ||
        image->resources + language + 16 > image->size) {
        return NULL;
    }
    entry = image->data + image->resources + language;
    offset = q82_rva_offset(image, q82_get32(entry));
    *length = q82_get32(entry + 4);
    if (offset == 0 || offset + *length > image->size) {
        return NULL;
    }
    return image->data + offset;
}

/* REGEDIT's own words are kept out of the trace: a text is its length and CRC. */
static void q82_rg_walk(DWORD id, const char *path, HMENU menu, int depth)
{
    int count = GetMenuItemCount(menu);
    int item;

    probe_start("rgm");
    probe_u32("m", id);
    probe_str("p", path);
    probe_s32("n", (long) count);
    if (q82_helpget != NULL) {
        probe_u32("h", q82_helpget(menu));
    }
    if (q82_defget != NULL) {
        probe_hex("dp", q82_defget(menu, TRUE, 0));
    }
    probe_end();
    for (item = 0; item < count && item < 32; item++) {
        MENUITEMINFOA info;
        char text[64];
        BOOL result = FALSE;
        DWORD length;
        char sub[24];

        probe_zero(text, sizeof(text));
        q82_fill(&info);
        info.cbSize = sizeof(info);
        info.fMask = Q82_MIIM_ALL;
        info.dwTypeData = text;
        info.cch = sizeof(text) - 1;
        if (q82_getinfo != NULL) {
            result = q82_getinfo(menu, (UINT) item, TRUE, &info);
        }
        length = (DWORD) lstrlenA(text);
        probe_start("rgi");
        probe_u32("m", id);
        probe_str("p", path);
        probe_u32("i", (DWORD) item);
        probe_u32("r", (DWORD) result);
        q82_field("t", info.fType);
        q82_field("s", info.fState);
        q82_field_id("id", info.wID, GetSubMenu(menu, item));
        probe_end();
        probe_start("rgt");
        probe_u32("m", id);
        probe_str("p", path);
        probe_u32("i", (DWORD) item);
        probe_str("sub", info.hSubMenu == NULL ? "null" : "set");
        q82_field("d", info.dwItemData);
        q82_field_dec("cc", info.cch);
        probe_u32("tl", length);
        probe_hex("tc", probe_crc32(0, text, length));
        probe_hex("st", GetMenuState(menu, (UINT) item, MF_BYPOSITION));
        q82_field_id("oid", (DWORD) GetMenuItemID(menu, item), GetSubMenu(menu, item));
        probe_end();
        if (info.hSubMenu != NULL && (DWORD) info.hSubMenu != Q82_FILL && depth < 2) {
            DWORD at = q82_cat(sub, 0, sizeof(sub), path);

            at = q82_cat(sub, at, sizeof(sub), ".");
            q82_cat_u32(sub, at, sizeof(sub), (DWORD) item);
            q82_rg_walk(id, sub, info.hSubMenu, depth + 1);
        }
    }
}

static void q82_regedit_path(char *path, DWORD cap)
{
    DWORD length = GetWindowsDirectoryA(path, cap - 16);

    if (length == 0 || length >= cap - 16) {
        length = q82_cat(path, 0, cap, "C:\\WINDOWS");
    }
    q82_cat(path, length, cap, "\\REGEDIT.EXE");
}

static void q82_regedit_phase(void)
{
    static const DWORD ids[] = {103, 104, 106, 107};
    char path[MAX_PATH];
    HANDLE file;
    DWORD size;
    DWORD got = 0;
    BYTE *data;
    Q82Image image;
    DWORD index;

    probe_phase("regedit");
    q82_regedit_path(path, sizeof(path));
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        probe_start("rg");
        probe_str("f", "open");
        probe_u32("e", GetLastError());
        probe_end();
        return;
    }
    size = GetFileSize(file, NULL);
    data = size != 0xFFFFFFFFUL && size < 0x100000UL
               ? (BYTE *) VirtualAlloc(NULL, size, MEM_COMMIT, PAGE_READWRITE)
               : NULL;
    if (data != NULL && !ReadFile(file, data, size, &got, NULL)) {
        got = 0;
    }
    CloseHandle(file);
    probe_start("rg");
    probe_str("f", "file");
    probe_u32("sz", size);
    probe_u32("got", got);
    probe_end();
    if (data == NULL || got != size || !q82_image_open(&image, data, size)) {
        q82_missing("rg", "resources");
        if (data != NULL) {
            VirtualFree(data, 0, MEM_RELEASE);
        }
        return;
    }
    for (index = 0; index < sizeof(ids) / sizeof(ids[0]); index++) {
        DWORD length = 0;
        const BYTE *bytes = q82_menu_resource(&image, ids[index], &length);
        HMENU menu = NULL;
        DWORD error = 0;

        if (bytes != NULL && q82_indirect != NULL) {
            q82_arm();
            menu = q82_indirect(bytes);
            error = GetLastError();
        }
        probe_start("rg");
        probe_u32("m", ids[index]);
        probe_u32("ok", (DWORD) (bytes != NULL));
        probe_u32("len", length);
        probe_u32("ver", bytes != NULL ? q82_get16(bytes) : 0xFFFF);
        probe_hex("crc", bytes != NULL ? probe_crc32(0, bytes, length) : 0);
        probe_set("r", menu);
        q82_err("e", error);
        probe_end();
        if (menu != NULL) {
            q82_rg_walk(ids[index], "r", menu, 0);
            DestroyMenu(menu);
        }
    }
    VirtualFree(data, 0, MEM_RELEASE);
}

static void q82_ex_mode(void)
{
    probe_phase("metrics");
    q82_metrics();
    q82_bm_checked = CreateBitmap(13, 13, 1, 1, NULL);
    q82_bm_unchecked = CreateBitmap(13, 13, 1, 1, NULL);
    q82_menuex_phase();
    q82_insert_phase();
    q82_default_phase();
    q82_radio_phase();
    q82_bitmap_phase();
    q82_help_phase();
    q82_bar_e_phase();
    q82_regedit_phase();
    probe_phase("close");
    if (q82_e != NULL) {
        /* The MENUEX bar goes with e. */
        DestroyWindow(q82_e);
        q82_menus[M_X] = NULL;
    }
    q82_pump(200);
    DestroyMenu(q82_menus[M_V0]);
    DestroyMenu(q82_menus[M_SCR]);
    DestroyMenu(q82_menus[M_DEF]);
    DestroyMenu(q82_menus[M_RAD]);
    DeleteObject(q82_bm_checked);
    DeleteObject(q82_bm_unchecked);
}

/* ---- Q82RISK: the children ---------------------------------------------------------------- */

#define Q82_KID_DATAFILE 1
#define Q82_KID_LIBRARY 2
#define Q82_KID_GETNULL 3
#define Q82_KID_INSNULL 4
#define Q82_KID_SETNULL 5
#define Q82_KID_LOADNULL 6
#define Q82_KID_RUNOFF 7
#define Q82_KID_DEAD 8
#define Q82_KID_TYPENULL 9
#define Q82_KID_TEXTNULL 10
#define Q82_KID_BIGSIZE 11
#define Q82_KIDS 11

static void q82_kid_exit(DWORD error, DWORD first, DWORD second)
{
    ExitProcess(Q82_KID_CODE | ((error & 0xFFF) << 16) | ((first & 0xFF) << 8) | (second & 0xFF));
}

/* REGEDIT.EXE as a library: flags 1 a handle, 2 an odd one, 4 its menu found, 8 loaded. */
static void q82_kid_library(int as_data)
{
    char path[MAX_PATH];
    HMODULE module;
    HRSRC found = NULL;
    HMENU menu = NULL;
    DWORD flags = 0;
    DWORD error = 0;
    DWORD count = 0xFF;

    q82_regedit_path(path, sizeof(path));
    q82_arm();
    if (as_data) {
        module = q82_load_ex != NULL ? q82_load_ex(path, NULL, LOAD_LIBRARY_AS_DATAFILE) : NULL;
    } else {
        module = LoadLibraryA(path);
    }
    if (module == NULL) {
        error = GetLastError();
        q82_kid_exit(error == Q82_SENTINEL ? 0xFFF : error, 0, 0xFF);
    }
    flags |= 1;
    if ((DWORD) module & 1) {
        flags |= 2;
    }
    q82_arm();
    found = FindResourceA(module, MAKEINTRESOURCE(103), RT_MENU);
    if (found != NULL) {
        flags |= 4;
    } else {
        error = GetLastError();
    }
    q82_arm();
    menu = LoadMenuA(module, MAKEINTRESOURCE(103));
    if (menu != NULL) {
        flags |= 8;
        count = (DWORD) GetMenuItemCount(menu);
        DestroyMenu(menu);
    } else if (error == 0) {
        error = GetLastError();
    }
    q82_kid_exit(error == Q82_SENTINEL ? 0xFFF : error, flags, count);
}

static void q82_kid(DWORD role)
{
    HMENU menu = CreatePopupMenu();
    BOOL result = FALSE;
    HMENU loaded = NULL;
    DWORD error;

    AppendMenuA(menu, MF_STRING, 1, "Kid");
    q82_arm();
    switch (role) {
        case Q82_KID_DATAFILE:
            q82_kid_library(1);
            break;
        case Q82_KID_LIBRARY:
            q82_kid_library(0);
            break;
        case Q82_KID_GETNULL:
            result = q82_getinfo != NULL ? q82_getinfo(menu, 0, TRUE, NULL) : FALSE;
            break;
        case Q82_KID_INSNULL:
            result = q82_insert != NULL ? q82_insert(menu, 0, TRUE, NULL) : FALSE;
            break;
        case Q82_KID_SETNULL:
            result = q82_setinfo != NULL ? q82_setinfo(menu, 0, TRUE, NULL) : FALSE;
            break;
        case Q82_KID_LOADNULL:
            loaded = q82_indirect != NULL ? q82_indirect(NULL) : NULL;
            result = loaded != NULL;
            break;
        case Q82_KID_RUNOFF: {
            /* A MENUEX item with no MF_END ends the page; the next page is not there. */
            BYTE *page = (BYTE *) VirtualAlloc(NULL, 8192, MEM_RESERVE, PAGE_NOACCESS);
            BYTE *at;

            if (page == NULL || VirtualAlloc(page, 4096, MEM_COMMIT, PAGE_READWRITE) == NULL) {
                q82_kid_exit(0xFFE, 0, 0);
            }
            q82_build_menuex(1);
            /* The header and File's item with its help id: its children would come next. */
            at = page + 4096 - 40;
            {
                DWORD index;
                const BYTE *source = (const BYTE *) q82_template_store;

                for (index = 0; index < 40; index++) {
                    at[index] = source[index];
                }
            }
            loaded = q82_indirect != NULL ? q82_indirect(at) : NULL;
            result = loaded != NULL;
            break;
        }
        case Q82_KID_TYPENULL:
        case Q82_KID_BIGSIZE: {
            /* MIIM_TYPE into no buffer; or a size far past the structure's. */
            MENUITEMINFOA info;

            probe_zero(&info, sizeof(info));
            info.cbSize = role == Q82_KID_BIGSIZE ? 0x1000 : sizeof(info);
            info.fMask = role == Q82_KID_BIGSIZE ? Q82_MIIM_ALL : MIIM_TYPE;
            info.dwTypeData = NULL;
            info.cch = 0;
            result = q82_getinfo != NULL ? q82_getinfo(menu, 0, TRUE, &info) : FALSE;
            error = GetLastError();
            q82_kid_exit(error == Q82_SENTINEL ? 0xFFF : error, (DWORD) result, info.cch);
            break;
        }
        case Q82_KID_TEXTNULL: {
            /* MFT_STRING with no string. */
            MENUITEMINFOA info;

            probe_zero(&info, sizeof(info));
            info.cbSize = sizeof(info);
            info.fMask = MIIM_TYPE | MIIM_ID;
            info.wID = 2;
            info.dwTypeData = NULL;
            result = q82_insert != NULL ? q82_insert(menu, 1, TRUE, &info) : FALSE;
            error = GetLastError();
            q82_kid_exit(error == Q82_SENTINEL ? 0xFFF : error, (DWORD) result,
                         (DWORD) GetMenuItemCount(menu));
            break;
        }
        case Q82_KID_DEAD:
            DestroyMenu(menu);
            result = IsMenu(menu);
            error = GetLastError();
            q82_kid_exit(error == Q82_SENTINEL ? 0xFFF : error, (DWORD) result,
                         (DWORD) GetMenuItemCount(menu));
            break;
        default:
            break;
    }
    error = GetLastError();
    q82_kid_exit(error == Q82_SENTINEL ? 0xFFF : error, (DWORD) result,
                 loaded != NULL ? (DWORD) GetMenuItemCount(loaded) : 0xFF);
}

/* This program again with "/q82kid N"; its exit code, and whether it had to be ended. */
static DWORD q82_kid_run(DWORD role, int *ended)
{
    char arguments[24];
    PROCESS_INFORMATION process;
    DWORD length;
    DWORD code = 0;

    *ended = 0;
    length = q82_cat(arguments, 0, sizeof(arguments), Q82_KID_WORD " ");
    q82_cat_u32(arguments, length, sizeof(arguments), role);
    if (!probe_spawn_self(arguments, &process)) {
        return 0;
    }
    if (WaitForSingleObject(process.hProcess, Q82_KID_WAIT_MS) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, 3000);
        *ended = 1;
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}

static void q82_risk_mode(void)
{
    static const char *const names[Q82_KIDS + 1] = {
        "-",        "datafile", "library", "getnull",  "insnull",  "setnull",
        "loadnull", "runoff",   "dead",    "typenull", "textnull", "bigsize"};
    DWORD role;

    probe_phase("kids");
    for (role = 1; role <= Q82_KIDS; role++) {
        DWORD start;
        DWORD code;
        int ended;

        if (q82_too_late(names[role])) {
            break;
        }
        start = GetTickCount();
        code = q82_kid_run(role, &ended);
        probe_start("kid");
        probe_str("f", names[role]);
        probe_hex("x", code);
        probe_u32("ended", (DWORD) ended);
        probe_u32("s", (GetTickCount() - start + 500) / 1000);
        probe_end();
        if ((code & 0xC0000000UL) == Q82_KID_CODE) {
            probe_start("kid2");
            probe_str("f", names[role]);
            probe_u32("e", (code >> 16) & 0xFFF);
            probe_u32("a", (code >> 8) & 0xFF);
            probe_u32("b", code & 0xFF);
            probe_end();
        }
    }
}

/* ---- the entry --------------------------------------------------------------------------- */

void w95t_entry(void)
{
    probe_no_fault_box();
    q82_started = GetTickCount();
    q82_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(Q82_KID_WORD)) {
        HMODULE user = GetModuleHandleA("USER32.DLL");
        HMODULE kernel = GetModuleHandleA("KERNEL32.DLL");
        DWORD index;

        for (index = 0; index < Q82_BINDS; index++) {
            HMODULE module = q82_binds[index].kernel ? kernel : user;

            q82_binds[index].proc =
                module != NULL ? GetProcAddress(module, q82_binds[index].name) : NULL;
        }
        q82_kid(probe_argument_hex(Q82_KID_WORD));
    }
    if (probe_has_argument(Q82_RISKY_WORD)) {
        q82_id = Q82_RISK_ID;
        q82_mode = Q82_MODE_RISK;
    } else if (probe_has_argument(Q82_EX_WORD)) {
        q82_id = Q82_EX_ID;
        q82_mode = Q82_MODE_EX;
    } else if (probe_has_argument(Q82_DRAW_WORD)) {
        q82_id = Q82_DRAW_ID;
        q82_mode = Q82_MODE_DRAW;
    }
    probe_begin(q82_id);
    probe_in_init(q82_id);
    probe_env("start");
    probe_in_park();
    q82_bind();
    q82_names();
    q82_register();
    if (q82_mode == Q82_MODE_MENU) {
        q82_menu_mode();
    } else if (q82_mode == Q82_MODE_DRAW) {
        q82_draw_mode();
    } else if (q82_mode == Q82_MODE_EX) {
        q82_ex_mode();
    } else {
        q82_risk_mode();
    }
    q82_release_capture();
    probe_phase("end");
    probe_in_park();
    probe_env("end");
    probe_check(probe_in_fired() == 0, "presses");
    probe_finish();
}
