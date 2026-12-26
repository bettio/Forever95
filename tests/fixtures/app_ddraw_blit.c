/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.blit: Blt in our DDRAW.DLL (ADR-482): fills in each format, copies
 * between surfaces and within one, stretches, source keys, and the blits it
 * refuses with nothing written, each surface read back through a lock.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);

#define SIDE 16
#define WAIT DDBLT_WAIT

typedef enum
{
    Indexed,
    Rgb565,
    Rgb24,
    Rgb32
} pixel_kind_t;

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

static void zero(void *at, unsigned long count)
{
    unsigned char *byte = (unsigned char *) at;

    while (count-- > 0) {
        *byte++ = 0;
    }
}

static unsigned long bytes_of(pixel_kind_t kind)
{
    switch (kind) {
    case Indexed:
        return 1;
    case Rgb565:
        return 2;
    case Rgb24:
        return 3;
    default:
        return 4;
    }
}

/* A surface in system memory of a kind, its pixels zero. */
static IDirectDrawSurface *make(IDirectDraw *dd, pixel_kind_t kind, DWORD width, DWORD height)
{
    IDirectDrawSurface *surface = NULL;
    DDSURFACEDESC desc;
    HRESULT answer;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    desc.dwWidth = width;
    desc.dwHeight = height;
    desc.ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT);
    desc.ddpfPixelFormat.dwFlags = DDPF_RGB;
    if (kind == Indexed) {
        desc.ddpfPixelFormat.dwFlags = DDPF_PALETTEINDEXED8 | DDPF_RGB;
        desc.ddpfPixelFormat.dwRGBBitCount = 8;
    } else if (kind == Rgb565) {
        desc.ddpfPixelFormat.dwRGBBitCount = 16;
        desc.ddpfPixelFormat.dwRBitMask = 0xF800;
        desc.ddpfPixelFormat.dwGBitMask = 0x07E0;
        desc.ddpfPixelFormat.dwBBitMask = 0x001F;
    } else {
        desc.ddpfPixelFormat.dwRGBBitCount = kind == Rgb24 ? 24 : 32;
        desc.ddpfPixelFormat.dwRBitMask = 0xFF0000;
        desc.ddpfPixelFormat.dwGBitMask = 0x00FF00;
        desc.ddpfPixelFormat.dwBBitMask = 0x0000FF;
    }
    BALANCED(answer = dd->lpVtbl->CreateSurface(dd, &desc, &surface, NULL));
    return answer == DD_OK ? surface : NULL;
}

static void release(IDirectDrawSurface *surface)
{
    if (surface != NULL) {
        BALANCED(surface->lpVtbl->Release(surface));
    }
}

/* A locked surface's pixels, as Lock hands them out. */
typedef struct Pixels
{
    BYTE *first;
    LONG pitch;
    unsigned long bytes;
} Pixels;

static int open_pixels(IDirectDrawSurface *surface, pixel_kind_t kind, Pixels *pixels)
{
    DDSURFACEDESC desc;
    HRESULT answer;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    BALANCED(answer = surface->lpVtbl->Lock(surface, NULL, &desc, DDLOCK_WAIT, NULL));
    pixels->first = (BYTE *) desc.lpSurface;
    pixels->pitch = desc.lPitch;
    pixels->bytes = bytes_of(kind);
    return answer == DD_OK;
}

static void close_pixels(IDirectDrawSurface *surface)
{
    BALANCED(surface->lpVtbl->Unlock(surface, NULL));
}

static DWORD pixel_at(const Pixels *pixels, LONG x, LONG y)
{
    const BYTE *at = pixels->first + y * pixels->pitch + x * (LONG) pixels->bytes;
    DWORD value = 0;
    unsigned long index;

    for (index = 0; index < pixels->bytes; index++) {
        value |= (DWORD) at[index] << (8 * index);
    }
    return value;
}

static void set_pixel(const Pixels *pixels, LONG x, LONG y, DWORD value)
{
    BYTE *at = pixels->first + y * pixels->pitch + x * (LONG) pixels->bytes;
    unsigned long index;

    for (index = 0; index < pixels->bytes; index++) {
        at[index] = (BYTE) (value >> (8 * index));
    }
}

/* Each pixel names its place, in as many bits as the kind has. */
static DWORD place(pixel_kind_t kind, LONG x, LONG y)
{
    DWORD value = ((DWORD) y << 8) | (DWORD) x;

    if (kind == Indexed) {
        return (DWORD) (y * SIDE + x) & 0xFF;
    }
    return kind == Rgb565 ? value : value | 0x00330000UL;
}

