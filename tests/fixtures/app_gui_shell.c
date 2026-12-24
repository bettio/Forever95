/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The shell's user (ADR-220): it shows three windows of its own, starts
 * SHELL.EXE, finds its taskbar where Explorer's is (-2,452 to 642,482), the
 * work area it leaves and the ribbon on its Start button, starts a second
 * copy of itself from the Start menu's Programs with the mouse and the keys,
 * through the shortcut the disk holds to C:\WINDOWS\CHILD.EXE, brings the
 * first window and the copy's to the front with their taskbar buttons, finds
 * that the button of the window in front leaves it as it is (run 9's A04),
 * restores the copy's window minimized off the screen (ARW_HIDE) with its
 * button, finds that the button of a window its box has disabled brings the
 * box up, finds the topmost bar over a window moved onto it, chooses
 * Minimize All Windows, then Undo Minimize All, then Cascade from the band's
 * menu, which take the three windows with buttons and only those, finds the
 * tooltips of the Start button and the clock where Explorer puts them, opens
 * the Start menu with Ctrl+Esc over a window of its own and starts Run...
 * with R, and ends the shell, which gives minimized windows their desktop
 * place back. Four buttons share the bar, each in the order its window came;
 * a hidden window, a tool window and an owned one, made first, get none.
 * Started as CHILD.EXE, it is that second copy: a window that waits to be
 * closed. The bar's children come in Explorer's order, the Start button with
 * no text of its own, and a task button holds no text either (run 11's SHOTS
 * shotc, shotti). It reports in its exit status (ADR-029).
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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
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
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                unsigned int wMsgFilterMax);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax, unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void __stdcall PostQuitMessage(int nExitCode);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                long lParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
typedef struct
{
    long x;
    long y;
} POINT;

__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) void *__stdcall CreateIcon(void *hInstance, int nWidth, int nHeight,
                                                 unsigned char cPlanes, unsigned char cBitsPixel,
                                                 const unsigned char *lpbANDbits,
                                                 const unsigned char *lpbXORbits);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);
__declspec(dllimport) int __stdcall SetWindowTextA(void *hWnd, const char *lpString);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) void *__stdcall CreateFontA(int cHeight, int cWidth, int cEscapement,
                                                  int cOrientation, int cWeight,
                                                  unsigned long bItalic, unsigned long bUnderline,
                                                  unsigned long bStrikeOut,
                                                  unsigned long iCharSet,
                                                  unsigned long iOutPrecision,
                                                  unsigned long iClipPrecision,
                                                  unsigned long iQuality,
                                                  unsigned long iPitchAndFamily,
                                                  const char *pszFaceName);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) int __stdcall TextOutA(void *hdc, int x, int y, const char *lpString, int c);
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) int __stdcall EnableWindow(void *hWnd, int bEnable);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) void *__stdcall GetParent(void *hWnd);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall MoveWindow(void *hWnd, int X, int Y, int nWidth, int nHeight,
                                              int bRepaint);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) void *__stdcall WindowFromPoint(POINT Point);
