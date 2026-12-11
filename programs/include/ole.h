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
#define OLE_S_STATIC ((HRESULT) 0x00040001L)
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
    HRESULT(WINAPI *CopyTo)(IStream *This, IStream *pstm, ULONGLONG cb, ULONGLONG *pcbRead,
                            ULONGLONG *pcbWritten);
    HRESULT(WINAPI *Commit)(IStream *This, DWORD grfCommitFlags);
    HRESULT(WINAPI *Revert)(IStream *This);
    HRESULT(WINAPI *LockRegion)(IStream *This, ULONGLONG libOffset, ULONGLONG cb, DWORD dwLockType);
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
    HRESULT(WINAPI *WriteAt)(ILockBytes *This, ULONGLONG ulOffset, const void *pv, ULONG cb,
                             ULONG *pcbWritten);
    HRESULT(WINAPI *Flush)(ILockBytes *This);
    HRESULT(WINAPI *SetSize)(ILockBytes *This, ULONGLONG cb);
    HRESULT(WINAPI *LockRegion)(ILockBytes *This, ULONGLONG libOffset, ULONGLONG cb,
                                DWORD dwLockType);
    HRESULT(WINAPI *UnlockRegion)(ILockBytes *This, ULONGLONG libOffset, ULONGLONG cb,
                                  DWORD dwLockType);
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
    HRESULT(WINAPI *EnumElements)(IStorage *This, DWORD reserved1, void *reserved2, DWORD reserved3,
                                  IEnumSTATSTG **ppenum);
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

typedef WORD CLIPFORMAT;

typedef struct FORMATETC
{
    CLIPFORMAT cfFormat;
    void *ptd;
    DWORD dwAspect;
    LONG lindex;
    DWORD tymed;
} FORMATETC;

typedef struct STGMEDIUM
{
    DWORD tymed;
    union
    {
        HANDLE hBitmap;
        HANDLE hMetaFilePict;
        HANDLE hEnhMetaFile;
        HANDLE hGlobal;
        OLECHAR *lpszFileName;
        IStream *pstm;
        IStorage *pstg;
    } u;
    IUnknown *pUnkForRelease;
} STGMEDIUM;

#define TYMED_NULL 0UL
#define TYMED_HGLOBAL 1UL
#define TYMED_FILE 2UL
#define TYMED_ISTREAM 4UL
#define TYMED_ISTORAGE 8UL
#define TYMED_GDI 16UL
#define TYMED_MFPICT 32UL
#define TYMED_ENHMF 64UL

#define DVASPECT_CONTENT 1UL
#define DATADIR_GET 1UL

#define DV_E_FORMATETC ((HRESULT) 0x80040064UL)
#define DV_E_TYMED ((HRESULT) 0x80040069UL)
#define DATA_S_SAMEFORMATETC ((HRESULT) 0x00040130UL)
#define OLE_E_ADVISENOTSUPPORTED ((HRESULT) 0x80040003UL)
#define CLIPBRD_E_CANT_OPEN ((HRESULT) 0x800401D0UL)
#define CLIPBRD_E_CANT_EMPTY ((HRESULT) 0x800401D1UL)
#define CLIPBRD_E_CANT_SET ((HRESULT) 0x800401D2UL)
#define CLIPBRD_E_CANT_CLOSE ((HRESULT) 0x800401D4UL)

typedef struct IEnumFORMATETC IEnumFORMATETC;

typedef struct IEnumFORMATETCVtbl
{
    HRESULT(WINAPI *QueryInterface)(IEnumFORMATETC *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IEnumFORMATETC *This);
    ULONG(WINAPI *Release)(IEnumFORMATETC *This);
    HRESULT(WINAPI *Next)(IEnumFORMATETC *This, ULONG celt, FORMATETC *rgelt, ULONG *pceltFetched);
    HRESULT(WINAPI *Skip)(IEnumFORMATETC *This, ULONG celt);
    HRESULT(WINAPI *Reset)(IEnumFORMATETC *This);
    HRESULT(WINAPI *Clone)(IEnumFORMATETC *This, IEnumFORMATETC **ppenum);
} IEnumFORMATETCVtbl;

