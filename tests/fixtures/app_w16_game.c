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
 * once the game has ended; "-" for none). The watcher finds the game's window
 * by its process, posts each command and the click as the game's own menu and
 * mouse would send them, compares the region's pixels on the screen, closes the
 * About box with its OK, answers Yes to a box the game asks before it ends, and
 * waits for its end; it reports each step in its exit status (ADR-029).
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
#define WATCH_TIME 60000UL
#define END_WAIT 30000UL
#define SETTLE 1500UL
#define POLL 50UL
/* The lines STDIN.TXT has at least, and at most with what the game keeps. */
#define LINES 10
#define KEPT_LINES 12
#define TEXT_ROOM 512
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

/* STDIN.TXT's lines, each cut at its CR or LF: how many came, up to KEPT_LINES. */
static int read_lines(char *text, unsigned long size, char **lines)
{
    unsigned long got = 0;
    unsigned long at = 0;
    int count = 0;

    if (!ReadFile(GetStdHandle(STD_INPUT_HANDLE), text, size - 1, &got, 0)) {
        return 0;
    }
    text[got] = '\0';
    while (count < KEPT_LINES && at < got) {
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
static unsigned long play(char **lines, const PROCESS_INFORMATION *process)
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
    char *lines[KEPT_LINES];
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    unsigned long checks = 0;
    int count = read_lines(text, sizeof(text), lines);

    if (count >= LINES) {
        app_fill(&startup, 0, sizeof(startup));
        startup.cb = sizeof(startup);
        if (CreateProcessA(0, lines[0], 0, 0, 0, 0, 0, lines[1], &startup, &process)) {
            checks = play(lines, &process);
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
