/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What a button does in an open menu where no recorded program has gone, each
 * step taken from inside WM_ENTERIDLE. The rules are PROVISIONAL:
 *   - pressed in the menu and let go outside it, the menu closes, but for the
 *     first release of a popup opened with the button down already;
 *   - a second press on the open bar item closes the menu as it is let go, on
 *     another bar item too, unless another was pressed since, as one is where
 *     the pointer rests while the arrows go to the next;
 *   - let go on a grayed item it does nothing;
 *   - of two buttons down in a popup that takes both, only the first let go
 *     counts;
 *   - a click on a grayed command of the bar does nothing, and the menu goes
 *     on;
 *   - a double click on a bar item chooses its popup's default item, or that
 *     one's own popup's, unless it is grayed;
 *   - on the window's icon only a double click closes the window: a second
 *     press that is none closes the menu.
 * A thread clicks the desktop if a menu stays open for two seconds, so that a
 * step that never comes ends the program with its check failed. All the steps
 * of a check are one menu's: a click after a menu that closed too soon would
 * open another, which passes for it. It reports what it found in its exit
 * status (ADR-029); an assertion that does not hold names its line on the
 * program's output, for the log's reader.
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall CreateMenu(void);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall EnableMenuItem(void *hMenu, unsigned int uIDEnableItem,
                                                   unsigned int uEnable);
__declspec(dllimport) int __stdcall SetMenuDefaultItem(void *hMenu, unsigned int uItem,
                                                       unsigned int fByPos);
__declspec(dllimport) int __stdcall GetMenuItemRect(void *hWnd, void *hMenu, unsigned int uItem,
                                                    RECT *lprcItem);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                   int nReserved, void *hWnd, const RECT *prcRect);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);

#define WM_CLOSE 0x0010U
#define WM_KEYDOWN 0x0100U
#define WM_COMMAND 0x0111U
#define WM_INITMENUPOPUP 0x0117U
#define WM_ENTERIDLE 0x0121U
#define WM_LBUTTONDOWN 0x0201U
#define WM_ENTERMENULOOP 0x0211U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define PM_REMOVE 0x0001U
#define MF_ENABLED 0x0000U
#define MF_GRAYED 0x0001U
#define MF_POPUP 0x0010U
#define TPM_RIGHTBUTTON 0x0002U
#define VK_ESCAPE 0x1B
#define SCAN_ESCAPE 0x01
#define VK_LEFT 0x25
#define SCAN_LEFT 0x4B
#define KEYEVENTF_EXTENDEDKEY 0x0001UL
#define KEYEVENTF_KEYUP 0x0002UL
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_RIGHTDOWN 0x0008UL
#define MOUSEEVENTF_RIGHTUP 0x0010UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define SCREEN_WIDTH 640UL
#define SCREEN_HEIGHT 480UL

#define ID_PASTE 202
#define ID_DEEP 211
#define ID_GRAYED 301
/* The place of the edit popup's item that opens another. */
#define MORE_ITEM 2

/* The bar's items, by place. */
#define FILE_ITEM 0U
#define EDIT_ITEM 1U
#define GRAYED_ITEM 2U

/* In the window, and under none of its menus. */
#define AWAY_X 350UL
#define AWAY_Y 280UL
/* Where a popup of its own opens. */
#define POPUP_X 120
#define POPUP_Y 120

/* How long a menu may stay open before the watcher closes it, and how often it looks. */
#define STUCK_LOOKS 40
#define LOOK_MS 50UL

/* What the program does the next times it is told that its menu is idle. */
typedef enum
{
    StepNone,
    StepLeave,
    StepLetGoAway,
    StepPressAndDragOn,
    StepPressAndDropOnGrayed,
    StepPressUnderPointer,
    StepClickGrayed,
    StepPressTwice,
    StepFirstRelease,
    StepPressInside,
    StepPressBoth,
    StepPressAgain
} step_t;

