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
 * OLEAUT32's exports that do nothing yet (ADR-251): the conversions of
 * values, safe arrays, type libraries and dispatch, which only automation
 * reaches. Each says once per process that it was reached, `DLL_STUB:
 * OLEAUT32!<name>` on the serial line, and answers a failure: E_NOTIMPL, or
 * 0 where the call answers no HRESULT. Nothing is written through the
 * caller's pointers.
 */

#include "dll_stub.h"
#include "ole.h"

/* clang-format off: the list keeps one call to a line, in the order of the names. */
#define OLEAUT32_STUBS(X)                                                                          \
    X(CreateDispTypeInfo, 3, E_NOTIMPL)                                                            \
    X(CreateStdDispatch, 4, E_NOTIMPL)                                                             \
    X(CreateTypeLib, 3, E_NOTIMPL)                                                                 \
    X(DispGetIDsOfNames, 4, E_NOTIMPL)                                                             \
    X(DispGetParam, 5, E_NOTIMPL)                                                                  \
    X(DispInvoke, 8, E_NOTIMPL)                                                                    \
    X(GetActiveObject, 3, E_NOTIMPL)                                                               \
    X(LHashValOfNameSys, 3, 0)                                                                     \
    X(LHashValOfNameSysA, 3, 0)                                                                    \
    X(LoadRegTypeLib, 5, E_NOTIMPL)                                                                \
    X(LoadTypeLib, 2, E_NOTIMPL)                                                                   \
    X(QueryPathOfRegTypeLib, 5, E_NOTIMPL)                                                         \
    X(RegisterActiveObject, 4, E_NOTIMPL)                                                          \
    X(RegisterTypeLib, 3, E_NOTIMPL)                                                               \
    X(SafeArrayAccessData, 2, E_NOTIMPL)                                                           \
    X(SafeArrayAllocData, 1, E_NOTIMPL)                                                            \
    X(SafeArrayAllocDescriptor, 2, E_NOTIMPL)                                                      \
    X(SafeArrayCopy, 2, E_NOTIMPL)                                                                 \
    X(SafeArrayCreate, 3, 0)                                                                       \
    X(SafeArrayDestroy, 1, E_NOTIMPL)                                                              \
    X(SafeArrayDestroyData, 1, E_NOTIMPL)                                                          \
    X(SafeArrayDestroyDescriptor, 1, E_NOTIMPL)                                                    \
    X(SafeArrayGetDim, 1, 0)                                                                       \
    X(SafeArrayGetElement, 3, E_NOTIMPL)                                                           \
    X(SafeArrayGetElemsize, 1, 0)                                                                  \
    X(SafeArrayGetLBound, 3, E_NOTIMPL)                                                            \
    X(SafeArrayGetUBound, 3, E_NOTIMPL)                                                            \
    X(SafeArrayLock, 1, E_NOTIMPL)                                                                 \
    X(SafeArrayPutElement, 3, E_NOTIMPL)                                                           \
    X(SafeArrayRedim, 2, E_NOTIMPL)                                                                \
    X(SafeArrayUnaccessData, 1, E_NOTIMPL)                                                         \
    X(SafeArrayUnlock, 1, E_NOTIMPL)                                                               \
    X(VarBoolFromDisp, 3, E_NOTIMPL)                                                               \
    X(VarBoolFromStr, 4, E_NOTIMPL)                                                                \
    X(VarBstrFromBool, 4, E_NOTIMPL)                                                               \
    X(VarBstrFromCy, 5, E_NOTIMPL)                                                                 \
    X(VarBstrFromDate, 5, E_NOTIMPL)                                                               \
    X(VarBstrFromDisp, 4, E_NOTIMPL)                                                               \
    X(VarBstrFromI2, 4, E_NOTIMPL)                                                                 \
    X(VarBstrFromI4, 4, E_NOTIMPL)                                                                 \
    X(VarBstrFromR4, 4, E_NOTIMPL)                                                                 \
    X(VarBstrFromR8, 5, E_NOTIMPL)                                                                 \
    X(VarBstrFromUI1, 4, E_NOTIMPL)                                                                \
    X(VarCyFromDisp, 3, E_NOTIMPL)                                                                 \
    X(VarCyFromStr, 4, E_NOTIMPL)                                                                  \
    X(VarDateFromDisp, 3, E_NOTIMPL)                                                               \
    X(VarDateFromStr, 4, E_NOTIMPL)                                                                \
    X(VarI2FromDisp, 3, E_NOTIMPL)                                                                 \
    X(VarI2FromStr, 4, E_NOTIMPL)                                                                  \
    X(VarI4FromDisp, 3, E_NOTIMPL)                                                                 \
    X(VarI4FromStr, 4, E_NOTIMPL)                                                                  \
    X(VarR4FromDisp, 3, E_NOTIMPL)                                                                 \
    X(VarR4FromStr, 4, E_NOTIMPL)                                                                  \
    X(VarR8FromDisp, 3, E_NOTIMPL)                                                                 \
    X(VarR8FromStr, 4, E_NOTIMPL)                                                                  \
    X(VarUI1FromDisp, 3, E_NOTIMPL)                                                                \
    X(VarUI1FromStr, 4, E_NOTIMPL)                                                                 \
    X(VariantChangeType, 4, E_NOTIMPL)                                                             \
    X(VariantChangeTypeEx, 5, E_NOTIMPL)
/* clang-format on */

enum
{
#define X(name, dwords, answer) Stub##name,
    OLEAUT32_STUBS(X)
#undef X
        StubCount
};

static unsigned char said[StubCount];

#define X(name, dwords, answer)                                                                    \
    DWORD WINAPI name(DLL_STUB_PARAMETERS_##dwords)                                                \
    {                                                                                              \
        dll_stub_said("OLEAUT32!" #name, &said[Stub##name]);                                       \
        return (DWORD) (answer);                                                                   \
    }
OLEAUT32_STUBS(X)
#undef X
