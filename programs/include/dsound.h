/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _DSOUND_H_
#define _DSOUND_H_

#include <stddef.h>

#include "ole.h"

/*
 * DirectSound as DirectX 3 declares it, the DirectX Windows 95's reference has
 * (ADR-484): its names, as far as our DSOUND.DLL and its tests use them. Its
 * interfaces come with the device they play on.
 */

#define CLASS_E_NOAGGREGATION ((HRESULT) 0x80040110UL)
#define CLASS_E_CLASSNOTAVAILABLE ((HRESULT) 0x80040111UL)

#define DS_OK S_OK
#define DSERR_INVALIDPARAM E_INVALIDARG
#define DSERR_NOAGGREGATION CLASS_E_NOAGGREGATION
#define DSERR_NODRIVER ((HRESULT) 0x88780078UL)
#define DSERR_ALREADYINITIALIZED ((HRESULT) 0x88780082UL)

typedef struct IDirectSound IDirectSound;

typedef BOOL(WINAPI *LPDSENUMCALLBACKA)(GUID *lpGuid, char *lpcstrDescription, char *lpcstrModule,
                                        void *lpContext);
typedef BOOL(WINAPI *LPDSENUMCALLBACKW)(GUID *lpGuid, unsigned short *lpcstrDescription,
                                        unsigned short *lpcstrModule, void *lpContext);

#endif