static void *window_m;
static void *bar;
static void *file;
static void *edit;
static void *more;
static volatile step_t step;
/* What follows a double click that chooses nothing. */
static step_t then;
static volatile int menu_open;
static volatile int stuck;
static volatile int done;
static int tracks;
static unsigned int track_flags;
static int popups;
static int closes;
static unsigned int command;
static int loops;
static int keys;

/* Where the menu was opened by a click. */
static unsigned long clicked_x;
static unsigned long clicked_y;

static int held_at(unsigned long line, int held)
{
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);
    char number[11];

    if (!held) {
        app_dec(line, number);
        app_write_text(out, "line ");
        app_write_text(out, number);
        app_write_text(out, " did not hold\r\n");
    }

    return held;
}

#define HELD(condition) held_at(__LINE__, (condition) != 0)

static void move_to(unsigned long x, unsigned long y)
{
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE,
                (x * 65536UL + SCREEN_WIDTH - 1) / SCREEN_WIDTH,
                (y * 65536UL + SCREEN_HEIGHT - 1) / SCREEN_HEIGHT, 0, 0);
}

static void press_at(unsigned long x, unsigned long y)
{
    move_to(x, y);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
}

static void let_go_at(unsigned long x, unsigned long y)
{
    move_to(x, y);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

static void click_at(unsigned long x, unsigned long y)
{
    press_at(x, y);
    let_go_at(x, y);
}

static void escape(void)
{
    int times;

    /* The first closes the popup, the second leaves the bar. */
    for (times = 0; times < 2; times++) {
        keybd_event(VK_ESCAPE, SCAN_ESCAPE, 0, 0);
        keybd_event(VK_ESCAPE, SCAN_ESCAPE, KEYEVENTF_KEYUP, 0);
    }
}

static RECT item_rect(unsigned int item)
{
    RECT rect = {0, 0, 0, 0};

    GetMenuItemRect(window_m, bar, item, &rect);

    return rect;
}

static void take_step(void)
{
    step_t now = step;
    RECT at;

    step = StepNone;
    switch (now) {
    case StepLeave:
        escape();
        break;
    case StepLetGoAway:
        let_go_at(AWAY_X, AWAY_Y);
        break;
    case StepPressAndDragOn:
        at = item_rect(FILE_ITEM);
        press_at((unsigned long) at.right - 3, (unsigned long) at.top + 5);
        at = item_rect(EDIT_ITEM);
        let_go_at((unsigned long) at.left + 8, (unsigned long) at.top + 5);
        break;
    case StepPressAndDropOnGrayed:
        step = StepPressUnderPointer;
        at = item_rect(FILE_ITEM);
        press_at((unsigned long) at.right - 3, (unsigned long) at.top + 5);
        GetWindowRect(FindWindowA("#32768", 0), &at);
        let_go_at((unsigned long) at.left + 10, (unsigned long) at.bottom - 10);
        break;
    case StepPressUnderPointer:
        step = StepLeave;
        at = item_rect(EDIT_ITEM);
        move_to((unsigned long) at.left + 8, (unsigned long) at.top + 5);
        keybd_event(VK_LEFT, SCAN_LEFT, KEYEVENTF_EXTENDEDKEY, 0);
        keybd_event(VK_LEFT, SCAN_LEFT, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP, 0);
        mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
        break;
    case StepClickGrayed:
        step = StepLeave;
        at = item_rect(GRAYED_ITEM);
        click_at((unsigned long) at.left + 8, (unsigned long) at.top + 5);
        break;
    case StepPressTwice:
        step = then;
        then = StepNone;
        click_at(clicked_x, clicked_y);
        break;
    case StepFirstRelease:
        step = StepPressInside;
        let_go_at(AWAY_X, AWAY_Y);
        break;
    case StepPressInside:
        GetWindowRect(FindWindowA("#32768", 0), &at);
        press_at((unsigned long) at.left + 10, (unsigned long) at.top + 10);
        let_go_at(AWAY_X, AWAY_Y);
        break;
    case StepPressBoth:
        step = StepLeave;
        GetWindowRect(FindWindowA("#32768", 0), &at);
        press_at((unsigned long) at.left + 10, (unsigned long) at.bottom - 10);
        mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0);
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
        move_to(AWAY_X, AWAY_Y);
        mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
        break;
    case StepPressAgain:
        /* Further from the first press than a double click's second may be. */
        click_at(clicked_x + 8, clicked_y);
        break;
    case StepNone:
        break;
    }
}

