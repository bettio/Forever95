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
 * OLEAUT32.DLL, our own, in ring 3 (ADR-251), with Windows 95's ordinals:
 * what MFC's ANSI layer reaches outside automation. BSTRs are kept in task
 * memory, their byte length in the DWORD before them and a wide NUL after;
 * VARIANTs of the types OLE 2 automation has are cleared and copied, by
 * reference too; and each thread has its error object. What only automation
 * reaches is in stubs.c.
 */

#include "ole.h"

typedef OLECHAR *BSTR;
typedef WORD VARTYPE;

typedef struct VARIANT
{
    VARTYPE vt;
    WORD wReserved1;
    WORD wReserved2;
    WORD wReserved3;
    union
    {
        BYTE bVal;
        short iVal;
        LONG lVal;
        LONGLONG llVal;
        BSTR bstrVal;
        IUnknown *punkVal;
        void *parray;
        void *byref;
        struct VARIANT *pvarVal;
    } u;
} VARIANT;

#define VT_EMPTY 0
#define VT_NULL 1
#define VT_I2 2
#define VT_I4 3
#define VT_R4 4
#define VT_R8 5
#define VT_CY 6
#define VT_DATE 7
#define VT_BSTR 8
#define VT_DISPATCH 9
#define VT_ERROR 10
#define VT_BOOL 11
#define VT_VARIANT 12
#define VT_UNKNOWN 13
#define VT_UI1 17
#define VT_ARRAY 0x2000
#define VT_BYREF 0x4000
#define VT_TYPEMASK 0x0FFF

#define DISP_E_BADVARTYPE ((HRESULT) 0x80020008UL)

__declspec(dllimport) void *WINAPI CoTaskMemAlloc(ULONG cb);
__declspec(dllimport) void WINAPI CoTaskMemFree(void *pv);

/* SafeArrayDestroy and SafeArrayCopy, still stubs (stubs.c). */
DWORD WINAPI SafeArrayDestroy(DWORD psa);
DWORD WINAPI SafeArrayCopy(DWORD psa, DWORD ppsaOut);

static DWORD error_slot = TLS_OUT_OF_INDEXES;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reserved;

    if (reason == DLL_PROCESS_ATTACH) {
        error_slot = TlsAlloc();
        return error_slot != TLS_OUT_OF_INDEXES;
    }
    if (reason == DLL_PROCESS_DETACH) {
        (void) TlsFree(error_slot);
    }

    return TRUE;
}

/* A BSTR of length bytes, copied from bytes when there are any, NUL after. */
static BSTR bstr_new(const void *bytes, ULONG length)
{
    BYTE *block = CoTaskMemAlloc(sizeof(DWORD) + length + sizeof(OLECHAR));

    if (block == 0) {
        return 0;
    }
    *(DWORD *) block = length;
    for (ULONG index = 0; index < length; index++) {
        block[sizeof(DWORD) + index] = bytes != 0 ? ((const BYTE *) bytes)[index] : 0;
    }
    block[sizeof(DWORD) + length] = 0;
    block[sizeof(DWORD) + length + 1] = 0;

    return (BSTR) (block + sizeof(DWORD));
}

BSTR WINAPI SysAllocString(const OLECHAR *psz)
{
    ULONG length = 0;

    if (psz == 0) {
        return 0;
    }
    while (psz[length] != 0) {
        length++;
    }

    return bstr_new(psz, length * sizeof(OLECHAR));
}

BSTR WINAPI SysAllocStringLen(const OLECHAR *pch, UINT cch)
{
    return bstr_new(pch, cch * sizeof(OLECHAR));
}

BSTR WINAPI SysAllocStringByteLen(const char *psz, UINT len)
{
    return bstr_new(psz, len);
}

void WINAPI SysFreeString(BSTR bstr)
{
    if (bstr != 0) {
        CoTaskMemFree((BYTE *) bstr - sizeof(DWORD));
    }
}

UINT WINAPI SysStringByteLen(BSTR bstr)
{
    return bstr != 0 ? (UINT) * (const DWORD *) ((const BYTE *) bstr - sizeof(DWORD)) : 0;
}

UINT WINAPI SysStringLen(BSTR bstr)
{
    return SysStringByteLen(bstr) / sizeof(OLECHAR);
}

void WINAPI VariantInit(VARIANT *pvarg)
{
    pvarg->vt = VT_EMPTY;
}