struct IEnumFORMATETC
{
    const IEnumFORMATETCVtbl *lpVtbl;
};

typedef struct IDataObject IDataObject;

typedef struct IDataObjectVtbl
{
    HRESULT(WINAPI *QueryInterface)(IDataObject *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IDataObject *This);
    ULONG(WINAPI *Release)(IDataObject *This);
    HRESULT(WINAPI *GetData)(IDataObject *This, FORMATETC *pformatetcIn, STGMEDIUM *pmedium);
    HRESULT(WINAPI *GetDataHere)(IDataObject *This, FORMATETC *pformatetc, STGMEDIUM *pmedium);
    HRESULT(WINAPI *QueryGetData)(IDataObject *This, FORMATETC *pformatetc);
    HRESULT(WINAPI *GetCanonicalFormatEtc)(IDataObject *This, FORMATETC *pformatectIn,
                                           FORMATETC *pformatetcOut);
    HRESULT(WINAPI *SetData)(IDataObject *This, FORMATETC *pformatetc, STGMEDIUM *pmedium,
                             BOOL fRelease);
    HRESULT(WINAPI *EnumFormatEtc)(IDataObject *This, DWORD dwDirection,
                                   IEnumFORMATETC **ppenumFormatEtc);
    HRESULT(WINAPI *DAdvise)(IDataObject *This, FORMATETC *pformatetc, DWORD advf,
                             IUnknown *pAdvSink, DWORD *pdwConnection);
    HRESULT(WINAPI *DUnadvise)(IDataObject *This, DWORD dwConnection);
    HRESULT(WINAPI *EnumDAdvise)(IDataObject *This, IUnknown **ppenumAdvise);
} IDataObjectVtbl;

struct IDataObject
{
    const IDataObjectVtbl *lpVtbl;
};

typedef struct IMoniker IMoniker;
typedef struct IBindCtx IBindCtx;
typedef struct IEnumMoniker IEnumMoniker;
typedef struct IRunningObjectTable IRunningObjectTable;

typedef struct IMonikerVtbl
{
    HRESULT(WINAPI *QueryInterface)(IMoniker *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IMoniker *This);
    ULONG(WINAPI *Release)(IMoniker *This);
    HRESULT(WINAPI *GetClassID)(IMoniker *This, CLSID *pClassID);
    HRESULT(WINAPI *IsDirty)(IMoniker *This);
    HRESULT(WINAPI *Load)(IMoniker *This, IStream *pStm);
    HRESULT(WINAPI *Save)(IMoniker *This, IStream *pStm, BOOL fClearDirty);
    HRESULT(WINAPI *GetSizeMax)(IMoniker *This, ULONGLONG *pcbSize);
    HRESULT(WINAPI *BindToObject)(IMoniker *This, IBindCtx *pbc, IMoniker *pmkToLeft,
                                  REFIID riidResult, void **ppvResult);
    HRESULT(WINAPI *BindToStorage)(IMoniker *This, IBindCtx *pbc, IMoniker *pmkToLeft, REFIID riid,
                                   void **ppvObj);
    HRESULT(WINAPI *Reduce)(IMoniker *This, IBindCtx *pbc, DWORD dwReduceHowFar,
                            IMoniker **ppmkToLeft, IMoniker **ppmkReduced);
    HRESULT(WINAPI *ComposeWith)(IMoniker *This, IMoniker *pmkRight, BOOL fOnlyIfNotGeneric,
                                 IMoniker **ppmkComposite);
    HRESULT(WINAPI *Enum)(IMoniker *This, BOOL fForward, IEnumMoniker **ppenumMoniker);
    HRESULT(WINAPI *IsEqual)(IMoniker *This, IMoniker *pmkOtherMoniker);
    HRESULT(WINAPI *Hash)(IMoniker *This, DWORD *pdwHash);
    HRESULT(WINAPI *IsRunning)(IMoniker *This, IBindCtx *pbc, IMoniker *pmkToLeft,
                               IMoniker *pmkNewlyRunning);
    HRESULT(WINAPI *GetTimeOfLastChange)(IMoniker *This, IBindCtx *pbc, IMoniker *pmkToLeft,
                                         FILETIME *pFileTime);
    HRESULT(WINAPI *Inverse)(IMoniker *This, IMoniker **ppmk);
    HRESULT(WINAPI *CommonPrefixWith)(IMoniker *This, IMoniker *pmkOther, IMoniker **ppmkPrefix);
    HRESULT(WINAPI *RelativePathTo)(IMoniker *This, IMoniker *pmkOther, IMoniker **ppmkRelPath);
    HRESULT(WINAPI *GetDisplayName)(IMoniker *This, IBindCtx *pbc, IMoniker *pmkToLeft,
                                    OLECHAR **ppszDisplayName);
    HRESULT(WINAPI *ParseDisplayName)(IMoniker *This, IBindCtx *pbc, IMoniker *pmkToLeft,
                                      OLECHAR *pszDisplayName, ULONG *pchEaten, IMoniker **ppmkOut);
    HRESULT(WINAPI *IsSystemMoniker)(IMoniker *This, DWORD *pdwMksys);
} IMonikerVtbl;

