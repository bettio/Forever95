/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GDI's metafiles for 16-bit code, over GDI32's. A 16-bit metafile is a block
 * of global memory, its header first and its records after, which programs
 * lock, read, save and hand to the clipboard; so what GDI32 made is copied
 * into such a block at once, and made again from it for each playing. The
 * records are the same bytes in both widths. One kept in a file has only its
 * header in the block, with the file's name after it (run.w16_meta,
 * gui.w16_temp).
 */

#include "w16_win32.h"

#include "dos_calls.h"

/* METAHEADER, 18 bytes: mtType, mtHeaderSize, mtVersion, mtSize (words), mtNoObjects... */
#define HEADER_SIZE 18U
#define HEADER_TYPE 0U
#define HEADER_WORDS 9U
#define TYPE_MEMORY 1U
#define TYPE_DISK 2U
/* A disk metafile's block: the header, a file handle, and an OFSTRUCT with its path last. The
 * order is ours, by the documented structures; Windows 95's block is as large. */
#define DISK_SIZE 164U
#define DISK_PATH 28U
#define PATH_SIZE (DISK_SIZE - DISK_PATH)

/* A METARECORD's head: its size in words, then its function. */
#define RECORD_HEAD 6U

static uint32_t word_in(const uint8_t *bytes)
{
    return bytes[0] | (uint32_t) bytes[1] << 8;
}

static uint32_t long_in(const uint8_t *bytes)
{
    return word_in(bytes) | word_in(bytes + 2) << 16;
}

/* A new block with a metafile of GDI32's in it, whose own is deleted; 0 when there is none. */
static uint16_t block_from(W16Host *host, HMETAFILE metafile)
{
    UINT size = metafile != NULL ? GetMetaFileBitsEx(metafile, 0, NULL) : 0U;
    uint16_t block =
        size != 0 ? w16_global_alloc(host->global, W16_GMEM_MOVEABLE | W16_GMEM_ZEROINIT, size)
                  : 0U;
    void *bytes =
        block != 0 ? cpu_host_at(host->vm, w16_global_selector(block), 0, size, true) : NULL;

    if (block != 0 && (bytes == NULL || GetMetaFileBitsEx(metafile, size, bytes) != size)) {
        (void) w16_global_free(host->global, block);
        block = 0;
    }
    if (metafile != NULL) {
        (void) DeleteMetaFile(metafile);
    }

    return block;
}

/* The bytes of the file at @p path as a metafile of GDI32's; NULL when they are none. */
static HMETAFILE from_file(const char *path)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD size = file != INVALID_HANDLE_VALUE ? GetFileSize(file, NULL) : 0U;
    void *bytes =
        size != 0 && size != INVALID_FILE_SIZE ? HeapAlloc(GetProcessHeap(), 0, size) : NULL;
    HMETAFILE made = NULL;
    DWORD got = 0;

    if (bytes != NULL && ReadFile(file, bytes, size, &got, NULL) && got == size) {
        made = SetMetaFileBitsEx(size, bytes);
    }
    if (bytes != NULL) {
        (void) HeapFree(GetProcessHeap(), 0, bytes);
    }
    if (file != INVALID_HANDLE_VALUE) {
        (void) CloseHandle(file);
    }

    return made;
}

/* The header of the 16-bit metafile @p block; NULL when it is none. What a disk one's file holds is
 * looked at when it is played. */
static const uint8_t *header_of(W16Host *host, uint16_t block)
{
    const uint8_t *header =
        w16_global_size(host->global, block) >= HEADER_SIZE
            ? cpu_host_at(host->vm, w16_global_selector(block), 0, HEADER_SIZE, false)
            : NULL;

    return header != NULL && (word_in(header) == TYPE_DISK || (word_in(header) == TYPE_MEMORY &&
                                                               word_in(header + 2) == HEADER_WORDS))
               ? header
               : NULL;
}

/* The 16-bit metafile @p block as one of GDI32's, for the caller to delete; NULL for none. */
static HMETAFILE metafile_from(W16Host *host, uint16_t block)
{
    const uint8_t *header = header_of(host, block);
    uint32_t size = w16_global_size(host->global, block);
    const void *bytes;
    uint32_t length = 0;

    if (header == NULL) {
        return NULL;
    }
    if (word_in(header + HEADER_TYPE) == TYPE_DISK) {
        const char *path = cpu_string_at(host->vm, w16_global_selector(block), DISK_PATH, &length);

        return path != NULL ? from_file(path) : NULL;
    }
    bytes = cpu_host_at(host->vm, w16_global_selector(block), 0, size, false);

    return bytes != NULL ? SetMetaFileBitsEx(size, bytes) : NULL;
}

