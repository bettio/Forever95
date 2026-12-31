/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The rules of an MDI client that the recorded programs never meet
 * (PROVISIONAL): hidden, disabled and refusing children, clients whose children
 * may have any style, a frame that is not the active window, the bars and the
 * icons while children are placed, and what the frame's menu bar and the Window
 * menu hold through all of it. Each check opens a frame of its own. It reports
 * what held in its exit status (ADR-029); an assertion that does not hold names
 * its line on the program's output, for the log's reader.
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned int cbSize;
    int iWidth;
    int iHorzGap;
    int iVertGap;
    int iArrange;
} MINIMIZEDMETRICS;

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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

typedef struct
{
    void *hwnd;
    void *hwndInsertAfter;
    int x;
    int y;
    int cx;
    int cy;
    unsigned int flags;
} WINDOWPOS;

typedef struct
{
    const char *szClass;
    const char *szTitle;
    void *hOwner;
    int x;
    int y;
    int cx;
    int cy;
    unsigned long style;
    long lParam;
} MDICREATESTRUCTA;

typedef struct
{
    void *hWindowMenu;
    unsigned int idFirstChild;
} CLIENTCREATESTRUCT;

typedef struct
{
    void *lpCreateParams;
    void *hInstance;
    void *hMenu;
    void *hwndParent;
    int cy;
    int cx;
    int y;
    int x;
    long style;
    const char *lpszName;
    const char *lpszClass;
    unsigned long dwExStyle;
} CREATESTRUCTA;

typedef struct
{
    CREATESTRUCTA *lpcs;
    void *hwndInsertAfter;
} CBT_CREATEWNDA;

typedef struct
{
    unsigned int cbSize;
    unsigned int fMask;
    unsigned int fType;
    unsigned int fState;
    unsigned int wID;
    void *hSubMenu;
    void *hbmpChecked;
    void *hbmpUnchecked;
    unsigned long dwItemData;
    char *dwTypeData;
    unsigned int cch;
} MENUITEMINFOA;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) int __stdcall UnregisterClassA(const char *lpClassName, void *hInstance);
__declspec(dllimport) unsigned int __stdcall RegisterWindowMessageA(const char *lpString);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) void *__stdcall CreateMDIWindowA(const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hInstance, long lParam);
__declspec(dllimport) long __stdcall DefFrameProcA(void *hWnd, void *hWndMDIClient,
                                                   unsigned int uMsg, unsigned int wParam,
                                                   long lParam);
__declspec(dllimport) long __stdcall DefMDIChildProcA(void *hWnd, unsigned int uMsg,
                                                      unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall TranslateMDISysAccel(void *hWndClient, const MSG *lpMsg);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) int __stdcall IsZoomed(void *hWnd);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) void *__stdcall SetActiveWindow(void *hWnd);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) void *__stdcall GetFocus(void);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                  unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) void *__stdcall SetWindowsHookExA(int idHook, void *lpfn, void *hmod,
                                                        unsigned long dwThreadId);
__declspec(dllimport) int __stdcall UnhookWindowsHookEx(void *hhk);
__declspec(dllimport) void *__stdcall CreateMenu(void);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall EnableMenuItem(void *hMenu, unsigned int uIDEnableItem,
                                                   unsigned int uEnable);
__declspec(dllimport) int __stdcall GetMenuItemCount(void *hMenu);
__declspec(dllimport) int __stdcall GetMenuItemInfoA(void *hMenu, unsigned int item,
                                                     int fByPosition, MENUITEMINFOA *lpmii);
__declspec(dllimport) unsigned int __stdcall GetMenuState(void *hMenu, unsigned int uId,
                                                          unsigned int uFlags);
__declspec(dllimport) void *__stdcall GetSubMenu(void *hMenu, int nPos);
__declspec(dllimport) void *__stdcall GetSystemMenu(void *hWnd, int bRevert);
__declspec(dllimport) unsigned long __stdcall GetSysColor(int nIndex);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) long __stdcall RegisterShellHook(void *hwnd, unsigned long fn);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction, unsigned int uiParam,
                                                          void *pvParam, unsigned int fWinIni);

