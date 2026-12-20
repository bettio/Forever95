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
 * mmio, reading files by their RIFF chunks (ADR-394). A file is opened through
 * OpenFile, so a bare name is looked for where OpenFile looks, and the open's
 * access and sharing bits are OpenFile's own. It is read straight through:
 * MMIO_ALLOCBUF takes no buffer of ours, since no call built here shows one.
 * Writing, memory files, I/O procedures and the open's other uses are not
 * built (stubs.c): an open that asks for them cannot open. No probe has
 * measured Windows 95's mmio, so every answer here is PROVISIONAL.
 */

#include "winmm.h"

#define MMIO_MAGIC 0x4F494D4DUL
#define MMIO_OPENS 16
#define OFS_MAXPATHNAME 128
#define HFILE_ERROR (-1)
#define FILE_CURRENT 1UL

/* The open flags built: read access, and sharing, with or without a buffer asked for. */
#define MMIO_BUILT (MMIO_SHAREMODE | MMIO_ALLOCBUF)

typedef struct
{
    BYTE cBytes;
    BYTE fFixedDisk;
    WORD nErrCode;
    WORD Reserved1;
    WORD Reserved2;
    char szPathName[OFS_MAXPATHNAME];
} OFSTRUCT;

__declspec(dllimport) int WINAPI OpenFile(const char *lpFileName, OFSTRUCT *lpReOpenBuff,
                                          UINT uStyle);

typedef struct
{
    DWORD magic;
    HANDLE file;
} Mmio;

static Mmio *opened[MMIO_OPENS];

static Mmio *mmio_of(HMMIO handle)
{
    Mmio *found = 0;

    EnterCriticalSection(&winmm_lock);
    for (int i = 0; i < MMIO_OPENS; i++) {
        if (opened[i] != 0 && (HMMIO) opened[i] == handle) {
            found = opened[i];
        }
    }
    LeaveCriticalSection(&winmm_lock);

    return found;
}

static BOOL read_all(Mmio *mmio, void *to, DWORD bytes)
{
    DWORD got = 0;

    return ReadFile(mmio->file, to, bytes, &got, 0) && got == bytes;
}

static BOOL seek_to(Mmio *mmio, DWORD at)
{
    return SetFilePointer(mmio->file, (LONG) at, 0, FILE_BEGIN) == at;
}

/* Where the chunk ends, its pad byte past an odd size included. */
static DWORD chunk_end(const MMCKINFO *chunk)
{
    return chunk->dwDataOffset + chunk->cksize + (chunk->cksize & 1);
}

static HMMIO open_failed(MMIOINFO *info, UINT error)
{
    if (info != 0) {
        info->wErrorRet = error;
    }

    return 0;
}

HMMIO WINAPI mmioOpenA(char *szFilename, MMIOINFO *lpmmioinfo, DWORD dwOpenFlags)
{
    OFSTRUCT found;
    Mmio *mmio;
    int file;
    int slot = -1;

    if (lpmmioinfo != 0 && (lpmmioinfo->pIOProc != 0 || lpmmioinfo->pchBuffer != 0 ||
                            (lpmmioinfo->fccIOProc != 0 && lpmmioinfo->fccIOProc != FOURCC_DOS))) {
        return open_failed(lpmmioinfo, MMIOERR_CANNOTOPEN);
    }
    if ((dwOpenFlags & ~MMIO_BUILT) != 0 || szFilename == 0) {
        return open_failed(lpmmioinfo, MMIOERR_CANNOTOPEN);
    }
    for (DWORD i = 0; i < sizeof(found); i++) {
        ((BYTE *) &found)[i] = 0;
    }
    file = OpenFile(szFilename, &found, (UINT) (dwOpenFlags & MMIO_SHAREMODE));
    if (file == HFILE_ERROR) {
        return open_failed(lpmmioinfo, MMIOERR_CANNOTOPEN);
    }
    mmio = (Mmio *) HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*mmio));
    EnterCriticalSection(&winmm_lock);
    for (int i = 0; i < MMIO_OPENS && slot < 0 && mmio != 0; i++) {
        if (opened[i] == 0) {
            slot = i;
            mmio->magic = MMIO_MAGIC;
            mmio->file = (HANDLE) file;
            opened[i] = mmio;
        }
    }
    LeaveCriticalSection(&winmm_lock);
    if (slot < 0) {
        CloseHandle((HANDLE) file);
        if (mmio != 0) {
            HeapFree(GetProcessHeap(), 0, mmio);
        }
        return open_failed(lpmmioinfo, MMIOERR_OUTOFMEMORY);
    }
    if (lpmmioinfo != 0) {
        lpmmioinfo->dwFlags = dwOpenFlags;
        lpmmioinfo->wErrorRet = 0;
        lpmmioinfo->hmmio = (HMMIO) mmio;
    }

    return (HMMIO) mmio;
}

