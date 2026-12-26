/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's header, not kernel code. It is
 * built by a different compiler for a different target and keeps the Windows
 * spelling of the API it declares.
 *
 * The part of COM the programs of our OLE DLLs use (ADR-251), declared as
 * objidl.h would: an object begins with a pointer to its methods, each
 * stdcall with the object first, and a 64-bit value passed by value is the 8
 * bytes of a 64-bit integer on the stack.
 */

#ifndef OLE_FIXTURE_H
#define OLE_FIXTURE_H

typedef unsigned short OLECHAR;

typedef struct
{
    unsigned long Data1;
    unsigned short Data2;
    unsigned short Data3;
    unsigned char Data4[8];
} GUID;

typedef struct
{
    unsigned long dwLowDateTime;
    unsigned long dwHighDateTime;
} FILETIME;

typedef struct
{
    OLECHAR *pwcsName;
    unsigned long type;
    unsigned long long cbSize;
    FILETIME mtime;
    FILETIME ctime;
    FILETIME atime;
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
} ILockBytesVtbl;

struct ILockBytes
{
    const ILockBytesVtbl *lpVtbl;
};

typedef struct IEnumSTATSTG IEnumSTATSTG;

typedef struct
{
    long(__stdcall *QueryInterface)(IEnumSTATSTG *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(IEnumSTATSTG *This);
    unsigned long(__stdcall *Release)(IEnumSTATSTG *This);
    long(__stdcall *Next)(IEnumSTATSTG *This, unsigned long celt, STATSTG *rgelt,
                          unsigned long *pceltFetched);
    long(__stdcall *Skip)(IEnumSTATSTG *This, unsigned long celt);
    long(__stdcall *Reset)(IEnumSTATSTG *This);
    long(__stdcall *Clone)(IEnumSTATSTG *This, IEnumSTATSTG **ppenum);
} IEnumSTATSTGVtbl;

struct IEnumSTATSTG
{
    const IEnumSTATSTGVtbl *lpVtbl;
};

typedef struct IStorage IStorage;

typedef struct
{
    long(__stdcall *QueryInterface)(IStorage *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(IStorage *This);
    unsigned long(__stdcall *Release)(IStorage *This);
    long(__stdcall *CreateStream)(IStorage *This, const OLECHAR *pwcsName, unsigned long grfMode,
                                  unsigned long reserved1, unsigned long reserved2,
                                  IStream **ppstm);
    long(__stdcall *OpenStream)(IStorage *This, const OLECHAR *pwcsName, void *reserved1,
                                unsigned long grfMode, unsigned long reserved2, IStream **ppstm);
    long(__stdcall *CreateStorage)(IStorage *This, const OLECHAR *pwcsName,
                                   unsigned long grfMode, unsigned long dwStgFmt,
                                   unsigned long reserved2, IStorage **ppstg);
    long(__stdcall *OpenStorage)(IStorage *This, const OLECHAR *pwcsName, IStorage *pstgPriority,
                                 unsigned long grfMode, OLECHAR **snbExclude,
                                 unsigned long reserved, IStorage **ppstg);
    long(__stdcall *CopyTo)(IStorage *This, unsigned long ciidExclude, const GUID *rgiidExclude,
                            OLECHAR **snbExclude, IStorage *pstgDest);
    long(__stdcall *MoveElementTo)(IStorage *This, const OLECHAR *pwcsName, IStorage *pstgDest,
                                   const OLECHAR *pwcsNewName, unsigned long grfFlags);
    long(__stdcall *Commit)(IStorage *This, unsigned long grfCommitFlags);
    long(__stdcall *Revert)(IStorage *This);
    long(__stdcall *EnumElements)(IStorage *This, unsigned long reserved1, void *reserved2,
                                  unsigned long reserved3, IEnumSTATSTG **ppenum);
    long(__stdcall *DestroyElement)(IStorage *This, const OLECHAR *pwcsName);
    long(__stdcall *RenameElement)(IStorage *This, const OLECHAR *pwcsOldName,
                                   const OLECHAR *pwcsNewName);
    long(__stdcall *SetElementTimes)(IStorage *This, const OLECHAR *pwcsName,
                                     const FILETIME *pctime, const FILETIME *patime,
                                     const FILETIME *pmtime);
    long(__stdcall *SetClass)(IStorage *This, const GUID *clsid);
    long(__stdcall *SetStateBits)(IStorage *This, unsigned long grfStateBits,
                                  unsigned long grfMask);
    long(__stdcall *Stat)(IStorage *This, STATSTG *pstatstg, unsigned long grfStatFlag);
} IStorageVtbl;

struct IStorage
{
    const IStorageVtbl *lpVtbl;
};

typedef struct
{
    unsigned short cfFormat;
    void *ptd;
    unsigned long dwAspect;
    long lindex;
    unsigned long tymed;
} FORMATETC;

typedef struct
{
    unsigned long tymed;
    void *handle;
    void *pUnkForRelease;
} STGMEDIUM;

typedef struct IEnumFORMATETC IEnumFORMATETC;

typedef struct
{
    long(__stdcall *QueryInterface)(IEnumFORMATETC *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(IEnumFORMATETC *This);
    unsigned long(__stdcall *Release)(IEnumFORMATETC *This);
    long(__stdcall *Next)(IEnumFORMATETC *This, unsigned long celt, FORMATETC *rgelt,
                          unsigned long *pceltFetched);
    long(__stdcall *Skip)(IEnumFORMATETC *This, unsigned long celt);
    long(__stdcall *Reset)(IEnumFORMATETC *This);
    long(__stdcall *Clone)(IEnumFORMATETC *This, IEnumFORMATETC **ppenum);
} IEnumFORMATETCVtbl;

struct IEnumFORMATETC
{
    const IEnumFORMATETCVtbl *lpVtbl;
};

typedef struct IDataObject IDataObject;

typedef struct
{
    long(__stdcall *QueryInterface)(IDataObject *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(IDataObject *This);
    unsigned long(__stdcall *Release)(IDataObject *This);
    long(__stdcall *GetData)(IDataObject *This, FORMATETC *pformatetcIn, STGMEDIUM *pmedium);
    long(__stdcall *GetDataHere)(IDataObject *This, FORMATETC *pformatetc, STGMEDIUM *pmedium);
    long(__stdcall *QueryGetData)(IDataObject *This, FORMATETC *pformatetc);
    long(__stdcall *GetCanonicalFormatEtc)(IDataObject *This, FORMATETC *pformatectIn,
                                           FORMATETC *pformatetcOut);
    long(__stdcall *SetData)(IDataObject *This, FORMATETC *pformatetc, STGMEDIUM *pmedium,
                             int fRelease);
    long(__stdcall *EnumFormatEtc)(IDataObject *This, unsigned long dwDirection,
                                   IEnumFORMATETC **ppenumFormatEtc);
    long(__stdcall *DAdvise)(IDataObject *This, FORMATETC *pformatetc, unsigned long advf,
                             void *pAdvSink, unsigned long *pdwConnection);
    long(__stdcall *DUnadvise)(IDataObject *This, unsigned long dwConnection);
    long(__stdcall *EnumDAdvise)(IDataObject *This, void **ppenumAdvise);
} IDataObjectVtbl;

struct IDataObject
{
    const IDataObjectVtbl *lpVtbl;
};

#define TYMED_NULL 0UL
#define TYMED_HGLOBAL 1UL
#define TYMED_ISTORAGE 8UL
#define TYMED_GDI 16UL
#define TYMED_MFPICT 32UL
#define DV_E_FORMATETC ((long) 0x80040064UL)
#define DV_E_TYMED ((long) 0x80040069UL)
#define CO_E_NOTINITIALIZED ((long) 0x800401F0UL)

#define S_OK 0L
#define S_FALSE 1L
#define E_NOTIMPL ((long) 0x80004001UL)
#define E_NOINTERFACE ((long) 0x80004002UL)
#define E_INVALIDARG ((long) 0x80070057UL)
#define STG_E_FILENOTFOUND ((long) 0x80030002UL)
#define STG_E_ACCESSDENIED ((long) 0x80030005UL)
#define STG_E_INVALIDPOINTER ((long) 0x80030009UL)
#define STG_E_READFAULT ((long) 0x8003001EUL)
#define STG_E_FILEALREADYEXISTS ((long) 0x80030050UL)
#define STG_E_INVALIDNAME ((long) 0x800300FCUL)
#define STG_E_INVALIDFLAG ((long) 0x800300FFUL)

#define STATFLAG_NONAME 1UL

#define STGM_READ 0x00000000UL
#define STGM_READWRITE 0x00000002UL
#define STGM_SHARE_EXCLUSIVE 0x00000010UL
#define STGM_CREATE 0x00001000UL
#define STGM_TRANSACTED 0x00010000UL
#define STGM_DELETEONRELEASE 0x04000000UL

#define STGTY_STORAGE 1UL
#define STGTY_STREAM 2UL

static int ole_same(const void *left, const void *right, unsigned long length)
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

/* Whether a wide string reads as the text. */
static int ole_same_text(const OLECHAR *wide, const char *text)
{
    if (wide == 0) {
        return 0;
    }
    for (; *text != 0; wide++, text++) {
        if (*wide != (unsigned char) *text) {
            return 0;
        }
    }

    return *wide == 0;
}

#endif /* OLE_FIXTURE_H */
