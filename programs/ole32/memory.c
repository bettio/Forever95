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
 * Streams and lock bytes over a block of Global memory (ADR-251). The bytes
 * live in the block, which grows and shrinks to the size written, so the
 * handle GetHGlobalFromStream gives holds them; a block given is taken at its
 * GlobalSize. Clones share the block and keep their own place. The block is
 * freed with the last object on it when asked to be. Neither kind locks a
 * region (STG_E_INVALIDFUNCTION), as Windows' do not.
 *
 * A storage's streams are these streams too, over blocks the storage keeps,
 * with an owner that names them and is told when the last one goes; they
 * have no block to give GetHGlobalFromStream. Lock bytes of ours keep the
 * storage built on them, so that it can be opened again.
 */

#include "ole32.h"

static const IID iid_stream = {0x0000000C, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const IID iid_lock_bytes = {0x0000000A, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

/* The block, shared by a stream and its clones. */
struct Ole32Block
{
    HANDLE handle;
    ULONG size;
    BOOL delete_on_release;
    LONG references;
};

typedef struct Ole32Block Block;

typedef struct Stream
{
    IStream stream;
    LONG references;
    Block *block;
    ULONG position;
    const Ole32StreamOwner *owner;
    void *element;
} Stream;

typedef struct LockBytes
{
    ILockBytes lock_bytes;
    LONG references;
    Block *block;
    void *tree;
    void (*drop_tree)(void *tree);
} LockBytes;

static Block *block_new(HANDLE handle, BOOL delete_on_release);
static void block_release(Block *block);

static void *allocate(ULONG size)
{
    return HeapAlloc(GetProcessHeap(), 0, size);
}

static void release(void *memory)
{
    (void) HeapFree(GetProcessHeap(), 0, memory);
}

static void copy_bytes(void *to, const void *from, ULONG count)
{
    BYTE *out = to;
    const BYTE *in = from;

    while (count-- != 0) {
        *out++ = *in++;
    }
}

Ole32Block *ole32_block_new(void)
{
    return block_new(0, TRUE);
}

void ole32_block_add_ref(Ole32Block *block)
{
    block->references++;
}

ULONG ole32_block_size(const Ole32Block *block)
{
    return block->size;
}

static Block *block_new(HANDLE handle, BOOL delete_on_release)
{
    Block *block = allocate(sizeof(Block));

    if (block == 0) {
        return 0;
    }
    if (handle == 0) {
        handle = GlobalAlloc(GMEM_MOVEABLE | GMEM_SHARE, 0);
        block->size = 0;
    } else {
        block->size = GlobalSize(handle);
    }
    if (handle == 0) {
        release(block);
        return 0;
    }
    block->handle = handle;
    block->delete_on_release = delete_on_release;
    block->references = 1;

    return block;
}

void ole32_block_release(Ole32Block *block)
{
    block_release(block);
}

static void block_release(Block *block)
{
    if (--block->references != 0) {
        return;
    }
    if (block->delete_on_release) {
        (void) GlobalFree(block->handle);
    }
    release(block);
}

static BOOL block_resize(Block *block, ULONG size)
{
    HANDLE moved;

    if (size == block->size) {
        return TRUE;
    }
    moved = GlobalReAlloc(block->handle, size, GMEM_MOVEABLE);
    if (moved == 0) {
        return FALSE;
    }
    block->handle = moved;
    block->size = size;

    return TRUE;
}

/* At most count bytes from offset on; how many there were. */
static ULONG block_read(const Block *block, ULONG offset, void *out, ULONG count)
{
    BYTE *bytes;

    if (offset >= block->size) {
        return 0;
    }
    if (count > block->size - offset) {
        count = block->size - offset;
    }
    bytes = GlobalLock(block->handle);
    if (bytes == 0) {
        return 0;
    }
    copy_bytes(out, bytes + offset, count);
    (void) GlobalUnlock(block->handle);

    return count;
}

static HRESULT block_write(Block *block, ULONG offset, const void *in, ULONG count,
                           ULONG *written_out)
{
    BYTE *bytes;

    *written_out = 0;
    if (count == 0) {
        return S_OK;
    }
    if (offset + count < offset) {
        return STG_E_MEDIUMFULL;
    }
    if (offset + count > block->size && !block_resize(block, offset + count)) {
        return STG_E_MEDIUMFULL;
    }
    bytes = GlobalLock(block->handle);
    if (bytes == 0) {
        return STG_E_MEDIUMFULL;
    }
    copy_bytes(bytes + offset, in, count);
    (void) GlobalUnlock(block->handle);
    *written_out = count;

    return S_OK;
}

ULONG ole32_block_read(const Ole32Block *block, ULONG offset, void *out, ULONG count)
{
    return block_read(block, offset, out, count);
}

HRESULT ole32_block_write(Ole32Block *block, ULONG offset, const void *in, ULONG count)
{
    ULONG written;

    return block_write(block, offset, in, count, &written);
}

static HRESULT block_set_size(Block *block, ULONGLONG size)
{
    if ((size >> 32) != 0) {
        return STG_E_MEDIUMFULL;
    }

    return block_resize(block, (ULONG) size) ? S_OK : STG_E_MEDIUMFULL;
}

static void block_stat(const Block *block, DWORD type, STATSTG *out)
{
    BYTE *bytes = (BYTE *) out;

    for (unsigned int index = 0; index < sizeof(*out); index++) {
        bytes[index] = 0;
    }
    out->type = type;
    out->cbSize = block->size;
}

static Stream *stream_of(IStream *This)
{
    return (Stream *) This;
}

static HRESULT WINAPI stream_query(IStream *This, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &ole32_iid_unknown) || ole_guid_equal(riid, &iid_stream)) {
        *ppvObject = This;
        stream_of(This)->references++;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static ULONG WINAPI stream_add_ref(IStream *This)
{
    return (ULONG) ++stream_of(This)->references;
}

static ULONG WINAPI stream_release(IStream *This)
{
    Stream *stream = stream_of(This);
    LONG left = --stream->references;

    if (left == 0) {
        block_release(stream->block);
        if (stream->owner != 0) {
            stream->owner->release(stream->element);
        }
        release(stream);
    }

    return (ULONG) left;
}

static HRESULT WINAPI stream_read(IStream *This, void *pv, ULONG cb, ULONG *pcbRead)
{
    Stream *stream = stream_of(This);
    ULONG count = block_read(stream->block, stream->position, pv, cb);

    stream->position += count;
    if (pcbRead != 0) {
        *pcbRead = count;
    }

    return S_OK;
}

static HRESULT WINAPI stream_write(IStream *This, const void *pv, ULONG cb, ULONG *pcbWritten)
{
    Stream *stream = stream_of(This);
    ULONG written;
    HRESULT answer = block_write(stream->block, stream->position, pv, cb, &written);

    stream->position += written;
    if (pcbWritten != 0) {
        *pcbWritten = written;
    }

    return answer;
}

/* From the start, the place or the end; before the start, or past 4 GiB, is refused. */
static HRESULT WINAPI stream_seek(IStream *This, LONGLONG dlibMove, DWORD dwOrigin,
                                  ULONGLONG *plibNewPosition)
{
    Stream *stream = stream_of(This);
    LONGLONG base;
    LONGLONG place;

    if (dwOrigin == STREAM_SEEK_SET) {
        base = 0;
    } else if (dwOrigin == STREAM_SEEK_CUR) {
        base = stream->position;
    } else if (dwOrigin == STREAM_SEEK_END) {
        base = stream->block->size;
    } else {
        return STG_E_INVALIDFUNCTION;
    }
    place = base + dlibMove;
    if (place < 0 || (place >> 32) != 0) {
        return STG_E_INVALIDFUNCTION;
    }
    stream->position = (ULONG) place;
    if (plibNewPosition != 0) {
        *plibNewPosition = (ULONGLONG) place;
    }

    return S_OK;
}

static HRESULT WINAPI stream_set_size(IStream *This, ULONGLONG libNewSize)
{
    return block_set_size(stream_of(This)->block, libNewSize);
}

#define COPY_CHUNK 512

static HRESULT WINAPI stream_copy_to(IStream *This, IStream *pstm, ULONGLONG cb,
                                     ULONGLONG *pcbRead, ULONGLONG *pcbWritten)
{
    BYTE chunk[COPY_CHUNK];
    ULONGLONG read_total = 0;
    ULONGLONG written_total = 0;
    HRESULT answer = S_OK;

    if (pstm == 0) {
        return STG_E_INVALIDPOINTER;
    }
    while (read_total < cb) {
        ULONG want = cb - read_total > COPY_CHUNK ? COPY_CHUNK : (ULONG) (cb - read_total);
        ULONG got = 0;
        ULONG put = 0;

        (void) stream_read(This, chunk, want, &got);
        if (got == 0) {
            break;
        }
        read_total += got;
        answer = pstm->lpVtbl->Write(pstm, chunk, got, &put);
        written_total += put;
        if (answer != S_OK) {
            break;
        }
    }
    if (pcbRead != 0) {
        *pcbRead = read_total;
    }
    if (pcbWritten != 0) {
        *pcbWritten = written_total;
    }

    return answer;
}

static HRESULT WINAPI stream_commit(IStream *This, DWORD grfCommitFlags)
{
    (void) This;
    (void) grfCommitFlags;

    return S_OK;
}

static HRESULT WINAPI stream_revert(IStream *This)
{
    (void) This;

    return S_OK;
}

static HRESULT WINAPI stream_lock_region(IStream *This, ULONGLONG libOffset,
                                         ULONGLONG cb, DWORD dwLockType)
{
    (void) This;
    (void) libOffset;
    (void) cb;
    (void) dwLockType;

    return STG_E_INVALIDFUNCTION;
}

static HRESULT WINAPI stream_stat(IStream *This, STATSTG *pstatstg, DWORD grfStatFlag)
{
    Stream *stream = stream_of(This);

    if (pstatstg == 0) {
        return STG_E_INVALIDPOINTER;
    }
    block_stat(stream->block, STGTY_STREAM, pstatstg);
    if (stream->owner != 0) {
        return stream->owner->stat(stream->element, pstatstg, grfStatFlag);
    }

    return S_OK;
}

static HRESULT WINAPI stream_clone(IStream *This, IStream **ppstm);

static const IStreamVtbl stream_methods = {
    stream_query,       stream_add_ref,     stream_release,  stream_read,
    stream_write,       stream_seek,        stream_set_size, stream_copy_to,
    stream_commit,      stream_revert,      stream_lock_region,
    stream_lock_region, stream_stat,        stream_clone,
};

static IStream *stream_new(Block *block, ULONG position)
{
    Stream *stream = allocate(sizeof(Stream));

    if (stream == 0) {
        return 0;
    }
    stream->stream.lpVtbl = &stream_methods;
    stream->references = 1;
    stream->block = block;
    stream->position = position;
    stream->owner = 0;
    stream->element = 0;

    return &stream->stream;
}

IStream *ole32_stream_on_block(Ole32Block *block, const Ole32StreamOwner *owner, void *element)
{
    IStream *made = stream_new(block, 0);

    if (made != 0) {
        Stream *stream = stream_of(made);

        block->references++;
        stream->owner = owner;
        stream->element = element;
        owner->add_ref(element);
    }

    return made;
}

static HRESULT WINAPI stream_clone(IStream *This, IStream **ppstm)
{
    Stream *stream = stream_of(This);
    IStream *clone;

    if (ppstm == 0) {
        return STG_E_INVALIDPOINTER;
    }
    clone = stream_new(stream->block, stream->position);
    *ppstm = clone;
    if (clone == 0) {
        return E_OUTOFMEMORY;
    }
    stream->block->references++;
    if (stream->owner != 0) {
        stream_of(clone)->owner = stream->owner;
        stream_of(clone)->element = stream->element;
        stream->owner->add_ref(stream->element);
    }

    return S_OK;
}

HRESULT WINAPI CreateStreamOnHGlobal(HANDLE hGlobal, BOOL fDeleteOnRelease, IStream **ppstm)
{
    Block *block;

    if (ppstm == 0) {
        return E_INVALIDARG;
    }
    *ppstm = 0;
    block = block_new(hGlobal, fDeleteOnRelease);
    if (block == 0) {
        return E_OUTOFMEMORY;
    }
    *ppstm = stream_new(block, 0);
    if (*ppstm == 0) {
        block->delete_on_release = hGlobal == 0;
        block_release(block);
        return E_OUTOFMEMORY;
    }

    return S_OK;
}

/* Only a stream of ours, and not a storage's, has a block to give. */
HRESULT WINAPI GetHGlobalFromStream(IStream *pstm, HANDLE *phglobal)
{
    if (pstm == 0 || phglobal == 0 || pstm->lpVtbl != &stream_methods ||
        stream_of(pstm)->owner != 0) {
        return E_INVALIDARG;
    }
    *phglobal = stream_of(pstm)->block->handle;

    return S_OK;
}

static LockBytes *lock_bytes_of(ILockBytes *This)
{
    return (LockBytes *) This;
}

static HRESULT WINAPI lock_bytes_query(ILockBytes *This, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &ole32_iid_unknown) || ole_guid_equal(riid, &iid_lock_bytes)) {
        *ppvObject = This;
        lock_bytes_of(This)->references++;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static ULONG WINAPI lock_bytes_add_ref(ILockBytes *This)
{
    return (ULONG) ++lock_bytes_of(This)->references;
}

static ULONG WINAPI lock_bytes_release(ILockBytes *This)
{
    LockBytes *lock_bytes = lock_bytes_of(This);
    LONG left = --lock_bytes->references;

    if (left == 0) {
        if (lock_bytes->drop_tree != 0) {
            lock_bytes->drop_tree(lock_bytes->tree);
        }
        block_release(lock_bytes->block);
        release(lock_bytes);
    }

    return (ULONG) left;
}

static HRESULT WINAPI lock_bytes_read_at(ILockBytes *This, ULONGLONG ulOffset, void *pv,
                                         ULONG cb, ULONG *pcbRead)
{
    ULONG count = (ulOffset >> 32) != 0
                      ? 0
                      : block_read(lock_bytes_of(This)->block, (ULONG) ulOffset, pv, cb);

    if (pcbRead != 0) {
        *pcbRead = count;
    }

    return S_OK;
}

static HRESULT WINAPI lock_bytes_write_at(ILockBytes *This, ULONGLONG ulOffset,
                                          const void *pv, ULONG cb, ULONG *pcbWritten)
{
    ULONG written = 0;
    HRESULT answer = (ulOffset >> 32) != 0 ? STG_E_MEDIUMFULL
                                           : block_write(lock_bytes_of(This)->block,
                                                         (ULONG) ulOffset, pv, cb, &written);

    if (pcbWritten != 0) {
        *pcbWritten = written;
    }

    return answer;
}

static HRESULT WINAPI lock_bytes_flush(ILockBytes *This)
{
    (void) This;

    return S_OK;
}

static HRESULT WINAPI lock_bytes_set_size(ILockBytes *This, ULONGLONG cb)
{
    return block_set_size(lock_bytes_of(This)->block, cb);
}

static HRESULT WINAPI lock_bytes_lock_region(ILockBytes *This, ULONGLONG libOffset,
                                             ULONGLONG cb, DWORD dwLockType)
{
    (void) This;
    (void) libOffset;
    (void) cb;
    (void) dwLockType;

    return STG_E_INVALIDFUNCTION;
}

static HRESULT WINAPI lock_bytes_stat(ILockBytes *This, STATSTG *pstatstg, DWORD grfStatFlag)
{
    (void) grfStatFlag;
    if (pstatstg == 0) {
        return STG_E_INVALIDPOINTER;
    }
    block_stat(lock_bytes_of(This)->block, STGTY_LOCKBYTES, pstatstg);

    return S_OK;
}

static const ILockBytesVtbl lock_bytes_methods = {
    lock_bytes_query,       lock_bytes_add_ref,     lock_bytes_release,
    lock_bytes_read_at,     lock_bytes_write_at,    lock_bytes_flush,
    lock_bytes_set_size,    lock_bytes_lock_region, lock_bytes_lock_region,
    lock_bytes_stat,
};

HRESULT WINAPI CreateILockBytesOnHGlobal(HANDLE hGlobal, BOOL fDeleteOnRelease,
                                         ILockBytes **pplkbyt)
{
    LockBytes *lock_bytes;
    Block *block;

    if (pplkbyt == 0) {
        return E_INVALIDARG;
    }
    *pplkbyt = 0;
    block = block_new(hGlobal, fDeleteOnRelease);
    lock_bytes = block != 0 ? allocate(sizeof(LockBytes)) : 0;
    if (lock_bytes == 0) {
        if (block != 0) {
            block->delete_on_release = hGlobal == 0;
            block_release(block);
        }
        return E_OUTOFMEMORY;
    }
    lock_bytes->lock_bytes.lpVtbl = &lock_bytes_methods;
    lock_bytes->references = 1;
    lock_bytes->block = block;
    lock_bytes->tree = 0;
    lock_bytes->drop_tree = 0;
    *pplkbyt = &lock_bytes->lock_bytes;

    return S_OK;
}

HRESULT WINAPI GetHGlobalFromILockBytes(ILockBytes *plkbyt, HANDLE *phglobal)
{
    if (plkbyt == 0 || phglobal == 0 || plkbyt->lpVtbl != &lock_bytes_methods) {
        return E_INVALIDARG;
    }
    *phglobal = lock_bytes_of(plkbyt)->block->handle;

    return S_OK;
}

void *ole32_lock_bytes_tree(ILockBytes *lock_bytes)
{
    if (lock_bytes == 0 || lock_bytes->lpVtbl != &lock_bytes_methods) {
        return 0;
    }

    return lock_bytes_of(lock_bytes)->tree;
}

BOOL ole32_lock_bytes_keep_tree(ILockBytes *lock_bytes, void *tree, void (*drop_tree)(void *tree))
{
    LockBytes *ours;

    if (lock_bytes == 0 || lock_bytes->lpVtbl != &lock_bytes_methods) {
        return FALSE;
    }
    ours = lock_bytes_of(lock_bytes);
    if (ours->drop_tree != 0 && ours->tree != tree) {
        ours->drop_tree(ours->tree);
    }
    ours->tree = tree;
    ours->drop_tree = drop_tree;

    return TRUE;
}
