/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * OLE's clipboard over USER32's (ADR-251), between two processes, built twice
 * from this source (ROLE).
 *
 * The first puts a data object of its own there, which offers text, a format
 * of its own, a bitmap, a metafile and a storage: the first three are asked
 * for once each and are on USER32's clipboard, the other two are never asked
 * for. It reads them back through OleGetClipboard; another thread emptying
 * the clipboard lets its object go; so do OleFlushClipboard and its last
 * OleUninitialize, the data staying. The second process reads what was left.
 * One bit per rule that held, with the app_checks signature (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

#include "ole_fixture.h"

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

__declspec(dllimport) void *__stdcall GlobalAlloc(unsigned int uFlags, unsigned long dwBytes);
__declspec(dllimport) void *__stdcall GlobalLock(void *hMem);
__declspec(dllimport) int __stdcall GlobalUnlock(void *hMem);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *start)(void *),
                                                   void *lpParameter,
                                                   unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall OpenClipboard(void *hWndNewOwner);
__declspec(dllimport) int __stdcall CloseClipboard(void);
__declspec(dllimport) int __stdcall EmptyClipboard(void);
__declspec(dllimport) int __stdcall IsClipboardFormatAvailable(unsigned int format);
__declspec(dllimport) void *__stdcall GetClipboardOwner(void);
__declspec(dllimport) unsigned int __stdcall RegisterClipboardFormatA(const char *lpszFormat);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                 unsigned int max, unsigned int remove);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int x, int y,
                                                       unsigned long color);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) long __stdcall OleInitialize(void *pvReserved);
__declspec(dllimport) void __stdcall OleUninitialize(void);
__declspec(dllimport) long __stdcall OleSetClipboard(IDataObject *pDataObj);
__declspec(dllimport) long __stdcall OleGetClipboard(IDataObject **ppDataObj);
__declspec(dllimport) long __stdcall OleFlushClipboard(void);
__declspec(dllimport) long __stdcall OleIsCurrentClipboard(IDataObject *pDataObj);
__declspec(dllimport) void __stdcall ReleaseStgMedium(STGMEDIUM *pmedium);

#define CF_TEXT 1U
#define CF_BITMAP 2U
#define CF_METAFILEPICT 3U
#define CF_OEMTEXT 7U
#define CF_DIB 8U
#define CF_LOCALE 16U
#define GMEM_MOVEABLE 0x0002U
#define PM_REMOVE 0x0001U
#define DVASPECT_CONTENT 1UL

static const char text[] = "hello";
static const char native[] = "native!";

static unsigned long checks;

/* Whether a medium holds a block reading so, and then it is freed. */
static int block_reads(STGMEDIUM *medium, const char *bytes, unsigned long length)
{
    const char *seen = medium->tymed == TYMED_HGLOBAL ? GlobalLock(medium->handle) : 0;
    int reads = seen != 0 && ole_same(seen, bytes, length);

    if (seen != 0) {
        (void) GlobalUnlock(medium->handle);
    }
    ReleaseStgMedium(medium);

    return reads;
}

/* Whether a medium holds the 2x1 bitmap, red then blue, and then it is freed. */
static int bitmap_reads(STGMEDIUM *medium)
{
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);
    void *old = medium->tymed == TYMED_GDI ? SelectObject(dc, medium->handle) : 0;
    int reads = old != 0 && GetPixel(dc, 0, 0) == 0x0000FFUL && GetPixel(dc, 1, 0) == 0xFF0000UL;

    if (old != 0) {
        (void) SelectObject(dc, old);
    }
    (void) DeleteDC(dc);
    (void) ReleaseDC(0, screen);
    ReleaseStgMedium(medium);

    return reads;
}

static int read_back(IDataObject *data, unsigned int cf, unsigned long tymed, STGMEDIUM *out)
{
    FORMATETC format = {(unsigned short) cf, 0, DVASPECT_CONTENT, -1, tymed};

    out->tymed = TYMED_NULL;

    return data->lpVtbl->GetData(data, &format, out) == S_OK;
}

#if ROLE == 1

#define OFFERED 6

typedef struct
{
    const IDataObjectVtbl *lpVtbl;
    long references;
    unsigned long asked[OFFERED];
} Source;

