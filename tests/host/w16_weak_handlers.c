/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The entries whose handlers call Win32 themselves (USER's windows, GDI's)
 * are built into W16HOST.EXE alone, while the host's tests link the
 * registries that name every handler. Each handler has a weak stand-in
 * here, which a handler built into the tests replaces.
 */

#include "g16_registry.h"
#include "k16_registry.h"
#include "kb16_registry.h"
#include "u16_registry.h"
#include "w16_handlers.h"

#define W16_WEAK(ordinal, name, kind, bytes, handler)                                              \
    __attribute__((weak)) cpu_next_t handler(W16Host *host, GuestRegs *regs)                       \
    {                                                                                              \
        (void) host;                                                                               \
        (void) regs;                                                                               \
        return CpuStop;                                                                            \
    }

W16_KERNEL_ENTRIES(W16_WEAK)
W16_USER_ENTRIES(W16_WEAK)
W16_GDI_ENTRIES(W16_WEAK)

/* MMSYSTEM's (mm16.c, over WINMM), some of which serve several entries, each once. */
#define W16_WEAK_HANDLER(handler) W16_WEAK(0, none, W16Pascal, 0, handler)

W16_WEAK_HANDLER(mm16_Wep)
W16_WEAK_HANDLER(mm16_sndPlaySound)
W16_WEAK_HANDLER(mm16_PlaySound)
W16_WEAK_HANDLER(mm16_mmsystemGetVersion)
W16_WEAK_HANDLER(mm16_NoDevices)
W16_WEAK_HANDLER(mm16_waveOutGetNumDevs)
W16_WEAK_HANDLER(mm16_waveOutGetDevCaps)
W16_WEAK_HANDLER(mm16_waveOutGetErrorText)
W16_WEAK_HANDLER(mm16_timeGetSystemTime)
W16_WEAK_HANDLER(mm16_timeGetDevCaps)
W16_WEAK_HANDLER(mm16_timePeriod)
W16_WEAK_HANDLER(mm16_timeGetTime)

/* VER's (ver16.c, over VERSION.DLL). */
W16_WEAK_HANDLER(ver16_GetFileVersionInfoSize)
W16_WEAK_HANDLER(ver16_GetFileVersionInfo)
W16_WEAK_HANDLER(ver16_VerLanguageName)
W16_WEAK_HANDLER(ver16_VerQueryValue)
