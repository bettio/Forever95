/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * LZEXPAND: files that COMPRESS.EXE packed, read as if they were not, and
 * unpacked. There is no 32-bit counterpart here; the reading is DOS's, by the
 * program's own handles, and the unpacking lz.c's. A packed file has a handle
 * of LZEXPAND's, past DOS's numbers; any other is taken by its own, by every
 * call (gui.w16_lzexpand).
 */

#include "w16_lz.h"
#include "w16_win32.h"

#include "dos_calls.h"

#define HFILE_ERROR 0xFFFFU
#define FIRST_LZ_HANDLE 0x0400U
#define PIECE 4096U
#define NAME_BYTES 144U
/* OpenFile's styles that do more than open a file to read it. */
#define OF_OTHERWISE 0x5303U

/* What the calls answer for an error. */
#define LZERROR_BADINHANDLE (-1)
#define LZERROR_BADOUTHANDLE (-2)
#define LZERROR_READ (-3)
#define LZERROR_WRITE (-4)
#define LZERROR_GLOBALLOC (-5)
#define LZERROR_GLOBLOCK (-6)
#define LZERROR_BADVALUE (-7)
#define LZERROR_UNKNOWNALG (-8)

typedef struct LzFile
{
    W16Host *host;
    uint16_t number;
    /* The packed file, by DOS's handle. */
    uint16_t handle;
    W16LzHeader header;
    /* Where the program is in the text, and how much of it is unpacked. */
    uint32_t place;
    uint32_t unpacked;
    W16LzUnpack unpack;
    /* Packed bytes read ahead, and how many of them are used. */
    uint8_t ahead[PIECE];
    uint32_t read;
    uint32_t used;
    struct LzFile *next;
} LzFile;

static LzFile *files;

static LzFile *file_of(uint16_t number)
{
    LzFile *file = files;

    while (file != NULL && file->number != number) {
        file = file->next;
    }

    return file;
}

/* The position of the file behind DOS's @p handle moved, and where it is then; false for no file.
 */
static bool seek(W16Host *host, uint16_t handle, int32_t distance, uint8_t origin,
                 uint32_t *position_out)
{
    uint32_t file = dos_handle_host(host->vm, &host->dos, handle);
    uint16_t error = 0;

    return file != DOS_HOST_CON && file != DOS_HOST_NUL &&
           host->dos.os->file_seek(host->dos.os_context, file, distance, origin, position_out,
                                   &error);
}

static bool next_packed(void *context, uint8_t *byte_out)
{
    LzFile *file = context;
    uint16_t error = 0;

    if (file->used == file->read) {
        file->used = 0;
        if (!dos_handle_read(file->host->vm, &file->host->dos, file->handle, file->ahead,
                             sizeof(file->ahead), &file->read, &error)) {
            file->read = 0;
        }
    }
    if (file->used == file->read) {
        return false;
    }
    *byte_out = file->ahead[file->used++];

    return true;
}

/* The text from its first byte again. */
static bool rewind_text(LzFile *file)
{
    uint32_t position = 0;

    file->unpacked = 0;
    file->read = 0;
    file->used = 0;
    w16_lz_start(&file->unpack);

    return seek(file->host, file->handle, (int32_t) W16_LZ_HEADER, 0, &position);
}

/* @p count bytes at the program's place in the text: how many, fewer at its end, or an error. */
static int32_t read_text(LzFile *file, uint8_t *out, uint32_t count)
{
    uint32_t left = file->place < file->header.size ? file->header.size - file->place : 0;
    uint32_t wanted = count < left ? count : left;
    uint32_t over;

    if (wanted == 0) {
        return 0;
    }
    if (file->place < file->unpacked && !rewind_text(file)) {
        return LZERROR_READ;
    }
    over = file->place - file->unpacked;
    file->unpacked += w16_lz_unpack(&file->unpack, next_packed, file, NULL, over);
    if (file->unpacked != file->place) {
        return LZERROR_READ;
    }
    file->unpacked += w16_lz_unpack(&file->unpack, next_packed, file, out, wanted);
    if (file->unpacked != file->place + wanted) {
        return LZERROR_READ;
    }
    file->place += wanted;

    return (int32_t) wanted;
}

