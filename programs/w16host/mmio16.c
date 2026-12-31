/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * MMSYSTEM's files of chunks for 16-bit code, over WINMM.DLL's, which reads
 * and seeks (gui.w16_riff). A chunk's record is the same in both widths. A
 * program's own procedure for a file, and a file kept in memory, are not
 * WINMM's to serve yet, nor writing; such an open fails.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define CHUNK_BYTES 20U
#define SEGMENT_BYTES 0x10000UL
/* From one segment of a large block to the next. */
#define NEXT_SEGMENT (8UL << 16)
#define ERROR_AT 12U
#define MMSYSERR_INVALHANDLE 5U
#define MMIOERR_CANNOTOPEN 259U

typedef HANDLE(WINAPI *OpenProcedure)(char *szFilename, void *lpmmioinfo, DWORD fdwOpen);
typedef UINT(WINAPI *CloseProcedure)(HANDLE hmmio, UINT fuClose);
typedef LONG(WINAPI *ReadProcedure)(HANDLE hmmio, void *pch, LONG cch);
typedef LONG(WINAPI *SeekProcedure)(HANDLE hmmio, LONG lOffset, int iOrigin);
typedef UINT(WINAPI *DescendProcedure)(HANDLE hmmio, void *lpck, const void *lpckParent,
                                       UINT fuDescend);
typedef UINT(WINAPI *AscendProcedure)(HANDLE hmmio, void *lpck, UINT fuAscend);

static HANDLE file_arg(W16Host *host, GuestRegs *regs, uint32_t at)
{
    return (HANDLE) (uintptr_t) w16_object32(host, W16HandleMedia, w16_arg16(host, regs, at));
}

static void *memory_at(W16Host *host, uint32_t far, uint32_t bytes)
{
    return far != 0
               ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, bytes, true)
               : NULL;
}

/* mmioOpen(szFilename, lpmmioinfo, fdwOpen): a record given hears what went wrong. */
cpu_next_t mm16_mmioOpen(W16Host *host, GuestRegs *regs)
{
    const OpenProcedure open = (OpenProcedure) w16_winmm_call("mmioOpenA");
    uint32_t name_far = w16_arg32(host, regs, 8);
    uint32_t info_far = w16_arg32(host, regs, 4);
    uint32_t length = 0;
    const char *name =
        cpu_string_at(host->vm, (uint16_t) (name_far >> 16), name_far & DOS_OFFSET_MASK, &length);
    HANDLE file = open != NULL && name != NULL && info_far == 0
                      ? open((char *) (uintptr_t) name, NULL, w16_arg32(host, regs, 0))
                      : NULL;

    if (file == NULL && info_far != 0) {
        const uint16_t error = MMIOERR_CANNOTOPEN;

        (void) cpu_write(host->vm, (uint16_t) (info_far >> 16),
                         (info_far + ERROR_AT) & DOS_OFFSET_MASK, &error, sizeof(error));
    }
    w16_set_ax(regs, w16_object16(host, W16HandleMedia, (uint32_t) (uintptr_t) file));

    return CpuGoOn;
}

/* mmioClose(hmmio, fuClose). */
cpu_next_t mm16_mmioClose(W16Host *host, GuestRegs *regs)
{
    const CloseProcedure close = (CloseProcedure) w16_winmm_call("mmioClose");

    w16_set_ax(regs, close != NULL
                         ? (uint16_t) close(file_arg(host, regs, 2), w16_arg16(host, regs, 0))
                         : MMSYSERR_INVALHANDLE);

    return CpuGoOn;
}

/* mmioRead(hmmio, hpch, cch): into a block of any size, a segment's worth at a time; -1 for a
 * fault. */
cpu_next_t mm16_mmioRead(W16Host *host, GuestRegs *regs)
{
    const ReadProcedure read = (ReadProcedure) w16_winmm_call("mmioRead");
    LONG left = (LONG) w16_arg32(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 4);
    HANDLE file = file_arg(host, regs, 8);
    LONG done = read != NULL && left >= 0 ? 0 : -1;

    while (done >= 0 && left > 0) {
        LONG room = (LONG) (SEGMENT_BYTES - (far & DOS_OFFSET_MASK));
        LONG part = left < room ? left : room;
        void *to = memory_at(host, far, (uint32_t) part);
        LONG got = to != NULL ? read(file, to, part) : -1;

        if (got <= 0) {
            done = done == 0 ? got : done;
            break;
        }
        done += got;
        left = got == part ? left - got : 0;
        far = (far & 0xFFFF0000U) + NEXT_SEGMENT;
    }
    w16_set_dx_ax(regs, (uint32_t) done);

    return CpuGoOn;
}

/* mmioSeek(hmmio, lOffset, iOrigin): the place, or -1. */
cpu_next_t mm16_mmioSeek(W16Host *host, GuestRegs *regs)
{
    const SeekProcedure seek = (SeekProcedure) w16_winmm_call("mmioSeek");

    w16_set_dx_ax(regs, seek != NULL ? (uint32_t) seek(file_arg(host, regs, 6),
                                                       (LONG) w16_arg32(host, regs, 2),
                                                       (int16_t) w16_arg16(host, regs, 0))
                                     : 0xFFFFFFFFUL);

    return CpuGoOn;
}

/* mmioDescend(hmmio, lpck, lpckParent, fuDescend). */
cpu_next_t mm16_mmioDescend(W16Host *host, GuestRegs *regs)
{
    const DescendProcedure descend = (DescendProcedure) w16_winmm_call("mmioDescend");
    void *chunk = memory_at(host, w16_arg32(host, regs, 6), CHUNK_BYTES);
    const void *parent = memory_at(host, w16_arg32(host, regs, 2), CHUNK_BYTES);

    w16_set_ax(regs, descend != NULL && chunk != NULL
                         ? (uint16_t) descend(file_arg(host, regs, 10), chunk, parent,
                                              w16_arg16(host, regs, 0))
                         : MMSYSERR_INVALHANDLE);

    return CpuGoOn;
}

/* mmioAscend(hmmio, lpck, fuAscend). */
cpu_next_t mm16_mmioAscend(W16Host *host, GuestRegs *regs)
{
    const AscendProcedure ascend = (AscendProcedure) w16_winmm_call("mmioAscend");
    void *chunk = memory_at(host, w16_arg32(host, regs, 2), CHUNK_BYTES);

    w16_set_ax(regs,
               ascend != NULL && chunk != NULL
                   ? (uint16_t) ascend(file_arg(host, regs, 6), chunk, w16_arg16(host, regs, 0))
                   : MMSYSERR_INVALHANDLE);

    return CpuGoOn;
}