static long __stdcall m_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_ENTERIDLE) {
        take_step();
        return 0;
    }
    if (message == WM_INITMENUPOPUP) {
        popups++;
    }
    if (message == WM_ENTERMENULOOP) {
        loops++;
    }
    if (message == WM_KEYDOWN) {
        keys++;
    }
    if (message == WM_CLOSE) {
        closes++;
        return 0;
    }
    if (message == WM_COMMAND) {
        command = wparam;
        return 0;
    }
    if (message == WM_LBUTTONDOWN && tracks) {
        tracks = 0;
        TrackPopupMenu(file, track_flags, POPUP_X, POPUP_Y, 0, hwnd, 0);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static unsigned long __stdcall watch(void *unused)
{
    int looks = 0;

    (void) unused;
    while (!done) {
        Sleep(LOOK_MS);
        looks = menu_open ? looks + 1 : 0;
        if (looks == STUCK_LOOKS) {
            stuck++;
            looks = 0;
            click_at(5, 470);
        }
    }

    return 0;
}

/*
 * A menu opened by the button going down at a point, and up again there with
 * @p click, @p first what is done as it waits. Whether every step came, in that
 * one menu, and it closed without the watcher.
 */
static int opened_at(unsigned long x, unsigned long y, int click, step_t first)
{
    int before = stuck;

    clicked_x = x;
    clicked_y = y;
    popups = 0;
    closes = 0;
    command = 0;
    loops = 0;
    keys = 0;
    step = first;
    menu_open = 1;
    if (click) {
        click_at(x, y);
    } else {
        press_at(x, y);
    }
    pump();
    menu_open = 0;

    return stuck == before && step == StepNone && loops == 1;
}

/* The same on a bar item, each time in another place, or two would make a double click. */
static int opened_from(unsigned int item, int click, step_t first)
{
    static unsigned long down = 1;
    RECT at = item_rect(item);

    down = down == 1 ? 9 : 1;

    return opened_at((unsigned long) at.left + 4, (unsigned long) at.top + 3 + down, click, first);
}

static unsigned long check_away(void)
{
    return HELD(opened_from(FILE_ITEM, 0, StepLetGoAway)) && HELD(command == 0) &&
                   HELD(popups == 1)
               ? APP_GUI_MENU_BUTTONS_AWAY
               : 0;
}

static unsigned long check_dragged(void)
{
    int ok = HELD(opened_from(FILE_ITEM, 1, StepPressAndDragOn)) && HELD(command == 0) &&
             HELD(popups == 2);

    /* Its popup, the next item's, its own again and the next one's: only Esc closes that. */
    return HELD(opened_from(FILE_ITEM, 1, StepPressAndDropOnGrayed)) && HELD(command == 0) &&
                   HELD(popups == 4 && keys == 0) && ok
               ? APP_GUI_MENU_BUTTONS_DRAGGED
               : 0;
}

static unsigned long check_grayed(void)
{
    return HELD(opened_from(FILE_ITEM, 1, StepClickGrayed)) && HELD(command == 0)
               ? APP_GUI_MENU_BUTTONS_GRAYED
               : 0;
}

static unsigned long check_default(void)
{
    int ok;

    SetMenuDefaultItem(edit, ID_PASTE, 0);
    ok = HELD(opened_from(EDIT_ITEM, 1, StepPressTwice)) && HELD(command == ID_PASTE);
    EnableMenuItem(edit, ID_PASTE, MF_GRAYED);
    then = StepLeave;
    ok = HELD(opened_from(EDIT_ITEM, 1, StepPressTwice)) && HELD(command == 0) && ok;
    EnableMenuItem(edit, ID_PASTE, MF_ENABLED);
    SetMenuDefaultItem(edit, MORE_ITEM, 1);
    SetMenuDefaultItem(more, ID_DEEP, 0);
    ok = HELD(opened_from(EDIT_ITEM, 1, StepPressTwice)) && HELD(command == ID_DEEP) && ok;

    return ok ? APP_GUI_MENU_BUTTONS_DEFAULT : 0;
}

static unsigned long check_popup(void)
{
    int ok;

    tracks = 1;
    ok = HELD(opened_at(AWAY_X, AWAY_Y - 40, 0, StepFirstRelease)) && HELD(command == 0) &&
         HELD(popups == 1);

    /* Still open after both, it takes the first Esc; the window gets the other. */
    tracks = 1;
    track_flags = TPM_RIGHTBUTTON;

    return HELD(opened_at(AWAY_X + 20, AWAY_Y - 40, 1, StepPressBoth)) && HELD(command == 0) &&
                   HELD(popups == 1 && keys == 1) && ok
               ? APP_GUI_MENU_BUTTONS_POPUP
               : 0;
}

static unsigned long check_icon(void)
{
    RECT at;
    unsigned long x;
    unsigned long y;
    unsigned long checks = 0;

    GetWindowRect(window_m, &at);
    x = (unsigned long) at.left + 7;
    y = (unsigned long) at.top + 8;
    if (HELD(opened_at(x, y, 1, StepPressAgain)) && HELD(closes == 0) && HELD(popups == 1)) {
        checks |= APP_GUI_MENU_BUTTONS_ICON_AGAIN;
    }
    if (HELD(opened_at(x, y + 6, 1, StepPressTwice)) && HELD(closes == 1)) {
        checks |= APP_GUI_MENU_BUTTONS_ICON_TWICE;
    }

    return checks;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;
    unsigned long id;
    void *watcher;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) m_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_MENU_BUTTONS";
    RegisterClassA(&window_class);

    bar = CreateMenu();
    file = CreatePopupMenu();
    edit = CreatePopupMenu();
    more = CreatePopupMenu();
    AppendMenuA(file, 0, 101, "&Open");
    AppendMenuA(file, 0, 102, "&Close");
    AppendMenuA(file, MF_GRAYED, 103, "&Save");
    AppendMenuA(more, 0, ID_DEEP, "&Deep");
    AppendMenuA(edit, 0, 201, "Cu&t");
    AppendMenuA(edit, 0, ID_PASTE, "&Paste");
    AppendMenuA(edit, MF_POPUP, (unsigned int) more, "&More");
    AppendMenuA(bar, MF_POPUP, (unsigned int) file, "&File");
    AppendMenuA(bar, MF_POPUP, (unsigned int) edit, "&Edit");
    AppendMenuA(bar, MF_GRAYED, ID_GRAYED, "&Gone!");
    window_m = CreateWindowExA(0, "F95_MENU_BUTTONS", "m", WS_OVERLAPPEDWINDOW, 20, 20, 400, 300, 0,
                               bar, GetModuleHandleA(0), 0);
    ShowWindow(window_m, SW_SHOW);
    pump();

    watcher = CreateThread(0, 0, (void *) watch, 0, 0, &id);
    if (HELD(window_m != 0 && watcher != 0)) {
        checks |= check_away();
        checks |= check_dragged();
        checks |= check_grayed();
        checks |= check_default();
        checks |= check_popup();
        checks |= check_icon();
    }
    done = 1;
    WaitForSingleObject(watcher, 5000);
    CloseHandle(watcher);
    DestroyWindow(window_m);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
