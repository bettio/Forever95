/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Enhanced metafiles, for programs that import their calls and rarely make
 * them, as an image viewer does. None can be made here yet, so no handle
 * names one, and each call that takes one answers what Windows 95's does for
 * a handle that is none (Q113EMFN). The four that would make one are traps
 * as ADR-026's are, until enhanced metafiles are built: CreateEnhMetaFileA,
 * GetEnhMetaFileA on a file that holds one, SetEnhMetaFileBits on one's
 * bytes, and SetWinMetaFileBits on a metafile's. What holds none is refused
 * as Windows 95 refuses it.
 */

#include "gdi32.h"

#include "abi.h"
#include "file.h"
#include "gdi32_internal.h"
#include "kernel32.h"
#include "process.h"
#include "thread.h"

#define EMR_HEADER 1U
#define ENHMETA_SIGNATURE 0x464D4520U

#define METAHEADER_SIZE 0x12U
#define METAHEADER_WORDS 9U

#define HFILE_ERROR 0xFFFFFFFFU
#define OF_SHARE_DENY_WRITE 0x20

typedef struct
{
    DWORD iType;
    DWORD nSize;
    LONG rclBounds[4];
    LONG rclFrame[4];
    DWORD dSignature;
    DWORD nVersion;
    DWORD nBytes;
    DWORD nRecords;
    WORD nHandles;
    WORD sReserved;
    DWORD nDescription;
    DWORD offDescription;
    DWORD nPalEntries;
    LONG szlDevice[2];
    LONG szlMillimeters[2];
} ENHMETAHEADER;

_Static_assert(sizeof(ENHMETAHEADER) == 0x58, "ENHMETAHEADER must be 88 bytes");

DWORD WINAPI g32_CreateEnhMetaFileA(DWORD hdcRef, const char *lpFilename, const void *lpRect,
                                    const char *lpDescription)
{
    (void) hdcRef;
    (void) lpFilename;
    (void) lpRect;
    (void) lpDescription;

    process_unimplemented("CreateEnhMetaFileA");
}

DWORD WINAPI g32_CloseEnhMetaFile(DWORD hdc)
{
    (void) hdc;

    return 0;
}

BOOL WINAPI g32_DeleteEnhMetaFile(DWORD hemf)
{
    (void) hemf;

    return FALSE;
}

DWORD WINAPI g32_CopyEnhMetaFileA(DWORD hemfSrc, const char *lpszFile)
{
    (void) hemfSrc;
    (void) lpszFile;

    return 0;
}

UINT WINAPI g32_GetEnhMetaFileBits(DWORD hemf, UINT cbBuffer, BYTE *lpbBuffer)
{
    (void) hemf;
    (void) cbBuffer;
    (void) lpbBuffer;
    thread_set_last_error(ERROR_INVALID_PARAMETER);

    return 0;
}

/* The last error is GetEnhMetaFileBits' (PROVISIONAL: not measured). */
UINT WINAPI g32_GetWinMetaFileBits(DWORD hemf, UINT cbBuffer, BYTE *lpbBuffer, int fnMapMode,
                                   DWORD hdcRef)
{
    (void) fnMapMode;
    (void) hdcRef;

    return g32_GetEnhMetaFileBits(hemf, cbBuffer, lpbBuffer);
}

/*
 * Whether the first bytes of a file or of a program's are an enhanced
 * metafile's (PROVISIONAL).
 */
static bool is_enh_metafile(const ENHMETAHEADER *header)
{
    return header->dSignature == ENHMETA_SIGNATURE && header->iType == EMR_HEADER &&
           header->nHandles != 0 && header->nBytes % 4 == 0;
}

/*
 * Q113EMFN file: a file that cannot be opened is the open's error, 2 or 32,
 * and one that holds no enhanced metafile leaves the last error alone. It is
 * opened with others kept from writing, and a name without a directory is
 * looked for in the current one alone, where OpenFile would go on
 * (PROVISIONAL).
 */
DWORD WINAPI g32_GetEnhMetaFileA(const char *lpszMetaFile)
{
    ENHMETAHEADER header;
    uint32_t got = 0;

    if (lpszMetaFile == NULL) {
        return 0;
    }

    DWORD kept = thread_last_error();
    DWORD handle = k32__lopen(lpszMetaFile, OF_SHARE_DENY_WRITE);

    if (handle == HFILE_ERROR) {
        return 0;
    }

    FileObject *file = kernel32_file_of(handle);
    bool holds_one = file != NULL &&
                     kernel32_file_read_at(file, 0, &header, sizeof(header), &got) == 0 &&
                     got == sizeof(header) && is_enh_metafile(&header);

    /* Which clears the last error, as Windows 95's GDI does not. */
    (void) k32__lclose(handle);
    thread_set_last_error(kept);
    if (holds_one) {
        process_unimplemented("GetEnhMetaFileA");
    }

    return 0;
}

DWORD WINAPI g32_SetEnhMetaFileBits(UINT cbBuffer, const BYTE *lpData)
{
    ENHMETAHEADER header;

    if (cbBuffer < sizeof(header) || !process_copy_in(&header, lpData, sizeof(header)) ||
        !is_enh_metafile(&header) || header.nBytes > cbBuffer) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    process_unimplemented("SetEnhMetaFileBits");
}

/*
 * The header's size for no buffer, whatever the handle (Q113EMFN, header0) and
 * the size given (PROVISIONAL).
 */
DWORD WINAPI g32_GetEnhMetaFileHeader(DWORD hemf, DWORD cbBuffer, void *lpemh)
{
    (void) hemf;
    (void) cbBuffer;

    return lpemh == NULL ? sizeof(ENHMETAHEADER) : 0;
}

DWORD WINAPI g32_GetEnhMetaFilePaletteEntries(DWORD hemf, DWORD cEntries, void *lppe)
{
    (void) hemf;
    (void) cEntries;
    (void) lppe;
    thread_set_last_error(ERROR_INVALID_PARAMETER);

    return GDI_ERROR;
}

BOOL WINAPI g32_PlayEnhMetaFile(DWORD hdc, DWORD hemf, const RECT *lpRect)
{
    (void) hdc;
    (void) hemf;
    (void) lpRect;
    thread_set_last_error(ERROR_INVALID_DATA);

    return FALSE;
}

/*
 * What Windows 95 takes for a metafile's bytes (PROVISIONAL): room for a
 * METAHEADER, in memory or on disk, nine words long, of Windows 3's version or
 * an older one's.
 */
DWORD WINAPI g32_SetWinMetaFileBits(DWORD cbBuffer, const void *lpbBuffer, DWORD hdcRef,
                                    const void *lpmfp)
{
    WORD header[3];

    (void) hdcRef;
    (void) lpmfp;
    if (cbBuffer < METAHEADER_SIZE || !process_copy_in(header, lpbBuffer, sizeof(header)) ||
        (header[0] != 1 && header[0] != 2) || header[1] != METAHEADER_WORDS ||
        (header[2] != 0x300 && header[2] != 0x100)) {
        thread_set_last_error(ERROR_INVALID_DATA);

        return 0;
    }

    process_unimplemented("SetWinMetaFileBits");
}
