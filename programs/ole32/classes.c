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
 * Class objects within one process (ADR-251). A program's own registrations
 * are found by CoGetClassObject and CoCreateInstance; nothing else is: no
 * InprocServer32 is loaded and no LocalServer32 started, so any other class
 * is REGDB_E_CLASSNOTREG. A class registered for a local server with
 * REGCLS_MULTIPLEUSE is in-process too, as COM documents; a single-use one is
 * handed out once (PROVISIONAL). No other process ever connects, so
 * CoDisconnectObject has only the external locks to drop.
 */

#include "ole32.h"

#define REGISTRATIONS_MAX 32
#define LOCKS_MAX 32

/* CLSCTX_ALL's servers, the ones a registration can be found for. */
#define SERVER_CONTEXTS (CLSCTX_INPROC_SERVER | CLSCTX_INPROC_HANDLER | CLSCTX_LOCAL_SERVER)

typedef struct Registration
{
    DWORD cookie;
    CLSID clsid;
    IUnknown *object;
    DWORD context;
    DWORD flags;
    BOOL handed_out;
} Registration;

typedef struct ExternalLock
{
    IUnknown *object;
    DWORD count;
} ExternalLock;

static Registration registrations[REGISTRATIONS_MAX];
static DWORD next_cookie = 1;
static ExternalLock locks[LOCKS_MAX];

HRESULT WINAPI CoRegisterClassObject(REFCLSID rclsid, IUnknown *pUnk, DWORD dwClsContext,
                                     DWORD flags, DWORD *lpdwRegister)
{
    Registration *free_slot = 0;

    if (lpdwRegister == 0 || pUnk == 0 || (dwClsContext & SERVER_CONTEXTS) == 0) {
        return E_INVALIDARG;
    }
    *lpdwRegister = 0;
    if (!ole32_com_initialized()) {
        return CO_E_NOTINITIALIZED;
    }
    for (int index = 0; index < REGISTRATIONS_MAX && free_slot == 0; index++) {
        if (registrations[index].cookie == 0) {
            free_slot = &registrations[index];
        }
    }
    if (free_slot == 0) {
        return E_OUTOFMEMORY;
    }

    (void) pUnk->lpVtbl->AddRef(pUnk);
    free_slot->cookie = next_cookie++;
    free_slot->clsid = *rclsid;
    free_slot->object = pUnk;
    free_slot->context = dwClsContext;
    free_slot->flags = flags;
    free_slot->handed_out = FALSE;
    *lpdwRegister = free_slot->cookie;

    return S_OK;
}

HRESULT WINAPI CoRevokeClassObject(DWORD dwRegister)
{
    for (int index = 0; index < REGISTRATIONS_MAX; index++) {
        Registration *registration = &registrations[index];

        if (dwRegister != 0 && registration->cookie == dwRegister) {
            IUnknown *object = registration->object;

            registration->cookie = 0;
            registration->object = 0;
            (void) object->lpVtbl->Release(object);
            return S_OK;
        }
    }

    return CO_E_OBJNOTREG;
}

/* The contexts a registration answers in this process. */
static DWORD contexts_of(const Registration *registration)
{
    DWORD contexts = registration->context;

    if ((contexts & CLSCTX_LOCAL_SERVER) != 0 && registration->flags == REGCLS_MULTIPLEUSE) {
        contexts |= CLSCTX_INPROC_SERVER;
    }
    if (registration->flags == REGCLS_SINGLEUSE && registration->handed_out) {
        contexts = 0;
    }

    return contexts;
}

HRESULT WINAPI CoGetClassObject(REFCLSID rclsid, DWORD dwClsContext, void *pServerInfo,
                                REFIID riid, void **ppv)
{
    (void) pServerInfo;

    if (ppv == 0) {
        return E_INVALIDARG;
    }
    *ppv = 0;
    if (!ole32_com_initialized()) {
        return CO_E_NOTINITIALIZED;
    }
    for (int index = 0; index < REGISTRATIONS_MAX; index++) {
        Registration *registration = &registrations[index];

        if (registration->cookie != 0 && ole_guid_equal(&registration->clsid, rclsid) &&
            (contexts_of(registration) & dwClsContext) != 0) {
            HRESULT answer =
                registration->object->lpVtbl->QueryInterface(registration->object, riid, ppv);

            if (answer == S_OK && registration->flags == REGCLS_SINGLEUSE) {
                registration->handed_out = TRUE;
            }
            return answer;
        }
    }
    if ((dwClsContext & CLSCTX_INPROC_SERVER) != 0) {
        return ole32_served_class(rclsid, riid, ppv);
    }

    return REGDB_E_CLASSNOTREG;
}

HRESULT WINAPI CoCreateInstance(REFCLSID rclsid, IUnknown *pUnkOuter, DWORD dwClsContext,
                                REFIID riid, void **ppv)
{
    IClassFactory *factory = 0;
    HRESULT answer;

    if (ppv == 0) {
        return E_INVALIDARG;
    }
    *ppv = 0;
    answer = CoGetClassObject(rclsid, dwClsContext, 0, &ole32_iid_class_factory,
                              (void **) &factory);
    if (answer != S_OK) {
        return answer;
    }
    answer = factory->lpVtbl->CreateInstance(factory, pUnkOuter, riid, ppv);
    (void) factory->lpVtbl->Release(factory);

    return answer;
}

