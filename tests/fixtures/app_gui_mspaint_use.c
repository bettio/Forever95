/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Windows 95's Paint used as a person uses it, with the mouse, its menus and
 * its boxes (ADR-251), and what it did read back from the pictures it saved:
 *   /tools  the pencil, line, rectangle, ellipse and fill drawn on the canvas,
 *           then the white round them all filled;
 *   /files  a picture saved, a new one, the saved one opened, changed and
 *           saved again;
 *   /edit   Select All, Copy and Paste through OLE, Undo of a drawing, Invert Colors,
 *           Flip, Stretch, Attributes, Edit Colors and Zoom;
 *   /formats the picture saved in each of Save As's four types, each read back,
 *           the monochrome one still shown, one opened again, and the colours
 *           saved to a palette file and got back;
 *   /view   the colour box, the tool box and the status bar hidden and shown
 *           again, the picture magnified with its thumbnail, View Bitmap and
 *           Custom Zoom;
 *   /spray  the airbrush held still, the eraser with each button, the picker;
 *   /text   transparent and opaque text typed into the text tool's boxes;
 *   /shapes the curve, the polygon, the rounded rectangle, the brush, the
 *           widest line, a rectangle filled without its outline and a line
 *           drawn with the right button;
 *   /select a selection moved and set down, one cleared with Del, one
 *           copied with Ctrl held, one cut, one copied to a file and pasted
 *           back from it;
 *   /image  Flip and Rotate's right angle, Stretch and Skew's skew, Invert
 *           twice, three Undos, Clear Image, Attributes' black and white;
 *   /boxes  the boxes that only answer: printing's three, Help Topics,
 *           About, and Set As Wallpaper before the picture is saved, with
 *           the Save As it offers then;
 *   /wallpaper a small picture saved and set as the desktop's wallpaper,
 *           tiled then centred, read on the desktop and in the registry;
 *   /big    a 1024x768 picture selected and copied whole, its DIB read from
 *           the clipboard.
 * The pixels are Paint's, drawn by our GDI: each check reads a pixel well
 * inside a shape, or exactly on its edge where run 12's pictures of Paint
 * place one: a rectangle or an ellipse runs from the press to one short of
 * the release, a line takes both its ends, a selection both its corners
 * (SHOTSPA4's PA27, SHOTSPA7). A curve's, a polygon's and a brush's are
 * Paint's own reckoning, read give or take one, and a rotation is read
 * either way (run 12 only flipped). It reports through its exit status
 * (ADR-029).
 *
 * Nothing here pauses for a fixed time in the hope that Paint is done: each
 * wait is for what Paint must do, and one that runs out fails its role
 * (mspaint_waits), whatever the role's other checks say.
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long pt_x;
    long pt_y;
} MSG;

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

__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   STARTUPINFOA *lpStartupInfo,
                                                   PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void *__stdcall GlobalLock(void *hMem);
__declspec(dllimport) int __stdcall GlobalUnlock(void *hMem);
__declspec(dllimport) unsigned long __stdcall GlobalSize(void *hMem);
__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead, void *lpOverlapped);
__declspec(dllimport) unsigned long __stdcall SetFilePointer(void *hFile, long lDistanceToMove,
                                                             long *lpDistanceToMoveHigh,
                                                             unsigned long dwMoveMethod);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                 unsigned int max, unsigned int remove);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) int __stdcall IsClipboardFormatAvailable(unsigned int format);
__declspec(dllimport) int __stdcall OpenClipboard(void *hWndNewOwner);
__declspec(dllimport) int __stdcall CloseClipboard(void);
__declspec(dllimport) void *__stdcall GetClipboardData(unsigned int uFormat);
__declspec(dllimport) long __stdcall RegOpenKeyExA(void *hKey, const char *lpSubKey,
                                                  unsigned long ulOptions, unsigned long samDesired,
                                                  void **phkResult);
__declspec(dllimport) long __stdcall RegQueryValueExA(void *hKey, const char *lpValueName,
                                                     unsigned long *lpReserved,
                                                     unsigned long *lpType, unsigned char *lpData,
                                                     unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);

#define PAINT_CLASS "MSPaintApp"
#define WM_NULL 0x0000
#define WM_SETTEXT 0x000C
#define WM_CLOSE 0x0010
#define WM_COMMAND 0x0111
#define PM_REMOVE 0x0001
#define GW_CHILD 5
#define IDOK 1
#define IDCANCEL 2
#define IDNO 7
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_RIGHTDOWN 0x0008UL
#define MOUSEEVENTF_RIGHTUP 0x0010UL
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_CONTROL 0x11
#define VK_DELETE 0x2E
#define BM_CLICK 0x00F5
#define IDYES 6
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 0x00000001UL
#define OPEN_EXISTING 3UL
#define FILE_BEGIN 0UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define CF_BITMAP 2
#define CF_DIB 8

/* Paint's commands, as its menus send them. */
#define ID_FILE_NEW 57600
#define ID_FILE_OPEN 57601
#define ID_FILE_SAVE 57603
#define ID_FILE_SAVE_AS 57604
#define ID_EDIT_COPY 57634
#define ID_EDIT_PASTE 57637
#define ID_EDIT_SELECT_ALL 57642
#define ID_EDIT_UNDO 57643
#define ID_EDIT_CUT 57635
#define ID_EDIT_COPY_TO 37663
#define ID_EDIT_PASTE_FROM 37664
#define ID_FILE_PRINT 57607
#define ID_FILE_PAGE_SETUP 57605
#define ID_FILE_PRINT_PREVIEW 57608
#define ID_FILE_WALLPAPER_TILED 57677
#define ID_FILE_WALLPAPER_CENTERED 57675
#define ID_HELP_TOPICS 57669
#define ID_APP_ABOUT 57664
#define ID_IMAGE_CLEAR 37684
#define ID_VIEW_ZOOM_NORMAL 37670
#define ID_VIEW_ZOOM_LARGE 37671
#define ID_IMAGE_FLIP 37680
#define ID_IMAGE_STRETCH 37681
#define ID_IMAGE_INVERT 37682
#define ID_IMAGE_ATTRIBUTES 37683
#define ID_OPTIONS_EDIT_COLORS 6869
#define ID_OPTIONS_GET_COLORS 6870
#define ID_OPTIONS_SAVE_COLORS 6871
#define ID_VIEW_TOOL_BOX 59415
#define ID_VIEW_COLOR_BOX 59416
#define ID_VIEW_STATUS_BAR 59393
#define ID_VIEW_ZOOM_CUSTOM 37672
#define ID_VIEW_BITMAP 37673

/* Its windows: the view's image window, the tool box and the colour box, in their bars. */
#define PANE_VIEW 59648
#define STATUS_BAR 59393
#define BAR_TOOLS 59420
#define TOOLS 59415
#define BAR_COLORS 59422
#define COLORS 59416

/* The tool box's buttons, two to a row, and the colour box's swatches, two rows, with their colours. */
#define TOOL_FILL 1, 1
#define TOOL_PENCIL 0, 3
#define TOOL_LINE 0, 5
#define TOOL_RECTANGLE 0, 6
#define TOOL_ELLIPSE 0, 7
#define TOOL_SELECT 1, 0
#define TOOL_ERASER 0, 1
#define TOOL_PICKER 0, 2
#define TOOL_BRUSH 1, 3
#define TOOL_AIRBRUSH 0, 4
#define TOOL_TEXT 1, 4
#define TOOL_CURVE 1, 5
#define TOOL_POLYGON 1, 6
#define TOOL_ROUNDED 1, 7
#define SWATCH_BLACK 0, 0, BLACK
#define SWATCH_WHITE 0, 1, WHITE
#define SWATCH_RED 2, 1, RED
#define SWATCH_BLUE 6, 1, BLUE
#define SWATCH_YELLOW 3, 1, YELLOW

/* The boxes' controls: the file name and the type list, and Paint's own boxes' edits. */
#define EDT1 0x0480
#define CMB1 0x0470
#define CB_SETCURSEL 0x014E
#define CBN_SELENDOK 9

/* Save As's types, in its list's order. */
#define TYPE_MONO 0
#define TYPE_16 1
#define TYPE_256 2
#define TYPE_24 3
#define STRETCH_HORIZONTAL 1019
#define ATTRIBUTES_WIDTH 264
#define ATTRIBUTES_HEIGHT 266
#define ATTRIBUTES_BLACK_WHITE 1079
#define FLIP_ROTATE_ANGLE 1089
#define SKEW_HORIZONTAL 1021

