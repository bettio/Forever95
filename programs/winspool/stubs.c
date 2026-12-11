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
 * The printer-installing calls, none built (ADR-251): Acrobat Reader 3.01's
 * installer imports them for a printer it does not install, and EnumPortsA
 * with them. Each says once per process that it was reached, writes nothing
 * and answers a failure: FALSE, or no handle for AddPrinterA.
 */

#include "win32.h"

#include "dll_stub.h"

/* clang-format off: the list keeps one call to a line, in the order of the ordinals. */
#define WINSPOOL_STUBS(X)                                                                          \
    X(AddPortA, 3, FALSE)                                                                          \
    X(AddPrinterA, 3, 0)                                                                           \
    X(AddPrinterDriverA, 3, FALSE)                                                                 \
    X(DeletePrinter, 1, FALSE)                                                                     \
    X(DeletePrinterDriverA, 3, FALSE)                                                              \
    X(EnumPortsA, 6, FALSE)                                                                        \
    X(EnumPrinterDriversA, 7, FALSE)                                                               \
    X(GetPrinterDriverDirectoryA, 6, FALSE)
/* clang-format on */

enum
{
#define X(name, dwords, answer) Stub##name,
    WINSPOOL_STUBS(X)
#undef X
        StubCount
};

static unsigned char said[StubCount];

#define X(name, dwords, answer)                                                                    \
    DWORD WINAPI name(DLL_STUB_PARAMETERS_##dwords)                                                \
    {                                                                                              \
        dll_stub_said("WINSPOOL!" #name, &said[Stub##name]);                                       \
        return (DWORD) (answer);                                                                   \
    }
WINSPOOL_STUBS(X)
#undef X