/* A disk metafile's block for the file at @p path, which begins with @p header; 0 for no memory. */
static uint16_t disk_block(W16Host *host, const uint8_t *header, const char *path)
{
    uint8_t disk[DISK_SIZE] = {TYPE_DISK};
    uint32_t length = (uint32_t) lstrlenA(path);
    uint16_t made;

    if (length >= PATH_SIZE) {
        return 0;
    }
    for (uint32_t at = 1; at < HEADER_SIZE; at++) {
        disk[at] = header[at];
    }
    for (uint32_t at = 0; at <= length; at++) {
        disk[DISK_PATH + at] = (uint8_t) path[at];
    }
    made = w16_global_alloc(host->global, W16_GMEM_MOVEABLE, sizeof(disk));
    if (made != 0) {
        (void) cpu_write(host->vm, w16_global_selector(made), 0, disk, sizeof(disk));
    }

    return made;
}

/* The memory metafile @p block written to @p path, and a disk one's block in its stead. */
static uint16_t to_file(W16Host *host, uint16_t block, const char *path)
{
    const uint8_t *header = header_of(host, block);
    uint32_t size = header != NULL ? 2U * long_in(header + 6) : 0U;
    const void *bytes =
        header != NULL ? cpu_host_at(host->vm, w16_global_selector(block), 0, size, false) : NULL;
    HANDLE file;
    DWORD written = 0;
    bool kept;

    if (bytes == NULL) {
        return 0;
    }
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    kept = WriteFile(file, bytes, size, &written, NULL) && written == size;
    (void) CloseHandle(file);

    return kept ? disk_block(host, header, path) : 0U;
}

/* The full path of the file name at @p far, so that the metafile outlives a changed folder. */
static bool path_at(W16Host *host, uint32_t far, char *path)
{
    uint32_t length = 0;
    const char *name =
        cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length);

    return name != NULL && host->os->full_path(host->os_context, name, path, PATH_SIZE) != 0;
}

/* The DCs whose records are for a file, till they are closed. */
typedef struct DiskDc DiskDc;

struct DiskDc
{
    DiskDc *next;
    HDC hdc;
    char path[PATH_SIZE];
};

static DiskDc *disk_dcs;

/* CreateMetaFile(lpszFile): a DC that records, in memory whatever the name. */
cpu_next_t g16_CreateMetaFile(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    DiskDc *disk = NULL;
    HDC hdc;

    w16_set_ax(regs, 0);
    if (far != 0) {
        disk = HeapAlloc(GetProcessHeap(), 0, sizeof(*disk));
        if (disk == NULL || !path_at(host, far, disk->path)) {
            (void) (disk != NULL && HeapFree(GetProcessHeap(), 0, disk));
            return CpuGoOn;
        }
    }
    hdc = CreateMetaFileA(NULL);
    if (hdc == NULL) {
        (void) (disk != NULL && HeapFree(GetProcessHeap(), 0, disk));
        return CpuGoOn;
    }
    if (disk != NULL) {
        disk->hdc = hdc;
        disk->next = disk_dcs;
        disk_dcs = disk;
    }
    w16_set_ax(regs, w16_object16(host, W16HandleDc, (uint32_t) (uintptr_t) hdc));

    return CpuGoOn;
}

cpu_next_t g16_CloseMetaFile(W16Host *host, GuestRegs *regs)
{
    HDC hdc = w16_hdc_arg(host, regs, 0);
    HMETAFILE metafile = CloseMetaFile(hdc);
    uint16_t block = block_from(host, metafile);
    DiskDc **link = &disk_dcs;

    while (metafile != NULL && *link != NULL && (*link)->hdc != hdc) {
        link = &(*link)->next;
    }
    if (metafile != NULL && *link != NULL) {
        DiskDc *disk = *link;
        uint16_t memory = block;

        block = to_file(host, memory, disk->path);
        (void) w16_global_free(host->global, memory);
        *link = disk->next;
        (void) HeapFree(GetProcessHeap(), 0, disk);
    }
    w16_set_ax(regs, block);

    return CpuGoOn;
}

