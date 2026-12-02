/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _OLE_H_
#define _OLE_H_

#include "win32.h"

/*
 * The part of COM and OLE 2 our own OLE DLLs are written with (ADR-251), as
 * objbase.h and ole2.h declare it, in C: an object begins with a pointer to
 * its table of methods, each stdcall with the object first.
 */

typedef unsigned long ULONG;
typedef long HRESULT;
typedef unsigned short OLECHAR;

typedef struct GUID
{
    DWORD Data1;
    WORD Data2;
    WORD Data3;
    BYTE Data4[8];
} GUID;

typedef GUID IID;
typedef GUID CLSID;
typedef const GUID *REFGUID;
typedef const IID *REFIID;
typedef const CLSID *REFCLSID;

#define S_OK ((HRESULT) 0L)
#define S_FALSE ((HRESULT) 1L)
#define E_NOTIMPL ((HRESULT) 0x80004001UL)
#define E_NOINTERFACE ((HRESULT) 0x80004002UL)
#define E_POINTER ((HRESULT) 0x80004003UL)
#define E_FAIL ((HRESULT) 0x80004005UL)
#define E_OUTOFMEMORY ((HRESULT) 0x8007000EUL)
#define E_INVALIDARG ((HRESULT) 0x80070057UL)

#define SUCCEEDED(hr) ((HRESULT) (hr) >= 0)
#define FAILED(hr) ((HRESULT) (hr) < 0)

#define MEMCTX_TASK 1UL

typedef struct IUnknown IUnknown;

typedef struct IUnknownVtbl
{
    HRESULT(WINAPI *QueryInterface)(IUnknown *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IUnknown *This);
    ULONG(WINAPI *Release)(IUnknown *This);
} IUnknownVtbl;

struct IUnknown
{
    const IUnknownVtbl *lpVtbl;
};

typedef struct IMalloc IMalloc;

typedef struct IMallocVtbl
{
    HRESULT(WINAPI *QueryInterface)(IMalloc *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IMalloc *This);
    ULONG(WINAPI *Release)(IMalloc *This);
    void *(WINAPI *Alloc)(IMalloc *This, ULONG cb);
    void *(WINAPI *Realloc)(IMalloc *This, void *pv, ULONG cb);
    void(WINAPI *Free)(IMalloc *This, void *pv);
    ULONG(WINAPI *GetSize)(IMalloc *This, void *pv);
    int(WINAPI *DidAlloc)(IMalloc *This, void *pv);
    void(WINAPI *HeapMinimize)(IMalloc *This);
} IMallocVtbl;

struct IMalloc
{
    const IMallocVtbl *lpVtbl;
};

typedef struct IClassFactory IClassFactory;

typedef struct IClassFactoryVtbl
{
    HRESULT(WINAPI *QueryInterface)(IClassFactory *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IClassFactory *This);
    ULONG(WINAPI *Release)(IClassFactory *This);
    HRESULT(WINAPI *CreateInstance)(IClassFactory *This, IUnknown *pUnkOuter, REFIID riid,
                                    void **ppvObject);
    HRESULT(WINAPI *LockServer)(IClassFactory *This, BOOL fLock);
} IClassFactoryVtbl;

struct IClassFactory
{
    const IClassFactoryVtbl *lpVtbl;
};

#define CLSCTX_INPROC_SERVER 0x1UL
#define CLSCTX_INPROC_HANDLER 0x2UL
#define CLSCTX_LOCAL_SERVER 0x4UL

#define REGCLS_SINGLEUSE 0UL
#define REGCLS_MULTIPLEUSE 1UL
#define REGCLS_MULTI_SEPARATE 2UL

#define CO_E_NOTINITIALIZED ((HRESULT) 0x800401F0UL)
#define CO_E_OBJNOTREG ((HRESULT) 0x800401FBUL)

static inline BOOL ole_guid_equal(const GUID *left, const GUID *right)
{
    const BYTE *a = (const BYTE *) left;
    const BYTE *b = (const BYTE *) right;

    for (unsigned int index = 0; index < sizeof(GUID); index++) {
        if (a[index] != b[index]) {
            return FALSE;
        }
    }

    return TRUE;
}

#endif /* _OLE_H_ */
