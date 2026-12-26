/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.display: what our DDRAW.DLL's object says about the display
 * (ADR-482, ADR-483), over the display driver on QEMU's standard card: its
 * caps at DirectX 3's and DirectX 5's sizes, the video memory, the display's
 * mode, the modes it offers (each size USER32 lists, at 8, 16 and 32 bits), and
 * the cooperative levels, exclusive mode one object's at a time.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                       IUnknown *pUnkOuter);
__declspec(dllimport) BOOL WINAPI EnumDisplaySettingsA(const char *lpszDeviceName,
                                                       DWORD iModeNum, void *lpDevMode);

#define PATTERN 0xA5A5A5A5UL
/* Room for every size tried, and words after it to see untouched. */
#define CAPS_WORDS (0x180U / 4U)
#define DX3_WORDS (0x13CU / 4U)
#define DX5_WORDS (0x16CU / 4U)
#define WORD_CAPS 1U
#define WORD_CAPS2 2U
#define WORD_CKEY_CAPS 3U
#define WORD_FX_CAPS 4U
#define WORD_PAL_CAPS 6U
#define WORD_VIDEO_TOTAL 15U
#define WORD_VIDEO_FREE 16U
#define WORD_SURFACE_CAPS 33U

/*
 * The desktop the program starts on: 640x480 at 32 bits, its bytes out of the
 * card's 16 MiB, QEMU's standard VGA's as its BIOS says.
 */
#define DESKTOP_WIDTH 640UL
#define DESKTOP_HEIGHT 480UL
#define VIDEO_TOTAL (0x01000000UL - DESKTOP_WIDTH * DESKTOP_HEIGHT * 4UL)

#define CHAIN_CAPS                                                                                 \
    (DDSCAPS_BACKBUFFER | DDSCAPS_COMPLEX | DDSCAPS_FLIP | DDSCAPS_FRONTBUFFER |                   \
     DDSCAPS_OFFSCREENPLAIN | DDSCAPS_PRIMARYSURFACE)
#define DESCRIBED (DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_REFRESHRATE)

/* Windows 95's DEVMODEA: its size, and where the screen's size is. */
#define DEVMODE_BYTES 148U
#define DEVMODE_WIDTH_AT 108U
#define DEVMODE_HEIGHT_AT 112U
#define SIZES_MAX 32U
#define MODES_MAX 96U

static const GUID iid_second = DDRAW_IID_IDIRECTDRAW2;

static unsigned long before_call;
static int stack_balanced = 1;

static unsigned long stack_pointer(void)
{
    unsigned long value;

    __asm__ __volatile__("movl %%esp, %0" : "=r"(value));
    return value;
}

/* The stack is where it was after a call: every stdcall popped what it took. */
#define BALANCED(expression)                                                                       \
    (before_call = stack_pointer(), (expression),                                                  \
     stack_balanced = stack_balanced && before_call == stack_pointer())

static DWORD driver_words[CAPS_WORDS];
static DWORD hel_words[CAPS_WORDS];

static void fill(DWORD *words, DWORD size)
{
    for (DWORD index = 0; index < CAPS_WORDS; index++) {
        words[index] = PATTERN;
    }
    words[0] = size;
}

/* Every word before @p end written, the named ones as given and the rest 0; none after it. */
static int written(const DWORD *words, DWORD end, const DWORD *named, const DWORD *values,
                   DWORD count)
{
    for (DWORD index = 1; index < CAPS_WORDS; index++) {
        DWORD expected = 0;

        for (DWORD which = 0; which < count; which++) {
            if (named[which] == index) {
                expected = values[which];
            }
        }
        if (index >= end) {
            expected = PATTERN;
        }
        if (words[index] != expected) {
            return 0;
        }
    }
    return words[0] == end * 4U;
}

static int driver_caps_are(const DWORD *words, DWORD end)
{
    static const DWORD named[] = {WORD_CAPS, WORD_CAPS2, WORD_VIDEO_TOTAL, WORD_VIDEO_FREE,
                                  WORD_SURFACE_CAPS};
    static const DWORD values[] = {DDCAPS_BANKSWITCHED | DDCAPS_READSCANLINE, DDCAPS2_CERTIFIED,
                                   VIDEO_TOTAL, VIDEO_TOTAL, CHAIN_CAPS | DDSCAPS_VIDEOMEMORY};

    return written(words, end, named, values, 5);
}

