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
 * OLE32.DLL, our own, in ring 3 (ADR-251): the part of COM and OLE 2 that
 * Windows 95's Paint and MFC 3.0 reach, within one process. There is no
 * class registry shared between processes and no remoting, so an object is
 * only ever used by the process that made it. What nothing here does yet is
 * in stubs.c, each saying so once on the serial line.
 */

#include "ole32.h"

const IID ole32_iid_unknown = {0x00000000, 0x0000, 0x0000,
                               {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
const IID ole32_iid_class_factory = {0x00000001, 0x0000, 0x0000,
                                     {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const IID iid_malloc = {0x00000002, 0x0000, 0x0000,
                               {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

/*
 * Each thread's counts of calls not yet undone: COM's, which CoInitialize
 * and OleInitialize both raise, and OLE's, OleInitialize's alone; its
 * message filter; and the object it keeps with CoSetState.
 */
static DWORD com_slot = TLS_OUT_OF_INDEXES;
static DWORD init_slot = TLS_OUT_OF_INDEXES;
static DWORD filter_slot = TLS_OUT_OF_INDEXES;
static DWORD state_slot = TLS_OUT_OF_INDEXES;

HINSTANCE ole32_instance;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) reserved;

    if (reason == DLL_PROCESS_ATTACH) {
        ole32_instance = instance;
        com_slot = TlsAlloc();
        init_slot = TlsAlloc();
        filter_slot = TlsAlloc();
        state_slot = TlsAlloc();
        ole32_guids_begin();
        return com_slot != TLS_OUT_OF_INDEXES && init_slot != TLS_OUT_OF_INDEXES &&
               filter_slot != TLS_OUT_OF_INDEXES && state_slot != TLS_OUT_OF_INDEXES;
    }
    if (reason == DLL_PROCESS_DETACH) {
        (void) TlsFree(com_slot);
        (void) TlsFree(init_slot);
        (void) TlsFree(filter_slot);
        (void) TlsFree(state_slot);
        ole32_guids_end();
    }

    return TRUE;
}

/*
 * The task allocator is the process heap. It is never freed, so its counts
 * stay put (PROVISIONAL).
 */
static HRESULT WINAPI malloc_query(IMalloc *This, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &ole32_iid_unknown) || ole_guid_equal(riid, &iid_malloc)) {
        *ppvObject = This;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static ULONG WINAPI malloc_add_ref(IMalloc *This)
{
    (void) This;

    return 1;
}

static ULONG WINAPI malloc_release(IMalloc *This)
{
    (void) This;

    return 1;
}

static void *WINAPI malloc_alloc(IMalloc *This, ULONG cb)
{
    (void) This;

    return HeapAlloc(GetProcessHeap(), 0, cb);
}

static void WINAPI malloc_free(IMalloc *This, void *pv)
{
    (void) This;

    if (pv != 0) {
        (void) HeapFree(GetProcessHeap(), 0, pv);
    }
}

/* NULL allocates; 0 bytes frees, answering NULL. */
static void *WINAPI malloc_realloc(IMalloc *This, void *pv, ULONG cb)
{
    if (pv == 0) {
        return malloc_alloc(This, cb);
    }
    if (cb == 0) {
        malloc_free(This, pv);
        return 0;
    }

    return HeapReAlloc(GetProcessHeap(), 0, pv, cb);
}

static ULONG WINAPI malloc_get_size(IMalloc *This, void *pv)
{
    (void) This;

    return pv != 0 ? HeapSize(GetProcessHeap(), 0, pv) : (ULONG) -1;
}

/* -1: the allocator cannot tell, which the interface allows (PROVISIONAL). */
static int WINAPI malloc_did_alloc(IMalloc *This, void *pv)
{
    (void) This;
    (void) pv;

    return -1;
}

static void WINAPI malloc_heap_minimize(IMalloc *This)
{
    (void) This;
}

static const IMallocVtbl malloc_methods = {
    malloc_query,    malloc_add_ref,  malloc_release,   malloc_alloc,         malloc_realloc,
    malloc_free,     malloc_get_size, malloc_did_alloc, malloc_heap_minimize,
};

static IMalloc task_malloc = {&malloc_methods};

/* Only the task's allocator; any other context is refused (PROVISIONAL: MEMCTX_SHARED). */
HRESULT WINAPI CoGetMalloc(DWORD dwMemContext, IMalloc **ppMalloc)
{
    if (dwMemContext != MEMCTX_TASK) {
        *ppMalloc = 0;
        return E_INVALIDARG;
    }
    *ppMalloc = &task_malloc;

    return S_OK;
}

void *WINAPI CoTaskMemAlloc(ULONG cb)
{
    return malloc_alloc(&task_malloc, cb);
}

void WINAPI CoTaskMemFree(void *pv)
{
    malloc_free(&task_malloc, pv);
}

/* Raises one of the thread's counts, answering S_OK when it was 0 and S_FALSE after. */
static HRESULT raise_count(DWORD slot)
{
    DWORD count = (DWORD) TlsGetValue(slot);

    (void) TlsSetValue(slot, (void *) (count + 1));

    return count == 0 ? S_OK : S_FALSE;
}

/* Lowers one of the thread's counts; at 0 already it stays there. Answers what it was. */
static DWORD lower_count(DWORD slot)
{
    DWORD count = (DWORD) TlsGetValue(slot);

    if (count != 0) {
        (void) TlsSetValue(slot, (void *) (count - 1));
    }

    return count;
}

/* S_OK the first time on a thread, S_FALSE after; the reserved word is not looked at. */
HRESULT WINAPI CoInitialize(void *pvReserved)
{
    (void) pvReserved;

    return raise_count(com_slot);
}

/* Undoes one CoInitialize or OleInitialize of the thread's COM; one too many does nothing. */
void WINAPI CoUninitialize(void)
{
    (void) lower_count(com_slot);
}

/*
 * S_OK the first time on a thread, S_FALSE after, whatever CoInitialize did
 * before it; it initializes COM too. The reserved word is not looked at.
 */
HRESULT WINAPI OleInitialize(void *pvReserved)
{
    (void) pvReserved;
    (void) raise_count(com_slot);

    return raise_count(init_slot);
}

/*
 * Undoes one OleInitialize of the thread's, and the COM it initialized; one
 * too many does nothing. The last one flushes the clipboard, if the thread
 * set it, whatever CoInitialize calls are still standing.
 */
void WINAPI OleUninitialize(void)
{
    DWORD count = (DWORD) TlsGetValue(init_slot);

    if (count == 0) {
        return;
    }
    if (count == 1) {
        ole32_clipboard_thread_ends();
    }
    (void) lower_count(init_slot);
    (void) lower_count(com_slot);
}

/* No library is ever loaded on a class's behalf, so none is ever unused. */
void WINAPI CoFreeUnusedLibraries(void)
{
}

BOOL ole32_initialized(void)
{
    return TlsGetValue(init_slot) != 0;
}

BOOL ole32_com_initialized(void)
{
    return TlsGetValue(com_slot) != 0;
}

/*
 * The thread's message filter, which is never asked anything: no call ever
 * comes from another apartment or process. The old one is handed back with
 * its reference, or released when nobody takes it.
 */
HRESULT WINAPI CoRegisterMessageFilter(IUnknown *lpMessageFilter, IUnknown **lplpMessageFilter)
{
    IUnknown *old = TlsGetValue(filter_slot);

    if (lpMessageFilter != 0) {
        (void) lpMessageFilter->lpVtbl->AddRef(lpMessageFilter);
    }
    (void) TlsSetValue(filter_slot, lpMessageFilter);
    if (lplpMessageFilter != 0) {
        *lplpMessageFilter = old;
    } else if (old != 0) {
        (void) old->lpVtbl->Release(old);
    }

    return S_OK;
}

/*
 * One object the thread keeps between calls: held while it is kept, the new
 * one before the old one is let go (Q119OLE set). That each thread has its own
 * is PROVISIONAL.
 */
HRESULT WINAPI CoSetState(IUnknown *pState)
{
    IUnknown *old = TlsGetValue(state_slot);

    if (pState != 0) {
        (void) pState->lpVtbl->AddRef(pState);
    }
    (void) TlsSetValue(state_slot, pState);
    if (old != 0) {
        (void) old->lpVtbl->Release(old);
    }

    return S_OK;
}

/* With a reference for the caller; S_FALSE and NULL where nothing is kept. */
HRESULT WINAPI CoGetState(IUnknown **ppState)
{
    IUnknown *kept = TlsGetValue(state_slot);

    *ppState = kept;
    if (kept == 0) {
        return S_FALSE;
    }
    (void) kept->lpVtbl->AddRef(kept);

    return S_OK;
}

/* A result as four bytes of the stream, for the other side of a call to read. */
HRESULT WINAPI CoMarshalHresult(IStream *pStm, HRESULT hresult)
{
    return pStm->lpVtbl->Write(pStm, &hresult, sizeof(hresult), 0);
}

/* S_OK past the stream's end too, where Windows 95 gives a value the stream never had (Q119OLE). */
HRESULT WINAPI CoUnmarshalHresult(IStream *pStm, HRESULT *phresult)
{
    HRESULT result = S_OK;
    HRESULT answer = pStm->lpVtbl->Read(pStm, &result, sizeof(result), 0);

    *phresult = result;

    return answer;
}

/* The version of Windows 95's OLE32.DLL: 23 above, 824 below (Q119OLE). */
#define OLE_BUILD_VERSION 0x00170338UL

DWORD WINAPI OleBuildVersion(void)
{
    return OLE_BUILD_VERSION;
}