struct IMoniker
{
    const IMonikerVtbl *lpVtbl;
};

typedef struct IEnumMonikerVtbl
{
    HRESULT(WINAPI *QueryInterface)(IEnumMoniker *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IEnumMoniker *This);
    ULONG(WINAPI *Release)(IEnumMoniker *This);
    HRESULT(WINAPI *Next)(IEnumMoniker *This, ULONG celt, IMoniker **rgelt, ULONG *pceltFetched);
    HRESULT(WINAPI *Skip)(IEnumMoniker *This, ULONG celt);
    HRESULT(WINAPI *Reset)(IEnumMoniker *This);
    HRESULT(WINAPI *Clone)(IEnumMoniker *This, IEnumMoniker **ppenum);
} IEnumMonikerVtbl;

struct IEnumMoniker
{
    const IEnumMonikerVtbl *lpVtbl;
};

typedef struct IRunningObjectTableVtbl
{
    HRESULT(WINAPI *QueryInterface)(IRunningObjectTable *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IRunningObjectTable *This);
    ULONG(WINAPI *Release)(IRunningObjectTable *This);
    HRESULT(WINAPI *Register)(IRunningObjectTable *This, DWORD grfFlags, IUnknown *punkObject,
                              IMoniker *pmkObjectName, DWORD *pdwRegister);
    HRESULT(WINAPI *Revoke)(IRunningObjectTable *This, DWORD dwRegister);
    HRESULT(WINAPI *IsRunning)(IRunningObjectTable *This, IMoniker *pmkObjectName);
    HRESULT(WINAPI *GetObject)(IRunningObjectTable *This, IMoniker *pmkObjectName,
                               IUnknown **ppunkObject);
    HRESULT(WINAPI *NoteChangeTime)(IRunningObjectTable *This, DWORD dwRegister,
                                    FILETIME *pfiletime);
    HRESULT(WINAPI *GetTimeOfLastChange)(IRunningObjectTable *This, IMoniker *pmkObjectName,
                                         FILETIME *pfiletime);
    HRESULT(WINAPI *EnumRunning)(IRunningObjectTable *This, IEnumMoniker **ppenumMoniker);
} IRunningObjectTableVtbl;

struct IRunningObjectTable
{
    const IRunningObjectTableVtbl *lpVtbl;
};

typedef struct BIND_OPTS
{
    DWORD cbStruct;
    DWORD grfFlags;
    DWORD grfMode;
    DWORD dwTickCountDeadline;
} BIND_OPTS;