static int emulation_caps_are(const DWORD *words, DWORD end)
{
    static const DWORD named[] = {WORD_CAPS, WORD_CKEY_CAPS, WORD_FX_CAPS, WORD_PAL_CAPS,
                                  WORD_SURFACE_CAPS};
    static const DWORD values[] = {
        DDCAPS_BLT | DDCAPS_BLTSTRETCH | DDCAPS_PALETTE | DDCAPS_COLORKEY |
            DDCAPS_BLTCOLORFILL | DDCAPS_CANBLTSYSMEM,
        DDCKEYCAPS_SRCBLT | DDCKEYCAPS_SRCBLTCLRSPACE,
        DDFXCAPS_BLTSHRINKX | DDFXCAPS_BLTSHRINKY | DDFXCAPS_BLTSTRETCHX | DDFXCAPS_BLTSTRETCHY,
        DDPCAPS_4BIT | DDPCAPS_8BIT | DDPCAPS_ALLOW256, CHAIN_CAPS | DDSCAPS_SYSTEMMEMORY};

    return written(words, end, named, values, 5);
}

static int untouched(const DWORD *words)
{
    for (DWORD index = 1; index < CAPS_WORDS; index++) {
        if (words[index] != PATTERN) {
            return 0;
        }
    }
    return 1;
}

static HRESULT get_caps(IDirectDraw *dd, DWORD *driver, DWORD *hel)
{
    HRESULT answer;

    BALANCED(answer = dd->lpVtbl->GetCaps(dd, (DDCAPS *) driver, (DDCAPS *) hel));
    return answer;
}

/* DirectX 3's size and DirectX 5's, each written whole and no further; one or both asked. */
static int caps(IDirectDraw *dd)
{
    HRESULT answers[4];

    fill(driver_words, 0x13C);
    fill(hel_words, 0x13C);
    answers[0] = get_caps(dd, driver_words, hel_words);
    if (answers[0] != DD_OK || !driver_caps_are(driver_words, DX3_WORDS) ||
        !emulation_caps_are(hel_words, DX3_WORDS)) {
        return 0;
    }
    fill(driver_words, 0x16C);
    answers[1] = get_caps(dd, driver_words, NULL);
    if (answers[1] != DD_OK || !driver_caps_are(driver_words, DX5_WORDS)) {
        return 0;
    }
    fill(hel_words, 0x16C);
    answers[2] = get_caps(dd, NULL, hel_words);
    if (answers[2] != DD_OK || !emulation_caps_are(hel_words, DX5_WORDS)) {
        return 0;
    }
    answers[3] = get_caps(dd, NULL, NULL);
    return answers[3] == DDERR_INVALIDPARAMS;
}

/* Any other size is refused, and then neither DDCAPS is written, a good one beside it neither. */
static int caps_refused(IDirectDraw *dd)
{
    static const DWORD sizes[] = {0, 0xFC, 0x138, 0x13B, 0x140, 0x17C, 0x180};

    for (DWORD index = 0; index < sizeof(sizes) / sizeof(sizes[0]); index++) {
        fill(driver_words, sizes[index]);
        fill(hel_words, 0x13C);
        if (get_caps(dd, driver_words, hel_words) != DDERR_INVALIDPARAMS ||
            !untouched(driver_words) || !untouched(hel_words) ||
            get_caps(dd, hel_words, driver_words) != DDERR_INVALIDPARAMS ||
            !untouched(driver_words) || !untouched(hel_words)) {
            return 0;
        }
    }
    return 1;
}