#define RGB(r, g, b) ((unsigned long) (r) | ((unsigned long) (g) << 8) | ((unsigned long) (b) << 16))
#define BLACK RGB(0, 0, 0)
#define WHITE RGB(0xFF, 0xFF, 0xFF)
#define RED RGB(0xFF, 0, 0)
#define CYAN RGB(0, 0xFF, 0xFF)
#define BLUE RGB(0, 0, 0xFF)
#define YELLOW RGB(0xFF, 0xFF, 0)
#define TEAL RGB(0, 0x80, 0x80)
#define HKEY_CURRENT_USER ((void *) 0x80000001UL)
#define KEY_READ 0x00020019UL
#define NO_PIXEL 0xFFFFFFFFUL

#define WAIT_MS 120000UL
#define SHOW_MS 10000UL
#define STEP_MS 20UL

/* How long a wait lasts once another has run out: the role has failed, and has only to say where. */
#define FAILED_MS 2000UL

/* How often what is waited for is looked for, and how long the airbrush is held. */
#define LOOK_MS 20UL
#define SPRAY_MS 1500UL

/* Past the time in which a second press in one place is a double-click, 500 ms. */
#define DOUBLE_CLICK_MS 600UL

static void *paint;
static unsigned long checks;

/* Something waited for never came. */
static int ran_out;

/* The picture has changed since it was last saved, so Paint asks about it when it closes. */
static int unsaved;

/* The left button's colour, black when Paint starts. */
static int chosen_column;
static int chosen_row;
static unsigned long chosen = BLACK;

/* Its own queue answered while it waits, so nothing sent here waits on it. */
static void pump(unsigned long ms)
{
    unsigned long start = GetTickCount();
    MSG message;

    do {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            (void) DispatchMessageA(&message);
        }
        Sleep(20);
    } while (GetTickCount() - start < ms);
}

/* Whether a wait begun at @p start has gone on for @p ms, which no wait of a passing role does. */
static int over(unsigned long start, unsigned long ms)
{
    if (GetTickCount() - start < (ran_out && ms > FAILED_MS ? FAILED_MS : ms)) {
        return 0;
    }
    ran_out = 1;

    return 1;
}

/* A top-level window of the class and title once it shows, or 0 if it never does. */
static void *wait_window(const char *kind, const char *title)
{
    unsigned long start = GetTickCount();

    do {
        void *found = FindWindowA(kind, title);

        if (found != 0 && IsWindowVisible(found)) {
            return found;
        }
        pump(LOOK_MS);
    } while (!over(start, WAIT_MS));

    return 0;
}

static int gone(void *window)
{
    unsigned long start = GetTickCount();

    while (IsWindow(window) && IsWindowVisible(window)) {
        if (over(start, WAIT_MS)) {
            return 0;
        }
        pump(LOOK_MS);
    }

    return 1;
}

/* Where and when the left button last went down. */
static long pressed_x;
static long pressed_y;
static unsigned long pressed_at;

static void pointer_to(long x, long y, unsigned long buttons)
{
    unsigned long dx = ((unsigned long) x * 65536UL + 639UL) / 640UL;
    unsigned long dy = ((unsigned long) y * 65536UL + 479UL) / 480UL;

    if ((buttons & MOUSEEVENTF_LEFTDOWN) != 0) {
        pressed_x = x;
        pressed_y = y;
        pressed_at = GetTickCount();
    }
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | buttons, dx, dy, 0, 0);
    pump(STEP_MS);
}

static void click_at(long x, long y)
{
    pointer_to(x, y, 0);
    pointer_to(x, y, MOUSEEVENTF_LEFTDOWN);
    pointer_to(x, y, MOUSEEVENTF_LEFTUP);
}

/* A window of Paint's by its bar's id and its own, and where it is on the screen. */
static RECT rect_of(int bar, int id)
{
    RECT rect = {0, 0, 0, 0};

    (void) GetWindowRect(GetDlgItem(GetDlgItem(paint, bar), id), &rect);

    return rect;
}

static void tool(int column, int row)
{
    RECT tools = rect_of(BAR_TOOLS, TOOLS);

    click_at(tools.left + 18 + 25 * column, tools.top + 12 + 25 * row);
}

/*
 * Until the colour box's square for the left button, at its top left, shows
 * a colour; with @p ms 0, whether it does now. The box is looked for each
 * time, as Paint places it while it starts.
 */
static int colour_box_shows(unsigned long colour, unsigned long ms)
{
    unsigned long start = GetTickCount();
    void *screen = GetDC(0);
    int shown;

    for (;;) {
        RECT colors = rect_of(BAR_COLORS, COLORS);

        shown = GetPixel(screen, colors.left + 13, colors.top + 21) == colour;
        if (shown || ms == 0 || over(start, ms)) {
            break;
        }
        pump(LOOK_MS);
    }
    (void) ReleaseDC(0, screen);

    return shown;
}

/*
 * A colour for the left button, picked when the colour box shows it. A
 * swatch already chosen is not clicked: a second click on it soon after the
 * first would be a double-click, which opens Edit Colors. Paint's own colour
 * goes back to black when it opens a picture, so the swatch clicked last may
 * have to be clicked again: that waits until the two clicks are two.
 */
static void swatch(int column, int row, unsigned long colour)
{
    RECT colors = rect_of(BAR_COLORS, COLORS);
    long x = colors.left + 40 + 16 * column;
    long y = colors.top + 16 + 16 * row;

    if (!colour_box_shows(colour, 0)) {
        while (x == pressed_x && y == pressed_y && GetTickCount() - pressed_at < DOUBLE_CLICK_MS) {
            pump(LOOK_MS);
        }
        click_at(x, y);
        (void) colour_box_shows(colour, WAIT_MS);
    }
    chosen_column = column;
    chosen_row = row;
    chosen = colour;
}

/*
 * Until Paint has taken every pointer event sent so far, before a command
 * reaches it. Paint answers a sent message, and takes a posted one, before
 * input still queued, so a fill whose button-up was still queued had Save
 * As run inside its drag, and the picture saved white. Paint takes its input
 * in order, so a colour picked now shows only after the events before it:
 * another colour, then the chosen one again.
 */
static void settle(void)
{
    int column = chosen_column;
    int row = chosen_row;
    unsigned long colour = chosen;

    if (colour == BLACK) {
        swatch(SWATCH_WHITE);
    } else {
        swatch(SWATCH_BLACK);
    }
    swatch(column, row, colour);
}

/* A command that may open a box or ask: posted, so the box can be driven from here. */
static void command(unsigned int id)
{
    settle();
    (void) PostMessageA(paint, WM_COMMAND, id, 0);
}

/* A command that opens nothing: sent, so it is done, a picture saved, when the send returns. */
static void done(unsigned int id)
{
    settle();
    (void) SendMessageA(paint, WM_COMMAND, id, 0);
}

/*
 * Until Paint has done what it was last told: it answers a message sent to
 * it only once it is back at its messages, a picture its Save As names
 * written by then. What it has to say about a file it says later, once it
 * has nothing else to do.
 */
static void finished(void)
{
    (void) SendMessageA(paint, WM_NULL, 0, 0);
}

/* Where the picture's corner is on the screen: Paint leaves three pixels round it. */
static void canvas_origin(long *x_out, long *y_out)
{
    RECT image = {0, 0, 0, 0};

    (void) GetWindowRect(GetWindow(GetDlgItem(paint, PANE_VIEW), GW_CHILD), &image);
    *x_out = image.left + 3;
    *y_out = image.top + 3;
}

/*
 * Until the canvas shows a colour at a picture point, or one of its eight
 * neighbours does, on the screen: what was drawn there with the mouse is
 * drawn before anything sent to Paint can overtake the input. The point is
 * in the part of the picture the window shows, its first 200 pixels across.
 */
static int canvas_shows(long x, long y, unsigned long colour)
{
    unsigned long start = GetTickCount();
    void *screen = GetDC(0);
    long left;
    long top;
    int shown = 0;

    canvas_origin(&left, &top);
    for (;;) {
        for (long dy = -1; dy <= 1 && !shown; dy++) {
            for (long dx = -1; dx <= 1 && !shown; dx++) {
                shown = GetPixel(screen, left + x + dx, top + y + dy) == colour;
            }
        }
        if (shown || over(start, WAIT_MS)) {
            break;
        }
        pump(LOOK_MS);
    }
    (void) ReleaseDC(0, screen);

    return shown;
}

/* Until the screen shows a colour at a point, or, with @p shown 0, no longer does. */
static int screen_turns(long x, long y, unsigned long colour, int shown)
{
    unsigned long start = GetTickCount();
    void *screen = GetDC(0);
    int turned;

    while (!(turned = (GetPixel(screen, (int) x, (int) y) == colour) == shown) &&
           !over(start, SHOW_MS)) {
        pump(LOOK_MS);
    }
    (void) ReleaseDC(0, screen);

    return turned;
}

static int screen_shows(long x, long y, unsigned long colour)
{
    return screen_turns(x, y, colour, 1);
}