/* DOS's @p handle, or a handle of LZEXPAND's where its file is packed; or an error. */
static int32_t init(W16Host *host, uint16_t handle)
{
    uint8_t head[W16_LZ_HEADER];
    W16LzHeader header;
    uint32_t position = 0;
    uint32_t count = 0;
    uint16_t error = 0;
    uint16_t number = FIRST_LZ_HANDLE;
    w16_lz_t kind;
    LzFile *made;

    if (!seek(host, handle, 0, 0, &position)) {
        return LZERROR_BADINHANDLE;
    }
    if (!dos_handle_read(host->vm, &host->dos, handle, head, sizeof(head), &count, &error)) {
        return LZERROR_READ;
    }
    kind = w16_lz_header(head, count, &header);
    if (kind != W16LzPacked) {
        (void) seek(host, handle, 0, 0, &position);
        return kind == W16LzPlain ? (int32_t) handle : LZERROR_UNKNOWNALG;
    }
    made = HeapAlloc(GetProcessHeap(), 0, sizeof(*made));
    if (made == NULL) {
        return LZERROR_GLOBALLOC;
    }
    while (file_of(number) != NULL) {
        number++;
    }
    made->host = host;
    made->number = number;
    made->handle = handle;
    made->header = header;
    made->place = 0;
    (void) rewind_text(made);
    made->next = files;
    files = made;

    return number;
}

/* LZInit(hfSource). */
cpu_next_t lz16_LZInit(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) init(host, w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/*
 * LZOpenFile(lpFileName, lpReOpenBuf, wStyle): KERNEL's OpenFile, the file's
 * packed name tried where the one given is not there; one opened to be read
 * goes through LZInit.
 */
cpu_next_t lz16_LZOpenFile(W16Host *host, GuestRegs *regs)
{
    uint16_t style = w16_arg16(host, regs, 0);
    uint32_t report = w16_arg32(host, regs, 2);
    const char *name = w16_name_at(host, w16_arg32(host, regs, 6));
    char packed[NAME_BYTES];
    uint16_t handle = HFILE_ERROR;
    int32_t answer;

    if (name != NULL) {
        handle = w16_open_file(host, name, report, style);
    }
    if (name != NULL && handle == HFILE_ERROR && w16_lz_name_packed(name, packed, sizeof(packed))) {
        handle = w16_open_file(host, packed, report, style);
    }
    answer = handle;
    if (handle != HFILE_ERROR && (style & OF_OTHERWISE) == 0) {
        answer = init(host, handle);
        if (answer < 0) {
            (void) dos_close_handle(host->vm, &host->dos, handle);
        }
    }
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}

/* LZClose(hf): the file behind it is closed too. */
cpu_next_t lz16_LZClose(W16Host *host, GuestRegs *regs)
{
    uint16_t number = w16_arg16(host, regs, 0);
    LzFile **link = &files;

    while (*link != NULL && (*link)->number != number) {
        link = &(*link)->next;
    }
    if (*link != NULL) {
        LzFile *file = *link;

        *link = file->next;
        number = file->handle;
        (void) HeapFree(GetProcessHeap(), 0, file);
    }
    (void) dos_close_handle(host->vm, &host->dos, number);

    return CpuGoOn;
}

/* LZRead(hf, lpvBuf, cb). */
cpu_next_t lz16_LZRead(W16Host *host, GuestRegs *regs)
{
    int16_t count = (int16_t) w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    uint16_t number = w16_arg16(host, regs, 6);
    LzFile *file = file_of(number);
    int32_t answer = LZERROR_BADVALUE;

    if (number >= FIRST_LZ_HANDLE && number < HFILE_ERROR && file == NULL) {
        answer = LZERROR_GLOBLOCK;
    } else if (count > 0) {
        uint8_t *out = cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                   (uint32_t) count, true);
        uint32_t read = 0;
        uint16_t error = 0;

        if (file != NULL) {
            answer = out != NULL ? read_text(file, out, (uint32_t) count) : LZERROR_READ;
        } else {
            answer = out != NULL && dos_handle_read(host->vm, &host->dos, number, out,
                                                    (uint32_t) count, &read, &error)
                         ? (int32_t) read
                         : LZERROR_BADINHANDLE;
        }
    } else if (count == 0) {
        answer = 0;
    }
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}

