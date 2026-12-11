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
 * VerInstallFileA, not built (ADR-251): it says once per process that it was
 * reached, writes nothing, and answers that the source could not be read.
 * Nothing in Acrobat Reader 3.01's install calls it.
 */

#include "win32.h"

#include "dll_stub.h"

#define VIF_CANNOTREADSRC 0x00200000UL

static unsigned char said;

DWORD WINAPI VerInstallFileA(DLL_STUB_PARAMETERS_8)
{
    dll_stub_said("VERSION!VerInstallFileA", &said);
    return VIF_CANNOTREADSRC;
}