static void canvas_click(long x, long y)
{
    long left;
    long top;

    canvas_origin(&left, &top);
    click_at(left + x, top + y);
}

/* A drag on the canvas from one picture point to another, in eight steps, with a button. */
static void canvas_drag_with(long x0, long y0, long x1, long y1, unsigned long down,
                             unsigned long up)
{
    long left;
    long top;

    canvas_origin(&left, &top);
    pointer_to(left + x0, top + y0, 0);
    pointer_to(left + x0, top + y0, down);
    for (long step = 1; step <= 8; step++) {
        pointer_to(left + x0 + (x1 - x0) * step / 8, top + y0 + (y1 - y0) * step / 8, 0);
    }
    pointer_to(left + x1, top + y1, up);
}

static void canvas_drag(long x0, long y0, long x1, long y1)
{
    canvas_drag_with(x0, y0, x1, y1, MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP);
}

/* The left button held still at a picture point for @p ms. */
static void canvas_hold(long x, long y, unsigned long ms)
{
    long left;
    long top;

    canvas_origin(&left, &top);
    pointer_to(left + x, top + y, 0);
    pointer_to(left + x, top + y, MOUSEEVENTF_LEFTDOWN);
    pump(ms);
    pointer_to(left + x, top + y, MOUSEEVENTF_LEFTUP);
}

/* A key pressed and let go, as the keyboard sends it to the window with the focus. */
static void key(unsigned char vk)
{
    keybd_event(vk, 0, 0, 0);
    pump(STEP_MS);
    keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
    pump(STEP_MS);
}

/*
 * One of the current tool's options, @p row of @p rows, in the box the tool
 * box keeps under its buttons, 64 pixels high from 204 down.
 */
static void option(int row, int rows)
{
    RECT tools = rect_of(BAR_TOOLS, TOOLS);

    click_at(tools.left + 30, tools.top + 204 + (64 * (2 * row + 1)) / (2 * rows));
}

/* The picture red, and a black square on it, its outline drawn and filled. */
static void red_with_square(long left, long top, long right, long bottom)
{
    swatch(SWATCH_RED);
    tool(TOOL_FILL);
    canvas_click(5, 5);
    (void) canvas_shows(5, 5, RED);
    swatch(SWATCH_BLACK);
    tool(TOOL_RECTANGLE);
    canvas_drag(left, top, right, bottom);
    (void) canvas_shows((left + right) / 2, top, BLACK);
    tool(TOOL_FILL);
    canvas_click((left + right) / 2, (top + bottom) / 2);
    (void) canvas_shows((left + right) / 2, (top + bottom) / 2, BLACK);
}

/* A box's edit given its text, by the WM_SETTEXT SetDlgItemTextA would send it. */
static void type_into(void *box, int id, const char *text)
{
    (void) SendMessageA(GetDlgItem(box, id), WM_SETTEXT, 0, (long) text);
}

/* A box closed by one of its buttons, and what that has Paint do done. */
static int closed_with(void *box, unsigned int button)
{
    /* A message box numbers a lone OK IDCANCEL. */
    if (button == IDOK && GetDlgItem(box, IDOK) == 0) {
        button = IDCANCEL;
    }
    (void) PostMessageA(box, WM_COMMAND, button, 0);
    if (!gone(box)) {
        return 0;
    }
    finished();

    return 1;
}

/* A file box of ours, its name typed and OK pressed. */
static int through_box(unsigned int id, const char *title, const char *path)
{
    void *box;

    command(id);
    box = wait_window("#32770", title);
    if (box == 0) {
        return 0;
    }
    type_into(box, EDT1, path);

    return closed_with(box, IDOK);
}

/*
 * Save As with a type chosen in the box's list as its keys choose one, which
 * tells the box CBN_SELENDOK, and its name typed.
 */
static int save_as_type(const char *path, int type)
{
    void *box;
    void *types;

    command(ID_FILE_SAVE_AS);
    box = wait_window("#32770", "Save As");
    if (box == 0) {
        return 0;
    }
    types = GetDlgItem(box, CMB1);
    (void) SendMessageA(types, CB_SETCURSEL, (unsigned int) type, 0);
    (void) SendMessageA(box, WM_COMMAND, ((unsigned int) CBN_SELENDOK << 16) | CMB1,
                        (long) types);
    type_into(box, EDT1, path);

    return closed_with(box, IDOK);
}

/* Paint's question, answered @p id. */
static int answer_asked(unsigned int id)
{
    void *asked = wait_window("#32770", "Paint");

    if (asked == 0) {
        return 0;
    }
    (void) PostMessageA(asked, WM_COMMAND, id, 0);

    return gone(asked);
}

static unsigned long little(const unsigned char *bytes)
{
    return bytes[0] | ((unsigned long) bytes[1] << 8) | ((unsigned long) bytes[2] << 16) |
           ((unsigned long) bytes[3] << 24);
}

/* A 24-bit BMP's size, and its pixel at (x, y) from the top, or NO_PIXEL. */
static unsigned long pixel_of(const char *path, long x, long y, long *width_out, long *height_out)
{
    unsigned char header[54];
    unsigned char bgr[3];
    unsigned long got = 0;
    unsigned long answer = NO_PIXEL;
    void *file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);

    if (file == INVALID_HANDLE_VALUE) {
        return NO_PIXEL;
    }
    if (ReadFile(file, header, sizeof(header), &got, 0) && got == sizeof(header) &&
        header[0] == 'B' && header[1] == 'M' && header[28] == 24) {
        long width = (long) little(header + 18);
        long height = (long) little(header + 22);
        long stride = (width * 3 + 3) & ~3L;

        if (width_out != 0) {
            *width_out = width;
            *height_out = height;
        }
        if (x >= 0 && x < width && y >= 0 && y < height &&
            SetFilePointer(file, (long) little(header + 10) + (height - 1 - y) * stride + x * 3, 0,
                           FILE_BEGIN) != 0xFFFFFFFFUL &&
            ReadFile(file, bgr, sizeof(bgr), &got, 0) && got == sizeof(bgr)) {
            answer = RGB(bgr[2], bgr[1], bgr[0]);
        }
    }
    (void) CloseHandle(file);

    return answer;
}

/*
 * A BMP's depth, and the colour its pixel (x, y) from the top stands for, at
 * 24 bits or through its table at 1, 4 or 8, or NO_PIXEL.
 */
static unsigned long stored(const char *path, long x, long y, unsigned int *bits_out)
{
    unsigned char header[54];
    unsigned char bytes[4];
    unsigned long got = 0;
    unsigned long answer = NO_PIXEL;
    void *file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);

    *bits_out = 0;
    if (file == INVALID_HANDLE_VALUE) {
        return NO_PIXEL;
    }
    if (ReadFile(file, header, sizeof(header), &got, 0) && got == sizeof(header) &&
        header[0] == 'B' && header[1] == 'M') {
        unsigned int bits = header[28];
        long width = (long) little(header + 18);
        long height = (long) little(header + 22);
        long stride = ((width * (long) bits + 31) / 32) * 4;
        unsigned long row = little(header + 10) + (unsigned long) ((height - 1 - y) * stride);
        unsigned long table = 14UL + little(header + 14);

        *bits_out = bits;
        if (x >= 0 && x < width && y >= 0 && y < height && bits == 24 &&
            SetFilePointer(file, (long) (row + (unsigned long) x * 3UL), 0, FILE_BEGIN) !=
                0xFFFFFFFFUL &&
            ReadFile(file, bytes, 3, &got, 0) && got == 3) {
            answer = RGB(bytes[2], bytes[1], bytes[0]);
        } else if (x >= 0 && x < width && y >= 0 && y < height &&
                   (bits == 1 || bits == 4 || bits == 8) &&
                   SetFilePointer(file, (long) (row + (unsigned long) x * bits / 8UL), 0,
                                  FILE_BEGIN) != 0xFFFFFFFFUL &&
                   ReadFile(file, bytes, 1, &got, 0) && got == 1) {
            unsigned int index = bits == 8   ? bytes[0]
                                 : bits == 4 ? (x % 2 != 0 ? bytes[0] & 15U : bytes[0] >> 4)
                                             : (bytes[0] >> (7 - x % 8)) & 1U;

            if (SetFilePointer(file, (long) (table + index * 4UL), 0, FILE_BEGIN) !=
                    0xFFFFFFFFUL &&
                ReadFile(file, bytes, 4, &got, 0) && got == 4) {
                answer = RGB(bytes[2], bytes[1], bytes[0]);
            }
        }
    }
    (void) CloseHandle(file);

    return answer;
}

