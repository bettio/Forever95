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
#include "ddraw_blit.h"
#include "ddraw_caps.h"
#include "ddraw_chain.h"
#include "ddraw_clip.h"
#include "ddraw_format.h"
#include "ddraw_layout.h"
#include "ddraw_level.h"
#include "ddraw_modes.h"
#include "ddraw_palette.h"
#include "ddraw_refresh.h"
#include "ddraw_rows.h"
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
                   DDRAW_CAPS_WORD_PAL_CAPS * 4U == offsetof(DDCAPS, dwPalCaps) &&
                   DDRAW_CAPS_WORD_VIDEO_TOTAL * 4U == offsetof(DDCAPS, dwVidMemTotal) &&
                   DDRAW_CAPS_WORD_VIDEO_FREE * 4U == offsetof(DDCAPS, dwVidMemFree) &&
                   DDRAW_CAPS_WORD_SURFACE_CAPS * 4U == offsetof(DDCAPS, ddsCaps),
               "DDCAPS's words are where the caps are written");
_Static_assert(DDRAW_LOCK_WAIT == DDLOCK_WAIT && DDRAW_LOCK_EVENT == DDLOCK_EVENT &&
                   DDRAW_LOCK_READONLY == DDLOCK_READONLY &&
                   DDRAW_LOCK_WRITEONLY == DDLOCK_WRITEONLY &&
                   DDRAW_LOCK_NOSYSLOCK == DDLOCK_NOSYSLOCK,
               "a lock's flags are DDLOCK_'s");
_Static_assert(DDRAW_CHAIN_BACKBUFFER == DDSCAPS_BACKBUFFER &&
                   DDRAW_CHAIN_FRONTBUFFER == DDSCAPS_FRONTBUFFER &&
                   DDRAW_CHAIN_PRIMARYSURFACE == DDSCAPS_PRIMARYSURFACE &&
                   DDRAW_CHAIN_VIDEOMEMORY == DDSCAPS_VIDEOMEMORY &&
                   DDRAW_CHAIN_VISIBLE == DDSCAPS_VISIBLE,
               "a chain's caps are DDSCAPS_'s");

_Static_assert(DDRAW_PALETTE_4BIT == DDPCAPS_4BIT && DDRAW_PALETTE_8BIT == DDPCAPS_8BIT &&
                   DDRAW_PALETTE_INITIALIZE == DDPCAPS_INITIALIZE &&
                   DDRAW_PALETTE_ALLOW256 == DDPCAPS_ALLOW256 &&
                   sizeof(DdrawPaletteEntry) == sizeof(PALETTEENTRY),
               "a palette's flags are DDPCAPS_'s and its entries PALETTEENTRY's");

typedef struct DirectDrawObject DirectDrawObject;
typedef struct SurfaceObject SurfaceObject;
typedef struct PaletteObject PaletteObject;
typedef struct ClipperObject ClipperObject;
typedef struct SurfaceDc SurfaceDc;

/* One interface a program holds: what it calls through, its own count, and its object. */
typedef struct DirectDrawInterface
{
    const void *vtable;
    LONG references;
    DirectDrawObject *object;
} DirectDrawInterface;

/* An object's Direct3D part, which the holds of its first interface count for (ADR-803). */
typedef struct Direct3dPart
{
    const IDirect3DVtbl *vtable;
    DirectDrawObject *object;
} Direct3dPart;

struct DirectDrawObject
{
    DirectDrawInterface first;
    DirectDrawInterface second;
    Direct3dPart direct3d;
    /* Every interface's count together: the object ends when it reaches 0. */
    LONG references;
    /* What DirectDrawCreate was given in place of a GUID: 0, or DDCREATE_*. */
    DWORD created_as;
    /* The cooperative level last taken, DDSCL_*, and the window it was taken for. */
    DWORD level;
    HWND window;
    /* It set the display's mode, which RestoreDisplayMode and its end put back. */
    BOOL mode_set;
    /*
     * While its chain is in the kernel's buffers, the screen's word, (generation << 1)
     * | held, read where it is without a call; NULL otherwise.
     */
    const volatile DWORD *screen_state;
    /* Its surfaces, which end with it, and the primary among them. */
    SurfaceObject *surfaces;
    SurfaceObject *primary;
    DirectDrawObject *next;
};

/* One interface of a surface a program holds, counted as a DirectDraw object's are. */
typedef struct SurfaceInterface
{
    const void *vtable;
    LONG references;
    SurfaceObject *surface;
} SurfaceInterface;