__declspec(dllimport) void *__stdcall GetForegroundWindow(void);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction, unsigned int uiParam,
                                                         void *pvParam, unsigned int fWinIni);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) int __stdcall GetWindowTextLengthA(void *hWnd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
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

#define WS_POPUP 0x80000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_EX_TOOLWINDOW 0x00000080UL
#define WS_EX_APPWINDOW 0x00040000UL
#define WS_VISIBLE 0x10000000UL
#define WM_DESTROY 0x0002U
#define WM_CLOSE 0x0010U
#define PM_REMOVE 0x0001U
#define SPI_GETWORKAREA 48U
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_RIGHTDOWN 0x0008UL
#define MOUSEEVENTF_RIGHTUP 0x0010UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_RETURN 0x0D
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_CONTROL 0x11
#define VK_ESCAPE 0x1B
#define VK_MENU 0x12
#define VK_F4 0x73
#define WM_COMMAND 0x0111U
#define WM_SETICON 0x0080U
#define ICON_SMALL 0U
#define ICON_BIG 1U
#define IDCANCEL 2
#define WM_QUIT 0x0012U
#define SW_HIDE 0
#define SW_MINIMIZE 6
#define WAIT_OBJECT_0 0UL
#define GWL_EXSTYLE (-20)
#define WS_EX_TOPMOST 0x00000008UL
#define SM_ARRANGE 56
#define GW_HWNDNEXT 2
#define GW_CHILD 5
#define TCM_GETITEMCOUNT 0x1304U
#define TCM_GETCURSEL 0x130BU
#define TCM_GETITEMA 0x1305U
#define TCIF_TEXT 0x0001UL
#define PAGE_READWRITE 0x04UL
#define FILE_MAP_WRITE 0x0002UL
#define ARW_HIDE 8
#define HIDDEN_PLACE 3000
#define CHILD_X 260

#define TASK_TITLE "SHELL TASK"
#define CHILD_TITLE "SHELL CHILD"

/*
 * Where the taskbar's parts are: the Start button, then four buttons in the
 * order the windows came, sharing the 514 pixels before the clock: 125 wide,
 * 3 apart, from x 60.
 */
#define BAR_TOP 452
#define BAR_MIDDLE (BAR_TOP + 15)
#define START_X 29
/*
 * The Start button's picture and two pixels of it: the ribbon's coral and
 * sky, or the red and black of Windows 95's logo in a local build with its
 * pictures. Only the colours differ, so that every build makes the calls the
 * import lists name.
 */
#define LOGO_X 6
#define LOGO_Y 459
#define LOGO_ROW 7
#define LOGO_LEFT_X 2
#define LOGO_RIGHT_X 13
#ifdef WINDOWS_95_PICTURES
#define LOGO_LEFT 0x000000FFUL
#define LOGO_RIGHT 0x00000000UL
#else
#define LOGO_LEFT 0x004F5BE6UL
#define LOGO_RIGHT 0x00CB9C57UL
#endif
#define FIRST_BUTTON_X 122
/* The first button's icon, 4 and 3 into it, and its title's tip, wider than any button. */
#define FIRST_ICON_X 64
#define FIRST_ICON_Y 459
#define CUT_TIP_LEAST 200
#define WHITE 0x00FFFFFFUL
#define BLACK 0x00000000UL
#define FACE 0x00C0C0C0UL
#define FW_NORMAL 400
#define FW_BOLD 700
#define FOURTH_BUTTON_X 506
/* With three buttons, 160 wide, the band is free from x 549 to 571. */
#define BAND_FREE_X 560
/* "Click here to begin" over the pointer at Start's x 29, as SHOTSA2 found it (SA2:7). */
#define START_TIP_LEFT 29
#define START_TIP_TOP 439
#define START_TIP_RIGHT 123
#define START_TIP_BOTTOM 456
/* The clock's, pushed left to end at 639, its bottom on the clock's top (SA2:38). */
#define CLOCK_X 610
#define CLOCK_TIP_RIGHT 639
#define CLOCK_TIP_BOTTOM 458
#define TIP_HEIGHT 17
/* Cascaded in the 640x452 work area: steps of 22, each 452 / 66 = 6 steps smaller (Q80SHL). */
#define CASCADE_STEP 22
#define CASCADE_WIDTH 508
#define CASCADE_HEIGHT 320

/* Long enough for the shell to have heard of a window and answered (its notices are posted). */
#define POLL_WAIT_MS 1200UL
#define STEP_MS 20UL
#define FOUND_MS 5000UL
#define MENU_WAIT_MS 300UL

void mainCRTStartup(void);

static void *own_window;
static void *extra[2];
/* Made first, these get no button: a hidden window, a tool window and an owned one. */
static void *unlisted[3];
/* The copy started from the menu ends when its window goes. */
static int quits_on_destroy;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_DESTROY && quits_on_destroy) {
        PostQuitMessage(0);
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

/* Time passed with this program's own messages answered. */
static void wait_pumping(unsigned long ms)
{
    for (unsigned long waited = 0; waited < ms; waited += STEP_MS) {
        pump();
        Sleep(STEP_MS);
    }
    pump();
}

static void *find_shown(const char *class_name, const char *title)
{
    for (unsigned long waited = 0; waited < FOUND_MS; waited += STEP_MS) {
        void *window = FindWindowA(class_name, title);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        pump();
        Sleep(STEP_MS);
    }

    return 0;
}

static int gone(const char *class_name, const char *title)
{
    for (unsigned long waited = 0; waited < FOUND_MS; waited += STEP_MS) {
        if (FindWindowA(class_name, title) == 0) {
            return 1;
        }
        pump();
        Sleep(STEP_MS);
    }

    return 0;
}

/* A left click at a point of the screen, the pointer placed there absolutely. */
static void click(long x, long y)
{
    unsigned long dx = ((unsigned long) x * 65536UL + 639UL) / 640UL;
    unsigned long dy = ((unsigned long) y * 65536UL + 479UL) / 480UL;

    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, dx, dy, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
}

/* A right press and release at a point of the screen. */
static void right_click(long x, long y)
{
    unsigned long dx = ((unsigned long) x * 65536UL + 639UL) / 640UL;
    unsigned long dy = ((unsigned long) y * 65536UL + 479UL) / 480UL;

    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, dx, dy, 0, 0);
    mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
}