/* Whether a file is a RIFF palette, as Save Colors writes one. */
static int riff_palette(const char *path)
{
    unsigned char header[12];
    unsigned long got = 0;
    void *file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    int palette;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    palette = ReadFile(file, header, sizeof(header), &got, 0) && got == sizeof(header) &&
              header[0] == 'R' && header[1] == 'I' && header[2] == 'F' && header[3] == 'F' &&
              header[8] == 'P' && header[9] == 'A' && header[10] == 'L' && header[11] == ' ';
    (void) CloseHandle(file);

    return palette;
}

static unsigned long pixel(const char *path, long x, long y)
{
    return pixel_of(path, x, y, 0, 0);
}

/* The colour at (x, y) or one of its eight neighbours. */
static int near(const char *path, long x, long y, unsigned long colour)
{
    for (long dy = -1; dy <= 1; dy++) {
        for (long dx = -1; dx <= 1; dx++) {
            if (pixel(path, x + dx, y + dy) == colour) {
                return 1;
            }
        }
    }

    return 0;
}

static int sized(const char *path, long width, long height)
{
    long got_width = 0;
    long got_height = 0;

    return pixel_of(path, 0, 0, &got_width, &got_height) != NO_PIXEL && got_width == width &&
           got_height == height;
}

static int titled(const char *start)
{
    char title[64];
    int length = GetWindowTextA(paint, title, sizeof(title));

    for (int index = 0; start[index] != 0; index++) {
        char letter = index < length ? title[index] : 0;

        if (letter >= 'A' && letter <= 'Z') {
            letter = (char) (letter - 'A' + 'a');
        }
        if (letter != start[index]) {
            return 0;
        }
    }

    return 1;
}

/* Until the title starts so. */
static int retitled(const char *title)
{
    unsigned long start = GetTickCount();

    while (!titled(title)) {
        if (over(start, WAIT_MS)) {
            return 0;
        }
        pump(LOOK_MS);
    }

    return 1;
}

/*
 * Each tool drawn with the mouse, then their pixels in the picture saved;
 * then the white round the shapes filled from below them, which reaches
 * every white pixel but the ellipse's inside, to the right of the lines and
 * shapes too, and saved again.
 */
static void use_tools(void)
{
    static const char *const path = "C:\\TOOLS.BMP";
    static const char *const around = "C:\\AROUND.BMP";

    tool(TOOL_PENCIL);
    canvas_drag(10, 10, 30, 10);
    (void) canvas_shows(20, 10, BLACK);
    tool(TOOL_LINE);
    canvas_drag(10, 30, 60, 30);
    (void) canvas_shows(35, 30, BLACK);
    tool(TOOL_RECTANGLE);
    canvas_drag(10, 50, 50, 80);
    (void) canvas_shows(30, 50, BLACK);
    tool(TOOL_ELLIPSE);
    canvas_drag(70, 50, 110, 80);
    (void) canvas_shows(90, 50, BLACK);
    swatch(SWATCH_RED);
    tool(TOOL_FILL);
    canvas_click(30, 65);
    (void) canvas_shows(30, 65, RED);
    if (through_box(ID_FILE_SAVE_AS, "Save As", path) && sized(path, 640, 480)) {
        checks |= APP_MSPAINT_TOOLS_SAVED;
    }
    if (pixel(path, 20, 10) == BLACK && pixel(path, 20, 11) == WHITE &&
        pixel(path, 20, 9) == WHITE) {
        checks |= APP_MSPAINT_TOOLS_PENCIL;
    }
    if (pixel(path, 10, 30) == BLACK && pixel(path, 60, 30) == BLACK &&
        pixel(path, 61, 30) == WHITE && pixel(path, 35, 31) == WHITE) {
        checks |= APP_MSPAINT_TOOLS_LINE;
    }
    if (pixel(path, 30, 50) == BLACK && pixel(path, 10, 65) == BLACK &&
        pixel(path, 49, 65) == BLACK && pixel(path, 50, 65) == WHITE &&
        pixel(path, 30, 79) == BLACK && pixel(path, 30, 80) == WHITE) {
        checks |= APP_MSPAINT_TOOLS_RECTANGLE;
    }
    if (pixel(path, 90, 50) == BLACK && pixel(path, 90, 49) == WHITE &&
        pixel(path, 70, 65) == BLACK && pixel(path, 69, 65) == WHITE &&
        pixel(path, 109, 65) == BLACK && pixel(path, 110, 65) == WHITE &&
        pixel(path, 90, 79) == BLACK && pixel(path, 90, 80) == WHITE && pixel(path, 90, 65) == WHITE) {
        checks |= APP_MSPAINT_TOOLS_ELLIPSE;
    }
    if (pixel(path, 30, 65) == RED && pixel(path, 5, 5) == WHITE && pixel(path, 90, 65) == WHITE) {
        checks |= APP_MSPAINT_TOOLS_FILL;
    }
    swatch(SWATCH_BLUE);
    tool(TOOL_FILL);
    canvas_click(150, 150);
    (void) canvas_shows(150, 150, BLUE);
    if (through_box(ID_FILE_SAVE_AS, "Save As", around) && pixel(around, 150, 150) == BLUE &&
        pixel(around, 5, 5) == BLUE && pixel(around, 300, 10) == BLUE &&
        pixel(around, 300, 30) == BLUE && pixel(around, 60, 65) == BLUE &&
        pixel(around, 300, 65) == BLUE && pixel(around, 639, 479) == BLUE &&
        pixel(around, 90, 65) == WHITE && pixel(around, 30, 65) == RED) {
        checks |= APP_MSPAINT_TOOLS_FILL_AROUND;
    }
}

/* A picture saved, a new one, the first opened again, changed and saved over itself. */
static void use_files(void)
{
    static const char *const path = "C:\\TEST.BMP";

    swatch(SWATCH_RED);
    tool(TOOL_FILL);
    canvas_click(5, 5);
    (void) canvas_shows(5, 5, RED);
    if (through_box(ID_FILE_SAVE_AS, "Save As", path) && sized(path, 640, 480) &&
        pixel(path, 0, 0) == RED && pixel(path, 639, 479) == RED) {
        checks |= APP_MSPAINT_FILES_SAVED;
    }
    /* The picture has just been saved: a new one comes with no question. */
    command(ID_FILE_NEW);
    if (retitled("untitled - paint")) {
        checks |= APP_MSPAINT_FILES_NEW;
    }
    if (through_box(ID_FILE_OPEN, "Open", path) && titled("test")) {
        checks |= APP_MSPAINT_FILES_OPENED;
    }
    done(ID_IMAGE_INVERT);
    done(ID_FILE_SAVE);
    if (pixel(path, 0, 0) == CYAN && pixel(path, 639, 479) == CYAN) {
        checks |= APP_MSPAINT_FILES_RESAVED;
    }
}

/* One of Paint's own boxes, an edit or two set, then OK. */
static int paint_box(unsigned int id, const char *title, int edit, const char *text, int other,
                     const char *other_text)
{
    void *box;

    command(id);
    box = wait_window("#32770", title);
    if (box == 0) {
        return 0;
    }
    if (edit != 0) {
        type_into(box, edit, text);
    }
    if (other != 0) {
        type_into(box, other, other_text);
    }

    return closed_with(box, IDOK);
}

/* The picture on the clipboard, as a DIB or a bitmap, once Paint has put it there. */
static int picture_copied(void)
{
    unsigned long start = GetTickCount();

    do {
        if (IsClipboardFormatAvailable(CF_DIB) || IsClipboardFormatAvailable(CF_BITMAP)) {
            return 1;
        }
        pump(LOOK_MS);
    } while (!over(start, WAIT_MS));

    return 0;
}

/*
 * Until the clipboard holds a DIB @p width by @p height, all its bytes there:
 * one bigger than the screen needs as much room as Windows 95's clipboard
 * gave (run 12's Q100CLIP big).
 */
static int clipboard_holds_dib(long width, long height)
{
    unsigned long start = GetTickCount();

    do {
        void *block;
        const unsigned char *bytes;
        int held = 0;

        if (OpenClipboard(0)) {
            block = GetClipboardData(CF_DIB);
            bytes = block != 0 ? GlobalLock(block) : 0;
            if (bytes != 0) {
                unsigned long bits = (unsigned long) (bytes[14] | (bytes[15] << 8));
                unsigned long stride = (((unsigned long) width * bits + 31UL) / 32UL) * 4UL;

                held = (long) little(bytes + 4) == width && (long) little(bytes + 8) == height &&
                       GlobalSize(block) >= little(bytes) + stride * (unsigned long) height;
                (void) GlobalUnlock(block);
            }
            (void) CloseClipboard();
        }
        if (held) {
            return 1;
        }
        pump(LOOK_MS);
    } while (!over(start, WAIT_MS));

    return 0;
}

