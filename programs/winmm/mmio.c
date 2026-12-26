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
 * access and sharing bits are OpenFile's own. An open without MMIO_ALLOCBUF is
 * read straight through; one with it reads through a buffer of its own, which
 * a program may read in place (mmioGetInfo, mmioAdvance, mmioSetInfo), as
 * DirectX's samples read a WAV's samples and games copied them. mmioSetBuffer
 * gives an open a buffer, the caller's own too, or takes it away. Writing,
 * memory files, an open that brings its buffer, I/O procedures and the open's
 * other uses are not built (stubs.c): an open that asks for them cannot open.
 * No probe has measured Windows 95's mmio, so every answer here is PROVISIONAL.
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

/*
 * With a buffer, the file stands at disk_at, the buffer holds the bytes from
 * buffer_at to end_read, and the open stands at next.
 */
typedef struct
{
    DWORD magic;
    HANDLE file;
    DWORD flags;
    /* The buffer, and its memory where that is ours: a caller's is not. */
    char *buffer;
    char *own;
    LONG size;
    char *next;
    char *end_read;
    LONG buffer_at;
    LONG disk_at;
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

/* Where the open stands, or -1. */
static LONG tell(Mmio *mmio)
{
    DWORD at;

    if (mmio->buffer != 0) {
        return mmio->buffer_at + (LONG) (mmio->next - mmio->buffer);
    }
    at = SetFilePointer(mmio->file, 0, 0, FILE_CURRENT);

    return at == 0xFFFFFFFFUL ? -1 : (LONG) at;
}

/* The open moved to AT, within the buffer where the buffer holds AT. */
static BOOL seek_to(Mmio *mmio, LONG at)
{
    if (at < 0) {
        return FALSE;
    }
    if (mmio->buffer != 0 && at >= mmio->buffer_at &&
        at <= mmio->buffer_at + (LONG) (mmio->end_read - mmio->buffer)) {
        mmio->next = mmio->buffer + (at - mmio->buffer_at);
        return TRUE;
    }
    if (SetFilePointer(mmio->file, at, 0, FILE_BEGIN) != (DWORD) at) {
        return FALSE;
    }
    if (mmio->buffer != 0) {
        mmio->buffer_at = at;
        mmio->disk_at = at;
        mmio->next = mmio->buffer;
        mmio->end_read = mmio->buffer;
    }

    return TRUE;
}

/* The buffer filled with the bytes after the ones it held: their count, 0 at the end, -1. */
static LONG fill(Mmio *mmio)
{
    DWORD got = 0;

    mmio->buffer_at = mmio->disk_at;
    mmio->next = mmio->buffer;
    mmio->end_read = mmio->buffer;
    if (!ReadFile(mmio->file, mmio->buffer, (DWORD) mmio->size, &got, 0)) {
        return -1;
    }
    mmio->end_read = mmio->buffer + got;
    mmio->disk_at += (LONG) got;

    return (LONG) got;
}

/* Up to BYTES read on from where the open stands: their count, or -1. */
static LONG take(Mmio *mmio, char *to, LONG bytes)
{
    DWORD got = 0;
    LONG done = 0;

    if (mmio->buffer == 0) {
        return ReadFile(mmio->file, to, (DWORD) bytes, &got, 0) ? (LONG) got : -1;
    }
    while (done < bytes) {
        LONG held = (LONG) (mmio->end_read - mmio->next);
        LONG part = held < bytes - done ? held : bytes - done;

        if (held == 0) {
            LONG filled = fill(mmio);

            if (filled < 0) {
                return -1;
            }
            if (filled == 0) {
                break;
            }
            continue;
        }
        for (LONG i = 0; i < part; i++) {
            to[done + i] = mmio->next[i];
        }
        mmio->next += part;
        done += part;
    }

    return done;
}

static BOOL read_all(Mmio *mmio, void *to, DWORD bytes)
{
    return take(mmio, (char *) to, (LONG) bytes) == (LONG) bytes;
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
    if (mmio != 0 && (dwOpenFlags & MMIO_ALLOCBUF) != 0) {
        mmio->size = lpmmioinfo != 0 && lpmmioinfo->cchBuffer > 0 ? lpmmioinfo->cchBuffer
                                                                  : MMIO_DEFAULTBUFFER;
        mmio->own = (char *) HeapAlloc(GetProcessHeap(), 0, (DWORD) mmio->size);
        mmio->buffer = mmio->own;
        mmio->next = mmio->buffer;
        mmio->end_read = mmio->buffer;
        if (mmio->buffer == 0) {
            HeapFree(GetProcessHeap(), 0, mmio);
            mmio = 0;
        }
    }
    EnterCriticalSection(&winmm_lock);
    for (int i = 0; i < MMIO_OPENS && slot < 0 && mmio != 0; i++) {
        if (opened[i] == 0) {
            slot = i;
            mmio->magic = MMIO_MAGIC;
            mmio->file = (HANDLE) file;
            mmio->flags = dwOpenFlags;
            opened[i] = mmio;
        }
    }
    LeaveCriticalSection(&winmm_lock);
    if (slot < 0) {
        CloseHandle((HANDLE) file);
        if (mmio != 0) {
            if (mmio->own != 0) {
                HeapFree(GetProcessHeap(), 0, mmio->own);
            }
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

/*
 * The open moved as SetFilePointer moves a file, SEEK_SET, SEEK_CUR and
 * SEEK_END being its three origins: the new position, or -1 for a bad
 * origin, a position before the start or a handle no longer open.
 */
LONG WINAPI mmioSeek(HMMIO hmmio, LONG lOffset, int iOrigin)
{
    Mmio *mmio = mmio_of(hmmio);
    LONG from = 0;

    if (mmio == 0 || iOrigin < 0 || iOrigin > 2) {
        return -1;
    }
    if (iOrigin == 1) {
        from = tell(mmio);
    } else if (iOrigin == 2) {
        from = (LONG) GetFileSize(mmio->file, 0);
    }
    if (from < 0 || !seek_to(mmio, from + lOffset)) {
        return -1;
    }

    return from + lOffset;
}

/* The bytes read, 0 at the file's end, -1 for a handle that is none or a read that failed. */
LONG WINAPI mmioRead(HMMIO hmmio, char *pch, LONG cch)
{
    Mmio *mmio = mmio_of(hmmio);

    if (mmio == 0 || cch < 0) {
        return -1;
    }
    if (cch == 0) {
        return 0;
    }

    return take(mmio, pch, cch);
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
        LONG where = tell(mmio);
        DWORD at = (DWORD) where;
        DWORD head[2];
        BOOL found;

        if (where < 0) {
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
        if (!seek_to(mmio, (LONG) chunk_end(lpck))) {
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

    return seek_to(mmio, (LONG) chunk_end(lpck)) ? MMSYSERR_NOERROR : MMIOERR_CANNOTSEEK;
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
    if (mmio->own != 0) {
        HeapFree(GetProcessHeap(), 0, mmio->own);
    }
    HeapFree(GetProcessHeap(), 0, mmio);

    return MMSYSERR_NOERROR;
}

/*
 * A buffer for the open from here on: the caller's, or with none given one of
 * ours of that size, or with no size either none at all. The open stands
 * where it did, and the new buffer is empty; one that cannot be had leaves the
 * old one.
 */
MMRESULT WINAPI mmioSetBuffer(HMMIO hmmio, char *pchBuffer, LONG cchBuffer, UINT wFlags)
{
    Mmio *mmio = mmio_of(hmmio);
    char *own = 0;
    LONG at;

    (void) wFlags;
    if (mmio == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    if (cchBuffer < 0 || (pchBuffer != 0 && cchBuffer == 0)) {
        return MMSYSERR_INVALPARAM;
    }
    if (pchBuffer == 0 && cchBuffer != 0) {
        own = (char *) HeapAlloc(GetProcessHeap(), 0, (DWORD) cchBuffer);
        if (own == 0) {
            return MMIOERR_OUTOFMEMORY;
        }
    }
    at = tell(mmio);
    if (at < 0 || SetFilePointer(mmio->file, at, 0, FILE_BEGIN) != (DWORD) at) {
        if (own != 0) {
            HeapFree(GetProcessHeap(), 0, own);
        }
        return MMIOERR_CANNOTSEEK;
    }
    if (mmio->own != 0) {
        HeapFree(GetProcessHeap(), 0, mmio->own);
    }
    mmio->own = own;
    mmio->buffer = own != 0 ? own : pchBuffer;
    mmio->size = cchBuffer;
    mmio->next = mmio->buffer;
    mmio->end_read = mmio->buffer;
    mmio->buffer_at = at;
    mmio->disk_at = at;
    mmio->flags = own != 0 ? mmio->flags | MMIO_ALLOCBUF : mmio->flags & ~MMIO_ALLOCBUF;

    return MMSYSERR_NOERROR;
}

/*
 * The open's state for reading its buffer in place: the buffer, where the
 * open stands in it and where its bytes end, the file's places of both. An
 * open without a buffer shows none, and no I/O procedure's address
 * (PROVISIONAL: Windows 95's DOS procedure is MMSYSTEM's own).
 */
MMRESULT WINAPI mmioGetInfo(HMMIO hmmio, MMIOINFO *lpmmioinfo, UINT wFlags)
{
    Mmio *mmio = mmio_of(hmmio);
    MMIOINFO info;

    (void) wFlags;
    if (mmio == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    if (lpmmioinfo == 0) {
        return MMSYSERR_INVALPARAM;
    }
    for (DWORD i = 0; i < sizeof(info); i++) {
        ((BYTE *) &info)[i] = 0;
    }
    info.dwFlags = mmio->flags;
    info.fccIOProc = FOURCC_DOS;
    info.cchBuffer = mmio->buffer != 0 ? mmio->size : 0;
    info.pchBuffer = mmio->buffer;
    info.pchNext = mmio->next;
    info.pchEndRead = mmio->end_read;
    info.pchEndWrite = mmio->buffer;
    info.lBufOffset = mmio->buffer != 0 ? mmio->buffer_at : tell(mmio);
    info.lDiskOffset = mmio->buffer != 0 ? mmio->disk_at : info.lBufOffset;
    info.adwInfo[0] = (DWORD) mmio->file;
    info.hmmio = hmmio;
    *lpmmioinfo = info;

    return MMSYSERR_NOERROR;
}

/*
 * The program's reading in place taken back: the open stands where its
 * pchNext does. Pointers outside the buffer are refused; an open without a
 * buffer takes nothing.
 */
MMRESULT WINAPI mmioSetInfo(HMMIO hmmio, const MMIOINFO *lpmmioinfo, UINT wFlags)
{
    Mmio *mmio = mmio_of(hmmio);

    (void) wFlags;
    if (mmio == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    if (lpmmioinfo == 0) {
        return MMSYSERR_INVALPARAM;
    }
    if (mmio->buffer == 0) {
        return MMSYSERR_NOERROR;
    }
    if (lpmmioinfo->pchNext < mmio->buffer || lpmmioinfo->pchNext > mmio->end_read) {
        return MMSYSERR_INVALPARAM;
    }
    mmio->next = lpmmioinfo->pchNext;

    return MMSYSERR_NOERROR;
}

/*
 * The buffer filled with the file's next bytes, after those it held, and the
 * program's MMIOINFO told: at the file's end it holds none. Only reading is
 * built: an open without a buffer answers MMIOERR_UNBUFFERED, MMIO_WRITE
 * MMIOERR_CANNOTWRITE.
 */
MMRESULT WINAPI mmioAdvance(HMMIO hmmio, MMIOINFO *lpmmioinfo, UINT wFlags)
{
    Mmio *mmio = mmio_of(hmmio);

    if (mmio == 0) {
        return MMSYSERR_INVALHANDLE;
    }
    if (mmio->buffer == 0) {
        return MMIOERR_UNBUFFERED;
    }
    if (wFlags == MMIO_WRITE) {
        return MMIOERR_CANNOTWRITE;
    }
    if (wFlags != MMIO_READ) {
        return MMSYSERR_INVALPARAM;
    }
    if (fill(mmio) < 0) {
        return MMIOERR_CANNOTREAD;
    }
    if (lpmmioinfo != 0) {
        lpmmioinfo->pchNext = mmio->next;
        lpmmioinfo->pchEndRead = mmio->end_read;
        lpmmioinfo->pchEndWrite = mmio->buffer;
        lpmmioinfo->lBufOffset = mmio->buffer_at;
        lpmmioinfo->lDiskOffset = mmio->disk_at;
    }

    return MMSYSERR_NOERROR;
}