static void tap(unsigned char key)
{
    keybd_event(key, 0, 0, 0);
    keybd_event(key, 0, KEYEVENTF_KEYUP, 0);
}

/*
 * The Start menu opened with nothing chosen, Programs chosen with Down,
 * opened with Right on its first item, and that started with Enter (SS2).
 * The keys follow after a pause: until the menu loop takes them they wait in
 * the system's queue.
 */
static void start_first_program(void)
{
    click(START_X, BAR_MIDDLE);
    wait_pumping(MENU_WAIT_MS);
    tap(VK_DOWN);
    tap(VK_RIGHT);
    wait_pumping(MENU_WAIT_MS);
    tap(VK_RETURN);
}

/* The top-level window a window is in. */
static void *top_of(void *window)
{
    while (window != 0 && GetParent(window) != 0) {
        window = GetParent(window);
    }

    return window;
}

static int rect_is(const RECT *rect, long left, long top, long right, long bottom)
{
    return rect->left == left && rect->top == top && rect->right == right &&
           rect->bottom == bottom;
}

/*
 * With a box of the first window open, that window disabled as DialogBox
 * disables one, and another program in front, the first button brings the box
 * up; hidden meanwhile, the box is passed over for its window.
 */
static int box_brought_up(void *other)
{
    void *box = CreateWindowExA(0, "ShellUser", "SHELL BOX", WS_POPUP | WS_CAPTION | WS_VISIBLE, 60,
                                90, 150, 60, own_window, 0, GetModuleHandleA(0), 0);
    int box_first;
    int window_after;

    EnableWindow(own_window, 0);
    SetForegroundWindow(box);
    SetForegroundWindow(other);
    wait_pumping(POLL_WAIT_MS);
    box_first = GetForegroundWindow() == other;
    click(FIRST_BUTTON_X, BAR_MIDDLE);
    wait_pumping(POLL_WAIT_MS);
    box_first = box_first && GetForegroundWindow() == box;

    SetForegroundWindow(other);
    wait_pumping(POLL_WAIT_MS);
    ShowWindow(box, SW_HIDE);
    EnableWindow(own_window, 1);
    window_after = GetForegroundWindow() == other;
    click(FIRST_BUTTON_X, BAR_MIDDLE);
    wait_pumping(POLL_WAIT_MS);
    window_after = window_after && GetForegroundWindow() == own_window;
    DestroyWindow(box);

    return box_first && window_after;
}

/* The band's menu opened on its free space, and an item chosen by its letter (SA3:44-50). */
static void band_choose(unsigned char key)
{
    right_click(BAND_FREE_X, BAR_MIDDLE);
    wait_pumping(MENU_WAIT_MS);
    tap(key);
    wait_pumping(POLL_WAIT_MS);
}

static int tasks_iconic(int iconic)
{
    return (IsIconic(own_window) != 0) == iconic && (IsIconic(extra[0]) != 0) == iconic &&
           (IsIconic(extra[1]) != 0) == iconic;
}

/* One of the cascade's places: step 0, 1 or 2 from the corner, each window the same size. */
static int cascade_step(void *window)
{
    RECT placed;

    if (!GetWindowRect(window, &placed) || placed.left != placed.top ||
        placed.left % CASCADE_STEP != 0 || placed.left / CASCADE_STEP > 2 ||
        placed.right - placed.left != CASCADE_WIDTH ||
        placed.bottom - placed.top != CASCADE_HEIGHT) {
        return -1;
    }

    return (int) (placed.left / CASCADE_STEP);
}