/* The Edit menu's commands through OLE's clipboard, then the Image menu's, Edit Colors and Zoom. */
static void use_edit(void)
{
    static const char *const path = "C:\\EDIT.BMP";
    void *colors;
    int copied;
    int drawn;

    swatch(SWATCH_RED);
    tool(TOOL_FILL);
    canvas_click(5, 5);
    (void) canvas_shows(5, 5, RED);
    swatch(SWATCH_BLACK);
    tool(TOOL_RECTANGLE);
    canvas_drag(20, 20, 60, 50);
    (void) canvas_shows(40, 20, BLACK);
    done(ID_EDIT_SELECT_ALL);
    done(ID_EDIT_COPY);
    copied = picture_copied();
    if (copied) {
        checks |= APP_MSPAINT_EDIT_COPIED;
    }

    command(ID_FILE_NEW);
    (void) answer_asked(IDNO);
    done(ID_EDIT_PASTE);
    if (through_box(ID_FILE_SAVE_AS, "Save As", path) && pixel(path, 5, 5) == RED &&
        pixel(path, 40, 20) == BLACK && pixel(path, 59, 35) == BLACK && pixel(path, 60, 35) == RED) {
        checks |= APP_MSPAINT_EDIT_PASTED;
    }
    /*
     * A black rectangle drawn and saved, then undone across the save, as
     * Windows 95's Paint undid its line after Ctrl+S (SHOTSPA7's PA36-PA37).
     * Paint writes the undone picture at the next save only once something
     * else is drawn: an undo alone leaves what it saved last as it was. Then
     * drawn again, a second drawn and undone: the first stays, the second
     * goes.
     */
    tool(TOOL_RECTANGLE);
    canvas_drag(100, 100, 140, 140);
    (void) canvas_shows(120, 100, BLACK);
    done(ID_FILE_SAVE);
    drawn = pixel(path, 120, 100) == BLACK;
    done(ID_EDIT_UNDO);
    canvas_drag(20, 150, 30, 160);
    (void) canvas_shows(25, 150, BLACK);
    done(ID_FILE_SAVE);
    if (drawn && pixel(path, 120, 100) == RED && pixel(path, 100, 120) == RED &&
        pixel(path, 25, 150) == BLACK) {
        checks |= APP_MSPAINT_EDIT_UNDONE_SAVED;
    }
    canvas_drag(100, 100, 140, 140);
    (void) canvas_shows(120, 100, BLACK);
    canvas_drag(150, 150, 190, 190);
    (void) canvas_shows(170, 150, BLACK);
    done(ID_EDIT_UNDO);
    done(ID_FILE_SAVE);
    if (pixel(path, 120, 100) == BLACK && pixel(path, 170, 150) == RED &&
        pixel(path, 150, 170) == RED) {
        checks |= APP_MSPAINT_EDIT_UNDONE;
    }
    done(ID_IMAGE_INVERT);
    done(ID_FILE_SAVE);
    if (pixel(path, 5, 5) == CYAN && pixel(path, 40, 20) == WHITE) {
        checks |= APP_MSPAINT_EDIT_INVERTED;
    }

    /* A white mark near the left, then the picture flipped left to right. */
    swatch(SWATCH_WHITE);
    tool(TOOL_RECTANGLE);
    canvas_drag(10, 10, 20, 20);
    (void) canvas_shows(15, 10, WHITE);
    if (paint_box(ID_IMAGE_FLIP, "Flip and Rotate", 0, 0, 0, 0)) {
        done(ID_FILE_SAVE);
        if (pixel(path, 629, 15) == WHITE && pixel(path, 630, 15) == CYAN &&
            pixel(path, 10, 15) == CYAN) {
            checks |= APP_MSPAINT_EDIT_FLIPPED;
        }
    }
    if (paint_box(ID_IMAGE_STRETCH, "Stretch and Skew", STRETCH_HORIZONTAL, "50", 0, 0)) {
        done(ID_FILE_SAVE);
        if (sized(path, 320, 480)) {
            checks |= APP_MSPAINT_EDIT_STRETCHED;
        }
    }
    if (paint_box(ID_IMAGE_ATTRIBUTES, "Attributes", ATTRIBUTES_WIDTH, "100", ATTRIBUTES_HEIGHT,
                  "80")) {
        done(ID_FILE_SAVE);
        if (sized(path, 100, 80)) {
            checks |= APP_MSPAINT_EDIT_ATTRIBUTES;
        }
    }

    command(ID_OPTIONS_EDIT_COLORS);
    colors = wait_window("#32770", "Edit Colors");
    if (colors != 0 && closed_with(colors, IDCANCEL)) {
        checks |= APP_MSPAINT_EDIT_COLORS;
    }
    done(ID_VIEW_ZOOM_LARGE);
    done(ID_VIEW_ZOOM_NORMAL);
    if (IsWindowVisible(paint) && titled("edit")) {
        checks |= APP_MSPAINT_EDIT_ZOOMED;
    }
}

/* Whether the file a Save As made shows a colour at a pixel, at a depth. */
static int stored_as(const char *path, long x, long y, unsigned long colour, unsigned int depth)
{
    unsigned int bits = 0;

    return stored(path, x, y, &bits) == colour && bits == depth;
}

/*
 * The picture red, saved in Save As's 24-bit, 256- and 16-colour types, then
 * yellow, saved as monochrome, which makes it black: white only where it
 * was white, as Windows 95 saved orange (SHOTSPA6's F1.BMP); each file's
 * depth and colour read back. Paint puts the monochrome picture back on its
 * canvas: black. The 16-colour file opened again shows red. First, while the picture is Paint's
 * new 24-bit one, the colours saved to a palette file are got back from it.
 */
static void use_formats(void)
{
    /*
     * Get Colors takes a palette into a 24-bit picture only, as Paint's new
     * one is. With a box of Paint's open to complain, its colour box takes
     * no click, and the next colour picked never shows.
     */
    int got = through_box(ID_OPTIONS_SAVE_COLORS, "Save Colors", "C:\\TEST.PAL") &&
              riff_palette("C:\\TEST.PAL") &&
              through_box(ID_OPTIONS_GET_COLORS, "Get Colors", "C:\\TEST.PAL");

    swatch(SWATCH_RED);
    if (got && colour_box_shows(RED, 0) && FindWindowA("#32770", "Paint") == 0) {
        checks |= APP_MSPAINT_FORMATS_PALETTE;
    }
    tool(TOOL_FILL);
    canvas_click(5, 5);
    (void) canvas_shows(5, 5, RED);
    if (save_as_type("C:\\F24.BMP", TYPE_24) && stored_as("C:\\F24.BMP", 100, 100, RED, 24)) {
        checks |= APP_MSPAINT_FORMATS_24;
    }
    if (save_as_type("C:\\F256.BMP", TYPE_256) && stored_as("C:\\F256.BMP", 100, 100, RED, 8)) {
        checks |= APP_MSPAINT_FORMATS_256;
    }
    if (save_as_type("C:\\F16.BMP", TYPE_16) && stored_as("C:\\F16.BMP", 100, 100, RED, 4)) {
        checks |= APP_MSPAINT_FORMATS_16;
    }
    swatch(SWATCH_YELLOW);
    tool(TOOL_FILL);
    canvas_click(5, 5);
    if (canvas_shows(5, 5, YELLOW) && save_as_type("C:\\F1.BMP", TYPE_MONO) &&
        stored_as("C:\\F1.BMP", 100, 100, BLACK, 1)) {
        checks |= APP_MSPAINT_FORMATS_MONO;
    }
    /* The colour box is black and white now: black is the colour the next commands settle on. */
    swatch(SWATCH_BLACK);
    if (canvas_shows(100, 100, BLACK) && canvas_shows(5, 5, BLACK)) {
        checks |= APP_MSPAINT_FORMATS_KEPT;
    }
    if (through_box(ID_FILE_OPEN, "Open", "C:\\F16.BMP") && titled("f16") &&
        canvas_shows(100, 100, RED)) {
        checks |= APP_MSPAINT_FORMATS_OPENED;
    }
}

/*
 * A bar hidden or shown: sent without settling first, which picks colours in
 * the colour box, as it may be hidden; nothing is pending from the pointer.
 */
static void toggle(unsigned int id)
{
    (void) SendMessageA(paint, WM_COMMAND, id, 0);
}

/* Whether a window of Paint's by its bar's id and its own shows. */
static int bar_shows(int bar, int id)
{
    return IsWindowVisible(GetDlgItem(GetDlgItem(paint, bar), id));
}

/*
 * The picture red; the colour box hidden and shown again, its square for
 * the left button red at once; the tool box and the status bar hidden and
 * shown again; the picture magnified, its thumbnail, shown with it, showing
 * red; View Bitmap showing the picture at the screen's corner until a click;
 * and Custom Zoom's box up and closed.
 */