typedef struct IBindCtxVtbl
{
    HRESULT(WINAPI *QueryInterface)(IBindCtx *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IBindCtx *This);
    ULONG(WINAPI *Release)(IBindCtx *This);
    HRESULT(WINAPI *RegisterObjectBound)(IBindCtx *This, IUnknown *punk);
    HRESULT(WINAPI *RevokeObjectBound)(IBindCtx *This, IUnknown *punk);
    HRESULT(WINAPI *ReleaseBoundObjects)(IBindCtx *This);
    HRESULT(WINAPI *SetBindOptions)(IBindCtx *This, BIND_OPTS *pbindopts);
    HRESULT(WINAPI *GetBindOptions)(IBindCtx *This, BIND_OPTS *pbindopts);
    HRESULT(WINAPI *GetRunningObjectTable)(IBindCtx *This, IRunningObjectTable **pprot);
    HRESULT(WINAPI *RegisterObjectParam)(IBindCtx *This, OLECHAR *pszKey, IUnknown *punk);
    HRESULT(WINAPI *GetObjectParam)(IBindCtx *This, OLECHAR *pszKey, IUnknown **ppunk);
    HRESULT(WINAPI *EnumObjectParam)(IBindCtx *This, IUnknown **ppenum);
    HRESULT(WINAPI *RevokeObjectParam)(IBindCtx *This, OLECHAR *pszKey);
} IBindCtxVtbl;

struct IBindCtx
{
    const IBindCtxVtbl *lpVtbl;
};

#define MKSYS_NONE 0UL
#define MKSYS_GENERICCOMPOSITE 1UL
#define MKSYS_FILEMONIKER 2UL
#define MKSYS_ITEMMONIKER 4UL

#define MK_S_REDUCED_TO_SELF ((HRESULT) 0x000401E2UL)
#define MK_S_MONIKERALREADYREGISTERED ((HRESULT) 0x000401E7UL)
#define MK_E_UNAVAILABLE ((HRESULT) 0x800401E3UL)
#define MK_E_NOINVERSE ((HRESULT) 0x800401ECUL)
#define MK_E_NOSTORAGE ((HRESULT) 0x800401EDUL)
#define MK_E_NOPREFIX ((HRESULT) 0x800401EEUL)
#define MK_E_SYNTAX ((HRESULT) 0x800401E4UL)
#define MK_E_NOTBINDABLE ((HRESULT) 0x800401E8UL)
#define MK_E_NEEDGENERIC ((HRESULT) 0x80040002UL)

#define DRAGDROP_S_DROP ((HRESULT) 0x00040100UL)
#define DRAGDROP_S_CANCEL ((HRESULT) 0x00040101UL)
#define DRAGDROP_S_USEDEFAULTCURSORS ((HRESULT) 0x00040102UL)
#define DRAGDROP_E_NOTREGISTERED ((HRESULT) 0x80040100UL)
#define DRAGDROP_E_ALREADYREGISTERED ((HRESULT) 0x80040101UL)
#define DRAGDROP_E_INVALIDHWND ((HRESULT) 0x80040102UL)

#define DROPEFFECT_NONE 0UL
#define DROPEFFECT_COPY 1UL
#define DROPEFFECT_MOVE 2UL
#define DROPEFFECT_LINK 4UL
#define DROPEFFECT_SCROLL 0x80000000UL

/* The keys and buttons a drag reports, as the mouse messages' MK_ flags, with OLE's own MK_ALT. */
#define MK_LBUTTON 0x0001UL
#define MK_RBUTTON 0x0002UL
#define MK_SHIFT 0x0004UL
#define MK_CONTROL 0x0008UL
#define MK_MBUTTON 0x0010UL
#define MK_ALT 0x0020UL

typedef struct
{
    LONG x;
    LONG y;
} POINTL;

typedef struct IDropSource IDropSource;

typedef struct IDropSourceVtbl
{
    HRESULT(WINAPI *QueryInterface)(IDropSource *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IDropSource *This);
    ULONG(WINAPI *Release)(IDropSource *This);
    HRESULT(WINAPI *QueryContinueDrag)(IDropSource *This, BOOL fEscapePressed, DWORD grfKeyState);
    HRESULT(WINAPI *GiveFeedback)(IDropSource *This, DWORD dwEffect);
} IDropSourceVtbl;

struct IDropSource
{
    const IDropSourceVtbl *lpVtbl;
};

typedef struct IDropTarget IDropTarget;