/*
 * Minimize All Windows minimizes the windows with buttons and leaves the
 * others; Undo Minimize All restores them; Cascade places the three, one a
 * step, and moves neither a window without a button nor the bar.
 */
static int band_menu_works(void *bar)
{
    RECT placed;
    int steps;

    band_choose('M');
    if (!tasks_iconic(1) || IsIconic(unlisted[1])) {
        return 0;
    }
    band_choose('U');
    if (!tasks_iconic(0)) {
        return 0;
    }
    band_choose('C');
    steps = (1 << cascade_step(own_window)) | (1 << cascade_step(extra[0])) |
            (1 << cascade_step(extra[1]));

    return steps == 7 && GetWindowRect(unlisted[1], &placed) && placed.left == 300 &&
           placed.top == 250 && GetWindowRect(bar, &placed) && rect_is(&placed, -2, BAR_TOP, 642, 482);
}

/* The pointer moved to a point and left to rest past the double-click time. */
static void rest_at(long x, long y)
{
    unsigned long dx = ((unsigned long) x * 65536UL + 639UL) / 640UL;
    unsigned long dy = ((unsigned long) y * 65536UL + 479UL) / 480UL;

    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, dx, dy, 0, 0);
    wait_pumping(POLL_WAIT_MS);
}

/* The tooltip shown, and its rectangle. */
static int tip_shown(RECT *placed)
{
    void *tip = FindWindowA("tooltips_class32", 0);

    return tip != 0 && IsWindowVisible(tip) && GetWindowRect(tip, placed);
}

/* A pixel in the middle of the first button's icon, once the shell has drawn it again. */
static unsigned long first_icon(void)
{
    void *screen = GetDC(0);
    unsigned long colour;

    wait_pumping(MENU_WAIT_MS);
    colour = GetPixel(screen, FIRST_ICON_X + 8, FIRST_ICON_Y + 8);
    ReleaseDC(0, screen);

    return colour;
}

/* The first column with black in it of a part of what a DC shows. */
static int first_ink(void *dc, int left, int top, int right, int bottom)
{
    for (int x = left; x < right; x++) {
        for (int y = top; y < bottom; y++) {
            if (GetPixel(dc, x, y) == BLACK) {
                return x;
            }
        }
    }

    return right;
}

/* How far from where they start the title's letters have ink, in the taskbar's font. */
static int title_ink(int weight)
{
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, 40, 20);
    void *font = CreateFontA(-11, 0, 0, 0, weight, 0, 0, 0, 0, 0, 0, 0, 0, "MS Sans Serif");
    int ink;

    SelectObject(dc, bitmap);
    SelectObject(dc, font);
    TextOutA(dc, 0, 0, TASK_TITLE, (int) app_strlen(TASK_TITLE));
    ink = first_ink(dc, 0, 0, 20, 13);
    DeleteDC(dc);
    DeleteObject(font);
    DeleteObject(bitmap);
    ReleaseDC(0, screen);

    return ink;
}

/*
 * The first button as Windows 95 shows one (run 9's A02 and A03), the black
 * icon in it: its title starts 22 pixels in either way. Raised, its corner is
 * light and the icon at 4, 3; pushed, the corner is dark, over a white row and
 * a face white where x + y is odd, and the icon is a row lower.
 */
static int button_face_right(int pushed)
{
    void *screen;
    int inked;
    int right;

    SetForegroundWindow(pushed ? own_window : extra[0]);
    wait_pumping(MENU_WAIT_MS);
    screen = GetDC(0);
    inked = first_ink(screen, FIRST_ICON_X + 16, FIRST_ICON_Y, FIRST_ICON_X + 40,
                      FIRST_ICON_Y + 14);
    right = inked == FIRST_ICON_X + 18 + title_ink(pushed ? FW_BOLD : FW_NORMAL) &&
            GetPixel(screen, FIRST_ICON_X - 4, FIRST_ICON_Y - 3) == (pushed ? BLACK : WHITE) &&
            GetPixel(screen, FIRST_ICON_X - 1, FIRST_ICON_Y - 1) == (pushed ? WHITE : FACE) &&
            GetPixel(screen, FIRST_ICON_X - 1, FIRST_ICON_Y) == FACE &&
            GetPixel(screen, FIRST_ICON_X - 2, FIRST_ICON_Y) == (pushed ? WHITE : FACE) &&
            GetPixel(screen, FIRST_ICON_X, FIRST_ICON_Y) == (pushed ? WHITE : BLACK) &&
            GetPixel(screen, FIRST_ICON_X + 15, FIRST_ICON_Y + 15) == BLACK &&
            GetPixel(screen, FIRST_ICON_X, FIRST_ICON_Y + 16) == (pushed ? BLACK : FACE);
    ReleaseDC(0, screen);

    return right;
}

