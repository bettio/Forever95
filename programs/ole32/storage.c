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
 * Storages kept in memory (ADR-251). A storage made on lock bytes is a tree
 * of elements on the process heap, each stream's bytes in a block of Global
 * memory; no docfile bytes are written to the lock bytes, as nobody here
 * reads them. Lock bytes of ours keep the tree, so a storage opened on them
 * again finds it; on lock bytes of anyone else's the tree lasts as long as
 * its storages do. So does that of a docfile made without a name or lock
 * bytes. Every storage is direct: Commit and Revert do nothing.
 * Names are compared ignoring the case of A to Z (PROVISIONAL).
 */

#include "dll_stub.h"
#include "ole32.h"

/* 31 characters and the NUL. */
#define NAME_CHARS 32

#define STGTY_NONE 0UL

/* What a stream of a storage says it was opened for (PROVISIONAL). */
#define OPEN_MODE (STGM_READWRITE | STGM_SHARE_EXCLUSIVE)

static const IID iid_storage = {0x0000000B, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const IID iid_stream = {0x0000000C, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const IID iid_enum_statstg = {0x0000000D, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

typedef struct Element Element;

struct Element
{
    Element *parent;
    Element *next;
    Element *children;
    OLECHAR name[NAME_CHARS];
    DWORD type;
    CLSID clsid;
    DWORD state_bits;
    FILETIME mtime;
    FILETIME ctime;
    FILETIME atime;
    Ole32Block *block;
    /* One for each object open on it, and one while it is in its parent. */
    LONG holds;
};

typedef struct Storage
{
    IStorage storage;
    LONG references;
    Element *element;
    DWORD mode;
    ILockBytes *lock_bytes;
} Storage;

typedef struct Enumerator
{
    IEnumSTATSTG enumerator;
    LONG references;
    Element *element;
    ULONG position;
} Enumerator;

static void *allocate(ULONG size)
{
    BYTE *memory = HeapAlloc(GetProcessHeap(), 0, size);

    for (ULONG index = 0; memory != 0 && index < size; index++) {
        memory[index] = 0;
    }

    return memory;
}

static void release_memory(void *memory)
{
    (void) HeapFree(GetProcessHeap(), 0, memory);
}

static OLECHAR folded(OLECHAR character)
{
    return character >= 'a' && character <= 'z' ? (OLECHAR) (character - 'a' + 'A') : character;
}

static BOOL same_name(const OLECHAR *left, const OLECHAR *right)
{
    for (; *left != 0 && folded(*left) == folded(*right); left++, right++) {
    }

    return *left == *right || folded(*left) == folded(*right);
}

/* 1 to 31 characters, none of them \ / : or !. */
static BOOL name_valid(const OLECHAR *name)
{
    int length = 0;

    if (name == 0) {
        return FALSE;
    }
    for (; name[length] != 0; length++) {
        OLECHAR character = name[length];

        if (character == '\\' || character == '/' || character == ':' || character == '!' ||
            length == NAME_CHARS - 1) {
            return FALSE;
        }
    }

    return length > 0;
}

static void name_copy(OLECHAR *to, const OLECHAR *from)
{
    int index = 0;

    for (; from[index] != 0 && index < NAME_CHARS - 1; index++) {
        to[index] = from[index];
    }
    to[index] = 0;
}

static OLECHAR *name_for_caller(const OLECHAR *name)
{
    int length = 0;
    OLECHAR *copy;

    while (name[length] != 0) {
        length++;
    }
    copy = CoTaskMemAlloc((ULONG) (length + 1) * sizeof(OLECHAR));
    for (int index = 0; copy != 0 && index <= length; index++) {
        copy[index] = name[index];
    }

    return copy;
}

static Element *element_new(DWORD type, const OLECHAR *name)
{
    Element *element = allocate(sizeof(Element));

    if (element == 0) {
        return 0;
    }
    element->type = type;
    if (name != 0) {
        name_copy(element->name, name);
    }
    if (type == STGTY_STREAM) {
        element->block = ole32_block_new();
        if (element->block == 0) {
            release_memory(element);
            return 0;
        }
    }

    return element;
}

static void element_hold(Element *element)
{
    element->holds++;
}

static void element_drop(Element *element)
{
    Element *child;

    if (--element->holds != 0) {
        return;
    }
    child = element->children;
    while (child != 0) {
        Element *next = child->next;

        child->parent = 0;
        child->next = 0;
        element_drop(child);
        child = next;
    }
    if (element->block != 0) {
        ole32_block_release(element->block);
    }
    release_memory(element);
}

static Element *child_named(const Element *storage, const OLECHAR *name)
{
    for (Element *child = storage->children; child != 0; child = child->next) {
        if (same_name(child->name, name)) {
            return child;
        }
    }

    return 0;
}

/* The child leaves its parent, and goes unless something has it open. */
static void child_remove(Element *storage, Element *child)
{
    Element **link = &storage->children;

    while (*link != 0 && *link != child) {
        link = &(*link)->next;
    }
    if (*link == child) {
        *link = child->next;
        child->next = 0;
        child->parent = 0;
        element_drop(child);
    }
}

/* Added last, so the elements keep the order they were made in (PROVISIONAL). */
static void child_add(Element *storage, Element *child)
{
    Element **link = &storage->children;

    while (*link != 0) {
        link = &(*link)->next;
    }
    *link = child;
    child->parent = storage;
    element_hold(child);
}

static void stream_owner_add_ref(void *element)
{
    element_hold(element);
}

static void stream_owner_release(void *element)
{
    element_drop(element);
}

static HRESULT element_stat(const Element *element, STATSTG *out, DWORD flags, DWORD mode)
{
    if ((flags & STATFLAG_NONAME) == 0 && element->parent != 0) {
        out->pwcsName = name_for_caller(element->name);
        if (out->pwcsName == 0) {
            return E_OUTOFMEMORY;
        }
    }
    out->type = element->type;
    out->mtime = element->mtime;
    out->ctime = element->ctime;
    out->atime = element->atime;
    out->grfMode = mode;
    if (element->type == STGTY_STORAGE) {
        out->clsid = element->clsid;
        out->grfStateBits = element->state_bits;
    } else {
        out->cbSize = ole32_block_size(element->block);
    }

    return S_OK;
}

static HRESULT stream_owner_stat(void *element, STATSTG *out, DWORD flags)
{
    return element_stat(element, out, flags, OPEN_MODE);
}

static const Ole32StreamOwner stream_owner = {
    stream_owner_add_ref,
    stream_owner_release,
    stream_owner_stat,
};

static const IStorageVtbl storage_methods;

/* The mode Stat tells is what it was opened for, not how it was made (Q100OLE, Q119OLE). */
static IStorage *storage_new(Element *element, DWORD mode, ILockBytes *lock_bytes)
{
    Storage *storage = allocate(sizeof(Storage));

    if (storage == 0) {
        return 0;
    }
    storage->storage.lpVtbl = &storage_methods;
    storage->references = 1;
    storage->element = element;
    storage->mode = mode & ~(STGM_CREATE | STGM_DELETEONRELEASE);
    storage->lock_bytes = lock_bytes;
    element_hold(element);
    if (lock_bytes != 0) {
        (void) lock_bytes->lpVtbl->AddRef(lock_bytes);
    }

    return &storage->storage;
}

static Storage *storage_of(IStorage *This)
{
    return (Storage *) This;
}

static HRESULT WINAPI storage_query(IStorage *This, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &ole32_iid_unknown) || ole_guid_equal(riid, &iid_storage)) {
        *ppvObject = This;
        storage_of(This)->references++;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static ULONG WINAPI storage_add_ref(IStorage *This)
{
    return (ULONG) ++storage_of(This)->references;
}

static ULONG WINAPI storage_release(IStorage *This)
{
    Storage *storage = storage_of(This);
    LONG left = --storage->references;

    if (left == 0) {
        ILockBytes *lock_bytes = storage->lock_bytes;

        element_drop(storage->element);
        release_memory(storage);
        if (lock_bytes != 0) {
            (void) lock_bytes->lpVtbl->Release(lock_bytes);
        }
    }

    return (ULONG) left;
}

/*
 * A new child of the type, replacing one of the name when STGM_CREATE asks;
 * held for the caller.
 */
static HRESULT child_create(Element *storage, const OLECHAR *name, DWORD type, DWORD mode,
                            Element **made_out)
{
    Element *old;
    Element *made;

    *made_out = 0;
    if (!name_valid(name)) {
        return STG_E_INVALIDNAME;
    }
    old = child_named(storage, name);
    if (old != 0) {
        if ((mode & STGM_CREATE) == 0) {
            return STG_E_FILEALREADYEXISTS;
        }
        child_remove(storage, old);
    }
    made = element_new(type, name);
    if (made == 0) {
        return STG_E_INSUFFICIENTMEMORY;
    }
    child_add(storage, made);
    *made_out = made;

    return S_OK;
}

static HRESULT WINAPI storage_create_stream(IStorage *This, const OLECHAR *pwcsName,
                                            DWORD grfMode, DWORD reserved1, DWORD reserved2,
                                            IStream **ppstm)
{
    Element *made;
    HRESULT answer;

    (void) reserved1;
    (void) reserved2;
    if (ppstm == 0) {
        return STG_E_INVALIDPOINTER;
    }
    *ppstm = 0;
    answer = child_create(storage_of(This)->element, pwcsName, STGTY_STREAM, grfMode, &made);
    if (answer != S_OK) {
        return answer;
    }
    *ppstm = ole32_stream_on_block(made->block, &stream_owner, made);

    return *ppstm != 0 ? S_OK : STG_E_INSUFFICIENTMEMORY;
}

static HRESULT WINAPI storage_open_stream(IStorage *This, const OLECHAR *pwcsName,
                                          void *reserved1, DWORD grfMode, DWORD reserved2,
                                          IStream **ppstm)
{
    Element *found;

    (void) reserved1;
    (void) grfMode;
    (void) reserved2;
    if (ppstm == 0) {
        return STG_E_INVALIDPOINTER;
    }
    *ppstm = 0;
    if (!name_valid(pwcsName)) {
        return STG_E_INVALIDNAME;
    }
    found = child_named(storage_of(This)->element, pwcsName);
    if (found == 0 || found->type != STGTY_STREAM) {
        return STG_E_FILENOTFOUND;
    }
    *ppstm = ole32_stream_on_block(found->block, &stream_owner, found);

    return *ppstm != 0 ? S_OK : STG_E_INSUFFICIENTMEMORY;
}

static HRESULT WINAPI storage_create_storage(IStorage *This, const OLECHAR *pwcsName,
                                             DWORD grfMode, DWORD dwStgFmt, DWORD reserved2,
                                             IStorage **ppstg)
{
    Element *made;
    HRESULT answer;

    (void) dwStgFmt;
    (void) reserved2;
    if (ppstg == 0) {
        return STG_E_INVALIDPOINTER;
    }
    *ppstg = 0;
    answer = child_create(storage_of(This)->element, pwcsName, STGTY_STORAGE, grfMode, &made);
    if (answer != S_OK) {
        return answer;
    }
    *ppstg = storage_new(made, grfMode, 0);

    return *ppstg != 0 ? S_OK : STG_E_INSUFFICIENTMEMORY;
}

static HRESULT WINAPI storage_open_storage(IStorage *This, const OLECHAR *pwcsName,
                                           IStorage *pstgPriority, DWORD grfMode,
                                           SNB snbExclude, DWORD reserved, IStorage **ppstg)
{
    Element *found;

    (void) pstgPriority;
    (void) snbExclude;
    (void) reserved;
    if (ppstg == 0) {
        return STG_E_INVALIDPOINTER;
    }
    *ppstg = 0;
    if (!name_valid(pwcsName)) {
        return STG_E_INVALIDNAME;
    }
    found = child_named(storage_of(This)->element, pwcsName);
    if (found == 0 || found->type != STGTY_STORAGE) {
        return STG_E_FILENOTFOUND;
    }
    *ppstg = storage_new(found, grfMode, 0);

    return *ppstg != 0 ? S_OK : STG_E_INSUFFICIENTMEMORY;
}

#define COPY_CHUNK 512
#define COPY_MODE (STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE)

static HRESULT copy_element(const Element *element, IStorage *destination, const OLECHAR *name);

static HRESULT copy_children(const Element *storage, IStorage *destination, BOOL streams,
                             BOOL storages, SNB excluded)
{
    for (const Element *child = storage->children; child != 0; child = child->next) {
        BOOL skip = (child->type == STGTY_STREAM && !streams) ||
                    (child->type == STGTY_STORAGE && !storages);
        HRESULT answer;

        for (SNB name = excluded; !skip && name != 0 && *name != 0; name++) {
            skip = same_name(*name, child->name);
        }
        if (skip) {
            continue;
        }
        answer = copy_element(child, destination, child->name);
        if (answer != S_OK) {
            return answer;
        }
    }

    return S_OK;
}

/* Through the destination's own methods, so that any storage can take the copy. */
static HRESULT copy_element(const Element *element, IStorage *destination, const OLECHAR *name)
{
    HRESULT answer;

    if (element->type == STGTY_STREAM) {
        IStream *stream = 0;
        BYTE chunk[COPY_CHUNK];
        ULONG size = ole32_block_size(element->block);

        answer = destination->lpVtbl->CreateStream(destination, name, COPY_MODE, 0, 0, &stream);
        for (ULONG offset = 0; answer == S_OK && offset < size;) {
            ULONG count = ole32_block_read(element->block, offset, chunk, COPY_CHUNK);
            ULONG written = 0;

            answer = stream->lpVtbl->Write(stream, chunk, count, &written);
            offset += count;
        }
        if (stream != 0) {
            (void) stream->lpVtbl->Release(stream);
        }
        return answer;
    }

    IStorage *storage = 0;

    answer = destination->lpVtbl->CreateStorage(destination, name, COPY_MODE, 0, 0, &storage);
    if (answer == S_OK) {
        (void) storage->lpVtbl->SetClass(storage, &element->clsid);
        (void) storage->lpVtbl->SetStateBits(storage, element->state_bits, 0xFFFFFFFFUL);
        answer = copy_children(element, storage, TRUE, TRUE, 0);
        (void) storage->lpVtbl->Release(storage);
    }

    return answer;
}

/* Whether a storage of ours is the element or below it, where a copy would never end. */
static BOOL inside(const IStorage *destination, const Element *element)
{
    if (destination->lpVtbl != &storage_methods) {
        return FALSE;
    }
    for (const Element *at = ((const Storage *) destination)->element; at != 0; at = at->parent) {
        if (at == element) {
            return TRUE;
        }
    }

    return FALSE;
}

static HRESULT WINAPI storage_copy_to(IStorage *This, DWORD ciidExclude, const IID *rgiidExclude,
                                      SNB snbExclude, IStorage *pstgDest)
{
    const Element *element = storage_of(This)->element;
    BOOL streams = TRUE;
    BOOL storages = TRUE;

    if (pstgDest == 0) {
        return STG_E_INVALIDPOINTER;
    }
    if (inside(pstgDest, element)) {
        return STG_E_ACCESSDENIED;
    }
    for (DWORD index = 0; rgiidExclude != 0 && index < ciidExclude; index++) {
        if (ole_guid_equal(&rgiidExclude[index], &iid_stream)) {
            streams = FALSE;
        }
        if (ole_guid_equal(&rgiidExclude[index], &iid_storage)) {
            storages = FALSE;
        }
    }
    (void) pstgDest->lpVtbl->SetClass(pstgDest, &element->clsid);

    return copy_children(element, pstgDest, streams, storages, snbExclude);
}

static HRESULT WINAPI storage_move_element_to(IStorage *This, const OLECHAR *pwcsName,
                                              IStorage *pstgDest, const OLECHAR *pwcsNewName,
                                              DWORD grfFlags)
{
    Element *storage = storage_of(This)->element;
    Element *found;
    HRESULT answer;

    if (pstgDest == 0) {
        return STG_E_INVALIDPOINTER;
    }
    if (!name_valid(pwcsName) || !name_valid(pwcsNewName)) {
        return STG_E_INVALIDNAME;
    }
    found = child_named(storage, pwcsName);
    if (found == 0) {
        return STG_E_FILENOTFOUND;
    }
    if (inside(pstgDest, found)) {
        return STG_E_ACCESSDENIED;
    }
    answer = copy_element(found, pstgDest, pwcsNewName);
    if (answer == S_OK && grfFlags == STGMOVE_MOVE) {
        child_remove(storage, found);
    }

    return answer;
}

static HRESULT WINAPI storage_commit(IStorage *This, DWORD grfCommitFlags)
{
    (void) This;
    (void) grfCommitFlags;

    return S_OK;
}

static HRESULT WINAPI storage_revert(IStorage *This)
{
    (void) This;

    return S_OK;
}

static const IEnumSTATSTGVtbl enumerator_methods;

static IEnumSTATSTG *enumerator_new(Element *element, ULONG position)
{
    Enumerator *enumerator = allocate(sizeof(Enumerator));

    if (enumerator == 0) {
        return 0;
    }
    enumerator->enumerator.lpVtbl = &enumerator_methods;
    enumerator->references = 1;
    enumerator->element = element;
    enumerator->position = position;
    element_hold(element);

    return &enumerator->enumerator;
}

static HRESULT WINAPI storage_enum_elements(IStorage *This, DWORD reserved1, void *reserved2,
                                            DWORD reserved3, IEnumSTATSTG **ppenum)
{
    (void) reserved1;
    (void) reserved2;
    (void) reserved3;
    if (ppenum == 0) {
        return STG_E_INVALIDPOINTER;
    }
    *ppenum = enumerator_new(storage_of(This)->element, 0);

    return *ppenum != 0 ? S_OK : STG_E_INSUFFICIENTMEMORY;
}

static HRESULT WINAPI storage_destroy_element(IStorage *This, const OLECHAR *pwcsName)
{
    Element *storage = storage_of(This)->element;
    Element *found;

    if (!name_valid(pwcsName)) {
        return STG_E_INVALIDNAME;
    }
    found = child_named(storage, pwcsName);
    if (found == 0) {
        return STG_E_FILENOTFOUND;
    }
    child_remove(storage, found);

    return S_OK;
}

static HRESULT WINAPI storage_rename_element(IStorage *This, const OLECHAR *pwcsOldName,
                                             const OLECHAR *pwcsNewName)
{
    Element *storage = storage_of(This)->element;
    Element *found;

    if (!name_valid(pwcsOldName) || !name_valid(pwcsNewName)) {
        return STG_E_INVALIDNAME;
    }
    found = child_named(storage, pwcsOldName);
    if (found == 0) {
        return STG_E_FILENOTFOUND;
    }
    if (child_named(storage, pwcsNewName) != 0) {
        return STG_E_FILEALREADYEXISTS;
    }
    name_copy(found->name, pwcsNewName);

    return S_OK;
}

/* A NULL name is the storage itself. */
static HRESULT WINAPI storage_set_element_times(IStorage *This, const OLECHAR *pwcsName,
                                                const FILETIME *pctime, const FILETIME *patime,
                                                const FILETIME *pmtime)
{
    Element *element = storage_of(This)->element;

    if (pwcsName != 0) {
        element = child_named(element, pwcsName);
        if (element == 0) {
            return STG_E_FILENOTFOUND;
        }
    }
    if (pctime != 0) {
        element->ctime = *pctime;
    }
    if (patime != 0) {
        element->atime = *patime;
    }
    if (pmtime != 0) {
        element->mtime = *pmtime;
    }

    return S_OK;
}

static HRESULT WINAPI storage_set_class(IStorage *This, REFCLSID clsid)
{
    if (clsid == 0) {
        return STG_E_INVALIDPOINTER;
    }
    storage_of(This)->element->clsid = *clsid;

    return S_OK;
}

static HRESULT WINAPI storage_set_state_bits(IStorage *This, DWORD grfStateBits, DWORD grfMask)
{
    Element *element = storage_of(This)->element;

    element->state_bits = (element->state_bits & ~grfMask) | (grfStateBits & grfMask);

    return S_OK;
}

/* The root, which no storage holds, has no name (PROVISIONAL). */
static HRESULT WINAPI storage_stat(IStorage *This, STATSTG *pstatstg, DWORD grfStatFlag)
{
    Storage *storage = storage_of(This);
    BYTE *bytes = (BYTE *) pstatstg;

    if (pstatstg == 0) {
        return STG_E_INVALIDPOINTER;
    }
    for (unsigned int index = 0; index < sizeof(*pstatstg); index++) {
        bytes[index] = 0;
    }

    return element_stat(storage->element, pstatstg, grfStatFlag, storage->mode);
}

static const IStorageVtbl storage_methods = {
    storage_query,
    storage_add_ref,
    storage_release,
    storage_create_stream,
    storage_open_stream,
    storage_create_storage,
    storage_open_storage,
    storage_copy_to,
    storage_move_element_to,
    storage_commit,
    storage_revert,
    storage_enum_elements,
    storage_destroy_element,
    storage_rename_element,
    storage_set_element_times,
    storage_set_class,
    storage_set_state_bits,
    storage_stat,
};

static Enumerator *enumerator_of(IEnumSTATSTG *This)
{
    return (Enumerator *) This;
}

static HRESULT WINAPI enumerator_query(IEnumSTATSTG *This, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &ole32_iid_unknown) || ole_guid_equal(riid, &iid_enum_statstg)) {
        *ppvObject = This;
        enumerator_of(This)->references++;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static ULONG WINAPI enumerator_add_ref(IEnumSTATSTG *This)
{
    return (ULONG) ++enumerator_of(This)->references;
}

static ULONG WINAPI enumerator_release(IEnumSTATSTG *This)
{
    Enumerator *enumerator = enumerator_of(This);
    LONG left = --enumerator->references;

    if (left == 0) {
        element_drop(enumerator->element);
        release_memory(enumerator);
    }

    return (ULONG) left;
}

static const Element *child_at(const Element *storage, ULONG position)
{
    const Element *child = storage->children;

    while (child != 0 && position-- != 0) {
        child = child->next;
    }

    return child;
}

static HRESULT WINAPI enumerator_next(IEnumSTATSTG *This, ULONG celt, STATSTG *rgelt,
                                      ULONG *pceltFetched)
{
    Enumerator *enumerator = enumerator_of(This);
    ULONG fetched = 0;

    if (rgelt == 0) {
        return STG_E_INVALIDPOINTER;
    }
    while (fetched < celt) {
        const Element *child = child_at(enumerator->element, enumerator->position);
        BYTE *bytes = (BYTE *) &rgelt[fetched];

        if (child == 0) {
            break;
        }
        for (unsigned int index = 0; index < sizeof(STATSTG); index++) {
            bytes[index] = 0;
        }
        if (element_stat(child, &rgelt[fetched], STATFLAG_DEFAULT, 0) != S_OK) {
            break;
        }
        enumerator->position++;
        fetched++;
    }
    if (pceltFetched != 0) {
        *pceltFetched = fetched;
    }

    return fetched == celt ? S_OK : S_FALSE;
}

static HRESULT WINAPI enumerator_skip(IEnumSTATSTG *This, ULONG celt)
{
    Enumerator *enumerator = enumerator_of(This);

    while (celt != 0 && child_at(enumerator->element, enumerator->position) != 0) {
        enumerator->position++;
        celt--;
    }

    return celt == 0 ? S_OK : S_FALSE;
}

static HRESULT WINAPI enumerator_reset(IEnumSTATSTG *This)
{
    enumerator_of(This)->position = 0;

    return S_OK;
}

static HRESULT WINAPI enumerator_clone(IEnumSTATSTG *This, IEnumSTATSTG **ppenum)
{
    Enumerator *enumerator = enumerator_of(This);

    if (ppenum == 0) {
        return STG_E_INVALIDPOINTER;
    }
    *ppenum = enumerator_new(enumerator->element, enumerator->position);

    return *ppenum != 0 ? S_OK : STG_E_INSUFFICIENTMEMORY;
}

static const IEnumSTATSTGVtbl enumerator_methods = {
    enumerator_query, enumerator_add_ref, enumerator_release, enumerator_next,
    enumerator_skip,  enumerator_reset,   enumerator_clone,
};

/* What lock bytes of ours do when they go: the tree goes with them unless a storage has it. */
static void drop_tree(void *tree)
{
    element_drop(tree);
}

HRESULT WINAPI StgCreateDocfileOnILockBytes(ILockBytes *plkbyt, DWORD grfMode, DWORD reserved,
                                            IStorage **ppstgOpen)
{
    Element *root;
    BOOL ours;

    (void) reserved;
    if (plkbyt == 0 || ppstgOpen == 0) {
        return STG_E_INVALIDPOINTER;
    }
    *ppstgOpen = 0;
    if ((grfMode & STGM_CREATE) == 0) {
        STATSTG stat;

        stat.cbSize = 0;
        if (ole32_lock_bytes_tree(plkbyt) != 0 ||
            (plkbyt->lpVtbl->Stat(plkbyt, &stat, STATFLAG_NONAME) == S_OK && stat.cbSize != 0)) {
            return STG_E_FILEALREADYEXISTS;
        }
    }
    root = element_new(STGTY_STORAGE, 0);
    if (root == 0) {
        return STG_E_INSUFFICIENTMEMORY;
    }
    *ppstgOpen = storage_new(root, grfMode, plkbyt);
    if (*ppstgOpen == 0) {
        release_memory(root);
        return STG_E_INSUFFICIENTMEMORY;
    }
    element_hold(root);
    ours = ole32_lock_bytes_keep_tree(plkbyt, root, drop_tree);
    if (!ours) {
        element_drop(root);
    }

    return S_OK;
}

/*
 * One with no name that goes with its last storage is how a program passes data
 * on within itself: a tree in memory does. STAND-IN until docfiles are written
 * to disk: on Windows 95 it is a file in the temporary folder for as long, and
 * Stat gives its path (Q119OLE docfile). One that is to stay is refused as one
 * with a name is, for nobody would find it.
 */
HRESULT WINAPI StgCreateDocfile(const OLECHAR *pwcsName, DWORD grfMode, DWORD reserved,
                                IStorage **ppstgOpen)
{
    static unsigned char said;
    Element *root;

    (void) reserved;
    if (ppstgOpen == 0) {
        return STG_E_INVALIDPOINTER;
    }
    *ppstgOpen = 0;
    if ((grfMode & (STGM_WRITE | STGM_READWRITE)) == 0) {
        return STG_E_INVALIDFLAG;
    }
    if (pwcsName != 0 || (grfMode & STGM_DELETEONRELEASE) == 0) {
        dll_stub_said("OLE32!StgCreateDocfile", &said);
        return E_NOTIMPL;
    }
    root = element_new(STGTY_STORAGE, 0);
    if (root == 0) {
        return STG_E_INSUFFICIENTMEMORY;
    }
    *ppstgOpen = storage_new(root, grfMode, 0);
    if (*ppstgOpen == 0) {
        release_memory(root);
        return STG_E_INSUFFICIENTMEMORY;
    }

    return S_OK;
}

/* Lock bytes that hold no tree of ours are taken as a file that is not a storage (PROVISIONAL). */
HRESULT WINAPI StgOpenStorageOnILockBytes(ILockBytes *plkbyt, IStorage *pstgPriority,
                                          DWORD grfMode, SNB snbExclude, DWORD reserved,
                                          IStorage **ppstgOpen)
{
    Element *root;

    (void) pstgPriority;
    (void) snbExclude;
    (void) reserved;
    if (plkbyt == 0 || ppstgOpen == 0) {
        return STG_E_INVALIDPOINTER;
    }
    *ppstgOpen = 0;
    root = ole32_lock_bytes_tree(plkbyt);
    if (root == 0) {
        return STG_E_FILEALREADYEXISTS;
    }
    *ppstgOpen = storage_new(root, grfMode, plkbyt);

    return *ppstgOpen != 0 ? S_OK : STG_E_INSUFFICIENTMEMORY;
}

HRESULT WINAPI StgIsStorageILockBytes(ILockBytes *plkbyt)
{
    if (plkbyt == 0) {
        return STG_E_INVALIDPOINTER;
    }

    return ole32_lock_bytes_tree(plkbyt) != 0 ? S_OK : S_FALSE;
}
