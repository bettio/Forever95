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
 * DirectDraw's surfaces (ADR-482). A surface is an object with one
 * interface, IDirectDrawSurface, counted as a DirectDraw object's are
 * (ADR-481), its pixels in DDRAW's own heap. A surface in "video memory" is
 * in that heap too, counted against the total GetCaps reports, so that a
 * program finds it full where a card's would be. The primary surface at the
 * normal level is the screen's description alone until the display seam
 * hands its memory over (ADR-483).
 */

#include "directdraw.h"

static const GUID iid_unknown = DDRAW_IID_IUNKNOWN;
static const GUID iid_surface = DDRAW_IID_IDIRECTDRAWSURFACE;
static const GUID iid_surface2 = DDRAW_IID_IDIRECTDRAWSURFACE2;
static const GUID iid_surface3 = DDRAW_IID_IDIRECTDRAWSURFACE3;

static const IDirectDrawSurface2Vtbl second_methods;
static const IDirectDrawSurface3Vtbl third_methods;

/* The bytes the process's surfaces take of the video memory. */
static DWORD video_used;

#define CAPS_MEMORY (DDSCAPS_SYSTEMMEMORY | DDSCAPS_VIDEOMEMORY)
#define CAPS_CHAIN (DDSCAPS_COMPLEX | DDSCAPS_FLIP)
#define CAPS_BUFFERS (DDSCAPS_FRONTBUFFER | DDSCAPS_BACKBUFFER)

/* What DirectX 3 has and DDRAW.DLL does not build: a surface asking for it says so. */
#define CAPS_NOT_BUILT                                                                             \
    (DDSCAPS_ALPHA | DDSCAPS_OVERLAY | DDSCAPS_PALETTE | DDSCAPS_PRIMARYSURFACELEFT |              \
     DDSCAPS_TEXTURE | DDSCAPS_VISIBLE | DDSCAPS_WRITEONLY | DDSCAPS_ZBUFFER | DDSCAPS_OWNDC |     \
     DDSCAPS_LIVEVIDEO | DDSCAPS_HWCODEC | DDSCAPS_MODEX | DDSCAPS_MIPMAP | DDSCAPS_ALLOCONLOAD)

#define CAPS_KNOWN                                                                                 \
    (DDSCAPS_OFFSCREENPLAIN | DDSCAPS_PRIMARYSURFACE | DDSCAPS_3DDEVICE | CAPS_MEMORY |            \
     CAPS_CHAIN | CAPS_BUFFERS | CAPS_NOT_BUILT)

/*
 * A surface's guard, taken with one locked exchange and waited for only
 * while another thread holds it, so that Lock and Unlock make no kernel
 * call: a program locks its surfaces hundreds of times a frame.
 */
static void guard_take(SurfaceObject *surface)
{
    for (;;) {
        LONG held = 1;

        __asm__ __volatile__("xchgl %0, %1" : "+r"(held), "+m"(surface->guard) : : "memory");
        if (held == 0) {
            return;
        }
        Sleep(0);
    }
}

static void guard_give(SurfaceObject *surface)
{
    __asm__ __volatile__("" : : : "memory");
    surface->guard = 0;
}

/*
 * The surface behind Lock's, Unlock's and Blt's first argument, read where
 * it points with no kernel call to ask whether it can be: a pointer that is
 * no surface at all faults here, where DirectX answers
 * DDERR_INVALIDOBJECT. PROVISIONAL until Q106SURF's cases run in a child
 * show what DirectX 3 does.
 */
static SurfaceInterface *surface_of(void *self)
{
    SurfaceInterface *held = (SurfaceInterface *) self;

    if (held == NULL || (held->vtable != &directdraw_surface_methods &&
                         held->vtable != &second_methods && held->vtable != &third_methods)) {
        return NULL;
    }
    return held;
}

/* The surface behind any other method's first argument, or NULL when it is none of ours. */
static SurfaceInterface *surface_checked(void *self)
{
    if (self == NULL || IsBadWritePtr(self, sizeof(SurfaceInterface))) {
        return NULL;
    }
    return surface_of(self);
}

/*
 * Whether a chain's buffer in the kernel's memory is lost: the screen's generation
 * moved since it was made, at a new mode or a focus loss, or the level that
 * held it was given back. The DLL's own memory is never lost. The word is
 * read where it is, with no call (ADR-488).
 */
static BOOL surface_lost(const SurfaceObject *surface)
{
    const volatile DWORD *state;

    if (surface->buffer == DIRECTDRAW_NO_BUFFER) {
        return FALSE;
    }
    state = surface->owner->screen_state;
    return state == NULL || (*state >> 1) != surface->generation;
}

/* A full-screen primary with no back buffer, whose memory the kernel sends to the screen. */
static BOOL is_lone_primary(const SurfaceObject *surface)
{
    return surface->front == surface && surface->backs == 0;
}

/*
 * What was drawn on a chain's front, shown: the screen is its buffer. A
 * primary with no back buffer needs one call, for the first thing drawn on
 * it: programs draw on one in many small pieces, and the kernel sends what
 * they wrote there at each tick.
 */
static void show(SurfaceObject *surface, const RECT *part)
{
    if (surface->front != surface || surface->buffer == DIRECTDRAW_NO_BUFFER) {
        return;
    }
    if (surface->backs != 0) {
        directdraw_display_present(surface->buffer, part);
    } else if (!surface->on_screen) {
        surface->on_screen = TRUE;
        directdraw_display_present(surface->buffer, NULL);
    }
}

/*
 * A lone primary with new memory: a 256-colour one is on the screen at once
 * (PROVISIONAL). A 16-bit one has what the screen shows, as a card's memory does
 * that nobody cleared, and is on the screen from the first drawing on it, so
 * that what GDI draws until then is seen (PROVISIONAL).
 */
static void show_lone_primary(SurfaceObject *surface)
{
    surface->on_screen = FALSE;
    if (surface->format == DdrawFormatPalette8) {
        show(surface, NULL);
    } else {
        directdraw_dc_from_screen(surface->pixels, surface->format, &surface->layout);
    }
}

/*
 * The bytes of a 256-colour front's buffers given its palette's colours, or
 * with none the system's, as the screen keeps them until a palette is set.
 */
static void show_colours(const SurfaceObject *surface)
{
    DWORD colours[DDRAW_PALETTE_COLOURS];

    if (surface->front != surface || surface->format != DdrawFormatPalette8 ||
        surface->buffer == DIRECTDRAW_NO_BUFFER || surface_lost(surface)) {
        return;
    }
    directdraw_palette_colours(surface->palette, colours);
    directdraw_display_colours(colours);
}

/* The front whose bytes the screen shows, whichever object's: one holds the screen at a time. */
static SurfaceObject *indexed_front;

void directdraw_surface_palette_changed(const PaletteObject *palette)
{
    if (indexed_front != NULL && indexed_front->palette == palette) {
        show_colours(indexed_front);
    }
}

static void hold(SurfaceInterface *held)
{
    held->references++;
    held->surface->references++;
}

/* @p surface's interface of the kind @p held is: a surface got from another is of its kind. */
static SurfaceInterface *same_kind(const SurfaceInterface *held, SurfaceObject *surface)
{
    if (held->vtable == &second_methods) {
        return &surface->second;
    }
    if (held->vtable == &third_methods) {
        return &surface->third;
    }
    return &surface->first;
}

/* A surface's end gives back its pixels, its palette and its video memory. */
static void surface_free(SurfaceObject *surface)
{
    DirectDrawObject *owner = surface->owner;
    SurfaceObject **link = &owner->surfaces;

    while (*link != NULL && *link != surface) {
        link = &(*link)->next;
    }
    if (*link != NULL) {
        *link = surface->next;
    }
    if (owner->primary == surface) {
        owner->primary = NULL;
    }
    if (indexed_front == surface) {
        indexed_front = NULL;
    }
    if (surface->palette != NULL) {
        directdraw_palette_let_go(surface->palette);
    }
    if (surface->clipper != NULL) {
        directdraw_clipper_let_go(surface->clipper);
    }
    if (surface->dc != NULL) {
        directdraw_dc_free(surface->dc);
    }
    video_used -= surface->video_bytes;
    surface->first.vtable = NULL;
    surface->second.vtable = NULL;
    surface->third.vtable = NULL;
    if (surface->pixels != NULL && surface->buffer == DIRECTDRAW_NO_BUFFER) {
        HeapFree(directdraw_heap, 0, surface->pixels);
    }
    HeapFree(directdraw_heap, 0, surface);
}

/*
 * A chain ends with its front, every back buffer with it whatever its
 * count, as DirectX ends a complex surface's parts with their root; a chain
 * in the kernel's buffers gives them back. PROVISIONAL until Q106FULL's rel cases.
 */
static void surface_end(SurfaceObject *surface)
{
    BOOL shown = surface->front == surface && surface->buffer != DIRECTDRAW_NO_BUFFER;
    DirectDrawObject *owner = surface->owner;
    DirectDrawBuffers none;
    SurfaceObject *back;
    SurfaceObject *after;

    if (surface->front == surface) {
        for (back = surface->attached; back != surface; back = after) {
            after = back->attached;
            surface_free(back);
        }
    }
    surface_free(surface);
    if (shown) {
        directdraw_display_buffers(0, &none);
        owner->screen_state = NULL;
    }
}

/*
 * A DirectDraw object's surfaces end with it, held or not, as DirectX
 * before DirectX 7 frees them. PROVISIONAL until Q106SURF's dd-first case.
 */
