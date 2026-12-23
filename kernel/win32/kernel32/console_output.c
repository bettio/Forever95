/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 *
 * The calls on a console's screen buffer and title (ADR-170): what the
 * buffer holds, read and written by runs of cells and by rectangles,
 * filled and scrolled, its cursor and attribute, and the window's largest
 * size, each as Q57CON measured Windows 95's (console_screen.h holds the
 * rules); the title as GetConsoleTitleA and SetConsoleTitleA keep it.
 */

#include "kernel32.h"

#include "console.h"
#include "handle_table.h"
#include "libk.h"
#include "process.h"
#include "thread.h"

/* What one copy to or from a program moves at most, kept small for the kernel stack. */
#define RUN_CHUNK 128U
#define CELL_CHUNK 32U

/*
 * Q57CON `largest`: the screen less the window's frame and scroll bar, in
 * cells of the console's 6x12 font, 102 by 33 at 640x480 (PROVISIONAL: one
 * screen measured).
 */
#define LARGEST_COLUMNS ((640U - 12U - 16U) / 6U)
#define LARGEST_ROWS ((480U - 59U - 16U) / 12U)
/* The rows in the cells of 8 lines a window with more of them goes to. */
#define LARGEST_ROWS_SMALL ((480U - 59U - 16U) / 8U)

#define CURSOR_SIZE_MAX 100U

static void coord_of(DWORD value, int32_t *x, int32_t *y)
{
    *x = (int16_t) (value & 0xFFFFU);
    *y = (int16_t) (value >> 16);
}

static COORD coord_make(int32_t x, int32_t y)
{
    COORD coord = {(int16_t) x, (int16_t) y};

    return coord;
}

static bool give(void *to, const void *from, uint32_t size)
{
    if (!process_copy_out(to, from, size)) {
        thread_set_last_error(ERROR_NOACCESS);
        return false;
    }

    return true;
}

/* What the window shows is the active buffer, so only its changes are told. */
static void changed(const ConsoleBuffer *buffer)
{
    if (buffer->console != NULL && buffer == buffer->console->active) {
        console_changed(buffer->console);
    }
}

static ConsoleBuffer *buffer_of(DWORD handle)
{
    ConsoleBuffer *buffer = k32_console_output(handle);

    if (buffer == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
    }

    return buffer;
}

BOOL WINAPI k32_GetConsoleScreenBufferInfo(DWORD hConsoleOutput,
                                           CONSOLE_SCREEN_BUFFER_INFO *lpConsoleScreenBufferInfo)
{
    ConsoleBuffer *buffer = buffer_of(hConsoleOutput);

    if (buffer == NULL) {
        return FALSE;
    }

    const ConsoleScreen *screen = &buffer->screen;
    CONSOLE_SCREEN_BUFFER_INFO info;

    memset(&info, 0, sizeof(info));
    info.dwSize = coord_make(screen->width, screen->height);
    info.dwCursorPosition = coord_make(screen->cursor_x, screen->cursor_y);
    info.wAttributes = screen->attr;
    info.srWindow.Left = screen->window.left;
    info.srWindow.Top = screen->window.top;
    info.srWindow.Right = screen->window.right;
    info.srWindow.Bottom = screen->window.bottom;
    /* The page, or the largest window where it is larger (Q57CON's `sbwin`, Q64CON's 50 rows). */
    info.dwMaximumWindowSize =
        coord_make(screen->width < LARGEST_COLUMNS ? screen->width : LARGEST_COLUMNS,
                   screen->height < LARGEST_ROWS_SMALL ? screen->height : LARGEST_ROWS_SMALL);

    return give(lpConsoleScreenBufferInfo, &info, sizeof(info)) ? TRUE : FALSE;
}