static void use_view(void)
{
    void *thumbnail;
    RECT view;
    int hidden;

    swatch(SWATCH_RED);
    tool(TOOL_FILL);
    canvas_click(5, 5);
    (void) canvas_shows(5, 5, RED);

    toggle(ID_VIEW_COLOR_BOX);
    hidden = !bar_shows(BAR_COLORS, COLORS);
    toggle(ID_VIEW_COLOR_BOX);
    if (hidden && bar_shows(BAR_COLORS, COLORS) && colour_box_shows(RED, 5000)) {
        checks |= APP_MSPAINT_VIEW_COLORS;
    }
    toggle(ID_VIEW_TOOL_BOX);
    hidden = !bar_shows(BAR_TOOLS, TOOLS);
    toggle(ID_VIEW_TOOL_BOX);
    if (hidden && bar_shows(BAR_TOOLS, TOOLS)) {
        toggle(ID_VIEW_STATUS_BAR);
        hidden = !IsWindowVisible(GetDlgItem(paint, STATUS_BAR));
        toggle(ID_VIEW_STATUS_BAR);
        if (hidden && IsWindowVisible(GetDlgItem(paint, STATUS_BAR))) {
            checks |= APP_MSPAINT_VIEW_BARS;
        }
    }

    done(ID_VIEW_ZOOM_LARGE);
    thumbnail = wait_window(0, "Thumbnail");
    if (thumbnail != 0 && GetWindowRect(GetWindow(thumbnail, GW_CHILD), &view) &&
        screen_shows((view.left + view.right) / 2, (view.top + view.bottom) / 2, RED)) {
        checks |= APP_MSPAINT_VIEW_THUMBNAIL;
    }
    done(ID_VIEW_ZOOM_NORMAL);

    /* The screen's corner is not red until then. */
    if (screen_turns(5, 5, RED, 0)) {
        int shown;

        command(ID_VIEW_BITMAP);
        shown = screen_shows(5, 5, RED) && screen_shows(200, 200, RED);
        click_at(320, 240);
        if (shown && screen_turns(5, 5, RED, 0) && IsWindowVisible(paint)) {
            checks |= APP_MSPAINT_VIEW_BITMAP;
        }
    }

    if (paint_box(ID_VIEW_ZOOM_CUSTOM, "Custom Zoom", 0, 0, 0, 0)) {
        checks |= APP_MSPAINT_VIEW_ZOOM;
    }
    unsaved = 1;
}

/*
 * How many pixels of a 24-bit BMP's rectangle, from the top, are @p colour:
 * each row's run read at once.
 */
static int count_in(const char *path, long left, long top, long right, long bottom,
                    unsigned long colour)
{
    unsigned char header[54];
    unsigned char run[3 * 256];
    unsigned long got = 0;
    int count = 0;
    void *file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    if (ReadFile(file, header, sizeof(header), &got, 0) && got == sizeof(header) &&
        header[28] == 24 && right - left <= 256) {
        long width = (long) little(header + 18);
        long height = (long) little(header + 22);
        long stride = (width * 3 + 3) & ~3L;

        for (long y = top; y < bottom && y < height; y++) {
            unsigned long at = little(header + 10) + (unsigned long) ((height - 1 - y) * stride) +
                               (unsigned long) left * 3UL;

            if (SetFilePointer(file, (long) at, 0, FILE_BEGIN) == 0xFFFFFFFFUL ||
                !ReadFile(file, run, (unsigned long) (right - left) * 3UL, &got, 0)) {
                break;
            }
            for (long x = 0; x < right - left && (unsigned long) x * 3UL + 2UL < got; x++) {
                count += RGB(run[x * 3 + 2], run[x * 3 + 1], run[x * 3]) == colour;
            }
        }
    }
    (void) CloseHandle(file);

    return count;
}

/*
 * The airbrush held still on red: its dots round the point, none past its
 * reach. The eraser dragged with the left button leaves white; with the
 * right, across a black square and the red beside it, it turns the black it
 * passes white and leaves the red. The picker takes red from the picture,
 * which a pencil stroke then draws.
 */
static void use_spray(void)
{
    static const char *const path = "C:\\SPRAY.BMP";
    int picked;

    red_with_square(120, 20, 160, 60);
    tool(TOOL_AIRBRUSH);
    canvas_hold(60, 60, SPRAY_MS);
    tool(TOOL_ERASER);
    canvas_drag(20, 120, 100, 120);
    (void) canvas_shows(80, 120, WHITE);
    canvas_drag_with(100, 40, 180, 40, MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP);
    (void) canvas_shows(140, 40, WHITE);
    tool(TOOL_PICKER);
    canvas_click(60, 180);
    picked = colour_box_shows(RED, WAIT_MS);
    tool(TOOL_PENCIL);
    canvas_drag(30, 120, 50, 120);
    (void) canvas_shows(40, 120, RED);
    if (!through_box(ID_FILE_SAVE_AS, "Save As", path)) {
        return;
    }
    if (count_in(path, 56, 56, 65, 65, BLACK) >= 10 && pixel(path, 72, 60) == RED &&
        pixel(path, 48, 60) == RED && pixel(path, 60, 72) == RED && pixel(path, 60, 48) == RED) {
        checks |= APP_MSPAINT_SPRAY_AIRBRUSH;
    }
    if (pixel(path, 80, 120) == WHITE && pixel(path, 80, 132) == RED) {
        checks |= APP_MSPAINT_SPRAY_ERASED;
    }
    if (pixel(path, 140, 40) == WHITE && pixel(path, 110, 40) == RED &&
        pixel(path, 140, 56) == BLACK) {
        checks |= APP_MSPAINT_SPRAY_COLOR_ERASED;
    }
    if (picked && pixel(path, 30, 120) == RED && pixel(path, 50, 120) == RED &&
        pixel(path, 40, 121) != RED) {
        checks |= APP_MSPAINT_SPRAY_PICKED;
    }
}

/*
 * The text tool's box dragged on red with each of its options, opaque then
 * transparent, two letters typed into each in black and set down by
 * choosing another tool: letters in both, the box's ground white in the
 * first and red in the second. The Fonts toolbar shows with the first box.
 */
static void use_text(void)
{
    static const char *const path = "C:\\TEXT.BMP";
    int fonts;

    swatch(SWATCH_RED);
    tool(TOOL_FILL);
    canvas_click(5, 5);
    (void) canvas_shows(5, 5, RED);
    swatch(SWATCH_BLACK);
    tool(TOOL_TEXT);
    option(0, 2);
    canvas_drag(20, 20, 180, 70);
    fonts = wait_window(0, "Fonts") != 0;
    key('W');
    key('W');
    tool(TOOL_PENCIL);
    tool(TOOL_TEXT);
    option(1, 2);
    canvas_drag(20, 120, 180, 170);
    key('W');
    key('W');
    tool(TOOL_PENCIL);
    if (!through_box(ID_FILE_SAVE_AS, "Save As", path)) {
        return;
    }
    if (fonts) {
        checks |= APP_MSPAINT_TEXT_FONTS;
    }
    if (count_in(path, 20, 20, 70, 50, BLACK) > 0 && pixel(path, 170, 62) == WHITE) {
        checks |= APP_MSPAINT_TEXT_OPAQUE;
    }
    if (count_in(path, 20, 120, 70, 150, BLACK) > 0 && pixel(path, 170, 162) == RED) {
        checks |= APP_MSPAINT_TEXT_TRANSPARENT;
    }
}

/*
 * On red, in black: a curve bent once through its middle, a triangle closed
 * with a double click, a rounded rectangle, a brush stroke, the widest line,
 * a line in the background's white with the right button, and a rectangle
 * filled without its outline, all of it the background's white.
 */