void directdraw_surfaces_end(DirectDrawObject *owner)
{
    while (owner->surfaces != NULL) {
        SurfaceObject *surface = owner->surfaces;

        surface_end(surface->front != NULL ? surface->front : surface);
    }
}

DWORD directdraw_video_free(DWORD total)
{
    DWORD left;

    EnterCriticalSection(&directdraw_lock);
    left = video_used < total ? total - video_used : 0;
    LeaveCriticalSection(&directdraw_lock);
    return left;
}

/* A new surface of @p owner's, held once; its pixels are zeroed, so it never shows another's. */
static SurfaceObject *surface_new(DirectDrawObject *owner, DWORD caps, ddraw_format_t format,
                                  const DdrawLayout *layout, BOOL with_pixels)
{
    SurfaceObject *surface;

    surface = (SurfaceObject *) HeapAlloc(directdraw_heap, HEAP_ZERO_MEMORY, sizeof(*surface));
    if (surface == NULL) {
        return NULL;
    }
    if (with_pixels) {
        surface->pixels = (BYTE *) HeapAlloc(directdraw_heap, HEAP_ZERO_MEMORY, layout->size);
        if (surface->pixels == NULL) {
            HeapFree(directdraw_heap, 0, surface);
            return NULL;
        }
    }
    surface->buffer = DIRECTDRAW_NO_BUFFER;
    surface->first.vtable = &directdraw_surface_methods;
    surface->first.references = 1;
    surface->first.surface = surface;
    surface->second.vtable = &second_methods;
    surface->second.surface = surface;
    surface->third.vtable = &third_methods;
    surface->third.surface = surface;
    surface->references = 1;
    surface->owner = owner;
    surface->caps = caps;
    surface->format = format;
    surface->layout.width = layout->width;
    surface->layout.height = layout->height;
    surface->layout.bytes_per_pixel = layout->bytes_per_pixel;
    surface->layout.pitch = layout->pitch;
    surface->layout.size = layout->size;
    surface->next = owner->surfaces;
    owner->surfaces = surface;
    return surface;
}

/*
 * The kernel's buffers for a chain of @p count at the screen's mode, the layout
 * theirs, and the screen's word kept; the kernel's answers as DirectDraw's
 * (PROVISIONAL: a screen not held DDERR_SURFACELOST, more buffers than it
 * makes DDERR_OUTOFVIDEOMEMORY).
 */
static HRESULT chain_buffers(DirectDrawObject *owner, DWORD count, DdrawLayout *layout,
                             DirectDrawBuffers *buffers)
{
    DWORD format =
        layout->bytes_per_pixel == 1U ? DIRECTDRAW_DISPLAY_INDEX8 : DIRECTDRAW_DISPLAY_RGB555;

    if (count > DIRECTDRAW_DISPLAY_BUFFERS_MAX) {
        return DDERR_OUTOFVIDEOMEMORY;
    }
    directdraw_zero(buffers, sizeof(*buffers));
    switch (directdraw_display_buffers(count, buffers)) {
    case DIRECTDRAW_DISPLAY_DONE:
        break;
    case DIRECTDRAW_DISPLAY_NOT_OWNER:
        return DDERR_NOEXCLUSIVEMODE;
    case DIRECTDRAW_DISPLAY_NOT_IN_FRONT:
        return DDERR_SURFACELOST;
    case DIRECTDRAW_DISPLAY_NO_MEMORY:
        return DDERR_OUTOFVIDEOMEMORY;
    default:
        return DDERR_UNSUPPORTED;
    }
    if (buffers->format != format || buffers->count != count || buffers->width != layout->width ||
        buffers->height != layout->height ||
        buffers->pitch < layout->width * layout->bytes_per_pixel || buffers->state == 0) {
        directdraw_display_buffers(0, buffers);
        return DDERR_GENERIC;
    }
    layout->pitch = buffers->pitch;
    layout->size = buffers->pitch * buffers->height;
    owner->screen_state = (const volatile DWORD *) buffers->state;
    return DD_OK;
}

/* Whether a full-screen program's surfaces of this format can be the kernel's buffers. */
static BOOL has_buffers(ddraw_format_t format)
{
    return format == DdrawFormatRgb555 || format == DdrawFormatPalette8;
}

/* A buffer of a chain at an 8 or 16-bit mode is the kernel's, of the screen's generation now. */
static void take_buffer(SurfaceObject *surface, const DirectDrawBuffers *buffers, DWORD index)
{
    surface->pixels = (BYTE *) buffers->buffers[index];
    surface->buffer = index;
    surface->generation = *surface->owner->screen_state >> 1;
}

/*
 * A flip chain, its front the screen and each back buffer in video memory,
 * as on a card whose frame buffer is the front; ddraw_chain.c has its caps
 * and its order. Each back buffer is held once by its attachment. At an 8 or
 * 16-bit mode the buffers are the kernel's, which the display server shows from
 * the first flip or the first drawing on the front, the screen keeping what
 * it showed until then, as a card's does (ADR-488); at 32 bits, which it
 * does not show, they are the DLL's own memory. PROVISIONAL until
 * Q106FULL's chain cases.
 */
static HRESULT create_chain(DirectDrawObject *owner, const DdrawMode *screen, DWORD backs,
                            DWORD caps, DWORD video_total, IDirectDrawSurface **out)
{
    ddraw_format_t format = ddraw_format_of_screen(screen->bits);
    DWORD video_free = video_used < video_total ? video_total - video_used : 0;
    BOOL shown = has_buffers(format);
    DirectDrawBuffers buffers;
    DdrawLayout layout;
    SurfaceObject *front;
    SurfaceObject *last;
    SurfaceObject *back;
    DWORD index;
    HRESULT answer;

    if (owner->primary != NULL) {
        return DDERR_PRIMARYSURFACEALREADYEXISTS;
    }
    if (!ddraw_layout_make(screen->width, screen->height, ddraw_format_bytes(format), &layout)) {
        return DDERR_GENERIC;
    }
    if (!ddraw_chain_fits(backs, layout.size, video_free)) {
        return DDERR_OUTOFVIDEOMEMORY;
    }
    if (shown) {
        answer = chain_buffers(owner, backs + 1, &layout, &buffers);
        if (answer != DD_OK) {
            return answer;
        }
    }
    front = surface_new(owner, ddraw_chain_caps(caps, 0), format, &layout, !shown);
    if (front == NULL) {
        if (shown) {
            directdraw_display_buffers(0, &buffers);
            owner->screen_state = NULL;
        }
        return DDERR_OUTOFMEMORY;
    }
    if (shown) {
        take_buffer(front, &buffers, 0);
    }
    front->front = front;
    front->attached = front;
    front->backs = backs;
    last = front;
    for (index = 1; index <= backs; index++) {
        back = surface_new(owner, ddraw_chain_caps(caps, index), format, &layout, !shown);
        if (back == NULL) {
            surface_end(front);
            return DDERR_OUTOFMEMORY;
        }
        if (shown) {
            take_buffer(back, &buffers, index);
        }
        /* The ring stays closed as it grows, so the chain ends whole at any point. */
        back->front = front;
        back->attached = front;
        back->video_bytes = layout.size;
        video_used += layout.size;
        last->attached = back;
        last = back;
    }
    front->gdi_pixels = front->pixels;
    owner->primary = front;
    if (shown && format == DdrawFormatPalette8) {
        indexed_front = front;
        show_colours(front);
    }
    *out = (IDirectDrawSurface *) &front->first;
    return DD_OK;
}

/*
 * The primary of a 256-colour or a 16-bit mode with no back buffer: one of
 * the kernel's buffers, so that a program draws straight on the screen as on a card
 * (Q123KEY).
 */
static HRESULT create_lone_primary(DirectDrawObject *owner, DWORD caps, ddraw_format_t format,
                                   DdrawLayout *layout, IDirectDrawSurface **out)
{
    DirectDrawBuffers buffers;
    SurfaceObject *surface;
    HRESULT answer = chain_buffers(owner, 1, layout, &buffers);

    if (answer != DD_OK) {
        return answer;
    }
    surface = surface_new(owner, caps, format, layout, FALSE);
    if (surface == NULL) {
        directdraw_display_buffers(0, &buffers);
        owner->screen_state = NULL;
        return DDERR_OUTOFMEMORY;
    }
    take_buffer(surface, &buffers, 0);
    surface->front = surface;
    surface->attached = surface;
    surface->gdi_pixels = surface->pixels;
    owner->primary = surface;
    if (format == DdrawFormatPalette8) {
        indexed_front = surface;
        show_colours(surface);
    }
    show_lone_primary(surface);
    *out = (IDirectDrawSurface *) &surface->first;
    return DD_OK;
}

/*
 * The primary surface at the normal level: the screen's size and format,
 * its memory the display's. A primary with back buffers is a flip chain,
 * which needs exclusive mode and its count of back buffers. PROVISIONAL
 * until Q106SURF's prim2, primsz and primbb.
 */
