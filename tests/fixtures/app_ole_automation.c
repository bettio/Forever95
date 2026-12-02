/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our OLEAUT32.DLL (ADR-251): BSTRs with their byte length before them and a
 * wide NUL after, VARIANTs cleared and copied by value and by reference, a
 * thread's error object set and handed over once, and a stub that says so.
 * It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

#include "ole_fixture.h"

typedef OLECHAR *BSTR;

typedef struct
{
    unsigned short vt;
    unsigned short reserved[3];
    union
    {
        long lVal;
        BSTR bstrVal;
        void *punkVal;
        void *byref;
        unsigned long long all;
    } u;
} VARIANT;


typedef struct
{
    long(__stdcall *QueryInterface)(void *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(void *This);
    unsigned long(__stdcall *Release)(void *This);
    long(__stdcall *GetGUID)(void *This, GUID *pGUID);
    long(__stdcall *GetSource)(void *This, BSTR *pBstrSource);
    long(__stdcall *GetDescription)(void *This, BSTR *pBstrDescription);
    long(__stdcall *GetHelpFile)(void *This, BSTR *pBstrHelpFile);
    long(__stdcall *GetHelpContext)(void *This, unsigned long *pdwHelpContext);
} ErrorReadVtbl;

typedef struct
{
    long(__stdcall *QueryInterface)(void *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(void *This);
    unsigned long(__stdcall *Release)(void *This);
    long(__stdcall *SetGUID)(void *This, const GUID *rguid);
    long(__stdcall *SetSource)(void *This, OLECHAR *szSource);
    long(__stdcall *SetDescription)(void *This, OLECHAR *szDescription);
    long(__stdcall *SetHelpFile)(void *This, OLECHAR *szHelpFile);
    long(__stdcall *SetHelpContext)(void *This, unsigned long dwHelpContext);
} ErrorCreateVtbl;

__declspec(dllimport) BSTR __stdcall SysAllocString(const OLECHAR *psz);
__declspec(dllimport) BSTR __stdcall SysAllocStringLen(const OLECHAR *pch, unsigned int cch);
__declspec(dllimport) BSTR __stdcall SysAllocStringByteLen(const char *psz, unsigned int len);
__declspec(dllimport) void __stdcall SysFreeString(BSTR bstr);
__declspec(dllimport) unsigned int __stdcall SysStringLen(BSTR bstr);
__declspec(dllimport) unsigned int __stdcall SysStringByteLen(BSTR bstr);
__declspec(dllimport) void __stdcall VariantInit(VARIANT *pvarg);
__declspec(dllimport) long __stdcall VariantClear(VARIANT *pvarg);
__declspec(dllimport) long __stdcall VariantCopy(VARIANT *pvargDest, VARIANT *pvargSrc);
__declspec(dllimport) long __stdcall VariantCopyInd(VARIANT *pvarDest, VARIANT *pvargSrc);
__declspec(dllimport) long __stdcall CreateErrorInfo(void **pperrinfo);
__declspec(dllimport) long __stdcall SetErrorInfo(unsigned long dwReserved, void *perrinfo);
__declspec(dllimport) long __stdcall GetErrorInfo(unsigned long dwReserved, void **pperrinfo);
__declspec(dllimport) void *__stdcall SafeArrayCreate(unsigned short vt, unsigned int cDims,
                                                      void *rgsabound);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);

#define VT_EMPTY 0
#define VT_I4 3
#define VT_BSTR 8
#define VT_UNKNOWN 13
#define VT_BYREF 0x4000
#define DISP_E_BADVARTYPE ((long) 0x80020008UL)

static const GUID iid_error_info = {0x1CF2B120, 0x547D, 0x101B,
                                    {0x8E, 0x65, 0x08, 0x00, 0x2B, 0x2B, 0xD1, 0x19}};
static const GUID some_guid = {0x12345678, 0x9ABC, 0xDEF0,
                               {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0}};
static OLECHAR abc[] = L"abc";
static OLECHAR abcdef[] = L"abcdef";
static OLECHAR paint[] = L"Paint";
static OLECHAR oops[] = L"Oops";

static unsigned long checks;

/* An IUnknown that counts its references. */
typedef struct
{
    const void *lpVtbl;
    long references;
} Counted;

static long __stdcall counted_query(Counted *This, const GUID *riid, void **ppvObject)
{
    (void) riid;
    *ppvObject = This;
    This->references++;

    return S_OK;
}

static unsigned long __stdcall counted_add_ref(Counted *This)
{
    return (unsigned long) ++This->references;
}

static unsigned long __stdcall counted_release(Counted *This)
{
    return (unsigned long) --This->references;
}

static const struct
{
    void *methods[3];
} counted_methods = {{counted_query, counted_add_ref, counted_release}};

static Counted counted = {&counted_methods, 1};

static void bstr_checks(void)
{
    BSTR made = SysAllocString(abc);
    BSTR cut = SysAllocStringLen(abcdef, 3);
    BSTR blank = SysAllocStringLen(0, 4);
    BSTR bytes = SysAllocStringByteLen("xyz", 3);

    if (made != 0 && SysStringLen(made) == 3 && SysStringByteLen(made) == 6 &&
        ((unsigned long *) made)[-1] == 6 && ole_same_text(made, "abc") && cut != 0 &&
        SysStringLen(cut) == 3 && ole_same_text(cut, "abc") && blank != 0 &&
        SysStringLen(blank) == 4 && blank[0] == 0 && blank[4] == 0 && bytes != 0 &&
        SysStringByteLen(bytes) == 3 && SysStringLen(bytes) == 1 &&
        ole_same(bytes, "xyz\0\0", 5) && SysAllocString(0) == 0 && SysStringLen(0) == 0) {
        checks |= APP_OLE_AUTO_BSTR;
    }
    SysFreeString(made);
    SysFreeString(cut);
    SysFreeString(blank);
    SysFreeString(bytes);
    SysFreeString(0);
}

static void variant_checks(void)
{
    VARIANT from;
    VARIANT to;
    VARIANT reference;
    long number = 42;
    BSTR text = SysAllocString(abc);

    VariantInit(&to);
    from.vt = VT_BSTR;
    from.u.bstrVal = text;
    if (to.vt == VT_EMPTY && VariantCopy(&to, &from) == S_OK && to.vt == VT_BSTR &&
        to.u.bstrVal != text && ole_same_text(to.u.bstrVal, "abc") && VariantClear(&to) == S_OK &&
        to.vt == VT_EMPTY) {
        from.vt = VT_UNKNOWN;
        from.u.punkVal = &counted;
        if (VariantCopy(&to, &from) == S_OK && counted.references == 2 &&
            VariantClear(&to) == S_OK && counted.references == 1) {
            from.vt = 0x0FFF;
            if (VariantClear(&from) == DISP_E_BADVARTYPE &&
                VariantCopy(&to, &from) == DISP_E_BADVARTYPE) {
                checks |= APP_OLE_AUTO_VARIANT;
            }
        }
    }

    VariantInit(&to);
    reference.vt = VT_BYREF | VT_I4;
    reference.u.byref = &number;
    if (VariantCopyInd(&to, &reference) == S_OK && to.vt == VT_I4 && to.u.lVal == 42) {
        reference.vt = VT_BYREF | VT_BSTR;
        reference.u.byref = &text;
        if (VariantCopyInd(&to, &reference) == S_OK && to.vt == VT_BSTR && to.u.bstrVal != text &&
            ole_same_text(to.u.bstrVal, "abc") && VariantClear(&reference) == S_OK &&
            ole_same_text(text, "abc")) {
            checks |= APP_OLE_AUTO_BY_REFERENCE;
        }
    }
    (void) VariantClear(&to);
    SysFreeString(text);
}

static void error_checks(void)
{
    void *create = 0;
    void *read = 0;
    void *handed = 0;
    BSTR source = 0;
    unsigned long context = 0;
    GUID guid;
    const ErrorCreateVtbl *setter;
    const ErrorReadVtbl *getter;

    if (CreateErrorInfo(&create) != S_OK || create == 0) {
        return;
    }
    setter = *(const ErrorCreateVtbl **) create;
    if (setter->SetSource(create, paint) == S_OK && setter->SetDescription(create, oops) == S_OK &&
        setter->SetHelpContext(create, 7) == S_OK && setter->SetGUID(create, &some_guid) == S_OK &&
        setter->QueryInterface(create, &iid_error_info, &read) == S_OK && read != 0 &&
        SetErrorInfo(0, read) == S_OK && GetErrorInfo(0, &handed) == S_OK && handed == read) {
        getter = *(const ErrorReadVtbl **) handed;
        if (getter->GetSource(handed, &source) == S_OK && ole_same_text(source, "Paint") &&
            getter->GetHelpContext(handed, &context) == S_OK && context == 7 &&
            getter->GetGUID(handed, &guid) == S_OK && ole_same(&guid, &some_guid, sizeof(GUID)) &&
            GetErrorInfo(0, &handed) == S_FALSE && handed == 0) {
            checks |= APP_OLE_AUTO_ERROR_INFO;
        }
        SysFreeString(source);
    }
}

/* A few of the 72 MFC's ANSI layer imports by number, against their names. */
static void ordinal_checks(void)
{
    static const struct
    {
        unsigned int ordinal;
        const char *name;
    } ordinals[] = {
        {2, "SysAllocString"}, {6, "SysFreeString"},    {8, "VariantInit"},
        {9, "VariantClear"},   {15, "SafeArrayCreate"}, {150, "SysAllocStringByteLen"},
        {161, "LoadTypeLib"},  {200, "GetErrorInfo"},   {202, "CreateErrorInfo"},
    };
    void *oleaut32 = GetModuleHandleA("OLEAUT32.DLL");
    int every = oleaut32 != 0;

    for (unsigned int index = 0; index < sizeof(ordinals) / sizeof(ordinals[0]); index++) {
        void *by_number =
            GetProcAddress(oleaut32, (const char *) (unsigned long) ordinals[index].ordinal);

        every = every && by_number != 0 &&
                by_number == GetProcAddress(oleaut32, ordinals[index].name);
    }
    if (every) {
        checks |= APP_OLE_AUTO_ORDINALS;
    }
}

void mainCRTStartup(void)
{
    unsigned long bounds[2] = {4, 0};

    ordinal_checks();

    bstr_checks();
    variant_checks();
    error_checks();
    if (SafeArrayCreate(VT_I4, 1, bounds) == 0) {
        checks |= APP_OLE_AUTO_STUB;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
