/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our OLE32.DLL's storages in memory (ADR-251), as MFC makes one for Copy: a
 * storage on lock bytes with streams and a storage in it, names in any case
 * and refused ones, its elements enumerated, renamed, copied to another
 * storage, moved and destroyed while open; the class, user type and convert
 * flag OLE keeps in a storage; the tree found again on the same lock bytes;
 * and a docfile with no name, which goes with its storage. It reports through
 * its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

#include "ole_fixture.h"

__declspec(dllimport) unsigned int __stdcall RegisterClipboardFormatA(const char *lpszFormat);
__declspec(dllimport) long __stdcall CreateILockBytesOnHGlobal(void *hGlobal, int fDeleteOnRelease,
                                                               ILockBytes **pplkbyt);
__declspec(dllimport) long __stdcall CreateStreamOnHGlobal(void *hGlobal, int fDeleteOnRelease,
                                                           IStream **ppstm);
__declspec(dllimport) long __stdcall StgCreateDocfile(const OLECHAR *pwcsName,
                                                      unsigned long grfMode, unsigned long reserved,
                                                      IStorage **ppstgOpen);
__declspec(dllimport) long __stdcall StgCreateDocfileOnILockBytes(ILockBytes *plkbyt,
                                                                  unsigned long grfMode,
                                                                  unsigned long reserved,
                                                                  IStorage **ppstgOpen);
__declspec(dllimport) long __stdcall StgOpenStorageOnILockBytes(ILockBytes *plkbyt,
                                                                IStorage *pstgPriority,
                                                                unsigned long grfMode,
                                                                OLECHAR **snbExclude,
                                                                unsigned long reserved,
                                                                IStorage **ppstgOpen);
__declspec(dllimport) long __stdcall StgIsStorageILockBytes(ILockBytes *plkbyt);
__declspec(dllimport) long __stdcall WriteClassStg(IStorage *pStg, const GUID *rclsid);
__declspec(dllimport) long __stdcall ReadClassStg(IStorage *pStg, GUID *pclsid);
__declspec(dllimport) long __stdcall WriteClassStm(IStream *pStm, const GUID *rclsid);
__declspec(dllimport) long __stdcall ReadClassStm(IStream *pStm, GUID *pclsid);
__declspec(dllimport) long __stdcall WriteFmtUserTypeStg(IStorage *pstg, unsigned int cf,
                                                         OLECHAR *lpszUserType);
__declspec(dllimport) long __stdcall ReadFmtUserTypeStg(IStorage *pstg, unsigned int *pcf,
                                                        OLECHAR **lplpszUserType);
__declspec(dllimport) long __stdcall GetConvertStg(IStorage *pStg);
__declspec(dllimport) long __stdcall SetConvertStg(IStorage *pStg, int fConvert);
__declspec(dllimport) void __stdcall CoTaskMemFree(void *pv);

#define MODE (STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE)

