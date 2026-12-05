/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1994 David W. Metcalfe (functions marked "From Wine")
 * Copyright 1996 Niels de Carpentier (functions marked "From Wine")
 * Copyright 1996 Albrecht Kleine (functions marked "From Wine")
 * Copyright 1996 Huw Davies (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

/*
 * Metafiles in memory (ADR-250). A metafile DC records what is drawn on it
 * as Windows lays a metafile out, in a block of its owner's Global memory: a
 * METAHEADER, then each record, its size in words, its function and its
 * parameters, the call's last argument first. The calls recorded are the
 * ones MFC30 records when Paint copies: the mapping mode, the window's and
 * viewport's origins and extents, PatBlt, BitBlt and StretchBlt, whose
 * source bitmap goes in whole as a 24-bit DIB, as Wine records one
 * (PROVISIONAL: Q100GDI). A recorded call answers TRUE and writes
 * nothing back, as a metafile DC keeps no state. Any other call on a
 * metafile DC, and a metafile on disk, are traps as ADR-026's are, until a
 * program needs them.
 */

#include "gdi32.h"

#include "bitmap.h"
#include "gdi32_internal.h"
#include "gdi32_registry.h"
#include "global_memory.h"
#include "gui_gateway.h"
#include "gui_gdi.h"
#include "libk.h"
#include "process.h"
#include "surface.h"
#include "syscall.h"
#include "user32_internal.h"
#include "user32_registry.h"

/* A METAHEADER: a metafile in memory, nine words long, of Windows 3.0's version. */
#define HEADER_SIZE 18U
#define HEADER_WORDS 9U
#define MEMORY_METAFILE 1U
#define DISK_METAFILE 2U
#define METAFILE_VERSION 0x0300U

/* A record's head: its size in words, a DWORD, then its function. */
#define RECORD_HEAD 6U
#define RECORD_MOST_PARAMETERS 11U

/* The DIB a blt records: a BITMAPINFOHEADER, then 24-bit rows from the bottom up. */
#define DIB_HEADER_SIZE 40U

/* A blt's record with no source bitmap, as MS-WMF lays one out: a reserved word inside. */
#define DIBBITBLT_BARE_WORDS 12U
#define DIBSTRETCHBLT_BARE_WORDS 14U

/* The parameters before a blt's DIB: its ROP's two words and six or eight more. */
#define DIBBITBLT_PARAMETERS 8U
#define DIBSTRETCHBLT_PARAMETERS 10U

#define BLOCK_GRANULE 256U
#define COPY_CHUNK 512U

/* USER32's calls are numbered from 0x1000 and GDI32's from 0x2000 (syscall.c). */
#define USER32_NAMESPACE 1U
#define GDI32_NAMESPACE 2U

/* Where a DIB record's bits go: StretchDIBits' rectangles. */
typedef struct Placed
{
    LONG x;
    LONG y;
    LONG width;
    LONG height;
    LONG source_x;
    LONG source_y;
    LONG source_width;
    LONG source_height;
} Placed;

static void put_u16(uint8_t *out, uint32_t offset, uint32_t value)
{
    out[offset] = (uint8_t) value;
    out[offset + 1U] = (uint8_t) (value >> 8);
}

static void put_u32(uint8_t *out, uint32_t offset, uint32_t value)
{
    put_u16(out, offset, value);
    put_u16(out, offset + 2U, value >> 16);
}

static uint32_t get_u16(const uint8_t *in, uint32_t offset)
{
    return (uint32_t) in[offset] | ((uint32_t) in[offset + 1U] << 8);
}

static uint32_t get_u32(const uint8_t *in, uint32_t offset)
{
    return get_u16(in, offset) | (get_u16(in, offset + 2U) << 16);
}

/* A record's parameter, as the signed word it is. */
static LONG parameter(const uint8_t *record, uint32_t index)
{
    return (LONG) (int16_t) (uint16_t) get_u16(record, RECORD_HEAD + 2U * index);
}

static GuiGdiObject *metafile_dc_of(const GuiCall *call, DWORD hdc)
{
    return gui_gdi_get_owned(&user32_desktop()->gdi, hdc, GuiGdiMetafileDc, call->context.pid);
}

static GuiGdiObject *metafile_of(const GuiCall *call, DWORD hmf)
{
    return gui_gdi_get_owned(&user32_desktop()->gdi, hmf, GuiGdiMetafile, call->context.pid);
}

/* Bytes put at @p offset into a block of the caller's Global memory. */
static bool write_at(GlobalMemory *global, uint32_t block, uint32_t offset, const void *bytes,
                     uint32_t count)
{
    uint32_t pointer = 0;
    bool locked = false;

    if (global_lock(global, block, &pointer) != GlobalOk || pointer == 0) {
        return false;
    }

    bool written = process_copy_out((void *) (uintptr_t) (pointer + offset), bytes, count);

    (void) global_unlock(global, block, &locked);

    return written;
}

/* Room after the records for @p more bytes, the block grown by half again at least. */
static bool reserve(GlobalMemory *global, const GuiGdiMetafileInfo *records, uint32_t more)
{
    uint32_t capacity = 0;
    uint32_t wanted = records->size + more;
    uint32_t handle = 0;

    if (wanted < more || global_size(global, records->block, &capacity) != GlobalOk) {
        return false;
    }
    if (wanted <= capacity) {
        return true;
    }

    uint32_t grown = capacity + capacity / 2U > wanted ? capacity + capacity / 2U : wanted;

    grown = (grown + BLOCK_GRANULE - 1U) / BLOCK_GRANULE * BLOCK_GRANULE;

    return global_realloc(global, records->block, grown, 0, &handle) == GlobalOk &&
           handle == records->block;
}

static bool write_header(GlobalMemory *global, const GuiGdiMetafileInfo *records)
{
    uint8_t header[HEADER_SIZE];

    memset(header, 0, sizeof(header));
    put_u16(header, 0, MEMORY_METAFILE);
    put_u16(header, 2, HEADER_WORDS);
    put_u16(header, 4, METAFILE_VERSION);
    put_u32(header, 6, records->size / 2U);
    /* mtNoObjects stays 0: nothing recorded here makes or selects an object. */
    put_u32(header, 12, records->largest);

    return write_at(global, records->block, 0, header, sizeof(header));
}

/* A record's head and its @p count parameters, laid out in @p out; its size in bytes. */
static uint32_t lay_out(uint8_t *out, uint32_t function, const uint32_t *parameters, uint32_t count,
                        uint32_t size)
{
    put_u32(out, 0, size / 2U);
    put_u16(out, 4, function);
    for (uint32_t index = 0; index < count; index++) {
        put_u16(out, RECORD_HEAD + 2U * index, parameters[index]);
    }

    return RECORD_HEAD + 2U * count;
}

static void grew(GuiGdiMetafileInfo *records, uint32_t size)
{
    records->size += size;
    if (size / 2U > records->largest) {
        records->largest = size / 2U;
    }
}

static bool append(GlobalMemory *global, GuiGdiMetafileInfo *records, uint32_t function,
                   const uint32_t *parameters, uint32_t count)
{
    uint8_t bytes[RECORD_HEAD + 2U * RECORD_MOST_PARAMETERS];
    uint32_t size = RECORD_HEAD + 2U * count;

    (void) lay_out(bytes, function, parameters, count, size);
    if (!reserve(global, records, size) ||
        !write_at(global, records->block, records->size, bytes, size)) {
        return false;
    }
    grew(records, size);

    return true;
}

/* One row of a surface as a DIB's 24-bit row, padded to its stride, at @p address. */
static bool put_row(const GfxSurface *surface, uint32_t y, uint32_t address, uint32_t stride)
{
    uint8_t chunk[COPY_CHUNK];
    uint32_t filled = 0;
    uint32_t done = 0;

    for (uint32_t x = 0; x < surface->width; x++) {
        GfxColor color = gfx_surface_read(surface, x, y);

        chunk[filled++] = (uint8_t) GFX_COLOR_BLUE(color);
        chunk[filled++] = (uint8_t) GFX_COLOR_GREEN(color);
        chunk[filled++] = (uint8_t) GFX_COLOR_RED(color);
        if (filled + 3U > COPY_CHUNK) {
            if (!process_copy_out((void *) (uintptr_t) (address + done), chunk, filled)) {
                return false;
            }
            done += filled;
            filled = 0;
        }
    }
    while (done + filled < stride) {
        chunk[filled++] = 0;
    }

    return filled == 0 || process_copy_out((void *) (uintptr_t) (address + done), chunk, filled);
}

/*
 * A blt's record with its source bitmap, all of it, as a 24-bit DIB: a DIB
 * section's as its program's bytes hold it now.
 */
static bool append_with_dib(GlobalMemory *global, GuiGdiMetafileInfo *records, uint32_t function,
                            const uint32_t *parameters, uint32_t count, DWORD bitmap)
{
    GfxSurface surface;

    user32_bitmap_pull(bitmap);
    if (!user32_bitmap_surface(bitmap, &surface)) {
        return false;
    }

    uint32_t stride = (surface.width * 3U + 3U) & ~3U;
    uint32_t image = stride * surface.height;
    uint32_t size = RECORD_HEAD + 2U * count + DIB_HEADER_SIZE + image;
    uint8_t bytes[RECORD_HEAD + 2U * RECORD_MOST_PARAMETERS + DIB_HEADER_SIZE];
    uint32_t pointer = 0;
    bool locked = false;

    memset(bytes, 0, sizeof(bytes));

    uint32_t head = lay_out(bytes, function, parameters, count, size);

    put_u32(bytes, head, DIB_HEADER_SIZE);
    put_u32(bytes, head + 4U, surface.width);
    put_u32(bytes, head + 8U, surface.height);
    put_u16(bytes, head + 12U, 1);
    put_u16(bytes, head + 14U, 24);
    put_u32(bytes, head + 20U, image);
    if (!reserve(global, records, size) ||
        global_lock(global, records->block, &pointer) != GlobalOk || pointer == 0) {
        return false;
    }

    uint32_t rows = pointer + records->size + head + DIB_HEADER_SIZE;
    bool written = process_copy_out((void *) (uintptr_t) (pointer + records->size), bytes,
                                    head + DIB_HEADER_SIZE);

    for (uint32_t row = 0; written && row < surface.height; row++) {
        written = put_row(&surface, surface.height - 1U - row, rows + row * stride, stride);
    }
    (void) global_unlock(global, records->block, &locked);
    if (written) {
        grew(records, size);
    }

    return written;
}

bool gdi32_metafile_record(DWORD hdc, uint32_t function, const uint32_t *parameters, uint32_t count,
                           BOOL *done_out)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiGdiObject *meta = metafile_dc_of(&call, hdc);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL) {
        *done_out = global != NULL && append(global, &meta->metafile, function, parameters, count)
                        ? TRUE
                        : FALSE;
    }

    gui_gateway_leave(&call);

    return meta != NULL;
}