/* What GetCaps says the card has for surfaces, for any kind of surface but system memory's. */
static int video_memory(IDirectDraw *dd)
{
    static DDSCAPS kinds[3] = {{0}, {DDSCAPS_VIDEOMEMORY}, {DDSCAPS_OFFSCREENPLAIN}};
    static DDSCAPS system = {DDSCAPS_SYSTEMMEMORY};
    IDirectDraw2 *second = NULL;
    DWORD total = PATTERN;
    DWORD left = PATTERN;
    HRESULT answer;
    int right = 1;

    dd->lpVtbl->QueryInterface(dd, &iid_second, (void **) &second);
    if (second == NULL) {
        return 0;
    }
    for (DWORD index = 0; index < 3; index++) {
        total = PATTERN;
        left = PATTERN;
        BALANCED(answer = second->lpVtbl->GetAvailableVidMem(second, &kinds[index], &total, &left));
        right = right && answer == DD_OK && total == VIDEO_TOTAL && left == VIDEO_TOTAL;
    }
    total = PATTERN;
    BALANCED(answer = second->lpVtbl->GetAvailableVidMem(second, &kinds[1], &total, NULL));
    right = right && answer == DD_OK && total == VIDEO_TOTAL;
    total = PATTERN;
    left = PATTERN;
    BALANCED(answer = second->lpVtbl->GetAvailableVidMem(second, &system, &total, &left));
    right = right && answer == DDERR_INVALIDCAPS && total == PATTERN && left == PATTERN;
    BALANCED(answer = second->lpVtbl->GetAvailableVidMem(second, NULL, &total, &left));
    right = right && answer == DDERR_INVALIDPARAMS;
    BALANCED(answer = second->lpVtbl->GetAvailableVidMem(second, &kinds[1], NULL, NULL));
    right = right && answer == DDERR_INVALIDPARAMS;
    second->lpVtbl->Release(second);
    return right;
}

/* A mode's description: its size, its pitch, and its format as DirectDraw names it. */
static int described_as(const DDSURFACEDESC *desc, DWORD width, DWORD height, DWORD bits)
{
    const DDPIXELFORMAT *format = &desc->ddpfPixelFormat;
    DWORD flags = bits == 8 ? DDPF_RGB | DDPF_PALETTEINDEXED8 : DDPF_RGB;
    int masks;

    if (bits == 8) {
        masks = format->dwRBitMask == 0 && format->dwGBitMask == 0 && format->dwBBitMask == 0;
    } else if (bits == 16) {
        masks = format->dwRBitMask == 0xF800 && format->dwGBitMask == 0x07E0 &&
                format->dwBBitMask == 0x001F;
    } else {
        masks = format->dwRBitMask == 0xFF0000UL && format->dwGBitMask == 0xFF00 &&
                format->dwBBitMask == 0xFF;
    }
    return desc->dwSize == sizeof(*desc) && desc->dwFlags == DESCRIBED &&
           desc->dwWidth == width && desc->dwHeight == height &&
           desc->lPitch == (LONG) (width * (bits / 8)) && desc->dwRefreshRate == 0 &&
           desc->lpSurface == NULL && desc->ddsCaps.dwCaps == 0 &&
           format->dwSize == sizeof(*format) && format->dwFlags == flags &&
           format->dwFourCC == 0 && format->dwRGBBitCount == bits && masks &&
           format->dwRGBAlphaBitMask == 0;
}

static void garble(void *at, DWORD count)
{
    BYTE *byte = (BYTE *) at;

    for (DWORD index = 0; index < count; index++) {
        byte[index] = 0xA5;
    }
}

/* The desktop's mode; a description of the wrong size, or none, is refused. */
static int display_mode(IDirectDraw *dd)
{
    DDSURFACEDESC desc;
    HRESULT answers[3];
    DWORD codes = PATTERN;
    HRESULT counted;
    HRESULT nowhere;

    garble(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    BALANCED(answers[0] = dd->lpVtbl->GetDisplayMode(dd, &desc));
    if (answers[0] != DD_OK || !described_as(&desc, DESKTOP_WIDTH, DESKTOP_HEIGHT, 32)) {
        return 0;
    }
    desc.dwSize = 0;
    BALANCED(answers[1] = dd->lpVtbl->GetDisplayMode(dd, &desc));
    BALANCED(answers[2] = dd->lpVtbl->GetDisplayMode(dd, NULL));
    /* No FOURCC format is offered. */
    BALANCED(counted = dd->lpVtbl->GetFourCCCodes(dd, &codes, NULL));
    BALANCED(nowhere = dd->lpVtbl->GetFourCCCodes(dd, NULL, NULL));
    return answers[1] == DDERR_INVALIDPARAMS && desc.dwSize == 0 &&
           answers[2] == DDERR_INVALIDPARAMS && counted == DD_OK && codes == 0 &&
           nowhere == DDERR_INVALIDPARAMS;
}

typedef struct ModesSeen
{
    DWORD count;
    DWORD stop_after;
    int described;
    DWORD widths[MODES_MAX];
    DWORD heights[MODES_MAX];
    DWORD bits[MODES_MAX];
} ModesSeen;

static HRESULT WINAPI seen_mode(DDSURFACEDESC *desc, void *context)
{
    ModesSeen *seen = (ModesSeen *) context;
    DWORD at = seen->count++;

    if (at < MODES_MAX) {
        seen->widths[at] = desc->dwWidth;
        seen->heights[at] = desc->dwHeight;
        seen->bits[at] = desc->ddpfPixelFormat.dwRGBBitCount;
        seen->described = seen->described &&
                          described_as(desc, desc->dwWidth, desc->dwHeight,
                                       desc->ddpfPixelFormat.dwRGBBitCount);
    }
    return seen->count == seen->stop_after ? DDENUMRET_CANCEL : DDENUMRET_OK;
}

static HRESULT enumerate(IDirectDraw *dd, DWORD flags, DDSURFACEDESC *filter, ModesSeen *seen,
                         DWORD stop_after)
{
    HRESULT answer;

    seen->count = 0;
    seen->stop_after = stop_after;
    seen->described = 1;
    BALANCED(answer = dd->lpVtbl->EnumDisplayModes(dd, flags, filter, seen, seen_mode));
    return answer;
}

static DWORD read32(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16) | ((DWORD) at[3] << 24);
}