/* The types OLE 2 automation has, alone or as an array or reference of them. */
static BOOL type_valid(VARTYPE vt)
{
    VARTYPE base = vt & VT_TYPEMASK;

    if ((vt & ~(VT_TYPEMASK | VT_ARRAY | VT_BYREF)) != 0) {
        return FALSE;
    }

    return base <= VT_UNKNOWN || base == VT_UI1;
}

HRESULT WINAPI VariantClear(VARIANT *pvarg)
{
    if (pvarg == 0) {
        return E_INVALIDARG;
    }
    if (!type_valid(pvarg->vt)) {
        return DISP_E_BADVARTYPE;
    }
    if ((pvarg->vt & VT_BYREF) == 0) {
        if ((pvarg->vt & VT_ARRAY) != 0) {
            (void) SafeArrayDestroy((DWORD) pvarg->u.parray);
        } else if (pvarg->vt == VT_BSTR) {
            SysFreeString(pvarg->u.bstrVal);
        } else if ((pvarg->vt == VT_DISPATCH || pvarg->vt == VT_UNKNOWN) &&
                   pvarg->u.punkVal != 0) {
            (void) pvarg->u.punkVal->lpVtbl->Release(pvarg->u.punkVal);
        }
    }
    pvarg->vt = VT_EMPTY;

    return S_OK;
}

/* A value's own copy: a BSTR anew, an interface with a reference more. */
static HRESULT copy_value(VARIANT *dest, VARTYPE vt, const void *value)
{
    dest->vt = vt;
    switch (vt) {
    case VT_BSTR: {
        BSTR from = *(const BSTR *) value;

        dest->u.bstrVal = from != 0 ? SysAllocStringByteLen((const char *) from,
                                                            SysStringByteLen(from))
                                    : 0;
        if (from != 0 && dest->u.bstrVal == 0) {
            dest->vt = VT_EMPTY;
            return E_OUTOFMEMORY;
        }
        return S_OK;
    }
    case VT_DISPATCH:
    case VT_UNKNOWN:
        dest->u.punkVal = *(IUnknown *const *) value;
        if (dest->u.punkVal != 0) {
            (void) dest->u.punkVal->lpVtbl->AddRef(dest->u.punkVal);
        }
        return S_OK;
    case VT_I2:
    case VT_BOOL:
        dest->u.iVal = *(const short *) value;
        return S_OK;
    case VT_UI1:
        dest->u.bVal = *(const BYTE *) value;
        return S_OK;
    case VT_I4:
    case VT_R4:
    case VT_ERROR:
        dest->u.lVal = *(const LONG *) value;
        return S_OK;
    case VT_R8:
    case VT_CY:
    case VT_DATE:
        dest->u.llVal = *(const LONGLONG *) value;
        return S_OK;
    default:
        return S_OK;
    }
}

HRESULT WINAPI VariantCopy(VARIANT *pvargDest, VARIANT *pvargSrc)
{
    HRESULT answer;

    if (pvargDest == 0 || pvargSrc == 0) {
        return E_INVALIDARG;
    }
    if (!type_valid(pvargSrc->vt)) {
        return DISP_E_BADVARTYPE;
    }
    if (pvargDest == pvargSrc) {
        return S_OK;
    }
    answer = VariantClear(pvargDest);
    if (answer != S_OK) {
        return answer;
    }
    if ((pvargSrc->vt & (VT_BYREF | VT_ARRAY)) == VT_ARRAY) {
        pvargDest->vt = pvargSrc->vt;
        return (HRESULT) SafeArrayCopy((DWORD) pvargSrc->u.parray, (DWORD) &pvargDest->u.parray);
    }
    if ((pvargSrc->vt & VT_BYREF) != 0) {
        *pvargDest = *pvargSrc;
        return S_OK;
    }
    pvargDest->wReserved1 = pvargSrc->wReserved1;
    pvargDest->wReserved2 = pvargSrc->wReserved2;
    pvargDest->wReserved3 = pvargSrc->wReserved3;
    pvargDest->u.llVal = pvargSrc->u.llVal;

    return copy_value(pvargDest, pvargSrc->vt, &pvargSrc->u);
}