struct SurfaceObject
{
    SurfaceInterface first;
    SurfaceInterface second;
    SurfaceInterface third;
    /* Every interface's count together: the surface ends when it reaches 0. */
    LONG references;
    DirectDrawObject *owner;
    /* DDSCAPS_*, as GetCaps hands them out. */
    DWORD caps;
    ddraw_format_t format;
    DdrawLayout layout;
    /* NULL for the primary at the normal level, whose memory is the display's (ADR-483). */
    BYTE *pixels;
    /* What it takes of the video memory GetCaps counts: 0 in system memory. */
    DWORD video_bytes;
    /* Keeps two threads out of the lock's state at once, with no kernel call (ADR-482). */
    volatile LONG guard;
    DdrawLockState lock;
    SurfaceObject *next;
    /* A flip chain's front, the front's own too, and NULL outside a chain (ADR-485). */
    SurfaceObject *front;
    /* The next buffer in its chain, the last back buffer's the front. */
    SurfaceObject *attached;
    /* The front's count of back buffers, 0 for every other surface. */
    DWORD backs;
    /* Which of the kernel's buffers it has now, or DIRECTDRAW_NO_BUFFER for the DLL's own. */
    DWORD buffer;
    /* The screen's generation its buffer was made in: a later one has lost it. */
    DWORD generation;
    /* A lone primary's: it is on the screen, whose memory it then is (ADR-852). */
    BOOL on_screen;
    /* The front's: when its last flip shows, at the next vertical blank (ADR-486). */
    uint64_t shown_at;
    /* The front's: the memory GDI treats as the screen, its first buffer's (ADR-490). */
    BYTE *gdi_pixels;
    /* The part a lock handed out, to show on the screen at its unlock. */
    RECT locked_part;
    BOOL locked_whole;
    /* What its bytes' colours are, held, or NULL. */
    PaletteObject *palette;
    /* PageLock's calls less PageUnlock's. */
    DWORD page_locks;
    /* Its DC with what it draws on, made at the first GetDC, and whether a program has it now. */
    SurfaceDc *dc;
    BOOL dc_out;
    /* Where blits onto it may draw, held, or NULL for all of it. */
    ClipperObject *clipper;
    /* The colour DDBLT_KEYSRC leaves out of a blit from it, where it has one. */
    DDCOLORKEY source_key;
    BOOL source_keyed;
};

/* Every call that reads or changes the DLL's objects does so under this one lock. */
extern CRITICAL_SECTION directdraw_lock;
extern HANDLE directdraw_heap;

extern const IDirectDrawVtbl directdraw_first_methods;
extern const IDirect3DVtbl direct3d_methods;
extern const IDirectDraw2Vtbl directdraw_second_methods;
extern const IDirectDrawSurfaceVtbl directdraw_surface_methods;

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
 * @brief The modes DirectDraw offers: each size the display lists, at 8, 16 and 32 bits
 *
 * @return How many it wrote, at most @p capacity
 */
uint32_t directdraw_display_modes(DdrawMode *modes, uint32_t capacity);

/**
 * @brief The clock the display's refresh is kept from (ADR-486): the
 *        performance counter's count now
 *
 * @param frequency Its counts a second
 */
uint64_t directdraw_clock(uint32_t *frequency);

/** @brief Returns once the clock has reached @p when */
void directdraw_wait_until(uint64_t when);

/*
 * The display's refresh is kept from the clock (ADR-486), at 60 Hz, what
 * DirectX 3's GetMonitorFrequency answers on QEMU's Cirrus card (Q106DDRW).
 */
#define DIRECTDRAW_REFRESH_RATE 60U

/** @brief When the next vertical blank of a refresh of @p lines begins, on the clock */
uint64_t directdraw_next_blank(uint32_t lines);

/* The display's calls' answers (ADR-415, user_startup.h's DISPLAY_CALL_). */
#define DIRECTDRAW_DISPLAY_DONE 0U
#define DIRECTDRAW_DISPLAY_NOT_LISTED 1U
#define DIRECTDRAW_DISPLAY_NOT_OWNER 2U
#define DIRECTDRAW_DISPLAY_NOT_IN_FRONT 3U
#define DIRECTDRAW_DISPLAY_NO_MEMORY 4U

/**
 * @brief Takes the screen for @p window with a DDSCL_ @p level holding
 *        DDSCL_EXCLUSIVE, or gives it back with one that does not
 *
 * @return A DIRECTDRAW_DISPLAY_ answer
 */