static int paint(IDirectDrawSurface *surface, pixel_kind_t kind, LONG width, LONG height)
{
    Pixels pixels;
    LONG x;
    LONG y;

    if (!open_pixels(surface, kind, &pixels)) {
        return 0;
    }
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            set_pixel(&pixels, x, y, place(kind, x, y));
        }
    }
    close_pixels(surface);
    return 1;
}

static HRESULT blt(IDirectDrawSurface *to, RECT *to_rect, IDirectDrawSurface *from,
                   RECT *from_rect, DWORD flags, DDBLTFX *fx)
{
    HRESULT answer;

    BALANCED(answer = to->lpVtbl->Blt(to, to_rect, from, from_rect, flags, fx));
    return answer;
}

static RECT *rect_of(RECT *rect, LONG left, LONG top, LONG right, LONG bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
    return rect;
}

static void fx_fill(DDBLTFX *fx, DWORD colour)
{
    zero(fx, sizeof(*fx));
    fx->dwSize = sizeof(*fx);
    fx->dwFillColor = colour;
}

static void fx_key(DDBLTFX *fx, DWORD low, DWORD high)
{
    zero(fx, sizeof(*fx));
    fx->dwSize = sizeof(*fx);
    fx->ddckSrcColorkey.dwColorSpaceLowValue = low;
    fx->ddckSrcColorkey.dwColorSpaceHighValue = high;
}

/* Every pixel of a part one colour and every other another, the rows' padding untouched. */
static int filled_as(IDirectDrawSurface *surface, pixel_kind_t kind, LONG width, LONG height,
                     const RECT *part, DWORD inside, DWORD outside)
{
    Pixels pixels;
    LONG x;
    LONG y;
    int fine = 1;

    if (!open_pixels(surface, kind, &pixels)) {
        return 0;
    }
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            int in = x >= part->left && x < part->right && y >= part->top && y < part->bottom;

            fine = fine && pixel_at(&pixels, x, y) == (in ? inside : outside);
        }
        for (x = width * (LONG) pixels.bytes; x < pixels.pitch; x++) {
            fine = fine && pixels.first[y * pixels.pitch + x] == 0;
        }
    }
    close_pixels(surface);
    return fine;
}

static int fills(IDirectDraw *dd)
{
    IDirectDrawSurface *wide = make(dd, Rgb32, SIDE, SIDE);
    IDirectDrawSurface *high = make(dd, Rgb565, 3, 4);
    IDirectDrawSurface *index = make(dd, Indexed, 5, 2);
    IDirectDrawSurface *true_colour = make(dd, Rgb24, 3, 2);
    DDBLTFX fx;
    RECT all;
    RECT part;
    int fine;

    rect_of(&all, 0, 0, SIDE, SIDE);
    fx_fill(&fx, 0x12345678UL);
    fine = wide != NULL && high != NULL && index != NULL && true_colour != NULL &&
           blt(wide, NULL, NULL, NULL, DDBLT_COLORFILL | WAIT, &fx) == DD_OK &&
           filled_as(wide, Rgb32, SIDE, SIDE, &all, 0x12345678UL, 0);
    fx_fill(&fx, 0x00ABCDEFUL);
    fine = fine && blt(wide, rect_of(&part, 2, 3, 5, 7), NULL, NULL, DDBLT_COLORFILL, &fx) == DD_OK &&
           filled_as(wide, Rgb32, SIDE, SIDE, &part, 0x00ABCDEFUL, 0x12345678UL);

    /* A source beside a fill is not read. */
    fx_fill(&fx, 0x00FEDCBAUL);
    fine = fine && blt(wide, NULL, high, NULL, DDBLT_COLORFILL | WAIT, &fx) == DD_OK &&
           filled_as(wide, Rgb32, SIDE, SIDE, &all, 0x00FEDCBAUL, 0);

    fx_fill(&fx, 0xDEADBEEFUL);
    fine = fine && blt(high, NULL, NULL, NULL, DDBLT_COLORFILL | WAIT, &fx) == DD_OK &&
           filled_as(high, Rgb565, 3, 4, rect_of(&part, 0, 0, 3, 4), 0xBEEF, 0);
    fx_fill(&fx, 0x123456EFUL);
    fine = fine && blt(index, NULL, NULL, NULL, DDBLT_COLORFILL | WAIT, &fx) == DD_OK &&
           filled_as(index, Indexed, 5, 2, rect_of(&part, 0, 0, 5, 2), 0xEF, 0);
    fx_fill(&fx, 0xFF123456UL);
    fine = fine && blt(true_colour, NULL, NULL, NULL, DDBLT_COLORFILL | WAIT, &fx) == DD_OK &&
           filled_as(true_colour, Rgb24, 3, 2, rect_of(&part, 0, 0, 3, 2), 0x123456, 0);
    release(wide);
    release(high);
    release(index);
    release(true_colour);
    return fine;
}