/* A reference copied as the value it names; a VARIANT named so, one level down. */
HRESULT WINAPI VariantCopyInd(VARIANT *pvarDest, VARIANT *pvargSrc)
{
    VARTYPE base;
    HRESULT answer;

    if (pvarDest == 0 || pvargSrc == 0) {
        return E_INVALIDARG;
    }
    if ((pvargSrc->vt & VT_BYREF) == 0) {
        return VariantCopy(pvarDest, pvargSrc);
    }
    if (!type_valid(pvargSrc->vt)) {
        return DISP_E_BADVARTYPE;
    }
    base = pvargSrc->vt & (VARTYPE) ~VT_BYREF;
    if (base == VT_VARIANT) {
        VARIANT named = *pvargSrc->u.pvarVal;

        if ((named.vt & VT_BYREF) != 0) {
            return E_INVALIDARG;
        }
        return VariantCopy(pvarDest, &named);
    }
    if (pvarDest != pvargSrc) {
        answer = VariantClear(pvarDest);
        if (answer != S_OK) {
            return answer;
        }
    }
    if ((base & VT_ARRAY) != 0) {
        pvarDest->vt = base;
        return (HRESULT) SafeArrayCopy(*(DWORD *) pvargSrc->u.byref, (DWORD) &pvarDest->u.parray);
    }

    return copy_value(pvarDest, base, pvargSrc->u.byref);
}

/*
 * The error object: what CreateErrorInfo makes, set through
 * ICreateErrorInfo and read through IErrorInfo, both faces of one object.
 * Each thread has one current, which GetErrorInfo hands over and forgets.
 */
static const IID iid_error_info = {0x1CF2B120, 0x547D, 0x101B,
                                   {0x8E, 0x65, 0x08, 0x00, 0x2B, 0x2B, 0xD1, 0x19}};
static const IID iid_create_error_info = {0x22F03340, 0x547D, 0x101B,
                                          {0x8E, 0x65, 0x08, 0x00, 0x2B, 0x2B, 0xD1, 0x19}};
static const IID iid_unknown = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

typedef struct ErrorInfo
{
    const void *read_methods;
    const void *create_methods;
    LONG references;
    GUID guid;
    BSTR source;
    BSTR description;
    BSTR help_file;
    DWORD help_context;
} ErrorInfo;

#define FROM_CREATE(This) ((ErrorInfo *) ((BYTE *) (This) - sizeof(void *)))

static HRESULT error_query(ErrorInfo *error, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &iid_unknown) || ole_guid_equal(riid, &iid_error_info)) {
        *ppvObject = &error->read_methods;
    } else if (ole_guid_equal(riid, &iid_create_error_info)) {
        *ppvObject = &error->create_methods;
    } else {
        *ppvObject = 0;
        return E_NOINTERFACE;
    }
    error->references++;

    return S_OK;
}

static ULONG error_release(ErrorInfo *error)
{
    LONG left = --error->references;

    if (left == 0) {
        SysFreeString(error->source);
        SysFreeString(error->description);
        SysFreeString(error->help_file);
        (void) HeapFree(GetProcessHeap(), 0, error);
    }

    return (ULONG) left;
}

static HRESULT copy_out(BSTR from, BSTR *out)
{
    if (out == 0) {
        return E_INVALIDARG;
    }
    *out = from != 0 ? SysAllocStringByteLen((const char *) from, SysStringByteLen(from)) : 0;

    return from == 0 || *out != 0 ? S_OK : E_OUTOFMEMORY;
}

static HRESULT copy_in(BSTR *to, const OLECHAR *from)
{
    BSTR copy = SysAllocString(from);

    if (from != 0 && copy == 0) {
        return E_OUTOFMEMORY;
    }
    SysFreeString(*to);
    *to = copy;

    return S_OK;
}

static HRESULT WINAPI read_query(ErrorInfo *This, REFIID riid, void **ppvObject)
{
    return error_query(This, riid, ppvObject);
}

static ULONG WINAPI read_add_ref(ErrorInfo *This)
{
    return (ULONG) ++This->references;
}

static ULONG WINAPI read_release(ErrorInfo *This)
{
    return error_release(This);
}

static HRESULT WINAPI read_guid(ErrorInfo *This, GUID *pGUID)
{
    if (pGUID == 0) {
        return E_INVALIDARG;
    }
    *pGUID = This->guid;

    return S_OK;
}

static HRESULT WINAPI read_source(ErrorInfo *This, BSTR *pBstrSource)
{
    return copy_out(This->source, pBstrSource);
}

