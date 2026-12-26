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
 * IDirectDrawPalette, as DirectX 3 answers it (Q122PAL). A palette is an
 * object of its own, held by the program and by every surface it is set on.
 * The screen shows the front surface's: it follows the surface, not the
 * memory a flip moves, and a change of its entries shows at once.
 */

#include "directdraw.h"

static const GUID iid_unknown = DDRAW_IID_IUNKNOWN;
static const GUID iid_palette = DDRAW_IID_IDIRECTDRAWPALETTE;

struct PaletteObject
{
    const IDirectDrawPaletteVtbl *vtable;
    LONG references;
    DWORD caps;
    DWORD size;
    DdrawPaletteEntry entries[DDRAW_PALETTE_COLOURS];
};

static const IDirectDrawPaletteVtbl palette_methods;

PaletteObject *directdraw_palette_of(void *self)
{
    PaletteObject *palette = (PaletteObject *) self;

    if (self == NULL || IsBadWritePtr(self, sizeof(*palette)) ||
        palette->vtable != &palette_methods) {
        return NULL;
    }
    return palette;
}

IDirectDrawPalette *directdraw_palette_hold(PaletteObject *palette)
{
    palette->references++;
    return (IDirectDrawPalette *) palette;
}

LONG directdraw_palette_let_go(PaletteObject *palette)
{
    LONG left = --palette->references;

    if (left == 0) {
        palette->vtable = NULL;
        HeapFree(directdraw_heap, 0, palette);
    }
    return left;
}

BOOL directdraw_palette_fits(const PaletteObject *palette)
{
    return palette->size == DDRAW_PALETTE_COLOURS;
}

void directdraw_palette_colours(const PaletteObject *palette, DWORD *colours)
{
    for (DWORD index = 0; index < DDRAW_PALETTE_COLOURS; index++) {
        colours[index] = ddraw_palette_xrgb(palette != NULL ? palette->entries[index]
                                                            : ddraw_palette_system(index));
    }
}

static void copy_entries(DdrawPaletteEntry *to, const DdrawPaletteEntry *from, DWORD count)
{
    for (DWORD index = 0; index < count; index++) {
        to[index].red = from[index].red;
        to[index].green = from[index].green;
        to[index].blue = from[index].blue;
        to[index].flags = from[index].flags;
    }
}

/*
 * The flags first, the out-pointer NULL when they are refused. A palette made
 * from no table is made all the same (Q122PAL); its entries are 0,
 * PROVISIONAL.
 */
HRESULT directdraw_palette_create(DWORD flags, const PALETTEENTRY *table, IDirectDrawPalette **out,
                                  IUnknown *outer)
{
    DWORD size = ddraw_palette_size(flags);
    PaletteObject *palette;

    if (IsBadWritePtr(out, sizeof(*out))) {
        return DDERR_INVALIDPARAMS;
    }
    *out = NULL;
    if (outer != NULL) {
        return CLASS_E_NOAGGREGATION;
    }
    if (size == 0 || (table != NULL && IsBadReadPtr(table, size * sizeof(*table)))) {
        return DDERR_INVALIDPARAMS;
    }
    palette = (PaletteObject *) HeapAlloc(directdraw_heap, HEAP_ZERO_MEMORY, sizeof(*palette));
    if (palette == NULL) {
        return DDERR_OUTOFMEMORY;
    }
    palette->vtable = &palette_methods;
    palette->references = 1;
    palette->caps = ddraw_palette_caps(flags);
    palette->size = size;
    if (table != NULL) {
        copy_entries(palette->entries, (const DdrawPaletteEntry *) table, size);
    }
    ddraw_palette_keep_ends(palette->caps, palette->entries);
    *out = (IDirectDrawPalette *) palette;
    return DD_OK;
}

