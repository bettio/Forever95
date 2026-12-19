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
 * What DDRAW.DLL does not build (ADR-251): each says so once a process
 * through `DLL_STUB:` and answers a failure, writing nothing. The methods
 * answer DDERR_UNSUPPORTED, as DirectDraw does for what a driver lacks.
 */

#include "directdraw.h"

#define DIRECTDRAW_DEFINE_STUB(interface, method, dwords)                                          \
    HRESULT WINAPI directdraw_stub_##interface##_##method(DIRECTDRAW_STUB_ARGUMENTS_##dwords)      \
    {                                                                                              \
        static unsigned char said;                                                                 \
                                                                                                   \
        (void) self;                                                                               \
        dll_stub_said("DDRAW!" #interface "::" #method, &said);                                    \
        return DDERR_UNSUPPORTED;                                                                  \
    }
DIRECTDRAW_STUB_METHODS(DIRECTDRAW_DEFINE_STUB)
#undef DIRECTDRAW_DEFINE_STUB

/* Clippers are not built: no program we run cuts its blits by a window's region. */
HRESULT WINAPI DirectDrawCreateClipper(DLL_STUB_PARAMETERS_3)
{
    static unsigned char said;

    dll_stub_said("DDRAW!DirectDrawCreateClipper", &said);
    return DDERR_UNSUPPORTED;
}

/* DirectDraw made through COM's class factories is not built. */
HRESULT WINAPI DllGetClassObject(DLL_STUB_PARAMETERS_3)
{
    static unsigned char said;

    dll_stub_said("DDRAW!DllGetClassObject", &said);
    return CLASS_E_CLASSNOTAVAILABLE;
}