static int fill_refusals(IDirectDraw *dd)
{
    IDirectDrawSurface *surface = make(dd, Rgb32, SIDE, SIDE);
    DDBLTFX fx;
    RECT all;
    RECT part;
    int fine;

    rect_of(&all, 0, 0, SIDE, SIDE);
    fx_fill(&fx, 0x00112233UL);
    fine = surface != NULL && blt(surface, NULL, NULL, NULL, DDBLT_COLORFILL | WAIT, &fx) == DD_OK;
    fx_fill(&fx, 0x00445566UL);
    fine = fine && blt(surface, NULL, NULL, NULL, DDBLT_COLORFILL | WAIT, NULL) == DDERR_INVALIDPARAMS;
    fx.dwSize = 0;
    fine = fine && blt(surface, NULL, NULL, NULL, DDBLT_COLORFILL | WAIT, &fx) == DDERR_INVALIDPARAMS;
    fx.dwSize = sizeof(fx) + 1;
    fine = fine && blt(surface, NULL, NULL, NULL, DDBLT_COLORFILL | WAIT, &fx) == DDERR_INVALIDPARAMS;
    fx.dwSize = sizeof(fx);
    fine = fine &&
           blt(surface, rect_of(&part, 3, 3, 3, 5), NULL, NULL, DDBLT_COLORFILL, &fx) ==
               DDERR_INVALIDRECT &&
           blt(surface, rect_of(&part, 5, 2, 3, 4), NULL, NULL, DDBLT_COLORFILL, &fx) ==
               DDERR_INVALIDRECT &&
           blt(surface, rect_of(&part, -1, 0, 4, 4), NULL, NULL, DDBLT_COLORFILL, &fx) ==
               DDERR_INVALIDRECT &&
           blt(surface, rect_of(&part, 0, 0, SIDE + 1, SIDE), NULL, NULL, DDBLT_COLORFILL, &fx) ==
               DDERR_INVALIDRECT &&
           blt(surface, NULL, NULL, NULL, DDBLT_DEPTHFILL | WAIT, &fx) == DDERR_INVALIDPARAMS;
    fine = fine && filled_as(surface, Rgb32, SIDE, SIDE, &all, 0x00112233UL, 0);
    release(surface);
    return fine;
}

/* A part of @p to that holds @p from's pixels moved by (dx, dy), the rest as painted. */
static int moved_as(IDirectDrawSurface *to, pixel_kind_t kind, LONG width, LONG height,
                    const RECT *part, LONG dx, LONG dy, DWORD outside_mark)
{
    Pixels pixels;
    LONG x;
    LONG y;
    int fine = 1;

    if (!open_pixels(to, kind, &pixels)) {
        return 0;
    }
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            int in = x >= part->left && x < part->right && y >= part->top && y < part->bottom;
            DWORD expected = in ? place(kind, x - dx, y - dy) : outside_mark;

            if (outside_mark == 0xFFFFFFFFUL && !in) {
                expected = place(kind, x, y);
            }
            fine = fine && pixel_at(&pixels, x, y) == expected;
        }
    }
    close_pixels(to);
    return fine;
}

#define AS_PAINTED 0xFFFFFFFFUL

static int copies(IDirectDraw *dd)
{
    IDirectDrawSurface *from = make(dd, Rgb32, SIDE, SIDE);
    IDirectDrawSurface *to = make(dd, Rgb32, SIDE, SIDE);
    IDirectDrawSurface *from16 = make(dd, Rgb565, SIDE, SIDE);
    IDirectDrawSurface *to16 = make(dd, Rgb565, SIDE, SIDE);
    IDirectDrawSurface *from8 = make(dd, Indexed, SIDE, SIDE);
    IDirectDrawSurface *to8 = make(dd, Indexed, SIDE, SIDE);
    DDBLTFX unread;
    RECT all;
    RECT to_part;
    RECT from_part;
    int fine;

    rect_of(&all, 0, 0, SIDE, SIDE);
    fine = from != NULL && to != NULL && from16 != NULL && to16 != NULL && from8 != NULL &&
           to8 != NULL && paint(from, Rgb32, SIDE, SIDE) && paint(from16, Rgb565, SIDE, SIDE) &&
           paint(from8, Indexed, SIDE, SIDE);
    fine = fine && blt(to, NULL, from, NULL, WAIT, NULL) == DD_OK &&
           moved_as(to, Rgb32, SIDE, SIDE, &all, 0, 0, 0);
    fine = fine && blt(to16, NULL, from16, NULL, WAIT, NULL) == DD_OK &&
           moved_as(to16, Rgb565, SIDE, SIDE, &all, 0, 0, 0);
    fine = fine && blt(to8, NULL, from8, NULL, 0, NULL) == DD_OK &&
           moved_as(to8, Indexed, SIDE, SIDE, &all, 0, 0, 0);

    /* A part to a part, and a DDBLTFX no flag asks for is not read. */
    zero(&unread, sizeof(unread));
    release(to);
    to = make(dd, Rgb32, SIDE, SIDE);
    fine = fine && to != NULL &&
           blt(to, rect_of(&to_part, 8, 9, 12, 12), from, rect_of(&from_part, 1, 2, 5, 5), WAIT,
               &unread) == DD_OK &&
           moved_as(to, Rgb32, SIDE, SIDE, &to_part, 7, 7, 0);
    release(from);
    release(to);
    release(from16);
    release(to16);
    release(from8);
    release(to8);
    return fine;
}