/*
 * A blt whose ROP reads no source keeps no bitmap. One that does needs a
 * memory DC of the caller's as its source, its bitmap recorded whole and the
 * source rectangle in the source DC's own coordinates; a window's DC answers
 * FALSE, as it holds no bitmap (PROVISIONAL: Wine's answer).
 */
bool gdi32_metafile_blt(DWORD hdc, const Gdi32Blt *blt, BOOL *done_out)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiGdiObject *meta = metafile_dc_of(&call, hdc);
    GlobalMemory *global = process_global_memory();
    bool reads = gfx_rop3_uses_source((uint8_t) (blt->rop >> 16));
    const GuiDc *source = reads ? gui_dc_find(&user32_desktop()->dcs, blt->source) : NULL;
    uint32_t low = blt->rop & 0xFFFFU;
    uint32_t high = blt->rop >> 16;
    bool done = false;

    if (meta == NULL) {
        gui_gateway_leave(&call);
        return false;
    }
    if (global != NULL && !reads && blt->stretch) {
        const uint32_t parameters[] = {low,
                                       high,
                                       (uint32_t) blt->source_height,
                                       (uint32_t) blt->source_width,
                                       (uint32_t) blt->source_y,
                                       (uint32_t) blt->source_x,
                                       0,
                                       (uint32_t) blt->height,
                                       (uint32_t) blt->width,
                                       (uint32_t) blt->y,
                                       (uint32_t) blt->x};

        done = append(global, &meta->metafile, META_DIBSTRETCHBLT, parameters, 11);
    } else if (global != NULL && !reads) {
        const uint32_t parameters[] = {low,
                                       high,
                                       (uint32_t) blt->source_y,
                                       (uint32_t) blt->source_x,
                                       0,
                                       (uint32_t) blt->height,
                                       (uint32_t) blt->width,
                                       (uint32_t) blt->y,
                                       (uint32_t) blt->x};

        done = append(global, &meta->metafile, META_DIBBITBLT, parameters, 9);
    } else if (global != NULL && source != NULL && source->owner_tid == call.context.tid &&
               source->memory && blt->stretch) {
        const uint32_t parameters[] = {low,
                                       high,
                                       (uint32_t) blt->source_height,
                                       (uint32_t) blt->source_width,
                                       (uint32_t) blt->source_y,
                                       (uint32_t) blt->source_x,
                                       (uint32_t) blt->height,
                                       (uint32_t) blt->width,
                                       (uint32_t) blt->y,
                                       (uint32_t) blt->x};

        done = append_with_dib(global, &meta->metafile, META_DIBSTRETCHBLT, parameters,
                               DIBSTRETCHBLT_PARAMETERS, source->bitmap);
    } else if (global != NULL && source != NULL && source->owner_tid == call.context.tid &&
               source->memory) {
        const uint32_t parameters[] = {low,
                                       high,
                                       (uint32_t) blt->source_y,
                                       (uint32_t) blt->source_x,
                                       (uint32_t) blt->height,
                                       (uint32_t) blt->width,
                                       (uint32_t) blt->y,
                                       (uint32_t) blt->x};

        done = append_with_dib(global, &meta->metafile, META_DIBBITBLT, parameters,
                               DIBBITBLT_PARAMETERS, source->bitmap);
    }
    *done_out = done ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return true;
}