static void use_shapes(void)
{
    static const char *const path = "C:\\SHAPES.BMP";

    swatch(SWATCH_RED);
    tool(TOOL_FILL);
    canvas_click(5, 5);
    (void) canvas_shows(5, 5, RED);
    swatch(SWATCH_BLACK);
    tool(TOOL_CURVE);
    canvas_drag(20, 20, 120, 20);
    canvas_drag(70, 20, 70, 60);
    canvas_click(70, 60);
    tool(TOOL_POLYGON);
    canvas_drag(20, 100, 100, 100);
    canvas_click(60, 160);
    canvas_click(60, 160);
    tool(TOOL_ROUNDED);
    canvas_drag(130, 100, 190, 160);
    tool(TOOL_BRUSH);
    canvas_drag(130, 20, 190, 20);
    tool(TOOL_LINE);
    option(4, 5);
    canvas_drag(20, 200, 120, 200);
    option(0, 5);
    canvas_drag_with(20, 240, 120, 240, MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_RIGHTUP);
    tool(TOOL_RECTANGLE);
    option(2, 3);
    canvas_drag(130, 190, 190, 250);
    (void) canvas_shows(160, 220, WHITE);
    if (!through_box(ID_FILE_SAVE_AS, "Save As", path)) {
        return;
    }
    if (near(path, 20, 20, BLACK) && near(path, 120, 20, BLACK) && near(path, 70, 50, BLACK) &&
        pixel(path, 70, 20) == RED) {
        checks |= APP_MSPAINT_SHAPES_CURVE;
    }
    if (near(path, 60, 100, BLACK) && near(path, 40, 130, BLACK) && near(path, 80, 130, BLACK) &&
        pixel(path, 60, 125) == RED) {
        checks |= APP_MSPAINT_SHAPES_POLYGON;
    }
    if (pixel(path, 160, 100) == BLACK && pixel(path, 130, 130) == BLACK &&
        pixel(path, 189, 130) == BLACK && pixel(path, 160, 159) == BLACK &&
        pixel(path, 190, 130) == RED && pixel(path, 130, 100) == RED &&
        pixel(path, 160, 130) == RED) {
        checks |= APP_MSPAINT_SHAPES_ROUNDED;
    }
    if (near(path, 160, 20, BLACK) && pixel(path, 160, 30) == RED) {
        checks |= APP_MSPAINT_SHAPES_BRUSH;
    }
    if (pixel(path, 70, 199) == BLACK && pixel(path, 70, 201) == BLACK &&
        pixel(path, 70, 207) == RED) {
        checks |= APP_MSPAINT_SHAPES_WIDE;
    }
    if (pixel(path, 20, 240) == WHITE && pixel(path, 70, 240) == WHITE &&
        pixel(path, 120, 240) == WHITE && pixel(path, 121, 240) == RED) {
        checks |= APP_MSPAINT_SHAPES_RIGHT;
    }
    /*
     * Paint asks for a pixel more on each side when there is no outline, and
     * GDI, with no pen, leaves the last column and row out.
     */
    if (pixel(path, 160, 220) == WHITE && pixel(path, 129, 189) == WHITE &&
        pixel(path, 128, 220) == RED && pixel(path, 160, 188) == RED &&
        pixel(path, 189, 249) == WHITE && pixel(path, 190, 220) == RED &&
        pixel(path, 160, 250) == RED) {
        checks |= APP_MSPAINT_SHAPES_FILLED;
    }
}

/*
 * A black square on red selected and dragged 100 to the right: white where
 * it was. Another, dragged with Ctrl held: copied. The moved one selected
 * and cleared with Del; the first of the pair cut, the picture on the
 * clipboard; the other copied to a file of its size, both corners of the
 * drag in it, and cleared, the file pasted back where the last selection
 * was (SHOTSPA7: PIECE.BMP 71x51 for a 70x50 drag; PA38).
 */
static void use_select(void)
{
    static const char *const path = "C:\\SELECT.BMP";
    static const char *const piece = "C:\\PIECE.BMP";
    long width = 0;
    long height = 0;

    red_with_square(10, 10, 50, 50);
    tool(TOOL_RECTANGLE);
    canvas_drag(10, 100, 50, 140);
    tool(TOOL_FILL);
    canvas_click(30, 120);
    (void) canvas_shows(30, 120, BLACK);
    tool(TOOL_SELECT);
    canvas_drag(5, 5, 55, 55);
    canvas_drag(30, 30, 130, 30);
    canvas_click(30, 230);
    (void) canvas_shows(130, 30, BLACK);
    if (through_box(ID_FILE_SAVE_AS, "Save As", path) && pixel(path, 30, 30) == WHITE &&
        pixel(path, 130, 30) == BLACK) {
        checks |= APP_MSPAINT_SELECT_MOVED;
    }
    canvas_drag(5, 95, 55, 145);
    keybd_event(VK_CONTROL, 0, 0, 0);
    pump(STEP_MS);
    canvas_drag(30, 120, 130, 120);
    keybd_event(VK_CONTROL, 0, KEYEVENTF_KEYUP, 0);
    pump(STEP_MS);
    canvas_click(30, 230);
    (void) canvas_shows(130, 120, BLACK);
    done(ID_FILE_SAVE);
    if (pixel(path, 30, 120) == BLACK && pixel(path, 130, 120) == BLACK) {
        checks |= APP_MSPAINT_SELECT_COPIED;
    }
    canvas_drag(100, 0, 160, 60);
    key(VK_DELETE);
    (void) canvas_shows(130, 30, WHITE);
    canvas_click(30, 230);
    done(ID_FILE_SAVE);
    if (pixel(path, 130, 30) == WHITE) {
        checks |= APP_MSPAINT_SELECT_CLEARED;
    }
    canvas_drag(5, 95, 55, 145);
    done(ID_EDIT_CUT);
    (void) canvas_shows(30, 120, WHITE);
    canvas_click(30, 230);
    done(ID_FILE_SAVE);
    if (pixel(path, 30, 120) == WHITE && picture_copied()) {
        checks |= APP_MSPAINT_SELECT_CUT;
    }
    canvas_drag(105, 95, 155, 145);
    if (through_box(ID_EDIT_COPY_TO, "Copy To", piece) &&
        pixel_of(piece, 25, 25, &width, &height) == BLACK && width == 51 && height == 51) {
        checks |= APP_MSPAINT_SELECT_COPY_TO;
    }
    key(VK_DELETE);
    canvas_click(30, 230);
    if (through_box(ID_EDIT_PASTE_FROM, "Paste From", piece)) {
        canvas_click(100, 230);
        done(ID_FILE_SAVE);
        if (pixel(path, 130, 120) == BLACK && pixel(path, 25, 25) == WHITE) {
            checks |= APP_MSPAINT_SELECT_PASTED;
        }
    }
}

/* One of Paint's own boxes, one of its buttons clicked, then OK. */
static int paint_box_click(unsigned int id, const char *title, int button)
{
    void *box;

    command(id);
    box = wait_window("#32770", title);
    if (box == 0) {
        return 0;
    }
    (void) SendMessageA(GetDlgItem(box, button), BM_CLICK, 0, 0);

    return closed_with(box, IDOK);
}

/*
 * A black square on red, saved. Rotated by a right angle: 480 by 640, the
 * square at a corner. Skewed ten degrees across: wider. Inverted, and
 * inverted back. Three lines drawn and three Undos: the picture as it was
 * there (the skew left white beside its rows).
 * Clear Image: white. Red again, then Attributes' black and white, its
 * question answered Yes: the picture black or white.
 */
static void use_image(void)
{
    static const char *const path = "C:\\IMAGE.BMP";
    unsigned long before[3];
    unsigned int bits = 0;
    unsigned long colour;
    int drawn;
    long width = 0;
    long height = 0;
    void *box;

    red_with_square(10, 10, 50, 50);
    if (!through_box(ID_FILE_SAVE_AS, "Save As", path)) {
        return;
    }
    if (paint_box_click(ID_IMAGE_FLIP, "Flip and Rotate", FLIP_ROTATE_ANGLE)) {
        done(ID_FILE_SAVE);
        if (sized(path, 480, 640) && (near(path, 449, 30, BLACK) || near(path, 30, 609, BLACK)) &&
            pixel(path, 30, 30) == RED) {
            checks |= APP_MSPAINT_IMAGE_ROTATED;
        }
    }
    if (paint_box(ID_IMAGE_STRETCH, "Stretch and Skew", SKEW_HORIZONTAL, "10", 0, 0)) {
        done(ID_FILE_SAVE);
        if (pixel_of(path, 0, 0, &width, &height) != NO_PIXEL && width > 480 && height == 640) {
            checks |= APP_MSPAINT_IMAGE_SKEWED;
        }
    }
    done(ID_IMAGE_INVERT);
    done(ID_FILE_SAVE);
    colour = pixel(path, 240, 320);
    done(ID_IMAGE_INVERT);
    done(ID_FILE_SAVE);
    if (colour == CYAN && pixel(path, 240, 320) == RED) {
        checks |= APP_MSPAINT_IMAGE_INVERTED;
    }
    before[0] = pixel(path, 70, 150);
    before[1] = pixel(path, 70, 160);
    before[2] = pixel(path, 70, 170);
    tool(TOOL_LINE);
    canvas_drag(20, 150, 120, 150);
    canvas_drag(20, 160, 120, 160);
    canvas_drag(20, 170, 120, 170);
    drawn = canvas_shows(70, 150, BLACK) && canvas_shows(70, 170, BLACK);
    done(ID_EDIT_UNDO);
    done(ID_EDIT_UNDO);
    done(ID_EDIT_UNDO);
    done(ID_FILE_SAVE);
    if (drawn && before[0] != NO_PIXEL && pixel(path, 70, 150) == before[0] &&
        pixel(path, 70, 160) == before[1] && pixel(path, 70, 170) == before[2]) {
        checks |= APP_MSPAINT_IMAGE_UNDONE;
    }
    done(ID_IMAGE_CLEAR);
    done(ID_FILE_SAVE);
    if (pixel(path, 5, 5) == WHITE && pixel(path, 240, 320) == WHITE) {
        checks |= APP_MSPAINT_IMAGE_CLEARED;
    }
    swatch(SWATCH_RED);
    tool(TOOL_FILL);
    canvas_click(5, 5);
    (void) canvas_shows(5, 5, RED);
    command(ID_IMAGE_ATTRIBUTES);
    box = wait_window("#32770", "Attributes");
    if (box != 0) {
        (void) SendMessageA(GetDlgItem(box, ATTRIBUTES_BLACK_WHITE), BM_CLICK, 0, 0);
        (void) PostMessageA(box, WM_COMMAND, IDOK, 0);
        if (answer_asked(IDYES) && gone(box)) {
            /* The colour box is black and white from now on, with no red to settle on. */
            swatch(SWATCH_BLACK);
            done(ID_FILE_SAVE);
            colour = stored(path, 5, 5, &bits);
            if (colour == BLACK || colour == WHITE) {
                checks |= APP_MSPAINT_IMAGE_BLACK_WHITE;
            }
        }
    }
}

