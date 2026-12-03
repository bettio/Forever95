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
 *   /tools  the pencil, line, rectangle, ellipse and fill drawn on the canvas;
 *   /files  a picture saved, a new one, the saved one opened, changed and
 *           saved again;
 *   /edit   Select All, Copy and Paste through OLE, Undo of a drawing, Invert Colors,
 *           Flip, Stretch, Attributes, Edit Colors and Zoom.
 * The pixels are Paint's, drawn by our GDI, so each check reads a pixel well
 * inside a shape or on its edge, give or take one (PROVISIONAL until B7's
 * SHOTSM). It reports through its exit status (ADR-029).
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

#define PAINT_CLASS "MSPaintApp"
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
#define ID_VIEW_ZOOM_NORMAL 37670
#define ID_VIEW_ZOOM_LARGE 37671
#define ID_IMAGE_FLIP 37680
#define ID_IMAGE_STRETCH 37681
#define ID_IMAGE_INVERT 37682
#define ID_IMAGE_ATTRIBUTES 37683
#define ID_OPTIONS_EDIT_COLORS 6869

/* Its windows: the view's image window, the tool box and the colour box, in their bars. */
#define PANE_VIEW 59648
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
#define SWATCH_BLACK 0, 0, BLACK
#define SWATCH_WHITE 0, 1, WHITE
#define SWATCH_RED 2, 1, RED

/* The boxes' controls: the file name, and Paint's own boxes' edits. */
#define EDT1 0x0480
#define STRETCH_HORIZONTAL 1019
#define ATTRIBUTES_WIDTH 264
#define ATTRIBUTES_HEIGHT 266

#define RGB(r, g, b) ((unsigned long) (r) | ((unsigned long) (g) << 8) | ((unsigned long) (b) << 16))
#define BLACK RGB(0, 0, 0)
#define WHITE RGB(0xFF, 0xFF, 0xFF)
#define RED RGB(0xFF, 0, 0)
#define CYAN RGB(0, 0xFF, 0xFF)
#define NO_PIXEL 0xFFFFFFFFUL

#define WAIT_MS 120000UL
#define ASK_MS 10000UL
#define STEP_MS 60UL
#define SETTLE_MS 1500UL

static void *paint;
static unsigned long checks;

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

/* A top-level window of the class and title, visible, or 0 after a wait. */
static void *wait_window(const char *kind, const char *title, unsigned long ms)
{
    unsigned long start = GetTickCount();

    do {
        void *found = FindWindowA(kind, title);

        if (found != 0 && IsWindowVisible(found)) {
            return found;
        }
        pump(50);
    } while (GetTickCount() - start < ms);

    return 0;
}

static int gone(void *window)
{
    unsigned long start = GetTickCount();

    while (IsWindow(window) && IsWindowVisible(window)) {
        if (GetTickCount() - start > WAIT_MS) {
            return 0;
        }
        pump(50);
    }

    return 1;
}