/* A move within one surface, each pixel read before it was written over. */
static int moved_within(IDirectDraw *dd, pixel_kind_t kind, LONG dx, LONG dy)
{
    IDirectDrawSurface *surface = make(dd, kind, SIDE, SIDE);
    RECT to_part;
    RECT from_part;
    LONG left = dx > 0 ? 0 : -dx;
    LONG top = dy > 0 ? 0 : -dy;
    int fine;

    rect_of(&from_part, left, top, SIDE - (dx > 0 ? dx : 0), SIDE - (dy > 0 ? dy : 0));
    rect_of(&to_part, from_part.left + dx, from_part.top + dy, from_part.right + dx,
            from_part.bottom + dy);
    fine = surface != NULL && paint(surface, kind, SIDE, SIDE) &&
           blt(surface, &to_part, surface, &from_part, WAIT, NULL) == DD_OK &&
           moved_as(surface, kind, SIDE, SIDE, &to_part, dx, dy, AS_PAINTED);
    release(surface);
    return fine;
}

static int overlaps(IDirectDraw *dd)
{
    return moved_within(dd, Rgb32, 1, 0) && moved_within(dd, Rgb32, -1, 0) &&
           moved_within(dd, Rgb32, 0, 1) && moved_within(dd, Rgb32, 0, -1) &&
           moved_within(dd, Rgb565, 3, 2) && moved_within(dd, Rgb24, -2, 3) &&
           moved_within(dd, Indexed, 5, -1);
}

/* Each pixel of @p to the source pixel its place scales to, the nearest at or before it. */
static int stretched_as(IDirectDrawSurface *to, LONG width, LONG height, LONG from_width,
                        LONG from_height)
{
    Pixels pixels;
    LONG x;
    LONG y;
    int fine = 1;

    if (!open_pixels(to, Rgb32, &pixels)) {
        return 0;
    }
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            fine = fine && pixel_at(&pixels, x, y) ==
                               place(Rgb32, x * from_width / width, y * from_height / height);
        }
    }
    close_pixels(to);
    return fine;
}

static int stretches(IDirectDraw *dd)
{
    IDirectDrawSurface *from = make(dd, Rgb32, SIDE, SIDE);
    IDirectDrawSurface *twice = make(dd, Rgb32, 2 * SIDE, 2 * SIDE);
    IDirectDrawSurface *half = make(dd, Rgb32, SIDE / 2, SIDE / 2);
    IDirectDrawSurface *half_again = make(dd, Rgb32, 24, 24);
    IDirectDrawSurface *within = make(dd, Rgb32, SIDE, SIDE);
    RECT quarter;
    int fine;

    fine = from != NULL && twice != NULL && half != NULL && half_again != NULL &&
           within != NULL && paint(from, Rgb32, SIDE, SIDE) &&
           paint(within, Rgb32, SIDE, SIDE);
    fine = fine && blt(twice, NULL, from, NULL, WAIT, NULL) == DD_OK &&
           stretched_as(twice, 2 * SIDE, 2 * SIDE, SIDE, SIDE);
    fine = fine && blt(half, NULL, from, NULL, WAIT, NULL) == DD_OK &&
           stretched_as(half, SIDE / 2, SIDE / 2, SIDE, SIDE);
    fine = fine && blt(half_again, NULL, from, NULL, WAIT, NULL) == DD_OK &&
           stretched_as(half_again, 24, 24, SIDE, SIDE);

    /* A quarter of a surface stretched over the whole of it. */
    fine = fine && blt(within, NULL, within, rect_of(&quarter, 0, 0, SIDE / 2, SIDE / 2), WAIT,
                       NULL) == DD_OK &&
           stretched_as(within, SIDE, SIDE, SIDE / 2, SIDE / 2);
    release(from);
    release(twice);
    release(half);
    release(half_again);
    release(within);
    return fine;
}

