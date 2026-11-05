/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Owner draw and the static kinds as a frame to hold: a list box with three
 * items selected in it; an owner-drawn list box with the focus on its
 * selected row, an owner-drawn combo box and an owner-drawn button, each
 * drawn here; and a row of statics: an icon, a bitmap given to it, a black
 * rectangle, a grey frame, an etched line and frame, sunken text and an
 * owner-drawn one. The suite hashes the screen once everything has settled;
 * a timer then ends the program.
 */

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
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    unsigned int CtlType;
    unsigned int CtlID;
    unsigned int itemID;
    unsigned int itemWidth;
    unsigned int itemHeight;
    unsigned long itemData;
} MEASUREITEMSTRUCT;

typedef struct
{
    unsigned int CtlType;
    unsigned int CtlID;
    unsigned int itemID;
    unsigned int itemAction;
    unsigned int itemState;
    void *hwndItem;
    void *hDC;
    RECT rcItem;
    unsigned long itemData;
} DRAWITEMSTRUCT;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_BORDER 0x00800000UL
#define WS_VSCROLL 0x00200000UL
#define LBS_NOTIFY 0x0001UL
#define LBS_OWNERDRAWFIXED 0x0010UL
#define LBS_HASSTRINGS 0x0040UL
#define LBS_EXTENDEDSEL 0x0800UL
#define CBS_DROPDOWNLIST 0x0003UL
#define CBS_OWNERDRAWFIXED 0x0010UL
#define BS_OWNERDRAW 0x000BUL
#define SS_ICON 0x0003UL
#define SS_BLACKRECT 0x0004UL
#define SS_GRAYFRAME 0x0008UL
#define SS_OWNERDRAW 0x000DUL
#define SS_BITMAP 0x000EUL
#define SS_ETCHEDHORZ 0x0010UL
#define SS_ETCHEDFRAME 0x0012UL
#define SS_SUNKEN 0x1000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define COLOR_HIGHLIGHT 13
#define COLOR_BTNFACE 15
#define COLOR_BTNSHADOW 16
#define COLOR_BTNTEXT 18
#define ODT_BUTTON 4
#define ODS_SELECTED 0x0001U
#define ODS_FOCUS 0x0010U
#define WM_DESTROY 0x0002U
#define WM_DRAWITEM 0x002BU
#define WM_MEASUREITEM 0x002CU
#define WM_TIMER 0x0113U
#define LB_ADDSTRING 0x0180U
#define LB_SETCURSEL 0x0186U
#define LB_SELITEMRANGE 0x019BU
#define CB_ADDSTRING 0x0143U
#define CB_SETCURSEL 0x014EU
#define STM_SETIMAGE 0x0172U
#define IMAGE_BITMAP 0
#define OBM_CHECK 32760
#define SCENE_TIMER 1
#define SCENE_MS 1500
#define LIST_ID 1
#define OWNER_LIST_ID 2
#define COMBO_ID 3
#define BUTTON_ID 4
#define STATIC_ID 5

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall SetFocus(void *hWnd);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                     unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                               unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall TranslateMessage(const MSG *lpMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall DrawFocusRect(void *hDC, const RECT *lprc);
__declspec(dllimport) void *__stdcall LoadBitmapA(void *hInstance, const char *lpBitmapName);

/*
 * Every owner-drawn item is a fill by its state, a bar as long as its
 * number says, and the focus rectangle when it has the focus.
 */
static void draw_item(const DRAWITEMSTRUCT *item)
{
    RECT bar = item->rcItem;
    int number = (int) item->itemID >= 0 ? (int) item->itemID : 0;

    if (item->CtlType == ODT_BUTTON) {
        number = 5;
    }
    FillRect(item->hDC, &item->rcItem,
             (void *) ((item->itemState & ODS_SELECTED) != 0 ? COLOR_HIGHLIGHT + 1
                                                             : COLOR_WINDOW + 1));
    bar.left += 3;
    bar.top += 3;
    bar.right = bar.left + 6 + 8 * number;
    bar.bottom -= 3;
    FillRect(item->hDC, &bar, (void *) (COLOR_BTNSHADOW + 1));
    if ((item->itemState & ODS_FOCUS) != 0) {
        DrawFocusRect(item->hDC, &item->rcItem);
    }
}

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_MEASUREITEM) {
        MEASUREITEMSTRUCT *item = (MEASUREITEMSTRUCT *) lparam;

        item->itemHeight = item->CtlID == COMBO_ID && (int) item->itemID < 0 ? 20 : 18;
        return 1;
    }
    if (message == WM_DRAWITEM) {
        draw_item((const DRAWITEMSTRUCT *) lparam);
        return 1;
    }
    if (message == WM_TIMER) {
        DestroyWindow(window);
        return 0;
    }
    if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void *child(void *window, const char *class_name, const char *text, unsigned long style,
                   int x, int y, int width, int height, int id)
{
    void *made = CreateWindowExA(0, class_name, text, WS_CHILD | WS_VISIBLE | style, x, y, width,
                                 height, window, (void *) id, GetModuleHandleA(0), 0);

    if (made == 0) {
        ExitProcess(10 + (unsigned int) id);
    }
    return made;
}

