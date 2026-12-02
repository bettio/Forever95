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
 * OLEDLG's boxes, none built (ADR-251): each says once per process that it
 * was reached and answers as a box cancelled at once, OLEUI_CANCEL, or FALSE
 * for the calls that answer whether they did anything.
 */

#include "dll_stub.h"
#include "ole.h"

#define OLEUI_CANCEL 2

/* clang-format off: the list keeps one call to a line, in the order of the ordinals. */
#define OLEDLG_STUBS(X)                                                                            \
    X(OleUIAddVerbMenuA, 9, FALSE)                                                                 \
    X(OleUICanConvertOrActivateAs, 3, FALSE)                                                       \
    X(OleUIInsertObjectA, 1, OLEUI_CANCEL)                                                         \
    X(OleUIPasteSpecialA, 1, OLEUI_CANCEL)                                                         \
    X(OleUIEditLinksA, 1, OLEUI_CANCEL)                                                            \
    X(OleUIChangeIconA, 1, OLEUI_CANCEL)                                                           \
    X(OleUIConvertA, 1, OLEUI_CANCEL)                                                              \
    X(OleUIBusyA, 1, OLEUI_CANCEL)                                                                 \
    X(OleUIUpdateLinksA, 4, FALSE)                                                                 \
    X(OleUIObjectPropertiesA, 1, OLEUI_CANCEL)                                                     \
    X(OleUIChangeSourceA, 1, OLEUI_CANCEL)
/* clang-format on */

enum
{
#define X(name, dwords, answer) Stub##name,
    OLEDLG_STUBS(X)
#undef X
        StubCount
};

static unsigned char said[StubCount];

#define X(name, dwords, answer)                                                                    \
    DWORD WINAPI name(DLL_STUB_PARAMETERS_##dwords)                                                \
    {                                                                                              \
        dll_stub_said("OLEDLG!" #name, &said[Stub##name]);                                         \
        return (DWORD) (answer);                                                                   \
    }
OLEDLG_STUBS(X)
#undef X