#define WM_CREATE 0x0001U
#define WM_MOVE 0x0003U
#define WM_SIZE 0x0005U
#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_WINDOWPOSCHANGED 0x0047U
#define WM_NCCREATE 0x0081U
#define WM_NCACTIVATE 0x0086U
#define WM_KEYDOWN 0x0100U
#define WM_SYSKEYDOWN 0x0104U
#define WM_SYSKEYUP 0x0105U
#define WM_COMMAND 0x0111U
#define WM_SYSCOMMAND 0x0112U
#define WM_MENUSELECT 0x011FU
#define WM_TIMER 0x0113U
#define WM_HSCROLL 0x0114U
#define WM_MENUCHAR 0x0120U
#define WM_LBUTTONDOWN 0x0201U
#define WM_RBUTTONDOWN 0x0204U
#define WM_PARENTNOTIFY 0x0210U
#define WM_MDIDESTROY 0x0221U
#define WM_MDIACTIVATE 0x0222U
#define WM_MDIRESTORE 0x0223U
#define WM_MDINEXT 0x0224U
#define WM_MDIMAXIMIZE 0x0225U
#define WM_MDITILE 0x0226U
#define WM_MDICASCADE 0x0227U
#define WM_MDIICONARRANGE 0x0228U
#define WM_MDIGETACTIVE 0x0229U
#define WM_MDISETMENU 0x0230U
#define WM_ENTERSIZEMOVE 0x0231U
#define WM_MDIREFRESHMENU 0x0234U
#define LB_GETCOUNT 0x018BU
#define WM_ASKED 0x0500U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_DISABLED 0x08000000UL
#define WS_MINIMIZE 0x20000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CLIPSIBLINGS 0x04000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_MAXIMIZE 0x01000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_VSCROLL 0x00200000UL
#define WS_HSCROLL 0x00100000UL
#define WS_SYSMENU 0x00080000UL
#define WS_THICKFRAME 0x00040000UL
#define WS_MINIMIZEBOX 0x00020000UL
#define WS_MAXIMIZEBOX 0x00010000UL
#define WS_EX_CLIENTEDGE 0x00000200UL
#define MDIS_ALLCHILDSTYLES 0x0001UL
#define CW_USEDEFAULT ((int) 0x80000000)
#define GWL_STYLE (-16)
#define SW_HIDE 0
#define SW_SHOWNORMAL 1
#define SW_SHOWMAXIMIZED 3
#define SW_SHOW 5
#define SW_MINIMIZE 6
#define SW_SHOWNA 8
#define SW_RESTORE 9
#define HWND_BOTTOM ((void *) 1)
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define SWP_SHOWWINDOW 0x0040U
#define SB_LINEDOWN 1U
#define SB_ENDSCROLL 8U
#define SC_MINIMIZE 0xF020U
#define SC_MOVE 0xF010U
#define SC_MAXIMIZE 0xF030U
#define SC_NEXTWINDOW 0xF040U
#define SC_KEYMENU 0xF100U
#define SC_CLOSE 0xF060U
#define PM_REMOVE 0x0001U
#define MF_STRING 0x0000U
#define MF_GRAYED 0x0001U
#define MF_POPUP 0x0010U
#define MF_SEPARATOR 0x0800U
#define MF_SYSMENU 0x2000U
#define MENU_CLOSED 0xFFFFU
#define MF_BYCOMMAND 0x0000U
#define MIIM_TYPE 0x0010U
#define NO_ITEM 0xFFFFFFFFU
#define COLOR_APPWORKSPACE 12
#define COLOR_WINDOW 5
#define IDCANCEL 2U
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_ESCAPE 0x1B
#define VK_LEFT 0x25
#define VK_RIGHT 0x27
#define VK_F4 0x73U
#define VK_F6 0x75U
#define KEYEVENTF_EXTENDEDKEY 0x0001UL
#define KEYEVENTF_KEYUP 0x0002UL
#define WH_CBT 5
#define HCBT_CREATEWND 3
#define HSHELL_REDRAW 6U
#define SPI_SETMINIMIZEDMETRICS 0x002CU
#define ARW_BOTTOMLEFT 0
#define ARW_HIDE 8
#define LISTEN 3UL
#define FORGET 0UL

/* The pictures of the bar's items: HBMMENU_MBAR_RESTORE, _CLOSE_D and _MINIMIZE_D. */
#define PICTURE_RESTORE 2UL
#define PICTURE_CLOSE_GRAYED 6UL
#define PICTURE_MINIMIZE_GRAYED 7UL

#define FIRST_CHILD 500U
#define ID_PROGRAM 100U
/* The items of the program's own Window menu, a separator among them. */
#define OWN_ITEMS 3
#define BARS (WS_HSCROLL | WS_VSCROLL)
#define ANY_STYLE (WS_VISIBLE | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME)
#define BOX_TIMER 1U
#define BOX_LIST 100
#define MANY 11
#define PARAM 0x5A5AL
#define LATE_CLASS "F95_RULES_L"

/* What the child watched heard. */
typedef struct
{
    int captions_activated;
    int commands;
    int drags;
    int placed;
    int moved;
    /* -1 until it is told that it is the active one no more; then whether it was in sight. */
    int seen_leaving;
    int asked;
    unsigned int first_flags;
    /* The client's scroll bars at its last WM_MOVE. */
    unsigned long bars;
} Heard;

static void *frame;
static void *client;
static void *bar;
static void *window_menu;
/* A second top-level window, which hears what the shell is told. */
static void *other;
static unsigned int shellhook;
static int frame_redraws;
static void *watched;
static int watch_next;
static Heard heard;
/* The child whose answer to losing its caption is no. */
static void *refusing;
/* Set, the child watched lets the queue run the next time it is asked about a placement. */
static int pumps;
/* What the child watched does at its next WM_SIZE with the class of the one being made. */
typedef enum
{
    KeepClass,
    DropClass,
    ChangeClass
} class_step_t;
static class_step_t class_step;
static int late_refuses;
/* The places of the bar selected one after the other, a digit each, the system menu's 9. */
static unsigned long places;
static long hooked_param;
static long box_lines;
static int stack_balanced = 1;

/* The caller's own variable keeps the stack pointer: these calls come back in. */
#define CALL(before, expression)                                                                   \
    (before = app_stack_pointer(), (expression));                                                  \
    stack_balanced = stack_balanced && before == app_stack_pointer()

#define HELD(expression) held_at(__LINE__, (expression) != 0)

static int held_at(unsigned long line, int held)
{
    static const char words[] = " did not hold\r\n";
    char number[11];
    unsigned long written;

    if (!held) {
        app_dec(line, number);
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), number, app_strlen(number), &written, 0);
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), words, sizeof(words) - 1, &written, 0);
    }

    return held;
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

/* The keys are taken, and no window hears of them. */
static void drain(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, WM_KEYDOWN, WM_SYSKEYUP, PM_REMOVE)) {
    }
}

/* A shell is told of windows only while the minimized ones are hidden. */
static void hide_minimized(int how)
{
    MINIMIZEDMETRICS metrics;

    app_fill(&metrics, 0, sizeof(metrics));
    metrics.cbSize = sizeof(metrics);
    metrics.iWidth = 154;
    metrics.iArrange = how;
    SystemParametersInfoA(SPI_SETMINIMIZEDMETRICS, sizeof(metrics), &metrics, 0);
}

