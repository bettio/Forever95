/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The watcher of gui.w16_game's tests: one of Windows 95's 16-bit games run
 * from C: and played a little, as a person would. STDIN.TXT's lines are its
 * command and directory; its main window's class and title; the command that
 * deals a new game; a point of the client area to click, and a region of it
 * the click changes ("x y" and "x y width height"); the command that shows its
 * About box and that box's title; the command that ends it; and, optionally, a
 * key under HKEY_CURRENT_USER and a value in it the game keeps (a DWORD not 0
 * once the game has ended; "-" for none); and, optionally after those two,
 * pairs of a place to hold ("client X Y" or "window X Y", or "icon SIZE" for
 * the game's own icon drawn as the Start menu draws it) and a 24-bit BMP on
 * C: that must show there, pixel for pixel, as the game first shows itself,
 * before any command (pictures taken from Windows 95's own screen). The
 * watcher finds the game's
 * window by its process, posts each command and the click as the game's own
 * menu and mouse would send them, compares the region's pixels on the screen,
 * closes the About box with its OK, answers Yes to a box the game asks before
 * it ends, and waits for its end; it reports each step in its exit status
 * (ADR-029), and the first pixel a hold finds different on its standard output.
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
    long x;
    long y;
} POINT;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef int(__stdcall *WNDENUMPROC)(void *hwnd, long lparam);
typedef void *HKEY;

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall ReadFile(void *hFile, void *lpBuffer,
                                             unsigned long nNumberOfBytesToRead,
                                             unsigned long *lpNumberOfBytesRead,
                                             void *lpOverlapped);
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
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) int __stdcall EnumWindows(WNDENUMPROC lpEnumFunc, long lParam);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void *hWnd,
                                                                       unsigned long *lpdwProcessId);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) unsigned long __stdcall GetSysColor(int nIndex);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall DrawIconEx(void *hdc, int xLeft, int yTop, void *hIcon,
                                              int cxWidth, int cyWidth, unsigned int istepIfAniCur,
                                              void *hbrFlickerFreeDraw, unsigned int diFlags);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) unsigned int __stdcall ExtractIconExA(const char *lpszFile, int nIconIndex,
                                                           void **phiconLarge, void **phiconSmall,
                                                           unsigned int nIcons);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) long __stdcall RegOpenKeyA(HKEY hKey, const char *lpSubKey, HKEY *phkResult);
__declspec(dllimport) long __stdcall RegQueryValueExA(HKEY hKey, const char *lpValueName,
                                                      unsigned long *lpReserved,
                                                      unsigned long *lpType, unsigned char *lpData,
                                                      unsigned long *lpcbData);
__declspec(dllimport) long __stdcall RegCloseKey(HKEY hKey);

#define STD_INPUT_HANDLE ((unsigned long) -10)
#define WAIT_OBJECT_0 0UL
#define WM_COMMAND 0x0111U
#define WM_LBUTTONDOWN 0x0201U
#define WM_LBUTTONUP 0x0202U
#define MK_LBUTTON 0x0001U
#define IDOK 1
#define IDYES 6
#define HKEY_CURRENT_USER ((HKEY) 0x80000001UL)
#define GENERIC_READ 0x80000000UL
#define FILE_SHARE_READ 0x00000001UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define COLOR_MENU 4
#define DI_NORMAL 0x0003U
#define WATCH_TIME 60000UL
#define END_WAIT 30000UL
#define SETTLE 1500UL
#define POLL 50UL
/* The lines STDIN.TXT has at least, with what the game keeps, and with its holds at most. */
#define LINES 10
#define KEPT_LINES 12
#define HELD_LINES 20
#define TEXT_ROOM 768
/* The largest picture a hold reads, and a BMP's headers: the file's, then BITMAPINFOHEADER. */
#define PICTURE_ROOM 262144UL
#define BMP_BITS_AT 10
#define BMP_WIDTH_AT 18
#define BMP_HEIGHT_AT 22
#define BMP_DEPTH_AT 28
#define BMP_COMPRESSION_AT 30
#define BMP_HEADERS 54UL
/* The most pixels a watched region holds. */
#define REGION_PIXELS 1024

void mainCRTStartup(void);

typedef struct
{
    unsigned long process;
    const char *class_name;
    const char *title;
    void *found;
} Search;

static int __stdcall find_window(void *hwnd, long lparam)
{
    Search *search = (Search *) lparam;
    unsigned long process = 0;
    char text[64];

    (void) GetWindowThreadProcessId(hwnd, &process);
    if (process != search->process) {
        return 1;
    }
    if (search->class_name != 0 &&
        (GetClassNameA(hwnd, text, sizeof(text)) == 0 || !app_text_equal(text, search->class_name))) {
        return 1;
    }
    if (search->title != 0 &&
        (GetWindowTextA(hwnd, text, sizeof(text)) == 0 || !app_text_equal(text, search->title))) {
        return 1;
    }
    search->found = hwnd;

    return 0;
}