typedef struct
{
    const IEnumFORMATETCVtbl *lpVtbl;
    long references;
    unsigned long position;
} Formats;

/* The text is offered twice: only its first offer is rendered. */
static FORMATETC offered[OFFERED] = {
    {CF_TEXT, 0, DVASPECT_CONTENT, -1, TYMED_HGLOBAL},
    {0, 0, DVASPECT_CONTENT, -1, TYMED_HGLOBAL},
    {CF_BITMAP, 0, DVASPECT_CONTENT, -1, TYMED_GDI},
    {CF_METAFILEPICT, 0, DVASPECT_CONTENT, -1, TYMED_MFPICT},
    {0, 0, DVASPECT_CONTENT, -1, TYMED_ISTORAGE},
    {CF_TEXT, 0, DVASPECT_CONTENT, -1, TYMED_HGLOBAL},
};

static long __stdcall formats_query(IEnumFORMATETC *This, const GUID *riid, void **ppvObject)
{
    (void) This;
    (void) riid;
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static unsigned long __stdcall formats_add_ref(IEnumFORMATETC *This)
{
    return (unsigned long) ++((Formats *) This)->references;
}

static unsigned long __stdcall formats_release(IEnumFORMATETC *This)
{
    return (unsigned long) --((Formats *) This)->references;
}

static long __stdcall formats_next(IEnumFORMATETC *This, unsigned long celt, FORMATETC *rgelt,
                                   unsigned long *pceltFetched)
{
    Formats *formats = (Formats *) This;
    unsigned long fetched = 0;

    while (fetched < celt && formats->position < OFFERED) {
        rgelt[fetched++] = offered[formats->position++];
    }
    if (pceltFetched != 0) {
        *pceltFetched = fetched;
    }

    return fetched == celt ? S_OK : S_FALSE;
}

static long __stdcall formats_skip(IEnumFORMATETC *This, unsigned long celt)
{
    ((Formats *) This)->position += celt;

    return S_OK;
}

static long __stdcall formats_reset(IEnumFORMATETC *This)
{
    ((Formats *) This)->position = 0;

    return S_OK;
}

static long __stdcall formats_clone(IEnumFORMATETC *This, IEnumFORMATETC **ppenum)
{
    (void) This;
    *ppenum = 0;

    return E_NOTIMPL;
}

static const IEnumFORMATETCVtbl formats_methods = {
    formats_query, formats_add_ref, formats_release, formats_next,
    formats_skip,  formats_reset,   formats_clone,
};

static Formats formats = {&formats_methods, 0, 0};

static long __stdcall source_query(IDataObject *This, const GUID *riid, void **ppvObject)
{
    (void) This;
    (void) riid;
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static unsigned long __stdcall source_add_ref(IDataObject *This)
{
    return (unsigned long) ++((Source *) This)->references;
}

static unsigned long __stdcall source_release(IDataObject *This)
{
    return (unsigned long) --((Source *) This)->references;
}

static void *new_block(const char *bytes, unsigned long length)
{
    void *block = GlobalAlloc(GMEM_MOVEABLE, length);
    char *into = block != 0 ? GlobalLock(block) : 0;

    for (unsigned long index = 0; into != 0 && index < length; index++) {
        into[index] = bytes[index];
    }
    if (into != 0) {
        (void) GlobalUnlock(block);
    }

    return block;
}

static void *new_bitmap(void)
{
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, 2, 1);
    void *old = SelectObject(dc, bitmap);

    (void) SetPixel(dc, 0, 0, 0x0000FFUL);
    (void) SetPixel(dc, 1, 0, 0xFF0000UL);
    (void) SelectObject(dc, old);
    (void) DeleteDC(dc);
    (void) ReleaseDC(0, screen);

    return bitmap;
}

static long __stdcall source_get_data(IDataObject *This, FORMATETC *pformatetcIn,
                                      STGMEDIUM *pmedium)
{
    Source *source = (Source *) This;

    for (int index = 0; index < OFFERED; index++) {
        if (offered[index].cfFormat == pformatetcIn->cfFormat) {
            source->asked[index]++;
        }
    }
    pmedium->pUnkForRelease = 0;
    if (pformatetcIn->cfFormat == CF_TEXT && pformatetcIn->tymed == TYMED_HGLOBAL) {
        pmedium->tymed = TYMED_HGLOBAL;
        pmedium->handle = new_block(text, sizeof(text));
        return S_OK;
    }
    if (pformatetcIn->cfFormat == offered[1].cfFormat && pformatetcIn->tymed == TYMED_HGLOBAL) {
        pmedium->tymed = TYMED_HGLOBAL;
        pmedium->handle = new_block(native, sizeof(native));
        return S_OK;
    }
    if (pformatetcIn->cfFormat == CF_BITMAP && pformatetcIn->tymed == TYMED_GDI) {
        pmedium->tymed = TYMED_GDI;
        pmedium->handle = new_bitmap();
        return S_OK;
    }

    return DV_E_FORMATETC;
}

static long __stdcall source_get_data_here(IDataObject *This, FORMATETC *pformatetc,
                                           STGMEDIUM *pmedium)
{
    (void) This;
    (void) pformatetc;
    (void) pmedium;

    return E_NOTIMPL;
}

static long __stdcall source_query_get_data(IDataObject *This, FORMATETC *pformatetc)
{
    (void) This;
    (void) pformatetc;

    return S_OK;
}

static long __stdcall source_canonical(IDataObject *This, FORMATETC *in, FORMATETC *out)
{
    (void) This;
    *out = *in;

    return S_OK;
}

static long __stdcall source_set_data(IDataObject *This, FORMATETC *pformatetc,
                                      STGMEDIUM *pmedium, int fRelease)
{
    (void) This;
    (void) pformatetc;
    (void) pmedium;
    (void) fRelease;

    return E_NOTIMPL;
}

static long __stdcall source_enum(IDataObject *This, unsigned long dwDirection,
                                  IEnumFORMATETC **ppenumFormatEtc)
{
    (void) This;
    (void) dwDirection;
    formats.position = 0;
    formats.references++;
    *ppenumFormatEtc = (IEnumFORMATETC *) &formats;

    return S_OK;
}

static long __stdcall source_advise(IDataObject *This, FORMATETC *pformatetc, unsigned long advf,
                                    void *pAdvSink, unsigned long *pdwConnection)
{
    (void) This;
    (void) pformatetc;
    (void) advf;
    (void) pAdvSink;
    (void) pdwConnection;

    return E_NOTIMPL;
}

static long __stdcall source_unadvise(IDataObject *This, unsigned long dwConnection)
{
    (void) This;
    (void) dwConnection;

    return E_NOTIMPL;
}

static long __stdcall source_enum_advise(IDataObject *This, void **ppenumAdvise)
{
    (void) This;
    *ppenumAdvise = 0;

    return E_NOTIMPL;
}

static const IDataObjectVtbl source_methods = {
    source_query,          source_add_ref,   source_release,  source_get_data,
    source_get_data_here,  source_query_get_data, source_canonical, source_set_data,
    source_enum,           source_advise,    source_unadvise, source_enum_advise,
};

static Source source = {&source_methods, 1, {0, 0, 0, 0, 0}};

static unsigned long __stdcall empty_elsewhere(void *parameter)
{
    (void) parameter;
    if (OpenClipboard(0)) {
        (void) EmptyClipboard();
        (void) CloseClipboard();
    }

    return 0;
}

static void reader_checks(void)
{
    IDataObject *reader = 0;
    IEnumFORMATETC *listed = 0;
    FORMATETC seen[8];
    FORMATETC metafile = {CF_METAFILEPICT, 0, DVASPECT_CONTENT, -1, TYMED_MFPICT};
    FORMATETC text_as_bitmap = {CF_TEXT, 0, DVASPECT_CONTENT, -1, TYMED_GDI};
    unsigned long count = 0;
    STGMEDIUM medium;

    if (OleGetClipboard(&reader) != S_OK || reader == 0) {
        return;
    }
    if (reader->lpVtbl->EnumFormatEtc(reader, 1, &listed) == S_OK &&
        listed->lpVtbl->Next(listed, 8, seen, &count) == S_FALSE && count == 6 &&
        seen[0].cfFormat == CF_TEXT && seen[0].tymed == TYMED_HGLOBAL &&
        seen[3].cfFormat == offered[1].cfFormat && seen[4].cfFormat == CF_BITMAP &&
        seen[4].tymed == TYMED_GDI && seen[5].cfFormat == CF_DIB &&
        reader->lpVtbl->QueryGetData(reader, &metafile) == DV_E_FORMATETC &&
        reader->lpVtbl->QueryGetData(reader, &text_as_bitmap) == DV_E_TYMED &&
        read_back(reader, CF_TEXT, TYMED_HGLOBAL, &medium) && block_reads(&medium, text, sizeof(text)) &&
        read_back(reader, CF_BITMAP, TYMED_GDI, &medium) && bitmap_reads(&medium)) {
        checks |= APP_OLE_CLIPF_READ_BACK;
    }
    if (listed != 0) {
        (void) listed->lpVtbl->Release(listed);
    }
    (void) reader->lpVtbl->Release(reader);
}

void mainCRTStartup(void)
{
    void *other;
    MSG message;

    offered[1].cfFormat = (unsigned short) RegisterClipboardFormatA("Forever95 Native");
    offered[4].cfFormat = (unsigned short) RegisterClipboardFormatA("Embed Source");

    if (OleSetClipboard((IDataObject *) &source) == CO_E_NOTINITIALIZED && OleInitialize(0) == S_OK &&
        OleSetClipboard((IDataObject *) &source) == S_OK && source.references == 2 &&
        OleIsCurrentClipboard((IDataObject *) &source) == S_OK && GetClipboardOwner() != 0) {
        checks |= APP_OLE_CLIPF_SET;
    }
    if (source.asked[0] == 1 && source.asked[1] == 1 && source.asked[2] == 1 &&
        source.asked[3] == 0 && source.asked[4] == 0 && IsClipboardFormatAvailable(CF_TEXT) &&
        IsClipboardFormatAvailable(offered[1].cfFormat) && IsClipboardFormatAvailable(CF_BITMAP) &&
        !IsClipboardFormatAvailable(CF_METAFILEPICT) &&
        !IsClipboardFormatAvailable(offered[4].cfFormat) && formats.references == 0) {
        checks |= APP_OLE_CLIPF_RENDERED;
    }
    reader_checks();

    other = CreateThread(0, 0, empty_elsewhere, 0, 0, 0);
    if (other != 0 && WaitForSingleObject(other, 5000) == 0 &&
        OleIsCurrentClipboard((IDataObject *) &source) == S_FALSE) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            (void) DispatchMessageA(&message);
        }
        if (source.references == 1) {
            checks |= APP_OLE_CLIPF_EMPTIED_ELSEWHERE;
        }
    }
    if (other != 0) {
        (void) CloseHandle(other);
    }

    if (OleSetClipboard((IDataObject *) &source) == S_OK && source.references == 2 &&
        OleFlushClipboard() == S_OK && source.references == 1 &&
        OleIsCurrentClipboard((IDataObject *) &source) == S_FALSE &&
        IsClipboardFormatAvailable(CF_TEXT) && OleSetClipboard(0) == S_OK &&
        !IsClipboardFormatAvailable(CF_TEXT)) {
        checks |= APP_OLE_CLIPF_FLUSHED;
    }

    if (OleSetClipboard((IDataObject *) &source) == S_OK && source.references == 2) {
        OleUninitialize();
        if (source.references == 1 && IsClipboardFormatAvailable(CF_TEXT)) {
            checks |= APP_OLE_CLIPF_UNINITIALIZED;
        }
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}

#else

void mainCRTStartup(void)
{
    IDataObject *reader = 0;
    STGMEDIUM medium;
    unsigned int private_format = RegisterClipboardFormatA("Forever95 Native");

    if (OleInitialize(0) == S_OK && OleGetClipboard(&reader) == S_OK &&
        read_back(reader, CF_TEXT, TYMED_HGLOBAL, &medium) &&
        block_reads(&medium, text, sizeof(text)) &&
        read_back(reader, private_format, TYMED_HGLOBAL, &medium) &&
        block_reads(&medium, native, sizeof(native)) &&
        read_back(reader, CF_BITMAP, TYMED_GDI, &medium) && bitmap_reads(&medium) &&
        OleIsCurrentClipboard(reader) == S_FALSE) {
        checks |= APP_OLE_CLIPS_READ;
    }
    if (reader != 0) {
        (void) reader->lpVtbl->Release(reader);
    }
    OleUninitialize();

    ExitProcess(APP_CHECKS_STATUS(checks));
}

#endif