static HRESULT create_primary(DirectDrawObject *owner, const DdrawMode *screen,
                              const DDSURFACEDESC *desc, DWORD caps, DWORD video_total,
                              IDirectDrawSurface **out)
{
    ddraw_format_t format = ddraw_format_of_screen(screen->bits);
    DdrawLayout layout;
    SurfaceObject *surface;

    if ((desc->dwFlags & (DDSD_WIDTH | DDSD_HEIGHT)) != 0) {
        return DDERR_INVALIDPARAMS;
    }
    if ((caps & DDSCAPS_SYSTEMMEMORY) != 0) {
        return DDERR_INVALIDCAPS;
    }
    if ((caps & CAPS_CHAIN) != 0) {
        if ((owner->level & DDSCL_EXCLUSIVE) == 0) {
            return DDERR_NOEXCLUSIVEMODE;
        }
        if ((desc->dwFlags & DDSD_BACKBUFFERCOUNT) == 0 || desc->dwBackBufferCount == 0) {
            return DDERR_INVALIDCAPS;
        }
        return create_chain(owner, screen, desc->dwBackBufferCount, caps, video_total, out);
    }
    if (owner->primary != NULL) {
        return DDERR_PRIMARYSURFACEALREADYEXISTS;
    }
    if (!ddraw_layout_make(screen->width, screen->height, ddraw_format_bytes(format), &layout)) {
        return DDERR_GENERIC;
    }
    caps = (caps & ~CAPS_MEMORY) | DDSCAPS_VISIBLE | DDSCAPS_VIDEOMEMORY;
    if (has_buffers(format) && (owner->level & DDSCL_EXCLUSIVE) != 0) {
        return create_lone_primary(owner, caps, format, &layout, out);
    }
    surface = surface_new(owner, caps, format, &layout, FALSE);
    if (surface == NULL) {
        return DDERR_OUTOFMEMORY;
    }
    owner->primary = surface;
    *out = (IDirectDrawSurface *) &surface->first;
    return DD_OK;
}

/*
 * An offscreen surface, in the screen's format unless the description names
 * another. One that asks for neither memory goes to video memory while it
 * fits there, as DirectX places it on a card, then to system memory.
 * PROVISIONAL until Q106SURF's create cases and its vm640 fill.
 */
static HRESULT create_offscreen(DirectDrawObject *owner, const DdrawMode *screen,
                                const DDSURFACEDESC *desc, DWORD caps, DWORD video_total,
                                IDirectDrawSurface **out)
{
    ddraw_format_t format = ddraw_format_of_screen(screen->bits);
    DWORD memory = caps & CAPS_MEMORY;
    DdrawPixelWords words;
    DdrawLayout layout;
    SurfaceObject *surface;
    BOOL fits;

    if ((desc->dwFlags & (DDSD_WIDTH | DDSD_HEIGHT)) != (DDSD_WIDTH | DDSD_HEIGHT) ||
        desc->dwWidth == 0 || desc->dwHeight == 0) {
        return DDERR_INVALIDPARAMS;
    }
    if ((desc->dwFlags & DDSD_PIXELFORMAT) != 0) {
        words.flags = desc->ddpfPixelFormat.dwFlags;
        words.fourcc = desc->ddpfPixelFormat.dwFourCC;
        words.bits = desc->ddpfPixelFormat.dwRGBBitCount;
        words.red = desc->ddpfPixelFormat.dwRBitMask;
        words.green = desc->ddpfPixelFormat.dwGBitMask;
        words.blue = desc->ddpfPixelFormat.dwBBitMask;
        words.alpha = desc->ddpfPixelFormat.dwRGBAlphaBitMask;
        format = ddraw_format_read(&words);
        if (format == DdrawFormatNone) {
            return DDERR_INVALIDPIXELFORMAT;
        }
    }
    if (!ddraw_layout_make(desc->dwWidth, desc->dwHeight, ddraw_format_bytes(format), &layout)) {
        return DDERR_OUTOFMEMORY;
    }
    fits = layout.size <= video_total && video_used <= video_total - layout.size;
    if (memory != DDSCAPS_SYSTEMMEMORY) {
        if (fits) {
            memory = DDSCAPS_VIDEOMEMORY;
        } else if (memory == DDSCAPS_VIDEOMEMORY) {
            return DDERR_OUTOFVIDEOMEMORY;
        } else {
            memory = DDSCAPS_SYSTEMMEMORY;
        }
    }
    surface = surface_new(owner, (caps & ~CAPS_MEMORY) | memory, format, &layout, TRUE);
    if (surface == NULL) {
        return DDERR_OUTOFMEMORY;
    }
    if (memory == DDSCAPS_VIDEOMEMORY) {
        surface->video_bytes = layout.size;
        video_used += layout.size;
    }
    *out = (IDirectDrawSurface *) &surface->first;
    return DD_OK;
}

/*
 * CreateSurface's checks: the cooperative level first, with the out-pointer
 * left alone, then the description and the out-pointer, which is NULL from
 * then on. The caps are read whether or not DDSD_CAPS says so. PROVISIONAL:
 * not yet held to Q106SURF's create cases.
 */
HRESULT directdraw_surface_create(DirectDrawObject *owner, const DdrawMode *screen,
                                  DWORD video_total, DDSURFACEDESC *desc, IDirectDrawSurface **out,
                                  IUnknown *outer)
{
    static unsigned char said_kind;
    DWORD caps;

    if (owner->level == 0) {
        return DDERR_NOCOOPERATIVELEVELSET;
    }
    if (IsBadReadPtr(desc, sizeof(*desc)) || desc->dwSize != sizeof(*desc) ||
        IsBadWritePtr(out, sizeof(*out))) {
        return DDERR_INVALIDPARAMS;
    }
    *out = NULL;
    if (outer != NULL) {
        return CLASS_E_NOAGGREGATION;
    }
    caps = desc->ddsCaps.dwCaps;
    if ((caps & ~CAPS_KNOWN) != 0 || (caps & CAPS_BUFFERS) != 0 ||
        (caps & CAPS_MEMORY) == CAPS_MEMORY ||
        ((caps & CAPS_CHAIN) != 0 && (caps & CAPS_CHAIN) != CAPS_CHAIN)) {
        return DDERR_INVALIDCAPS;
    }
    if ((caps & CAPS_NOT_BUILT) != 0 ||
        ((caps & CAPS_CHAIN) != 0 && (caps & DDSCAPS_PRIMARYSURFACE) == 0)) {
        dll_stub_said("DDRAW!IDirectDraw::CreateSurface", &said_kind);
        return DDERR_UNSUPPORTED;
    }
    if ((caps & DDSCAPS_PRIMARYSURFACE) != 0) {
        return create_primary(owner, screen, desc, caps, video_total, out);
    }
    return create_offscreen(owner, screen, desc, caps, video_total, out);
}

static void describe_surface(const SurfaceObject *surface, DDSURFACEDESC *desc)
{
    directdraw_zero(desc, sizeof(*desc));
    desc->dwSize = sizeof(*desc);
    desc->dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT;
    desc->dwHeight = surface->layout.height;
    desc->dwWidth = surface->layout.width;
    desc->lPitch = (LONG) surface->layout.pitch;
    directdraw_pixel_format(surface->format, &desc->ddpfPixelFormat);
    desc->ddsCaps.dwCaps = surface->caps;
    if (surface->backs != 0) {
        desc->dwFlags |= DDSD_BACKBUFFERCOUNT;
        desc->dwBackBufferCount = surface->backs;
    }
}