static const GUID paint_class = {0x0003000A, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID sub_class = {0x0E1F2A3B, 0x4C5D, 0x6E7F,
                               {0x80, 0x91, 0xA2, 0xB3, 0xC4, 0xD5, 0xE6, 0xF7}};
static OLECHAR contents[] = L"CONTENTS";
static OLECHAR contents_lower[] = L"contents";
static OLECHAR data[] = L"Data";
static OLECHAR sub_name[] = L"Sub";
static OLECHAR inner[] = L"Inner";
static OLECHAR moved[] = L"Moved";
static OLECHAR missing[] = L"Missing";
static OLECHAR bad_name[] = L"a\\b";
static OLECHAR user_type[] = L"Paintbrush Picture";
static OLECHAR native_type[] = L"Native";

static unsigned long checks;

static int stream_reads(IStream *stream, const char *text, unsigned long length)
{
    char read[16];
    unsigned long count = 0;

    return stream->lpVtbl->Seek(stream, 0, 0, 0) == S_OK &&
           stream->lpVtbl->Read(stream, read, sizeof(read), &count) == S_OK && count == length &&
           ole_same(read, text, length);
}

/* Whether the storage has a stream of that name reading so. */
static int has_stream(IStorage *storage, OLECHAR *name, const char *text, unsigned long length)
{
    IStream *stream = 0;
    int found = storage->lpVtbl->OpenStream(storage, name, 0, STGM_READ | STGM_SHARE_EXCLUSIVE,
                                            0, &stream) == S_OK &&
                stream_reads(stream, text, length);

    if (stream != 0) {
        (void) stream->lpVtbl->Release(stream);
    }

    return found;
}

static int put_stream(IStorage *storage, OLECHAR *name, const char *text, unsigned long length)
{
    IStream *stream = 0;
    unsigned long written = 0;
    int put = storage->lpVtbl->CreateStream(storage, name, MODE, 0, 0, &stream) == S_OK &&
              stream->lpVtbl->Write(stream, text, length, &written) == S_OK && written == length;

    if (stream != 0) {
        (void) stream->lpVtbl->Release(stream);
    }

    return put;
}

static void tree_checks(IStorage *root)
{
    IStorage *sub = 0;
    IStream *stream = 0;
    IEnumSTATSTG *elements = 0;
    STATSTG stat[3];
    unsigned long fetched = 0;

    if (put_stream(root, contents, "abc", 3) &&
        root->lpVtbl->CreateStorage(root, sub_name, MODE, 0, 0, &sub) == S_OK &&
        put_stream(sub, inner, "xyz", 3) && WriteClassStg(sub, &sub_class) == S_OK &&
        root->lpVtbl->CreateStream(root, contents, STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, 0,
                                   &stream) == STG_E_FILEALREADYEXISTS &&
        stream == 0) {
        checks |= APP_OLE_STORAGE_MADE;
    }
    if (sub != 0) {
        (void) sub->lpVtbl->Release(sub);
    }

    if (has_stream(root, contents_lower, "abc", 3) &&
        root->lpVtbl->OpenStream(root, missing, 0, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &stream) ==
            STG_E_FILENOTFOUND &&
        root->lpVtbl->OpenStream(root, sub_name, 0, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &stream) ==
            STG_E_FILENOTFOUND &&
        root->lpVtbl->CreateStream(root, bad_name, MODE, 0, 0, &stream) == STG_E_INVALIDNAME) {
        checks |= APP_OLE_STORAGE_NAMES;
    }

    if (root->lpVtbl->EnumElements(root, 0, 0, 0, &elements) == S_OK &&
        elements->lpVtbl->Next(elements, 3, stat, &fetched) == S_FALSE && fetched == 2 &&
        ole_same_text(stat[0].pwcsName, "CONTENTS") && stat[0].type == STGTY_STREAM &&
        stat[0].cbSize == 3 && ole_same_text(stat[1].pwcsName, "Sub") &&
        stat[1].type == STGTY_STORAGE && ole_same(&stat[1].clsid, &sub_class, sizeof(GUID)) &&
        elements->lpVtbl->Reset(elements) == S_OK &&
        elements->lpVtbl->Skip(elements, 1) == S_OK &&
        elements->lpVtbl->Skip(elements, 2) == S_FALSE) {
        checks |= APP_OLE_STORAGE_ENUMERATED;
    }
    for (unsigned long index = 0; index < fetched; index++) {
        CoTaskMemFree(stat[index].pwcsName);
    }
    if (elements != 0) {
        (void) elements->lpVtbl->Release(elements);
    }

    if (root->lpVtbl->RenameElement(root, contents, sub_name) == STG_E_FILEALREADYEXISTS &&
        root->lpVtbl->RenameElement(root, contents, data) == S_OK &&
        root->lpVtbl->OpenStream(root, contents, 0, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &stream) ==
            STG_E_FILENOTFOUND &&
        has_stream(root, data, "abc", 3)) {
        checks |= APP_OLE_STORAGE_RENAMED;
    }
}

static void record_checks(IStorage *root)
{
    IStorage *sub = 0;
    IStream *memory = 0;
    GUID read;
    OLECHAR *type = 0;
    unsigned int cf = 0;
    unsigned int native = RegisterClipboardFormatA("Forever95 Native");

    if (WriteClassStg(root, &paint_class) == S_OK && ReadClassStg(root, &read) == S_OK &&
        ole_same(&read, &paint_class, sizeof(GUID)) &&
        CreateStreamOnHGlobal(0, 1, &memory) == S_OK && WriteClassStm(memory, &sub_class) == S_OK &&
        memory->lpVtbl->Seek(memory, 0, 0, 0) == S_OK && ReadClassStm(memory, &read) == S_OK &&
        ole_same(&read, &sub_class, sizeof(GUID)) &&
        ReadClassStm(memory, &read) == STG_E_READFAULT) {
        checks |= APP_OLE_STORAGE_CLASS;
    }
    if (memory != 0) {
        (void) memory->lpVtbl->Release(memory);
    }

    if (WriteFmtUserTypeStg(root, 8, user_type) == S_OK &&
        ReadFmtUserTypeStg(root, &cf, &type) == S_OK && cf == 8 &&
        ole_same_text(type, "Paintbrush Picture") &&
        root->lpVtbl->OpenStorage(root, sub_name, 0, STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, 0,
                                  &sub) == S_OK &&
        WriteFmtUserTypeStg(sub, native, native_type) == S_OK &&
        (CoTaskMemFree(type), type = 0, ReadFmtUserTypeStg(sub, &cf, &type)) == S_OK &&
        cf == native && native >= 0xC000) {
        checks |= APP_OLE_STORAGE_USER_TYPE;
    }
    CoTaskMemFree(type);

    if (sub != 0 && GetConvertStg(sub) == S_FALSE && SetConvertStg(root, 1) == S_OK &&
        GetConvertStg(root) == S_OK && SetConvertStg(root, 0) == S_OK &&
        GetConvertStg(root) == S_FALSE) {
        checks |= APP_OLE_STORAGE_CONVERT;
    }
    if (sub != 0) {
        (void) sub->lpVtbl->Release(sub);
    }
}

static void copy_checks(IStorage *root)
{
    ILockBytes *other_bytes = 0;
    IStorage *other = 0;
    IStorage *sub = 0;
    IStorage *copied_sub = 0;
    IStream *open_inner = 0;
    GUID read;

    if (CreateILockBytesOnHGlobal(0, 1, &other_bytes) == S_OK &&
        StgCreateDocfileOnILockBytes(other_bytes, MODE, 0, &other) == S_OK &&
        root->lpVtbl->CopyTo(root, 0, 0, 0, other) == S_OK && has_stream(other, data, "abc", 3) &&
        ReadClassStg(other, &read) == S_OK && ole_same(&read, &paint_class, sizeof(GUID)) &&
        other->lpVtbl->OpenStorage(other, sub_name, 0, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, 0,
                                   &copied_sub) == S_OK &&
        has_stream(copied_sub, inner, "xyz", 3) &&
        root->lpVtbl->OpenStorage(root, sub_name, 0, STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, 0,
                                  &sub) == S_OK &&
        root->lpVtbl->CopyTo(root, 0, 0, 0, sub) == STG_E_ACCESSDENIED) {
        checks |= APP_OLE_STORAGE_COPIED;
    }
    if (copied_sub != 0) {
        (void) copied_sub->lpVtbl->Release(copied_sub);
    }
    if (other != 0) {
        (void) other->lpVtbl->Release(other);
    }
    if (other_bytes != 0) {
        (void) other_bytes->lpVtbl->Release(other_bytes);
    }

    if (sub != 0 && root->lpVtbl->MoveElementTo(root, data, sub, moved, 0) == S_OK &&
        !has_stream(root, data, "abc", 3) && has_stream(sub, moved, "abc", 3) &&
        sub->lpVtbl->OpenStream(sub, inner, 0, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &open_inner) ==
            S_OK &&
        root->lpVtbl->DestroyElement(root, sub_name) == S_OK &&
        root->lpVtbl->DestroyElement(root, sub_name) == STG_E_FILENOTFOUND &&
        stream_reads(open_inner, "xyz", 3)) {
        checks |= APP_OLE_STORAGE_MOVED;
    }
    if (open_inner != 0) {
        (void) open_inner->lpVtbl->Release(open_inner);
    }
    if (sub != 0) {
        (void) sub->lpVtbl->Release(sub);
    }
}

/* What Stat says of an open root: a storage of no size, in the mode it was opened for. */
static int root_is(IStorage *root, unsigned long mode)
{
    STATSTG stat;

    return root->lpVtbl->Stat(root, &stat, STATFLAG_NONAME) == S_OK && stat.type == STGTY_STORAGE &&
           stat.cbSize == 0 && stat.grfMode == mode;
}

static void temporary_checks(void)
{
    const unsigned long open_mode = STGM_READWRITE | STGM_SHARE_EXCLUSIVE;
    IStorage *direct = 0;
    IStorage *transacted = 0;
    IStorage *refused = (IStorage *) &checks;

    if (StgCreateDocfile(0, STGM_DELETEONRELEASE | open_mode, 0, &direct) == S_OK &&
        StgCreateDocfile(0, STGM_DELETEONRELEASE | STGM_TRANSACTED | open_mode, 0, &transacted) ==
            S_OK &&
        root_is(direct, open_mode) && root_is(transacted, STGM_TRANSACTED | open_mode) &&
        put_stream(direct, data, "direct", 6) && put_stream(transacted, data, "other", 5) &&
        direct->lpVtbl->Commit(direct, 0) == S_OK &&
        transacted->lpVtbl->Commit(transacted, 0) == S_OK &&
        has_stream(direct, data, "direct", 6) && has_stream(transacted, data, "other", 5) &&
        direct->lpVtbl->Release(direct) == 0 && transacted->lpVtbl->Release(transacted) == 0) {
        checks |= APP_OLE_STORAGE_TEMPORARY;
    }
    if (StgCreateDocfile(0, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &refused) == STG_E_INVALIDFLAG &&
        refused == 0 &&
        StgCreateDocfile(0, STGM_DELETEONRELEASE | open_mode, 0, 0) == STG_E_INVALIDPOINTER) {
        checks |= APP_OLE_STORAGE_TEMPORARY_REFUSED;
    }
}

void mainCRTStartup(void)
{
    ILockBytes *bytes = 0;
    ILockBytes *empty = 0;
    IStorage *root = 0;
    IStorage *again = 0;
    unsigned int cf = 0;

    if (CreateILockBytesOnHGlobal(0, 1, &bytes) != S_OK || StgIsStorageILockBytes(bytes) != S_FALSE ||
        StgCreateDocfileOnILockBytes(bytes, MODE, 0, &root) != S_OK ||
        StgIsStorageILockBytes(bytes) != S_OK ||
        !root_is(root, STGM_READWRITE | STGM_SHARE_EXCLUSIVE)) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    tree_checks(root);
    record_checks(root);
    copy_checks(root);
    (void) root->lpVtbl->Release(root);

    if (StgOpenStorageOnILockBytes(bytes, 0, STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, 0, &again) ==
            S_OK &&
        ReadFmtUserTypeStg(again, &cf, 0) == S_OK && cf == 8 &&
        StgCreateDocfileOnILockBytes(bytes, STGM_READWRITE | STGM_SHARE_EXCLUSIVE, 0, &root) ==
            STG_E_FILEALREADYEXISTS &&
        CreateILockBytesOnHGlobal(0, 1, &empty) == S_OK &&
        StgOpenStorageOnILockBytes(empty, 0, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, 0, &root) ==
            STG_E_FILEALREADYEXISTS) {
        checks |= APP_OLE_STORAGE_REOPENED;
    }
    if (again != 0) {
        (void) again->lpVtbl->Release(again);
    }
    if (empty != 0) {
        (void) empty->lpVtbl->Release(empty);
    }
    (void) bytes->lpVtbl->Release(bytes);
    temporary_checks();

    ExitProcess(APP_CHECKS_STATUS(checks));
}