static ExternalLock *lock_of(IUnknown *object)
{
    for (int index = 0; index < LOCKS_MAX; index++) {
        if (locks[index].object == object) {
            return &locks[index];
        }
    }

    return 0;
}

/*
 * A lock is a reference the object keeps until it is unlocked or disconnected;
 * an unlock with no lock left does nothing (PROVISIONAL).
 */
HRESULT WINAPI CoLockObjectExternal(IUnknown *pUnk, BOOL fLock, BOOL fLastUnlockReleases)
{
    ExternalLock *lock;

    (void) fLastUnlockReleases;
    if (pUnk == 0) {
        return E_INVALIDARG;
    }
    lock = lock_of(pUnk);
    if (fLock) {
        if (lock == 0) {
            lock = lock_of(0);
        }
        if (lock == 0) {
            return E_OUTOFMEMORY;
        }
        lock->object = pUnk;
        lock->count++;
        (void) pUnk->lpVtbl->AddRef(pUnk);
        return S_OK;
    }
    if (lock != 0) {
        if (--lock->count == 0) {
            lock->object = 0;
        }
        (void) pUnk->lpVtbl->Release(pUnk);
    }

    return S_OK;
}

/* Every external lock on the object goes, its references with it. */
HRESULT WINAPI CoDisconnectObject(IUnknown *pUnk, DWORD dwReserved)
{
    ExternalLock *lock;

    (void) dwReserved;
    if (pUnk == 0) {
        return E_INVALIDARG;
    }
    lock = lock_of(pUnk);
    if (lock != 0) {
        DWORD count = lock->count;

        lock->object = 0;
        lock->count = 0;
        while (count-- != 0) {
            (void) pUnk->lpVtbl->Release(pUnk);
        }
    }

    return S_OK;
}

/* LoadLibraryA's; bAutoFree is not honoured, the library stays (PROVISIONAL). */
HINSTANCE WINAPI CoLoadLibrary(OLECHAR *lpszLibName, BOOL bAutoFree)
{
    char name[260];

    (void) bAutoFree;
    if (lpszLibName == 0 || !ole32_text_of_wide(lpszLibName, name, sizeof(name))) {
        return 0;
    }

    return LoadLibraryA(name);
}

typedef struct
{
    BYTE fVirt;
    WORD key;
    WORD cmd;
} ACCEL;

#define FVIRTKEY 0x01U
#define FSHIFT 0x04U
#define FCONTROL 0x08U
#define FALT 0x10U
#define WM_SYSKEYDOWN 0x0104U
#define WM_SYSCHAR 0x0106U
#define ALT_DOWN 0x20000000L
#define ACCELERATORS_MAX 64

__declspec(dllimport) int WINAPI CopyAcceleratorTableA(HANDLE hAccelSrc, ACCEL *lpAccelDst,
                                                       int cAccelEntries);

/* The modifiers down for a key message: Shift and Ctrl from the key state, Alt from the message. */
static BYTE modifiers_of(const MSG *message)
{
    BYTE modifiers = (message->lParam & ALT_DOWN) != 0 ? FALT : 0;

    if ((GetKeyState(VK_SHIFT) & 0x8000) != 0) {
        modifiers |= FSHIFT;
    }
    if ((GetKeyState(VK_CONTROL) & 0x8000) != 0) {
        modifiers |= FCONTROL;
    }

    return modifiers;
}

/*
 * As TranslateAcceleratorA would match: a virtual key with its modifiers on a
 * key going down, a character with its Alt on a character (PROVISIONAL).
 */
BOOL WINAPI IsAccelerator(HANDLE hAccel, int cAccelEntries, MSG *lpMsg, WORD *lpwCmd)
{
    ACCEL entries[ACCELERATORS_MAX];
    BOOL key_down;
    BOOL character;
    int count;

    if (hAccel == 0 || lpMsg == 0 || cAccelEntries <= 0) {
        return FALSE;
    }
    key_down = lpMsg->message == WM_KEYDOWN || lpMsg->message == WM_SYSKEYDOWN;
    character = lpMsg->message == WM_CHAR || lpMsg->message == WM_SYSCHAR;
    if (!key_down && !character) {
        return FALSE;
    }
    count = CopyAcceleratorTableA(hAccel, entries,
                                  cAccelEntries < ACCELERATORS_MAX ? cAccelEntries
                                                                   : ACCELERATORS_MAX);
    for (int index = 0; index < count; index++) {
        const ACCEL *entry = &entries[index];
        BOOL virtual_key = (entry->fVirt & FVIRTKEY) != 0;
        BOOL matches;

        if (entry->key != (WORD) lpMsg->wParam) {
            continue;
        }
        if (virtual_key) {
            matches = key_down &&
                      (entry->fVirt & (FSHIFT | FCONTROL | FALT)) == modifiers_of(lpMsg);
        } else {
            matches = character && ((entry->fVirt & FALT) != 0) == ((lpMsg->lParam & ALT_DOWN) != 0);
        }
        if (matches) {
            if (lpwCmd != 0) {
                *lpwCmd = entry->cmd;
            }
            return TRUE;
        }
    }

    return FALSE;
}
