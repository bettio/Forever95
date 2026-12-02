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
 * OLE's clipboard over USER32's (ADR-251). OleSetClipboard renders at once
 * every format the data object offers in a block or as a bitmap or palette,
 * the first of each format only; storages, streams, files and metafiles are
 * left out, so nothing on the clipboard ever has to be rendered later. The
 * clipboard's owner is a hidden window of OLE's own, CLIPBRDWNDCLASS, made by
 * the first thread to set data; the data object is held until it is flushed,
 * replaced, or the clipboard is emptied by anyone else. OleGetClipboard
 * answers a data object that reads USER32's clipboard, the same in every
 * process (PROVISIONAL: Windows calls an object of this process directly).
 */

#include "ole32.h"

#define CLIPBOARD_CLASS "CLIPBRDWNDCLASS"
#define FORMATS_MAX 32

static HWND clipboard_window;
static DWORD clipboard_thread;
static IDataObject *current;
/* While OleSetClipboard empties the clipboard itself, its own window's notice is not news. */
static BOOL setting;

static const IID iid_data_object = {0x0000010E, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

static void drop_current(void)
{
    IDataObject *dropped = current;

    current = 0;
    if (dropped != 0) {
        (void) dropped->lpVtbl->Release(dropped);
    }
}

static LRESULT WINAPI clipboard_window_proc(HWND hwnd, UINT message, WPARAM wParam,
                                            LPARAM lParam)
{
    if (message == WM_DESTROYCLIPBOARD) {
        if (!setting) {
            drop_current();
        }
        return 0;
    }

    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static HWND window_for_clipboard(void)
{
    static BOOL registered;

    if (clipboard_window != 0) {
        return clipboard_window;
    }
    if (!registered) {
        WNDCLASSA kind = {0, clipboard_window_proc, 0, 0, ole32_instance, 0, 0, 0, 0,
                          CLIPBOARD_CLASS};

        registered = RegisterClassA(&kind) != 0;
    }
    clipboard_window = CreateWindowExA(0, CLIPBOARD_CLASS, "", WS_POPUP, 0, 0, 0, 0, 0, 0,
                                       ole32_instance, 0);
    clipboard_thread = GetCurrentThreadId();

    return clipboard_window;
}

/* The medium a format is kept in on USER32's clipboard. */
static DWORD medium_of(UINT cf)
{
    if (cf == CF_BITMAP || cf == CF_PALETTE) {
        return TYMED_GDI;
    }
    if (cf == CF_METAFILEPICT) {
        return TYMED_MFPICT;
    }

    return cf == CF_ENHMETAFILE ? TYMED_ENHMF : TYMED_HGLOBAL;
}

static void render(IDataObject *data, const FORMATETC *offered)
{
    FORMATETC asked = *offered;
    STGMEDIUM medium;
    DWORD kind = medium_of(offered->cfFormat);

    if ((kind != TYMED_HGLOBAL && kind != TYMED_GDI) || (offered->tymed & kind) == 0 ||
        offered->ptd != 0 || offered->dwAspect != DVASPECT_CONTENT ||
        IsClipboardFormatAvailable(offered->cfFormat)) {
        return;
    }
    asked.tymed = kind;
    medium.tymed = TYMED_NULL;
    medium.u.hGlobal = 0;
    medium.pUnkForRelease = 0;
    if (data->lpVtbl->GetData(data, &asked, &medium) != S_OK) {
        return;
    }
    /* USER32's clipboard keeps a copy, so the medium is the data object's to free. */
    if (medium.tymed == kind) {
        (void) SetClipboardData(offered->cfFormat, medium.u.hGlobal);
    }
    ReleaseStgMedium(&medium);
}

static HRESULT render_all(IDataObject *data)
{
    IEnumFORMATETC *formats = 0;
    FORMATETC format;
    ULONG fetched = 0;

    if (data->lpVtbl->EnumFormatEtc(data, DATADIR_GET, &formats) != S_OK || formats == 0) {
        return CLIPBRD_E_CANT_SET;
    }
    while (formats->lpVtbl->Next(formats, 1, &format, &fetched) == S_OK && fetched == 1) {
        render(data, &format);
    }
    (void) formats->lpVtbl->Release(formats);

    return S_OK;
}

HRESULT WINAPI OleSetClipboard(IDataObject *pDataObj)
{
    HRESULT answer = S_OK;
    HWND window;

    if (!ole32_initialized()) {
        return CO_E_NOTINITIALIZED;
    }
    window = window_for_clipboard();
    if (window == 0 || !OpenClipboard(window)) {
        return CLIPBRD_E_CANT_OPEN;
    }
    setting = TRUE;
    drop_current();
    if (!EmptyClipboard()) {
        setting = FALSE;
        (void) CloseClipboard();
        return CLIPBRD_E_CANT_EMPTY;
    }
    setting = FALSE;
    if (pDataObj != 0) {
        answer = render_all(pDataObj);
        current = pDataObj;
        (void) pDataObj->lpVtbl->AddRef(pDataObj);
    }
    if (!CloseClipboard()) {
        return CLIPBRD_E_CANT_CLOSE;
    }

    return answer;
}

/* The data stays on the clipboard; the data object goes. */
HRESULT WINAPI OleFlushClipboard(void)
{
    if (!ole32_initialized()) {
        return CO_E_NOTINITIALIZED;
    }
    drop_current();

    return S_OK;
}

HRESULT WINAPI OleIsCurrentClipboard(IDataObject *pDataObj)
{
    if (pDataObj == 0 || pDataObj != current || clipboard_window == 0) {
        return S_FALSE;
    }

    return GetClipboardOwner() == clipboard_window ? S_OK : S_FALSE;
}

void ole32_clipboard_thread_ends(void)
{
    if (clipboard_window == 0 || clipboard_thread != GetCurrentThreadId()) {
        return;
    }
    drop_current();
    (void) DestroyWindow(clipboard_window);
    clipboard_window = 0;
}

/* What OleGetClipboard answers: USER32's clipboard, read as it is asked. */
typedef struct Reader
{
    IDataObject data;
    LONG references;
} Reader;

static Reader *reader_of(IDataObject *This)
{
    return (Reader *) This;
}

static HRESULT WINAPI reader_query(IDataObject *This, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &ole32_iid_unknown) || ole_guid_equal(riid, &iid_data_object)) {
        *ppvObject = This;
        reader_of(This)->references++;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static ULONG WINAPI reader_add_ref(IDataObject *This)
{
    return (ULONG) ++reader_of(This)->references;
}

static ULONG WINAPI reader_release(IDataObject *This)
{
    Reader *reader = reader_of(This);
    LONG left = --reader->references;

    if (left == 0) {
        (void) HeapFree(GetProcessHeap(), 0, reader);
    }

    return (ULONG) left;
}

static HRESULT WINAPI reader_query_get_data(IDataObject *This, FORMATETC *pformatetc)
{
    (void) This;
    if (pformatetc == 0) {
        return E_INVALIDARG;
    }
    if (!IsClipboardFormatAvailable(pformatetc->cfFormat)) {
        return DV_E_FORMATETC;
    }

    return (pformatetc->tymed & medium_of(pformatetc->cfFormat)) != 0 ? S_OK : DV_E_TYMED;
}

/* A copy of the clipboard's data, the caller's to free. */
static HRESULT WINAPI reader_get_data(IDataObject *This, FORMATETC *pformatetcIn,
                                      STGMEDIUM *pmedium)
{
    HRESULT answer = reader_query_get_data(This, pformatetcIn);
    DWORD kind;
    HANDLE copy;

    if (pmedium == 0) {
        return E_INVALIDARG;
    }
    pmedium->tymed = TYMED_NULL;
    pmedium->u.hGlobal = 0;
    pmedium->pUnkForRelease = 0;
    if (answer != S_OK) {
        return answer;
    }
    kind = medium_of(pformatetcIn->cfFormat);
    if (kind != TYMED_HGLOBAL && kind != TYMED_GDI) {
        return DV_E_TYMED;
    }
    if (!OpenClipboard(0)) {
        return CLIPBRD_E_CANT_OPEN;
    }
    copy = OleDuplicateData(GetClipboardData(pformatetcIn->cfFormat), pformatetcIn->cfFormat, 0);
    (void) CloseClipboard();
    if (copy == 0) {
        return E_OUTOFMEMORY;
    }
    pmedium->tymed = kind;
    pmedium->u.hGlobal = copy;

    return S_OK;
}

/* Into the caller's own block, which has to have the room. */
static HRESULT WINAPI reader_get_data_here(IDataObject *This, FORMATETC *pformatetc,
                                           STGMEDIUM *pmedium)
{
    STGMEDIUM read;
    HRESULT answer;
    const BYTE *from;
    BYTE *to;
    DWORD size;

    if (pformatetc == 0 || pmedium == 0) {
        return E_INVALIDARG;
    }
    if (pmedium->tymed != TYMED_HGLOBAL || medium_of(pformatetc->cfFormat) != TYMED_HGLOBAL) {
        return DV_E_TYMED;
    }
    answer = reader_get_data(This, pformatetc, &read);
    if (answer != S_OK) {
        return answer;
    }
    size = GlobalSize(read.u.hGlobal);
    if (GlobalSize(pmedium->u.hGlobal) < size) {
        ReleaseStgMedium(&read);
        return STG_E_MEDIUMFULL;
    }
    from = GlobalLock(read.u.hGlobal);
    to = GlobalLock(pmedium->u.hGlobal);
    for (DWORD index = 0; from != 0 && to != 0 && index < size; index++) {
        to[index] = from[index];
    }
    if (from != 0) {
        (void) GlobalUnlock(read.u.hGlobal);
    }
    if (to != 0) {
        (void) GlobalUnlock(pmedium->u.hGlobal);
    }
    ReleaseStgMedium(&read);

    return S_OK;
}

static HRESULT WINAPI reader_canonical(IDataObject *This, FORMATETC *pformatectIn,
                                       FORMATETC *pformatetcOut)
{
    (void) This;
    if (pformatectIn == 0 || pformatetcOut == 0) {
        return E_INVALIDARG;
    }
    *pformatetcOut = *pformatectIn;
    pformatetcOut->ptd = 0;

    return DATA_S_SAMEFORMATETC;
}

static HRESULT WINAPI reader_set_data(IDataObject *This, FORMATETC *pformatetc,
                                      STGMEDIUM *pmedium, BOOL fRelease)
{
    (void) This;
    (void) pformatetc;
    (void) pmedium;
    (void) fRelease;

    return E_NOTIMPL;
}

static HRESULT WINAPI reader_enum_formats(IDataObject *This, DWORD dwDirection,
                                          IEnumFORMATETC **ppenumFormatEtc)
{
    FORMATETC formats[FORMATS_MAX];
    ULONG count = 0;

    (void) This;
    if (ppenumFormatEtc == 0) {
        return E_INVALIDARG;
    }
    *ppenumFormatEtc = 0;
    if (dwDirection != DATADIR_GET) {
        return E_NOTIMPL;
    }
    if (!OpenClipboard(0)) {
        return CLIPBRD_E_CANT_OPEN;
    }
    for (UINT cf = EnumClipboardFormats(0); cf != 0 && count < FORMATS_MAX;
         cf = EnumClipboardFormats(cf)) {
        formats[count].cfFormat = (CLIPFORMAT) cf;
        formats[count].ptd = 0;
        formats[count].dwAspect = DVASPECT_CONTENT;
        formats[count].lindex = -1;
        formats[count].tymed = medium_of(cf);
        count++;
    }
    (void) CloseClipboard();

    return ole32_format_list(formats, count, ppenumFormatEtc);
}

static HRESULT WINAPI reader_advise(IDataObject *This, FORMATETC *pformatetc, DWORD advf,
                                    IUnknown *pAdvSink, DWORD *pdwConnection)
{
    (void) This;
    (void) pformatetc;
    (void) advf;
    (void) pAdvSink;
    (void) pdwConnection;

    return OLE_E_ADVISENOTSUPPORTED;
}

static HRESULT WINAPI reader_unadvise(IDataObject *This, DWORD dwConnection)
{
    (void) This;
    (void) dwConnection;

    return OLE_E_ADVISENOTSUPPORTED;
}

static HRESULT WINAPI reader_enum_advise(IDataObject *This, IUnknown **ppenumAdvise)
{
    (void) This;
    if (ppenumAdvise != 0) {
        *ppenumAdvise = 0;
    }

    return OLE_E_ADVISENOTSUPPORTED;
}

static const IDataObjectVtbl reader_methods = {
    reader_query,     reader_add_ref,      reader_release,        reader_get_data,
    reader_get_data_here, reader_query_get_data, reader_canonical, reader_set_data,
    reader_enum_formats,  reader_advise,         reader_unadvise,  reader_enum_advise,
};

HRESULT WINAPI OleGetClipboard(IDataObject **ppDataObj)
{
    Reader *reader;

    if (ppDataObj == 0) {
        return E_INVALIDARG;
    }
    *ppDataObj = 0;
    if (!ole32_initialized()) {
        return CO_E_NOTINITIALIZED;
    }
    reader = HeapAlloc(GetProcessHeap(), 0, sizeof(Reader));
    if (reader == 0) {
        return E_OUTOFMEMORY;
    }
    reader->data.lpVtbl = &reader_methods;
    reader->references = 1;
    *ppDataObj = &reader->data;

    return S_OK;
}