/* A keyed copy: the pixels the key takes keep @p under, the others come from the source. */
static int keyed_as(IDirectDrawSurface *to, pixel_kind_t kind, DWORD low, DWORD high, DWORD mask,
                    DWORD under)
{
    Pixels pixels;
    LONG x;
    LONG y;
    int fine = 1;

    if (!open_pixels(to, kind, &pixels)) {
        return 0;
    }
    for (y = 0; y < SIDE; y++) {
        for (x = 0; x < SIDE; x++) {
            DWORD source = place(kind, x, y);
            int left_out = (source & mask) >= low && (source & mask) <= high;

            fine = fine && pixel_at(&pixels, x, y) == (left_out ? under : source);
        }
    }
    close_pixels(to);
    return fine;
}

static int keyed_copy(IDirectDraw *dd, pixel_kind_t kind, DWORD low, DWORD high, DWORD mask)
{
    IDirectDrawSurface *from = make(dd, kind, SIDE, SIDE);
    IDirectDrawSurface *to = make(dd, kind, SIDE, SIDE);
    DDBLTFX fx;
    DWORD under = kind == Indexed ? 0xEE : 0x5555;
    int fine;

    fx_fill(&fx, under);
    fine = from != NULL && to != NULL && paint(from, kind, SIDE, SIDE) &&
           blt(to, NULL, NULL, NULL, DDBLT_COLORFILL | WAIT, &fx) == DD_OK;
    fx_key(&fx, low, high);
    fine = fine && blt(to, NULL, from, NULL, DDBLT_KEYSRCOVERRIDE | WAIT, &fx) == DD_OK &&
           keyed_as(to, kind, low, high, mask, under);
    release(from);
    release(to);
    return fine;
}

static int keys(IDirectDraw *dd)
{
    IDirectDrawSurface *from = make(dd, Rgb32, 2, 2);
    IDirectDrawSurface *to = make(dd, Rgb32, 4, 4);
    Pixels pixels;
    DDBLTFX fx;
    int fine;

    fine = keyed_copy(dd, Rgb565, 0x0305, 0x0305, 0xFFFF) &&
           keyed_copy(dd, Rgb565, 0x0200, 0x02FF, 0xFFFF) &&
           keyed_copy(dd, Indexed, 0x11, 0x11, 0xFF) &&
           keyed_copy(dd, Rgb24, 0x330000, 0x330107, 0xFFFFFF) &&
           keyed_copy(dd, Rgb565, 0x10305, 0x10305, 0xFFFF);

    /* 32 bits' top byte is no colour's, and a stretch keys each pixel it takes. */
    fine = fine && from != NULL && to != NULL && open_pixels(from, Rgb32, &pixels);
    if (fine) {
        set_pixel(&pixels, 0, 0, 0xFF00FF00UL);
        set_pixel(&pixels, 1, 0, 0x00000001UL);
        set_pixel(&pixels, 0, 1, 0x00000002UL);
        set_pixel(&pixels, 1, 1, 0x0000FF00UL);
        close_pixels(from);
    }
    fx_fill(&fx, 0x00777777UL);
    fine = fine && blt(to, NULL, NULL, NULL, DDBLT_COLORFILL | WAIT, &fx) == DD_OK;
    fx_key(&fx, 0x0000FF00UL, 0x0000FF00UL);
    fine = fine && blt(to, NULL, from, NULL, DDBLT_KEYSRCOVERRIDE | WAIT, &fx) == DD_OK &&
           open_pixels(to, Rgb32, &pixels);
    if (fine) {
        fine = pixel_at(&pixels, 0, 0) == 0x00777777UL && pixel_at(&pixels, 1, 1) == 0x00777777UL &&
               pixel_at(&pixels, 2, 0) == 1 && pixel_at(&pixels, 3, 1) == 1 &&
               pixel_at(&pixels, 0, 2) == 2 && pixel_at(&pixels, 1, 3) == 2 &&
               pixel_at(&pixels, 2, 2) == 0x00777777UL && pixel_at(&pixels, 3, 3) == 0x00777777UL;
        close_pixels(to);
    }
    release(from);
    release(to);
    return fine;
}

static HRESULT set_key(IDirectDrawSurface *surface, DWORD flags, DWORD low, DWORD high)
{
    DDCOLORKEY key;
    HRESULT answer;

    key.dwColorSpaceLowValue = low;
    key.dwColorSpaceHighValue = high;
    BALANCED(answer = surface->lpVtbl->SetColorKey(surface, flags, &key));
    return answer;
}

/* The surface answers with one colour, both of the key's values. */
static int key_is(IDirectDrawSurface *surface, DWORD colour)
{
    DDCOLORKEY key;
    HRESULT answer;

    key.dwColorSpaceLowValue = 0x51225122UL;
    key.dwColorSpaceHighValue = 0x51225122UL;
    BALANCED(answer = surface->lpVtbl->GetColorKey(surface, DDCKEY_SRCBLT, &key));
    return answer == DD_OK && key.dwColorSpaceLowValue == colour &&
           key.dwColorSpaceHighValue == colour;
}