/*
 * A task's button shows the icon its window's caption shows: the small one
 * the window was given, as it changes, and a big one's small picture; and its
 * face is Explorer's, raised and pushed.
 */
static int button_icon_right(void)
{
    static unsigned char solid[128];
    static unsigned char filled[128];
    void *black;
    void *white;
    int right;
    int index;

    for (index = 0; index < 128; index++) {
        filled[index] = 0xFF;
    }
    black = CreateIcon(GetModuleHandleA(0), 32, 32, 1, 1, solid, solid);
    white = CreateIcon(GetModuleHandleA(0), 32, 32, 1, 1, solid, filled);
    SetForegroundWindow(extra[0]);
    SendMessageA(own_window, WM_SETICON, ICON_BIG, (long) white);
    right = first_icon() == WHITE;
    SendMessageA(own_window, WM_SETICON, ICON_SMALL, (long) black);
    right = right && first_icon() == BLACK && button_face_right(1) && button_face_right(0);
    SendMessageA(own_window, WM_SETICON, ICON_SMALL, 0);
    right = right && first_icon() == WHITE;
    SendMessageA(own_window, WM_SETICON, ICON_BIG, 0);
    DestroyIcon(black);
    DestroyIcon(white);

    return right;
}

/* A button has a tip, the whole title, only where it cuts it (95T:43-52; SA2:70). */
static int button_tip_right(void)
{
    RECT placed;
    int whole;

    rest_at(FIRST_BUTTON_X, BAR_MIDDLE);
    whole = !tip_shown(&placed);
    rest_at(START_X, BAR_MIDDLE);
    SetWindowTextA(own_window, "SHELL TASK with a title too long for any button");
    rest_at(FIRST_BUTTON_X, BAR_MIDDLE);
    whole = whole && tip_shown(&placed) && placed.left == FIRST_BUTTON_X &&
            placed.right - placed.left > CUT_TIP_LEAST;
    SetWindowTextA(own_window, TASK_TITLE);

    return whole;
}

static int tips_right(void)
{
    RECT placed;
    int start_right;

    rest_at(START_X, BAR_MIDDLE);
    start_right = tip_shown(&placed) &&
                  rect_is(&placed, START_TIP_LEFT, START_TIP_TOP, START_TIP_RIGHT, START_TIP_BOTTOM);
    rest_at(CLOCK_X, BAR_MIDDLE);

    return start_right && tip_shown(&placed) && placed.right == CLOCK_TIP_RIGHT &&
           placed.bottom == CLOCK_TIP_BOTTOM && placed.top == CLOCK_TIP_BOTTOM - TIP_HEIGHT;
}

/*
 * Ctrl+Esc over a window of this program opens the Start menu as a click
 * does, the tray taking the activation, so that the menu has the keys: R
 * brings up SHELL32's Run box, which is then cancelled.
 */
static int start_keys_right(void)
{
    void *run;

    SetForegroundWindow(own_window);
    wait_pumping(POLL_WAIT_MS);
    if (GetForegroundWindow() != own_window) {
        return 0;
    }
    keybd_event(VK_CONTROL, 0, 0, 0);
    tap(VK_ESCAPE);
    keybd_event(VK_CONTROL, 0, KEYEVENTF_KEYUP, 0);
    wait_pumping(POLL_WAIT_MS);
    tap('R');
    run = find_shown("#32770", "Run");
    if (run == 0) {
        tap(VK_ESCAPE);
        tap(VK_ESCAPE);
        wait_pumping(POLL_WAIT_MS);
        return 0;
    }
    PostMessageA(run, WM_COMMAND, IDCANCEL, 0);

    return gone("#32770", "Run");
}