bool gdi32_metafile_delete_dc(DWORD hdc, BOOL *done_out)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGdiObject);

    const GuiGdiObject *meta = metafile_dc_of(&call, hdc);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL) {
        if (global != NULL) {
            (void) global_free(global, meta->metafile.block);
        }
        *done_out = gui_gdi_delete(&user32_desktop()->gdi, hdc, false, NULL, NULL) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return meta != NULL;
}

bool gdi32_metafile_kind(const GuiGdiObject *object)
{
    return object->kind == GuiGdiMetafileDc || object->kind == GuiGdiMetafile;
}

/* The call being served, by its export's name. */
static const char *serving(void)
{
    const TrapFrame *frame = syscall_frame();
    const char *name = NULL;

    if (frame != NULL && frame->eax / SYSCALL_NAMESPACE_SIZE == GDI32_NAMESPACE) {
        name = gdi32_registry_name(frame->eax % SYSCALL_NAMESPACE_SIZE);
    } else if (frame != NULL && frame->eax / SYSCALL_NAMESPACE_SIZE == USER32_NAMESPACE) {
        name = user32_registry_name(frame->eax % SYSCALL_NAMESPACE_SIZE);
    }

    return name != NULL ? name : "A call";
}

void gdi32_metafile_refuse(const GuiCall *call, DWORD hdc)
{
    static const char tail[] = " on a metafile DC";
    static char trap[64];
    const char *name = serving();
    uint32_t length = 0;

    if (metafile_dc_of(call, hdc) == NULL) {
        return;
    }
    while (name[length] != '\0' && length + sizeof(tail) < sizeof(trap)) {
        trap[length] = name[length];
        length++;
    }
    memcpy(trap + length, tail, sizeof(tail));
    process_unimplemented(trap);
}