/* The bytes read, 0 at the file's end, -1 for a handle that is none or a read that failed. */
/*
 * The file moved as SetFilePointer moves it, SEEK_SET, SEEK_CUR and SEEK_END
 * being its three origins: the new position, or -1 for a bad origin or a
 * handle no longer open.
 */
LONG WINAPI mmioSeek(HMMIO hmmio, LONG lOffset, int iOrigin)
{
    Mmio *mmio = mmio_of(hmmio);
    DWORD at;

    if (mmio == 0 || iOrigin < 0 || iOrigin > 2) {
        return -1;
    }
    at = SetFilePointer(mmio->file, lOffset, 0, (DWORD) iOrigin);

    return at == 0xFFFFFFFFUL ? -1 : (LONG) at;
}

LONG WINAPI mmioRead(HMMIO hmmio, char *pch, LONG cch)
{
    Mmio *mmio = mmio_of(hmmio);
    DWORD got = 0;

    if (mmio == 0 || cch < 0) {
        return -1;
    }
    if (cch == 0) {
        return 0;
    }

    return ReadFile(mmio->file, pch, (DWORD) cch, &got, 0) ? (LONG) got : -1;
}

/*
 * Into the chunk where the file stands or, as the flags ask, the first chunk
 * from there of an id, or the first RIFF or LIST of a form type, within the
 * parent when one is given: the file is left at its data, past the form
 * type of a RIFF or a LIST, whose dwDataOffset stays at the form type.
 */
MMRESULT WINAPI mmioDescend(HMMIO hmmio, MMCKINFO *lpck, const MMCKINFO *lpckParent, UINT wFlags)
{
    Mmio *mmio = mmio_of(hmmio);
    FOURCC wanted_id;
    FOURCC wanted_type;
    DWORD end = 0xFFFFFFFFUL;

    if (mmio == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    if (lpck == 0) {
        return MMSYSERR_INVALPARAM;
    }
    wanted_id = lpck->ckid;
    wanted_type = lpck->fccType;
    if (lpckParent != 0) {
        end = lpckParent->dwDataOffset + lpckParent->cksize;
    }
    for (;;) {
        DWORD at = SetFilePointer(mmio->file, 0, 0, FILE_CURRENT);
        DWORD head[2];
        BOOL found;

        if (at == 0xFFFFFFFFUL) {
            return MMIOERR_CANNOTSEEK;
        }
        if (at + 8 > end || !read_all(mmio, head, sizeof(head))) {
            return MMIOERR_CHUNKNOTFOUND;
        }
        lpck->ckid = head[0];
        lpck->cksize = head[1];
        lpck->fccType = 0;
        lpck->dwDataOffset = at + 8;
        lpck->dwFlags = 0;
        if ((head[0] == FOURCC_RIFF || head[0] == FOURCC_LIST) &&
            !read_all(mmio, &lpck->fccType, sizeof(lpck->fccType))) {
            return MMIOERR_CHUNKNOTFOUND;
        }
        if ((wFlags & MMIO_FINDRIFF) != 0) {
            found = head[0] == FOURCC_RIFF && lpck->fccType == wanted_type;
        } else if ((wFlags & MMIO_FINDLIST) != 0) {
            found = head[0] == FOURCC_LIST && lpck->fccType == wanted_type;
        } else if ((wFlags & MMIO_FINDCHUNK) != 0) {
            found = head[0] == wanted_id;
        } else {
            found = TRUE;
        }
        if (found) {
            return MMSYSERR_NOERROR;
        }
        if (!seek_to(mmio, chunk_end(lpck))) {
            return MMIOERR_CANNOTSEEK;
        }
    }
}

/* Out of the chunk: the file at its end, past its pad byte. */
MMRESULT WINAPI mmioAscend(HMMIO hmmio, MMCKINFO *lpck, UINT wFlags)
{
    Mmio *mmio = mmio_of(hmmio);

    (void) wFlags;
    if (mmio == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    if (lpck == 0) {
        return MMSYSERR_INVALPARAM;
    }

    return seek_to(mmio, chunk_end(lpck)) ? MMSYSERR_NOERROR : MMIOERR_CANNOTSEEK;
}

MMRESULT WINAPI mmioClose(HMMIO hmmio, UINT wFlags)
{
    Mmio *mmio = mmio_of(hmmio);

    (void) wFlags;
    if (mmio == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    EnterCriticalSection(&winmm_lock);
    for (int i = 0; i < MMIO_OPENS; i++) {
        if (opened[i] == mmio) {
            opened[i] = 0;
        }
    }
    LeaveCriticalSection(&winmm_lock);
    CloseHandle(mmio->file);
    mmio->magic = 0;
    HeapFree(GetProcessHeap(), 0, mmio);

    return MMSYSERR_NOERROR;
}