/* The sizes USER32 lists, in its order. */
static DWORD listed_sizes(DWORD *widths, DWORD *heights)
{
    BYTE devmode[DEVMODE_BYTES];
    DWORD count = 0;

    while (count < SIZES_MAX && EnumDisplaySettingsA(NULL, count, devmode)) {
        widths[count] = read32(devmode + DEVMODE_WIDTH_AT);
        heights[count] = read32(devmode + DEVMODE_HEIGHT_AT);
        count++;
    }
    return count;
}

static ModesSeen seen;

/* Each size USER32 lists, in its order, at 8 bits, at 16 and then at 32. */
static int modes(IDirectDraw *dd)
{
    DWORD widths[SIZES_MAX];
    DWORD heights[SIZES_MAX];
    DWORD sizes = listed_sizes(widths, heights);

    if (sizes < 2 || enumerate(dd, 0, NULL, &seen, 0) != DD_OK || seen.count != sizes * 3 ||
        !seen.described) {
        return 0;
    }
    for (DWORD index = 0; index < seen.count; index++) {
        if (seen.widths[index] != widths[index / 3] || seen.heights[index] != heights[index / 3] ||
            seen.bits[index] != 8UL << (index % 3)) {
            return 0;
        }
    }
    return enumerate(dd, DDEDM_REFRESHRATES, NULL, &seen, 0) == DD_OK && seen.count == sizes * 3;
}

/* A description's fields chosen by its flags; a callback's cancel; what is refused. */
static int modes_filtered(IDirectDraw *dd)
{
    DDSURFACEDESC filter;
    int right = 1;

    garble(&filter, sizeof(filter));
    filter.dwSize = sizeof(filter);
    filter.dwFlags = DDSD_WIDTH;
    filter.dwWidth = 800;
    right = right && enumerate(dd, 0, &filter, &seen, 0) == DD_OK && seen.count == 3 &&
            seen.heights[0] == 600 && seen.bits[0] == 8 && seen.bits[2] == 32;
    filter.dwWidth = 1280;
    right = right && enumerate(dd, 0, &filter, &seen, 0) == DD_OK && seen.count == 15 &&
            seen.heights[0] == 720 && seen.heights[14] == 1024;
    filter.dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    filter.dwWidth = 1024;
    filter.dwHeight = 768;
    filter.ddpfPixelFormat.dwRGBBitCount = 16;
    right = right && enumerate(dd, 0, &filter, &seen, 0) == DD_OK && seen.count == 1 &&
            seen.widths[0] == 1024 && seen.heights[0] == 768 && seen.bits[0] == 16;
    filter.dwFlags = DDSD_PIXELFORMAT;
    filter.ddpfPixelFormat.dwRGBBitCount = 24;
    right = right && enumerate(dd, 0, &filter, &seen, 0) == DD_OK && seen.count == 0;
    right = right && enumerate(dd, 0, NULL, &seen, 3) == DD_OK && seen.count == 3;
    right = right && enumerate(dd, 2, NULL, &seen, 0) == DDERR_INVALIDPARAMS && seen.count == 0;
    filter.dwSize = 0;
    right = right && enumerate(dd, 0, &filter, &seen, 0) == DDERR_INVALIDPARAMS && seen.count == 0;
    BALANCED(right = right && dd->lpVtbl->EnumDisplayModes(dd, 0, NULL, &seen, NULL) ==
                                  DDERR_INVALIDPARAMS);
    return right;
}