static HRESULT WINAPI surface_query_interface(IDirectDrawSurface *self, REFIID riid, void **ppvObj)
{
    SurfaceInterface *held;
    SurfaceInterface *asked = NULL;
    HRESULT answer = E_NOINTERFACE;

    EnterCriticalSection(&directdraw_lock);
    held = surface_checked(self);
    if (held == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (IsBadWritePtr(ppvObj, sizeof(*ppvObj)) || IsBadReadPtr(riid, sizeof(GUID))) {
        answer = DDERR_INVALIDPARAMS;
    } else {
        *ppvObj = NULL;
        if (directdraw_same_guid(riid, &iid_unknown) || directdraw_same_guid(riid, &iid_surface)) {
            asked = &held->surface->first;
        } else if (directdraw_same_guid(riid, &iid_surface2)) {
            asked = &held->surface->second;
        } else if (directdraw_same_guid(riid, &iid_surface3)) {
            /* Introduced in DirectX 5; not in Windows 95. */
            asked = &held->surface->third;
        }
        if (asked != NULL) {
            hold(asked);
            *ppvObj = asked;
            answer = DD_OK;
        }
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

static ULONG WINAPI surface_add_ref(IDirectDrawSurface *self)
{
    SurfaceInterface *held;
    ULONG count = 0;

    EnterCriticalSection(&directdraw_lock);
    held = surface_checked(self);
    if (held != NULL) {
        hold(held);
        count = (ULONG) held->references;
    }
    LeaveCriticalSection(&directdraw_lock);
    return count;
}

static ULONG WINAPI surface_release(IDirectDrawSurface *self)
{
    SurfaceInterface *held;
    SurfaceObject *surface;
    ULONG count = 0;

    EnterCriticalSection(&directdraw_lock);
    held = surface_checked(self);
    if (held != NULL) {
        surface = held->surface;
        held->references--;
        surface->references--;
        count = (ULONG) held->references;
        /* A back buffer is its chain's, and ends only with the front. */
        if (surface->references == 0 && (surface->front == NULL || surface->front == surface)) {
            surface_end(surface);
        }
    }
    LeaveCriticalSection(&directdraw_lock);
    return count;
}

/*
 * The buffer a chain's buffer is attached to, when it has every cap asked
 * for; nothing else has an attachment. PROVISIONAL until Q106FULL's att
 * cases.
 */
static HRESULT WINAPI surface_get_attached_surface(IDirectDrawSurface *self, DDSCAPS *lpDDSCaps,
                                                   IDirectDrawSurface **lplpDDAttachedSurface)
{
    SurfaceInterface *held;
    SurfaceObject *attached;
    HRESULT answer = DDERR_NOTFOUND;

    EnterCriticalSection(&directdraw_lock);
    held = surface_checked(self);
    if (held == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (IsBadReadPtr(lpDDSCaps, sizeof(*lpDDSCaps)) ||
               IsBadWritePtr(lplpDDAttachedSurface, sizeof(*lplpDDAttachedSurface))) {
        answer = DDERR_INVALIDPARAMS;
    } else {
        attached = held->surface->attached;
        *lplpDDAttachedSurface = NULL;
        if (attached != NULL && attached != held->surface &&
            ddraw_chain_matches(attached->caps, lpDDSCaps->dwCaps)) {
            SurfaceInterface *given = same_kind(held, attached);

            hold(given);
            *lplpDDAttachedSurface = (IDirectDrawSurface *) given;
            answer = DD_OK;
        }
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

/* Nothing is ever busy blitting: each blit is done within its call. */
static HRESULT WINAPI surface_get_blt_status(IDirectDrawSurface *self, DWORD dwFlags)
{
    if (surface_checked(self) == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if (dwFlags != DDGBS_CANBLT && dwFlags != DDGBS_ISBLTDONE) {
        return DDERR_INVALIDPARAMS;
    }
    return DD_OK;
}

static HRESULT WINAPI surface_get_caps(IDirectDrawSurface *self, DDSCAPS *lpDDSCaps)
{
    SurfaceInterface *held = surface_checked(self);

    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(lpDDSCaps, sizeof(*lpDDSCaps))) {
        return DDERR_INVALIDPARAMS;
    }
    lpDDSCaps->dwCaps = held->surface->caps;
    return DD_OK;
}

/* PROVISIONAL until Q106FULL's chain: a surface no chain holds cannot flip. */
/*
 * A flip still to show, until the next vertical blank, is still drawing:
 * both flags ask the same. PROVISIONAL until a probe samples it on a
 * refresh QEMU keeps.
 */
static HRESULT WINAPI surface_get_flip_status(IDirectDrawSurface *self, DWORD dwFlags)
{
    SurfaceInterface *held = surface_checked(self);
    const SurfaceObject *front;
    uint32_t frequency;

    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if (dwFlags != DDGFS_CANFLIP && dwFlags != DDGFS_ISFLIPDONE) {
        return DDERR_INVALIDPARAMS;
    }
    if ((held->surface->caps & DDSCAPS_FLIP) == 0) {
        return DDERR_NOTFLIPPABLE;
    }
    front = held->surface->front;
    if (front != NULL && directdraw_clock(&frequency) < front->shown_at) {
        return DDERR_WASSTILLDRAWING;
    }
    return DD_OK;
}

static HRESULT WINAPI surface_get_pixel_format(IDirectDrawSurface *self,
                                               DDPIXELFORMAT *lpDDPixelFormat)
{
    SurfaceInterface *held = surface_checked(self);

    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(lpDDPixelFormat, sizeof(*lpDDPixelFormat))) {
        return DDERR_INVALIDPARAMS;
    }
    directdraw_pixel_format(held->surface->format, lpDDPixelFormat);
    return DD_OK;
}

/* No pointer to the pixels: DirectX hands one out only within a lock. */
static HRESULT WINAPI surface_get_surface_desc(IDirectDrawSurface *self,
                                               DDSURFACEDESC *lpDDSurfaceDesc)
{
    SurfaceInterface *held = surface_checked(self);

    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(lpDDSurfaceDesc, sizeof(*lpDDSurfaceDesc)) ||
        lpDDSurfaceDesc->dwSize != sizeof(*lpDDSurfaceDesc)) {
        return DDERR_INVALIDPARAMS;
    }
    describe_surface(held->surface, lpDDSurfaceDesc);
    return DD_OK;
}

/* A surface CreateSurface made is initialized already, as every one is. */
static HRESULT WINAPI surface_initialize(IDirectDrawSurface *self, IDirectDraw *lpDD,
                                         DDSURFACEDESC *lpDDSurfaceDesc)
{
    (void) lpDD;
    (void) lpDDSurfaceDesc;
    return surface_checked(self) != NULL ? DDERR_ALREADYINITIALIZED : DDERR_INVALIDOBJECT;
}

/*
 * A chain's buffer is lost when the screen's generation moves or its level is
 * given back (surface_lost), as DirectX 6 answers (Q106LOST, Q106FULL). The
 * DLL's own memory never is, where Windows 95 loses any surface in video
 * memory: PROVISIONAL until a probe holds one across a loss.
 */
static HRESULT WINAPI surface_is_lost(IDirectDrawSurface *self)
{
    SurfaceInterface *held = surface_checked(self);

    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    return surface_lost(held->surface) ? DDERR_SURFACELOST : DD_OK;
}

/*
 * The description's pointer is checked for NULL alone, as the surface's
 * own: no kernel call on the way. A lock of the primary waits for the
 * display seam to hand its memory over (ADR-483).
 */
static HRESULT WINAPI surface_lock(IDirectDrawSurface *self, RECT *lpDestRect,
                                   DDSURFACEDESC *lpDDSurfaceDesc, DWORD dwFlags, HANDLE hEvent)
{
    static unsigned char said_primary;
    SurfaceInterface *held = surface_of(self);
    SurfaceObject *surface;
    DdrawRect part;
    uint32_t offset = 0;
    ddraw_lock_answer_t answer;

    (void) hEvent;
    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if (lpDDSurfaceDesc == NULL || lpDDSurfaceDesc->dwSize != sizeof(*lpDDSurfaceDesc)) {
        return DDERR_INVALIDPARAMS;
    }
    surface = held->surface;
    if (surface_lost(surface)) {
        return DDERR_SURFACELOST;
    }
    if (surface->pixels == NULL) {
        dll_stub_said("DDRAW!IDirectDrawSurface::Lock(primary)", &said_primary);
        return DDERR_UNSUPPORTED;
    }
    if (lpDestRect != NULL) {
        part.left = lpDestRect->left;
        part.top = lpDestRect->top;
        part.right = lpDestRect->right;
        part.bottom = lpDestRect->bottom;
    }
    guard_take(surface);
    answer = ddraw_lock_take(&surface->lock, &surface->layout, lpDestRect != NULL ? &part : NULL,
                             dwFlags, &offset);
    guard_give(surface);
    if (answer == DdrawLockBusy) {
        return DDERR_SURFACEBUSY;
    }
    if (answer != DdrawLockTaken) {
        return DDERR_INVALIDPARAMS;
    }
    surface->locked_whole = lpDestRect == NULL;
    if (lpDestRect != NULL) {
        surface->locked_part = *lpDestRect;
    }
    describe_surface(surface, lpDDSurfaceDesc);
    lpDDSurfaceDesc->dwFlags |= DDSD_LPSURFACE;
    lpDDSurfaceDesc->lpSurface = surface->pixels + offset;
    return DD_OK;
}

/*
 * A lost chain's front given new buffers by the kernel, the back buffers with it,
 * when the screen is the program's again in the chain's mode; their pixels
 * are zero, for the program to draw again.
 */
static HRESULT chain_restore(SurfaceObject *front, const DdrawMode *screen)
{
    const volatile DWORD *state = front->owner->screen_state;
    DirectDrawBuffers buffers;
    DdrawLayout layout = front->layout;
    SurfaceObject *at = front;
    DWORD index = 0;
    HRESULT answer;

    if (state == NULL || (*state & 1U) == 0 || screen->width != layout.width ||
        screen->height != layout.height || ddraw_format_of_screen(screen->bits) != front->format) {
        return DDERR_WRONGMODE;
    }
    answer = chain_buffers(front->owner, front->backs + 1, &layout, &buffers);
    if (answer != DD_OK) {
        return answer;
    }
    do {
        take_buffer(at, &buffers, index++);
        at = at->attached;
    } while (at != front);
    front->gdi_pixels = front->pixels;
    front->shown_at = 0;
    show_colours(front);
    if (is_lone_primary(front)) {
        show_lone_primary(front);
    }
    return DD_OK;
}

/* No palette set answers DDERR_NOPALETTEATTACHED, and NULL goes out (Q122PAL). */
static HRESULT WINAPI surface_get_palette(IDirectDrawSurface *self,
                                          IDirectDrawPalette **lplpDDPalette)
{
    SurfaceInterface *held;
    HRESULT answer = DD_OK;

    EnterCriticalSection(&directdraw_lock);
    held = surface_checked(self);
    if (held == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (IsBadWritePtr(lplpDDPalette, sizeof(*lplpDDPalette))) {
        answer = DDERR_INVALIDPARAMS;
    } else if (held->surface->palette == NULL) {
        *lplpDDPalette = NULL;
        answer = DDERR_NOPALETTEATTACHED;
    } else {
        *lplpDDPalette = directdraw_palette_hold(held->surface->palette);
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

/*
 * The surface holds its palette, once however often it is set, and NULL lets
 * go of it; each surface has its own, a chain's back buffer too (Q122PAL).
 * What is not a surface of bytes, or a palette too small for one, is refused,
 * PROVISIONAL.
 */
static HRESULT WINAPI surface_set_palette(IDirectDrawSurface *self, IDirectDrawPalette *lpDDPalette)
{
    SurfaceInterface *held;
    PaletteObject *palette = NULL;
    PaletteObject *before;
    HRESULT answer = DD_OK;

    EnterCriticalSection(&directdraw_lock);
    held = surface_checked(self);
    if (lpDDPalette != NULL) {
        palette = directdraw_palette_of(lpDDPalette);
    }
    if (held == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (lpDDPalette != NULL && palette == NULL) {
        answer = DDERR_INVALIDPARAMS;
    } else if (surface_lost(held->surface)) {
        answer = DDERR_SURFACELOST;
    } else if (held->surface->format != DdrawFormatPalette8 ||
               (palette != NULL && !directdraw_palette_fits(palette))) {
        answer = DDERR_INVALIDPIXELFORMAT;
    } else if (palette == NULL && held->surface->palette == NULL) {
        answer = DDERR_NOPALETTEATTACHED;
    } else {
        before = held->surface->palette;
        held->surface->palette = palette;
        if (palette != NULL) {
            directdraw_palette_hold(palette);
        }
        if (before != NULL) {
            directdraw_palette_let_go(before);
        }
        show_colours(held->surface);
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

/*
 * A lost chain is restored through its front, as DirectX 6 restores it
 * (Q106LOST, Q106FULL): a back buffer answers DDERR_IMPLICITLYCREATED, and
 * the front DDERR_WRONGMODE until the program has set the chain's mode
 * again, which takes the screen back; the level given back answers
 * DDERR_WRONGMODE too, PROVISIONAL. A surface not lost answers DD_OK. The
 * screen's mode is read before the lock is taken: it asks USER32 and GDI32.
 */
static HRESULT WINAPI surface_restore(IDirectDrawSurface *self)
{
    SurfaceInterface *held = surface_checked(self);
    SurfaceObject *surface;
    DdrawMode screen;
    HRESULT answer;

    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    surface = held->surface;
    if (!surface_lost(surface)) {
        return DD_OK;
    }
    if (surface->front != surface) {
        return DDERR_IMPLICITLYCREATED;
    }
    directdraw_display_mode(&screen);
    EnterCriticalSection(&directdraw_lock);
    answer = chain_restore(surface, &screen);
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

/*
 * DirectX 3's Unlock names the pointer Lock handed out, or NULL for the one
 * lock there is; a pointer that names no lock leaves the surface locked.
 * PROVISIONAL until Q106SURF's unlock cases.
 */
static HRESULT WINAPI surface_unlock(IDirectDrawSurface *self, void *lpSurfaceData)
{
    SurfaceInterface *held = surface_of(self);
    SurfaceObject *surface;
    BYTE *at = (BYTE *) lpSurfaceData;
    BOOL inside;
    ddraw_unlock_answer_t answer;

    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    surface = held->surface;
    if (surface->pixels == NULL || surface->dc_out) {
        return DDERR_NOTLOCKED;
    }
    inside = at >= surface->pixels && at < surface->pixels + surface->layout.size;
    guard_take(surface);
    answer = ddraw_lock_give(&surface->lock, at != NULL, inside,
                             inside ? (uint32_t) (at - surface->pixels) : 0);
    guard_give(surface);
    if (answer != DdrawUnlockDone) {
        return DDERR_NOTLOCKED;
    }
    show(surface, surface->locked_whole ? NULL : &surface->locked_part);
    return DD_OK;
}

/* DirectX 3's Blt flags, and those DDRAW.DLL leaves to a card it does not have. */
#define BLT_ALPHA 0x000001FFUL
#define BLT_DEPTH 0x00F80000UL
#define BLT_EFFECTS                                                                                \
    (BLT_ALPHA | BLT_DEPTH | DDBLT_DDFX | DDBLT_DDROPS | DDBLT_KEYDEST | DDBLT_KEYDESTOVERRIDE |   \
     DDBLT_ROP | DDBLT_ROTATIONANGLE)
#define BLT_KNOWN                                                                                  \
    (BLT_EFFECTS | DDBLT_ASYNC | DDBLT_COLORFILL | DDBLT_KEYSRC | DDBLT_KEYSRCOVERRIDE | DDBLT_WAIT)
#define BLT_WITH_FX                                                                                \
    (DDBLT_COLORFILL | DDBLT_DDFX | DDBLT_DDROPS | DDBLT_KEYDESTOVERRIDE | DDBLT_KEYSRCOVERRIDE |  \
     DDBLT_ROP | DDBLT_ROTATIONANGLE)

/* A program's rectangle, or the whole surface for none; is it a part with a pixel in it. */
static BOOL blt_part(const SurfaceObject *surface, const RECT *rect, DdrawView *view)
{
    DdrawRect part;

    part.left = 0;
    part.top = 0;
    part.right = (int32_t) surface->layout.width;
    part.bottom = (int32_t) surface->layout.height;
    if (rect != NULL) {
        part.left = rect->left;
        part.top = rect->top;
        part.right = rect->right;
        part.bottom = rect->bottom;
    }
    if (!ddraw_layout_rect_inside(&surface->layout, &part)) {
        return FALSE;
    }
    view->pixels = surface->pixels + ddraw_layout_offset(&surface->layout, part.left, part.top);
    view->pitch = surface->layout.pitch;
    view->width = (uint32_t) (part.right - part.left);
    view->height = (uint32_t) (part.bottom - part.top);
    view->bytes_per_pixel = surface->layout.bytes_per_pixel;
    return TRUE;
}

/* A blit holds its surfaces as a lock does, so neither changes hands while it runs. */
static BOOL blt_hold(SurfaceObject *surface)
{
    uint32_t offset;
    ddraw_lock_answer_t answer;

    guard_take(surface);
    answer = ddraw_lock_take(&surface->lock, &surface->layout, NULL, 0, &offset);
    guard_give(surface);
    return answer == DdrawLockTaken;
}

static void blt_let_go(SurfaceObject *surface)
{
    guard_take(surface);
    ddraw_lock_give(&surface->lock, false, false, 0);
    guard_give(surface);
}

/*
 * A stretch within one surface goes through a copy of its source, the one
 * blit here that asks the kernel for memory.
 */
static HRESULT blt_stretch_within(const DdrawView *destination, const DdrawView *source,
                                  const DdrawKey *key)
{
    DdrawView copy;

    copy.width = source->width;
    copy.height = source->height;
    copy.bytes_per_pixel = source->bytes_per_pixel;
    copy.pitch = source->width * source->bytes_per_pixel;
    copy.pixels = (uint8_t *) HeapAlloc(directdraw_heap, 0, copy.pitch * copy.height);
    if (copy.pixels == NULL) {
        return DDERR_OUTOFMEMORY;
    }
    ddraw_blit_copy(&copy, source, NULL);
    ddraw_blit_stretch(destination, &copy, key);
    HeapFree(directdraw_heap, 0, copy.pixels);
    return DD_OK;
}

static HRESULT blt_copy(SurfaceObject *destination, const RECT *destination_rect,
                        SurfaceObject *source, const RECT *source_rect,
                        const DDCOLORKEY *source_key)
{
    DdrawView to;
    DdrawView from;
    DdrawKey key;
    const DdrawKey *keying = NULL;
    HRESULT answer = DD_OK;

    if (!blt_part(destination, destination_rect, &to) || !blt_part(source, source_rect, &from)) {
        return DDERR_INVALIDRECT;
    }
    if (source->format != destination->format) {
        return DDERR_INVALIDPIXELFORMAT;
    }
    if (source_key != NULL) {
        key.mask = ddraw_format_key_mask(source->format);
        key.low = source_key->dwColorSpaceLowValue;
        key.high = source_key->dwColorSpaceHighValue;
        keying = &key;
    }
    if (!blt_hold(destination)) {
        return DDERR_SURFACEBUSY;
    }
    if (source != destination && !blt_hold(source)) {
        blt_let_go(destination);
        return DDERR_SURFACEBUSY;
    }
    if (to.width == from.width && to.height == from.height) {
        ddraw_blit_copy(&to, &from, keying);
    } else if (source == destination) {
        answer = blt_stretch_within(&to, &from, keying);
    } else {
        ddraw_blit_stretch(&to, &from, keying);
    }
    if (source != destination) {
        blt_let_go(source);
    }
    blt_let_go(destination);
    return answer;
}

/* A surface's own key is its pixels' bits alone; GetColorKey answers with all it was given. */
static const DDCOLORKEY *own_key(const SurfaceObject *surface, DDCOLORKEY *key)
{
    DWORD mask = ddraw_format_key_mask(surface->format);

    key->dwColorSpaceLowValue = surface->source_key.dwColorSpaceLowValue & mask;
    key->dwColorSpaceHighValue = surface->source_key.dwColorSpaceHighValue & mask;
    return key;
}

/* Farther than any surface reaches, where a clipped blit's sums still fit their words. */
#define CLIP_REACH 0x00FFFFFF
#define CLIP_SIDE_MAX 0xFFFF

/* A clipped blit's place: a part with a pixel in it, which may lie past the surface's edges. */
static BOOL clipped_place(const SurfaceObject *surface, const RECT *rect, DdrawRect *place)
{
    place->left = rect != NULL ? rect->left : 0;
    place->top = rect != NULL ? rect->top : 0;
    place->right = rect != NULL ? rect->right : (int32_t) surface->layout.width;
    place->bottom = rect != NULL ? rect->bottom : (int32_t) surface->layout.height;
    return place->left >= -CLIP_REACH && place->top >= -CLIP_REACH && place->right <= CLIP_REACH &&
           place->bottom <= CLIP_REACH && place->left < place->right &&
           place->top < place->bottom && place->right - place->left <= CLIP_SIDE_MAX &&
           place->bottom - place->top <= CLIP_SIDE_MAX;
}

/* The pieces of a blit that its clipper lets through, each drawn and shown. */
static void blt_pieces(SurfaceObject *destination, const DdrawRect *place, const RECT *rects,
                       DWORD count, const DdrawView *source, const DdrawKey *key, DWORD colour)
{
    DdrawRect whole = {0, 0, (int32_t) destination->layout.width,
                       (int32_t) destination->layout.height};
    DdrawRect inside;

    if (!ddraw_clip_meet(place, &whole, &inside)) {
        return;
    }
    for (DWORD index = 0; index < count; index++) {
        DdrawRect piece;
        RECT part;
        DdrawView view;

        if (!ddraw_clip_meet(&inside, (const DdrawRect *) &rects[index], &piece)) {
            continue;
        }
        part.left = piece.left;
        part.top = piece.top;
        part.right = piece.right;
        part.bottom = piece.bottom;
        blt_part(destination, &part, &view);
        if (source == NULL) {
            ddraw_blit_fill(&view, colour);
        } else {
            ddraw_clip_copy(&view, (uint32_t) (piece.left - place->left),
                            (uint32_t) (piece.top - place->top),
                            (uint32_t) (place->right - place->left),
                            (uint32_t) (place->bottom - place->top), source, key);
        }
        show(destination, &part);
    }
}

/*
 * A blit onto a surface with a clipper: cut to its rectangles and to the
 * surface, where one without a clipper is refused past an edge (Q123KEY). A
 * copy within one surface goes through a copy of its source, since one piece
 * could write over what the next one reads. The clipper's rectangles are
 * good under the DLL's lock alone.
 */
static HRESULT blt_clipped(SurfaceObject *destination, const RECT *destination_rect,
                           SurfaceObject *source, const RECT *source_rect,
                           const DDCOLORKEY *source_key, DWORD colour)
{
    DdrawView from;
    DdrawView copy;
    DdrawKey key;
    DdrawRect place;
    const RECT *rects;
    DWORD count;
    HRESULT answer;

    if (!clipped_place(destination, destination_rect, &place) ||
        (source != NULL && !blt_part(source, source_rect, &from))) {
        return DDERR_INVALIDRECT;
    }
    if (source != NULL && source->format != destination->format) {
        return DDERR_INVALIDPIXELFORMAT;
    }
    if (source_key != NULL) {
        key.mask = ddraw_format_key_mask(source->format);
        key.low = source_key->dwColorSpaceLowValue;
        key.high = source_key->dwColorSpaceHighValue;
    }
    copy.pixels = NULL;
    if (source == destination) {
        copy = from;
        copy.pitch = from.width * from.bytes_per_pixel;
        copy.pixels = (uint8_t *) HeapAlloc(directdraw_heap, 0, copy.pitch * copy.height);
        if (copy.pixels == NULL) {
            return DDERR_OUTOFMEMORY;
        }
    }
    EnterCriticalSection(&directdraw_lock);
    answer = destination->clipper != NULL
                 ? directdraw_clipper_rects(destination->clipper, &rects, &count)
                 : DDERR_NOCLIPLIST;
    if (answer == DD_OK && !blt_hold(destination)) {
        answer = DDERR_SURFACEBUSY;
    } else if (answer == DD_OK) {
        if (source != NULL && source != destination && !blt_hold(source)) {
            answer = DDERR_SURFACEBUSY;
        } else {
            if (copy.pixels != NULL) {
                ddraw_blit_copy(&copy, &from, NULL);
                from = copy;
            }
            blt_pieces(destination, &place, rects, count, source != NULL ? &from : NULL,
                       source_key != NULL ? &key : NULL, colour);
            if (source != NULL && source != destination) {
                blt_let_go(source);
            }
        }
        blt_let_go(destination);
    }
    LeaveCriticalSection(&directdraw_lock);
    if (copy.pixels != NULL) {
        HeapFree(directdraw_heap, 0, copy.pixels);
    }
    return answer;
}

/*
 * Blt's checks, then a fill or a copy done within the call: a blit is never
 * still drawing. What DDRAW.DLL leaves to a card it does not have says so and
 * fails, as the caps say it would. PROVISIONAL: not yet held to Q106SURF's
 * fill, copy and key cases.
 */
static HRESULT WINAPI surface_blt(IDirectDrawSurface *self, RECT *lpDestRect,
                                  IDirectDrawSurface *lpDDSrcSurface, RECT *lpSrcRect,
                                  DWORD dwFlags, DDBLTFX *lpDDBltFx)
{
    static unsigned char said_effects;
    static unsigned char said_primary;
    SurfaceInterface *held = surface_of(self);
    SurfaceInterface *from;
    SurfaceObject *destination;
    const DDCOLORKEY *key = NULL;
    DDCOLORKEY own;
    DdrawView to;
    HRESULT answer;

    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if ((dwFlags & ~BLT_KNOWN) != 0 ||
        ((dwFlags & DDBLT_KEYSRCOVERRIDE) != 0 && (dwFlags & DDBLT_KEYSRC) != 0) ||
        ((dwFlags & DDBLT_KEYDESTOVERRIDE) != 0 && (dwFlags & DDBLT_KEYDEST) != 0)) {
        return DDERR_INVALIDPARAMS;
    }
    if ((dwFlags & BLT_WITH_FX) != 0 &&
        (lpDDBltFx == NULL || lpDDBltFx->dwSize != sizeof(*lpDDBltFx))) {
        return DDERR_INVALIDPARAMS;
    }
    if ((dwFlags & BLT_EFFECTS) != 0) {
        dll_stub_said("DDRAW!IDirectDrawSurface::Blt(effects)", &said_effects);
        return DDERR_UNSUPPORTED;
    }
    destination = held->surface;
    if (surface_lost(destination)) {
        return DDERR_SURFACELOST;
    }
    if ((dwFlags & DDBLT_COLORFILL) != 0) {
        if (destination->clipper != NULL && destination->pixels != NULL) {
            return blt_clipped(destination, lpDestRect, NULL, NULL, NULL, lpDDBltFx->dwFillColor);
        }
        if (!blt_part(destination, lpDestRect, &to)) {
            return DDERR_INVALIDRECT;
        }
        if (destination->pixels == NULL) {
            dll_stub_said("DDRAW!IDirectDrawSurface::Blt(primary)", &said_primary);
            return DDERR_UNSUPPORTED;
        }
        if (!blt_hold(destination)) {
            return DDERR_SURFACEBUSY;
        }
        ddraw_blit_fill(&to, lpDDBltFx->dwFillColor);
        blt_let_go(destination);
        show(destination, lpDestRect);
        return DD_OK;
    }
    if (lpDDSrcSurface == NULL) {
        return DDERR_INVALIDPARAMS;
    }
    from = surface_of(lpDDSrcSurface);
    if (from == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if ((dwFlags & DDBLT_KEYSRCOVERRIDE) != 0) {
        key = &lpDDBltFx->ddckSrcColorkey;
    } else if ((dwFlags & DDBLT_KEYSRC) != 0) {
        if (!from->surface->source_keyed) {
            return DDERR_INVALIDPARAMS;
        }
        key = own_key(from->surface, &own);
    }
    if (surface_lost(from->surface)) {
        return DDERR_SURFACELOST;
    }
    if (destination->pixels == NULL || from->surface->pixels == NULL) {
        dll_stub_said("DDRAW!IDirectDrawSurface::Blt(primary)", &said_primary);
        return DDERR_UNSUPPORTED;
    }
    if (destination->clipper != NULL) {
        return blt_clipped(destination, lpDestRect, from->surface, lpSrcRect, key, 0);
    }
    answer = blt_copy(destination, lpDestRect, from->surface, lpSrcRect, key);
    if (answer == DD_OK) {
        show(destination, lpDestRect);
    }
    return answer;
}

#define BLTFAST_KNOWN (DDBLTFAST_SRCCOLORKEY | DDBLTFAST_DESTCOLORKEY | DDBLTFAST_WAIT)

/*
 * A copy of the source's size to a place, as DirectX 3 does it (Q123KEY): a
 * part past an edge is refused, not cut. A NULL source faults on Windows 95;
 * here it is refused.
 */
static HRESULT WINAPI surface_blt_fast(IDirectDrawSurface *self, DWORD dwX, DWORD dwY,
                                       IDirectDrawSurface *lpDDSrcSurface, RECT *lpSrcRect,
                                       DWORD dwTrans)
{
    static unsigned char said_primary;
    SurfaceInterface *held = surface_of(self);
    SurfaceInterface *from = surface_of(lpDDSrcSurface);
    SurfaceObject *destination;
    DdrawView part;
    DDCOLORKEY key;
    RECT place;
    HRESULT answer;

    if (held == NULL || from == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    /* No surface has a destination key, so a blit that asks for one is refused. */
    if ((dwTrans & ~BLTFAST_KNOWN) != 0 || (dwTrans & DDBLTFAST_DESTCOLORKEY) != 0 ||
        ((dwTrans & DDBLTFAST_SRCCOLORKEY) != 0 && !from->surface->source_keyed)) {
        return DDERR_INVALIDPARAMS;
    }
    destination = held->surface;
    if (surface_lost(destination) || surface_lost(from->surface)) {
        return DDERR_SURFACELOST;
    }
    if (destination->pixels == NULL || from->surface->pixels == NULL) {
        dll_stub_said("DDRAW!IDirectDrawSurface::BltFast(primary)", &said_primary);
        return DDERR_UNSUPPORTED;
    }
    /* DirectX 3 has no clipped BltFast (Q123KEY). */
    if (destination->clipper != NULL) {
        return DDERR_UNSUPPORTED;
    }
    /* A place past the surface is refused before it is a signed number. */
    if (!blt_part(from->surface, lpSrcRect, &part) || dwX > destination->layout.width ||
        dwY > destination->layout.height) {
        return DDERR_INVALIDRECT;
    }
    place.left = (LONG) dwX;
    place.top = (LONG) dwY;
    place.right = place.left + (LONG) part.width;
    place.bottom = place.top + (LONG) part.height;
    answer = blt_copy(destination, &place, from->surface, lpSrcRect,
                      (dwTrans & DDBLTFAST_SRCCOLORKEY) != 0 ? own_key(from->surface, &key) : NULL);
    if (answer == DD_OK) {
        show(destination, &place);
    }
    return answer;
}

#define CKEY_KNOWN                                                                                 \
    (DDCKEY_COLORSPACE | DDCKEY_DESTBLT | DDCKEY_DESTOVERLAY | DDCKEY_SRCBLT | DDCKEY_SRCOVERLAY)

/* PROVISIONAL: a flag no key has, or none at all, is refused as SetColorKey refuses none. */
static HRESULT WINAPI surface_get_color_key(IDirectDrawSurface *self, DWORD dwFlags,
                                            DDCOLORKEY *lpDDColorKey)
{
    SurfaceInterface *held = surface_of(self);
    HRESULT answer = DDERR_NOCOLORKEY;

    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if (lpDDColorKey == NULL || dwFlags == 0 || (dwFlags & ~CKEY_KNOWN) != 0) {
        return DDERR_INVALIDPARAMS;
    }
    EnterCriticalSection(&directdraw_lock);
    if (dwFlags == DDCKEY_SRCBLT && held->surface->source_keyed) {
        *lpDDColorKey = held->surface->source_key;
        answer = DD_OK;
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

/*
 * A source key is one colour: Windows 95's emulation takes the low value for
 * the high one too, whatever the range, and keeps the bits no pixel has
 * (Q123KEY). Every other key wants a card.
 */
static HRESULT WINAPI surface_set_color_key(IDirectDrawSurface *self, DWORD dwFlags,
                                            DDCOLORKEY *lpDDColorKey)
{
    SurfaceInterface *held = surface_of(self);

    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if (dwFlags == 0 || (dwFlags & ~CKEY_KNOWN) != 0) {
        return DDERR_INVALIDPARAMS;
    }
    if (dwFlags != DDCKEY_SRCBLT) {
        return DDERR_NOCOLORKEYHW;
    }
    EnterCriticalSection(&directdraw_lock);
    held->surface->source_keyed = lpDDColorKey != NULL;
    if (lpDDColorKey != NULL) {
        held->surface->source_key.dwColorSpaceLowValue = lpDDColorKey->dwColorSpaceLowValue;
        held->surface->source_key.dwColorSpaceHighValue = lpDDColorKey->dwColorSpaceLowValue;
    }
    LeaveCriticalSection(&directdraw_lock);
    return DD_OK;
}

/* No clipper set answers DDERR_NOCLIPPERATTACHED, and NULL goes out (Q123KEY). */
static HRESULT WINAPI surface_get_clipper(IDirectDrawSurface *self,
                                          IDirectDrawClipper **lplpDDClipper)
{
    SurfaceInterface *held;
    HRESULT answer = DD_OK;

    EnterCriticalSection(&directdraw_lock);
    held = surface_checked(self);
    if (held == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (IsBadWritePtr(lplpDDClipper, sizeof(*lplpDDClipper))) {
        answer = DDERR_INVALIDPARAMS;
    } else if (held->surface->clipper == NULL) {
        *lplpDDClipper = NULL;
        answer = DDERR_NOCLIPPERATTACHED;
    } else {
        *lplpDDClipper = directdraw_clipper_hold(held->surface->clipper);
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

/* The surface holds its clipper once, and NULL lets go of it, as of a palette (Q123KEY). */
static HRESULT WINAPI surface_set_clipper(IDirectDrawSurface *self, IDirectDrawClipper *lpDDClipper)
{
    SurfaceInterface *held;
    ClipperObject *clipper = NULL;
    ClipperObject *before;
    HRESULT answer = DD_OK;

    EnterCriticalSection(&directdraw_lock);
    held = surface_checked(self);
    if (lpDDClipper != NULL) {
        clipper = directdraw_clipper_of(lpDDClipper);
    }
    if (held == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (lpDDClipper != NULL && clipper == NULL) {
        answer = DDERR_INVALIDPARAMS;
    } else if (clipper == NULL && held->surface->clipper == NULL) {
        answer = DDERR_NOCLIPPERATTACHED;
    } else {
        before = held->surface->clipper;
        held->surface->clipper = clipper;
        if (clipper != NULL) {
            directdraw_clipper_hold(clipper);
        }
        if (before != NULL) {
            directdraw_clipper_let_go(before);
        }
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

/*
 * A DC over the surface, which is locked while a program has it: one at a
 * time, with the surface's colours, or the primary's when it has no palette
 * (Q124DC). DirectX 6 refuses the primary's; DirectX 3 does not.
 */
static HRESULT WINAPI surface_get_dc(IDirectDrawSurface *self, HDC *lphDC)
{
    static unsigned char said_primary;
    SurfaceInterface *held = surface_of(self);
    DWORD colours[DDRAW_PALETTE_COLOURS];
    const SurfaceObject *coloured;
    SurfaceObject *surface;

    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(lphDC, sizeof(*lphDC))) {
        return DDERR_INVALIDPARAMS;
    }
    surface = held->surface;
    if (surface_lost(surface)) {
        return DDERR_SURFACELOST;
    }
    if (surface->pixels == NULL) {
        dll_stub_said("DDRAW!IDirectDrawSurface::GetDC(primary)", &said_primary);
        return DDERR_UNSUPPORTED;
    }
    if (!blt_hold(surface)) {
        return surface->dc_out ? DDERR_DCALREADYCREATED : DDERR_SURFACEBUSY;
    }
    if (surface->dc == NULL) {
        surface->dc = directdraw_dc_make(surface->format, &surface->layout);
    }
    if (surface->dc == NULL) {
        blt_let_go(surface);
        return DDERR_OUTOFMEMORY;
    }
    if (surface->format == DdrawFormatPalette8) {
        EnterCriticalSection(&directdraw_lock);
        coloured = surface->palette == NULL && surface->owner->primary != NULL
                       ? surface->owner->primary
                       : surface;
        directdraw_palette_colours(coloured->palette, colours);
        LeaveCriticalSection(&directdraw_lock);
    }
    *lphDC = directdraw_dc_open(surface->dc, surface->pixels, &surface->layout, colours);
    surface->dc_out = TRUE;
    return DD_OK;
}

/*
 * What was drawn, put in the surface and shown. Any DC a program names gives
 * the surface's back, another's or the screen's too, as in Windows 95 (Q124DC).
 */
static HRESULT WINAPI surface_release_dc(IDirectDrawSurface *self, HDC hDC)
{
    SurfaceInterface *held = surface_of(self);
    SurfaceObject *surface;
    BOOL lost;

    (void) hDC;
    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    surface = held->surface;
    if (!surface->dc_out) {
        return DDERR_NODC;
    }
    lost = surface_lost(surface);
    directdraw_dc_close(surface->dc, lost ? NULL : surface->pixels, &surface->layout);
    surface->dc_out = FALSE;
    blt_let_go(surface);
    if (!lost) {
        show(surface, NULL);
    }
    return DD_OK;
}

#define SURFACE(field, function) DIRECTDRAW_ENTRY(IDirectDrawSurfaceVtbl, field, function)

/* A chain no longer than this flips; a longer one cannot be made at any mode we list. */
#define FLIP_RING_MAX 16U

/*
 * The chain's memory moved along it, or between its front and @p wanted, as
 * ddraw_chain_flipped orders it; refused while any buffer is locked
 * (DDERR_SURFACEBUSY) or when @p wanted is not one of its back buffers
 * (DDERR_INVALIDPARAMS), both PROVISIONAL. Under the DLL's lock.
 */
static HRESULT chain_move(SurfaceObject *front, const SurfaceObject *wanted)
{
    SurfaceObject *ring[FLIP_RING_MAX];
    BYTE *memory[FLIP_RING_MAX];
    DWORD buffers[FLIP_RING_MAX];
    SurfaceObject *at = front;
    uint32_t count = 0;
    uint32_t target = 0;

    do {
        if (count == FLIP_RING_MAX) {
            return DDERR_UNSUPPORTED;
        }
        if (at->lock.locked) {
            return DDERR_SURFACEBUSY;
        }
        if (wanted != NULL && at == wanted && at != front) {
            target = count;
        }
        ring[count] = at;
        memory[count] = at->pixels;
        buffers[count] = at->buffer;
        count++;
        at = at->attached;
    } while (at != front);
    if (wanted != NULL && target == 0) {
        return DDERR_INVALIDPARAMS;
    }
    for (uint32_t index = 0; index < count; index++) {
        uint32_t from = ddraw_chain_flipped(count, index, target);

        ring[index]->pixels = memory[from];
        ring[index]->buffer = buffers[from];
    }
    return DD_OK;
}

/* The chain's surface whose memory GDI treats as the screen: the first front buffer's. */
static SurfaceObject *gdi_surface_of(SurfaceObject *primary)
{
    SurfaceObject *at = primary;

    if (primary->front != primary) {
        return primary;
    }
    do {
        if (at->pixels == primary->gdi_pixels) {
            return at;
        }
        at = at->attached;
    } while (at != primary);
    return primary;
}

/*
 * GetGDISurface (ADR-490): a chain's first front buffer, wherever flips have
 * moved its memory, as DirectX hands it out, or the primary at the normal
 * level; with no primary DDERR_NOTFOUND, as DirectX 3 answers (Q106DDRW).
 */
HRESULT directdraw_gdi_surface(DirectDrawObject *owner, IDirectDrawSurface **out)
{
    SurfaceObject *surface;

    if (owner->primary == NULL) {
        return DDERR_NOTFOUND;
    }
    surface = gdi_surface_of(owner->primary);
    hold(&surface->first);
    *out = (IDirectDrawSurface *) &surface->first;
    return DD_OK;
}

/*
 * FlipToGDISurface's part in the chain (ADR-490): the first front buffer's
 * memory made the front's again; with no primary DDERR_NOTFOUND (Q106DDRW);
 * a lost chain DDERR_SURFACELOST. A primary with no chain has nothing to move.
 */
HRESULT directdraw_flip_to_gdi(DirectDrawObject *owner, BOOL *shown)
{
    SurfaceObject *primary = owner->primary;
    SurfaceObject *gdi;
    HRESULT answer = DD_OK;

    *shown = FALSE;
    if (primary == NULL) {
        return DDERR_NOTFOUND;
    }
    if (primary->front != primary || is_lone_primary(primary)) {
        return DD_OK;
    }
    if (surface_lost(primary)) {
        return DDERR_SURFACELOST;
    }
    gdi = gdi_surface_of(primary);
    if (gdi != primary) {
        answer = chain_move(primary, gdi);
    }
    *shown = answer == DD_OK && primary->buffer != DIRECTDRAW_NO_BUFFER;
    return answer;
}

/*
 * A flip moves the chain's memory along it, or to a target, the front taking
 * the next buffer's, as DirectX 6 does (Q106FULL; ddraw_chain_flipped), and
 * shows the front's new buffer through the kernel. It is done at the next vertical
 * blank (ADR-486): a flip before that waits for it with DDFLIP_WAIT and
 * answers DDERR_WASSTILLDRAWING without, as DirectX 6 does. Only a chain's
 * front flips (DDERR_NOTFLIPPABLE, Q106FULL); a flag but DDFLIP_WAIT, a
 * target not among its back buffers, and a buffer locked are refused,
 * PROVISIONAL. A chain at 32 bits, which it does not show, moves its memory
 * and says so once.
 */
static HRESULT WINAPI surface_flip(IDirectDrawSurface *self,
                                   IDirectDrawSurface *lpDDSurfaceTargetOverride, DWORD dwFlags)
{
    static unsigned char said_unshown;
    SurfaceInterface *held = surface_checked(self);
    SurfaceInterface *wanted = NULL;
    SurfaceObject *front;
    uint32_t frequency;
    HRESULT answer;

    if (held == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if ((dwFlags & ~DDFLIP_WAIT) != 0) {
        return DDERR_INVALIDPARAMS;
    }
    front = held->surface;
    if (front->front != front || is_lone_primary(front)) {
        return DDERR_NOTFLIPPABLE;
    }
    if (lpDDSurfaceTargetOverride != NULL) {
        wanted = surface_checked(lpDDSurfaceTargetOverride);
        if (wanted == NULL) {
            return DDERR_INVALIDOBJECT;
        }
    }
    if (surface_lost(front)) {
        return DDERR_SURFACELOST;
    }
    if (directdraw_clock(&frequency) < front->shown_at) {
        if ((dwFlags & DDFLIP_WAIT) == 0) {
            return DDERR_WASSTILLDRAWING;
        }
        directdraw_wait_until(front->shown_at);
    }
    EnterCriticalSection(&directdraw_lock);
    answer = chain_move(front, wanted != NULL ? wanted->surface : NULL);
    LeaveCriticalSection(&directdraw_lock);
    if (answer != DD_OK) {
        return answer;
    }
    if (front->buffer != DIRECTDRAW_NO_BUFFER) {
        directdraw_display_present(front->buffer, NULL);
    } else {
        dll_stub_said("DDRAW!IDirectDrawSurface::Flip(a 32-bit screen)", &said_unshown);
    }
    front->shown_at = directdraw_next_blank(front->layout.height);
    return DD_OK;
}

/*
 * PROVISIONAL: the object's first interface, whichever one made the surface.
 */
static HRESULT WINAPI surface_get_dd_interface(IDirectDrawSurface2 *self, void **lplpDD)
{
    SurfaceInterface *held;
    HRESULT answer = DD_OK;

    EnterCriticalSection(&directdraw_lock);
    held = surface_checked(self);
    if (held == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (IsBadWritePtr(lplpDD, sizeof(*lplpDD))) {
        answer = DDERR_INVALIDPARAMS;
    } else {
        *lplpDD = directdraw_object_hold(held->surface->owner);
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

/* Memory never leaves the machine's here, so a lock of its pages only counts. PROVISIONAL. */
static HRESULT WINAPI surface_page_lock(IDirectDrawSurface2 *self, DWORD dwFlags)
{
    SurfaceInterface *held;
    HRESULT answer = DD_OK;

    EnterCriticalSection(&directdraw_lock);
    held = surface_checked(self);
    if (held == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (dwFlags != 0) {
        answer = DDERR_INVALIDPARAMS;
    } else {
        held->surface->page_locks++;
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

static HRESULT WINAPI surface_page_unlock(IDirectDrawSurface2 *self, DWORD dwFlags)
{
    SurfaceInterface *held;
    HRESULT answer = DD_OK;

    EnterCriticalSection(&directdraw_lock);
    held = surface_checked(self);
    if (held == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (dwFlags != 0) {
        answer = DDERR_INVALIDPARAMS;
    } else if (held->surface->page_locks == 0) {
        answer = DDERR_NOTPAGELOCKED;
    } else {
        held->surface->page_locks--;
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

/* The first interface's methods, which every later one has too, in the same places. */
#define SURFACE_METHODS(X)                                                                         \
    X(QueryInterface, surface_query_interface)                                                     \
    X(AddRef, surface_add_ref)                                                                     \
    X(Release, surface_release)                                                                    \
    X(AddAttachedSurface, directdraw_stub_IDirectDrawSurface_AddAttachedSurface)                   \
    X(AddOverlayDirtyRect, directdraw_stub_IDirectDrawSurface_AddOverlayDirtyRect)                 \
    X(Blt, surface_blt)                                                                            \
    X(BltBatch, directdraw_stub_IDirectDrawSurface_BltBatch)                                       \
    X(BltFast, surface_blt_fast)                                                                   \
    X(DeleteAttachedSurface, directdraw_stub_IDirectDrawSurface_DeleteAttachedSurface)             \
    X(EnumAttachedSurfaces, directdraw_stub_IDirectDrawSurface_EnumAttachedSurfaces)               \
    X(EnumOverlayZOrders, directdraw_stub_IDirectDrawSurface_EnumOverlayZOrders)                   \
    X(Flip, surface_flip)                                                                          \
    X(GetAttachedSurface, surface_get_attached_surface)                                            \
    X(GetBltStatus, surface_get_blt_status)                                                        \
    X(GetCaps, surface_get_caps)                                                                   \
    X(GetClipper, surface_get_clipper)                                                             \
    X(GetColorKey, surface_get_color_key)                                                          \
    X(GetDC, surface_get_dc)                                                                       \
    X(GetFlipStatus, surface_get_flip_status)                                                      \
    X(GetOverlayPosition, directdraw_stub_IDirectDrawSurface_GetOverlayPosition)                   \
    X(GetPalette, surface_get_palette)                                                             \
    X(GetPixelFormat, surface_get_pixel_format)                                                    \
    X(GetSurfaceDesc, surface_get_surface_desc)                                                    \
    X(Initialize, surface_initialize)                                                              \
    X(IsLost, surface_is_lost)                                                                     \
    X(Lock, surface_lock)                                                                          \
    X(ReleaseDC, surface_release_dc)                                                               \
    X(Restore, surface_restore)                                                                    \
    X(SetClipper, surface_set_clipper)                                                             \
    X(SetColorKey, surface_set_color_key)                                                          \
    X(SetOverlayPosition, directdraw_stub_IDirectDrawSurface_SetOverlayPosition)                   \
    X(SetPalette, surface_set_palette)                                                             \
    X(Unlock, surface_unlock)                                                                      \
    X(UpdateOverlay, directdraw_stub_IDirectDrawSurface_UpdateOverlay)                             \
    X(UpdateOverlayDisplay, directdraw_stub_IDirectDrawSurface_UpdateOverlayDisplay)               \
    X(UpdateOverlayZOrder, directdraw_stub_IDirectDrawSurface_UpdateOverlayZOrder)

#define SURFACE_ENTRY(field, function) SURFACE(field, function),

const IDirectDrawSurfaceVtbl directdraw_surface_methods = {SURFACE_METHODS(SURFACE_ENTRY)};

static const IDirectDrawSurface2Vtbl second_methods = {
    .first = {SURFACE_METHODS(SURFACE_ENTRY)},
    .GetDDInterface = surface_get_dd_interface,
    .PageLock = surface_page_lock,
    .PageUnlock = surface_page_unlock,
};

/* Introduced in DirectX 5; not in Windows 95. */
static const IDirectDrawSurface3Vtbl third_methods = {
    .second = {.first = {SURFACE_METHODS(SURFACE_ENTRY)},
               .GetDDInterface = surface_get_dd_interface,
               .PageLock = surface_page_lock,
               .PageUnlock = surface_page_unlock},
    DIRECTDRAW_ENTRY(IDirectDrawSurface3Vtbl, SetSurfaceDesc,
                     directdraw_stub_IDirectDrawSurface3_SetSurfaceDesc),
};
