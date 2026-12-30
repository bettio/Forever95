/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DirectDraw's functions over pixels in the DDRAW.DLL of a program whose code an
 * engine runs (ADR-964): W32HOST does each of them as native code. It is
 * DDRAW.DLL's own object files, linked a second time: the linker gives whoever
 * calls one of the six the one here (--wrap, which wants these names). So the
 * DLL that a PC has is made without this file, and has nothing in it for an
 * engine's sake.
 */
#include "native_call.h"

#define TEXT_OF(number) #number
#define TEXT(number) TEXT_OF(number)

/* No more than the call: the arguments stay where the caller put them, for W32HOST to find. */
#define ON_ENGINE(name, number)                                                                    \
    void __wrap_##name(void);                                                                      \
    __attribute__((naked)) void __wrap_##name(void)                                                \
    {                                                                                              \
        __asm__("movl $" TEXT(                                                                     \
            number) ", %eax\n\t"                                                                   \
                    "movl $" TEXT(NATIVE_CALL_MARK) ", %edx\n\t"                                   \
                                                    "int $" TEXT(NATIVE_CALL_VECTOR) "\n\t"        \
                                                                                     "ret");       \
    }

ON_ENGINE(ddraw_blit_fill, NATIVE_CALL_DDRAW_BLIT_FILL)
ON_ENGINE(ddraw_blit_copy, NATIVE_CALL_DDRAW_BLIT_COPY)
ON_ENGINE(ddraw_blit_stretch, NATIVE_CALL_DDRAW_BLIT_STRETCH)
ON_ENGINE(ddraw_clip_copy, NATIVE_CALL_DDRAW_CLIP_COPY)
ON_ENGINE(ddraw_rows_changed, NATIVE_CALL_DDRAW_ROWS_CHANGED)
ON_ENGINE(ddraw_rows_drawn, NATIVE_CALL_DDRAW_ROWS_DRAWN)
