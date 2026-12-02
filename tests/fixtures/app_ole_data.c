/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our OLE32.DLL's data as OLE hands it about (ADR-251): OleDuplicateData
 * copying a block, a bitmap, a palette and a metafile picture with its
 * metafile, and refusing nothing to copy; ReleaseStgMedium freeing a medium
 * by its kind, a picture's metafile with it, or leaving it to the object
 * that is to release it. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct IUnknown IUnknown;

typedef struct
{
    long(__stdcall *QueryInterface)(IUnknown *This, const void *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(IUnknown *This);
    unsigned long(__stdcall *Release)(IUnknown *This);
} IUnknownVtbl;

struct IUnknown
{
    const IUnknownVtbl *lpVtbl;
};

typedef struct
{
    unsigned long tymed;
    void *handle;
    IUnknown *pUnkForRelease;
} STGMEDIUM;

typedef struct
{
    long bmType;
    long bmWidth;
    long bmHeight;
    long bmWidthBytes;
    unsigned short bmPlanes;
    unsigned short bmBitsPixel;
    void *bmBits;
} BITMAP;

typedef struct
{
    long mm;
    long xExt;
    long yExt;
    void *hMF;
} METAFILEPICT;

typedef struct
{
    unsigned short palVersion;
    unsigned short palNumEntries;
    unsigned char palPalEntry[3][4];
} LOGPALETTE3;

__declspec(dllimport) void *__stdcall GlobalAlloc(unsigned int uFlags, unsigned long dwBytes);
__declspec(dllimport) void *__stdcall GlobalLock(void *hMem);
__declspec(dllimport) int __stdcall GlobalUnlock(void *hMem);
__declspec(dllimport) unsigned long __stdcall GlobalSize(void *hMem);
__declspec(dllimport) void *__stdcall GlobalFree(void *hMem);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetObjectType(void *h);
__declspec(dllimport) int __stdcall GetObjectA(void *hgdiobj, int cbBuffer, void *lpvObject);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int X, int Y, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreatePalette(const void *lplgpl);
__declspec(dllimport) unsigned int __stdcall GetPaletteEntries(void *hpal, unsigned int iStartIndex,
                                                              unsigned int nEntries,
                                                              void *lppe);
__declspec(dllimport) void *__stdcall CreateMetaFileA(const char *lpszFile);
__declspec(dllimport) int __stdcall DeleteMetaFile(void *hmf);
__declspec(dllimport) void *__stdcall CloseMetaFile(void *hdc);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth, int nHeight,
                                           unsigned long dwRop);
__declspec(dllimport) void *__stdcall OleDuplicateData(void *hSrc, unsigned short cfFormat,
                                                       unsigned int uiFlags);
__declspec(dllimport) void __stdcall ReleaseStgMedium(STGMEDIUM *pmedium);

#define GMEM_MOVEABLE 0x0002U
#define CF_TEXT 1
#define CF_BITMAP 2
#define CF_METAFILEPICT 3
#define CF_PALETTE 9
#define TYMED_NULL 0UL
#define TYMED_HGLOBAL 1UL
#define TYMED_GDI 16UL
#define TYMED_MFPICT 32UL
#define OBJ_BITMAP 7
#define OBJ_METAFILE 9
#define MM_ANISOTROPIC 8
#define BLACKNESS 0x00000042UL
#define RGB(r, g, b) ((unsigned long) (r) | ((unsigned long) (g) << 8) | ((unsigned long) (b) << 16))

static unsigned long checks;
static void *screen;
static int releases;

static long __stdcall query(IUnknown *This, const void *riid, void **ppvObject)
{
    (void) This;
    (void) riid;
    *ppvObject = 0;

    return (long) 0x80004002UL;
}

static unsigned long __stdcall add_ref(IUnknown *This)
{
    (void) This;

    return 2;
}

static unsigned long __stdcall release(IUnknown *This)
{
    (void) This;
    releases++;

    return 1;
}

static const IUnknownVtbl holder_methods = {query, add_ref, release};
static IUnknown holder = {&holder_methods};

static void *block_of(const char *text, unsigned long size)
{
    void *block = GlobalAlloc(GMEM_MOVEABLE, size);
    char *bytes = GlobalLock(block);

    for (unsigned long index = 0; bytes != 0 && index < size; index++) {
        bytes[index] = text[index];
    }
    GlobalUnlock(block);

    return block;
}

static int block_holds(void *block, const char *text, unsigned long size)
{
    const char *bytes = GlobalLock(block);
    int same = bytes != 0 && GlobalSize(block) >= size;

    for (unsigned long index = 0; same && index < size; index++) {
        same = bytes[index] == text[index];
    }
    GlobalUnlock(block);

    return same;
}

static void check_block(void)
{
    void *block = block_of("0123456789", 10);
    void *copy = OleDuplicateData(block, CF_TEXT, 0);

    if (copy != 0 && copy != block && block_holds(copy, "0123456789", 10) &&
        OleDuplicateData(0, CF_TEXT, 0) == 0) {
        checks |= APP_OLE_DATA_BLOCK;
    }
    GlobalFree(copy);
    GlobalFree(block);
}