static int no_key(IDirectDrawSurface *surface, DWORD flags)
{
    DDCOLORKEY key;
    HRESULT answer;

    key.dwColorSpaceLowValue = 0x51225122UL;
    key.dwColorSpaceHighValue = 0x51225122UL;
    BALANCED(answer = surface->lpVtbl->GetColorKey(surface, flags, &key));
    return answer == DDERR_NOCOLORKEY && key.dwColorSpaceLowValue == 0x51225122UL &&
           key.dwColorSpaceHighValue == 0x51225122UL;
}

static int fill_all(IDirectDrawSurface *surface, DWORD colour)
{
    DDBLTFX fx;

    fx_fill(&fx, colour);
    return blt(surface, NULL, NULL, NULL, DDBLT_COLORFILL | WAIT, &fx) == DD_OK;
}

/* A surface's own key, as Windows 95 keeps one and a blit uses it only when asked (Q123KEY). */
static int own_key(IDirectDraw *dd)
{
    IDirectDrawSurface *from = make(dd, Indexed, SIDE, SIDE);
    IDirectDrawSurface *to = make(dd, Indexed, SIDE, SIDE);
    RECT all;
    HRESULT removed;
    int fine;

    rect_of(&all, 0, 0, SIDE, SIDE);
    fine = from != NULL && to != NULL && paint(from, Indexed, SIDE, SIDE) &&
           no_key(from, DDCKEY_SRCBLT) && set_key(from, DDCKEY_SRCBLT, 5, 5) == DD_OK &&
           key_is(from, 5) && fill_all(to, 0xEE) &&
           blt(to, NULL, from, NULL, DDBLT_KEYSRC | WAIT, NULL) == DD_OK &&
           keyed_as(to, Indexed, 5, 5, 0xFF, 0xEE) && fill_all(to, 0xEE) &&
           blt(to, NULL, from, NULL, WAIT, NULL) == DD_OK &&
           moved_as(to, Indexed, SIDE, SIDE, &all, 0, 0, 0);

    /* The low value stands for both, and the bits no pixel has are kept, not compared. */
    fine = fine && set_key(from, DDCKEY_SRCBLT, 2, 0x20) == DD_OK && key_is(from, 2) &&
           set_key(from, DDCKEY_SRCBLT, 9, 3) == DD_OK && key_is(from, 9) &&
           set_key(from, DDCKEY_SRCBLT, 0x12345607UL, 0x12345607UL) == DD_OK &&
           key_is(from, 0x12345607UL) && fill_all(to, 0xEE) &&
           blt(to, NULL, from, NULL, DDBLT_KEYSRC | WAIT, NULL) == DD_OK &&
           keyed_as(to, Indexed, 7, 7, 0xFF, 0xEE);
    fine = fine && set_key(from, 0, 1, 1) == DDERR_INVALIDPARAMS &&
           set_key(from, DDCKEY_DESTBLT, 1, 1) == DDERR_NOCOLORKEYHW &&
           set_key(from, DDCKEY_SRCBLT | DDCKEY_COLORSPACE, 1, 4) == DDERR_NOCOLORKEYHW &&
           key_is(from, 0x12345607UL) && no_key(from, DDCKEY_DESTBLT);
    if (fine) {
        BALANCED(removed = from->lpVtbl->SetColorKey(from, DDCKEY_SRCBLT, NULL));
        fine = removed == DD_OK && no_key(from, DDCKEY_SRCBLT) &&
               blt(to, NULL, from, NULL, DDBLT_KEYSRC | WAIT, NULL) == DDERR_INVALIDPARAMS;
    }
    release(from);
    release(to);
    return fine;
}

static HRESULT fast(IDirectDrawSurface *to, DWORD x, DWORD y, IDirectDrawSurface *from,
                    RECT *part, DWORD flags)
{
    HRESULT answer;

    BALANCED(answer = to->lpVtbl->BltFast(to, x, y, from, part, flags));
    return answer;
}

