/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our OLE32.DLL's streams and lock bytes over Global memory (ADR-251):
 * writing grows the block GetHGlobalFromStream gives, reading and seeking,
 * a smaller size, a clone sharing the block until the last one frees it, a
 * block of the program's own taken at its size and left to it, CopyTo, no
 * region locks; and lock bytes written past their end, read at and past it,
 * and cut. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long Data1;
    unsigned short Data2;
    unsigned short Data3;
    unsigned char Data4[8];
} GUID;

typedef struct
{
    unsigned short *pwcsName;
    unsigned long type;
    unsigned long long cbSize;
    unsigned long times[6];
    unsigned long grfMode;
    unsigned long grfLocksSupported;
    GUID clsid;
    unsigned long grfStateBits;
    unsigned long reserved;
} STATSTG;

typedef struct IStream IStream;

typedef struct
{
    long(__stdcall *QueryInterface)(IStream *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(IStream *This);
    unsigned long(__stdcall *Release)(IStream *This);
    long(__stdcall *Read)(IStream *This, void *pv, unsigned long cb, unsigned long *pcbRead);
    long(__stdcall *Write)(IStream *This, const void *pv, unsigned long cb,
                           unsigned long *pcbWritten);
    long(__stdcall *Seek)(IStream *This, long long dlibMove, unsigned long dwOrigin,
                          unsigned long long *plibNewPosition);
    long(__stdcall *SetSize)(IStream *This, unsigned long long libNewSize);
    long(__stdcall *CopyTo)(IStream *This, IStream *pstm, unsigned long long cb,
                            unsigned long long *pcbRead, unsigned long long *pcbWritten);
    long(__stdcall *Commit)(IStream *This, unsigned long grfCommitFlags);
    long(__stdcall *Revert)(IStream *This);
    long(__stdcall *LockRegion)(IStream *This, unsigned long long libOffset,
                                unsigned long long cb, unsigned long dwLockType);
    long(__stdcall *UnlockRegion)(IStream *This, unsigned long long libOffset,
                                  unsigned long long cb, unsigned long dwLockType);
    long(__stdcall *Stat)(IStream *This, STATSTG *pstatstg, unsigned long grfStatFlag);
    long(__stdcall *Clone)(IStream *This, IStream **ppstm);
} IStreamVtbl;

struct IStream
{
    const IStreamVtbl *lpVtbl;
};

typedef struct ILockBytes ILockBytes;

typedef struct
{
    long(__stdcall *QueryInterface)(ILockBytes *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(ILockBytes *This);
    unsigned long(__stdcall *Release)(ILockBytes *This);
    long(__stdcall *ReadAt)(ILockBytes *This, unsigned long long ulOffset, void *pv,
                            unsigned long cb, unsigned long *pcbRead);
    long(__stdcall *WriteAt)(ILockBytes *This, unsigned long long ulOffset, const void *pv,
                             unsigned long cb, unsigned long *pcbWritten);
    long(__stdcall *Flush)(ILockBytes *This);
    long(__stdcall *SetSize)(ILockBytes *This, unsigned long long cb);
    long(__stdcall *LockRegion)(ILockBytes *This, unsigned long long libOffset,
                                unsigned long long cb, unsigned long dwLockType);
    long(__stdcall *UnlockRegion)(ILockBytes *This, unsigned long long libOffset,
                                  unsigned long long cb, unsigned long dwLockType);
    long(__stdcall *Stat)(ILockBytes *This, STATSTG *pstatstg, unsigned long grfStatFlag);
} ILockBytesVtbl;

struct ILockBytes
{
    const ILockBytesVtbl *lpVtbl;
};

__declspec(dllimport) void *__stdcall GlobalAlloc(unsigned int uFlags, unsigned long dwBytes);
__declspec(dllimport) void *__stdcall GlobalLock(void *hMem);
__declspec(dllimport) int __stdcall GlobalUnlock(void *hMem);
__declspec(dllimport) unsigned long __stdcall GlobalSize(void *hMem);
__declspec(dllimport) void *__stdcall GlobalFree(void *hMem);
__declspec(dllimport) long __stdcall CreateStreamOnHGlobal(void *hGlobal, int fDeleteOnRelease,
                                                           IStream **ppstm);
__declspec(dllimport) long __stdcall GetHGlobalFromStream(IStream *pstm, void **phglobal);
__declspec(dllimport) long __stdcall CreateILockBytesOnHGlobal(void *hGlobal, int fDeleteOnRelease,
                                                               ILockBytes **pplkbyt);
__declspec(dllimport) long __stdcall GetHGlobalFromILockBytes(ILockBytes *plkbyt, void **phglobal);

#define S_OK 0L
#define E_NOINTERFACE ((long) 0x80004002UL)
#define E_INVALIDARG ((long) 0x80070057UL)
#define STG_E_INVALIDFUNCTION ((long) 0x80030001UL)
#define GMEM_MOVEABLE 0x0002U
#define STREAM_SEEK_SET 0UL
#define STREAM_SEEK_CUR 1UL
#define STREAM_SEEK_END 2UL

static const GUID iid_stream = {0x0000000C, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID iid_lock_bytes = {0x0000000A, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

static unsigned long checks;

static int same(const void *left, const void *right, unsigned long length)
{
    const unsigned char *a = left;
    const unsigned char *b = right;

    for (unsigned long index = 0; index < length; index++) {
        if (a[index] != b[index]) {
            return 0;
        }
    }

    return 1;
}

static unsigned long long size_of(IStream *stream)
{
    STATSTG stat;

    stat.cbSize = 0xFFFFFFFFUL;
    if (stream->lpVtbl->Stat(stream, &stat, 1) != S_OK || stat.type != 2) {
        return 0xFFFFFFFFUL;
    }

    return stat.cbSize;
}

/* Whether a block holds these bytes first. */
static int block_holds(void *block, const char *bytes, unsigned long length)
{
    const void *seen = GlobalLock(block);
    int held = seen != 0 && GlobalSize(block) >= length && same(seen, bytes, length);

    if (seen != 0) {
        (void) GlobalUnlock(block);
    }

    return held;
}

static void stream_checks(void)
{
    IStream *stream = 0;
    IStream *clone = 0;
    void *block = 0;
    void *same_stream = 0;
    void *other = (void *) 1;
    char read[16];
    unsigned long count = 0;
    unsigned long long place = 0;

    if (CreateStreamOnHGlobal(0, 1, &stream) != S_OK || stream == 0) {
        return;
    }
    if (stream->lpVtbl->Write(stream, "hello world", 11, &count) == S_OK && count == 11 &&
        size_of(stream) == 11 && GetHGlobalFromStream(stream, &block) == S_OK &&
        block_holds(block, "hello world", 11)) {
        checks |= APP_OLE_MEMORY_WRITTEN;
    }

    if (stream->lpVtbl->Seek(stream, 0, STREAM_SEEK_SET, &place) == S_OK && place == 0 &&
        stream->lpVtbl->Read(stream, read, 5, &count) == S_OK && count == 5 &&
        same(read, "hello", 5) &&
        stream->lpVtbl->Seek(stream, -5, STREAM_SEEK_END, &place) == S_OK && place == 6 &&
        stream->lpVtbl->Read(stream, read, 16, &count) == S_OK && count == 5 &&
        same(read, "world", 5) && stream->lpVtbl->Read(stream, read, 16, &count) == S_OK &&
        count == 0 &&
        stream->lpVtbl->Seek(stream, -12, STREAM_SEEK_CUR, &place) == STG_E_INVALIDFUNCTION &&
        stream->lpVtbl->Seek(stream, 0, STREAM_SEEK_CUR, &place) == S_OK && place == 11) {
        checks |= APP_OLE_MEMORY_READ;
    }

    if (stream->lpVtbl->SetSize(stream, 4) == S_OK && size_of(stream) == 4 &&
        stream->lpVtbl->Seek(stream, 0, STREAM_SEEK_SET, 0) == S_OK &&
        stream->lpVtbl->Read(stream, read, 16, &count) == S_OK && count == 4 &&
        same(read, "hell", 4) && stream->lpVtbl->LockRegion(stream, 0, 1, 1) == STG_E_INVALIDFUNCTION &&
        stream->lpVtbl->QueryInterface(stream, &iid_stream, &same_stream) == S_OK &&
        same_stream == stream &&
        stream->lpVtbl->QueryInterface(stream, &iid_lock_bytes, &other) == E_NOINTERFACE &&
        other == 0) {
        checks |= APP_OLE_MEMORY_RESIZED;
    }
    (void) stream->lpVtbl->Release(stream);

    if (stream->lpVtbl->Clone(stream, &clone) == S_OK && clone != 0 &&
        clone->lpVtbl->Write(clone, "o!", 2, &count) == S_OK && size_of(stream) == 6 &&
        GetHGlobalFromStream(clone, &block) == S_OK && block_holds(block, "hello!", 6)) {
        (void) stream->lpVtbl->Release(stream);
        if (block_holds(block, "hello!", 6)) {
            (void) clone->lpVtbl->Release(clone);
            if (GlobalSize(block) == 0) {
                checks |= APP_OLE_MEMORY_CLONED;
            }
        }
    }
}

static void own_block_checks(void)
{
    void *block = GlobalAlloc(GMEM_MOVEABLE, 8);
    char *bytes = block != 0 ? GlobalLock(block) : 0;
    IStream *stream = 0;
    IStream *copy = 0;
    void *copy_block = 0;
    char read[8];
    unsigned long count = 0;
    unsigned long long copied_in = 0;
    unsigned long long copied_out = 0;

    if (bytes == 0) {
        return;
    }
    for (int index = 0; index < 8; index++) {
        bytes[index] = (char) ('A' + index);
    }
    (void) GlobalUnlock(block);
    if (CreateStreamOnHGlobal(block, 0, &stream) != S_OK) {
        return;
    }
    if (size_of(stream) == GlobalSize(block) && stream->lpVtbl->Read(stream, read, 8, &count) == S_OK &&
        count == 8 && same(read, "ABCDEFGH", 8)) {
        checks |= APP_OLE_MEMORY_OWN_BLOCK;
    }

    if (CreateStreamOnHGlobal(0, 1, &copy) == S_OK &&
        stream->lpVtbl->Seek(stream, 2, STREAM_SEEK_SET, 0) == S_OK &&
        stream->lpVtbl->CopyTo(stream, copy, 4, &copied_in, &copied_out) == S_OK &&
        copied_in == 4 && copied_out == 4 && size_of(copy) == 4 &&
        GetHGlobalFromStream(copy, &copy_block) == S_OK && block_holds(copy_block, "CDEF", 4)) {
        checks |= APP_OLE_MEMORY_COPIED;
    }
    if (copy != 0) {
        (void) copy->lpVtbl->Release(copy);
    }
    (void) stream->lpVtbl->Release(stream);
    if (block_holds(block, "ABCDEFGH", 8) && GetHGlobalFromStream((IStream *) &block, &copy_block) ==
                                                 E_INVALIDARG) {
        checks |= APP_OLE_MEMORY_LEFT;
    }
    (void) GlobalFree(block);
}

static void lock_bytes_checks(void)
{
    ILockBytes *bytes = 0;
    void *block = 0;
    STATSTG stat;
    char read[16];
    unsigned long count = 7;

    if (CreateILockBytesOnHGlobal(0, 1, &bytes) != S_OK || bytes == 0) {
        return;
    }
    stat.cbSize = 0;
    if (bytes->lpVtbl->WriteAt(bytes, 100, "xyz", 3, &count) == S_OK && count == 3 &&
        bytes->lpVtbl->Stat(bytes, &stat, 1) == S_OK && stat.type == 3 && stat.cbSize == 103 &&
        bytes->lpVtbl->ReadAt(bytes, 100, read, 16, &count) == S_OK && count == 3 &&
        same(read, "xyz", 3) && bytes->lpVtbl->ReadAt(bytes, 200, read, 16, &count) == S_OK &&
        count == 0 && bytes->lpVtbl->SetSize(bytes, 50) == S_OK &&
        bytes->lpVtbl->Stat(bytes, &stat, 1) == S_OK && stat.cbSize == 50 &&
        bytes->lpVtbl->Flush(bytes) == S_OK &&
        bytes->lpVtbl->LockRegion(bytes, 0, 1, 1) == STG_E_INVALIDFUNCTION &&
        GetHGlobalFromILockBytes(bytes, &block) == S_OK && GlobalSize(block) >= 50) {
        checks |= APP_OLE_MEMORY_LOCK_BYTES;
    }
    (void) bytes->lpVtbl->Release(bytes);
}

void mainCRTStartup(void)
{
    stream_checks();
    own_block_checks();
    lock_bytes_checks();

    ExitProcess(APP_CHECKS_STATUS(checks));
}
