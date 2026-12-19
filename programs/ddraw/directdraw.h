/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _DIRECTDRAW_H_
#define _DIRECTDRAW_H_

#include "ddraw.h"
#include "ddraw_caps.h"
#include "ddraw_format.h"
#include "ddraw_level.h"
#include "ddraw_modes.h"
#include "dll_stub.h"
#include "win32.h"

/*
 * Our DDRAW.DLL (ADR-480): DirectX 3's DirectDraw in ring 3, each process
 * its own copy. A DirectDraw object hands out one interface per table of
 * methods it has, each with a count of its own (ADR-481); the object lives
 * while any of them is held.
 */

__declspec(dllimport) HANDLE WINAPI HeapCreate(DWORD flOptions, DWORD dwInitialSize,
                                               DWORD dwMaximumSize);
__declspec(dllimport) BOOL WINAPI HeapDestroy(HANDLE hHeap);
__declspec(dllimport) void WINAPI DeleteCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) BOOL WINAPI EnumDisplaySettingsA(const char *lpszDeviceName, DWORD iModeNum,
                                                       void *lpDevMode);

/* The pure modules read a program's flags and words as they are: their numbers are DirectX's. */
_Static_assert(DDRAW_MODE_HEIGHT == DDSD_HEIGHT && DDRAW_MODE_WIDTH == DDSD_WIDTH &&
                   DDRAW_MODE_PIXELFORMAT == DDSD_PIXELFORMAT &&
                   DDRAW_MODE_REFRESHRATE == DDSD_REFRESHRATE,
               "a mode filter's flags are DDSD_'s");
_Static_assert(DDRAW_LEVEL_FULLSCREEN == DDSCL_FULLSCREEN &&
                   DDRAW_LEVEL_ALLOWREBOOT == DDSCL_ALLOWREBOOT &&
                   DDRAW_LEVEL_NOWINDOWCHANGES == DDSCL_NOWINDOWCHANGES &&
                   DDRAW_LEVEL_NORMAL == DDSCL_NORMAL && DDRAW_LEVEL_EXCLUSIVE == DDSCL_EXCLUSIVE &&
                   DDRAW_LEVEL_ALLOWMODEX == DDSCL_ALLOWMODEX,
               "a level's flags are DDSCL_'s");
_Static_assert(DDRAW_PIXEL_FOURCC == DDPF_FOURCC && DDRAW_PIXEL_INDEXED4 == DDPF_PALETTEINDEXED4 &&
                   DDRAW_PIXEL_INDEXED_TO8 == DDPF_PALETTEINDEXEDTO8 &&
                   DDRAW_PIXEL_INDEXED8 == DDPF_PALETTEINDEXED8 && DDRAW_PIXEL_RGB == DDPF_RGB &&
                   DDRAW_PIXEL_INDEXED1 == DDPF_PALETTEINDEXED1 &&
                   DDRAW_PIXEL_INDEXED2 == DDPF_PALETTEINDEXED2 &&
                   DDRAW_PIXEL_FORMAT_SIZE == sizeof(DDPIXELFORMAT),
               "a format's words are DDPIXELFORMAT's");
_Static_assert(DDRAW_CAPS_SIZE_DX3 == offsetof(DDCAPS, dwNLVBCaps) &&
                   DDRAW_CAPS_SIZE_DX5 == sizeof(DDCAPS) &&
                   DDRAW_CAPS_WORD_CAPS * 4U == offsetof(DDCAPS, dwCaps) &&
                   DDRAW_CAPS_WORD_CAPS2 * 4U == offsetof(DDCAPS, dwCaps2) &&
                   DDRAW_CAPS_WORD_CKEY_CAPS * 4U == offsetof(DDCAPS, dwCKeyCaps) &&
                   DDRAW_CAPS_WORD_FX_CAPS * 4U == offsetof(DDCAPS, dwFXCaps) &&
                   DDRAW_CAPS_WORD_VIDEO_TOTAL * 4U == offsetof(DDCAPS, dwVidMemTotal) &&
                   DDRAW_CAPS_WORD_VIDEO_FREE * 4U == offsetof(DDCAPS, dwVidMemFree) &&
                   DDRAW_CAPS_WORD_SURFACE_CAPS * 4U == offsetof(DDCAPS, ddsCaps),
               "DDCAPS's words are where the caps are written");

typedef struct DirectDrawObject DirectDrawObject;

/* One interface a program holds: what it calls through, its own count, and its object. */
typedef struct DirectDrawInterface
{
    const void *vtable;
    LONG references;
    DirectDrawObject *object;
} DirectDrawInterface;