DWORD WINAPI g32_CreateMetaFileA(const char *lpszFile)
{
    GuiCall call;
    GuiGdiMetafileInfo records = {0, HEADER_SIZE, 0};
    DWORD made = 0;

    if (lpszFile != NULL) {
        process_unimplemented("CreateMetaFileA to a file");
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    GlobalMemory *global = process_global_memory();

    if (global != NULL &&
        global_alloc(global, GLOBAL_FLAG_MOVEABLE, BLOCK_GRANULE, &records.block) == GlobalOk) {
        if (write_header(global, &records)) {
            made =
                gui_gdi_create_metafile(&user32_desktop()->gdi, call.context.pid, false, records);
        }
        if (made == 0) {
            (void) global_free(global, records.block);
        }
    }

    gui_gateway_leave(&call);

    return made;
}

/* The DC's records ended and made a metafile; the DC is gone (PROVISIONAL: the SDK's account). */
DWORD WINAPI g32_CloseMetaFile(DWORD hdc)
{
    GuiCall call;
    DWORD made = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiGdiObject *meta = metafile_dc_of(&call, hdc);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL && global != NULL) {
        GuiGdiMetafileInfo records = meta->metafile;

        if (append(global, &records, META_EOF, NULL, 0) && write_header(global, &records)) {
            made = gui_gdi_create_metafile(&user32_desktop()->gdi, call.context.pid, true, records);
        }
        if (made != 0) {
            (void) gui_gdi_delete(&user32_desktop()->gdi, hdc, false, NULL, NULL);
        }
    }

    gui_gateway_leave(&call);

    return made;
}