static HRESULT level(IDirectDraw *dd, HWND window, DWORD flags)
{
    HRESULT answer;

    BALANCED(answer = dd->lpVtbl->SetCooperativeLevel(dd, window, flags));
    return answer;
}

#define EXCLUSIVE (DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN)

/* The normal level with no window or a real one; what never goes together is refused. */
static int levels(IDirectDraw *dd, HWND window)
{
    return level(dd, NULL, DDSCL_NORMAL) == DD_OK && level(dd, window, DDSCL_NORMAL) == DD_OK &&
           level(dd, window, DDSCL_NORMAL | DDSCL_NOWINDOWCHANGES) == DD_OK &&
           level(dd, (HWND) 0x5A5A5A5AUL, DDSCL_NORMAL) == DDERR_INVALIDPARAMS &&
           level(dd, window, 0) == DDERR_INVALIDPARAMS &&
           level(dd, window, DDSCL_FULLSCREEN) == DDERR_INVALIDPARAMS &&
           level(dd, window, DDSCL_EXCLUSIVE) == DDERR_INVALIDPARAMS &&
           level(dd, window, DDSCL_NORMAL | EXCLUSIVE) == DDERR_INVALIDPARAMS &&
           level(dd, window, DDSCL_NORMAL | DDSCL_ALLOWMODEX) == DDERR_INVALIDPARAMS &&
           level(dd, window, DDSCL_NORMAL | 0x20) == DDERR_INVALIDPARAMS &&
           level(dd, NULL, EXCLUSIVE) == DDERR_INVALIDPARAMS;
}

/* One object at a time holds exclusive mode, until it goes back to normal or ends. */
static int exclusive(HWND window, HWND other)
{
    IDirectDraw *first = NULL;
    IDirectDraw *second = NULL;
    IDirectDraw *third = NULL;
    int right;

    DirectDrawCreate(NULL, &first, NULL);
    DirectDrawCreate(NULL, &second, NULL);
    DirectDrawCreate(NULL, &third, NULL);
    if (first == NULL || second == NULL || third == NULL) {
        return 0;
    }
    right = level(first, window, EXCLUSIVE) == DD_OK &&
            level(second, other, EXCLUSIVE) == DDERR_EXCLUSIVEMODEALREADYSET &&
            level(second, other, DDSCL_NORMAL) == DD_OK &&
            level(first, window, EXCLUSIVE | DDSCL_ALLOWMODEX) == DD_OK &&
            level(first, window, DDSCL_NORMAL) == DD_OK &&
            level(second, other, EXCLUSIVE) == DD_OK &&
            level(third, window, EXCLUSIVE) == DDERR_EXCLUSIVEMODEALREADYSET;
    second->lpVtbl->Release(second);
    right = right && level(third, window, EXCLUSIVE) == DD_OK;
    first->lpVtbl->Release(first);
    third->lpVtbl->Release(third);
    return right;
}

static HWND window_of_its_own(void)
{
    return CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 16, 16, NULL, NULL, NULL, NULL);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;
    HWND window = window_of_its_own();
    HWND other = window_of_its_own();

    DirectDrawCreate(NULL, &dd, NULL);
    if (dd != NULL) {
        if (caps(dd)) {
            checks |= APP_DDRAW_DISPLAY_CAPS;
        }
        if (caps_refused(dd)) {
            checks |= APP_DDRAW_DISPLAY_CAPS_REFUSED;
        }
        if (video_memory(dd)) {
            checks |= APP_DDRAW_DISPLAY_VIDEO_MEMORY;
        }
        if (display_mode(dd)) {
            checks |= APP_DDRAW_DISPLAY_MODE;
        }
        if (modes(dd)) {
            checks |= APP_DDRAW_DISPLAY_MODES;
        }
        if (modes_filtered(dd)) {
            checks |= APP_DDRAW_DISPLAY_MODES_FILTERED;
        }
        if (window != NULL && levels(dd, window)) {
            checks |= APP_DDRAW_DISPLAY_LEVELS;
        }
        dd->lpVtbl->Release(dd);
    }
    if (window != NULL && other != NULL && exclusive(window, other)) {
        checks |= APP_DDRAW_DISPLAY_EXCLUSIVE;
    }
    if (stack_balanced) {
        checks |= APP_DDRAW_DISPLAY_STACK_BALANCE;
    }
    DestroyWindow(other);
    DestroyWindow(window);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