/* BltFast copies whole or not at all: past an edge it is refused, where nothing is drawn. */
static int fast_copies(IDirectDraw *dd)
{
    IDirectDrawSurface *from = make(dd, Indexed, SIDE, SIDE);
    IDirectDrawSurface *to = make(dd, Indexed, SIDE, SIDE);
    RECT all;
    RECT part;
    RECT place_of;
    int fine;

    rect_of(&all, 0, 0, SIDE, SIDE);
    rect_of(&part, 4, 1, 12, 3);
    fine = from != NULL && to != NULL && paint(from, Indexed, SIDE, SIDE) &&
           fast(to, 0, 0, from, NULL, DDBLTFAST_WAIT) == DD_OK &&
           moved_as(to, Indexed, SIDE, SIDE, &all, 0, 0, 0) && fill_all(to, 0xEE) &&
           fast(to, 8, 14, from, &part, 0) == DD_OK &&
           moved_as(to, Indexed, SIDE, SIDE, rect_of(&place_of, 8, 14, 16, 16), 4, 13, 0xEE);
    fine = fine && fill_all(to, 0xEE) &&
           fast(to, 0, 0, from, NULL, DDBLTFAST_SRCCOLORKEY) == DDERR_INVALIDPARAMS &&
           set_key(from, DDCKEY_SRCBLT, 0x15, 0x15) == DD_OK &&
           fast(to, 0, 0, from, NULL, DDBLTFAST_DESTCOLORKEY) == DDERR_INVALIDPARAMS &&
           fast(to, 0, 0, from, NULL, 0x100) == DDERR_INVALIDPARAMS &&
           fast(to, 9, 0, from, &part, DDBLTFAST_WAIT) == DDERR_INVALIDRECT &&
           fast(to, 0, 15, from, &part, DDBLTFAST_WAIT) == DDERR_INVALIDRECT &&
           fast(to, 0xFFFFFFFCUL, 0, from, &part, DDBLTFAST_WAIT) == DDERR_INVALIDRECT &&
           fast(to, 0, 0, from, rect_of(&place_of, 4, 4, 4, 8), 0) == DDERR_INVALIDRECT &&
           fast(to, 0, 0, from, rect_of(&place_of, 9, 9, 17, 12), 0) == DDERR_INVALIDRECT &&
           fast(to, 0, 0, NULL, NULL, 0) == DDERR_INVALIDOBJECT &&
           filled_as(to, Indexed, SIDE, SIDE, &all, 0xEE, 0);
    fine = fine && fast(to, 0, 0, from, NULL, DDBLTFAST_SRCCOLORKEY | DDBLTFAST_WAIT) == DD_OK &&
           keyed_as(to, Indexed, 0x15, 0x15, 0xFF, 0xEE) &&
           fast(to, 0, 0, from, NULL, DDBLTFAST_NOCOLORKEY) == DD_OK &&
           moved_as(to, Indexed, SIDE, SIDE, &all, 0, 0, 0);
    /* Within one surface, each pixel is read before it is written over. */
    fine = fine && fast(from, 5, 2, from, &part, DDBLTFAST_WAIT) == DD_OK &&
           moved_as(from, Indexed, SIDE, SIDE, rect_of(&place_of, 5, 2, 13, 4), 1, 1, AS_PAINTED);
    release(from);
    release(to);
    return fine;
}

static int refusals(IDirectDraw *dd)
{
    IDirectDrawSurface *from = make(dd, Rgb32, SIDE, SIDE);
    IDirectDrawSurface *to = make(dd, Rgb32, SIDE, SIDE);
    IDirectDrawSurface *other = make(dd, Rgb565, SIDE, SIDE);
    DDBLTFX fx;
    RECT all;
    RECT part;
    RECT good;
    HRESULT nobody;
    int fine;

    rect_of(&all, 0, 0, SIDE, SIDE);
    fx_fill(&fx, 0x00ABCDEFUL);
    fine = from != NULL && to != NULL && other != NULL && paint(from, Rgb32, SIDE, SIDE) &&
           blt(to, NULL, NULL, NULL, DDBLT_COLORFILL | WAIT, &fx) == DD_OK;
    fx_key(&fx, 0, 0);
    rect_of(&good, 0, 0, 4, 4);
    fine = fine && blt(to, NULL, NULL, NULL, WAIT, NULL) == DDERR_INVALIDPARAMS &&
           blt(to, NULL, (IDirectDrawSurface *) dd, NULL, WAIT, NULL) == DDERR_INVALIDOBJECT &&
           blt(to, NULL, other, NULL, WAIT, NULL) == DDERR_INVALIDPIXELFORMAT &&
           blt(to, NULL, from, rect_of(&part, 0, 0, SIDE + 1, 4), WAIT, NULL) ==
               DDERR_INVALIDRECT &&
           blt(to, rect_of(&part, 13, 0, 17, 4), from, &good, WAIT, NULL) == DDERR_INVALIDRECT &&
           blt(to, &good, from, rect_of(&part, 2, 2, 2, 4), WAIT, NULL) == DDERR_INVALIDRECT &&
           blt(to, rect_of(&part, 4, 4, 0, 0), from, &good, WAIT, NULL) == DDERR_INVALIDRECT &&
           blt(to, NULL, from, NULL, DDBLT_KEYSRC | WAIT, NULL) == DDERR_INVALIDPARAMS &&
           blt(to, NULL, from, NULL, DDBLT_KEYSRC | DDBLT_KEYSRCOVERRIDE | WAIT, &fx) ==
               DDERR_INVALIDPARAMS &&
           blt(to, NULL, from, NULL, DDBLT_KEYSRCOVERRIDE | WAIT, NULL) == DDERR_INVALIDPARAMS &&
           blt(to, NULL, from, NULL, DDBLT_KEYDEST | DDBLT_KEYDESTOVERRIDE | WAIT, &fx) ==
               DDERR_INVALIDPARAMS &&
           blt(to, NULL, from, NULL, 0x04000000UL | WAIT, NULL) == DDERR_INVALIDPARAMS;
    fx.dwSize = 0;
    fine = fine &&
           blt(to, NULL, from, NULL, DDBLT_KEYSRCOVERRIDE | WAIT, &fx) == DDERR_INVALIDPARAMS;
    BALANCED(nobody = to->lpVtbl->Blt(NULL, NULL, from, NULL, WAIT, NULL));
    fine = fine && nobody == DDERR_INVALIDOBJECT &&
           filled_as(to, Rgb32, SIDE, SIDE, &all, 0x00ABCDEFUL, 0);
    release(from);
    release(to);
    release(other);
    return fine;
}