static HRESULT WINAPI read_description(ErrorInfo *This, BSTR *pBstrDescription)
{
    return copy_out(This->description, pBstrDescription);
}

static HRESULT WINAPI read_help_file(ErrorInfo *This, BSTR *pBstrHelpFile)
{
    return copy_out(This->help_file, pBstrHelpFile);
}

static HRESULT WINAPI read_help_context(ErrorInfo *This, DWORD *pdwHelpContext)
{
    if (pdwHelpContext == 0) {
        return E_INVALIDARG;
    }
    *pdwHelpContext = This->help_context;

    return S_OK;
}

static const struct
{
    void *methods[8];
} read_methods = {{read_query, read_add_ref, read_release, read_guid, read_source,
                   read_description, read_help_file, read_help_context}};

static HRESULT WINAPI create_query(void *This, REFIID riid, void **ppvObject)
{
    return error_query(FROM_CREATE(This), riid, ppvObject);
}

static ULONG WINAPI create_add_ref(void *This)
{
    return (ULONG) ++FROM_CREATE(This)->references;
}

static ULONG WINAPI create_release(void *This)
{
    return error_release(FROM_CREATE(This));
}

static HRESULT WINAPI create_guid(void *This, REFGUID rguid)
{
    if (rguid == 0) {
        return E_INVALIDARG;
    }
    FROM_CREATE(This)->guid = *rguid;

    return S_OK;
}

static HRESULT WINAPI create_source(void *This, OLECHAR *szSource)
{
    return copy_in(&FROM_CREATE(This)->source, szSource);
}

static HRESULT WINAPI create_description(void *This, OLECHAR *szDescription)
{
    return copy_in(&FROM_CREATE(This)->description, szDescription);
}

static HRESULT WINAPI create_help_file(void *This, OLECHAR *szHelpFile)
{
    return copy_in(&FROM_CREATE(This)->help_file, szHelpFile);
}

static HRESULT WINAPI create_help_context(void *This, DWORD dwHelpContext)
{
    FROM_CREATE(This)->help_context = dwHelpContext;

    return S_OK;
}

static const struct
{
    void *methods[8];
} create_methods = {{create_query, create_add_ref, create_release, create_guid, create_source,
                     create_description, create_help_file, create_help_context}};

/* The object answered through its ICreateErrorInfo face. */
HRESULT WINAPI CreateErrorInfo(void **pperrinfo)
{
    ErrorInfo *error;

    if (pperrinfo == 0) {
        return E_INVALIDARG;
    }
    error = HeapAlloc(GetProcessHeap(), 0, sizeof(ErrorInfo));
    if (error == 0) {
        *pperrinfo = 0;
        return E_OUTOFMEMORY;
    }
    error->read_methods = &read_methods;
    error->create_methods = &create_methods;
    error->references = 1;
    error->guid = (GUID) {0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};
    error->source = 0;
    error->description = 0;
    error->help_file = 0;
    error->help_context = 0;
    *pperrinfo = &error->create_methods;

    return S_OK;
}

/* The thread's error object, held until replaced or handed over; NULL clears it. */
HRESULT WINAPI SetErrorInfo(DWORD dwReserved, IUnknown *perrinfo)
{
    IUnknown *old = TlsGetValue(error_slot);

    (void) dwReserved;
    if (perrinfo != 0) {
        (void) perrinfo->lpVtbl->AddRef(perrinfo);
    }
    (void) TlsSetValue(error_slot, perrinfo);
    if (old != 0) {
        (void) old->lpVtbl->Release(old);
    }

    return S_OK;
}

/* Handed over with its reference, and forgotten; S_FALSE when there is none. */
HRESULT WINAPI GetErrorInfo(DWORD dwReserved, IUnknown **pperrinfo)
{
    IUnknown *current = TlsGetValue(error_slot);

    (void) dwReserved;
    if (pperrinfo == 0) {
        return E_INVALIDARG;
    }
    *pperrinfo = 0;
    if (current == 0) {
        return S_FALSE;
    }
    (void) TlsSetValue(error_slot, 0);
    if (current->lpVtbl->QueryInterface(current, &iid_error_info, (void **) pperrinfo) != S_OK) {
        *pperrinfo = current;
        return S_OK;
    }
    (void) current->lpVtbl->Release(current);

    return S_OK;
}