/* The game's top-level window of @p class_name and @p title (either 0 for any), within a while. */
static void *window_of(unsigned long process, const char *class_name, const char *title)
{
    unsigned long start = GetTickCount();

    while (GetTickCount() - start < WATCH_TIME) {
        Search search = {process, class_name, title, 0};

        (void) EnumWindows(find_window, (long) &search);
        if (search.found != 0) {
            return search.found;
        }
        Sleep(POLL);
    }

    return 0;
}

/* Whether @p window is gone within a while. */
static int gone(void *window)
{
    unsigned long start = GetTickCount();

    while (GetTickCount() - start < WATCH_TIME) {
        if (!IsWindow(window)) {
            return 1;
        }
        Sleep(POLL);
    }

    return 0;
}

/* STDIN.TXT's lines, each cut at its CR or LF: how many came, up to HELD_LINES. */
static int read_lines(char *text, unsigned long size, char **lines)
{
    unsigned long got = 0;
    unsigned long at = 0;
    int count = 0;

    if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), text, size - 1, &got, 0)) {
        return 0;
    }
    text[got] = '\0';
    while (count < HELD_LINES && at < got) {
        lines[count++] = &text[at];
        while (at < got && text[at] != '\r' && text[at] != '\n') {
            at++;
        }
        while (at < got && (text[at] == '\r' || text[at] == '\n')) {
            text[at++] = '\0';
        }
    }

    return count;
}

/* The numbers a line holds, up to @p most, separated by spaces; how many. */
static int numbers(const char *text, long *out, int most)
{
    int count = 0;

    while (*text != '\0' && count < most) {
        long value = 0;

        while (*text == ' ') {
            text++;
        }
        if (*text < '0' || *text > '9') {
            break;
        }
        while (*text >= '0' && *text <= '9') {
            value = value * 10 + (*text++ - '0');
        }
        out[count++] = value;
    }

    return count;
}

/* The region's pixels on the screen, from the client point (x, y) of @p window. */
static int read_region(void *window, const long *region, unsigned long *pixels)
{
    POINT corner = {region[0], region[1]};
    void *screen;

    if (region[2] * region[3] > REGION_PIXELS || !ClientToScreen(window, &corner)) {
        return 0;
    }
    screen = GetDC(0);
    for (long y = 0; y < region[3]; y++) {
        for (long x = 0; x < region[2]; x++) {
            pixels[y * region[2] + x] = GetPixel(screen, corner.x + x, corner.y + y);
        }
    }
    (void) ReleaseDC(0, screen);

    return 1;
}

/* Whether a click at the client point changes the watched region. */
static int click_changes(void *window, const long *point, const long *region)
{
    static unsigned long before[REGION_PIXELS];
    static unsigned long after[REGION_PIXELS];
    long where = (point[1] << 16) | (point[0] & 0xFFFF);

    if (!read_region(window, region, before)) {
        return 0;
    }
    (void) PostMessageA(window, WM_LBUTTONDOWN, MK_LBUTTON, where);
    (void) PostMessageA(window, WM_LBUTTONUP, 0, where);
    Sleep(SETTLE);
    if (!read_region(window, region, after)) {
        return 0;
    }

    return !app_bytes_equal(before, after, (unsigned long) (region[2] * region[3]) * 4);
}

static unsigned long little32(const unsigned char *at)
{
    return (unsigned long) at[0] | (unsigned long) at[1] << 8 | (unsigned long) at[2] << 16 |
           (unsigned long) at[3] << 24;
}

/* The file at @p path read whole into @p picture: how many bytes, 0 for none. */
static unsigned long read_picture(const char *path, unsigned char *picture)
{
    void *file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    unsigned long got = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    if (!ReadFile(file, picture, PICTURE_ROOM, &got, 0)) {
        got = 0;
    }
    (void) CloseHandle(file);

    return got;
}

/* The first pixel a hold found different, and how many were, on the standard output. */
static void report_wrong(unsigned long wrong, long x, long y, unsigned long seen,
                         unsigned long wanted)
{
    void *out = GetStdHandle(STD_OUTPUT_HANDLE);
    char number[11];
    char colour[9];

    app_dec(wrong, number);
    (void) app_write_text(out, "w16_game: held: ");
    (void) app_write_text(out, number);
    app_dec((unsigned long) x, number);
    (void) app_write_text(out, " pixels differ, the first at ");
    (void) app_write_text(out, number);
    app_dec((unsigned long) y, number);
    (void) app_write_text(out, ",");
    (void) app_write_text(out, number);
    app_hex8(seen, colour);
    (void) app_write_text(out, ": ");
    (void) app_write_text(out, colour);
    app_hex8(wanted, colour);
    (void) app_report(out, " for ", colour);
}

