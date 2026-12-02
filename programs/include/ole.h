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

/*
 * A LONGLONG or ULONGLONG passed by value is the 8 bytes of a
 * 64-bit integer on the stack, so OLE's are written as these.
 */
typedef unsigned long long ULONGLONG;
typedef long long LONGLONG;

typedef struct STATSTG
{
    OLECHAR *pwcsName;
    DWORD type;
    ULONGLONG cbSize;
    FILETIME mtime;
    FILETIME ctime;
    FILETIME atime;
    DWORD grfMode;
    DWORD grfLocksSupported;
    CLSID clsid;
    DWORD grfStateBits;
    DWORD reserved;
} STATSTG;

#define STGTY_STORAGE 1UL
#define STGTY_STREAM 2UL
#define STGTY_LOCKBYTES 3UL

#define STATFLAG_DEFAULT 0UL
#define STATFLAG_NONAME 1UL

#define STREAM_SEEK_SET 0UL
#define STREAM_SEEK_CUR 1UL
#define STREAM_SEEK_END 2UL

#define STG_E_INVALIDFUNCTION ((HRESULT) 0x80030001UL)
#define STG_E_FILENOTFOUND ((HRESULT) 0x80030002UL)
#define STG_E_ACCESSDENIED ((HRESULT) 0x80030005UL)
#define STG_E_INSUFFICIENTMEMORY ((HRESULT) 0x80030008UL)
#define STG_E_INVALIDPOINTER ((HRESULT) 0x80030009UL)
#define STG_E_FILEALREADYEXISTS ((HRESULT) 0x80030050UL)
#define STG_E_INVALIDPARAMETER ((HRESULT) 0x80030057UL)
#define STG_E_MEDIUMFULL ((HRESULT) 0x80030070UL)
#define STG_E_INVALIDNAME ((HRESULT) 0x800300FCUL)
#define STG_E_INVALIDFLAG ((HRESULT) 0x800300FFUL)
#define STG_E_REVERTED ((HRESULT) 0x80030102UL)

typedef struct IStream IStream;

typedef struct IStreamVtbl
{
    HRESULT(WINAPI *QueryInterface)(IStream *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IStream *This);
    ULONG(WINAPI *Release)(IStream *This);
    HRESULT(WINAPI *Read)(IStream *This, void *pv, ULONG cb, ULONG *pcbRead);
    HRESULT(WINAPI *Write)(IStream *This, const void *pv, ULONG cb, ULONG *pcbWritten);
    HRESULT(WINAPI *Seek)(IStream *This, LONGLONG dlibMove, DWORD dwOrigin,
                          ULONGLONG *plibNewPosition);
    HRESULT(WINAPI *SetSize)(IStream *This, ULONGLONG libNewSize);
    HRESULT(WINAPI *CopyTo)(IStream *This, IStream *pstm, ULONGLONG cb,
                            ULONGLONG *pcbRead, ULONGLONG *pcbWritten);
    HRESULT(WINAPI *Commit)(IStream *This, DWORD grfCommitFlags);
    HRESULT(WINAPI *Revert)(IStream *This);
    HRESULT(WINAPI *LockRegion)(IStream *This, ULONGLONG libOffset, ULONGLONG cb,
                                DWORD dwLockType);
    HRESULT(WINAPI *UnlockRegion)(IStream *This, ULONGLONG libOffset, ULONGLONG cb,
                                  DWORD dwLockType);
    HRESULT(WINAPI *Stat)(IStream *This, STATSTG *pstatstg, DWORD grfStatFlag);
    HRESULT(WINAPI *Clone)(IStream *This, IStream **ppstm);
} IStreamVtbl;

struct IStream
{
    const IStreamVtbl *lpVtbl;
};

typedef struct ILockBytes ILockBytes;