/* @p size bytes from one block of the caller's Global memory to another. */
static bool copy_block(GlobalMemory *global, uint32_t from, uint32_t to, uint32_t size)
{
    uint8_t chunk[COPY_CHUNK];
    uint32_t source = 0;
    uint32_t target = 0;
    bool locked = false;
    bool copied = global_lock(global, from, &source) == GlobalOk && source != 0 &&
                  global_lock(global, to, &target) == GlobalOk && target != 0;

    for (uint32_t offset = 0; copied && offset < size; offset += COPY_CHUNK) {
        uint32_t length = size - offset < COPY_CHUNK ? size - offset : COPY_CHUNK;

        copied = process_copy_in(chunk, (const void *) (uintptr_t) (source + offset), length) &&
                 process_copy_out((void *) (uintptr_t) (target + offset), chunk, length);
    }
    (void) global_unlock(global, from, &locked);
    (void) global_unlock(global, to, &locked);

    return copied;
}

DWORD WINAPI g32_CopyMetaFileA(DWORD hmfSrc, const char *lpszFile)
{
    GuiCall call;
    DWORD made = 0;

    if (lpszFile != NULL) {
        process_unimplemented("CopyMetaFileA to a file");
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    const GuiGdiObject *meta = metafile_of(&call, hmfSrc);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL && global != NULL) {
        GuiGdiMetafileInfo copy = meta->metafile;

        if (global_alloc(global, GLOBAL_FLAG_MOVEABLE, copy.size, &copy.block) == GlobalOk) {
            if (copy_block(global, meta->metafile.block, copy.block, copy.size)) {
                made =
                    gui_gdi_create_metafile(&user32_desktop()->gdi, call.context.pid, true, copy);
            }
            if (made == 0) {
                (void) global_free(global, copy.block);
            }
        }
    }

    gui_gateway_leave(&call);

    return made;
}

/* @p size bytes of a block of the caller's Global memory to where the program asks. */
static bool copy_from_block(GlobalMemory *global, uint32_t from, void *to, uint32_t size)
{
    uint8_t chunk[COPY_CHUNK];
    uint32_t source = 0;
    bool locked = false;
    bool copied = global_lock(global, from, &source) == GlobalOk && source != 0;

    for (uint32_t offset = 0; copied && offset < size; offset += COPY_CHUNK) {
        uint32_t length = size - offset < COPY_CHUNK ? size - offset : COPY_CHUNK;

        copied = process_copy_in(chunk, (const void *) (uintptr_t) (source + offset), length) &&
                 process_copy_out((uint8_t *) to + offset, chunk, length);
    }
    (void) global_unlock(global, from, &locked);

    return copied;
}

/* And the program's bytes into a block of its Global memory. */
static bool copy_to_block(GlobalMemory *global, const void *from, uint32_t to, uint32_t size)
{
    uint8_t chunk[COPY_CHUNK];
    uint32_t target = 0;
    bool locked = false;
    bool copied = global_lock(global, to, &target) == GlobalOk && target != 0;

    for (uint32_t offset = 0; copied && offset < size; offset += COPY_CHUNK) {
        uint32_t length = size - offset < COPY_CHUNK ? size - offset : COPY_CHUNK;

        copied = process_copy_in(chunk, (const uint8_t *) from + offset, length) &&
                 process_copy_out((void *) (uintptr_t) (target + offset), chunk, length);
    }
    (void) global_unlock(global, to, &locked);

    return copied;
}

