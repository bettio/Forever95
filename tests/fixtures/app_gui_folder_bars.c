/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SHELL.EXE's folder windows' bars and menus (ADR-227; run 11's SHOTSW5,
 * SHOTSW11, SHOTSW14, SHOTSV6): the toolbar hidden in a new window, View's
 * Toolbar showing it 28 high over the view with Explorer's twenty entries
 * ending at 539, the current view's button checked; a button's tip below the
 * pointer; the address box in the first separator's place, 192 wide and 4
 * down, holding the folder's chain and the bin with the folder chosen, F4
 * dropping it and a pick opening that place's window; an item's context menu
 * with its own verbs' ids and the background's with View first, its New
 * holding Folder, a grayed Shortcut and Text Document (SV2 V09), and the
 * bar's Edit with Paste and Paste Shortcut grayed and disabled (SW11 menui
 * st=3), Cut grayed alone; a menu row's
 * help in the status bar's simple part; the address box's tip, centred under it
 * and quick to come once a button's tip has shown; Help's About row and its box,
 * which call the system by its name; and the toolbar kept for the next
 * open. The bars are COMCTL32's as Explorer makes them (run 11's SHOTS
 * shotc, shotcs, shotbi): the status bar draws its own grip, which answers
 * HTBOTTOMRIGHT, with no window there; the toolbar, CCS_TOP and a tool
 * window's, keeps the 472 it was made with while hidden; its separators,
 * and the address box's place, are enabled, a separator 8 wide. It reports
 * what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    long x;
    long y;
} POINT;

__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateFileMappingA(void *hFile, void *lpAttributes,
                                                        unsigned long flProtect,
                                                        unsigned long dwMaximumSizeHigh,
                                                        unsigned long dwMaximumSizeLow,
                                                        const char *lpName);
__declspec(dllimport) void *__stdcall MapViewOfFile(void *hFileMappingObject,
                                                   unsigned long dwDesiredAccess,
                                                   unsigned long dwFileOffsetHigh,
                                                   unsigned long dwFileOffsetLow,
                                                   unsigned long dwNumberOfBytesToMap);
__declspec(dllimport) int __stdcall UnmapViewOfFile(void *lpBaseAddress);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                              unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass,
                                                   const char *lpszWindow);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall GetMenuItemCount(void *hMenu);
__declspec(dllimport) unsigned int __stdcall GetMenuItemID(void *hMenu, int nPos);
__declspec(dllimport) void *__stdcall GetMenu(void *hWnd);
__declspec(dllimport) void *__stdcall GetSubMenu(void *hMenu, int nPos);
__declspec(dllimport) unsigned int __stdcall GetMenuState(void *hMenu, unsigned int uId,
                                                         unsigned int uFlags);
__declspec(dllimport) int __stdcall GetMenuStringA(void *hMenu, unsigned int uIDItem,
                                                   char *lpString, int nMaxCount,
                                                   unsigned int uFlag);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                   const char *lpFile, const char *lpParameters,
                                                   const char *lpDirectory, int nShowCmd);