typedef struct ILockBytesVtbl
{
    HRESULT(WINAPI *QueryInterface)(ILockBytes *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(ILockBytes *This);
    ULONG(WINAPI *Release)(ILockBytes *This);
    HRESULT(WINAPI *ReadAt)(ILockBytes *This, ULONGLONG ulOffset, void *pv, ULONG cb,
                            ULONG *pcbRead);
    HRESULT(WINAPI *WriteAt)(ILockBytes *This, ULONGLONG ulOffset, const void *pv,
                             ULONG cb, ULONG *pcbWritten);
    HRESULT(WINAPI *Flush)(ILockBytes *This);
    HRESULT(WINAPI *SetSize)(ILockBytes *This, ULONGLONG cb);
    HRESULT(WINAPI *LockRegion)(ILockBytes *This, ULONGLONG libOffset, ULONGLONG cb,
                                DWORD dwLockType);
    HRESULT(WINAPI *UnlockRegion)(ILockBytes *This, ULONGLONG libOffset,
                                  ULONGLONG cb, DWORD dwLockType);
    HRESULT(WINAPI *Stat)(ILockBytes *This, STATSTG *pstatstg, DWORD grfStatFlag);
} ILockBytesVtbl;

struct ILockBytes
{
    const ILockBytesVtbl *lpVtbl;
};

#define STGM_READ 0x00000000UL
#define STGM_WRITE 0x00000001UL
#define STGM_READWRITE 0x00000002UL
#define STGM_SHARE_EXCLUSIVE 0x00000010UL
#define STGM_CREATE 0x00001000UL

#define STGMOVE_MOVE 0UL
#define STGMOVE_COPY 1UL

#define STG_E_READFAULT ((HRESULT) 0x8003001EUL)

typedef OLECHAR **SNB;

typedef struct IEnumSTATSTG IEnumSTATSTG;

typedef struct IEnumSTATSTGVtbl
{
    HRESULT(WINAPI *QueryInterface)(IEnumSTATSTG *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IEnumSTATSTG *This);
    ULONG(WINAPI *Release)(IEnumSTATSTG *This);
    HRESULT(WINAPI *Next)(IEnumSTATSTG *This, ULONG celt, STATSTG *rgelt, ULONG *pceltFetched);
    HRESULT(WINAPI *Skip)(IEnumSTATSTG *This, ULONG celt);
    HRESULT(WINAPI *Reset)(IEnumSTATSTG *This);
    HRESULT(WINAPI *Clone)(IEnumSTATSTG *This, IEnumSTATSTG **ppenum);
} IEnumSTATSTGVtbl;

struct IEnumSTATSTG
{
    const IEnumSTATSTGVtbl *lpVtbl;
};

typedef struct IStorage IStorage;

typedef struct IStorageVtbl
{
    HRESULT(WINAPI *QueryInterface)(IStorage *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IStorage *This);
    ULONG(WINAPI *Release)(IStorage *This);
    HRESULT(WINAPI *CreateStream)(IStorage *This, const OLECHAR *pwcsName, DWORD grfMode,
                                  DWORD reserved1, DWORD reserved2, IStream **ppstm);
    HRESULT(WINAPI *OpenStream)(IStorage *This, const OLECHAR *pwcsName, void *reserved1,
                                DWORD grfMode, DWORD reserved2, IStream **ppstm);
    HRESULT(WINAPI *CreateStorage)(IStorage *This, const OLECHAR *pwcsName, DWORD grfMode,
                                   DWORD dwStgFmt, DWORD reserved2, IStorage **ppstg);
    HRESULT(WINAPI *OpenStorage)(IStorage *This, const OLECHAR *pwcsName, IStorage *pstgPriority,
                                 DWORD grfMode, SNB snbExclude, DWORD reserved, IStorage **ppstg);
    HRESULT(WINAPI *CopyTo)(IStorage *This, DWORD ciidExclude, const IID *rgiidExclude,
                            SNB snbExclude, IStorage *pstgDest);
    HRESULT(WINAPI *MoveElementTo)(IStorage *This, const OLECHAR *pwcsName, IStorage *pstgDest,
                                   const OLECHAR *pwcsNewName, DWORD grfFlags);
    HRESULT(WINAPI *Commit)(IStorage *This, DWORD grfCommitFlags);
    HRESULT(WINAPI *Revert)(IStorage *This);
    HRESULT(WINAPI *EnumElements)(IStorage *This, DWORD reserved1, void *reserved2,
                                  DWORD reserved3, IEnumSTATSTG **ppenum);
    HRESULT(WINAPI *DestroyElement)(IStorage *This, const OLECHAR *pwcsName);
    HRESULT(WINAPI *RenameElement)(IStorage *This, const OLECHAR *pwcsOldName,
                                   const OLECHAR *pwcsNewName);
    HRESULT(WINAPI *SetElementTimes)(IStorage *This, const OLECHAR *pwcsName,
                                     const FILETIME *pctime, const FILETIME *patime,
                                     const FILETIME *pmtime);
    HRESULT(WINAPI *SetClass)(IStorage *This, REFCLSID clsid);
    HRESULT(WINAPI *SetStateBits)(IStorage *This, DWORD grfStateBits, DWORD grfMask);
    HRESULT(WINAPI *Stat)(IStorage *This, STATSTG *pstatstg, DWORD grfStatFlag);
} IStorageVtbl;

struct IStorage
{
    const IStorageVtbl *lpVtbl;
};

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