DWORD directdraw_display_exclusive(HWND window, DWORD level);

/**
 * @brief Sets the screen's mode for the process holding the screen; 0, 0
 *        and 0 put the desktop's back
 *
 * @return A DIRECTDRAW_DISPLAY_ answer
 */
DWORD directdraw_display_set_mode(DWORD width, DWORD height, DWORD bits);

/* The buffers the kernel makes for an exclusive program's chain, as 0xF046 answers them. */
#define DIRECTDRAW_DISPLAY_BUFFERS_MAX 4U
#define DIRECTDRAW_DISPLAY_RGB555 3U
#define DIRECTDRAW_DISPLAY_INDEX8 4U
#define DIRECTDRAW_NO_BUFFER 0xFFFFFFFFUL
/* 0xF047's index for the desktop GDI draws on, the level, mode and buffers kept
 * (the kernel's DISPLAY_PRESENT_DESKTOP). */
#define DIRECTDRAW_DISPLAY_PRESENT_DESKTOP 0xFFFFFFFFUL

typedef struct DirectDrawBuffers
{
    DWORD format;
    DWORD width;
    DWORD height;
    DWORD pitch;
    DWORD count;
    DWORD buffers[DIRECTDRAW_DISPLAY_BUFFERS_MAX];
    DWORD state;
} DirectDrawBuffers;

/**
 * @brief Makes @p count of the kernel's buffers at the screen's mode, mapped into
 *        the process, freeing any it had; 0 only frees them
 *
 * @return A DIRECTDRAW_DISPLAY_ answer
 */
DWORD directdraw_display_buffers(DWORD count, DirectDrawBuffers *answer);

/**
 * @brief Shows buffer @p index, or @p part of the one shown, returning once
 *        it is on the screen
 *
 * @param part NULL for the whole buffer
 * @return A DIRECTDRAW_DISPLAY_ answer
 */
DWORD directdraw_display_present(DWORD index, const RECT *part);

/**
 * @brief Gives the bytes of a 256-colour mode's buffers their colours, seen
 *        at once where one is shown, and not waited for
 *
 * @param colours DDRAW_PALETTE_COLOURS colours, 0x00RRGGBB
 */
void directdraw_display_colours(const DWORD *colours);

/* directdraw_display_visible's answer for no window (user_startup.h's DISPLAY_VISIBLE_NONE). */
#define DIRECTDRAW_DISPLAY_NO_WINDOW 0xFFFFFFFFUL

/**
 * @brief What of a window's client no other window covers now, in screen coordinates
 *
 * @return How many rectangles there are, no more than @p room written, or
 *         DIRECTDRAW_DISPLAY_NO_WINDOW
 */
DWORD directdraw_display_visible(HWND window, RECT *rects, DWORD room);

/** @brief The card's memory in bytes as its BIOS says, 0 where it is not known */
DWORD directdraw_display_memory(void);

/** @brief Places @p window over the whole screen, in the topmost band */
void directdraw_display_cover(HWND window);

/** @brief Takes @p window out of the topmost band, where it is */
void directdraw_display_uncover(HWND window);

/** @brief A format's DDPIXELFORMAT, as DirectDraw hands it out */
void directdraw_pixel_format(ddraw_format_t format, DDPIXELFORMAT *pixel_format);

/**
 * @brief Makes a surface of @p owner's, as CreateSurface asks, under the DLL's lock
 *
 * @param screen The display's mode, read before the lock was taken
 * @param video_total The video memory that mode leaves for surfaces
 */
HRESULT directdraw_surface_create(DirectDrawObject *owner, const DdrawMode *screen,
                                  DWORD video_total, DDSURFACEDESC *desc, IDirectDrawSurface **out,
                                  IUnknown *outer);

/**
 * @brief The surface whose memory GDI treats as the screen, held once more,
 *        under the DLL's lock
 *
 * @return DDERR_NOTFOUND with no primary
 */
HRESULT directdraw_gdi_surface(DirectDrawObject *owner, IDirectDrawSurface **out);

/**
 * @brief Makes a chain's first front buffer the front again, under the DLL's lock
 *
 * @param shown Set when the desktop is to be shown in place of the chain's buffers
 */
HRESULT directdraw_flip_to_gdi(DirectDrawObject *owner, BOOL *shown);

/** @brief Shows a palette's new entries where the screen shows it, under the DLL's lock */
void directdraw_surface_palette_changed(const PaletteObject *palette);