typedef struct IDropTargetVtbl
{
    HRESULT(WINAPI *QueryInterface)(IDropTarget *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IDropTarget *This);
    ULONG(WINAPI *Release)(IDropTarget *This);
    HRESULT(WINAPI *DragEnter)(IDropTarget *This, IDataObject *pDataObj, DWORD grfKeyState,
                               POINTL pt, DWORD *pdwEffect);
    HRESULT(WINAPI *DragOver)(IDropTarget *This, DWORD grfKeyState, POINTL pt, DWORD *pdwEffect);
    HRESULT(WINAPI *DragLeave)(IDropTarget *This);
    HRESULT(WINAPI *Drop)(IDropTarget *This, IDataObject *pDataObj, DWORD grfKeyState, POINTL pt,
                          DWORD *pdwEffect);
} IDropTargetVtbl;

struct IDropTarget
{
    const IDropTargetVtbl *lpVtbl;
};

typedef struct IPersistFile IPersistFile;

typedef struct IPersistFileVtbl
{
    HRESULT(WINAPI *QueryInterface)(IPersistFile *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IPersistFile *This);
    ULONG(WINAPI *Release)(IPersistFile *This);
    HRESULT(WINAPI *GetClassID)(IPersistFile *This, CLSID *pClassID);
    HRESULT(WINAPI *IsDirty)(IPersistFile *This);
    HRESULT(WINAPI *Load)(IPersistFile *This, const OLECHAR *pszFileName, DWORD dwMode);
    HRESULT(WINAPI *Save)(IPersistFile *This, const OLECHAR *pszFileName, BOOL fRemember);
    HRESULT(WINAPI *SaveCompleted)(IPersistFile *This, const OLECHAR *pszFileName);
    HRESULT(WINAPI *GetCurFile)(IPersistFile *This, OLECHAR **ppszFileName);
} IPersistFileVtbl;

struct IPersistFile
{
    const IPersistFileVtbl *lpVtbl;
};

/* SHELL32's, which OLE32 serves here (ADR-289). An item ID list is left opaque. */
typedef struct IShellLinkA IShellLinkA;

typedef struct IShellLinkAVtbl
{
    HRESULT(WINAPI *QueryInterface)(IShellLinkA *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(IShellLinkA *This);
    ULONG(WINAPI *Release)(IShellLinkA *This);
    HRESULT(WINAPI *GetPath)(IShellLinkA *This, char *pszFile, int cchMaxPath,
                             WIN32_FIND_DATAA *pfd, DWORD fFlags);
    HRESULT(WINAPI *GetIDList)(IShellLinkA *This, void **ppidl);
    HRESULT(WINAPI *SetIDList)(IShellLinkA *This, const void *pidl);
    HRESULT(WINAPI *GetDescription)(IShellLinkA *This, char *pszName, int cchMaxName);
    HRESULT(WINAPI *SetDescription)(IShellLinkA *This, const char *pszName);
    HRESULT(WINAPI *GetWorkingDirectory)(IShellLinkA *This, char *pszDir, int cchMaxPath);
    HRESULT(WINAPI *SetWorkingDirectory)(IShellLinkA *This, const char *pszDir);
    HRESULT(WINAPI *GetArguments)(IShellLinkA *This, char *pszArgs, int cchMaxPath);
    HRESULT(WINAPI *SetArguments)(IShellLinkA *This, const char *pszArgs);
    HRESULT(WINAPI *GetHotkey)(IShellLinkA *This, WORD *pwHotkey);
    HRESULT(WINAPI *SetHotkey)(IShellLinkA *This, WORD wHotkey);
    HRESULT(WINAPI *GetShowCmd)(IShellLinkA *This, int *piShowCmd);
    HRESULT(WINAPI *SetShowCmd)(IShellLinkA *This, int iShowCmd);
    HRESULT(WINAPI *GetIconLocation)(IShellLinkA *This, char *pszIconPath, int cchIconPath,
                                     int *piIcon);
    HRESULT(WINAPI *SetIconLocation)(IShellLinkA *This, const char *pszIconPath, int iIcon);
    HRESULT(WINAPI *SetRelativePath)(IShellLinkA *This, const char *pszPathRel, DWORD dwReserved);
    HRESULT(WINAPI *Resolve)(IShellLinkA *This, HWND hwnd, DWORD fFlags);
    HRESULT(WINAPI *SetPath)(IShellLinkA *This, const char *pszFile);
} IShellLinkAVtbl;

struct IShellLinkA
{
    const IShellLinkAVtbl *lpVtbl;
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