struct DirectDrawObject
{
    DirectDrawInterface first;
    DirectDrawInterface second;
    /* Every interface's count together: the object ends when it reaches 0. */
    LONG references;
    /* What DirectDrawCreate was given in place of a GUID: 0, or DDCREATE_*. */
    DWORD created_as;
    /* The cooperative level last taken, DDSCL_*, and the window it was taken for. */
    DWORD level;
    HWND window;
    DirectDrawObject *next;
};

/* Every call that reads or changes the DLL's objects does so under this one lock. */
extern CRITICAL_SECTION directdraw_lock;
extern HANDLE directdraw_heap;

extern const IDirectDrawVtbl directdraw_first_methods;
extern const IDirectDraw2Vtbl directdraw_second_methods;

BOOL directdraw_same_guid(const GUID *a, const GUID *b);
void directdraw_zero(void *at, DWORD count);

/**
 * @brief Makes a DirectDraw object of the primary display
 *
 * @param created_as 0, or the DDCREATE_* value given in place of a GUID
 * @return Its IDirectDraw interface, held once, or NULL when memory ran out
 */
IDirectDraw *directdraw_object_create(DWORD created_as);

/** @brief Whether any DirectDraw object of this process is alive */
BOOL directdraw_objects_alive(void);

/** @brief The display's mode now: its size and its depth */
void directdraw_display_mode(DdrawMode *mode);

/**
 * @brief The modes DirectDraw offers: each size the display lists, at 16 and 32 bits
 *
 * @return How many it wrote, at most @p capacity
 */
uint32_t directdraw_display_modes(DdrawMode *modes, uint32_t capacity);

/*
 * A table's entry from a function of another but compatible signature: the
 * stubs take DWORDs where the methods take pointers, as the stack sees them.
 */
#define DIRECTDRAW_ENTRY(table_type, field, function)                                              \
    .field = (__typeof__(((table_type *) 0)->field)) (function)

/*
 * The methods DDRAW.DLL does not build: each says so once a process and
 * answers DDERR_UNSUPPORTED, writing nothing (ADR-251's stubs). X(interface,
 * method, how many DWORDs follow the interface).
 */
#define DIRECTDRAW_STUB_METHODS(X)                                                                 \
    X(IDirectDraw, Compact, 0)                                                                     \
    X(IDirectDraw, CreateClipper, 3)                                                               \
    X(IDirectDraw, CreatePalette, 4)                                                               \
    X(IDirectDraw, CreateSurface, 3)                                                               \
    X(IDirectDraw, DuplicateSurface, 2)                                                            \
    X(IDirectDraw, EnumSurfaces, 4)                                                                \
    X(IDirectDraw, FlipToGDISurface, 0)                                                            \
    X(IDirectDraw, GetGDISurface, 1)                                                               \
    X(IDirectDraw, GetMonitorFrequency, 1)                                                         \
    X(IDirectDraw, GetScanLine, 1)                                                                 \
    X(IDirectDraw, GetVerticalBlankStatus, 1)                                                      \
    X(IDirectDraw, RestoreDisplayMode, 0)                                                          \
    X(IDirectDraw, SetDisplayMode, 3)                                                              \
    X(IDirectDraw, WaitForVerticalBlank, 2)                                                        \
    X(IDirectDraw2, SetDisplayMode, 5)

#define DIRECTDRAW_STUB_ARGUMENTS_0 void *self
#define DIRECTDRAW_STUB_ARGUMENTS_1 void *self, DWORD a1
#define DIRECTDRAW_STUB_ARGUMENTS_2 void *self, DWORD a1, DWORD a2
#define DIRECTDRAW_STUB_ARGUMENTS_3 void *self, DWORD a1, DWORD a2, DWORD a3
#define DIRECTDRAW_STUB_ARGUMENTS_4 void *self, DWORD a1, DWORD a2, DWORD a3, DWORD a4
#define DIRECTDRAW_STUB_ARGUMENTS_5 void *self, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5

#define DIRECTDRAW_DECLARE_STUB(interface, method, dwords)                                         \
    HRESULT WINAPI directdraw_stub_##interface##_##method(DIRECTDRAW_STUB_ARGUMENTS_##dwords);
DIRECTDRAW_STUB_METHODS(DIRECTDRAW_DECLARE_STUB)
#undef DIRECTDRAW_DECLARE_STUB

#endif /* _DIRECTDRAW_H_ */