static HRESULT WINAPI palette_query_interface(IDirectDrawPalette *self, REFIID riid, void **ppvObj)
{
    PaletteObject *palette;
    HRESULT answer = E_NOINTERFACE;

    EnterCriticalSection(&directdraw_lock);
    palette = directdraw_palette_of(self);
    if (palette == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (IsBadWritePtr(ppvObj, sizeof(*ppvObj)) || IsBadReadPtr(riid, sizeof(GUID))) {
        answer = DDERR_INVALIDPARAMS;
    } else {
        *ppvObj = NULL;
        if (directdraw_same_guid(riid, &iid_unknown) || directdraw_same_guid(riid, &iid_palette)) {
            *ppvObj = directdraw_palette_hold(palette);
            answer = DD_OK;
        }
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

static ULONG WINAPI palette_add_ref(IDirectDrawPalette *self)
{
    PaletteObject *palette;
    ULONG count = 0;

    EnterCriticalSection(&directdraw_lock);
    palette = directdraw_palette_of(self);
    if (palette != NULL) {
        directdraw_palette_hold(palette);
        count = (ULONG) palette->references;
    }
    LeaveCriticalSection(&directdraw_lock);
    return count;
}

/*
 * Windows 95 puts the system's colours on the screen when a palette the
 * front once had is freed, even with another set on it since; ours keeps the
 * front's own, as nothing asks for the other.
 */
static ULONG WINAPI palette_release(IDirectDrawPalette *self)
{
    PaletteObject *palette;
    ULONG count = 0;

    EnterCriticalSection(&directdraw_lock);
    palette = directdraw_palette_of(self);
    if (palette != NULL) {
        count = (ULONG) directdraw_palette_let_go(palette);
    }
    LeaveCriticalSection(&directdraw_lock);
    return count;
}

static HRESULT WINAPI palette_get_caps(IDirectDrawPalette *self, DWORD *lpdwCaps)
{
    PaletteObject *palette = directdraw_palette_of(self);

    if (palette == NULL) {
        return DDERR_INVALIDOBJECT;
    }
    if (IsBadWritePtr(lpdwCaps, sizeof(*lpdwCaps))) {
        return DDERR_INVALIDPARAMS;
    }
    *lpdwCaps = palette->caps;
    return DD_OK;
}

static HRESULT WINAPI palette_get_entries(IDirectDrawPalette *self, DWORD dwFlags, DWORD dwBase,
                                          DWORD dwNumEntries, PALETTEENTRY *lpEntries)
{
    PaletteObject *palette;
    HRESULT answer = DD_OK;

    EnterCriticalSection(&directdraw_lock);
    palette = directdraw_palette_of(self);
    if (palette == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (dwFlags != 0 || !ddraw_palette_range(palette->size, dwBase, dwNumEntries) ||
               IsBadWritePtr(lpEntries, dwNumEntries * sizeof(*lpEntries))) {
        answer = DDERR_INVALIDPARAMS;
    } else {
        copy_entries((DdrawPaletteEntry *) lpEntries, palette->entries + dwBase, dwNumEntries);
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

/* A palette CreatePalette made is initialized already, as every one is. */
static HRESULT WINAPI palette_initialize(IDirectDrawPalette *self, IDirectDraw *lpDD, DWORD dwFlags,
                                         PALETTEENTRY *lpDDColorTable)
{
    (void) lpDD;
    (void) dwFlags;
    (void) lpDDColorTable;
    return directdraw_palette_of(self) != NULL ? DDERR_ALREADYINITIALIZED : DDERR_INVALIDOBJECT;
}

static HRESULT WINAPI palette_set_entries(IDirectDrawPalette *self, DWORD dwFlags,
                                          DWORD dwStartingEntry, DWORD dwCount,
                                          PALETTEENTRY *lpEntries)
{
    PaletteObject *palette;
    HRESULT answer = DD_OK;

    EnterCriticalSection(&directdraw_lock);
    palette = directdraw_palette_of(self);
    if (palette == NULL) {
        answer = DDERR_INVALIDOBJECT;
    } else if (dwFlags != 0 || !ddraw_palette_range(palette->size, dwStartingEntry, dwCount) ||
               IsBadReadPtr(lpEntries, dwCount * sizeof(*lpEntries))) {
        answer = DDERR_INVALIDPARAMS;
    } else {
        copy_entries(palette->entries + dwStartingEntry, (const DdrawPaletteEntry *) lpEntries,
                     dwCount);
        ddraw_palette_keep_ends(palette->caps, palette->entries);
        directdraw_surface_palette_changed(palette);
    }
    LeaveCriticalSection(&directdraw_lock);
    return answer;
}

#define PALETTE(field, function) DIRECTDRAW_ENTRY(IDirectDrawPaletteVtbl, field, function)

static const IDirectDrawPaletteVtbl palette_methods = {
    PALETTE(QueryInterface, palette_query_interface),
    PALETTE(AddRef, palette_add_ref),
    PALETTE(Release, palette_release),
    PALETTE(GetCaps, palette_get_caps),
    PALETTE(GetEntries, palette_get_entries),
    PALETTE(Initialize, palette_initialize),
    PALETTE(SetEntries, palette_set_entries),
};