/*
 * A metafile's bytes, its header and records, as Windows 95's GDI32 hands them
 * out (PROVISIONAL): their size for no buffer, 0 for a buffer too small,
 * otherwise the size once they are copied.
 */
DWORD WINAPI g32_GetMetaFileBitsEx(DWORD hmf, DWORD nSize, void *lpvData)
{
    GuiCall call;
    DWORD answer = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    const GuiGdiObject *meta = metafile_of(&call, hmf);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL && global != NULL) {
        uint32_t size = meta->metafile.size;

        if (lpvData == NULL) {
            answer = size;
        } else if (nSize >= size && copy_from_block(global, meta->metafile.block, lpvData, size)) {
            answer = size;
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * A metafile in memory made from the program's bytes: its header must be a
 * metafile's, nine words long, and say a size the bytes hold; the copy is
 * marked as in memory, whatever the header said (PROVISIONAL: Q100META).
 */
DWORD WINAPI g32_SetMetaFileBitsEx(DWORD nSize, const void *lpData)
{
    GuiCall call;
    uint8_t header[HEADER_SIZE];
    DWORD made = 0;

    if (nSize < HEADER_SIZE || !process_copy_in(header, lpData, sizeof(header))) {
        return 0;
    }

    uint32_t type = get_u16(header, 0);
    uint32_t size = get_u32(header, 6) * 2U;

    if ((type != MEMORY_METAFILE && type != DISK_METAFILE) || get_u16(header, 2) != HEADER_WORDS ||
        size < HEADER_SIZE || size > nSize) {
        return 0;
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    GlobalMemory *global = process_global_memory();
    GuiGdiMetafileInfo records = {0, size, get_u32(header, 12)};

    if (global != NULL &&
        global_alloc(global, GLOBAL_FLAG_MOVEABLE, size, &records.block) == GlobalOk) {
        put_u16(header, 0, MEMORY_METAFILE);
        if (copy_to_block(global, lpData, records.block, size) &&
            write_at(global, records.block, 0, header, 2)) {
            made = gui_gdi_create_metafile(&user32_desktop()->gdi, call.context.pid, true, records);
        }
        if (made == 0) {
            (void) global_free(global, records.block);
        }
    }

    gui_gateway_leave(&call);

    return made;
}

BOOL WINAPI g32_DeleteMetaFile(DWORD hmf)
{
    GuiCall call;
    BOOL deleted = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    const GuiGdiObject *meta = metafile_of(&call, hmf);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL) {
        if (global != NULL) {
            (void) global_free(global, meta->metafile.block);
        }
        deleted = gui_gdi_delete(&user32_desktop()->gdi, hmf, false, NULL, NULL) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return deleted;
}

/*
 * A DIB record's bits as StretchDIBits draws them. The record keeps the
 * source's y from its top, as the source DC had it; StretchDIBits counts a
 * bottom-up DIB's from its bottom.
 */
static BOOL play_dib(DWORD hdc, uint32_t info, const Placed *placed, DWORD rop)
{
    uint8_t header[DIB_HEADER_SIZE];

    if (!process_copy_in(header, (const void *) (uintptr_t) info, sizeof(header)) ||
        get_u32(header, 0) != DIB_HEADER_SIZE) {
        return FALSE;
    }

    int32_t height = (int32_t) get_u32(header, 8);
    uint32_t bits = get_u16(header, 14);
    uint32_t compression = get_u32(header, 16);
    uint32_t used = get_u32(header, 32);
    uint32_t table = bits <= 8U                    ? (used != 0 ? used : 1U << bits) * 4U
                     : compression == BI_BITFIELDS ? 12U
                                                   : 0U;
    LONG source_y =
        height > 0 ? height - placed->source_y - placed->source_height : placed->source_y;

    return g32_StretchDIBits(hdc, placed->x, placed->y, placed->width, placed->height,
                             placed->source_x, source_y, placed->source_width,
                             placed->source_height,
                             (const void *) (uintptr_t) (info + DIB_HEADER_SIZE + table),
                             (const void *) (uintptr_t) info, DIB_RGB_COLORS, rop) != 0
               ? TRUE
               : FALSE;
}

/* A DIB record's rectangles: a BitBlt's source is as large as its destination. */
static BOOL play_blt(DWORD hdc, uint32_t address, const uint8_t *record, bool stretch, DWORD rop)
{
    Placed placed;

    if (stretch) {
        placed = (Placed) {parameter(record, 9), parameter(record, 8), parameter(record, 7),
                           parameter(record, 6), parameter(record, 5), parameter(record, 4),
                           parameter(record, 3), parameter(record, 2)};
    } else {
        placed = (Placed) {parameter(record, 7), parameter(record, 6), parameter(record, 5),
                           parameter(record, 4), parameter(record, 3), parameter(record, 2),
                           parameter(record, 5), parameter(record, 4)};
    }

    return play_dib(hdc,
                    address + RECORD_HEAD +
                        2U * (stretch ? DIBSTRETCHBLT_PARAMETERS : DIBBITBLT_PARAMETERS),
                    &placed, rop);
}

/* The record at @p address played on @p hdc: FALSE for one not known here, or broken. */
static BOOL play(DWORD hdc, uint32_t address)
{
    uint8_t record[RECORD_HEAD + 2U * RECORD_MOST_PARAMETERS];

    memset(record, 0, sizeof(record));
    if (!process_copy_in(record, (const void *) (uintptr_t) address, RECORD_HEAD)) {
        return FALSE;
    }

    uint32_t words = get_u32(record, 0);
    uint32_t count = words > 3U ? words - 3U : 0;

    if (words < 3U) {
        return FALSE;
    }
    if (count > RECORD_MOST_PARAMETERS) {
        count = RECORD_MOST_PARAMETERS;
    }
    if (!process_copy_in(record + RECORD_HEAD, (const void *) (uintptr_t) (address + RECORD_HEAD),
                         2U * count)) {
        return FALSE;
    }

    DWORD rop = get_u16(record, RECORD_HEAD) | (get_u16(record, RECORD_HEAD + 2U) << 16);

    switch (get_u16(record, 4)) {
    case META_SETMAPMODE:
        return g32_SetMapMode(hdc, parameter(record, 0)) != 0 ? TRUE : FALSE;
    case META_SETWINDOWORG:
        return g32_SetWindowOrgEx(hdc, parameter(record, 1), parameter(record, 0), NULL);
    case META_SETWINDOWEXT:
        return g32_SetWindowExtEx(hdc, parameter(record, 1), parameter(record, 0), NULL);
    case META_SETVIEWPORTORG:
        return g32_SetViewportOrgEx(hdc, parameter(record, 1), parameter(record, 0), NULL);
    case META_SETVIEWPORTEXT:
        return g32_SetViewportExtEx(hdc, parameter(record, 1), parameter(record, 0), NULL);
    case META_PATBLT:
        return g32_PatBlt(hdc, parameter(record, 5), parameter(record, 4), parameter(record, 3),
                          parameter(record, 2), rop);
    case META_DIBBITBLT:
        if (words == DIBBITBLT_BARE_WORDS) {
            return g32_PatBlt(hdc, parameter(record, 8), parameter(record, 7), parameter(record, 6),
                              parameter(record, 5), rop);
        }
        return words > DIBBITBLT_BARE_WORDS ? play_blt(hdc, address, record, false, rop) : FALSE;
    case META_DIBSTRETCHBLT:
        if (words == DIBSTRETCHBLT_BARE_WORDS) {
            return g32_PatBlt(hdc, parameter(record, 10), parameter(record, 9),
                              parameter(record, 8), parameter(record, 7), rop);
        }
        return words > DIBSTRETCHBLT_BARE_WORDS ? play_blt(hdc, address, record, true, rop) : FALSE;
    default:
        return FALSE;
    }
}

/* The record's size in words at @p offset of a locked block; 0 for the end or a broken one. */
static uint32_t record_at(uint32_t pointer, uint32_t offset, uint32_t size)
{
    uint8_t head[RECORD_HEAD];

    if (offset + RECORD_HEAD > size ||
        !process_copy_in(head, (const void *) (uintptr_t) (pointer + offset), RECORD_HEAD)) {
        return 0;
    }

    uint32_t words = get_u32(head, 0);

    if (get_u16(head, 4) == META_EOF || words < 3U || words > (size - offset) / 2U) {
        return 0;
    }

    return words;
}

/*
 * Each record in turn, a record not known here passed over, as Wine plays
 * them (PROVISIONAL). The target may be any DC of the caller's, a metafile DC
 * included: it records what it keeps, and a blt's DIB, played through
 * StretchDIBits, ends the program there as any call it does not record.
 *
 * From Wine's PlayMetaFile (gdi32/metafile.c), changed December 2026.
 */
BOOL WINAPI g32_PlayMetaFile(DWORD hdc, DWORD hmf)
{
    GuiCall call;
    uint32_t pointer = 0;
    bool locked = false;

    gui_gateway_enter(&call, GuiOpDraw);

    const GuiGdiObject *meta = metafile_of(&call, hmf);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GlobalMemory *global = process_global_memory();
    bool target =
        (dc != NULL && dc->owner_tid == call.context.tid) || metafile_dc_of(&call, hdc) != NULL;
    GuiGdiMetafileInfo records = {0, 0, 0};

    if (meta == NULL || global == NULL || !target ||
        global_lock(global, meta->metafile.block, &pointer) != GlobalOk || pointer == 0) {
        gui_gateway_leave(&call);
        return FALSE;
    }
    records = meta->metafile;

    gui_gateway_leave(&call);

    uint32_t words;

    for (uint32_t offset = HEADER_SIZE; (words = record_at(pointer, offset, records.size)) != 0;
         offset += 2U * words) {
        (void) play(hdc, pointer + offset);
    }
    (void) global_unlock(global, records.block, &locked);

    return TRUE;
}

/*
 * The callback gets each record but the last, in the metafile's own memory,
 * with the handle table its objects would fill: none here. A 0 from it
 * stops the walk and answers FALSE; so does deleting the metafile inside it
 * (PROVISIONAL).
 */
BOOL WINAPI g32_EnumMetaFile(DWORD hdc, DWORD hmf, DWORD lpMetaFunc, LONG lParam)
{
    static const uint32_t no_objects[1];
    GuiCall call;
    uint32_t pointer = 0;
    bool locked = false;
    BOOL answer = TRUE;

    gui_gateway_enter(&call, GuiOpMetafile);

    const GuiGdiObject *meta = metafile_of(&call, hmf);
    GlobalMemory *global = process_global_memory();

    if (meta == NULL || global == NULL ||
        global_lock(global, meta->metafile.block, &pointer) != GlobalOk || pointer == 0) {
        gui_gateway_leave(&call);
        return FALSE;
    }

    GuiGdiMetafileInfo records = meta->metafile;
    bool kept = true;
    uint32_t words;

    for (uint32_t offset = HEADER_SIZE;
         kept && answer && (words = record_at(pointer, offset, records.size)) != 0;
         offset += 2U * words) {
        uint32_t arguments[5] = {hdc, 0, pointer + offset, 0, (uint32_t) lParam};
        uint32_t result = 0;

        if (!gui_gateway_call_procedure_with(&call, lpMetaFunc, arguments, 5, no_objects,
                                             sizeof(no_objects), 1, &result)) {
            process_abort("metafile enumeration depth");
        }
        meta = metafile_of(&call, hmf);
        kept = meta != NULL && meta->metafile.block == records.block;
        answer = result != 0 && kept ? TRUE : FALSE;
    }
    if (kept) {
        (void) global_unlock(global, records.block, &locked);
    }

    gui_gateway_leave(&call);

    return answer;
}

/* No record kept here makes or selects an object, so the table is never read. */
BOOL WINAPI g32_PlayMetaFileRecord(DWORD hdc, void *lpHandletable, const void *lpMetaRecord,
                                   DWORD nHandles)
{
    (void) lpHandletable;
    (void) nHandles;

    return play(hdc, (uint32_t) (uintptr_t) lpMetaRecord);
}