/*
 * The program's own first icon at @p size, drawn into a memory DC on the
 * menu's colour, as the Start menu shows it (SHELL32's extraction): the DC,
 * its bitmap and the icon are handed back to be let go, whatever comes of it.
 */
static int drawn_icon(void *screen, const char *program, long size, void **dc_out,
                      void **bitmap_out, void **old_out, void **icon_out)
{
    RECT all = {0, 0, size, size};
    void *brush;

    *dc_out = CreateCompatibleDC(screen);
    *bitmap_out = CreateCompatibleBitmap(screen, (int) size, (int) size);
    if (*dc_out == 0 || *bitmap_out == 0) {
        return 0;
    }
    *old_out = SelectObject(*dc_out, *bitmap_out);
    brush = CreateSolidBrush(GetSysColor(COLOR_MENU));
    (void) FillRect(*dc_out, &all, brush);
    (void) DeleteObject(brush);

    return ExtractIconExA(program, 0, size >= 32 ? icon_out : 0, size >= 32 ? 0 : icon_out, 1) ==
               1 &&
           DrawIconEx(*dc_out, 0, 0, *icon_out, (int) size, (int) size, 0, 0, DI_NORMAL);
}

/*
 * Whether the BMP @p path shows at @p place: on the screen in the window's
 * coordinates ("window X Y") or its client area's ("client X Y"), or as the
 * program's own icon at a size ("icon SIZE"), drawn as the Start menu draws
 * it. The picture is a 24-bit BMP, bottom up, as Windows 95's screen gave
 * it; GetPixel reads the screen as a program does.
 */
static int held_one(void *window, const char *place_line, const char *path, const char *program)
{
    static unsigned char picture[PICTURE_ROOM];
    unsigned long size;
    unsigned long bits;
    unsigned long wrong = 0;
    unsigned long first_seen = 0;
    unsigned long first_wanted = 0;
    long first_x = 0;
    long first_y = 0;
    long width;
    long height;
    long stride;
    long place[2];
    POINT corner = {0, 0};
    RECT frame;
    void *screen;
    void *dc;
    void *bitmap = 0;
    void *old = 0;
    void *icon = 0;
    int placed = 0;

    size = read_picture(path, picture);
    if (size < BMP_HEADERS || picture[0] != 'B' || picture[1] != 'M' ||
        picture[BMP_DEPTH_AT] != 24 || little32(&picture[BMP_COMPRESSION_AT]) != 0) {
        return 0;
    }
    bits = little32(&picture[BMP_BITS_AT]);
    width = (long) little32(&picture[BMP_WIDTH_AT]);
    height = (long) little32(&picture[BMP_HEIGHT_AT]);
    stride = (width * 3 + 3) & ~3L;
    if (width <= 0 || height <= 0 || bits + (unsigned long) (stride * height) > size) {
        return 0;
    }

    screen = GetDC(0);
    dc = screen;
    if (app_bytes_equal(place_line, "window ", 7) && numbers(place_line + 7, place, 2) == 2 &&
        GetWindowRect(window, &frame)) {
        corner.x = frame.left + place[0];
        corner.y = frame.top + place[1];
        placed = 1;
    } else if (app_bytes_equal(place_line, "client ", 7) && numbers(place_line + 7, place, 2) == 2) {
        corner.x = place[0];
        corner.y = place[1];
        placed = ClientToScreen(window, &corner);
    } else if (app_bytes_equal(place_line, "icon ", 5) && numbers(place_line + 5, place, 1) == 1 &&
               place[0] == width && width == height) {
        placed = drawn_icon(screen, program, width, &dc, &bitmap, &old, &icon);
    }

    for (long y = 0; placed && y < height; y++) {
        const unsigned char *row = &picture[bits + (unsigned long) ((height - 1 - y) * stride)];

        for (long x = 0; x < width; x++) {
            unsigned long wanted = (unsigned long) row[x * 3 + 2] |
                                   (unsigned long) row[x * 3 + 1] << 8 |
                                   (unsigned long) row[x * 3] << 16;
            unsigned long seen = GetPixel(dc, corner.x + x, corner.y + y);

            if (seen != wanted) {
                if (wrong == 0) {
                    first_x = x;
                    first_y = y;
                    first_seen = seen;
                    first_wanted = wanted;
                }
                wrong++;
            }
        }
    }
    if (dc != screen && dc != 0) {
        if (old != 0) {
            (void) SelectObject(dc, old);
        }
        (void) DeleteDC(dc);
    }
    if (bitmap != 0) {
        (void) DeleteObject(bitmap);
    }
    if (icon != 0) {
        (void) DestroyIcon(icon);
    }
    (void) ReleaseDC(0, screen);
    if (wrong != 0) {
        report_wrong(wrong, first_x, first_y, first_seen, first_wanted);
    }

    return placed && wrong == 0;
}

