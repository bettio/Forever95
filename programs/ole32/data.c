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
 * Data as OLE hands it about (ADR-251): a medium freed by its kind, data
 * copied by its format, and a list of formats enumerated. A metafile
 * picture's metafile goes with its block, and is copied with it; there are
 * no enhanced metafiles here, so copying one answers NULL (PROVISIONAL).
 */

#include "ole32.h"

static const IID iid_enum_formatetc = {0x00000103, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

void WINAPI ReleaseStgMedium(STGMEDIUM *pmedium)
{
    IUnknown *release_with;
    BOOL owned;

    if (pmedium == 0) {
        return;
    }
    release_with = pmedium->pUnkForRelease;
    owned = release_with == 0;
    switch (pmedium->tymed) {
    case TYMED_MFPICT:
        if (owned && pmedium->u.hGlobal != 0) {
            METAFILEPICT *picture = GlobalLock(pmedium->u.hGlobal);

            if (picture != 0) {
                (void) DeleteMetaFile(picture->hMF);
                (void) GlobalUnlock(pmedium->u.hGlobal);
            }
            (void) GlobalFree(pmedium->u.hGlobal);
        }
        break;
    case TYMED_HGLOBAL:
        if (owned && pmedium->u.hGlobal != 0) {
            (void) GlobalFree(pmedium->u.hGlobal);
        }
        break;
    case TYMED_GDI:
        if (owned && pmedium->u.hBitmap != 0) {
            (void) DeleteObject(pmedium->u.hBitmap);
        }
        break;
    case TYMED_FILE:
        if (pmedium->u.lpszFileName != 0) {
            char name[260];

            if (owned && ole32_text_of_wide(pmedium->u.lpszFileName, name, sizeof(name))) {
                (void) DeleteFileA(name);
            }
            CoTaskMemFree(pmedium->u.lpszFileName);
        }
        break;
    case TYMED_ISTREAM:
        if (pmedium->u.pstm != 0) {
            (void) pmedium->u.pstm->lpVtbl->Release(pmedium->u.pstm);
        }
        break;
    case TYMED_ISTORAGE:
        if (pmedium->u.pstg != 0) {
            (void) pmedium->u.pstg->lpVtbl->Release(pmedium->u.pstg);
        }
        break;
    default:
        break;
    }
    pmedium->tymed = TYMED_NULL;
    pmedium->pUnkForRelease = 0;
    if (release_with != 0) {
        (void) release_with->lpVtbl->Release(release_with);
    }
}

/* A bitmap of the same size and declared depth, its pixels copied. */
static HANDLE duplicate_bitmap(HANDLE bitmap)
{
    BITMAP shape;
    HANDLE copy;
    HDC from;
    HDC to;

    if (GetObjectA(bitmap, sizeof(shape), &shape) != (int) sizeof(shape)) {
        return 0;
    }
    copy = CreateBitmap(shape.bmWidth, shape.bmHeight, shape.bmPlanes, shape.bmBitsPixel, 0);
    from = CreateCompatibleDC(0);
    to = CreateCompatibleDC(0);
    if (copy != 0 && from != 0 && to != 0) {
        HGDIOBJ old_from = SelectObject(from, bitmap);
        HGDIOBJ old_to = SelectObject(to, copy);

        if (old_from == 0 || old_to == 0 ||
            !BitBlt(to, 0, 0, shape.bmWidth, shape.bmHeight, from, 0, 0, SRCCOPY)) {
            (void) SelectObject(to, old_to);
            (void) DeleteObject(copy);
            copy = 0;
        } else {
            (void) SelectObject(to, old_to);
        }
        (void) SelectObject(from, old_from);
    }
    if (from != 0) {
        (void) DeleteDC(from);
    }
    if (to != 0) {
        (void) DeleteDC(to);
    }

    return copy;
}

#define PALETTE_ENTRIES_MAX 256

static HANDLE duplicate_palette(HANDLE palette)
{
    struct
    {
        WORD version;
        WORD count;
        BYTE entries[PALETTE_ENTRIES_MAX][4];
    } logical;
    WORD count = 0;

    if (GetObjectA(palette, sizeof(count), &count) == 0 || count == 0 ||
        count > PALETTE_ENTRIES_MAX ||
        GetPaletteEntries(palette, 0, count, logical.entries) != count) {
        return 0;
    }
    logical.version = 0x300;
    logical.count = count;

    return CreatePalette(&logical);
}

static HANDLE duplicate_block(HANDLE block, UINT flags)
{
    DWORD size = GlobalSize(block);
    HANDLE copy = GlobalAlloc(flags != 0 ? flags : GMEM_MOVEABLE, size);
    const BYTE *from;
    BYTE *to;

    if (copy == 0 || size == 0) {
        return copy;
    }
    from = GlobalLock(block);
    to = GlobalLock(copy);
    if (from == 0 || to == 0) {
        if (from != 0) {
            (void) GlobalUnlock(block);
        }
        if (to != 0) {
            (void) GlobalUnlock(copy);
        }
        (void) GlobalFree(copy);
        return 0;
    }
    for (DWORD index = 0; index < size; index++) {
        to[index] = from[index];
    }
    (void) GlobalUnlock(block);
    (void) GlobalUnlock(copy);

    return copy;
}

/* A metafile picture's block copied, with a copy of its metafile in it. */
static HANDLE duplicate_picture(HANDLE picture, UINT flags)
{
    HANDLE copy = duplicate_block(picture, flags);
    METAFILEPICT *copied = copy != 0 ? GlobalLock(copy) : 0;
    HANDLE metafile = 0;

    if (copied != 0) {
        metafile = CopyMetaFileA(copied->hMF, 0);
        copied->hMF = metafile;
        (void) GlobalUnlock(copy);
    }
    if (copy != 0 && metafile == 0) {
        (void) GlobalFree(copy);
        return 0;
    }

    return copy;
}

HANDLE WINAPI OleDuplicateData(HANDLE hSrc, CLIPFORMAT cfFormat, UINT uiFlags)
{
    if (hSrc == 0) {
        return 0;
    }
    switch (cfFormat) {
    case CF_BITMAP:
        return duplicate_bitmap(hSrc);
    case CF_PALETTE:
        return duplicate_palette(hSrc);
    case CF_METAFILEPICT:
        return duplicate_picture(hSrc, uiFlags);
    case CF_ENHMETAFILE:
        return 0;
    default:
        return duplicate_block(hSrc, uiFlags);
    }
}

typedef struct FormatList
{
    IEnumFORMATETC enumerator;
    LONG references;
    ULONG count;
    ULONG position;
    FORMATETC formats[1];
} FormatList;

static const IEnumFORMATETCVtbl format_list_methods;

static FormatList *format_list_of(IEnumFORMATETC *This)
{
    return (FormatList *) This;
}

static IEnumFORMATETC *format_list_new(const FORMATETC *formats, ULONG count, ULONG position)
{
    ULONG size = sizeof(FormatList) + (count != 0 ? count - 1 : 0) * sizeof(FORMATETC);
    FormatList *list = HeapAlloc(GetProcessHeap(), 0, size);

    if (list == 0) {
        return 0;
    }
    list->enumerator.lpVtbl = &format_list_methods;
    list->references = 1;
    list->count = count;
    list->position = position;
    for (ULONG index = 0; index < count; index++) {
        list->formats[index] = formats[index];
    }

    return &list->enumerator;
}

static HRESULT WINAPI format_list_query(IEnumFORMATETC *This, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &ole32_iid_unknown) || ole_guid_equal(riid, &iid_enum_formatetc)) {
        *ppvObject = This;
        format_list_of(This)->references++;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static ULONG WINAPI format_list_add_ref(IEnumFORMATETC *This)
{
    return (ULONG) ++format_list_of(This)->references;
}

static ULONG WINAPI format_list_release(IEnumFORMATETC *This)
{
    FormatList *list = format_list_of(This);
    LONG left = --list->references;

    if (left == 0) {
        (void) HeapFree(GetProcessHeap(), 0, list);
    }

    return (ULONG) left;
}

static HRESULT WINAPI format_list_next(IEnumFORMATETC *This, ULONG celt, FORMATETC *rgelt,
                                       ULONG *pceltFetched)
{
    FormatList *list = format_list_of(This);
    ULONG fetched = 0;

    if (rgelt == 0) {
        return E_INVALIDARG;
    }
    while (fetched < celt && list->position < list->count) {
        rgelt[fetched++] = list->formats[list->position++];
    }
    if (pceltFetched != 0) {
        *pceltFetched = fetched;
    }

    return fetched == celt ? S_OK : S_FALSE;
}

static HRESULT WINAPI format_list_skip(IEnumFORMATETC *This, ULONG celt)
{
    FormatList *list = format_list_of(This);
    ULONG left = list->count - list->position;

    list->position += celt < left ? celt : left;

    return celt <= left ? S_OK : S_FALSE;
}

static HRESULT WINAPI format_list_reset(IEnumFORMATETC *This)
{
    format_list_of(This)->position = 0;

    return S_OK;
}

static HRESULT WINAPI format_list_clone(IEnumFORMATETC *This, IEnumFORMATETC **ppenum)
{
    FormatList *list = format_list_of(This);

    if (ppenum == 0) {
        return E_INVALIDARG;
    }
    *ppenum = format_list_new(list->formats, list->count, list->position);

    return *ppenum != 0 ? S_OK : E_OUTOFMEMORY;
}

static const IEnumFORMATETCVtbl format_list_methods = {
    format_list_query, format_list_add_ref, format_list_release, format_list_next,
    format_list_skip,  format_list_reset,   format_list_clone,
};

HRESULT ole32_format_list(const FORMATETC *formats, ULONG count, IEnumFORMATETC **out)
{
    *out = format_list_new(formats, count, 0);

    return *out != 0 ? S_OK : E_OUTOFMEMORY;
}

/* What a data object's formats can make: an embedded object, a static picture, a link. */
#define MAKES_OBJECT 0x1U
#define MAKES_PICTURE 0x2U
#define MAKES_LINK 0x4U

/*
 * What a data object can make, by its own list of formats: Embed Source,
 * Embedded Object or a file's name an object, a metafile picture, a DIB, a
 * bitmap or an enhanced metafile a static picture, Link Source or a file's
 * name a link. An OLE 1 object on the clipboard is not told apart
 * (PROVISIONAL: none is ever offered here).
 */
static UINT makes(IDataObject *data)
{
    UINT embed_source = RegisterClipboardFormatA("Embed Source");
    UINT embedded_object = RegisterClipboardFormatA("Embedded Object");
    UINT file_name = RegisterClipboardFormatA("FileName");
    UINT file_name_wide = RegisterClipboardFormatA("FileNameW");
    UINT link_source = RegisterClipboardFormatA("Link Source");
    IEnumFORMATETC *formats = 0;
    FORMATETC format;
    ULONG fetched = 0;
    UINT found = 0;

    if (data == 0 || data->lpVtbl->EnumFormatEtc(data, DATADIR_GET, &formats) != S_OK ||
        formats == 0) {
        return 0;
    }
    while (formats->lpVtbl->Next(formats, 1, &format, &fetched) == S_OK && fetched == 1) {
        UINT kind = format.cfFormat;

        if (format.ptd != 0) {
            CoTaskMemFree(format.ptd);
        }
        if (kind == embed_source || kind == embedded_object) {
            found |= MAKES_OBJECT;
        } else if (kind == file_name || kind == file_name_wide) {
            found |= MAKES_OBJECT | MAKES_LINK;
        } else if (kind == link_source) {
            found |= MAKES_LINK;
        } else if (kind == CF_METAFILEPICT || kind == CF_DIB || kind == CF_BITMAP ||
                   kind == CF_ENHMETAFILE) {
            found |= MAKES_PICTURE;
        }
    }
    (void) formats->lpVtbl->Release(formats);

    return found;
}

/* S_OK where the data makes an object, OLE_S_STATIC where only a picture, else S_FALSE. */
HRESULT WINAPI OleQueryCreateFromData(IDataObject *pSrcDataObject)
{
    UINT found = makes(pSrcDataObject);

    if ((found & MAKES_OBJECT) != 0) {
        return S_OK;
    }

    return (found & MAKES_PICTURE) != 0 ? OLE_S_STATIC : S_FALSE;
}

HRESULT WINAPI OleQueryLinkFromData(IDataObject *pSrcDataObject)
{
    return (makes(pSrcDataObject) & MAKES_LINK) != 0 ? S_OK : S_FALSE;
}