/* A 3x2 bitmap's pixels and size, copied into a bitmap of its own. */
static void check_bitmap(void)
{
    void *memory = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, 3, 2);
    void *copy;
    BITMAP described;
    int same;

    SelectObject(memory, bitmap);
    SetPixel(memory, 0, 0, RGB(0xFF, 0, 0));
    SetPixel(memory, 2, 1, RGB(0, 0, 0xFF));
    DeleteDC(memory);
    copy = OleDuplicateData(bitmap, CF_BITMAP, 0);
    memory = CreateCompatibleDC(screen);
    SelectObject(memory, copy);
    same = copy != 0 && copy != bitmap && GetObjectType(copy) == OBJ_BITMAP &&
           GetObjectA(copy, sizeof(described), &described) != 0 && described.bmWidth == 3 &&
           described.bmHeight == 2 && GetPixel(memory, 0, 0) == RGB(0xFF, 0, 0) &&
           GetPixel(memory, 2, 1) == RGB(0, 0, 0xFF);
    DeleteDC(memory);
    if (same) {
        checks |= APP_OLE_DATA_BITMAP;
    }
    DeleteObject(copy);
    DeleteObject(bitmap);
}

static void check_palette(void)
{
    static const LOGPALETTE3 entries = {
        0x300, 3, {{0x10, 0x20, 0x30, 0}, {0x40, 0x50, 0x60, 0}, {0x70, 0x80, 0x90, 0}}};
    unsigned char read[3][4] = {{0}};
    void *palette = CreatePalette(&entries);
    void *copy = OleDuplicateData(palette, CF_PALETTE, 0);

    if (copy != 0 && copy != palette && GetPaletteEntries(copy, 0, 3, read) == 3 &&
        read[0][0] == 0x10 && read[1][1] == 0x50 && read[2][2] == 0x90) {
        checks |= APP_OLE_DATA_PALETTE;
    }
    DeleteObject(copy);
    DeleteObject(palette);
}

/* A metafile picture's block of its own, holding a metafile of one PatBlt. */
static void *picture_of(void **metafile_out)
{
    void *meta = CreateMetaFileA(0);
    void *picture = GlobalAlloc(GMEM_MOVEABLE, sizeof(METAFILEPICT));
    METAFILEPICT *fields = GlobalLock(picture);

    PatBlt(meta, 0, 0, 4, 4, BLACKNESS);
    *metafile_out = CloseMetaFile(meta);
    if (fields != 0) {
        fields->mm = MM_ANISOTROPIC;
        fields->xExt = 100;
        fields->yExt = 50;
        fields->hMF = *metafile_out;
    }
    GlobalUnlock(picture);

    return picture;
}

/* A picture's copy holds a metafile of its own; the original keeps its own. */
static void check_picture(void)
{
    void *metafile;
    void *picture = picture_of(&metafile);
    void *copy = OleDuplicateData(picture, CF_METAFILEPICT, 0);
    METAFILEPICT *fields = copy != 0 ? GlobalLock(copy) : 0;
    void *copied = fields != 0 ? fields->hMF : 0;

    if (metafile != 0 && copy != 0 && copy != picture && fields != 0 && fields->mm == MM_ANISOTROPIC &&
        fields->xExt == 100 && fields->yExt == 50 && copied != 0 && copied != metafile &&
        GetObjectType(copied) == OBJ_METAFILE && GetObjectType(metafile) == OBJ_METAFILE) {
        checks |= APP_OLE_DATA_PICTURE;
    }
    if (copy != 0) {
        GlobalUnlock(copy);
    }
    DeleteMetaFile(copied);
    DeleteMetaFile(metafile);
    GlobalFree(copy);
    GlobalFree(picture);
}

/*
 * Each medium freed by its kind and left TYMED_NULL; one with an object to
 * release it is released through that object, its block left alone.
 */
static void check_release(void)
{
    STGMEDIUM global = {TYMED_HGLOBAL, block_of("abc", 3), 0};
    STGMEDIUM bitmap = {TYMED_GDI, CreateCompatibleBitmap(screen, 2, 2), 0};
    void *metafile;
    STGMEDIUM picture = {TYMED_MFPICT, picture_of(&metafile), 0};
    STGMEDIUM held = {TYMED_HGLOBAL, block_of("abc", 3), &holder};
    void *global_block = global.handle;
    void *bitmap_handle = bitmap.handle;
    void *picture_block = picture.handle;
    void *held_block = held.handle;

    ReleaseStgMedium(&global);
    ReleaseStgMedium(&bitmap);
    ReleaseStgMedium(&picture);
    ReleaseStgMedium(&held);
    if (global.tymed == TYMED_NULL && bitmap.tymed == TYMED_NULL &&
        picture.tymed == TYMED_NULL && GlobalSize(global_block) == 0 &&
        GetObjectType(bitmap_handle) == 0 && GlobalSize(picture_block) == 0 &&
        GetObjectType(metafile) == 0) {
        checks |= APP_OLE_DATA_RELEASED;
    }
    if (held.tymed == TYMED_NULL && held.pUnkForRelease == 0 && releases == 1 &&
        block_holds(held_block, "abc", 3)) {
        checks |= APP_OLE_DATA_HELD;
    }
    GlobalFree(held_block);
}

void mainCRTStartup(void)
{
    screen = GetDC(0);

    check_block();
    check_bitmap();
    check_palette();
    check_picture();
    check_release();

    ReleaseDC(0, screen);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