#define CB_GETITEMDATA 0x0150U
#define COMMAND_PASTE 28698U
#define COMMAND_PASTE_SHORTCUT 28700U
#define COMMAND_ABOUT 41218U
#define COMMAND_CUT 28696U
#define MF_DISABLED 0x0002U
#define COMMAND_NEW_FOLDER 30793U
#define COMMAND_NEW_TEXT 30794U
#define MF_BYPOSITION 0x0400U
#define MF_GRAYED 0x0001U
#define SW_SHOWNORMAL 1
/* What ShellExecuteA answers for a folder the shell opened, as Explorer did (ADR-664). */
#define FOLDER_OPENED 7207UL
#define WM_CLOSE 0x0010U
#define WM_KEYDOWN 0x0100U
#define WM_COMMAND 0x0111U
#define MN_GETHMENU 0x01E1U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define VK_RETURN 0x0D
#define VK_ESCAPE 0x1B
#define VK_HOME 0x24
#define VK_UP 0x26
#define VK_MENU 0x12
#define VK_F4 0x73
#define KEYEVENTF_KEYUP 0x0002UL
#define PAGE_READWRITE 0x04UL
#define FILE_MAP_WRITE 0x0002UL
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_RIGHTDOWN 0x0008UL
#define MOUSEEVENTF_RIGHTUP 0x0010UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define LVM_GETITEMRECT 0x100EU
#define LVIR_BOUNDS 0
#define TB_ISBUTTONCHECKED 0x040AU
#define TB_BUTTONCOUNT 0x0418U
#define TB_GETITEMRECT 0x041DU
#define TB_GETTOOLTIPS 0x0423U
#define CB_GETCOUNT 0x0146U
#define CB_GETCURSEL 0x0147U
#define CB_GETDROPPEDSTATE 0x0157U
#define SB_GETTEXTA 0x0402U
#define TB_GETBUTTON 0x0417U
#define TBSTATE_ENABLED 0x04U
#define WM_NCHITTEST 0x0084U
#define HTCLIENT 1
#define HTBOTTOMRIGHT 17
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define COMMAND_TOOLBAR 41058U
#define COMMAND_LARGE_ICONS 28713U
#define COMMAND_DETAILS 28716U
#define WAIT_MS 5000UL
#define POLL_MS 20UL
#define CABINET "CabinetWClass"
#define DIALOG "#32770"

#ifdef WINDOWS_95_ABOUT
/* A local build with Windows 95's assets keeps Windows 95's words (programs/CMakeLists.txt). */
#define ABOUT_ITEM "&About Windows 95"
#define ABOUT_CAPTION "About Windows"
#else
#define ABOUT_ITEM "&About Forever95"
#define ABOUT_CAPTION "About Forever95"
#define ABOUT_SYSTEM "Forever95"
#define ABOUT_MORE "An operating system for DOS and classic Windows applications"
#endif

static unsigned long *page;

static int same(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

static void *shown_as(const char *window_class, const char *caption)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *window = FindWindowA(window_class, caption);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static void *shown(const char *caption)
{
    return shown_as(CABINET, caption);
}

static int gone(const char *caption)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        if (FindWindowA(CABINET, caption) == 0) {
            return 1;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static void *open_folder(const char *path, const char *caption)
{
    unsigned long answer = (unsigned long) ShellExecuteA(0, "open", path, 0, 0, SW_SHOWNORMAL);

    return answer == FOLDER_OPENED ? shown(caption) : 0;
}

static void *list_of(void *window)
{
    void *view = window != 0 ? FindWindowExA(window, 0, "SHELLDLL_DefView", 0) : 0;

    return view != 0 ? FindWindowExA(view, 0, "SysListView32", 0) : 0;
}

/* A child's rectangle in its parent's client. */
static int child_at(void *parent, void *child, long left, long top, long width, long height)
{
    RECT rect;
    POINT corner = {0, 0};

    return child != 0 && GetWindowRect(child, &rect) && ClientToScreen(parent, &corner) &&
           rect.left - corner.x == left && rect.top - corner.y == top &&
           rect.right - rect.left == width && rect.bottom - rect.top == height;
}

static void key(unsigned char vk)
{
    keybd_event(vk, 0, 0, 0);
    keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
}

static void right_click(long x, long y)
{
    unsigned long dx = ((unsigned long) x * 65536UL + 639UL) / 640UL;
    unsigned long dy = ((unsigned long) y * 65536UL + 479UL) / 480UL;

    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, dx, dy, 0, 0);
    mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
}

static void move_to(long x, long y)
{
    unsigned long dx = ((unsigned long) x * 65536UL + 639UL) / 640UL;
    unsigned long dy = ((unsigned long) y * 65536UL + 479UL) / 480UL;

    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, dx, dy, 0, 0);
}