static void pointer_to(long x, long y, unsigned long buttons)
{
    unsigned long dx = ((unsigned long) x * 65536UL + 639UL) / 640UL;
    unsigned long dy = ((unsigned long) y * 65536UL + 479UL) / 480UL;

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

/* Until the colour box's square for the left button, at its top left, shows a colour. */
static int colour_box_shows(unsigned long colour, unsigned long ms)
{
    RECT colors = rect_of(BAR_COLORS, COLORS);
    unsigned long start = GetTickCount();
    void *screen = GetDC(0);
    int shown;

    while (!(shown = GetPixel(screen, colors.left + 13, colors.top + 21) == colour) &&
           GetTickCount() - start < ms) {
        pump(STEP_MS);
    }
    (void) ReleaseDC(0, screen);

    return shown;
}

/*
 * A colour for the left button, picked when the colour box shows it. A
 * swatch already chosen is not clicked: a second click on it soon after the
 * first would be a double-click, which opens Edit Colors.
 */
static void swatch(int column, int row, unsigned long colour)
{
    RECT colors = rect_of(BAR_COLORS, COLORS);

    if (!colour_box_shows(colour, 0)) {
        click_at(colors.left + 40 + 16 * column, colors.top + 16 + 16 * row);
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
    pump(SETTLE_MS);
}

/* A command that opens nothing: sent, so it is done, a picture saved, when the send returns. */
static void done(unsigned int id)
{
    settle();
    (void) SendMessageA(paint, WM_COMMAND, id, 0);
    pump(STEP_MS);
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
    do {
        for (long dy = -1; dy <= 1 && !shown; dy++) {
            for (long dx = -1; dx <= 1 && !shown; dx++) {
                shown = GetPixel(screen, left + x + dx, top + y + dy) == colour;
            }
        }
        if (!shown) {
            pump(100);
        }
    } while (!shown && GetTickCount() - start < WAIT_MS);
    (void) ReleaseDC(0, screen);

    return shown;
}

static void canvas_click(long x, long y)
{
    long left;
    long top;

    canvas_origin(&left, &top);
    click_at(left + x, top + y);
}

/* A drag on the canvas from one picture point to another, in eight steps. */
static void canvas_drag(long x0, long y0, long x1, long y1)
{
    long left;
    long top;

    canvas_origin(&left, &top);
    pointer_to(left + x0, top + y0, 0);
    pointer_to(left + x0, top + y0, MOUSEEVENTF_LEFTDOWN);
    for (long step = 1; step <= 8; step++) {
        pointer_to(left + x0 + (x1 - x0) * step / 8, top + y0 + (y1 - y0) * step / 8, 0);
    }
    pointer_to(left + x1, top + y1, MOUSEEVENTF_LEFTUP);
    pump(SETTLE_MS);
}

/*
 * A box's edit given its text. SetDlgItemTextA would do here on Windows 95,
 * but ours sends only to the caller's own windows.
 */
static void type_into(void *box, int id, const char *text)
{
    (void) SendMessageA(GetDlgItem(box, id), WM_SETTEXT, 0, (long) text);
}

/* A file box of ours, its name typed and OK pressed. */
static int through_box(unsigned int id, const char *title, const char *path)
{
    void *box;

    settle();
    (void) PostMessageA(paint, WM_COMMAND, id, 0);
    box = wait_window("#32770", title, WAIT_MS);
    if (box == 0) {
        return 0;
    }
    type_into(box, EDT1, path);
    (void) PostMessageA(box, WM_COMMAND, IDOK, 0);
    if (!gone(box)) {
        return 0;
    }
    pump(SETTLE_MS);

    return 1;
}

/* Paint asking whether to save, answered No, if it asks within a while. */
static void decline_saving(void)
{
    void *asked = wait_window("#32770", "Paint", ASK_MS);

    if (asked != 0) {
        (void) PostMessageA(asked, WM_COMMAND, IDNO, 0);
        (void) gone(asked);
    }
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

/* Each tool drawn with the mouse, then their pixels in the picture saved. */
static void use_tools(void)
{
    static const char *const path = "C:\\TOOLS.BMP";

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
    if (near(path, 20, 10, BLACK) && pixel(path, 20, 14) == WHITE) {
        checks |= APP_MSPAINT_TOOLS_PENCIL;
    }
    if (near(path, 35, 30, BLACK) && pixel(path, 35, 34) == WHITE) {
        checks |= APP_MSPAINT_TOOLS_LINE;
    }
    if (near(path, 30, 50, BLACK) && near(path, 10, 65, BLACK) && near(path, 50, 65, BLACK) &&
        near(path, 30, 80, BLACK)) {
        checks |= APP_MSPAINT_TOOLS_RECTANGLE;
    }
    if (near(path, 90, 50, BLACK) && near(path, 70, 65, BLACK) && pixel(path, 90, 65) == WHITE) {
        checks |= APP_MSPAINT_TOOLS_ELLIPSE;
    }
    if (pixel(path, 30, 65) == RED && pixel(path, 5, 5) == WHITE && pixel(path, 90, 65) == WHITE) {
        checks |= APP_MSPAINT_TOOLS_FILL;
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
    command(ID_FILE_NEW);
    decline_saving();
    if (titled("untitled - paint")) {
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

    settle();
    (void) PostMessageA(paint, WM_COMMAND, id, 0);
    box = wait_window("#32770", title, WAIT_MS);
    if (box == 0) {
        return 0;
    }
    if (edit != 0) {
        type_into(box, edit, text);
    }
    if (other != 0) {
        type_into(box, other, other_text);
    }
    (void) PostMessageA(box, WM_COMMAND, IDOK, 0);
    if (!gone(box)) {
        return 0;
    }
    pump(SETTLE_MS);

    return 1;
}

/* The picture on the clipboard, as a DIB or a bitmap, once Paint has put it there. */
static int picture_copied(void)
{
    unsigned long start = GetTickCount();

    do {
        if (IsClipboardFormatAvailable(CF_DIB) || IsClipboardFormatAvailable(CF_BITMAP)) {
            return 1;
        }
        pump(100);
    } while (GetTickCount() - start < WAIT_MS);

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
    decline_saving();
    done(ID_EDIT_PASTE);
    if (through_box(ID_FILE_SAVE_AS, "Save As", path) && pixel(path, 5, 5) == RED &&
        near(path, 40, 20, BLACK)) {
        checks |= APP_MSPAINT_EDIT_PASTED;
    }
    /*
     * A black rectangle drawn and saved, then a second drawn and undone:
     * the first stays, the second goes (an Undo across a save is not asked).
     */
    tool(TOOL_RECTANGLE);
    canvas_drag(100, 100, 140, 140);
    (void) canvas_shows(120, 100, BLACK);
    done(ID_FILE_SAVE);
    drawn = near(path, 120, 100, BLACK);
    canvas_drag(150, 150, 190, 190);
    (void) canvas_shows(170, 150, BLACK);
    done(ID_EDIT_UNDO);
    done(ID_FILE_SAVE);
    if (drawn && near(path, 120, 100, BLACK) && pixel(path, 170, 150) == RED &&
        pixel(path, 150, 170) == RED) {
        checks |= APP_MSPAINT_EDIT_UNDONE;
    }
    done(ID_IMAGE_INVERT);
    done(ID_FILE_SAVE);
    if (pixel(path, 5, 5) == CYAN && near(path, 40, 20, WHITE)) {
        checks |= APP_MSPAINT_EDIT_INVERTED;
    }

    /* A white mark near the left, then the picture flipped left to right. */
    swatch(SWATCH_WHITE);
    tool(TOOL_RECTANGLE);
    canvas_drag(10, 10, 20, 20);
    (void) canvas_shows(15, 10, WHITE);
    if (paint_box(ID_IMAGE_FLIP, "Flip and Rotate", 0, 0, 0, 0)) {
        done(ID_FILE_SAVE);
        if (near(path, 629, 15, WHITE) && pixel(path, 10, 15) == CYAN) {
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

    settle();
    (void) PostMessageA(paint, WM_COMMAND, ID_OPTIONS_EDIT_COLORS, 0);
    colors = wait_window("#32770", "Edit Colors", WAIT_MS);
    if (colors != 0) {
        (void) PostMessageA(colors, WM_COMMAND, IDCANCEL, 0);
        if (gone(colors)) {
            checks |= APP_MSPAINT_EDIT_COLORS;
        }
    }
    done(ID_VIEW_ZOOM_LARGE);
    done(ID_VIEW_ZOOM_NORMAL);
    if (IsWindowVisible(paint) && titled("edit")) {
        checks |= APP_MSPAINT_EDIT_ZOOMED;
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

void mainCRTStartup(void)
{
    static char command_line[] = "\"C:\\Program Files\\Accessories\\MSPAINT.EXE\"";
    STARTUPINFOA startup = {sizeof(startup)};
    PROCESS_INFORMATION started;
    unsigned long code = 1;

    if (!CreateProcessA(0, command_line, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    paint = wait_window(PAINT_CLASS, 0, WAIT_MS);
    if (paint != 0) {
        checks |= APP_MSPAINT_USE_STARTED;
        pump(SETTLE_MS);
        if (asked_for("/tools")) {
            use_tools();
        } else if (asked_for("/files")) {
            use_files();
        } else if (asked_for("/edit")) {
            use_edit();
        }
        settle();
        (void) PostMessageA(paint, WM_CLOSE, 0, 0);
        decline_saving();
    }
    if (WaitForSingleObject(started.hProcess, WAIT_MS) == 0 &&
        GetExitCodeProcess(started.hProcess, &code) && code == 0) {
        checks |= APP_MSPAINT_USE_CLOSED;
    }
    (void) CloseHandle(started.hThread);
    (void) CloseHandle(started.hProcess);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