/* A surface locked is neither filled nor copied to or from, and a refusal leaves no lock. */
static int busy(IDirectDraw *dd)
{
    IDirectDrawSurface *from = make(dd, Rgb32, SIDE, SIDE);
    IDirectDrawSurface *to = make(dd, Rgb32, SIDE, SIDE);
    Pixels pixels;
    DDBLTFX fx;
    RECT all;
    int fine;

    rect_of(&all, 0, 0, SIDE, SIDE);
    fx_fill(&fx, 0x00123456UL);
    fine = from != NULL && to != NULL && paint(from, Rgb32, SIDE, SIDE) &&
           open_pixels(to, Rgb32, &pixels);
    fine = fine && blt(to, NULL, from, NULL, WAIT, NULL) == DDERR_SURFACEBUSY &&
           blt(to, NULL, NULL, NULL, DDBLT_COLORFILL | WAIT, &fx) == DDERR_SURFACEBUSY &&
           blt(from, NULL, to, NULL, WAIT, NULL) == DDERR_SURFACEBUSY;
    if (to != NULL) {
        close_pixels(to);
    }
    fine = fine && open_pixels(from, Rgb32, &pixels);
    fine = fine && blt(to, NULL, from, NULL, WAIT, NULL) == DDERR_SURFACEBUSY;
    if (from != NULL) {
        close_pixels(from);
    }
    fine = fine && open_pixels(to, Rgb32, &pixels);
    if (fine) {
        close_pixels(to);
    }
    fine = fine && filled_as(to, Rgb32, SIDE, SIDE, &all, 0, 0) &&
           blt(to, NULL, from, NULL, WAIT, NULL) == DD_OK &&
           moved_as(to, Rgb32, SIDE, SIDE, &all, 0, 0, 0);
    release(from);
    release(to);
    return fine;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;
    HRESULT level = DDERR_GENERIC;

    DirectDrawCreate(NULL, &dd, NULL);
    if (dd != NULL) {
        BALANCED(level = dd->lpVtbl->SetCooperativeLevel(dd, NULL, DDSCL_NORMAL));
    }
    if (level == DD_OK) {
        if (fills(dd)) {
            checks |= APP_DDRAW_BLIT_FILL;
        }
        if (fill_refusals(dd)) {
            checks |= APP_DDRAW_BLIT_FILL_REFUSED;
        }
        if (copies(dd)) {
            checks |= APP_DDRAW_BLIT_COPY;
        }
        if (overlaps(dd)) {
            checks |= APP_DDRAW_BLIT_OVERLAP;
        }
        if (stretches(dd)) {
            checks |= APP_DDRAW_BLIT_STRETCH;
        }
        if (keys(dd)) {
            checks |= APP_DDRAW_BLIT_KEY;
        }
        if (own_key(dd)) {
            checks |= APP_DDRAW_BLIT_OWN_KEY;
        }
        if (fast_copies(dd)) {
            checks |= APP_DDRAW_BLIT_FAST;
        }
        if (refusals(dd)) {
            checks |= APP_DDRAW_BLIT_REFUSED;
        }
        if (busy(dd)) {
            checks |= APP_DDRAW_BLIT_BUSY;
        }
    }
    if (dd != NULL) {
        BALANCED(dd->lpVtbl->Release(dd));
    }
    if (stack_balanced) {
        checks |= APP_DDRAW_BLIT_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