/* CopyMetaFile(hmfSrc, lpszFile): another block, or a file and its block. */
cpu_next_t g16_CopyMetaFile(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint16_t block = block_from(host, metafile_from(host, w16_arg16(host, regs, 4)));
    char path[PATH_SIZE];

    if (block != 0 && far != 0) {
        uint16_t memory = block;

        block = path_at(host, far, path) ? to_file(host, memory, path) : 0U;
        (void) w16_global_free(host->global, memory);
    }
    w16_set_ax(regs, block);

    return CpuGoOn;
}

/* GetMetaFile(lpszFile): the block of a metafile that lies in a file, or of a file that is none.
 * PROVISIONAL: where there is no such file, Windows 95 says so in a box before it answers 0. */
cpu_next_t g16_GetMetaFile(W16Host *host, GuestRegs *regs)
{
    char path[PATH_SIZE];
    uint8_t header[HEADER_SIZE];
    HANDLE file = path_at(host, w16_arg32(host, regs, 0), path)
                      ? CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL, NULL)
                      : INVALID_HANDLE_VALUE;
    DWORD got = 0;
    bool read = file != INVALID_HANDLE_VALUE &&
                ReadFile(file, header, sizeof(header), &got, NULL) && got == sizeof(header);

    if (file != INVALID_HANDLE_VALUE) {
        (void) CloseHandle(file);
    }
    w16_set_ax(regs, read ? disk_block(host, header, path) : 0U);

    return CpuGoOn;
}

