/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * What DDRAW.DLL asks the system about the screen, all of it here
 * (ADR-483): the mode the display is in and the sizes it can take. Setting a
 * mode and giving the desktop its own back come with exclusive mode's
 * screen, through the same seam.
 */

#include "directdraw.h"

#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define BITSPIXEL 12
#define PLANES 14

/* Windows 95's DEVMODEA: its size, and where the screen's is. */
#define DEVMODE_BYTES 148
#define DEVMODE_WIDTH_AT 108
#define DEVMODE_HEIGHT_AT 112

/* As many sizes as a mode list holds, each at every depth. */
#define SIZES_MAX (DDRAW_MODES_MAX / DDRAW_MODES_DEPTHS)

/* The kernel's calls for the screen an exclusive program takes (user_startup.h, ADR-415). */
#define DISPLAY_EXCLUSIVE_CALL 0xF044UL
#define DISPLAY_MODE_CALL 0xF045UL
#define DISPLAY_BUFFERS_CALL 0xF046UL
#define DISPLAY_PRESENT_CALL 0xF047UL
#define DISPLAY_MEMORY_CALL 0xF048UL
#define DISPLAY_COLOURS_CALL 0xF130UL
#define DISPLAY_VISIBLE_CALL 0xF131UL

/* Not in win32.h: SetWindowPos's band for a window leaving the topmost ones. */
#define HWND_NOTOPMOST ((HWND) (-2))

/* The performance counter's two halves, as LARGE_INTEGER lays them out. */
__declspec(dllimport) BOOL WINAPI QueryPerformanceCounter(DWORD *lpPerformanceCount);
__declspec(dllimport) BOOL WINAPI QueryPerformanceFrequency(DWORD *lpFrequency);

static DWORD clock_frequency;

static DWORD read32(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16) | ((DWORD) at[3] << 24);
}

void directdraw_display_mode(DdrawMode *mode)
{
    HDC screen = GetDC(NULL);

    mode->width = (uint32_t) GetSystemMetrics(SM_CXSCREEN);
    mode->height = (uint32_t) GetSystemMetrics(SM_CYSCREEN);
    mode->bits = 32;
    mode->refresh = 0;
    if (screen != NULL) {
        mode->bits = (uint32_t) (GetDeviceCaps(screen, BITSPIXEL) * GetDeviceCaps(screen, PLANES));
        ReleaseDC(NULL, screen);
    }
}

/* The sizes USER32 lists for the display, or the screen's own when it lists none. */
uint32_t directdraw_display_modes(DdrawMode *modes, uint32_t capacity)
{
    uint32_t widths[SIZES_MAX];
    uint32_t heights[SIZES_MAX];
    BYTE devmode[DEVMODE_BYTES];
    uint32_t sizes = 0;

    for (DWORD index = 0; sizes < SIZES_MAX; index++) {
        if (!EnumDisplaySettingsA(NULL, index, devmode)) {
            break;
        }
        widths[sizes] = read32(devmode + DEVMODE_WIDTH_AT);
        heights[sizes] = read32(devmode + DEVMODE_HEIGHT_AT);
        sizes++;
    }
    if (sizes == 0) {
        DdrawMode current;

        directdraw_display_mode(&current);
        widths[0] = current.width;
        heights[0] = current.height;
        sizes = 1;
    }
    return ddraw_modes_list(widths, heights, sizes, modes, capacity);
}

uint64_t directdraw_clock(uint32_t *frequency)
{
    DWORD count[2] = {0, 0};

    if (clock_frequency == 0) {
        DWORD rate[2] = {0, 0};

        QueryPerformanceFrequency(rate);
        clock_frequency = rate[0];
    }
    QueryPerformanceCounter(count);
    *frequency = clock_frequency;
    return ((uint64_t) count[1] << 32) | count[0];
}

/*
 * Sleeps while more than a tick is left, then gives way until the clock
 * comes (ddraw_refresh_sleep): a wait ends within a few counts of its time
 * unless another thread runs then.
 */
void directdraw_wait_until(uint64_t when)
{
    for (;;) {
        uint32_t frequency;
        uint64_t now = directdraw_clock(&frequency);

        if (now >= when) {
            return;
        }
        Sleep(ddraw_refresh_sleep(when - now, frequency));
    }
}

static DWORD display_call(DWORD id, DWORD ecx, DWORD edx, DWORD ebx)
{
    __asm__ __volatile__("int $0x30"
                         : "+a"(id), "+c"(ecx), "+d"(edx), "+b"(ebx)
                         :
                         : "memory", "cc");
    return id;
}

DWORD directdraw_display_exclusive(HWND window, DWORD level)
{
    return display_call(DISPLAY_EXCLUSIVE_CALL, (DWORD) window, level, 0);
}

DWORD directdraw_display_set_mode(DWORD width, DWORD height, DWORD bits)
{
    return display_call(DISPLAY_MODE_CALL, width, height, bits);
}

DWORD directdraw_display_buffers(DWORD count, DirectDrawBuffers *answer)
{
    return display_call(DISPLAY_BUFFERS_CALL, count, (DWORD) answer, 0);
}

DWORD directdraw_display_present(DWORD index, const RECT *part)
{
    return display_call(DISPLAY_PRESENT_CALL, index, (DWORD) part, 0);
}

void directdraw_display_colours(const DWORD *colours)
{
    display_call(DISPLAY_COLOURS_CALL, (DWORD) colours, 0, 0);
}

DWORD directdraw_display_visible(HWND window, RECT *rects, DWORD room)
{
    return display_call(DISPLAY_VISIBLE_CALL, (DWORD) window, (DWORD) rects, room);
}

/*
 * The card's memory as the display server read it from the card's BIOS, 0
 * where none knows it; asked once a process, as it does not change in a boot.
 */
DWORD directdraw_display_memory(void)
{
    static DWORD memory;
    static BOOL asked;

    if (!asked) {
        memory = display_call(DISPLAY_MEMORY_CALL, 0, 0, 0);
        asked = TRUE;
    }
    return memory;
}

uint64_t directdraw_next_blank(uint32_t lines)
{
    DdrawRefresh refresh;
    uint32_t frequency;
    uint64_t now = directdraw_clock(&frequency);

    if (!ddraw_refresh_make(&refresh, frequency, DIRECTDRAW_REFRESH_RATE, lines)) {
        return now;
    }
    return ddraw_refresh_blank_begins(&refresh, now);
}

/*
 * As DirectX 6 places the exclusive window at the level and at each mode
 * (Q106FULL): moved over the whole screen, then into the topmost band, two
 * SetWindowPos calls, neither activating it.
 */
void directdraw_display_cover(HWND window)
{
    SetWindowPos(window, HWND_TOP, 0, 0, GetSystemMetrics(SM_CXSCREEN),
                 GetSystemMetrics(SM_CYSCREEN), SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void directdraw_display_uncover(HWND window)
{
    SetWindowPos(window, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}