void mainCRTStartup(void)
{
    static const char *const words[] = {"one", "two", "three", "four", "five", "six"};
    WNDCLASSA window_class;
    MSG message;
    void *window;
    void *list;
    void *owner_list;
    void *combo;
    void *bitmap_static;
    int index;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_BTNFACE + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "OwnerScene";
    if (RegisterClassA(&window_class) == 0) {
        ExitProcess(1);
    }

    window = CreateWindowExA(0, "OwnerScene", "Owner draw", WS_OVERLAPPEDWINDOW, 40, 40, 520,
                             230, 0, 0, GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(2);
    }

    list = child(window, "ListBox", "", WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_EXTENDEDSEL,
                 10, 10, 110, 100, LIST_ID);
    owner_list = child(window, "ListBox", "",
                       WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS,
                       130, 10, 110, 100, OWNER_LIST_ID);
    combo = child(window, "ComboBox", "", WS_VSCROLL | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED, 250,
                  10, 110, 120, COMBO_ID);
    child(window, "Button", "Owner", BS_OWNERDRAW, 370, 10, 80, 30, BUTTON_ID);
    for (index = 0; index < 6; index++) {
        SendMessageA(list, LB_ADDSTRING, 0, (long) words[index]);
        SendMessageA(owner_list, LB_ADDSTRING, 0, (long) words[index]);
    }
    for (index = 1; index <= 4; index++) {
        SendMessageA(combo, CB_ADDSTRING, 0, index);
    }
    SendMessageA(list, LB_SELITEMRANGE, 1, 1 | (3L << 16));
    SendMessageA(owner_list, LB_SETCURSEL, 2, 0);
    SendMessageA(combo, CB_SETCURSEL, 1, 0);

    child(window, "Static", "#32516", SS_ICON, 10, 125, 50, 50, 20);
    bitmap_static = child(window, "Static", "", SS_BITMAP, 70, 125, 50, 30, 21);
    child(window, "Static", "", SS_BLACKRECT, 130, 125, 40, 30, 22);
    child(window, "Static", "", SS_GRAYFRAME, 180, 125, 40, 30, 23);
    child(window, "Static", "", SS_ETCHEDHORZ, 230, 125, 50, 30, 24);
    child(window, "Static", "", SS_ETCHEDFRAME, 290, 125, 50, 30, 25);
    child(window, "Static", "Sunken", SS_SUNKEN, 350, 125, 60, 30, 26);
    child(window, "Static", "static", SS_OWNERDRAW, 420, 125, 70, 30, STATIC_ID);
    SendMessageA(bitmap_static, STM_SETIMAGE, IMAGE_BITMAP,
                 (long) LoadBitmapA(0, (const char *) OBM_CHECK));

    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    SetFocus(owner_list);
    SetTimer(window, SCENE_TIMER, SCENE_MS, 0);

    while (GetMessageA(&message, 0, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }

    ExitProcess(0);
}
