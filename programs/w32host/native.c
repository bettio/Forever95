/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What W32HOST does for emulated code as native code (native_call.h): DirectDraw's
 * functions over pixels, from the same files that its DLL is made of. The
 * program's addresses are this process's. A structure that has an address in it
 * is the program's, of 32 bits, and is read as such, so that this holds on a
 * machine with longer ones too.
 */
#include <stdbool.h>
#include <stdint.h>

#include "ddraw_blit.h"
#include "ddraw_clip.h"
#include "ddraw_rows.h"
#include "native_call.h"
#include "w32host.h"

/* A DdrawView as the program's DLL has it. */
typedef struct
{
    uint32_t pixels;
    uint32_t pitch;
    uint32_t width;
    uint32_t height;
    uint32_t bytes_per_pixel;
} ProgramView;

_Static_assert(sizeof(DdrawKey) == 12, "a key has no address in it, and is the same everywhere");

static void *place(uint32_t address)
{
    return (void *) (uintptr_t) address;
}

static DdrawView view_at(uint32_t address)
{
    const ProgramView *view = place(address);

    return (DdrawView) {place(view->pixels), view->pitch, view->width, view->height,
                        view->bytes_per_pixel};
}

bool w32host_native(uint32_t number, const uint32_t *arguments)
{
    DdrawView to;
    DdrawView from;

    switch (number) {
    case NATIVE_CALL_DDRAW_BLIT_FILL:
        to = view_at(arguments[0]);
        ddraw_blit_fill(&to, arguments[1]);
        return true;

    case NATIVE_CALL_DDRAW_BLIT_COPY:
        to = view_at(arguments[0]);
        from = view_at(arguments[1]);
        ddraw_blit_copy(&to, &from, place(arguments[2]));
        return true;

    case NATIVE_CALL_DDRAW_BLIT_STRETCH:
        to = view_at(arguments[0]);
        from = view_at(arguments[1]);
        ddraw_blit_stretch(&to, &from, place(arguments[2]));
        return true;

    case NATIVE_CALL_DDRAW_CLIP_COPY:
        to = view_at(arguments[0]);
        from = view_at(arguments[5]);
        ddraw_clip_copy(&to, arguments[1], arguments[2], arguments[3], arguments[4], &from,
                        place(arguments[6]));
        return true;

    case NATIVE_CALL_DDRAW_ROWS_CHANGED:
        ddraw_rows_changed(place(arguments[0]), arguments[1], place(arguments[2]), arguments[3],
                           arguments[4], arguments[5]);
        return true;

    case NATIVE_CALL_DDRAW_ROWS_DRAWN:
        ddraw_rows_drawn(place(arguments[0]), arguments[1], place(arguments[2]), arguments[3],
                         arguments[4], arguments[5], place(arguments[6]));
        return true;

    default:
        return false;
    }
}