/* A cell off the page is refused with error 87 (PROVISIONAL: Q57CON read only the FALSE). */
BOOL WINAPI k32_SetConsoleCursorPosition(DWORD hConsoleOutput, DWORD dwCursorPosition)
{
    ConsoleBuffer *buffer = buffer_of(hConsoleOutput);
    int32_t x;
    int32_t y;

    if (buffer == NULL) {
        return FALSE;
    }
    coord_of(dwCursorPosition, &x, &y);
    if (!console_screen_set_cursor(&buffer->screen, x, y)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    changed(buffer);

    return TRUE;
}

BOOL WINAPI k32_GetConsoleCursorInfo(DWORD hConsoleOutput, CONSOLE_CURSOR_INFO *lpConsoleCursorInfo)
{
    ConsoleBuffer *buffer = buffer_of(hConsoleOutput);

    if (buffer == NULL) {
        return FALSE;
    }

    CONSOLE_CURSOR_INFO info = {buffer->screen.cursor_size,
                                buffer->screen.cursor_visible ? TRUE : FALSE};

    return give(lpConsoleCursorInfo, &info, sizeof(info)) ? TRUE : FALSE;
}

/* A size outside 1-100 is refused with error 87 (PROVISIONAL). */
BOOL WINAPI k32_SetConsoleCursorInfo(DWORD hConsoleOutput,
                                     const CONSOLE_CURSOR_INFO *lpConsoleCursorInfo)
{
    ConsoleBuffer *buffer = buffer_of(hConsoleOutput);
    CONSOLE_CURSOR_INFO info;

    if (buffer == NULL) {
        return FALSE;
    }
    if (!process_copy_in(&info, lpConsoleCursorInfo, sizeof(info))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    if (info.dwSize == 0 || info.dwSize > CURSOR_SIZE_MAX) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    buffer->screen.cursor_size = (uint8_t) info.dwSize;
    buffer->screen.cursor_visible = info.bVisible != FALSE;
    changed(buffer);

    return TRUE;
}

BOOL WINAPI k32_SetConsoleTextAttribute(DWORD hConsoleOutput, DWORD wAttributes)
{
    ConsoleBuffer *buffer = buffer_of(hConsoleOutput);

    if (buffer == NULL) {
        return FALSE;
    }
    buffer->screen.attr = (uint8_t) wAttributes;

    return TRUE;
}

DWORD WINAPI k32_GetLargestConsoleWindowSize(DWORD hConsoleOutput)
{
    if (buffer_of(hConsoleOutput) == NULL) {
        return 0;
    }

    return LARGEST_COLUMNS | (LARGEST_ROWS << 16);
}

/*
 * Q57CON gettitle: as many characters as fit, and the count, with no room
 * kept for a terminator; one is added only behind a title that fits whole
 * (PROVISIONAL). A process with no console reads none (PROVISIONAL).
 */
DWORD WINAPI k32_GetConsoleTitleA(char *lpConsoleTitle, DWORD nSize)
{
    Console *console = process_console();

    if (console == NULL || console->ended) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return 0;
    }

    DWORD length = (DWORD) strlen(console->title);
    DWORD copied = length < nSize ? length : nSize;

    if (!give(lpConsoleTitle, console->title, copied + (length < nSize ? 1U : 0U))) {
        return 0;
    }

    return copied;
}

/* A longer title is cut to what the console keeps (PROVISIONAL). */
BOOL WINAPI k32_SetConsoleTitleA(const char *lpConsoleTitle)
{
    Console *console = process_console();
    char title[CONSOLE_TITLE_SIZE];
    uint32_t length = 0;

    if (console == NULL || console->ended) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    for (; length + 1U < CONSOLE_TITLE_SIZE; length++) {
        if (!process_copy_in(&title[length], lpConsoleTitle + length, 1)) {
            thread_set_last_error(ERROR_NOACCESS);
            return FALSE;
        }
        if (title[length] == '\0') {
            break;
        }
    }
    title[length] = '\0';
    memcpy(console->title, title, length + 1U);
    console_titled(console);

    return TRUE;
}

/* The cell @p count cells on from (x, y), row after row. */
static void advance(const ConsoleScreen *screen, int32_t *x, int32_t *y, uint32_t count)
{
    uint32_t at = (uint32_t) *y * screen->width + (uint32_t) *x + count;

    *x = (int32_t) (at % screen->width);
    *y = (int32_t) (at / screen->width);
}

typedef enum
{
    RunFillChars,
    RunFillAttrs,
    RunReadChars,
    RunReadAttrs,
    RunWriteChars,
    RunWriteAttrs
} run_kind_t;

/*
 * A run of cells from a COORD, a chunk at a time: filled, read out to the
 * program or written from it. A start off the page is refused with error 87
 * (PROVISIONAL); a run that reaches the page's end stops there and says how
 * far it went (Q57CON `wrap`).
 */
static BOOL run(DWORD handle, run_kind_t kind, DWORD value, void *program, DWORD count, DWORD coord,
                DWORD *lpNumber)
{
    ConsoleBuffer *buffer = buffer_of(handle);
    uint8_t bytes[RUN_CHUNK];
    uint16_t words[RUN_CHUNK];
    DWORD done = 0;
    int32_t x;
    int32_t y;

    if (buffer == NULL) {
        return FALSE;
    }

    ConsoleScreen *screen = &buffer->screen;

    coord_of(coord, &x, &y);
    if (!console_screen_contains(screen, x, y)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    while (done < count) {
        uint32_t part = count - done < RUN_CHUNK ? count - done : RUN_CHUNK;
        uint32_t moved = 0;

        switch (kind) {
        case RunFillChars:
            moved = console_screen_fill_chars(screen, (uint8_t) value, part, x, y);
            break;
        case RunFillAttrs:
            moved = console_screen_fill_attrs(screen, (uint16_t) value, part, x, y);
            break;
        case RunReadChars:
            moved = console_screen_read_chars(screen, bytes, part, x, y);
            if (!give((uint8_t *) program + done, bytes, moved)) {
                return FALSE;
            }
            break;
        case RunReadAttrs:
            moved = console_screen_read_attrs(screen, words, part, x, y);
            if (!give((uint16_t *) program + done, words, moved * sizeof(uint16_t))) {
                return FALSE;
            }
            break;
        case RunWriteChars:
            if (!process_copy_in(bytes, (const uint8_t *) program + done, part)) {
                thread_set_last_error(ERROR_NOACCESS);
                return FALSE;
            }
            moved = console_screen_write_chars(screen, bytes, part, x, y);
            break;
        case RunWriteAttrs:
            if (!process_copy_in(words, (const uint16_t *) program + done,
                                 part * sizeof(uint16_t))) {
                thread_set_last_error(ERROR_NOACCESS);
                return FALSE;
            }
            moved = console_screen_write_attrs(screen, words, part, x, y);
            break;
        }
        done += moved;
        if (moved < part) {
            break;
        }
        advance(screen, &x, &y, moved);
    }
    if (kind != RunReadChars && kind != RunReadAttrs) {
        changed(buffer);
    }

    return give(lpNumber, &done, sizeof(done)) ? TRUE : FALSE;
}

BOOL WINAPI k32_FillConsoleOutputCharacterA(DWORD hConsoleOutput, DWORD cCharacter, DWORD nLength,
                                            DWORD dwWriteCoord, DWORD *lpNumberOfCharsWritten)
{
    return run(hConsoleOutput, RunFillChars, cCharacter, NULL, nLength, dwWriteCoord,
               lpNumberOfCharsWritten);
}

BOOL WINAPI k32_FillConsoleOutputAttribute(DWORD hConsoleOutput, DWORD wAttribute, DWORD nLength,
                                           DWORD dwWriteCoord, DWORD *lpNumberOfAttrsWritten)
{
    return run(hConsoleOutput, RunFillAttrs, wAttribute, NULL, nLength, dwWriteCoord,
               lpNumberOfAttrsWritten);
}

BOOL WINAPI k32_ReadConsoleOutputCharacterA(DWORD hConsoleOutput, char *lpCharacter, DWORD nLength,
                                            DWORD dwReadCoord, DWORD *lpNumberOfCharsRead)
{
    return run(hConsoleOutput, RunReadChars, 0, lpCharacter, nLength, dwReadCoord,
               lpNumberOfCharsRead);
}

BOOL WINAPI k32_ReadConsoleOutputAttribute(DWORD hConsoleOutput, WORD *lpAttribute, DWORD nLength,
                                           DWORD dwReadCoord, DWORD *lpNumberOfAttrsRead)
{
    return run(hConsoleOutput, RunReadAttrs, 0, lpAttribute, nLength, dwReadCoord,
               lpNumberOfAttrsRead);
}

BOOL WINAPI k32_WriteConsoleOutputCharacterA(DWORD hConsoleOutput, const char *lpCharacter,
                                             DWORD nLength, DWORD dwWriteCoord,
                                             DWORD *lpNumberOfCharsWritten)
{
    return run(hConsoleOutput, RunWriteChars, 0, (void *) lpCharacter, nLength, dwWriteCoord,
               lpNumberOfCharsWritten);
}

BOOL WINAPI k32_WriteConsoleOutputAttribute(DWORD hConsoleOutput, const WORD *lpAttribute,
                                            DWORD nLength, DWORD dwWriteCoord,
                                            DWORD *lpNumberOfAttrsWritten)
{
    return run(hConsoleOutput, RunWriteAttrs, 0, (void *) lpAttribute, nLength, dwWriteCoord,
               lpNumberOfAttrsWritten);
}

static bool take_rect(const SMALL_RECT *from, ConsoleRect *to)
{
    SMALL_RECT rect;

    if (!process_copy_in(&rect, from, sizeof(rect))) {
        thread_set_last_error(ERROR_NOACCESS);
        return false;
    }
    to->left = rect.Left;
    to->top = rect.Top;
    to->right = rect.Right;
    to->bottom = rect.Bottom;

    return true;
}

static bool give_rect(SMALL_RECT *to, const ConsoleRect *from)
{
    SMALL_RECT rect = {from->left, from->top, from->right, from->bottom};

    return give(to, &rect, sizeof(rect));
}

/*
 * A block of CHAR_INFOs in the program and a region of the page, a few
 * cells at a time: where they meet is what console_screen_block_meet says,
 * and the region used is handed back (Q57CON `cells`). Nothing to copy is
 * refused with error 87 (PROVISIONAL).
 */
static BOOL block(DWORD handle, CHAR_INFO *program, DWORD size, DWORD at, SMALL_RECT *lpRegion,
                  bool write)
{
    ConsoleBuffer *buffer = buffer_of(handle);
    ConsoleCharInfo cells[CELL_CHUNK];
    ConsoleRect region;
    int32_t block_width;
    int32_t block_height;
    int32_t block_x;
    int32_t block_y;

    if (buffer == NULL || !take_rect(lpRegion, &region)) {
        return FALSE;
    }
    coord_of(size, &block_width, &block_height);
    coord_of(at, &block_x, &block_y);
    if (block_width <= 0 || block_height <= 0 ||
        !console_screen_block_meet(&buffer->screen, (uint16_t) block_width, (uint16_t) block_height,
                                   &block_x, &block_y, &region)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    ConsoleScreen *screen = &buffer->screen;

    for (int32_t y = region.top; y <= region.bottom; y++) {
        for (int32_t x = region.left; x <= region.right;) {
            uint32_t part = (uint32_t) (region.right - x + 1);
            CHAR_INFO *in_program =
                &program[(uint32_t) (block_y + y - region.top) * (uint32_t) block_width +
                         (uint32_t) (block_x + x - region.left)];
            ConsoleCell *on_page = &screen->cells[(uint32_t) y * screen->width + (uint32_t) x];

            part = part < CELL_CHUNK ? part : CELL_CHUNK;
            if (write) {
                if (!process_copy_in(cells, in_program, part * sizeof(CHAR_INFO))) {
                    thread_set_last_error(ERROR_NOACCESS);
                    return FALSE;
                }
                for (uint32_t i = 0; i < part; i++) {
                    on_page[i].ch = (uint8_t) cells[i].ch;
                    on_page[i].attr = (uint8_t) cells[i].attr;
                }
            } else {
                for (uint32_t i = 0; i < part; i++) {
                    cells[i].ch = on_page[i].ch;
                    cells[i].attr = on_page[i].attr;
                }
                if (!give(in_program, cells, part * sizeof(CHAR_INFO))) {
                    return FALSE;
                }
            }
            x += (int32_t) part;
        }
    }

    if (write) {
        changed(buffer);
    }

    return give_rect(lpRegion, &region) ? TRUE : FALSE;
}

BOOL WINAPI k32_ReadConsoleOutputA(DWORD hConsoleOutput, CHAR_INFO *lpBuffer, DWORD dwBufferSize,
                                   DWORD dwBufferCoord, SMALL_RECT *lpReadRegion)
{
    return block(hConsoleOutput, lpBuffer, dwBufferSize, dwBufferCoord, lpReadRegion, false);
}

BOOL WINAPI k32_WriteConsoleOutputA(DWORD hConsoleOutput, const CHAR_INFO *lpBuffer,
                                    DWORD dwBufferSize, DWORD dwBufferCoord,
                                    SMALL_RECT *lpWriteRegion)
{
    return block(hConsoleOutput, (CHAR_INFO *) lpBuffer, dwBufferSize, dwBufferCoord, lpWriteRegion,
                 true);
}

/* A source off the page is refused with error 87 (PROVISIONAL). */
BOOL WINAPI k32_ScrollConsoleScreenBufferA(DWORD hConsoleOutput,
                                           const SMALL_RECT *lpScrollRectangle,
                                           const SMALL_RECT *lpClipRectangle,
                                           DWORD dwDestinationOrigin, const CHAR_INFO *lpFill)
{
    ConsoleBuffer *buffer = buffer_of(hConsoleOutput);
    ConsoleRect source;
    ConsoleRect clip;
    CHAR_INFO fill_info;
    int32_t x;
    int32_t y;

    if (buffer == NULL || !take_rect(lpScrollRectangle, &source) ||
        (lpClipRectangle != NULL && !take_rect(lpClipRectangle, &clip))) {
        return FALSE;
    }
    if (!process_copy_in(&fill_info, lpFill, sizeof(fill_info))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    coord_of(dwDestinationOrigin, &x, &y);

    ConsoleCell fill = {(uint8_t) fill_info.Char, (uint8_t) fill_info.Attributes};

    if (!console_screen_scroll(&buffer->screen, &source, lpClipRectangle != NULL ? &clip : NULL, x,
                               y, fill)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    changed(buffer);

    return TRUE;
}

#define CONSOLE_TEXTMODE_BUFFER 1U

/*
 * A new screen buffer of the caller's console, blank in a new console's
 * defaults and not yet active (PROVISIONAL: its size, attribute and cursor
 * were not measured). A flag other than CONSOLE_TEXTMODE_BUFFER is refused
 * with error 87.
 */
DWORD WINAPI k32_CreateConsoleScreenBuffer(DWORD dwDesiredAccess, DWORD dwShareMode,
                                           void *lpSecurityAttributes, DWORD dwFlags,
                                           void *lpScreenBufferData)
{
    Console *console = process_console();

    (void) dwDesiredAccess;
    (void) dwShareMode;
    (void) lpScreenBufferData;

    if (console == NULL || console->ended) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return INVALID_HANDLE_VALUE;
    }
    if (dwFlags != CONSOLE_TEXTMODE_BUFFER) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    ConsoleBuffer *buffer = console_buffer_new(console);

    if (buffer == NULL) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return INVALID_HANDLE_VALUE;
    }

    uint32_t handle = handle_table_add(process_handles(), Win32HandleConsoleOutput, buffer);

    console_buffer_hold(buffer);
    if (handle == WIN32_HANDLE_NONE) {
        console_buffer_release(buffer);
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return INVALID_HANDLE_VALUE;
    }
    handle_table_set_inheritable(process_handles(), handle,
                                 k32_inherit_requested(lpSecurityAttributes));

    return handle;
}

BOOL WINAPI k32_SetConsoleActiveScreenBuffer(DWORD hConsoleOutput)
{
    ConsoleBuffer *buffer = buffer_of(hConsoleOutput);

    if (buffer == NULL) {
        return FALSE;
    }
    console_set_active(buffer->console, buffer);
    changed(buffer);

    return TRUE;
}

/*
 * A size that would not hold the window where it is, or more cells than a
 * text page has, is refused with error 87 (PROVISIONAL).
 */
BOOL WINAPI k32_SetConsoleScreenBufferSize(DWORD hConsoleOutput, DWORD dwSize)
{
    ConsoleBuffer *buffer = buffer_of(hConsoleOutput);
    int32_t width;
    int32_t height;

    if (buffer == NULL) {
        return FALSE;
    }
    coord_of(dwSize, &width, &height);
    if (width <= 0 || height <= 0 ||
        !console_screen_resize(&buffer->screen, (uint16_t) width, (uint16_t) height)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    changed(buffer);

    return TRUE;
}

/*
 * The window as given, or moved by the given edges when not absolute; one
 * off the page is refused with error 13 (Q64CON `w_wide`). How much of it a
 * screen can show is its view's to see to: Windows 95 showed 50 rows on one
 * of 480 lines, in smaller cells.
 */
BOOL WINAPI k32_SetConsoleWindowInfo(DWORD hConsoleOutput, BOOL bAbsolute,
                                     const SMALL_RECT *lpConsoleWindow)
{
    ConsoleBuffer *buffer = buffer_of(hConsoleOutput);
    ConsoleRect window;

    if (buffer == NULL || !take_rect(lpConsoleWindow, &window)) {
        return FALSE;
    }
    if (!bAbsolute) {
        window.left = (int16_t) (window.left + buffer->screen.window.left);
        window.top = (int16_t) (window.top + buffer->screen.window.top);
        window.right = (int16_t) (window.right + buffer->screen.window.right);
        window.bottom = (int16_t) (window.bottom + buffer->screen.window.bottom);
    }
    if (!console_screen_set_window(&buffer->screen, &window)) {
        thread_set_last_error(ERROR_INVALID_DATA);
        return FALSE;
    }
    changed(buffer);

    return TRUE;
}