/* A box Paint opens that only answers: up, then dismissed, Paint still there. */
static int answers(unsigned int id)
{
    void *box;

    command(id);
    box = wait_window("#32770", 0);

    return box != 0 && closed_with(box, IDOK) && IsWindow(paint) && IsWindowVisible(paint);
}

/*
 * Each box that only answers, one at a time, Paint still there after each.
 * The picture is changed first: Paint offers Set As Wallpaper only for a
 * picture with something on it, and for one never saved it says it must be,
 * then opens Save As.
 */
static void use_boxes(void)
{
    swatch(SWATCH_RED);
    tool(TOOL_FILL);
    canvas_click(5, 5);
    (void) canvas_shows(5, 5, RED);
    if (answers(ID_FILE_PRINT)) {
        checks |= APP_MSPAINT_BOXES_PRINT;
    }
    if (answers(ID_FILE_PAGE_SETUP)) {
        checks |= APP_MSPAINT_BOXES_PAGE_SETUP;
    }
    if (answers(ID_FILE_PRINT_PREVIEW)) {
        checks |= APP_MSPAINT_BOXES_PREVIEW;
    }
    if (answers(ID_HELP_TOPICS)) {
        checks |= APP_MSPAINT_BOXES_HELP;
    }
    if (answers(ID_APP_ABOUT)) {
        checks |= APP_MSPAINT_BOXES_ABOUT;
    }
    if (answers(ID_FILE_WALLPAPER_TILED)) {
        void *box = wait_window("#32770", "Save As");

        if (box != 0 && closed_with(box, IDCANCEL)) {
            checks |= APP_MSPAINT_BOXES_WALLPAPER;
        }
    }
    unsaved = 1;
}

/* Whether the Desktop key's value is @p expected, letters compared without case. */
static int desktop_value(const char *name, const char *expected)
{
    char value[64];
    unsigned long size = sizeof(value);
    void *key;
    long found;
    int index = 0;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Control Panel\\Desktop", 0, KEY_READ, &key) != 0) {
        return 0;
    }
    found = RegQueryValueExA(key, name, 0, 0, (unsigned char *) value, &size);
    (void) RegCloseKey(key);
    if (found != 0) {
        return 0;
    }
    for (; expected[index] != 0; index++) {
        char letter = value[index];

        if (letter >= 'a' && letter <= 'z') {
            letter = (char) (letter - 'a' + 'A');
        }
        if (letter != expected[index]) {
            return 0;
        }
    }

    return value[index] == 0;
}

/*
 * A picture made 100 by 80, red with a blue square near its corner, saved,
 * then set as the wallpaper: tiled, its tiles on the desktop where no window
 * lies, the Desktop key holding its path and TileWallpaper "1"; centred, the
 * picture in the screen's middle, the desktop's colour round it, and
 * TileWallpaper "0".
 */
static void use_wallpaper(void)
{
    static const char *const path = "C:\\WALL.BMP";

    if (!paint_box(ID_IMAGE_ATTRIBUTES, "Attributes", ATTRIBUTES_WIDTH, "100", ATTRIBUTES_HEIGHT,
                   "80")) {
        return;
    }
    swatch(SWATCH_RED);
    tool(TOOL_FILL);
    canvas_click(50, 50);
    (void) canvas_shows(50, 50, RED);
    swatch(SWATCH_BLUE);
    tool(TOOL_RECTANGLE);
    canvas_drag(2, 2, 20, 20);
    tool(TOOL_FILL);
    canvas_click(10, 10);
    (void) canvas_shows(10, 10, BLUE);
    if (!through_box(ID_FILE_SAVE_AS, "Save As", path)) {
        return;
    }
    command(ID_FILE_WALLPAPER_TILED);
    if (screen_shows(610, 410, BLUE) && screen_shows(630, 450, RED) &&
        screen_shows(510, 330, BLUE)) {
        checks |= APP_MSPAINT_WALLPAPER_TILED;
    }
    finished();
    if (desktop_value("Wallpaper", "C:\\WALL.BMP") && desktop_value("TileWallpaper", "1")) {
        checks |= APP_MSPAINT_WALLPAPER_KEPT;
    }
    command(ID_FILE_WALLPAPER_CENTERED);
    if (screen_shows(300, 250, RED) && screen_shows(610, 410, TEAL)) {
        finished();
        if (desktop_value("TileWallpaper", "0")) {
            checks |= APP_MSPAINT_WALLPAPER_CENTRED;
        }
    }
}

static int asked_for(const char *word)
{
    const char *line = GetCommandLineA();

    for (; *line != 0; line++) {
        int index = 0;

        while (word[index] != 0 && line[index] == word[index]) {
            index++;
        }
        if (word[index] == 0) {
            return 1;
        }
    }

    return 0;
}

/*
 * A picture bigger than the screen copied whole: its 1024x768 DIB on the
 * clipboard, beside the OLE stream Paint grows past a megabyte to make it.
 */
static void use_big(void)
{
    if (paint_box(ID_IMAGE_ATTRIBUTES, "Attributes", ATTRIBUTES_WIDTH, "1024", ATTRIBUTES_HEIGHT,
                  "768")) {
        done(ID_EDIT_SELECT_ALL);
        done(ID_EDIT_COPY);
        if (clipboard_holds_dib(1024, 768)) {
            checks |= APP_MSPAINT_BIG_COPIED;
        }
    }
    unsaved = 1;
}

/*
 * Paint closed and ended: its question whether to save answered No, and
 * asked only of a picture that has changed since it was saved.
 */
static int closes(void *process)
{
    unsigned long start = GetTickCount();
    int asked = 0;

    (void) PostMessageA(paint, WM_CLOSE, 0, 0);
    while (WaitForSingleObject(process, 0) != 0) {
        void *question = FindWindowA("#32770", "Paint");

        if (question != 0 && IsWindowVisible(question) && !asked) {
            asked = 1;
            (void) PostMessageA(question, WM_COMMAND, IDNO, 0);
        }
        if (over(start, WAIT_MS)) {
            return 0;
        }
        pump(LOOK_MS);
    }

    return asked == unsaved;
}

void mainCRTStartup(void)
{
    static char command_line[] = "\"C:\\Program Files\\Accessories\\MSPAINT.EXE\"";
    STARTUPINFOA startup = {sizeof(startup)};
    PROCESS_INFORMATION started;
    unsigned long code = 1;

    if (!CreateProcessA(0, command_line, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    paint = wait_window(PAINT_CLASS, 0);
    if (paint != 0 && colour_box_shows(BLACK, WAIT_MS)) {
        checks |= APP_MSPAINT_USE_STARTED;
        if (asked_for("/tools")) {
            use_tools();
        } else if (asked_for("/files")) {
            use_files();
        } else if (asked_for("/edit")) {
            use_edit();
        } else if (asked_for("/formats")) {
            use_formats();
        } else if (asked_for("/view")) {
            use_view();
        } else if (asked_for("/spray")) {
            use_spray();
        } else if (asked_for("/text")) {
            use_text();
        } else if (asked_for("/shapes")) {
            use_shapes();
        } else if (asked_for("/select")) {
            use_select();
        } else if (asked_for("/image")) {
            use_image();
        } else if (asked_for("/boxes")) {
            use_boxes();
        } else if (asked_for("/wallpaper")) {
            use_wallpaper();
        } else if (asked_for("/big")) {
            use_big();
        }
        settle();
        if (closes(started.hProcess) && GetExitCodeProcess(started.hProcess, &code) && code == 0) {
            checks |= APP_MSPAINT_USE_CLOSED;
        }
        if (!ran_out) {
            checks |= APP_MSPAINT_USE_WAITED;
        }
    }
    (void) CloseHandle(started.hThread);
    (void) CloseHandle(started.hProcess);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