static unsigned long style_of(void *hwnd)
{
    return (unsigned long) GetWindowLongA(hwnd, GWL_STYLE);
}

static unsigned long bars(void)
{
    return style_of(client) & BARS;
}

static void watch(void *child)
{
    app_fill(&heard, 0, sizeof(heard));
    heard.seen_leaving = -1;
    watched = child;
}

static long __stdcall other_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == shellhook && wparam == HSHELL_REDRAW && (void *) lparam == frame) {
        frame_redraws++;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* The timer looks into the "Select Window" box while it is open, and closes it. */
static long __stdcall frame_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    unsigned long before;
    long answer;

    if (message == WM_TIMER && wparam == BOX_TIMER) {
        void *box = FindWindowA("#32770", "Select Window");

        if (box != 0) {
            KillTimer(hwnd, BOX_TIMER);
            box_lines = SendMessageA(GetDlgItem(box, BOX_LIST), LB_GETCOUNT, 0, 0);
            PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        }
        return 0;
    }
    if (message == WM_MENUSELECT && wparam >> 16 != MENU_CLOSED) {
        places = places * 10 + ((wparam >> 16 & MF_SYSMENU) != 0 ? 9 : wparam & 0xFFFFU);
    }
    CALL(before, answer = DefFrameProcA(hwnd, client, message, wparam, lparam));

    return answer;
}

static int register_class(const char *name, void *procedure)
{
    WNDCLASSA window_class;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpfnWndProc = procedure;
    window_class.lpszClassName = name;

    return RegisterClassA(&window_class) != 0;
}

/* A child that lets itself be made or not. */
static long __stdcall late_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_NCCREATE && late_refuses) {
        return 0;
    }

    return DefMDIChildProcA(hwnd, message, wparam, lparam);
}

/* The class of that name once it was registered anew. */
static long __stdcall anew_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    return message == WM_ASKED ? PARAM : DefMDIChildProcA(hwnd, message, wparam, lparam);
}

static void step_class(void)
{
    if (class_step != KeepClass) {
        UnregisterClassA(LATE_CLASS, GetModuleHandleA(0));
    }
    if (class_step == ChangeClass) {
        register_class(LATE_CLASS, (void *) anew_proc);
    }
    class_step = KeepClass;
}

static void hear(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    switch (message) {
    case WM_SIZE:
        step_class();
        break;
    case WM_WINDOWPOSCHANGING:
        if (heard.asked++ == 0) {
            heard.first_flags = ((const WINDOWPOS *) lparam)->flags;
        }
        if (pumps) {
            pumps = 0;
            pump();
        }
        break;
    case WM_WINDOWPOSCHANGED:
        heard.placed++;
        break;
    case WM_MOVE:
        heard.moved++;
        heard.bars = bars();
        break;
    case WM_NCACTIVATE:
        heard.captions_activated += wparam != 0;
        break;
    case WM_SYSCOMMAND:
        heard.commands++;
        break;
    case WM_ENTERSIZEMOVE:
        heard.drags++;
        break;
    case WM_MDIACTIVATE:
        if ((void *) wparam == hwnd) {
            heard.seen_leaving = IsWindowVisible(hwnd);
        }
        break;
    default:
        break;
    }
}

static long __stdcall child_proc(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    unsigned long before;
    long answer;

    if (message == WM_CREATE && watch_next) {
        watch_next = 0;
        watch(hwnd);
    }
    if (hwnd == watched) {
        hear(hwnd, message, wparam, lparam);
    }
    if (hwnd == refusing && message == WM_NCACTIVATE && wparam == 0) {
        return 0;
    }
    CALL(before, answer = DefMDIChildProcA(hwnd, message, wparam, lparam));

    return answer;
}

/* A hook finds what a child is made with where the CREATESTRUCT it is handed points. */
static long __stdcall cbt_proc(int code, unsigned int wparam, long lparam)
{
    if (code == HCBT_CREATEWND) {
        const CREATESTRUCTA *made = ((const CBT_CREATEWNDA *) lparam)->lpcs;

        hooked_param = ((const MDICREATESTRUCTA *) made->lpCreateParams)->lParam;
    }

    return 0;
}

/* A hook that lets no window be made. */
static long __stdcall refuse_proc(int code, unsigned int wparam, long lparam)
{
    (void) wparam;
    (void) lparam;

    return code == HCBT_CREATEWND;
}

