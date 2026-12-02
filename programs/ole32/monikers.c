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
 * Monikers, the running object table and bind contexts (ADR-251), as far as
 * a document that registers its file needs them: file, item and generic
 * composite monikers that name, compare, hash and compose; the process's own
 * table of running objects, which holds what is registered in it; and bind
 * contexts that keep objects and parameters. Nothing is ever bound that the
 * table does not hold, and a moniker is never saved (PROVISIONAL).
 */

#include "ole32.h"

#define RUNNING_MAX 32
#define BOUND_MAX 16
#define PARAMETERS_MAX 8
#define KEY_CHARS 32

#define MK_E_NOTBOUND ((HRESULT) 0x800401E9UL)

typedef enum
{
    KindFile,
    KindItem,
    KindComposite,
} moniker_kind_t;

typedef struct Moniker
{
    IMoniker moniker;
    LONG references;
    moniker_kind_t kind;
    OLECHAR *name;
    OLECHAR *delimiter;
    IMoniker *left;
    IMoniker *right;
} Moniker;

static const IID iid_persist = {0x0000010C, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const IID iid_persist_stream = {0x00000109, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const IID iid_moniker = {0x0000000F, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const IID iid_running_object_table = {0x00000010, 0, 0,
                                             {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const IID iid_bind_context = {0x0000000E, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const IID iid_enum_moniker = {0x00000102, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const CLSID file_moniker_class = {0x00000303, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const CLSID item_moniker_class = {0x00000304, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const CLSID composite_moniker_class = {0x00000309, 0, 0,
                                              {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

static ULONG wide_length(const OLECHAR *text)
{
    ULONG length = 0;

    while (text != 0 && text[length] != 0) {
        length++;
    }

    return length;
}

/* Two pieces joined in task memory, or NULL. */
static OLECHAR *wide_join(const OLECHAR *first, const OLECHAR *second)
{
    ULONG first_length = wide_length(first);
    ULONG second_length = wide_length(second);
    OLECHAR *joined = CoTaskMemAlloc((first_length + second_length + 1) * sizeof(OLECHAR));

    if (joined == 0) {
        return 0;
    }
    for (ULONG index = 0; index < first_length; index++) {
        joined[index] = first[index];
    }
    for (ULONG index = 0; index < second_length; index++) {
        joined[first_length + index] = second[index];
    }
    joined[first_length + second_length] = 0;

    return joined;
}

static OLECHAR folded(OLECHAR character)
{
    return character >= 'a' && character <= 'z' ? (OLECHAR) (character - 'a' + 'A') : character;
}

static BOOL same_ignoring_case(const OLECHAR *left, const OLECHAR *right)
{
    if (left == 0 || right == 0) {
        return left == right;
    }
    for (; *left != 0 && folded(*left) == folded(*right); left++, right++) {
    }

    return folded(*left) == folded(*right);
}

static const IMonikerVtbl moniker_methods;

static Moniker *ours(IMoniker *moniker)
{
    return moniker != 0 && moniker->lpVtbl == &moniker_methods ? (Moniker *) moniker : 0;
}

static Moniker *moniker_new(moniker_kind_t kind)
{
    Moniker *moniker = HeapAlloc(GetProcessHeap(), 0, sizeof(Moniker));

    if (moniker != 0) {
        moniker->moniker.lpVtbl = &moniker_methods;
        moniker->references = 1;
        moniker->kind = kind;
        moniker->name = 0;
        moniker->delimiter = 0;
        moniker->left = 0;
        moniker->right = 0;
    }

    return moniker;
}

static HRESULT WINAPI moniker_query(IMoniker *This, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &ole32_iid_unknown) || ole_guid_equal(riid, &iid_persist) ||
        ole_guid_equal(riid, &iid_persist_stream) || ole_guid_equal(riid, &iid_moniker)) {
        *ppvObject = This;
        ((Moniker *) This)->references++;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static ULONG WINAPI moniker_add_ref(IMoniker *This)
{
    return (ULONG) ++((Moniker *) This)->references;
}

static ULONG WINAPI moniker_release(IMoniker *This)
{
    Moniker *moniker = (Moniker *) This;
    LONG left = --moniker->references;

    if (left == 0) {
        CoTaskMemFree(moniker->name);
        CoTaskMemFree(moniker->delimiter);
        if (moniker->left != 0) {
            (void) moniker->left->lpVtbl->Release(moniker->left);
        }
        if (moniker->right != 0) {
            (void) moniker->right->lpVtbl->Release(moniker->right);
        }
        (void) HeapFree(GetProcessHeap(), 0, moniker);
    }

    return (ULONG) left;
}

static HRESULT WINAPI moniker_get_class_id(IMoniker *This, CLSID *pClassID)
{
    const Moniker *moniker = (const Moniker *) This;

    if (pClassID == 0) {
        return E_POINTER;
    }
    *pClassID = moniker->kind == KindFile   ? file_moniker_class
                : moniker->kind == KindItem ? item_moniker_class
                                            : composite_moniker_class;

    return S_OK;
}

static HRESULT WINAPI moniker_is_dirty(IMoniker *This)
{
    (void) This;

    return S_FALSE;
}

static HRESULT WINAPI moniker_load(IMoniker *This, IStream *pStm)
{
    (void) This;
    (void) pStm;

    return E_NOTIMPL;
}

static HRESULT WINAPI moniker_save(IMoniker *This, IStream *pStm, BOOL fClearDirty)
{
    (void) This;
    (void) pStm;
    (void) fClearDirty;

    return E_NOTIMPL;
}

static HRESULT WINAPI moniker_get_size_max(IMoniker *This, ULONGLONG *pcbSize)
{
    (void) This;
    (void) pcbSize;

    return E_NOTIMPL;
}

static IRunningObjectTable running_table;

/* Only what the running object table holds can be bound. */
static HRESULT WINAPI moniker_bind_to_object(IMoniker *This, IBindCtx *pbc, IMoniker *pmkToLeft,
                                             REFIID riidResult, void **ppvResult)
{
    IUnknown *object = 0;
    HRESULT answer;

    (void) pbc;
    (void) pmkToLeft;
    if (ppvResult == 0) {
        return E_POINTER;
    }
    *ppvResult = 0;
    answer = running_table.lpVtbl->GetObject(&running_table, This, &object);
    if (answer != S_OK) {
        return answer;
    }
    answer = object->lpVtbl->QueryInterface(object, riidResult, ppvResult);
    (void) object->lpVtbl->Release(object);

    return answer;
}

static HRESULT WINAPI moniker_bind_to_storage(IMoniker *This, IBindCtx *pbc, IMoniker *pmkToLeft,
                                              REFIID riid, void **ppvObj)
{
    (void) This;
    (void) pbc;
    (void) pmkToLeft;
    (void) riid;
    if (ppvObj != 0) {
        *ppvObj = 0;
    }

    return MK_E_NOSTORAGE;
}

static HRESULT WINAPI moniker_reduce(IMoniker *This, IBindCtx *pbc, DWORD dwReduceHowFar,
                                     IMoniker **ppmkToLeft, IMoniker **ppmkReduced)
{
    (void) pbc;
    (void) dwReduceHowFar;
    (void) ppmkToLeft;
    if (ppmkReduced == 0) {
        return E_POINTER;
    }
    *ppmkReduced = This;
    (void) This->lpVtbl->AddRef(This);

    return MK_S_REDUCED_TO_SELF;
}

static HRESULT WINAPI moniker_compose_with(IMoniker *This, IMoniker *pmkRight,
                                           BOOL fOnlyIfNotGeneric, IMoniker **ppmkComposite)
{
    if (ppmkComposite == 0) {
        return E_POINTER;
    }
    *ppmkComposite = 0;
    if (fOnlyIfNotGeneric) {
        return MK_E_NEEDGENERIC;
    }

    return CreateGenericComposite(This, pmkRight, ppmkComposite);
}

/* Only a composite has parts to enumerate, and none here is asked to (PROVISIONAL). */
static HRESULT WINAPI moniker_enum(IMoniker *This, BOOL fForward, IEnumMoniker **ppenumMoniker)
{
    (void) fForward;
    if (ppenumMoniker == 0) {
        return E_POINTER;
    }
    *ppenumMoniker = 0;

    return ((Moniker *) This)->kind == KindComposite ? E_NOTIMPL : S_OK;
}

static HRESULT WINAPI moniker_is_equal(IMoniker *This, IMoniker *pmkOtherMoniker)
{
    const Moniker *moniker = (const Moniker *) This;
    const Moniker *other = ours(pmkOtherMoniker);

    if (other == 0 || other->kind != moniker->kind) {
        return S_FALSE;
    }
    if (moniker->kind == KindComposite) {
        return moniker->left->lpVtbl->IsEqual(moniker->left, other->left) == S_OK &&
                       moniker->right->lpVtbl->IsEqual(moniker->right, other->right) == S_OK
                   ? S_OK
                   : S_FALSE;
    }

    return same_ignoring_case(moniker->name, other->name) ? S_OK : S_FALSE;
}

static HRESULT WINAPI moniker_hash(IMoniker *This, DWORD *pdwHash)
{
    const Moniker *moniker = (const Moniker *) This;
    DWORD hash = 0;

    if (pdwHash == 0) {
        return E_POINTER;
    }
    if (moniker->kind == KindComposite) {
        DWORD left = 0;
        DWORD right = 0;

        (void) moniker->left->lpVtbl->Hash(moniker->left, &left);
        (void) moniker->right->lpVtbl->Hash(moniker->right, &right);
        hash = left ^ right;
    } else {
        for (const OLECHAR *at = moniker->name; at != 0 && *at != 0; at++) {
            hash = hash * 31 + folded(*at);
        }
    }
    *pdwHash = hash;

    return S_OK;
}

static HRESULT WINAPI moniker_is_running(IMoniker *This, IBindCtx *pbc, IMoniker *pmkToLeft,
                                         IMoniker *pmkNewlyRunning)
{
    (void) pbc;
    (void) pmkToLeft;
    if (pmkNewlyRunning != 0 && moniker_is_equal(This, pmkNewlyRunning) == S_OK) {
        return S_OK;
    }

    return running_table.lpVtbl->IsRunning(&running_table, This);
}

static HRESULT WINAPI moniker_get_time(IMoniker *This, IBindCtx *pbc, IMoniker *pmkToLeft,
                                       FILETIME *pFileTime)
{
    (void) pbc;
    (void) pmkToLeft;

    return running_table.lpVtbl->GetTimeOfLastChange(&running_table, This, pFileTime);
}

static HRESULT WINAPI moniker_inverse(IMoniker *This, IMoniker **ppmk)
{
    (void) This;
    if (ppmk != 0) {
        *ppmk = 0;
    }

    return MK_E_NOINVERSE;
}

static HRESULT WINAPI moniker_common_prefix(IMoniker *This, IMoniker *pmkOther,
                                            IMoniker **ppmkPrefix)
{
    (void) This;
    (void) pmkOther;
    if (ppmkPrefix != 0) {
        *ppmkPrefix = 0;
    }

    return MK_E_NOPREFIX;
}

static HRESULT WINAPI moniker_relative_path(IMoniker *This, IMoniker *pmkOther,
                                            IMoniker **ppmkRelPath)
{
    (void) This;
    (void) pmkOther;
    if (ppmkRelPath != 0) {
        *ppmkRelPath = 0;
    }

    return E_NOTIMPL;
}

/* A file's path; an item's delimiter and name; a composite's two in turn. */
static HRESULT WINAPI moniker_get_display_name(IMoniker *This, IBindCtx *pbc,
                                               IMoniker *pmkToLeft, OLECHAR **ppszDisplayName)
{
    const Moniker *moniker = (const Moniker *) This;

    (void) pmkToLeft;
    if (ppszDisplayName == 0) {
        return E_POINTER;
    }
    *ppszDisplayName = 0;
    if (moniker->kind == KindComposite) {
        OLECHAR *left = 0;
        OLECHAR *right = 0;
        HRESULT answer = moniker->left->lpVtbl->GetDisplayName(moniker->left, pbc, 0, &left);

        if (answer == S_OK) {
            answer = moniker->right->lpVtbl->GetDisplayName(moniker->right, pbc, 0, &right);
        }
        if (answer == S_OK) {
            *ppszDisplayName = wide_join(left, right);
            answer = *ppszDisplayName != 0 ? S_OK : E_OUTOFMEMORY;
        }
        CoTaskMemFree(left);
        CoTaskMemFree(right);
        return answer;
    }
    *ppszDisplayName = wide_join(moniker->delimiter, moniker->name);

    return *ppszDisplayName != 0 ? S_OK : E_OUTOFMEMORY;
}

static HRESULT WINAPI moniker_parse_display_name(IMoniker *This, IBindCtx *pbc,
                                                 IMoniker *pmkToLeft, OLECHAR *pszDisplayName,
                                                 ULONG *pchEaten, IMoniker **ppmkOut)
{
    (void) This;
    (void) pbc;
    (void) pmkToLeft;
    (void) pszDisplayName;
    if (pchEaten != 0) {
        *pchEaten = 0;
    }
    if (ppmkOut != 0) {
        *ppmkOut = 0;
    }

    return MK_E_SYNTAX;
}

static HRESULT WINAPI moniker_is_system(IMoniker *This, DWORD *pdwMksys)
{
    const Moniker *moniker = (const Moniker *) This;

    if (pdwMksys == 0) {
        return E_POINTER;
    }
    *pdwMksys = moniker->kind == KindFile   ? MKSYS_FILEMONIKER
                : moniker->kind == KindItem ? MKSYS_ITEMMONIKER
                                            : MKSYS_GENERICCOMPOSITE;

    return S_OK;
}

static const IMonikerVtbl moniker_methods = {
    moniker_query,           moniker_add_ref,        moniker_release,
    moniker_get_class_id,    moniker_is_dirty,       moniker_load,
    moniker_save,            moniker_get_size_max,   moniker_bind_to_object,
    moniker_bind_to_storage, moniker_reduce,         moniker_compose_with,
    moniker_enum,            moniker_is_equal,       moniker_hash,
    moniker_is_running,      moniker_get_time,       moniker_inverse,
    moniker_common_prefix,   moniker_relative_path,  moniker_get_display_name,
    moniker_parse_display_name, moniker_is_system,
};

HRESULT WINAPI CreateFileMoniker(OLECHAR *lpszPathName, IMoniker **ppmk)
{
    Moniker *moniker;

    if (ppmk == 0) {
        return E_INVALIDARG;
    }
    *ppmk = 0;
    if (lpszPathName == 0) {
        return MK_E_SYNTAX;
    }
    moniker = moniker_new(KindFile);
    if (moniker != 0) {
        moniker->name = wide_join(lpszPathName, 0);
    }
    if (moniker == 0 || moniker->name == 0) {
        if (moniker != 0) {
            (void) HeapFree(GetProcessHeap(), 0, moniker);
        }
        return E_OUTOFMEMORY;
    }
    *ppmk = &moniker->moniker;

    return S_OK;
}

HRESULT WINAPI CreateItemMoniker(OLECHAR *lpszDelim, OLECHAR *lpszItem, IMoniker **ppmk)
{
    Moniker *moniker;

    if (ppmk == 0) {
        return E_INVALIDARG;
    }
    *ppmk = 0;
    moniker = moniker_new(KindItem);
    if (moniker != 0) {
        moniker->name = wide_join(lpszItem, 0);
        moniker->delimiter = wide_join(lpszDelim, 0);
    }
    if (moniker == 0 || moniker->name == 0 || moniker->delimiter == 0) {
        if (moniker != 0) {
            moniker_release(&moniker->moniker);
        }
        return E_OUTOFMEMORY;
    }
    *ppmk = &moniker->moniker;

    return S_OK;
}

/* Either part alone when the other is NULL. */
HRESULT WINAPI CreateGenericComposite(IMoniker *pmkFirst, IMoniker *pmkRest,
                                      IMoniker **ppmkComposite)
{
    Moniker *moniker;

    if (ppmkComposite == 0) {
        return E_INVALIDARG;
    }
    *ppmkComposite = 0;
    if (pmkFirst == 0 || pmkRest == 0) {
        IMoniker *alone = pmkFirst != 0 ? pmkFirst : pmkRest;

        if (alone != 0) {
            (void) alone->lpVtbl->AddRef(alone);
        }
        *ppmkComposite = alone;
        return S_OK;
    }
    moniker = moniker_new(KindComposite);
    if (moniker == 0) {
        return E_OUTOFMEMORY;
    }
    moniker->left = pmkFirst;
    moniker->right = pmkRest;
    (void) pmkFirst->lpVtbl->AddRef(pmkFirst);
    (void) pmkRest->lpVtbl->AddRef(pmkRest);
    *ppmkComposite = &moniker->moniker;

    return S_OK;
}

typedef struct Running
{
    DWORD cookie;
    IUnknown *object;
    IMoniker *name;
    FILETIME changed;
} Running;

static Running running[RUNNING_MAX];
static DWORD next_running_cookie = 1;

static Running *running_named(IMoniker *name)
{
    for (int index = 0; index < RUNNING_MAX; index++) {
        if (running[index].cookie != 0 &&
            running[index].name->lpVtbl->IsEqual(running[index].name, name) == S_OK) {
            return &running[index];
        }
    }

    return 0;
}

static Running *running_of(DWORD cookie)
{
    for (int index = 0; index < RUNNING_MAX && cookie != 0; index++) {
        if (running[index].cookie == cookie) {
            return &running[index];
        }
    }

    return 0;
}

static HRESULT WINAPI table_query(IRunningObjectTable *This, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &ole32_iid_unknown) ||
        ole_guid_equal(riid, &iid_running_object_table)) {
        *ppvObject = This;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

/* The process's one table, never freed. */
static ULONG WINAPI table_add_ref(IRunningObjectTable *This)
{
    (void) This;

    return 1;
}

static ULONG WINAPI table_release(IRunningObjectTable *This)
{
    (void) This;

    return 1;
}

/* Held until revoked; a name registered again is registered again, and said so. */
static HRESULT WINAPI table_register(IRunningObjectTable *This, DWORD grfFlags,
                                     IUnknown *punkObject, IMoniker *pmkObjectName,
                                     DWORD *pdwRegister)
{
    Running *free_slot = 0;
    BOOL again;

    (void) This;
    (void) grfFlags;
    if (pdwRegister == 0 || punkObject == 0 || pmkObjectName == 0) {
        return E_INVALIDARG;
    }
    *pdwRegister = 0;
    for (int index = 0; index < RUNNING_MAX && free_slot == 0; index++) {
        if (running[index].cookie == 0) {
            free_slot = &running[index];
        }
    }
    if (free_slot == 0) {
        return E_OUTOFMEMORY;
    }
    again = running_named(pmkObjectName) != 0;
    free_slot->cookie = next_running_cookie++;
    free_slot->object = punkObject;
    free_slot->name = pmkObjectName;
    free_slot->changed.dwLowDateTime = 0;
    free_slot->changed.dwHighDateTime = 0;
    (void) punkObject->lpVtbl->AddRef(punkObject);
    (void) pmkObjectName->lpVtbl->AddRef(pmkObjectName);
    *pdwRegister = free_slot->cookie;

    return again ? MK_S_MONIKERALREADYREGISTERED : S_OK;
}

static HRESULT WINAPI table_revoke(IRunningObjectTable *This, DWORD dwRegister)
{
    Running *entry = running_of(dwRegister);
    IUnknown *object;
    IMoniker *name;

    (void) This;
    if (entry == 0) {
        return E_INVALIDARG;
    }
    object = entry->object;
    name = entry->name;
    entry->cookie = 0;
    entry->object = 0;
    entry->name = 0;
    (void) object->lpVtbl->Release(object);
    (void) name->lpVtbl->Release(name);

    return S_OK;
}

static HRESULT WINAPI table_is_running(IRunningObjectTable *This, IMoniker *pmkObjectName)
{
    (void) This;

    return pmkObjectName != 0 && running_named(pmkObjectName) != 0 ? S_OK : S_FALSE;
}

static HRESULT WINAPI table_get_object(IRunningObjectTable *This, IMoniker *pmkObjectName,
                                       IUnknown **ppunkObject)
{
    Running *entry;

    (void) This;
    if (ppunkObject == 0) {
        return E_POINTER;
    }
    *ppunkObject = 0;
    entry = pmkObjectName != 0 ? running_named(pmkObjectName) : 0;
    if (entry == 0) {
        return MK_E_UNAVAILABLE;
    }
    *ppunkObject = entry->object;
    (void) entry->object->lpVtbl->AddRef(entry->object);

    return S_OK;
}

static HRESULT WINAPI table_note_change(IRunningObjectTable *This, DWORD dwRegister,
                                        FILETIME *pfiletime)
{
    Running *entry = running_of(dwRegister);

    (void) This;
    if (entry == 0 || pfiletime == 0) {
        return E_INVALIDARG;
    }
    entry->changed = *pfiletime;

    return S_OK;
}

static HRESULT WINAPI table_get_time(IRunningObjectTable *This, IMoniker *pmkObjectName,
                                     FILETIME *pfiletime)
{
    Running *entry = pmkObjectName != 0 ? running_named(pmkObjectName) : 0;

    (void) This;
    if (pfiletime == 0) {
        return E_POINTER;
    }
    if (entry == 0) {
        return MK_E_UNAVAILABLE;
    }
    *pfiletime = entry->changed;

    return S_OK;
}

typedef struct NameList
{
    IEnumMoniker enumerator;
    LONG references;
    ULONG count;
    ULONG position;
    IMoniker *names[RUNNING_MAX];
} NameList;

static const IEnumMonikerVtbl name_list_methods;

static IEnumMoniker *name_list_new(IMoniker *const *names, ULONG count, ULONG position)
{
    NameList *list = HeapAlloc(GetProcessHeap(), 0, sizeof(NameList));

    if (list == 0) {
        return 0;
    }
    list->enumerator.lpVtbl = &name_list_methods;
    list->references = 1;
    list->count = count;
    list->position = position;
    for (ULONG index = 0; index < count; index++) {
        list->names[index] = names[index];
        (void) names[index]->lpVtbl->AddRef(names[index]);
    }

    return &list->enumerator;
}

static HRESULT WINAPI name_list_query(IEnumMoniker *This, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &ole32_iid_unknown) || ole_guid_equal(riid, &iid_enum_moniker)) {
        *ppvObject = This;
        ((NameList *) This)->references++;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static ULONG WINAPI name_list_add_ref(IEnumMoniker *This)
{
    return (ULONG) ++((NameList *) This)->references;
}

static ULONG WINAPI name_list_release(IEnumMoniker *This)
{
    NameList *list = (NameList *) This;
    LONG left = --list->references;

    if (left == 0) {
        for (ULONG index = 0; index < list->count; index++) {
            (void) list->names[index]->lpVtbl->Release(list->names[index]);
        }
        (void) HeapFree(GetProcessHeap(), 0, list);
    }

    return (ULONG) left;
}

static HRESULT WINAPI name_list_next(IEnumMoniker *This, ULONG celt, IMoniker **rgelt,
                                     ULONG *pceltFetched)
{
    NameList *list = (NameList *) This;
    ULONG fetched = 0;

    if (rgelt == 0) {
        return E_POINTER;
    }
    while (fetched < celt && list->position < list->count) {
        IMoniker *name = list->names[list->position++];

        (void) name->lpVtbl->AddRef(name);
        rgelt[fetched++] = name;
    }
    if (pceltFetched != 0) {
        *pceltFetched = fetched;
    }

    return fetched == celt ? S_OK : S_FALSE;
}

static HRESULT WINAPI name_list_skip(IEnumMoniker *This, ULONG celt)
{
    NameList *list = (NameList *) This;
    ULONG left = list->count - list->position;

    list->position += celt < left ? celt : left;

    return celt <= left ? S_OK : S_FALSE;
}

static HRESULT WINAPI name_list_reset(IEnumMoniker *This)
{
    ((NameList *) This)->position = 0;

    return S_OK;
}

static HRESULT WINAPI name_list_clone(IEnumMoniker *This, IEnumMoniker **ppenum)
{
    NameList *list = (NameList *) This;

    if (ppenum == 0) {
        return E_POINTER;
    }
    *ppenum = name_list_new(list->names, list->count, list->position);

    return *ppenum != 0 ? S_OK : E_OUTOFMEMORY;
}

static const IEnumMonikerVtbl name_list_methods = {
    name_list_query, name_list_add_ref, name_list_release, name_list_next,
    name_list_skip,  name_list_reset,   name_list_clone,
};

static HRESULT WINAPI table_enum_running(IRunningObjectTable *This,
                                         IEnumMoniker **ppenumMoniker)
{
    IMoniker *names[RUNNING_MAX];
    ULONG count = 0;

    (void) This;
    if (ppenumMoniker == 0) {
        return E_POINTER;
    }
    for (int index = 0; index < RUNNING_MAX; index++) {
        if (running[index].cookie != 0) {
            names[count++] = running[index].name;
        }
    }
    *ppenumMoniker = name_list_new(names, count, 0);

    return *ppenumMoniker != 0 ? S_OK : E_OUTOFMEMORY;
}

static const IRunningObjectTableVtbl table_methods = {
    table_query,      table_add_ref,     table_release,  table_register,
    table_revoke,     table_is_running,  table_get_object, table_note_change,
    table_get_time,   table_enum_running,
};

static IRunningObjectTable running_table = {&table_methods};

HRESULT WINAPI GetRunningObjectTable(DWORD reserved, IRunningObjectTable **pprot)
{
    if (pprot == 0) {
        return E_INVALIDARG;
    }
    *pprot = 0;
    if (reserved != 0) {
        return E_INVALIDARG;
    }
    *pprot = &running_table;

    return S_OK;
}

typedef struct Parameter
{
    OLECHAR key[KEY_CHARS];
    IUnknown *object;
} Parameter;

typedef struct BindContext
{
    IBindCtx bind;
    LONG references;
    IUnknown *bound[BOUND_MAX];
    ULONG bound_count;
    BIND_OPTS options;
    Parameter parameters[PARAMETERS_MAX];
} BindContext;

static BindContext *context_of(IBindCtx *This)
{
    return (BindContext *) This;
}

static HRESULT WINAPI context_query(IBindCtx *This, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &ole32_iid_unknown) || ole_guid_equal(riid, &iid_bind_context)) {
        *ppvObject = This;
        context_of(This)->references++;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static ULONG WINAPI context_add_ref(IBindCtx *This)
{
    return (ULONG) ++context_of(This)->references;
}

static HRESULT WINAPI context_release_bound(IBindCtx *This)
{
    BindContext *context = context_of(This);

    while (context->bound_count != 0) {
        IUnknown *object = context->bound[--context->bound_count];

        (void) object->lpVtbl->Release(object);
    }

    return S_OK;
}

static ULONG WINAPI context_release(IBindCtx *This)
{
    BindContext *context = context_of(This);
    LONG left = --context->references;

    if (left == 0) {
        (void) context_release_bound(This);
        for (int index = 0; index < PARAMETERS_MAX; index++) {
            if (context->parameters[index].object != 0) {
                (void) context->parameters[index].object->lpVtbl->Release(
                    context->parameters[index].object);
            }
        }
        (void) HeapFree(GetProcessHeap(), 0, context);
    }

    return (ULONG) left;
}

static HRESULT WINAPI context_register_bound(IBindCtx *This, IUnknown *punk)
{
    BindContext *context = context_of(This);

    if (punk == 0) {
        return E_INVALIDARG;
    }
    if (context->bound_count == BOUND_MAX) {
        return E_OUTOFMEMORY;
    }
    context->bound[context->bound_count++] = punk;
    (void) punk->lpVtbl->AddRef(punk);

    return S_OK;
}

static HRESULT WINAPI context_revoke_bound(IBindCtx *This, IUnknown *punk)
{
    BindContext *context = context_of(This);

    for (ULONG index = 0; index < context->bound_count; index++) {
        if (context->bound[index] == punk) {
            context->bound[index] = context->bound[--context->bound_count];
            (void) punk->lpVtbl->Release(punk);
            return S_OK;
        }
    }

    return MK_E_NOTBOUND;
}

static HRESULT WINAPI context_set_options(IBindCtx *This, BIND_OPTS *pbindopts)
{
    BindContext *context = context_of(This);

    if (pbindopts == 0 || pbindopts->cbStruct < sizeof(BIND_OPTS)) {
        return E_INVALIDARG;
    }
    context->options = *pbindopts;
    context->options.cbStruct = sizeof(BIND_OPTS);

    return S_OK;
}

static HRESULT WINAPI context_get_options(IBindCtx *This, BIND_OPTS *pbindopts)
{
    DWORD size;

    if (pbindopts == 0 || pbindopts->cbStruct < sizeof(BIND_OPTS)) {
        return E_INVALIDARG;
    }
    size = pbindopts->cbStruct;
    *pbindopts = context_of(This)->options;
    pbindopts->cbStruct = size;

    return S_OK;
}

static HRESULT WINAPI context_get_table(IBindCtx *This, IRunningObjectTable **pprot)
{
    (void) This;

    return GetRunningObjectTable(0, pprot);
}

static Parameter *parameter_of(BindContext *context, const OLECHAR *key)
{
    for (int index = 0; index < PARAMETERS_MAX; index++) {
        if (context->parameters[index].object != 0 &&
            same_ignoring_case(context->parameters[index].key, key)) {
            return &context->parameters[index];
        }
    }

    return 0;
}

static HRESULT WINAPI context_revoke_parameter(IBindCtx *This, OLECHAR *pszKey)
{
    Parameter *parameter = pszKey != 0 ? parameter_of(context_of(This), pszKey) : 0;
    IUnknown *object;

    if (parameter == 0) {
        return S_FALSE;
    }
    object = parameter->object;
    parameter->object = 0;
    (void) object->lpVtbl->Release(object);

    return S_OK;
}

static HRESULT WINAPI context_register_parameter(IBindCtx *This, OLECHAR *pszKey, IUnknown *punk)
{
    BindContext *context = context_of(This);
    Parameter *slot = 0;
    ULONG length = wide_length(pszKey);

    if (pszKey == 0 || punk == 0 || length >= KEY_CHARS) {
        return E_INVALIDARG;
    }
    (void) context_revoke_parameter(This, pszKey);
    for (int index = 0; index < PARAMETERS_MAX && slot == 0; index++) {
        if (context->parameters[index].object == 0) {
            slot = &context->parameters[index];
        }
    }
    if (slot == 0) {
        return E_OUTOFMEMORY;
    }
    for (ULONG index = 0; index <= length; index++) {
        slot->key[index] = pszKey[index];
    }
    slot->object = punk;
    (void) punk->lpVtbl->AddRef(punk);

    return S_OK;
}

static HRESULT WINAPI context_get_parameter(IBindCtx *This, OLECHAR *pszKey, IUnknown **ppunk)
{
    Parameter *parameter = pszKey != 0 ? parameter_of(context_of(This), pszKey) : 0;

    if (ppunk == 0) {
        return E_POINTER;
    }
    *ppunk = 0;
    if (parameter == 0) {
        return E_FAIL;
    }
    *ppunk = parameter->object;
    (void) parameter->object->lpVtbl->AddRef(parameter->object);

    return S_OK;
}

static HRESULT WINAPI context_enum_parameters(IBindCtx *This, IUnknown **ppenum)
{
    (void) This;
    if (ppenum != 0) {
        *ppenum = 0;
    }

    return E_NOTIMPL;
}

static const IBindCtxVtbl context_methods = {
    context_query,         context_add_ref,          context_release,
    context_register_bound, context_revoke_bound,    context_release_bound,
    context_set_options,   context_get_options,      context_get_table,
    context_register_parameter, context_get_parameter, context_enum_parameters,
    context_revoke_parameter,
};

#define BIND_MAYBOTHERUSER 1UL

HRESULT WINAPI CreateBindCtx(DWORD reserved, IBindCtx **ppbc)
{
    BindContext *context;

    if (ppbc == 0) {
        return E_INVALIDARG;
    }
    *ppbc = 0;
    if (reserved != 0) {
        return E_INVALIDARG;
    }
    context = HeapAlloc(GetProcessHeap(), 0, sizeof(BindContext));
    if (context == 0) {
        return E_OUTOFMEMORY;
    }
    context->bind.lpVtbl = &context_methods;
    context->references = 1;
    context->bound_count = 0;
    context->options.cbStruct = sizeof(BIND_OPTS);
    context->options.grfFlags = BIND_MAYBOTHERUSER;
    context->options.grfMode = STGM_READWRITE;
    context->options.dwTickCountDeadline = 0;
    for (int index = 0; index < PARAMETERS_MAX; index++) {
        context->parameters[index].object = 0;
    }
    *ppbc = &context->bind;

    return S_OK;
}