cpu_next_t g16_DeleteMetaFile(W16Host *host, GuestRegs *regs)
{
    uint16_t block = w16_arg16(host, regs, 0);

    w16_set_ax(regs, header_of(host, block) != NULL && w16_global_free(host->global, block) == 0
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/* A metafile and its bits are the same block. */
static cpu_next_t same_block(W16Host *host, GuestRegs *regs)
{
    uint16_t block = w16_arg16(host, regs, 0);

    w16_set_ax(regs, header_of(host, block) != NULL ? block : 0U);

    return CpuGoOn;
}

cpu_next_t g16_GetMetaFileBits(W16Host *host, GuestRegs *regs)
{
    return same_block(host, regs);
}

cpu_next_t g16_SetMetaFileBits(W16Host *host, GuestRegs *regs)
{
    return same_block(host, regs);
}

/* The block given to GDI for good, which it is anyway here: it goes with DeleteMetaFile. */
cpu_next_t g16_SetMetaFileBitsBetter(W16Host *host, GuestRegs *regs)
{
    return same_block(host, regs);
}

cpu_next_t g16_PlayMetaFile(W16Host *host, GuestRegs *regs)
{
    HMETAFILE metafile = metafile_from(host, w16_arg16(host, regs, 0));
    BOOL played = metafile != NULL && PlayMetaFile(w16_hdc_arg(host, regs, 2), metafile);

    if (metafile != NULL) {
        (void) DeleteMetaFile(metafile);
    }
    w16_set_ax(regs, played ? 1U : 0U);

    return CpuGoOn;
}

/* A walk over a metafile's records, and the 16-bit memory each is shown in. */
typedef struct
{
    W16Callback callback;
    uint16_t table;
    uint16_t record;
} RecordWalk;

/* The object table's handles, words in 16-bit code's and longs in GDI32's. */
static bool table_out(Vm *vm, uint16_t selector, uint32_t offset, const HGDIOBJ *objects,
                      uint32_t count)
{
    bool written = true;

    for (uint32_t at = 0; written && at < count; at++) {
        written = cpu_write16(vm, selector, offset + 2U * at, (uint16_t) (uintptr_t) objects[at]);
    }

    return written;
}

static bool table_in(Vm *vm, uint16_t selector, uint32_t offset, HGDIOBJ *objects, uint32_t count)
{
    bool read = true;

    for (uint32_t at = 0; read && at < count; at++) {
        uint16_t object = 0;

        read = cpu_read16(vm, selector, offset + 2U * at, &object);
        objects[at] = (HGDIOBJ) (uintptr_t) object;
    }

    return read;
}

static int WINAPI each_record(HDC hdc, HANDLETABLE *table, METARECORD *record, int objects,
                              LPARAM data)
{
    const RecordWalk *walk = (const RecordWalk *) data;
    W16Host *host = walk->callback.host;
    uint32_t count = objects > 0 ? (uint32_t) objects : 0U;
    uint32_t size = 2U * record->rdSize;
    uint16_t table16 = w16_global_selector(walk->table);
    uint16_t record16;
    uint16_t words[8];
    uint32_t answer;

    if (w16_global_size(host->global, walk->record) < size &&
        w16_global_realloc(host->global, walk->record, size, W16_GMEM_MOVEABLE) != walk->record) {
        return 0;
    }
    record16 = w16_global_selector(walk->record);
    if (!table_out(host->vm, table16, 0, table->objectHandle, count) ||
        !cpu_write(host->vm, record16, 0, record, size)) {
        return 0;
    }
    words[0] = w16_object16(host, W16HandleDc, (uint32_t) (uintptr_t) hdc);
    words[1] = table16;
    words[2] = 0;
    words[3] = record16;
    words[4] = 0;
    words[5] = (uint16_t) count;
    words[6] = (uint16_t) (walk->callback.data >> 16);
    words[7] = (uint16_t) walk->callback.data;
    answer = w16_call_back(&walk->callback, words, 8);
    (void) table_in(host->vm, table16, 0, table->objectHandle, count);

    return (uint16_t) answer;
}

/* EnumMetaFile(hdc, hmf, lpMetaFunc, lParam): each record but the last, till one is answered 0. */
cpu_next_t g16_EnumMetaFile(W16Host *host, GuestRegs *regs)
{
    uint16_t block = w16_arg16(host, regs, 8);
    HMETAFILE metafile = metafile_from(host, block);
    const uint8_t *header = header_of(host, block);
    RecordWalk walk = {w16_callback(host, regs, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0)),
                       0, 0};
    BOOL walked = FALSE;

    if (metafile != NULL && header != NULL) {
        uint32_t objects = word_in(header + 10);

        walk.table = w16_global_alloc(host->global, W16_GMEM_MOVEABLE | W16_GMEM_ZEROINIT,
                                      2U * (objects != 0 ? objects : 1U));
        walk.record = w16_global_alloc(host->global, W16_GMEM_MOVEABLE, RECORD_HEAD);
        if (walk.table != 0 && walk.record != 0) {
            walked =
                EnumMetaFile(w16_hdc_arg(host, regs, 10), metafile, each_record, (LPARAM) &walk);
        }
        if (walk.table != 0) {
            (void) w16_global_free(host->global, walk.table);
        }
        if (walk.record != 0) {
            (void) w16_global_free(host->global, walk.record);
        }
    }
    if (metafile != NULL) {
        (void) DeleteMetaFile(metafile);
    }
    w16_set_ax(regs, walked ? 1U : 0U);

    return CpuGoOn;
}

/* PlayMetaFileRecord(hdc, lpHandletable, lpMetaRecord, nHandles); it answers nothing. */
cpu_next_t g16_PlayMetaFileRecord(W16Host *host, GuestRegs *regs)
{
    uint32_t count = w16_arg16(host, regs, 0);
    uint32_t record_far = w16_arg32(host, regs, 2);
    uint32_t table_far = w16_arg32(host, regs, 6);
    uint16_t record_selector = (uint16_t) (record_far >> 16);
    uint16_t table_selector = (uint16_t) (table_far >> 16);
    uint32_t record_offset = record_far & DOS_OFFSET_MASK;
    const uint8_t *head = cpu_host_at(host->vm, record_selector, record_offset, RECORD_HEAD, false);
    uint32_t words = head != NULL ? long_in(head) : 0U;
    METARECORD *record =
        words != 0 && words <= UINT32_MAX / 2U
            ? cpu_host_at(host->vm, record_selector, record_offset, 2U * words, false)
            : NULL;
    HANDLETABLE *table =
        HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (count + 1U) * (DWORD) sizeof(HGDIOBJ));

    if (record != NULL && table != NULL &&
        table_in(host->vm, table_selector, table_far & DOS_OFFSET_MASK, table->objectHandle,
                 count)) {
        (void) PlayMetaFileRecord(w16_hdc_arg(host, regs, 10), table, record, count);
        (void) table_out(host->vm, table_selector, table_far & DOS_OFFSET_MASK, table->objectHandle,
                         count);
    }
    if (table != NULL) {
        (void) HeapFree(GetProcessHeap(), 0, table);
    }

    return CpuGoOn;
}
