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
 * OLE32's exports that do nothing yet (ADR-251). Each says once per process
 * that it was reached, `DLL_STUB: OLE32!<name>` on the serial line, and
 * answers a failure: E_NOTIMPL, or 0 where the call answers no HRESULT.
 * Nothing is written through the caller's pointers. A call leaves this list
 * when it is written.
 */

#include "dll_stub.h"
#include "ole.h"

/* clang-format off: the list keeps one call to a line, in the order of the names. */
#define OLE32_STUBS(X)                                                                             \
    X(BindMoniker, 4, E_NOTIMPL)                                                                   \
    X(CLSIDFromProgID, 2, E_NOTIMPL)                                                               \
    X(CLSIDFromString, 2, E_NOTIMPL)                                                               \
    X(CoCreateInstance, 5, E_NOTIMPL)                                                              \
    X(CoDisconnectObject, 2, E_NOTIMPL)                                                            \
    X(CoGetClassObject, 5, E_NOTIMPL)                                                              \
    X(CoLoadLibrary, 2, 0)                                                                         \
    X(CoLockObjectExternal, 3, E_NOTIMPL)                                                          \
    X(CoMarshalInterface, 6, E_NOTIMPL)                                                            \
    X(CoRegisterClassObject, 5, E_NOTIMPL)                                                         \
    X(CoRegisterMessageFilter, 2, E_NOTIMPL)                                                       \
    X(CoRevokeClassObject, 1, E_NOTIMPL)                                                           \
    X(CoTreatAsClass, 2, E_NOTIMPL)                                                                \
    X(CoUnmarshalInterface, 3, E_NOTIMPL)                                                          \
    X(CreateAntiMoniker, 1, E_NOTIMPL)                                                             \
    X(CreateBindCtx, 2, E_NOTIMPL)                                                                 \
    X(CreateDataAdviseHolder, 1, E_NOTIMPL)                                                        \
    X(CreateDataCache, 4, E_NOTIMPL)                                                               \
    X(CreateFileMoniker, 2, E_NOTIMPL)                                                             \
    X(CreateGenericComposite, 3, E_NOTIMPL)                                                        \
    X(CreateILockBytesOnHGlobal, 3, E_NOTIMPL)                                                     \
    X(CreateItemMoniker, 3, E_NOTIMPL)                                                             \
    X(CreateOleAdviseHolder, 1, E_NOTIMPL)                                                         \
    X(CreatePointerMoniker, 2, E_NOTIMPL)                                                          \
    X(CreateStreamOnHGlobal, 3, E_NOTIMPL)                                                         \
    X(DoDragDrop, 4, E_NOTIMPL)                                                                    \
    X(GetClassFile, 2, E_NOTIMPL)                                                                  \
    X(GetConvertStg, 1, E_NOTIMPL)                                                                 \
    X(GetHGlobalFromILockBytes, 2, E_NOTIMPL)                                                      \
    X(GetHGlobalFromStream, 2, E_NOTIMPL)                                                          \
    X(GetRunningObjectTable, 2, E_NOTIMPL)                                                         \
    X(IIDFromString, 2, E_NOTIMPL)                                                                 \
    X(IsAccelerator, 4, 0)                                                                         \
    X(MkParseDisplayName, 4, E_NOTIMPL)                                                            \
    X(MonikerCommonPrefixWith, 3, E_NOTIMPL)                                                       \
    X(MonikerRelativePathTo, 4, E_NOTIMPL)                                                         \
    X(OleConvertIStorageToOLESTREAM, 2, E_NOTIMPL)                                                 \
    X(OleConvertOLESTREAMToIStorage, 3, E_NOTIMPL)                                                 \
    X(OleCreate, 7, E_NOTIMPL)                                                                     \
    X(OleCreateDefaultHandler, 4, E_NOTIMPL)                                                       \
    X(OleCreateFromData, 7, E_NOTIMPL)                                                             \
    X(OleCreateFromFile, 8, E_NOTIMPL)                                                             \
    X(OleCreateLink, 7, E_NOTIMPL)                                                                 \
    X(OleCreateLinkFromData, 7, E_NOTIMPL)                                                         \
    X(OleCreateLinkToFile, 7, E_NOTIMPL)                                                           \
    X(OleCreateMenuDescriptor, 2, 0)                                                               \
    X(OleCreateStaticFromData, 7, E_NOTIMPL)                                                       \
    X(OleDestroyMenuDescriptor, 1, E_NOTIMPL)                                                      \
    X(OleDoAutoConvert, 2, E_NOTIMPL)                                                              \
    X(OleDraw, 4, E_NOTIMPL)                                                                       \
    X(OleDuplicateData, 3, 0)                                                                      \
    X(OleFlushClipboard, 0, E_NOTIMPL)                                                             \
    X(OleGetClipboard, 1, E_NOTIMPL)                                                               \
    X(OleGetIconOfClass, 3, 0)                                                                     \
    X(OleGetIconOfFile, 2, 0)                                                                      \
    X(OleIsCurrentClipboard, 1, E_NOTIMPL)                                                         \
    X(OleIsRunning, 1, 0)                                                                          \
    X(OleLoad, 4, E_NOTIMPL)                                                                       \
    X(OleLoadFromStream, 3, E_NOTIMPL)                                                             \
    X(OleLockRunning, 3, E_NOTIMPL)                                                                \
    X(OleMetafilePictFromIconAndLabel, 4, 0)                                                       \
    X(OleNoteObjectVisible, 2, E_NOTIMPL)                                                          \
    X(OleQueryCreateFromData, 1, E_NOTIMPL)                                                        \
    X(OleQueryLinkFromData, 1, E_NOTIMPL)                                                          \
    X(OleRegEnumFormatEtc, 3, E_NOTIMPL)                                                           \
    X(OleRegEnumVerbs, 2, E_NOTIMPL)                                                               \
    X(OleRegGetMiscStatus, 3, E_NOTIMPL)                                                           \
    X(OleRegGetUserType, 3, E_NOTIMPL)                                                             \
    X(OleRun, 1, E_NOTIMPL)                                                                        \
    X(OleSave, 3, E_NOTIMPL)                                                                       \
    X(OleSaveToStream, 2, E_NOTIMPL)                                                               \
    X(OleSetClipboard, 1, E_NOTIMPL)                                                               \
    X(OleSetContainedObject, 2, E_NOTIMPL)                                                         \
    X(OleSetMenuDescriptor, 5, E_NOTIMPL)                                                          \
    X(OleTranslateAccelerator, 3, E_NOTIMPL)                                                       \
    X(ProgIDFromCLSID, 2, E_NOTIMPL)                                                               \
    X(ReadClassStg, 2, E_NOTIMPL)                                                                  \
    X(ReadClassStm, 2, E_NOTIMPL)                                                                  \
    X(ReadFmtUserTypeStg, 3, E_NOTIMPL)                                                            \
    X(RegisterDragDrop, 2, E_NOTIMPL)                                                              \
    X(ReleaseStgMedium, 1, 0)                                                                      \
    X(RevokeDragDrop, 1, E_NOTIMPL)                                                                \
    X(SetConvertStg, 2, E_NOTIMPL)                                                                 \
    X(StgCreateDocfile, 4, E_NOTIMPL)                                                              \
    X(StgCreateDocfileOnILockBytes, 4, E_NOTIMPL)                                                  \
    X(StgIsStorageFile, 1, E_NOTIMPL)                                                              \
    X(StgIsStorageILockBytes, 1, E_NOTIMPL)                                                        \
    X(StgOpenStorage, 6, E_NOTIMPL)                                                                \
    X(StgOpenStorageOnILockBytes, 6, E_NOTIMPL)                                                    \
    X(StgSetTimes, 4, E_NOTIMPL)                                                                   \
    X(StringFromCLSID, 2, E_NOTIMPL)                                                               \
    X(StringFromGUID2, 3, 0)                                                                       \
    X(StringFromIID, 2, E_NOTIMPL)                                                                 \
    X(WriteClassStg, 2, E_NOTIMPL)                                                                 \
    X(WriteClassStm, 2, E_NOTIMPL)                                                                 \
    X(WriteFmtUserTypeStg, 3, E_NOTIMPL)
/* clang-format on */

enum
{
#define X(name, dwords, answer) Stub##name,
    OLE32_STUBS(X)
#undef X
        StubCount
};

static unsigned char said[StubCount];

#define X(name, dwords, answer)                                                                    \
    DWORD WINAPI name(DLL_STUB_PARAMETERS_##dwords)                                                \
    {                                                                                              \
        dll_stub_said("OLE32!" #name, &said[Stub##name]);                                          \
        return (DWORD) (answer);                                                                   \
    }
OLE32_STUBS(X)
#undef X