/* LZSeek(hf, lOffset, iOrigin): the new place, which may lie past the end. */
cpu_next_t lz16_LZSeek(W16Host *host, GuestRegs *regs)
{
    uint16_t origin = w16_arg16(host, regs, 0);
    int32_t distance = (int32_t) w16_arg32(host, regs, 2);
    uint16_t number = w16_arg16(host, regs, 6);
    LzFile *file = file_of(number);
    int32_t answer = LZERROR_BADVALUE;

    if (number >= FIRST_LZ_HANDLE && number < HFILE_ERROR && file == NULL) {
        answer = LZERROR_GLOBLOCK;
    } else if (file == NULL) {
        uint32_t position = 0;

        answer = origin <= 2U && seek(host, number, distance, (uint8_t) origin, &position)
                     ? (int32_t) position
                     : LZERROR_BADINHANDLE;
    } else if (origin <= 2U) {
        int32_t from = origin == 0   ? 0
                       : origin == 1 ? (int32_t) file->place
                                     : (int32_t) file->header.size;

        if (from + distance >= 0) {
            file->place = (uint32_t) (from + distance);
            answer = from + distance;
        }
    }
    w16_set_dx_ax(regs, (uint32_t) answer);

    return CpuGoOn;
}

/* The whole of @p file, or of DOS's @p from, written to DOS's @p to: how much, or an error. */
static int32_t copy_all(W16Host *host, LzFile *file, uint16_t from, uint16_t to)
{
    static uint8_t piece[PIECE];
    int32_t copied = 0;
    uint32_t position = 0;

    if (file != NULL) {
        file->place = 0;
    } else if (!seek(host, from, 0, 0, &position)) {
        return LZERROR_BADINHANDLE;
    }
    if (!seek(host, to, 0, 1, &position)) {
        return LZERROR_BADOUTHANDLE;
    }
    for (;;) {
        uint32_t written = 0;
        uint32_t read = 0;
        uint16_t error = 0;
        int32_t got =
            file != NULL ? read_text(file, piece, sizeof(piece))
            : dos_handle_read(host->vm, &host->dos, from, piece, sizeof(piece), &read, &error)
                ? (int32_t) read
                : LZERROR_READ;

        if (got <= 0) {
            return got < 0 ? got : copied;
        }
        if (!dos_handle_write(host->vm, &host->dos, to, piece, (uint32_t) got, &written, &error) ||
            written != (uint32_t) got) {
            return LZERROR_WRITE;
        }
        copied += got;
    }
}

/* LZCopy(hfSource, hfDest), and CopyLZFile, its twin: the copy has the source's date and time. */
cpu_next_t lz16_LZCopy(W16Host *host, GuestRegs *regs)
{
    uint16_t to = w16_arg16(host, regs, 0);
    uint16_t from = w16_arg16(host, regs, 2);
    LzFile *file = file_of(from);
    uint16_t source = file != NULL ? file->handle : from;
    int32_t copied = copy_all(host, file, from, to);
    uint16_t date = 0;
    uint16_t time = 0;
    uint16_t error = 0;

    if (copied >= 0 && dos_handle_time(host->vm, &host->dos, source, &date, &time)) {
        (void) host->dos.os->file_time(host->dos.os_context,
                                       dos_handle_host(host->vm, &host->dos, to), true, &date,
                                       &time, &error);
    }
    w16_set_dx_ax(regs, (uint32_t) copied);

    return CpuGoOn;
}

/* LZStart() and LZDone(), round a row of CopyLZFiles: there is nothing to keep between them. */
cpu_next_t lz16_LZStart(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, 1);

    return CpuGoOn;
}

cpu_next_t lz16_LZDone(W16Host *host, GuestRegs *regs)
{
    (void) host;
    (void) regs;

    return CpuGoOn;
}

/* GetExpandedName(lpszSource, lpszBuffer): the name the file had, where it is packed. */
cpu_next_t lz16_GetExpandedName(W16Host *host, GuestRegs *regs)
{
    uint32_t out = w16_arg32(host, regs, 0);
    const char *name = w16_name_at(host, w16_arg32(host, regs, 4));
    uint16_t handle = name != NULL ? w16_open_file(host, name, 0, 0) : HFILE_ERROR;
    char before[NAME_BYTES];
    uint8_t head[W16_LZ_HEADER];
    W16LzHeader header;
    uint32_t count = 0;
    uint16_t error = 0;
    int32_t answer = LZERROR_BADINHANDLE;

    if (handle != HFILE_ERROR) {
        bool read =
            dos_handle_read(host->vm, &host->dos, handle, head, sizeof(head), &count, &error);
        const char *told = name;

        if (w16_lz_header(head, read ? count : 0, &header) == W16LzPacked) {
            told = w16_lz_name_before(name, header.last, before, sizeof(before)) ? before : NULL;
        }
        (void) dos_close_handle(host->vm, &host->dos, handle);
        answer = told != NULL && cpu_write(host->vm, (uint16_t) (out >> 16), out & DOS_OFFSET_MASK,
                                           told, (uint32_t) lstrlenA(told) + 1U)
                     ? 1
                     : LZERROR_BADVALUE;
    }
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}
