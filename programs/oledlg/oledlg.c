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
 * OLEDLG.DLL, our own, in ring 3 (ADR-251), with Windows 95's ordinals: OLE's
 * standard boxes, which only a container shows. None is built: each says
 * once per process that it was reached, `DLL_STUB: OLEDLG!<name>`, and
 * answers as the box would when cancelled at once (stubs.c, and here the one
 * call that takes a variable list).
 */

#include "dll_stub.h"
#include "ole.h"

#define IDCANCEL 2

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reason;
    (void) reserved;

    return TRUE;
}

int __cdecl OleUIPromptUserA(int nTemplate, HWND hwndParent, ...)
{
    static unsigned char said;

    (void) nTemplate;
    (void) hwndParent;
    dll_stub_said("OLEDLG!OleUIPromptUserA", &said);

    return IDCANCEL;
}