/* Whether every hold STDIN.TXT names after the kept key and value holds; true for none. */
static int held(void *window, char **lines, int count)
{
    int all = 1;

    for (int at = KEPT_LINES; at + 1 < count; at += 2) {
        all = held_one(window, lines[at], lines[at + 1], lines[0]) && all;
    }

    return all;
}

static unsigned long number(const char *text)
{
    long value = 0;

    return numbers(text, &value, 1) == 1 ? (unsigned long) value : 0;
}

/* Whether the game's process ends with exit code 0, a box it asks first answered Yes. */
static int ended(const PROCESS_INFORMATION *process)
{
    unsigned long start = GetTickCount();
    int answered = 0;

    while (GetTickCount() - start < END_WAIT) {
        if (WaitForSingleObject(process->hProcess, POLL) == WAIT_OBJECT_0) {
            unsigned long code = 1;

            return GetExitCodeProcess(process->hProcess, &code) && code == 0;
        }
        if (!answered) {
            Search search = {process->dwProcessId, "#32770", 0, 0};

            (void) EnumWindows(find_window, (long) &search);
            if (search.found != 0) {
                (void) PostMessageA(search.found, WM_COMMAND, IDYES, 0);
                answered = 1;
            }
        }
    }

    return 0;
}

/* Whether the game kept its DWORD, not 0, in the key; or keeps none ("-"). */
static int kept(char **lines, int count)
{
    HKEY key = 0;
    unsigned long value = 0;
    unsigned long type = 0;
    unsigned long size = sizeof(value);
    int found;

    if (count < KEPT_LINES || app_text_equal(lines[10], "-")) {
        return 1;
    }
    if (RegOpenKeyA(HKEY_CURRENT_USER, lines[10], &key) != 0) {
        return 0;
    }
    found = RegQueryValueExA(key, lines[11], 0, &type, (unsigned char *) &value, &size) == 0 &&
            size == sizeof(value) && value != 0;
    (void) RegCloseKey(key);

    return found;
}

/* The game watched through a little play: the APP_W16_GAME_ bits seen. */
static unsigned long play(char **lines, int count, const PROCESS_INFORMATION *process)
{
    unsigned long checks = APP_W16_GAME_STARTED;
    void *window = window_of(process->dwProcessId, lines[2], lines[3]);
    long point[2];
    long region[4];
    void *about;

    if (window == 0) {
        return checks;
    }
    checks |= APP_W16_GAME_WINDOW;
    Sleep(SETTLE);
    if (held(window, lines, count)) {
        checks |= APP_W16_GAME_HELD;
    }
    (void) PostMessageA(window, WM_COMMAND, number(lines[4]), 0);
    Sleep(SETTLE);
    if (numbers(lines[5], point, 2) == 2 && numbers(lines[6], region, 4) == 4 &&
        click_changes(window, point, region)) {
        checks |= APP_W16_GAME_CLICKED;
    }
    (void) PostMessageA(window, WM_COMMAND, number(lines[7]), 0);
    about = window_of(process->dwProcessId, "#32770", lines[8]);
    if (about != 0) {
        (void) PostMessageA(about, WM_COMMAND, IDOK, 0);
        if (gone(about)) {
            checks |= APP_W16_GAME_ABOUT;
        }
    }
    (void) PostMessageA(window, WM_COMMAND, number(lines[9]), 0);

    return checks;
}

void mainCRTStartup(void)
{
    static char text[TEXT_ROOM];
    char *lines[HELD_LINES];
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    int count = read_lines(text, sizeof(text), lines);

    if (count >= LINES) {
        app_fill(&startup, 0, sizeof(startup));
        startup.cb = sizeof(startup);
        if (CreateProcessA(0, lines[0], 0, 0, 0, 0, 0, lines[1], &startup, &process)) {
            checks = play(lines, count, &process);
            if (ended(&process)) {
                checks |= APP_W16_GAME_ENDED;
                if (kept(lines, count)) {
                    checks |= APP_W16_GAME_KEPT;
                }
            }
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