static void open_frame(unsigned long client_style)
{
    CLIENTCREATESTRUCT create;
    void *instance = GetModuleHandleA(0);
    void *file = CreatePopupMenu();

    window_menu = CreatePopupMenu();
    bar = CreateMenu();
    AppendMenuA(file, MF_STRING, ID_PROGRAM, "E&xit");
    AppendMenuA(window_menu, MF_STRING, 110, "&Tile");
    AppendMenuA(window_menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(window_menu, MF_STRING, 111, "&Arrange");
    AppendMenuA(bar, MF_POPUP, (unsigned int) file, "&File");
    AppendMenuA(bar, MF_POPUP, (unsigned int) window_menu, "&Window");
    client = 0;
    frame = CreateWindowExA(0, "F95_RULES_F", "frame", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 20,
                            20, 560, 400, 0, bar, instance, 0);
    create.hWindowMenu = window_menu;
    create.idFirstChild = FIRST_CHILD;
    client = CreateWindowExA(WS_EX_CLIENTEDGE, "MDICLIENT", 0,
                             WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | client_style, 0, 0, 0, 0,
                             frame, (void *) 1, instance, &create);
    ShowWindow(frame, SW_SHOW);
    SetActiveWindow(frame);
    watch(0);
    refusing = 0;
    pump();
}

static void close_frame(void)
{
    watch(0);
    refusing = 0;
    DestroyWindow(frame);
    pump();
}

static void *make_at(const char *title, unsigned long style, int x, int y, int width, int height)
{
    unsigned long before;
    void *child;

    CALL(before, child = CreateMDIWindowA("F95_RULES_C", title, style, x, y, width, height, client,
                                          GetModuleHandleA(0), PARAM));

    return child;
}

static void *make(const char *title, unsigned long style)
{
    return make_at(title, style, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT);
}

static long ask(unsigned int message, void *child)
{
    long answer = SendMessageA(client, message, (unsigned int) child, 0);

    pump();

    return answer;
}

static void *active(void)
{
    return (void *) SendMessageA(client, WM_MDIGETACTIVE, 0, 0);
}

static int maximized(void)
{
    int is_maximized = 0;

    SendMessageA(client, WM_MDIGETACTIVE, 0, (long) &is_maximized);

    return is_maximized;
}

/* A child's place in the client. */
static RECT place_of(void *child)
{
    RECT place;
    POINT origin = {0, 0};

    GetWindowRect(child, &place);
    ClientToScreen(client, &origin);
    place.left -= origin.x;
    place.right -= origin.x;
    place.top -= origin.y;
    place.bottom -= origin.y;

    return place;
}

static void move_to(void *child, int x, int y)
{
    SetWindowPos(child, 0, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static unsigned long pixel_of(int x, int y)
{
    POINT at = {x, y};
    void *screen = GetDC(0);
    unsigned long color;

    ClientToScreen(client, &at);
    color = GetPixel(screen, at.x, at.y);
    ReleaseDC(0, screen);

    return color;
}

/*
 * The bars are reckoned with the room they take given back, from the children
 * in sight, and not while the client places them itself.
 */
static int check_bars(void)
{
    RECT inside;
    void *small;
    void *whole;
    int held = 1;

    open_frame(BARS);
    GetClientRect(client, &inside);
    small = make_at("small", 0, 0, 0, 200, 100);
    whole = make_at("whole", 0, 0, 0, inside.right, inside.bottom);
    pump();
    held &= HELD(bars() == 0);
    move_to(small, 400, 300);
    pump();
    held &= HELD(bars() == BARS);
    move_to(small, 0, 0);
    pump();
    held &= HELD(bars() == 0);

    move_to(small, 400, 300);
    pump();
    ShowWindow(small, SW_HIDE);
    SetWindowPos(whole, 0, 0, 0, inside.right - 40, inside.bottom - 40,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    pump();
    held &= HELD(bars() == 0);

    ShowWindow(small, SW_SHOWNA);
    move_to(small, 401, 300);
    pump();
    held &= HELD(bars() == BARS);
    ask(WM_MDITILE, 0);
    held &= HELD(bars() == 0);

    move_to(small, 400, 300);
    watch(whole);
    pumps = 1;
    SendMessageA(client, WM_MDITILE, 0, 0);
    held &= HELD(!pumps && bars() == 0);
    close_frame();

    return held;
}

/* A bar moves the children and erases behind them; let go, it is reckoned again. */
static int check_scrolled(void)
{
    RECT inside;
    RECT before;
    RECT after;
    void *middle;
    int index;
    int held = 1;

    open_frame(BARS);
    GetClientRect(client, &inside);
    make_at("edge", 0, inside.right - 100, 0, 200, 100);
    middle = make_at("middle", 0, 150, 150, 120, 80);
    pump();
    held &= HELD(bars() == WS_HSCROLL);
    before = place_of(middle);
    SendMessageA(client, WM_HSCROLL, SB_LINEDOWN, 0);
    after = place_of(middle);
    held &= HELD(after.left == before.left - 24 && after.right == before.right - 24 &&
                 after.top == before.top && after.bottom == before.bottom);
    pump();
    held &= HELD(pixel_of(after.right + 4, after.top + 40) == GetSysColor(COLOR_APPWORKSPACE));

    for (index = 1; index < 13; index++) {
        SendMessageA(client, WM_HSCROLL, SB_LINEDOWN, 0);
    }
    pump();
    held &= HELD(bars() == WS_HSCROLL);
    SendMessageA(client, WM_HSCROLL, SB_ENDSCROLL, 0);
    held &= HELD(bars() == 0);
    close_frame();

    return held;
}

/* The bars go before the icons are arranged; a hidden icon takes no place. */
static int check_icons(void)
{
    RECT inside;
    RECT place;
    void *first;
    void *second;
    int held = 1;

    open_frame(BARS);
    GetClientRect(client, &inside);
    first = make("first", 0);
    second = make("second", 0);
    make_at("third", 0, 0, 0, 200, 100);
    ShowWindow(second, SW_MINIMIZE);
    ShowWindow(first, SW_MINIMIZE);
    ShowWindow(second, SW_HIDE);
    pump();
    move_to(first, inside.right + 50, 10);
    pump();
    held &= HELD(bars() != 0);
    watch(first);
    ask(WM_MDIICONARRANGE, 0);
    place = place_of(first);
    held &= HELD(place.left == 0 && place.bottom == inside.bottom);
    held &= HELD(heard.moved != 0 && heard.bars == 0);
    close_frame();

    return held;
}

/*
 * The Window menu keeps the program's own items: a separator the list does not
 * follow is the program's, a disabled child has no line, a hidden one only in
 * a client whose children are never made so; and the list goes with the client.
 */
static int check_listed(void)
{
    void *children[3];
    void *popup;
    int index;
    int held = 1;

    open_frame(0);
    ask(WM_MDIREFRESHMENU, 0);
    held &= HELD(GetMenuItemCount(window_menu) == OWN_ITEMS);
    for (index = 0; index < 3; index++) {
        children[index] = make("child", 0);
    }
    held &= HELD(GetMenuItemCount(window_menu) == OWN_ITEMS + 4);
    EnableWindow(children[1], 0);
    ShowWindow(children[0], SW_HIDE);
    ask(WM_MDIREFRESHMENU, 0);
    held &= HELD(GetMenuItemCount(window_menu) == OWN_ITEMS + 3);

    popup = CreatePopupMenu();
    AppendMenuA(popup, MF_STRING, 120, "&Cascade");
    SendMessageA(client, WM_MDISETMENU, 0, (long) popup);
    held &= HELD(GetSubMenu(bar, 1) == popup && GetMenuItemCount(popup) == 4 &&
                 GetMenuItemCount(window_menu) == OWN_ITEMS);
    DestroyMenu(window_menu);
    DestroyWindow(client);
    held &= HELD(GetMenuItemCount(popup) == 1);
    close_frame();

    open_frame(MDIS_ALLCHILDSTYLES);
    make("shown", ANY_STYLE);
    make("hidden", WS_CAPTION);
    ask(WM_MDIREFRESHMENU, 0);
    held &= HELD(GetMenuItemCount(window_menu) == OWN_ITEMS + 2);
    close_frame();

    return held;
}

static unsigned long picture_at(void *menu, unsigned int position)
{
    MENUITEMINFOA item;

    app_fill(&item, 0, sizeof(item));
    item.cbSize = sizeof(item);
    item.fMask = MIIM_TYPE;
    GetMenuItemInfoA(menu, position, 1, &item);

    return (unsigned long) item.dwTypeData;
}

/*
 * A maximized child's buttons in the bar: grayed where it has no use for them,
 * gone over to the bar that takes this one's place, and never taken for the
 * program's own items. Its own caption is without them meanwhile, and the
 * shell hears of the frame's new title.
 */
static int check_bar(void)
{
    void *child;
    void *plain;
    void *lone;
    int held = 1;

    open_frame(MDIS_ALLCHILDSTYLES);
    child = make("child", ANY_STYLE | WS_MAXIMIZEBOX);
    EnableMenuItem(GetSystemMenu(child, 0), SC_CLOSE, MF_GRAYED);
    hide_minimized(ARW_HIDE);
    RegisterShellHook(other, LISTEN);
    pump();
    frame_redraws = 0;
    ask(WM_MDIMAXIMIZE, child);
    held &= HELD(frame_redraws != 0);
    RegisterShellHook(other, FORGET);
    hide_minimized(ARW_BOTTOMLEFT);
    held &= HELD(GetMenuItemCount(bar) == 6);
    held &= HELD(picture_at(bar, 3) == PICTURE_MINIMIZE_GRAYED &&
                 picture_at(bar, 4) == PICTURE_RESTORE &&
                 picture_at(bar, 5) == PICTURE_CLOSE_GRAYED);
    held &= HELD((style_of(child) & WS_SYSMENU) == 0);

    lone = CreateMenu();
    AppendMenuA(lone, MF_STRING, 130, "&Only");
    SendMessageA(client, WM_MDISETMENU, (unsigned int) lone, (long) window_menu);
    held &= HELD(GetMenuItemCount(lone) == 5 && GetMenuItemCount(bar) == 2);
    ask(WM_MDIRESTORE, child);
    held &= HELD(GetMenuItemCount(lone) == 1 && (style_of(child) & WS_SYSMENU) != 0);
    SendMessageA(client, WM_MDISETMENU, (unsigned int) bar, (long) window_menu);
    DestroyMenu(lone);

    plain = make("plain", (ANY_STYLE | WS_MAXIMIZEBOX) & ~WS_SYSMENU);
    AppendMenuA(bar, MF_STRING, SC_CLOSE, "&Close");
    ask(WM_MDIMAXIMIZE, plain);
    held &= HELD(IsZoomed(plain) && GetMenuItemCount(bar) == 3);
    ask(WM_MDIRESTORE, plain);
    held &= HELD(!IsZoomed(plain) && GetMenuItemCount(bar) == 3);
    close_frame();

    return held;
}

/*
 * A child may refuse to be the active one no more, but only while its frame is
 * the active window, and only then is the new one's caption activated or the
 * topmost child brought in for one that becomes an icon. One opened from its
 * icon brings its frame forward, unless that is an icon itself. A disabled
 * child is never the active one.
 */
static int check_activated(void)
{
    void *first;
    void *second;
    void *third;
    int held = 1;

    open_frame(0);
    first = make("first", 0);
    second = make("second", 0);
    third = make("third", 0);
    pump();
    EnableWindow(second, 0);
    ask(WM_MDIACTIVATE, second);
    held &= HELD(active() == third);
    EnableWindow(second, 1);

    refusing = third;
    ask(WM_MDIACTIVATE, first);
    held &= HELD(active() == third);
    SetActiveWindow(other);
    watch(first);
    ask(WM_MDIACTIVATE, first);
    held &= HELD(active() == first && heard.captions_activated == 0);
    refusing = 0;
    ShowWindow(first, SW_MINIMIZE);
    pump();
    held &= HELD(IsIconic(first) && active() == first);
    ShowWindow(first, SW_RESTORE);
    held &= HELD(SetActiveWindow(frame) == frame && GetFocus() == first);
    ShowWindow(first, SW_MINIMIZE);
    ShowWindow(frame, SW_MINIMIZE);
    SetActiveWindow(other);
    ShowWindow(first, SW_RESTORE);
    held &= HELD(!IsIconic(first) && SetActiveWindow(frame) == other);
    close_frame();

    open_frame(0);
    first = make("first", 0);
    second = make("second", 0);
    third = make("third", 0);
    ShowWindow(second, SW_HIDE);
    ShowWindow(third, SW_MINIMIZE);
    pump();
    held &= HELD(active() == first);
    close_frame();

    return held;
}

/* The turns pass by hidden and disabled children, both ways, and come round again. */
static int check_turns(void)
{
    void *children[4];
    int index;
    int held = 1;

    open_frame(0);
    for (index = 0; index < 4; index++) {
        children[index] = make("child", 0);
    }
    pump();
    ShowWindow(children[2], SW_HIDE);
    ask(WM_MDINEXT, 0);
    held &= HELD(active() == children[1]);
    EnableWindow(children[0], 0);
    ask(WM_MDINEXT, 0);
    held &= HELD(active() == children[3]);

    /* From the top down now: 3, 2, 0, 1. */
    ShowWindow(children[2], SW_SHOWNA);
    EnableWindow(children[0], 1);
    SendMessageA(client, WM_MDINEXT, (unsigned int) children[0], 1);
    held &= HELD(active() == children[2]);

    /* The active one at the bottom is followed by the one on top. */
    SetWindowPos(children[2], HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    held &= HELD(active() == children[2]);
    ask(WM_MDINEXT, 0);
    held &= HELD(active() == children[3]);
    close_frame();

    return held;
}

/* The last child is out of sight before it hears that it is active no more; the client's then is the focus. */
static int check_last(void)
{
    void *last;
    void *tool;
    int held = 1;

    open_frame(0);
    last = make("last", 0);
    tool = CreateWindowExA(0, "BUTTON", "tool", WS_CHILD | WS_VISIBLE, 0, 0, 20, 20, frame,
                           (void *) 7, GetModuleHandleA(0), 0);
    SetFocus(tool);
    watch(last);
    ask(WM_MDIDESTROY, last);
    held &= HELD(!IsWindow(last) && heard.seen_leaving == 0);
    held &= HELD(active() == 0 && GetFocus() == client);
    close_frame();

    return held;
}

/*
 * What a child is made with. A client for any style takes it as it is, a
 * pop-up's excepted; a size of nothing is the default one; an icon made beside
 * an active child does not take its place, and one made maximized is that
 * before it is shown.
 */
static int check_made(void)
{
    RECT inside;
    RECT child;
    RECT flat;
    void *hook;
    void *normal;
    void *made;
    int held = 1;

    open_frame(MDIS_ALLCHILDSTYLES);
    made = make("caption", WS_CAPTION);
    held &= HELD(style_of(made) == (WS_CHILD | WS_CLIPSIBLINGS | WS_CAPTION));
    held &= HELD(make("popup", WS_POPUP | WS_VISIBLE) == 0);
    normal = make("normal", ANY_STYLE | WS_MAXIMIZEBOX);
    ask(WM_MDIMAXIMIZE, normal);
    make("hidden", WS_CAPTION);
    pump();
    held &= HELD(maximized() && IsZoomed(normal));
    close_frame();

    open_frame(0);
    hooked_param = 0;
    hook = SetWindowsHookExA(WH_CBT, (void *) cbt_proc, 0, GetCurrentThreadId());
    normal = make("normal", 0);
    UnhookWindowsHookEx(hook);
    held &= HELD(hooked_param == PARAM);
    child = place_of(normal);
    made = make_at("flat", 0, 10, 10, 0, 0);
    flat = place_of(made);
    held &= HELD(flat.left == 10 && flat.top == 10 &&
                 flat.right - flat.left == child.right - child.left &&
                 flat.bottom - flat.top == child.bottom - child.top);
    held &= HELD(GetMenuState(GetSystemMenu(made, 0), SC_NEXTWINDOW, MF_BYCOMMAND) != NO_ITEM);

    watch_next = 1;
    normal = made;
    made = make("icon", WS_MINIMIZE);
    pump();
    held &= HELD(IsIconic(made) && active() == normal);
    held &= HELD((heard.first_flags & SWP_SHOWWINDOW) == 0);

    watch_next = 1;
    made = make("large", WS_MAXIMIZE);
    pump();
    GetClientRect(client, &inside);
    GetClientRect(made, &child);
    held &= HELD(IsZoomed(made) && active() == made && child.right == inside.right &&
                 child.bottom == inside.bottom);
    held &= HELD((heard.first_flags & SWP_NOACTIVATE) != 0);
    close_frame();

    return held;
}

static void *make_late(void)
{
    return CreateMDIWindowA(LATE_CLASS, "late", 0, 0, 0, 200, 100, client, GetModuleHandleA(0), 0);
}

/*
 * A new child has the maximized one put back first, and its class is looked
 * for only then: dropped by the one put back, it makes no window, and
 * registered anew, it is the new one. With no window made the first child is
 * maximized again, as Windows 95 leaves it.
 */
static int check_late(void)
{
    void *first;
    void *late;
    int held = 1;

    open_frame(0);
    first = make("first", 0);
    ask(WM_MDIMAXIMIZE, first);
    held &= HELD(register_class(LATE_CLASS, (void *) late_proc));
    watch(first);
    class_step = DropClass;
    held &= HELD(make_late() == 0 && class_step == KeepClass);
    held &= HELD(IsZoomed(first) && maximized() && active() == first);

    held &= HELD(register_class(LATE_CLASS, (void *) late_proc));
    late_refuses = 1;
    held &= HELD(make_late() == 0 && IsZoomed(first) && maximized() && active() == first);
    late_refuses = 0;

    class_step = ChangeClass;
    late = make_late();
    held &= HELD(late != 0 && SendMessageA(late, WM_ASKED, 0, 0) == PARAM);
    held &= HELD(!IsZoomed(first) && active() == late);
    close_frame();
    held &= HELD(UnregisterClassA(LATE_CLASS, GetModuleHandleA(0)));

    return held;
}

/*
 * A maximized child follows its client's size, is not moved, and has its frame
 * maximized for it; the one activated instead is maximized in its place, if it
 * may be, and the first goes back to what it was, an icon if it was one. Any
 * other window's child fills that window's client, its frame just outside.
 */
static int check_maximized(void)
{
    RECT inside;
    RECT child;
    void *plain;
    void *normal;
    void *fixed;
    void *icon;
    int held = 1;

    open_frame(MDIS_ALLCHILDSTYLES);
    normal = make("normal", ANY_STYLE | WS_MAXIMIZEBOX);
    fixed = make("fixed", ANY_STYLE);
    icon = make("icon", ANY_STYLE | WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
    ask(WM_MDIMAXIMIZE, fixed);
    held &= HELD(!IsZoomed(fixed));

    ask(WM_MDIMAXIMIZE, normal);
    SetWindowPos(frame, 0, 0, 0, 600, 430, SWP_NOMOVE | SWP_NOZORDER);
    pump();
    GetClientRect(client, &inside);
    GetClientRect(normal, &child);
    held &= HELD(IsZoomed(normal) && child.right == inside.right && child.bottom == inside.bottom);

    /* Were it moved, the key would end that at once. */
    keybd_event(VK_ESCAPE, 1, 0, 0);
    keybd_event(VK_ESCAPE, 1, KEYEVENTF_KEYUP, 0);
    watch(normal);
    SendMessageA(normal, WM_SYSCOMMAND, SC_MOVE, 0);
    held &= HELD(heard.commands == 1 && heard.drags == 0);
    drain();
    SendMessageA(normal, WM_SYSCOMMAND, SC_MAXIMIZE, 0);
    held &= HELD(IsZoomed(frame) && IsZoomed(normal));
    ShowWindow(frame, SW_RESTORE);
    pump();

    ask(WM_MDIACTIVATE, fixed);
    held &= HELD(active() == fixed && !IsZoomed(fixed) && !IsZoomed(normal) && !maximized());

    ShowWindow(icon, SW_MINIMIZE);
    ask(WM_MDIMAXIMIZE, icon);
    held &= HELD(IsZoomed(icon) && active() == icon);
    ask(WM_MDIACTIVATE, normal);
    held &= HELD(IsZoomed(normal) && active() == normal && IsIconic(icon));

    plain = CreateWindowExA(0, "F95_RULES_O", "plain", WS_CHILD | WS_VISIBLE | WS_THICKFRAME, 10,
                            10, 60, 60, frame, 0, GetModuleHandleA(0), 0);
    ShowWindow(plain, SW_SHOWMAXIMIZED);
    GetClientRect(frame, &inside);
    GetClientRect(plain, &child);
    held &= HELD(IsZoomed(plain) && child.right == inside.right && child.bottom == inside.bottom);
    close_frame();

    return held;
}

/* What is no child of the client's is left alone; a right press activates nothing. */
static int check_asked(void)
{
    void *first;
    void *second;
    int held = 1;

    open_frame(0);
    first = make_at("first", 0, 0, 0, 100, 100);
    second = make_at("second", 0, 200, 0, 100, 100);
    ask(WM_MDIMAXIMIZE, other);
    held &= HELD(!IsZoomed(other));
    SendMessageA(client, WM_PARENTNOTIFY, WM_RBUTTONDOWN, (50L << 16) | 50L);
    held &= HELD(active() == second);
    SendMessageA(client, WM_PARENTNOTIFY, WM_LBUTTONDOWN, (50L << 16) | 50L);
    held &= HELD(active() == first);
    close_frame();

    return held;
}

/*
 * The frame's commands: a line of the list opens its child from its icon; the
 * system commands are the maximized child's, no other id and none it has no
 * box for; Alt+- finds nothing in a minimized frame; and the box of all the
 * children leaves out those the turns pass by, and one that a hook refuses
 * leaves the frame enabled.
 */
static int check_commands(void)
{
    void *children[MANY];
    void *lone;
    void *hook;
    int index;
    int held = 1;

    open_frame(0);
    for (index = 0; index < MANY; index++) {
        children[index] = make("child", 0);
    }
    ShowWindow(children[1], SW_MINIMIZE);
    SendMessageA(frame, WM_COMMAND, FIRST_CHILD + 1, 0);
    pump();
    held &= HELD(!IsIconic(children[1]) && active() == children[1]);
    ShowWindow(children[2], SW_HIDE);
    box_lines = 0;
    SetTimer(frame, BOX_TIMER, 30, 0);
    SendMessageA(frame, WM_COMMAND, FIRST_CHILD + 9, 0);
    held &= HELD(box_lines == MANY - 1);
    box_lines = 0;
    SetTimer(frame, BOX_TIMER, 30, 0);
    hook = SetWindowsHookExA(WH_CBT, (void *) refuse_proc, 0, GetCurrentThreadId());
    SendMessageA(frame, WM_COMMAND, FIRST_CHILD + 9, 0);
    UnhookWindowsHookEx(hook);
    KillTimer(frame, BOX_TIMER);
    held &= HELD(box_lines == 0 && (style_of(frame) & WS_DISABLED) == 0);
    close_frame();

    open_frame(MDIS_ALLCHILDSTYLES);
    lone = make("lone", ANY_STYLE | WS_MAXIMIZEBOX);
    ask(WM_MDIMAXIMIZE, lone);
    watch(lone);
    SendMessageA(frame, WM_COMMAND, ID_PROGRAM, 0);
    SendMessageA(frame, WM_COMMAND, SC_MINIMIZE, 0);
    held &= HELD(heard.commands == 0 && IsZoomed(lone));
    held &= HELD(((unsigned long) SendMessageA(frame, WM_MENUCHAR, '-', 0) >> 16) == 2);
    ShowWindow(frame, SW_MINIMIZE);
    pump();
    held &= HELD(((unsigned long) SendMessageA(frame, WM_MENUCHAR, '-', 0) >> 16) == 0);
    ShowWindow(frame, SW_RESTORE);
    pump();
    close_frame();

    return held;
}

static int translated(unsigned int message, unsigned int vk)
{
    MSG key;

    app_fill(&key, 0, sizeof(key));
    key.hwnd = active();
    key.message = message;
    key.wParam = vk;
    key.lParam = 1;

    return TranslateMDISysAccel(client, &key);
}

/* With Alt held too the client's keys are not its own, nor for a disabled child. */
static void press(unsigned char vk, unsigned long flags)
{
    keybd_event(vk, 1, flags, 0);
    keybd_event(vk, 1, flags | KEYEVENTF_KEYUP, 0);
}

/* Left and Right along a bar with a maximized child's icon, two menus, and its three buttons. */
static int check_arrows(void)
{
    places = 0;
    press(VK_LEFT, KEYEVENTF_EXTENDEDKEY);
    press(VK_LEFT, KEYEVENTF_EXTENDEDKEY);
    press(VK_RIGHT, KEYEVENTF_EXTENDEDKEY);
    press(VK_RIGHT, KEYEVENTF_EXTENDEDKEY);
    press(VK_ESCAPE, 0);
    SendMessageA(frame, WM_SYSCOMMAND, SC_KEYMENU, 0);
    drain();

    return HELD(places == 9290);
}

static int check_keys(void)
{
    void *second;
    int held = 1;

    open_frame(0);
    make("first", 0);
    second = make("second", 0);
    pump();
    keybd_event(VK_CONTROL, 0x1D, 0, 0);
    keybd_event(VK_MENU, 0x38, 0, 0);
    drain();
    held &= HELD(!translated(WM_SYSKEYDOWN, VK_F6) && active() == second);
    keybd_event(VK_MENU, 0x38, KEYEVENTF_KEYUP, 0);
    drain();
    EnableWindow(second, 0);
    held &= HELD(!translated(WM_KEYDOWN, VK_F4) && IsWindow(second));
    EnableWindow(second, 1);
    held &= HELD(translated(WM_KEYDOWN, VK_F6) && active() != second);
    keybd_event(VK_CONTROL, 0x1D, KEYEVENTF_KEYUP, 0);
    drain();
    ask(WM_MDIMAXIMIZE, second);
    held &= check_arrows();
    close_frame();

    return held;
}

/* A maximized child is restored before a cascade; one with no sizing border is only moved. */
static int check_arranged(void)
{
    RECT before;
    RECT after;
    void *large;
    void *fixed;
    int held = 1;

    open_frame(MDIS_ALLCHILDSTYLES);
    fixed = make("fixed", WS_VISIBLE | WS_CAPTION);
    large = make("large", ANY_STYLE | WS_MAXIMIZEBOX);
    ask(WM_MDIMAXIMIZE, large);
    before = place_of(fixed);
    watch(fixed);
    ask(WM_MDITILE, 0);
    after = place_of(fixed);
    held &= HELD(!IsZoomed(large) && !maximized());
    held &= HELD(heard.asked != 0 && (heard.first_flags & SWP_NOSIZE) != 0 &&
                 after.right - after.left == before.right - before.left);
    close_frame();

    return held;
}

/* In a client that does not clip its children, one brought up is told so once. */
static int check_raised(void)
{
    void *first;
    int held = 1;

    open_frame(0);
    DestroyWindow(client);
    client = CreateWindowExA(WS_EX_CLIENTEDGE, "MDICLIENT", 0, WS_CHILD | WS_VISIBLE, 0, 0, 500,
                             300, frame, (void *) 1, GetModuleHandleA(0), 0);
    first = make("first", 0);
    make("second", 0);
    pump();
    watch(first);
    ask(WM_MDIACTIVATE, first);
    held &= HELD(active() == first && heard.placed == 1);
    close_frame();

    return held;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    register_class("F95_RULES_F", (void *) frame_proc);
    register_class("F95_RULES_C", (void *) child_proc);
    register_class("F95_RULES_O", (void *) other_proc);
    shellhook = RegisterWindowMessageA("SHELLHOOK");
    other = CreateWindowExA(0, "F95_RULES_O", "other", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 400, 380,
                            200, 80, 0, 0, GetModuleHandleA(0), 0);
    pump();

    checks |= check_bars() ? APP_GUI_MDI_RULES_BARS : 0;
    checks |= check_scrolled() ? APP_GUI_MDI_RULES_SCROLLED : 0;
    checks |= check_icons() ? APP_GUI_MDI_RULES_ICONS : 0;
    checks |= check_listed() ? APP_GUI_MDI_RULES_LISTED : 0;
    checks |= check_bar() ? APP_GUI_MDI_RULES_BAR : 0;
    checks |= check_activated() ? APP_GUI_MDI_RULES_ACTIVATED : 0;
    checks |= check_turns() ? APP_GUI_MDI_RULES_TURNS : 0;
    checks |= check_last() ? APP_GUI_MDI_RULES_LAST : 0;
    checks |= (check_made() & check_late()) ? APP_GUI_MDI_RULES_MADE : 0;
    checks |= check_maximized() ? APP_GUI_MDI_RULES_MAXIMIZED : 0;
    checks |= check_asked() ? APP_GUI_MDI_RULES_ASKED : 0;
    checks |= check_commands() ? APP_GUI_MDI_RULES_COMMANDS : 0;
    checks |= check_keys() ? APP_GUI_MDI_RULES_KEYS : 0;
    checks |= check_arranged() ? APP_GUI_MDI_RULES_ARRANGED : 0;
    checks |= check_raised() ? APP_GUI_MDI_RULES_RAISED : 0;
    checks |= stack_balanced ? APP_GUI_MDI_RULES_STACK_BALANCE : 0;
    DestroyWindow(other);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