/** @brief Makes a palette as CreatePalette asks, under the DLL's lock */
HRESULT directdraw_palette_create(DWORD flags, const PALETTEENTRY *table, IDirectDrawPalette **out,
                                  IUnknown *outer);

/** @brief The palette a program names, or NULL when it is none of ours */
PaletteObject *directdraw_palette_of(void *self);

/** @brief Holds a palette once more; the interface it is held by */
IDirectDrawPalette *directdraw_palette_hold(PaletteObject *palette);

/** @brief Lets go of a palette, which ends with its last holder; how many are left */
LONG directdraw_palette_let_go(PaletteObject *palette);

/** @brief Whether a palette has a colour for every byte of a surface */
BOOL directdraw_palette_fits(const PaletteObject *palette);

/** @brief Every byte's colour, 0x00RRGGBB: a palette's, or with NULL the system's */
void directdraw_palette_colours(const PaletteObject *palette, DWORD *colours);

/** @brief A DC, and a section to draw on, for surfaces of a size and a format; NULL for none */
SurfaceDc *directdraw_dc_make(ddraw_format_t format, const DdrawLayout *layout);

/**
 * @brief The DC with the surface's pixels as they are now
 *
 * @param colours What an 8-bit surface's bytes show, 0x00RRGGBB; not read for another
 */
HDC directdraw_dc_open(SurfaceDc *made, const BYTE *pixels, const DdrawLayout *layout,
                       const DWORD *colours);

/** @brief What was drawn on the DC put in the surface's pixels, or dropped with NULL */
void directdraw_dc_close(SurfaceDc *made, BYTE *pixels, const DdrawLayout *layout);

/**
 * @brief Puts what the screen shows into a surface of its size, in @p format
 *
 * Without the memory for it the surface stays as it was.
 */
void directdraw_dc_from_screen(BYTE *pixels, ddraw_format_t format, const DdrawLayout *layout);

void directdraw_dc_free(SurfaceDc *made);

/** @brief Makes a clipper as CreateClipper asks, under the DLL's lock */
HRESULT directdraw_clipper_create(DWORD flags, IDirectDrawClipper **out, IUnknown *outer);

/** @brief The clipper a program names, or NULL when it is none of ours */
ClipperObject *directdraw_clipper_of(void *self);

/** @brief Holds a clipper once more; the interface it is held by */
IDirectDrawClipper *directdraw_clipper_hold(ClipperObject *clipper);

/** @brief Lets go of a clipper, which ends with its last holder; how many are left */
LONG directdraw_clipper_let_go(ClipperObject *clipper);

/**
 * @brief Where a clipper lets a blit draw now, good until its next call, under the DLL's lock
 *
 * @return DDERR_NOCLIPLIST with neither a window nor a list
 */
HRESULT directdraw_clipper_rects(ClipperObject *clipper, const RECT **rects, DWORD *count);

/** @brief The object's first interface, held once more, under the DLL's lock */
IDirectDraw *directdraw_object_hold(DirectDrawObject *object);

/** @brief Ends every surface of an object that ends, under the DLL's lock */
void directdraw_surfaces_end(DirectDrawObject *owner);

/** @brief The video memory the process's surfaces leave of @p total */
DWORD directdraw_video_free(DWORD total);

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
    X(IDirectDraw, DuplicateSurface, 2)                                                            \
    X(IDirectDraw, EnumSurfaces, 4)                                                                \
    X(IDirect3D, CreateLight, 2)                                                                   \
    X(IDirect3D, CreateMaterial, 2)                                                                \
    X(IDirect3D, CreateViewport, 2)                                                                \
    X(IDirectDrawSurface, AddAttachedSurface, 1)                                                   \
    X(IDirectDrawSurface, AddOverlayDirtyRect, 1)                                                  \
    X(IDirectDrawSurface, BltBatch, 3)                                                             \
    X(IDirectDrawSurface, DeleteAttachedSurface, 2)                                                \
    X(IDirectDrawSurface, EnumAttachedSurfaces, 2)                                                 \
    X(IDirectDrawSurface, EnumOverlayZOrders, 3)                                                   \
    X(IDirectDrawSurface, GetOverlayPosition, 2)                                                   \
    X(IDirectDrawSurface, SetOverlayPosition, 2)                                                   \
    X(IDirectDrawSurface, UpdateOverlay, 5)                                                        \
    X(IDirectDrawSurface, UpdateOverlayDisplay, 1)                                                 \
    X(IDirectDrawSurface, UpdateOverlayZOrder, 2)                                                  \
    X(IDirectDrawSurface3, SetSurfaceDesc, 2)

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