/*
 * Alt+F4 on the bar or on the desktop opens the Shut Down box, as Explorer
 * does, and closes neither: cancelled, the window is there as it was.
 */
static int alt_f4_offers_shut_down(void *window)
{
    void *box;

    SetForegroundWindow(window);
    wait_pumping(MENU_WAIT_MS);
    keybd_event(VK_MENU, 0, 0, 0);
    tap(VK_F4);
    keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
    box = find_shown("#32770", "Shut Down");
    if (box == 0) {
        return 0;
    }
    PostMessageA(box, WM_COMMAND, IDCANCEL, 0);

    return gone("#32770", "Shut Down") && IsWindowVisible(window);
}

/* Started from the shortcut, the program is C:\WINDOWS\CHILD.EXE. */
static int is_child(const char *line)
{
    for (; *line != '\0'; line++) {
        if (line[0] == 'C' && line[1] == 'H' && line[2] == 'I' && line[3] == 'L' &&
            line[4] == 'D' && line[5] == '.') {
            return 1;
        }
    }

    return 0;
}

static void *make_window(const char *title, int x)
{
    return CreateWindowExA(0, "ShellUser", title, WS_OVERLAPPEDWINDOW | WS_VISIBLE, x, 60, 200,
                           120, 0, 0, GetModuleHandleA(0), 0);
}

static void run_child(void)
{
    MSG message;

    quits_on_destroy = 1;
    make_window(CHILD_TITLE, CHILD_X);
    while (GetMessageA(&message, 0, 0, 0) > 0) {
        DispatchMessageA(&message);
    }
    ExitProcess(0);
}

static int class_is(void *window, const char *name)
{
    char found[32];
    int at = 0;

    if (window == 0 || GetClassNameA(window, found, sizeof(found)) == 0) {
        return 0;
    }
    for (; name[at] != '\0' && found[at] == name[at]; at++) {
    }

    return name[at] == '\0' && found[at] == '\0';
}

/* The task band's buttons, a tab control. */
static void *tabs_of(void *bar)
{
    void *band = GetWindow(bar, GW_CHILD);

    while (band != 0 && !class_is(band, "MSTaskSwWClass")) {
        band = GetWindow(band, GW_HWNDNEXT);
    }

    return band != 0 ? GetWindow(band, GW_CHILD) : 0;
}

/* What the buttons answer, once the shell has heard of what was done. */
static long buttons_say(void *tabs, unsigned int message)
{
    wait_pumping(MENU_WAIT_MS);

    return SendMessageA(tabs, message, 0, 0);
}

/*
 * An owned window and a tool window have a button each when they ask for one
 * with WS_EX_APPWINDOW (95B: appw, toolapp), and none otherwise. The owned
 * one's is pushed while it is active, and not its owner's.
 */
static int asked_buttons_right(void *bar)
{
    void *tabs = tabs_of(bar);
    long before = buttons_say(tabs, TCM_GETITEMCOUNT);
    void *shown[4];
    long plain = -1;
    long asked;
    long pushed;

    for (int index = 0; index < 4; index++) {
        shown[index] = CreateWindowExA(
            (index % 2 != 0 ? WS_EX_TOOLWINDOW : 0) | (index >= 2 ? WS_EX_APPWINDOW : 0), "ShellUser",
            "SHELL ASKS", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300, 250, 120, 60,
            index % 2 != 0 ? 0 : own_window, 0, GetModuleHandleA(0), 0);
        if (index == 1) {
            plain = buttons_say(tabs, TCM_GETITEMCOUNT);
        }
    }
    asked = buttons_say(tabs, TCM_GETITEMCOUNT);
    SetForegroundWindow(shown[2]);
    pushed = buttons_say(tabs, TCM_GETCURSEL);
    for (int index = 0; index < 4; index++) {
        DestroyWindow(shown[index]);
    }

    return before > 0 && plain == before && asked == before + 2 && pushed == before &&
           buttons_say(tabs, TCM_GETITEMCOUNT) == before;
}

static int logo_right(void)
{
    void *screen = GetDC(0);
    int right = GetPixel(screen, LOGO_X + LOGO_LEFT_X, LOGO_Y + LOGO_ROW) == LOGO_LEFT &&
                GetPixel(screen, LOGO_X + LOGO_RIGHT_X, LOGO_Y + LOGO_ROW) == LOGO_RIGHT;

    ReleaseDC(0, screen);

    return right;
}