/* The context menu open now, or 0 after a wait. */
static void *menu_shown(void)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *popup = FindWindowA("#32768", 0);

        if (popup != 0 && IsWindowVisible(popup)) {
            return (void *) SendMessageA(popup, MN_GETHMENU, 0, 0);
        }
        Sleep(POLL_MS);
    }

    return 0;
}

/* New: Folder, Shortcut grayed, a separator and Text Document (SV2 V09, V10). */
static int new_right(void *made)
{
    return made != 0 && GetMenuItemCount(made) == 4 &&
           GetMenuItemID(made, 0) == COMMAND_NEW_FOLDER &&
           (GetMenuState(made, 1, MF_BYPOSITION) & MF_GRAYED) != 0 &&
           GetMenuItemID(made, 3) == COMMAND_NEW_TEXT;
}

static int menu_closed(void)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *popup = FindWindowA("#32768", 0);

        if (popup == 0 || !IsWindowVisible(popup)) {
            return 1;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

/*
 * @p window's About box is named after the system, names it once and says
 * what it is; then it is closed.
 */
static int about_right(void *window)
{
    void *help = GetSubMenu(GetMenu(window), 3);
    char item[32];
    void *box;
    int right;

    item[0] = '\0';
    GetMenuStringA(help, COMMAND_ABOUT, item, sizeof(item), 0);
    /* By its keys: a command posted now could come before the last menu's Esc. */
    keybd_event(VK_MENU, 0, 0, 0);
    keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
    key('H');
    key('A');
    box = shown_as(DIALOG, ABOUT_CAPTION);
    right = same(item, ABOUT_ITEM) && box != 0;
#ifndef WINDOWS_95_ABOUT
    void *system = FindWindowExA(box, 0, "Static", ABOUT_SYSTEM);

    right = right && system != 0 && FindWindowExA(box, system, "Static", ABOUT_SYSTEM) == 0 &&
            FindWindowExA(box, 0, "Static", ABOUT_MORE) != 0;
#endif
    PostMessageA(box, WM_CLOSE, 0, 0);
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        if (FindWindowA(DIALOG, ABOUT_CAPTION) == 0) {
            return right;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static const char *status_text(void *status, unsigned long part)
{
    char *text = (char *) (page + 64);

    text[0] = '\0';
    SendMessageA(status, SB_GETTEXTA, part, (long) text);

    return text;
}

/* A button's rectangle in screen coordinates, asked through the shared page. */
static int button_rect(void *toolbar, unsigned long index, RECT *rect)
{
    RECT *asked = (RECT *) page;
    POINT corner = {0, 0};

    if (!SendMessageA(toolbar, TB_GETITEMRECT, index, (long) asked) ||
        !ClientToScreen(toolbar, &corner)) {
        return 0;
    }
    rect->left = asked->left + corner.x;
    rect->top = asked->top + corner.y;
    rect->right = asked->right + corner.x;
    rect->bottom = asked->bottom + corner.y;

    return 1;
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    unsigned long checks = 0;
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION shell;
    void *mapping = CreateFileMappingA((void *) -1, 0, PAGE_READWRITE, 0, 4096, 0);
    void *window;
    void *list;
    void *toolbar;
    void *view;
    void *status;
    void *address;
    RECT rect;

    page = mapping != 0 ? MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : 0;
    startup.cb = sizeof(startup);
    if (page == 0 || !CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    WaitForInputIdle(shell.hProcess, WAIT_MS);
    for (unsigned long waited = 0; waited < WAIT_MS && FindWindowA("Shell_TrayWnd", 0) == 0;
         waited += POLL_MS) {
        Sleep(POLL_MS);
    }

    window = open_folder("C:\\FOLD", "Fold");
    list = list_of(window);
    toolbar = window != 0 ? FindWindowExA(window, 0, "ToolbarWindow32", 0) : 0;
    view = window != 0 ? FindWindowExA(window, 0, "SHELLDLL_DefView", 0) : 0;
    status = window != 0 ? FindWindowExA(window, 0, "msctls_statusbar32", 0) : 0;
    address = toolbar != 0 ? FindWindowExA(toolbar, 0, "ComboBox", 0) : 0;
    if (list == 0 || toolbar == 0 || status == 0 || address == 0) {
        TerminateProcess(shell.hProcess, 0);
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    /*
     * As COMCTL32's (shotc, shotcs, shotbi): no window in the grip, which answers HTBOTTOMRIGHT
     * and the part beside it HTCLIENT; 0x54000100 and 0x44000101 with WS_EX_TOOLWINDOW; the
     * hidden toolbar 472 wide; a separator 8 and enabled, the address box's place too.
     */
    RECT status_at;
    RECT toolbar_at;
    unsigned char *button = (unsigned char *) page;
    int tree = FindWindowExA(window, 0, "ScrollBar", 0) == 0 &&
               FindWindowExA(status, 0, "ScrollBar", 0) == 0 && GetWindowRect(status, &status_at) &&
               GetWindowRect(toolbar, &toolbar_at) &&
               (unsigned long) GetWindowLongA(status, GWL_STYLE) == 0x54000100UL &&
               (unsigned long) GetWindowLongA(toolbar, GWL_STYLE) == 0x44000101UL &&
               (unsigned long) GetWindowLongA(toolbar, GWL_EXSTYLE) == 0x00000080UL &&
               toolbar_at.right - toolbar_at.left == 472 &&
               SendMessageA(status, WM_NCHITTEST, 0,
                            (long) (((status_at.bottom - 2) << 16) | (status_at.right - 2))) ==
                   HTBOTTOMRIGHT &&
               SendMessageA(status, WM_NCHITTEST, 0,
                            (long) (((status_at.bottom - 2) << 16) | (status_at.right - 20))) ==
                   HTCLIENT;

    /* TBBUTTON: iBitmap, idCommand, fsState at 8. */
    tree = tree && SendMessageA(toolbar, TB_GETBUTTON, 1, (long) page) && page[0] == 8 &&
           button[8] == TBSTATE_ENABLED && SendMessageA(toolbar, TB_GETBUTTON, 0, (long) page) &&
           page[0] == 192 && button[8] == TBSTATE_ENABLED;
    if (tree) {
        checks |= APP_FOLDER_BARS_TREE;
    }

    /* Hidden at first; View's Toolbar shows it 28 high over the view, twenty entries to 539. */
    int hidden_first = !IsWindowVisible(toolbar) && IsWindowVisible(status);

    SendMessageA(window, WM_COMMAND, COMMAND_TOOLBAR, 0);
    GetClientRect(window, &rect);
    if (hidden_first && IsWindowVisible(toolbar) && child_at(window, toolbar, 0, 0, rect.right, 28) &&
        child_at(window, view, 0, 28, rect.right, rect.bottom - 28 - 19) &&
        SendMessageA(toolbar, TB_BUTTONCOUNT, 0, 0) == 20 &&
        SendMessageA(toolbar, TB_GETITEMRECT, 19, (long) page) && ((RECT *) page)->right == 539) {
        checks |= APP_FOLDER_BARS_TOOLBAR;
    }

    /* The current view's button checked, and moved by View's commands (SW5:154-174). */
    int large_first = SendMessageA(toolbar, TB_ISBUTTONCHECKED, COMMAND_LARGE_ICONS, 0) != 0;

    SendMessageA(window, WM_COMMAND, COMMAND_DETAILS, 0);
    if (large_first && SendMessageA(toolbar, TB_ISBUTTONCHECKED, COMMAND_DETAILS, 0) &&
        !SendMessageA(toolbar, TB_ISBUTTONCHECKED, COMMAND_LARGE_ICONS, 0)) {
        checks |= APP_FOLDER_BARS_VIEWS;
    }

    /* Wide enough for every button, and for rows above the list's empty space (SW14). */
    SetWindowPos(window, 0, 0, 0, 600, 300, SWP_NOMOVE | SWP_NOZORDER);

    /* Details' tip, below the pointer resting on its button (SW14:90-91). */
    if (button_rect(toolbar, 19, &rect)) {
        void *tip = (void *) SendMessageA(toolbar, TB_GETTOOLTIPS, 0, 0);
        char text[32];
        int tipped = 0;

        move_to((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
        for (unsigned long waited = 0; waited < WAIT_MS && !tipped; waited += POLL_MS) {
            text[0] = '\0';
            tipped = tip != 0 && IsWindowVisible(tip) && GetWindowTextA(tip, text, 32) > 0 &&
                     same(text, "Details");
            Sleep(POLL_MS);
        }
        if (tipped) {
            checks |= APP_FOLDER_BARS_TIP;
        }

        /*
         * The address box's tip, centred under it, and soon, as a tip has shown (SHOTSW14 b00:
         * 111 wide at 134 under a box from 92 to 284).
         */
        RECT box;
        RECT tip_rect;
        int centred = 0;
        unsigned long moved_at;

        if (tipped && address != 0 && GetWindowRect(address, &box)) {
            move_to((box.left + box.right) / 2, (box.top + box.bottom) / 2);
            moved_at = GetTickCount();
            for (unsigned long waited = 0; waited < WAIT_MS && !centred; waited += POLL_MS) {
                text[0] = '\0';
                centred = IsWindowVisible(tip) && GetWindowTextA(tip, text, 32) > 0 &&
                          same(text, "Go to a different folder") && GetWindowRect(tip, &tip_rect) &&
                          tip_rect.top == box.bottom &&
                          tip_rect.left == (box.left + box.right) / 2 -
                                               (tip_rect.right - tip_rect.left - 3) / 2;
                if (!centred) {
                    Sleep(POLL_MS);
                }
            }
            if (centred && GetTickCount() - moved_at < 450) {
                checks |= APP_FOLDER_BARS_ADDRESS_TIP;
            }
        }
        move_to(600, 200);
    }

    /*
     * The address box: 192 wide, 4 below the toolbar's top, 2 in its client below the divider
     * (SHOTSW14); Desktop, My Computer, (C:), Fold, the bin, each with data, Desktop's too
     * (SHOTSW5 f4: d=set).
     */
    RECT bar;
    RECT box;
    int below_top = GetWindowRect(toolbar, &bar) && GetWindowRect(address, &box) &&
                    box.top - bar.top == 4;

    if (below_top &&
        (child_at(toolbar, address, 0, 2, 192, 22) || child_at(toolbar, address, 0, 2, 192, 21))) {
        if (SendMessageA(address, CB_GETCOUNT, 0, 0) == 5 &&
            SendMessageA(address, CB_GETCURSEL, 0, 0) == 3 &&
            SendMessageA(address, CB_GETITEMDATA, 0, 0) != 0) {
            checks |= APP_FOLDER_BARS_ADDRESS;
        }
    }

    /* F4 drops it; Up and Enter pick (C:), whose window opens, the box back on Fold. */
    PostMessageA(list, WM_KEYDOWN, VK_F4, 0);
    int dropped = 0;

    for (unsigned long waited = 0; waited < WAIT_MS && !dropped; waited += POLL_MS) {
        dropped = SendMessageA(address, CB_GETDROPPEDSTATE, 0, 0) != 0;
        Sleep(POLL_MS);
    }
    if (dropped) {
        key(VK_UP);
        key(VK_RETURN);

        void *root = shown(" (C:)");

        if (root != 0 && SendMessageA(address, CB_GETCURSEL, 0, 0) == 3) {
            checks |= APP_FOLDER_BARS_PICK;
            PostMessageA(root, WM_CLOSE, 0, 0);
            gone(" (C:)");
        }
    }

    /* An item's menu: a document's Open 30814 first; the background's: View first (SW11:9-23). */
    PostMessageA(window, WM_COMMAND, COMMAND_DETAILS, 0);
    Sleep(200);

    void *item_menu;
    void *background;
    int item_right = 0;
    int background_right = 0;

    page[0] = LVIR_BOUNDS;
    if (SendMessageA(list, LVM_GETITEMRECT, 3, (long) page)) {
        POINT corner = {0, 0};

        ClientToScreen(list, &corner);
        right_click(corner.x + ((RECT *) page)->left + 30, corner.y + ((RECT *) page)->top + 8);
        item_menu = menu_shown();
        item_right = item_menu != 0 && GetMenuItemID(item_menu, 0) == 30814 &&
                     GetMenuItemCount(item_menu) == 14;
        key(VK_ESCAPE);
        menu_closed();
        right_click(corner.x + 60, corner.y + 150);
        background = menu_shown();
        background_right = background != 0 && GetSubMenu(background, 0) != 0 &&
                           GetMenuItemCount(background) == 11 &&
                           new_right(GetSubMenu(background, 8));
        key(VK_ESCAPE);
        menu_closed();
    }
    void *bar_edit = GetSubMenu(GetMenu(window), 1);
    int edit_right = bar_edit != 0 &&
                     (GetMenuState(bar_edit, COMMAND_PASTE, 0) & 3U) == (MF_GRAYED | MF_DISABLED) &&
                     (GetMenuState(bar_edit, COMMAND_PASTE_SHORTCUT, 0) & 3U) ==
                         (MF_GRAYED | MF_DISABLED) &&
                     (GetMenuState(bar_edit, COMMAND_CUT, 0) & 3U) == MF_GRAYED;

    if (item_right && background_right && edit_right) {
        checks |= APP_FOLDER_BARS_MENUS;
    }

    /* Alt, V: View open from the keyboard, Toolbar's help in the one flat part (pix W01). */
    keybd_event(VK_MENU, 0, 0, 0);
    keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
    key('V');

    int helped = 0;

    for (unsigned long waited = 0; waited < WAIT_MS && !helped; waited += POLL_MS) {
        helped = same(status_text(status, 255), "Shows or hides the toolbar.");
        Sleep(POLL_MS);
    }
    key(VK_ESCAPE);
    key(VK_ESCAPE);
    if (helped) {
        checks |= APP_FOLDER_BARS_HELP;
    }

    /* Home, then Alt, F: Sub Folder's verbs first, Open's help its own word (pix W55, W56). */
    key(VK_HOME);
    keybd_event(VK_MENU, 0, 0, 0);
    keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
    key('F');

    int verb_helped = 0;

    for (unsigned long waited = 0; waited < WAIT_MS && !verb_helped; waited += POLL_MS) {
        verb_helped = same(status_text(status, 255), "Open");
        Sleep(POLL_MS);
    }
    key(VK_ESCAPE);
    key(VK_ESCAPE);
    if (verb_helped) {
        checks |= APP_FOLDER_BARS_VERB_HELP;
    }

    if (about_right(window)) {
        checks |= APP_FOLDER_BARS_ABOUT;
    }

    /* Closed with its toolbar shown, it opens with it again (SHOTSV6:128). */
    PostMessageA(window, WM_CLOSE, 0, 0);
    gone("Fold");
    window = open_folder("C:\\FOLD", "Fold");
    toolbar = window != 0 ? FindWindowExA(window, 0, "ToolbarWindow32", 0) : 0;
    if (toolbar != 0 && IsWindowVisible(toolbar)) {
        checks |= APP_FOLDER_BARS_KEPT;
    }

    TerminateProcess(shell.hProcess, 0);
    WaitForSingleObject(shell.hProcess, WAIT_MS);
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
    UnmapViewOfFile(page);
    CloseHandle(mapping);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