/*
 * Explorer's order of the bar's children: the Start button, no text of its
 * own, the notification area with its clock, the task band with its tabs;
 * and the first task button's item holds no text (run 11's SHOTS shotc,
 * shotcs, shotti). The item is read through a page another process can
 * write, as SHOTS reads it.
 */
static int tree_right(void *bar)
{
    void *mapping = CreateFileMappingA((void *) -1, 0, PAGE_READWRITE, 0, 4096, 0);
    unsigned long *page = mapping != 0 ? MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : 0;
    void *start = bar != 0 ? GetWindow(bar, GW_CHILD) : 0;
    void *notify = start != 0 ? GetWindow(start, GW_HWNDNEXT) : 0;
    void *band = notify != 0 ? GetWindow(notify, GW_HWNDNEXT) : 0;
    void *tabs = band != 0 ? GetWindow(band, GW_CHILD) : 0;
    char *text = page != 0 ? (char *) (page + 16) : 0;

    if (page == 0 || !class_is(start, "Button") || GetWindowTextLengthA(start) != 0 ||
        !class_is(notify, "TrayNotifyWnd") ||
        !class_is(GetWindow(notify, GW_CHILD), "TrayClockWClass") ||
        !class_is(band, "MSTaskSwWClass") || !class_is(tabs, "SysTabControl32") ||
        GetWindow(band, GW_HWNDNEXT) != 0) {
        return 0;
    }
    /* TC_ITEM: mask, two reserved, pszText at 12, cchTextMax at 16. */
    page[0] = TCIF_TEXT;
    page[3] = (unsigned long) text;
    page[4] = 64;
    text[0] = 'X';
    text[1] = '\0';

    return SendMessageA(tabs, TCM_GETITEMA, 0, (long) page) != 0 && text[0] == '\0';
}

static unsigned long use_shell(void *shell_process)
{
    unsigned long checks = 0;
    unsigned long exit_code = 1;
    void *bar = find_shown("Shell_TrayWnd", 0);
    void *child;
    RECT placed = {0, 0, 0, 0};
    RECT work = {0, 0, 0, 0};

    if (bar != 0 && GetWindowRect(bar, &placed) && rect_is(&placed, -2, BAR_TOP, 642, 482) &&
        SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0) && rect_is(&work, 0, 0, 640, BAR_TOP)) {
        checks |= APP_SHELL_BAR;
    }
    if (tree_right(bar)) {
        checks |= APP_SHELL_TREE;
    }

    wait_pumping(POLL_WAIT_MS);
    if (logo_right()) {
        checks |= APP_SHELL_LOGO;
    }

    start_first_program();
    child = find_shown(0, CHILD_TITLE);
    if (child != 0) {
        checks |= APP_SHELL_STARTED;
    }
    wait_pumping(POLL_WAIT_MS);

    click(FIRST_BUTTON_X, BAR_MIDDLE);
    wait_pumping(POLL_WAIT_MS);
    if (GetForegroundWindow() == own_window) {
        click(FOURTH_BUTTON_X, BAR_MIDDLE);
        wait_pumping(POLL_WAIT_MS);
        if (child != 0 && GetForegroundWindow() == child) {
            checks |= APP_SHELL_BUTTONS;
        }
    }

    /*
     * The button of the window in front leaves it as it is (A04 is A03);
     * minimized, hidden off the screen, the window comes back with its button.
     */
    click(FOURTH_BUTTON_X, BAR_MIDDLE);
    wait_pumping(POLL_WAIT_MS);
    if (child != 0 && !IsIconic(child) && GetForegroundWindow() == child) {
        ShowWindow(child, SW_MINIMIZE);
        wait_pumping(POLL_WAIT_MS);
        if (IsIconic(child) && IsWindowVisible(child) && GetWindowRect(child, &placed) &&
            placed.left == HIDDEN_PLACE && GetSystemMetrics(SM_ARRANGE) == ARW_HIDE) {
            click(FOURTH_BUTTON_X, BAR_MIDDLE);
            wait_pumping(POLL_WAIT_MS);
            if (!IsIconic(child) && GetForegroundWindow() == child &&
                GetWindowRect(child, &placed) && placed.left == CHILD_X) {
                checks |= APP_SHELL_MINIMIZE;
            }
        }
    }

    if (child != 0 && box_brought_up(child)) {
        checks |= APP_SHELL_BOX;
    }

    /* A window put over the bar and brought to the front stays under it. */
    {
        POINT on_bar = {300, BAR_MIDDLE};

        MoveWindow(own_window, 40, 400, 400, 120, 1);
        SetForegroundWindow(own_window);
        wait_pumping(POLL_WAIT_MS);
        if ((GetWindowLongA(bar, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0 &&
            top_of(WindowFromPoint(on_bar)) == bar) {
            checks |= APP_SHELL_TOPMOST;
        }
        MoveWindow(own_window, 40, 60, 200, 120, 1);
        wait_pumping(POLL_WAIT_MS);
    }

    if (child != 0) {
        PostMessageA(child, WM_CLOSE, 0, 0);
    }
    gone(0, CHILD_TITLE);
    wait_pumping(POLL_WAIT_MS);

    if (band_menu_works(bar)) {
        checks |= APP_SHELL_BAND;
    }
    if (button_icon_right()) {
        checks |= APP_SHELL_BUTTON_FACE;
    }
    if (tips_right()) {
        checks |= APP_SHELL_TIPS;
    }
    if (button_tip_right()) {
        checks |= APP_SHELL_BUTTON_TIP;
    }
    if (start_keys_right()) {
        checks |= APP_SHELL_START_KEYS;
    }
    if (asked_buttons_right(bar)) {
        checks |= APP_SHELL_ASKED_BUTTONS;
    }
    if (alt_f4_offers_shut_down(bar) && alt_f4_offers_shut_down(FindWindowA("Progman", 0))) {
        checks |= APP_SHELL_ALT_F4;
    }

    /* The shell ended as its message loop ends. */
    PostMessageA(bar, WM_QUIT, 0, 0);
    if (WaitForSingleObject(shell_process, FOUND_MS) == WAIT_OBJECT_0 &&
        GetExitCodeProcess(shell_process, &exit_code) && exit_code == 0 &&
        SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0) && rect_is(&work, 0, 0, 640, 480) &&
        GetSystemMetrics(SM_ARRANGE) == 0) {
        checks |= APP_SHELL_SHUT_DOWN;
    }

    return checks;
}

void mainCRTStartup(void)
{
    static STARTUPINFOA startup;
    static char command[] = "SHELL.EXE";
    WNDCLASSA class_info = {0, (void *) procedure, 0, 0, 0, 0, 0, 0, 0, "ShellUser"};
    PROCESS_INFORMATION shell;
    unsigned long checks = 0;

    class_info.hInstance = GetModuleHandleA(0);
    RegisterClassA(&class_info);
    if (is_child(GetCommandLineA())) {
        run_child();
    }

    /*
     * Made before the shell starts, so that its first listing finds them all
     * at once; those that get no button first, where a button for one would
     * take the first place.
     */
    unlisted[0] = CreateWindowExA(0, "ShellUser", "SHELL HIDDEN", WS_OVERLAPPEDWINDOW, 300, 250,
                                  120, 60, 0, 0, GetModuleHandleA(0), 0);
    unlisted[1] = CreateWindowExA(WS_EX_TOOLWINDOW, "ShellUser", "SHELL TOOL",
                                  WS_OVERLAPPEDWINDOW | WS_VISIBLE, 300, 250, 120, 60, 0, 0,
                                  GetModuleHandleA(0), 0);
    unlisted[2] = CreateWindowExA(0, "ShellUser", "SHELL OWNED", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                  440, 250, 120, 60, unlisted[0], 0, GetModuleHandleA(0), 0);
    own_window = make_window(TASK_TITLE, 40);
    extra[0] = make_window("SHELL EXTRA 1", 100);
    extra[1] = make_window("SHELL EXTRA 2", 160);

    startup.cb = sizeof(startup);
    if (CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        checks |= use_shell(shell.hProcess);
        CloseHandle(shell.hThread);
        CloseHandle(shell.hProcess);
    }
    DestroyWindow(extra[1]);
    DestroyWindow(extra[0]);
    DestroyWindow(own_window);
    DestroyWindow(unlisted[2]);
    DestroyWindow(unlisted[1]);
    DestroyWindow(unlisted[0]);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
