/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1993 David W. Metcalfe (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "user32.h"

#include "address_space.h"
#include "gdi32.h"
#include "gdi32_internal.h"
#include "gui_frame.h"
#include "gui_gateway.h"
#include "gui_icon.h"
#include "gui_metrics.h"
#include "gui_paint.h"
#include "icon.h"
#include "libk.h"
#include "load_set.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "thread.h"
#include "user32_internal.h"
#include "user_access.h"

/*
 * Icons and cursors (ADR-149). Each object's picture, an AND mask and an XOR
 * image (gfx_icon_layout's), lives in physical memory, one range per object
 * slot, taken from its owner's allocator as a bitmap's pixels are. The
 * system's own pictures are the kernel's constant tables. Every rule here is
 * Windows 95's as Q37ICON measured it.
 */

#define IMAGE_BITMAP 0U
#define IMAGE_ICON 1U
#define IMAGE_CURSOR 2U

#define LR_MONOCHROME 0x0001U
#define LR_COPYRETURNORG 0x0004U
#define LR_COPYDELETEORG 0x0008U
#define LR_LOADFROMFILE 0x0010U
#define LR_LOADTRANSPARENT 0x0020U
#define LR_DEFAULTSIZE 0x0040U
#define LR_LOADMAP3DCOLORS 0x1000U
#define LR_CREATEDIBSECTION 0x2000U
#define LR_COPYFROMRESOURCE 0x4000U
#define LR_SHARED 0x8000U

#define GROUP_HEADER_BYTES 6U
#define GROUP_ENTRY_BYTES 14U
#define GROUP_ENTRIES_MAX 32U
#define CURSOR_HOT_BYTES 4U
#define DIB_HEADER_BYTES 16U

#define MONO_WHITE GFX_RGB(0xFF, 0xFF, 0xFF)
#define MONO_BLACK GFX_RGB(0x00, 0x00, 0x00)

typedef struct IconPixels
{
    bool held;
    PhysAllocator *allocator;
    PhysRange range;
    GfxIconImage image;
} IconPixels;

/* One per icon slot, taken at boot with the desktop's tables. */
/* A picture made by laying one over another is at least the 16 colours of both. */
#define OVERLAID_BITS 4U

static IconPixels *stores;

bool user32_icon_stores_boot(PhysAllocator *allocator)
{
    stores = user32_take_zeroed(allocator, GUI_ICON_CAPACITY * sizeof(*stores));

    return stores != NULL;
}

static GuiIcons *icons(void)
{
    return &user32_desktop()->icons;
}

/* A new object of the caller's, its picture laid out clear at a shape, or NULL. */
static GuiIcon *icon_make(uint32_t pid, uint32_t width, uint32_t height, bool mono,
                          GfxIconImage **image_out)
{
    VmSpace *space = process_space();
    uint32_t slot;

    if (space == NULL || width == 0 || height == 0 || width > GFX_ICON_SIDE_MAX ||
        height > GFX_ICON_SIDE_MAX) {
        return NULL;
    }

    GuiIcon *icon = gui_icon_create(icons(), pid, &slot);

    if (icon == NULL) {
        return NULL;
    }

    IconPixels *store = &stores[slot];

    if (phys_allocate_aligned_range(space->allocator, gfx_icon_bytes(width, height, mono),
                                    PHYS_FRAME_SIZE, &store->range) != PhysOk) {
        gui_icon_free(icons(), icon->handle);
        return NULL;
    }
    store->held = true;
    store->allocator = space->allocator;
    gfx_icon_layout(&store->image, width, height, mono, phys_to_virt(store->range.base));
    *image_out = &store->image;

    return icon;
}

static void icon_released(uint32_t slot, void *context)
{
    IconPixels *store = &stores[slot];

    (void) context;
    if (store->held) {
        user32_cursor_image_going(&store->image);
        phys_release_range(store->allocator, store->range);
    }
    memset(store, 0, sizeof(*store));
}

static void icon_destroy(uint32_t handle)
{
    uint32_t slot;

    if (gui_icon_find(icons(), handle, &slot) != NULL) {
        icon_released(slot, NULL);
        gui_icon_free(icons(), handle);
    }
}

void user32_icons_release(uint32_t pid)
{
    gui_icons_release_owner(icons(), pid, icon_released, NULL);
}

const GfxIconImage *user32_icon_image(uint32_t handle)
{
    bool cursor;
    uint32_t index;
    uint32_t slot;

    if (gui_icon_system_index(handle, &cursor, &index)) {
        return cursor ? gfx_cursor_system((gfx_cursor_id_t) index)
                      : gfx_icon_system((gfx_icon_id_t) index, 32);
    }
    if (gui_icon_find(icons(), handle, &slot) == NULL || !stores[slot].held) {
        return NULL;
    }

    return &stores[slot].image;
}

/* Whether a handle is a cursor's, the system's or a program's. */
static bool is_cursor(uint32_t handle)
{
    bool cursor;
    uint32_t index;
    const GuiIcon *icon = gui_icon_find(icons(), handle, NULL);

    if (gui_icon_system_index(handle, &cursor, &index)) {
        return cursor;
    }

    return icon != NULL && icon->cursor;
}

/*
 * Bytes of an image's resources, read through its resource source: a
 * program's memory through its own addresses (ADR-065), or a file's bytes.
 */
typedef struct SourceBytes
{
    const PeResourceSource *source;
    uint32_t rva;
    uint32_t size;
} SourceBytes;

static bool source_read(void *context, uint32_t offset, void *out, uint32_t size)
{
    const SourceBytes *bytes = context;

    if (offset > bytes->size || size > bytes->size - offset) {
        return false;
    }

    return bytes->source->read(bytes->source->context, bytes->rva + offset, out, size);
}

/* A copy of @p from at another size or depth, made the caller's, or NULL. */
static GuiIcon *icon_resized(uint32_t pid, const GfxIconImage *from, uint32_t width,
                             uint32_t height, bool mono, bool cursor)
{
    GfxIconImage *to;
    GuiIcon *icon = icon_make(pid, width, height, mono, &to);

    if (icon != NULL) {
        gfx_icon_resize(from, to, cursor);
        icon->cursor = cursor;
    }

    return icon;
}

/* What a load asks for: the size, 0 for the picture's own, and whether monochrome. */
typedef struct IconRequest
{
    bool cursor;
    uint32_t width;
    uint32_t height;
    bool mono;
} IconRequest;

/*
 * A picture from its DIB, the caller's: decoded at its own shape, a cursor's
 * hot spot set, then resized when the size or depth asked for is not its
 * own; or NULL.
 */
static GuiIcon *icon_from_dib(uint32_t pid, gfx_icon_read_t read, void *dib, uint32_t size,
                              const uint8_t hot[CURSOR_HOT_BYTES], const IconRequest *request)
{
    uint32_t width;
    uint32_t height;
    uint32_t bits;

    if (gfx_icon_dib_shape(read, dib, size, &width, &height, &bits) != GfxIconOk) {
        return NULL;
    }

    uint32_t want_width = request->width != 0 ? request->width : width;
    uint32_t want_height = request->height != 0 ? request->height : height;
    bool mono = bits == 1U;
    GfxIconImage *natural;
    GuiIcon *icon = icon_make(pid, width, height, mono, &natural);

    if (icon == NULL) {
        return NULL;
    }
    icon->cursor = request->cursor;
    if (gfx_icon_dib_decode(read, dib, size, natural) != GfxIconOk) {
        icon_destroy(icon->handle);
        return NULL;
    }
    if (request->cursor) {
        natural->hot_x = hot[0] | (hot[1] << 8);
        natural->hot_y = hot[2] | (hot[3] << 8);
    }
    if (want_width == width && want_height == height && (!request->mono || mono)) {
        return icon;
    }

    GuiIcon *resized =
        icon_resized(pid, natural, want_width, want_height, mono || request->mono, request->cursor);

    icon_destroy(icon->handle);

    return resized;
}

/*
 * The picture a group resource holds for a request, as LoadImageA makes it
 * (gfx_icon_choose's choice, decoded, resized when the size asked for is
 * not the picture's), or NULL.
 */
static GuiIcon *icon_from_source(uint32_t pid, const PeResourceSource *source, uint32_t group_rva,
                                 const IconRequest *request)
{
    SourceBytes directory = {source, group_rva, GROUP_HEADER_BYTES};
    uint8_t header[GROUP_HEADER_BYTES];
    GfxIconEntry entries[GROUP_ENTRIES_MAX];
    uint16_t ids[GROUP_ENTRIES_MAX];

    if (!source_read(&directory, 0, header, sizeof(header))) {
        return NULL;
    }

    uint32_t count = (uint32_t) (header[4] | (header[5] << 8));

    if (count == 0 || count > GROUP_ENTRIES_MAX) {
        return NULL;
    }
    directory.size = GROUP_HEADER_BYTES + GROUP_ENTRY_BYTES * count;
    for (uint32_t index = 0; index < count; index++) {
        uint8_t entry[GROUP_ENTRY_BYTES];

        if (!source_read(&directory, GROUP_HEADER_BYTES + GROUP_ENTRY_BYTES * index, entry,
                         sizeof(entry))) {
            return NULL;
        }
        if (request->cursor) {
            /* A cursor's entry gives the height of its XOR image and mask together. */
            entries[index].width = (uint32_t) (entry[0] | (entry[1] << 8));
            entries[index].height = (uint32_t) (entry[2] | (entry[3] << 8)) / 2U;
        } else {
            entries[index].width = entry[0] != 0 ? entry[0] : 256U;
            entries[index].height = entry[1] != 0 ? entry[1] : 256U;
        }
        entries[index].bits = (uint32_t) (entry[6] | (entry[7] << 8));
        entries[index].colors = request->cursor ? 0U : entry[2];
        ids[index] = (uint16_t) (entry[12] | (entry[13] << 8));
    }

    uint32_t chosen = gfx_icon_choose(entries, count, request->width, request->height,
                                      request->mono ? 1U : SCREEN_BITS_PER_PIXEL);
    PeResourceData picture;
    PeResourceName picture_type =
        pe_resource_id(request->cursor ? PE_RESOURCE_CURSOR : PE_RESOURCE_ICON);
    PeResourceName picture_name = pe_resource_id(ids[chosen]);

    if (chosen >= count ||
        pe_resource_find(source, &picture_type, &picture_name, &picture) != PeResourceFound) {
        return NULL;
    }

    SourceBytes dib = {source, picture.rva, picture.size};
    uint8_t hot[CURSOR_HOT_BYTES] = {0, 0, 0, 0};

    if (request->cursor) {
        if (!source_read(&dib, 0, hot, sizeof(hot))) {
            return NULL;
        }
        dib.rva += CURSOR_HOT_BYTES;
        dib.size -= CURSOR_HOT_BYTES;
    }

    return icon_from_dib(pid, source_read, &dib, dib.size, hot, request);
}

/* The picture a group of a loaded module holds for a request, or NULL. */
static GuiIcon *icon_from_group(uint32_t pid, uint32_t instance, uint32_t group_rva,
                                const IconRequest *request)
{
    PeResourceSource source;

    if (!user32_resources(instance, &source)) {
        return NULL;
    }

    return icon_from_source(pid, &source, group_rva, request);
}

/* A system picture at a size: its own when it has one that size, else resized. */
static GuiIcon *icon_from_system(uint32_t pid, uint32_t handle, const IconRequest *request)
{
    bool cursor;
    uint32_t index;

    if (!gui_icon_system_index(handle, &cursor, &index)) {
        return NULL;
    }

    const GfxIconImage *exact = cursor || request->width != request->height
                                    ? NULL
                                    : gfx_icon_system((gfx_icon_id_t) index, request->width);
    const GfxIconImage *from = exact != NULL ? exact : user32_icon_image(handle);

    return icon_resized(pid, from, request->width, request->height, from->mono || request->mono,
                        cursor);
}

/* The size LR_DEFAULTSIZE stands for: SM_CXICON's, or SM_CXCURSOR's. */
static void default_size(IconRequest *request, uint32_t flags)
{
    if ((flags & LR_DEFAULTSIZE) == 0) {
        return;
    }
    if (request->width == 0) {
        request->width = (uint32_t) gui_metric(request->cursor ? GUI_SM_CXCURSOR : GUI_SM_CXICON);
    }
    if (request->height == 0) {
        request->height = (uint32_t) gui_metric(request->cursor ? GUI_SM_CYCURSOR : GUI_SM_CYICON);
    }
}

/*
 * LoadImageA's icons and cursors. With no module, the system's: its own
 * handle at the size it has, a copy of the caller's at any other. A shared
 * load answers the object the same load made before (Q37ICON shared).
 */
static uint32_t load_icon_named(const GuiCall *call, uint32_t instance, const PeResourceName *name,
                                const IconRequest *asked, uint32_t flags, bool *created_out)
{
    IconRequest request = *asked;
    uint32_t pid = call->context.pid;
    GuiIcon key;
    GuiIcon *icon;

    *created_out = false;
    default_size(&request, flags);
    memset(&key, 0, sizeof(key));
    key.cursor = request.cursor;
    key.instance = instance;
    key.width = request.width;
    key.height = request.height;
    key.mono = request.mono;

    if (instance == 0) {
        uint32_t id = name->id;
        uint32_t system =
            !name->by_id ? 0 : (request.cursor ? gui_cursor_system(id) : gui_icon_system(id));
        const GfxIconImage *image = user32_icon_image(system);

        if (system == 0 || image == NULL) {
            return 0;
        }
        if ((request.width == 0 || request.width == image->width) &&
            (request.height == 0 || request.height == image->height) && !request.mono) {
            return system;
        }
        if (request.width == 0) {
            request.width = image->width;
        }
        if (request.height == 0) {
            request.height = image->height;
        }
        key.resource = id;
        if ((flags & LR_SHARED) != 0 && gui_icon_find_shared(icons(), pid, &key) != NULL) {
            return gui_icon_find_shared(icons(), pid, &key)->handle;
        }
        icon = icon_from_system(pid, system, &request);
    } else {
        PeResourceData group;

        if (!user32_resource_find_named(
                instance, request.cursor ? PE_RESOURCE_GROUP_CURSOR : PE_RESOURCE_GROUP_ICON, name,
                &group)) {
            return 0;
        }
        key.resource = group.rva;
        if ((flags & LR_SHARED) != 0) {
            const GuiIcon *shared = gui_icon_find_shared(icons(), pid, &key);

            if (shared != NULL) {
                return shared->handle;
            }
        }
        icon = icon_from_group(pid, instance, group.rva, &request);
    }
    if (icon == NULL) {
        return 0;
    }

    icon->shared = (flags & LR_SHARED) != 0;
    icon->instance = key.instance;
    icon->resource = key.resource;
    icon->width = key.width;
    icon->height = key.height;
    icon->mono = key.mono;
    *created_out = true;

    return icon->handle;
}

/*
 * An icon group of an image read as a file, not loaded, as ExtractIconA
 * takes one (ADR-189): its picture at @p size, square, the caller's. It is
 * no module's, so a copy is never made again from its resource.
 */
uint32_t user32_icon_from_file(const GuiCall *call, const PeResourceSource *source,
                               const PeResourceName *group, uint32_t size)
{
    PeResourceName type = pe_resource_id(PE_RESOURCE_GROUP_ICON);
    PeResourceData data;
    IconRequest request = {false, size, size, false};

    if (pe_resource_find(source, &type, group, &data) != PeResourceFound) {
        return 0;
    }

    GuiIcon *icon = icon_from_source(call->context.pid, source, data.rva, &request);

    if (icon == NULL) {
        return 0;
    }
    icon->width = size;
    icon->height = size;

    return icon->handle;
}

/*
 * One of the system's own pictures, the shell's among them, as an icon of
 * the caller's at @p size, which it destroys as any other (SHGetFileInfoA).
 */
uint32_t user32_icon_from_system_picture(const GuiCall *call, uint32_t picture, uint32_t size)
{
    if (picture >= GfxIconCount) {
        return 0;
    }

    const GfxIconImage *from = gfx_icon_system((gfx_icon_id_t) picture, size);

    if (from == NULL) {
        return 0;
    }

    GuiIcon *icon = icon_resized(call->context.pid, from, size, size, from->mono, false);

    if (icon == NULL) {
        return 0;
    }
    icon->width = size;
    icon->height = size;

    return icon->handle;
}

/*
 * A copy of @p base with system picture @p picture laid over it, in colour,
 * @p base given back (SHGetFileInfoA's shortcuts, Q85SHL2); @p base itself
 * when either cannot be had.
 */
uint32_t user32_icon_overlaid(const GuiCall *call, uint32_t base, uint32_t picture)
{
    const GfxIconImage *under = user32_icon_image(base);
    const GfxIconImage *over = under != NULL && picture < GfxIconCount
                                   ? gfx_icon_system((gfx_icon_id_t) picture, under->width)
                                   : NULL;
    GfxIconImage *to;

    if (over == NULL) {
        return base;
    }

    GuiIcon *icon = icon_make(call->context.pid, under->width, under->height, false, &to);

    if (icon == NULL) {
        return base;
    }
    gfx_icon_resize(under, to, false);
    gfx_icon_overlay(to, over);
    to->bits = under->bits > OVERLAID_BITS ? under->bits : OVERLAID_BITS;
    icon->width = under->width;
    icon->height = under->height;
    icon_destroy(base);

    return icon->handle;
}

/* The same, for a name a program passed: a system one only by number. */
static uint32_t load_icon(const GuiCall *call, uint32_t instance, const char *name,
                          const IconRequest *asked, uint32_t flags, bool *created_out)
{
    uint32_t id = (uint32_t) (uintptr_t) name;
    PeResourceName resource = pe_resource_id((uint16_t) id);

    *created_out = false;
    if (instance == 0 ? (id & 0xFFFF0000U) != 0 : !user32_resource_name(name, &resource)) {
        return 0;
    }

    return load_icon_named(call, instance, &resource, asked, flags, created_out);
}

/*
 * A bitmap resource as LoadImageA makes one: LoadBitmapA's, then with
 * LR_LOADMAP3DCOLORS the three greys of a DIB with a colour table made the
 * scheme's shadow, face and light, and with LR_LOADTRANSPARENT the colour of
 * its first pixel made the window's colour, or the face's with both (Q37ICON
 * lg_3d, lg_tr, lg_both: at the default scheme the greys stay as they were).
 * A colour is mapped wherever it is, not only where its index is
 * (PROVISIONAL: they differ only when two entries share a colour). With
 * LR_CREATEDIBSECTION it is a DIB section of the resource's own depth.
 */
static uint32_t load_bitmap_named(const GuiCall *call, uint32_t instance,
                                  const PeResourceName *name, uint32_t flags)
{
    PeResourceData data;
    uint8_t header[DIB_HEADER_BYTES];

    if (instance == 0) {
        return name->by_id ? user32_system_bitmap(call->context.pid, name->id) : 0;
    }
    if (!user32_resource_find_named(instance, PE_RESOURCE_BITMAP, name, &data)) {
        return 0;
    }

    const void *packed = (const void *) (uintptr_t) (instance + data.rva);

    /* Its colours are not mapped then (PROVISIONAL). */
    if ((flags & LR_CREATEDIBSECTION) != 0) {
        return gdi32_section_from_dib(call->context.pid, packed, NULL);
    }

    uint32_t bitmap = gdi32_bitmap_from_packed(call->context.pid, packed);
    GfxSurface surface;

    if (bitmap == 0 || (flags & (LR_LOADMAP3DCOLORS | LR_LOADTRANSPARENT)) == 0 ||
        !process_copy_in(header, packed, sizeof(header)) || header[14] > 8U ||
        !user32_bitmap_surface(bitmap, &surface)) {
        return bitmap;
    }

    int32_t dib_height = (int32_t) ((uint32_t) header[8] | ((uint32_t) header[9] << 8) |
                                    ((uint32_t) header[10] << 16) | ((uint32_t) header[11] << 24));
    uint32_t first_row = dib_height < 0 ? 0U : surface.height - 1U;
    GfxColor transparent = gfx_surface_read(&surface, 0, first_row);
    bool three_d = (flags & LR_LOADMAP3DCOLORS) != 0;

    for (uint32_t y = 0; y < surface.height; y++) {
        uint32_t *row = gfx_surface_row(&surface, y);

        for (uint32_t x = 0; x < surface.width; x++) {
            GfxColor color = gfx_surface_unpack(&surface, row[x]);

            if ((flags & LR_LOADTRANSPARENT) != 0 && color == transparent) {
                color = gui_system_color(three_d ? GUI_COLOR_BTNFACE : GUI_COLOR_WINDOW);
            } else if (three_d && color == GFX_RGB(0x80, 0x80, 0x80)) {
                color = gui_system_color(GUI_COLOR_BTNSHADOW);
            } else if (three_d && color == GFX_RGB(0xC0, 0xC0, 0xC0)) {
                color = gui_system_color(GUI_COLOR_BTNFACE);
            } else if (three_d && color == GFX_RGB(0xDF, 0xDF, 0xDF)) {
                color = gui_system_color(GUI_COLOR_3DLIGHT);
            }
            row[x] = gfx_surface_pack(&surface, color);
        }
    }
    user32_bitmap_settle(bitmap, gfx_surface_bounds(&surface));

    return bitmap;
}

static uint32_t load_bitmap(const GuiCall *call, uint32_t instance, const char *name,
                            uint32_t flags)
{
    uint32_t id = (uint32_t) (uintptr_t) name;
    PeResourceName resource = pe_resource_id((uint16_t) id);

    if (instance == 0 ? (id & 0xFFFF0000U) != 0 : !user32_resource_name(name, &resource)) {
        return 0;
    }

    return load_bitmap_named(call, instance, &resource, flags);
}

/*
 * The picture a static's text names: 0xFF and a number's two bytes, as a
 * template hands them (SHOTSPA2's PA15), or a name, "#n" among them.
 */
static PeResourceName static_picture_name(const char *text)
{
    if ((uint8_t) text[0] == 0xFFU && text[1] != '\0') {
        return pe_resource_id((uint16_t) ((uint8_t) text[1] | ((uint8_t) text[2] << 8)));
    }

    return pe_resource_named(text);
}

/*
 * A static control's icon, named by its text: one of its module's icons as
 * LoadIconA finds it, or else a cursor, or else the system's (PROVISIONAL:
 * Wine's order; Q39ODRAW measured only the module's icon).
 *
 * From Wine's STATIC_LoadIconA (user32/static.c), changed from November 2026 on.
 */
uint32_t user32_static_icon(const GuiCall *call, uint32_t instance, const char *text)
{
    PeResourceName name = static_picture_name(text);
    IconRequest icon = {false, 0, 0, false};
    IconRequest cursor = {true, 0, 0, false};
    uint32_t handle = 0;
    bool created;

    if (instance != 0) {
        handle =
            load_icon_named(call, instance, &name, &icon, LR_SHARED | LR_DEFAULTSIZE, &created);
    }
    if (handle == 0 && instance != 0) {
        handle =
            load_icon_named(call, instance, &name, &cursor, LR_SHARED | LR_DEFAULTSIZE, &created);
    }
    if (handle == 0) {
        handle = load_icon_named(call, 0, &name, &icon, LR_SHARED | LR_DEFAULTSIZE, &created);
    }

    return handle;
}

/* A static control's bitmap, named by its text, as LoadBitmapA finds it in its module. */
uint32_t user32_static_bitmap(const GuiCall *call, uint32_t instance, const char *text)
{
    PeResourceName name = static_picture_name(text);

    return instance != 0 ? load_bitmap_named(call, instance, &name, 0) : 0;
}

/* A file's bytes, read as a picture's DIB is. */
typedef struct
{
    const uint8_t *bytes;
    uint32_t size;
} FileBytes;

static bool file_bytes_read(void *context, uint32_t offset, void *out, uint32_t size)
{
    const FileBytes *file = context;

    if (offset > file->size || size > file->size - offset) {
        return false;
    }
    memcpy(out, file->bytes + offset, size);

    return true;
}

/* An .ico or a .cur file: a 6-byte header, then 16 bytes a picture. */
#define FILE_HEADER_BYTES 6U
#define FILE_ENTRY_BYTES 16U
#define FILE_TYPE_ICON 1U
#define FILE_TYPE_CURSOR 2U

/* Where a DIB's BITMAPINFOHEADER keeps its depth, and the bytes it needs for it. */
#define DIB_BITS_OFFSET 14U
#define DIB_BITS_END 16U

static uint32_t file_word(const uint8_t *at)
{
    return (uint32_t) (at[0] | (at[1] << 8));
}

static uint32_t file_dword(const uint8_t *at)
{
    return file_word(at) | (file_word(at + 2) << 16);
}

/* How many pictures an .ico or a .cur file says it holds, and which it is; 0 for any other file. */
static uint32_t file_pictures(const uint8_t *bytes, uint32_t size, uint32_t *type_out)
{
    if (size < FILE_HEADER_BYTES || file_word(bytes) != 0) {
        return 0;
    }
    *type_out = file_word(bytes + 2);

    return *type_out == FILE_TYPE_ICON || *type_out == FILE_TYPE_CURSOR ? file_word(bytes + 4) : 0;
}

bool user32_is_icon_file(const uint8_t *bytes, uint32_t size)
{
    uint32_t type;

    return file_pictures(bytes, size, &type) != 0;
}

/*
 * An .ico or a .cur file's picture for a request, as LoadImageA reads one
 * with LR_LOADFROMFILE: the directory's entries, each picture's depth from
 * its DIB, since a cursor's entry keeps its hot spot where an icon's keeps
 * planes and depth; gfx_icon_choose's choice, decoded. Either kind of file
 * serves either request, an icon read as a cursor with its hot spot at 0, 0
 * (PROVISIONAL).
 */
static GuiIcon *icon_from_file_bytes(uint32_t pid, const uint8_t *bytes, uint32_t size,
                                     const IconRequest *request)
{
    GfxIconEntry entries[GROUP_ENTRIES_MAX];
    uint32_t type;
    uint32_t count = file_pictures(bytes, size, &type);

    if (count == 0 || count > GROUP_ENTRIES_MAX ||
        size < FILE_HEADER_BYTES + FILE_ENTRY_BYTES * count) {
        return NULL;
    }
    for (uint32_t index = 0; index < count; index++) {
        const uint8_t *entry = bytes + FILE_HEADER_BYTES + FILE_ENTRY_BYTES * index;
        uint32_t length = file_dword(entry + 8);
        uint32_t offset = file_dword(entry + 12);

        if (offset > size || length > size - offset || length < DIB_BITS_END) {
            return NULL;
        }
        entries[index].width = entry[0] != 0 ? entry[0] : 256U;
        entries[index].height = entry[1] != 0 ? entry[1] : 256U;
        entries[index].bits = file_word(bytes + offset + DIB_BITS_OFFSET);
        entries[index].colors = type == FILE_TYPE_CURSOR ? 0U : entry[2];
    }

    uint32_t chosen = gfx_icon_choose(entries, count, request->width, request->height,
                                      request->mono ? 1U : SCREEN_BITS_PER_PIXEL);

    if (chosen >= count) {
        return NULL;
    }

    const uint8_t *entry = bytes + FILE_HEADER_BYTES + FILE_ENTRY_BYTES * chosen;
    FileBytes dib = {bytes + file_dword(entry + 12), file_dword(entry + 8)};
    uint8_t hot[CURSOR_HOT_BYTES] = {0, 0, 0, 0};

    if (type == FILE_TYPE_CURSOR) {
        memcpy(hot, entry + 4, sizeof(hot));
    }

    return icon_from_dib(pid, file_bytes_read, &dib, dib.size, hot, request);
}

uint32_t user32_icon_from_icon_file(const GuiCall *call, const uint8_t *bytes, uint32_t size,
                                    uint32_t side)
{
    IconRequest request = {false, side, side, false};
    GuiIcon *icon = icon_from_file_bytes(call->context.pid, bytes, size, &request);

    return icon != NULL ? icon->handle : 0;
}

static uint32_t copy_bitmap(const GuiCall *call, uint32_t bitmap, LONG cx, LONG cy, uint32_t flags);

static void delete_bitmap(const GuiCall *call, uint32_t bitmap)
{
    User32Desktop *state = user32_desktop();
    uint32_t deleting = call->context.pid;

    gui_gdi_delete(&state->gdi, bitmap, gui_dc_selects(&state->dcs, bitmap), user32_gdi_freed,
                   &deleting);
}

/* What a file's path may hold, its terminator included. */
#define ICON_PATH_BYTES 260U

/*
 * LR_LOADFROMFILE: the file read whole before the gateway, where nothing may
 * wait (ADR-200), found as a program's file is (PROVISIONAL: Windows 95's
 * search for it is unmeasured), and its picture never shared. A file not
 * there answers 0 with ERROR_FILE_NOT_FOUND (PROVISIONAL).
 */
static DWORD load_icon_file(const char *name, bool cursor, LONG cx, LONG cy, DWORD flags)
{
    IconRequest request = {cursor, (uint32_t) cx, (uint32_t) cy, (flags & LR_MONOCHROME) != 0};
    char path[ICON_PATH_BYTES];
    LoadSet *set = NULL;
    uint32_t size = 0;
    GuiCall call;
    DWORD image = 0;

    if (name == NULL || process_user_string(path, sizeof(path), name) != UserAccessOk) {
        return 0;
    }

    const uint8_t *bytes = k32_program_file(path, &set, &size);

    if (bytes == NULL) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return 0;
    }

    gui_gateway_enter(&call, GuiOpLoadResource);

    default_size(&request, flags);

    GuiIcon *icon = icon_from_file_bytes(call.context.pid, bytes, size, &request);

    if (icon != NULL) {
        image = icon->handle;
    }

    gui_gateway_leave(&call);
    load_set_end(set);

    return image;
}

/* A .bmp file's header: "BM", the file's size, two words of nothing, where the pixels begin. */
#define BMP_HEADER_BYTES 14U
#define BMP_PIXELS_OFFSET 10U
#define BMP_MARK 0x4D42U

/*
 * The bitmap in a .bmp file's bytes, by way of the program's own memory, where
 * a DIB is read from: at the screen's depth, or with LR_CREATEDIBSECTION a DIB
 * section as the file has it. A size asked for stretches it (PROVISIONAL, and
 * a section then is one no more).
 */
static uint32_t bitmap_from_file_bytes(const GuiCall *call, const uint8_t *bytes, uint32_t size,
                                       LONG cx, LONG cy, DWORD flags)
{
    uint32_t pid = call->context.pid;
    uint32_t copy;
    uint32_t bitmap;

    if (size < BMP_HEADER_BYTES + DIB_BITS_END || file_word(bytes) != BMP_MARK) {
        return 0;
    }

    uint32_t pixels = file_dword(bytes + BMP_PIXELS_OFFSET);

    if (pixels < BMP_HEADER_BYTES || pixels >= size || !user32_bitmap_section_memory(size, &copy)) {
        return 0;
    }

    const uint8_t *header = (const uint8_t *) (uintptr_t) (copy + BMP_HEADER_BYTES);

    if (!process_copy_out((void *) (uintptr_t) copy, bytes, size)) {
        bitmap = 0;
    } else if ((flags & LR_CREATEDIBSECTION) != 0) {
        bitmap = gdi32_section_from_dib(pid, header, (const uint8_t *) (uintptr_t) (copy + pixels));
    } else {
        bitmap = gdi32_bitmap_from_dib(pid, header, (const uint8_t *) (uintptr_t) (copy + pixels));
    }
    (void) address_space_release(process_address_space(), copy);
    if (bitmap != 0 && (cx != 0 || cy != 0)) {
        uint32_t read = bitmap;

        bitmap = copy_bitmap(call, read, cx, cy, LR_COPYRETURNORG | LR_COPYDELETEORG);
        if (bitmap == 0) {
            delete_bitmap(call, read);
        }
    }

    return bitmap;
}

/* LR_LOADFROMFILE's bitmap: its file found and read as an icon's is. */
static DWORD load_bitmap_file(const char *name, LONG cx, LONG cy, DWORD flags)
{
    char path[ICON_PATH_BYTES];
    LoadSet *set = NULL;
    uint32_t size = 0;
    GuiCall call;

    if (name == NULL || process_user_string(path, sizeof(path), name) != UserAccessOk) {
        return 0;
    }

    const uint8_t *bytes = k32_program_file(path, &set, &size);

    if (bytes == NULL) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return 0;
    }

    gui_gateway_enter(&call, GuiOpLoadResource);

    DWORD image = bitmap_from_file_bytes(&call, bytes, size, cx, cy, flags);

    gui_gateway_leave(&call);
    load_set_end(set);

    return image;
}

/*
 * LR_LOADFROMFILE reads an icon, a cursor or a bitmap from its file (Windows
 * 95 loaded the probe's own .ICO, Q37ICON shared file=set).
 */
DWORD WINAPI u32_LoadImageA(DWORD hInst, const char *name, DWORD type, LONG cx, LONG cy,
                            DWORD fuLoad)
{
    GuiCall call;
    DWORD image = 0;
    bool created;

    if ((fuLoad & LR_LOADFROMFILE) != 0) {
        if ((type == IMAGE_ICON || type == IMAGE_CURSOR) && cx >= 0 && cy >= 0) {
            return load_icon_file(name, type == IMAGE_CURSOR, cx, cy, fuLoad);
        }
        if (type == IMAGE_BITMAP && cx >= 0 && cy >= 0) {
            return load_bitmap_file(name, cx, cy, fuLoad);
        }
        return 0;
    }

    gui_gateway_enter(&call, GuiOpLoadResource);

    if (cx >= 0 && cy >= 0) {
        if (type == IMAGE_BITMAP) {
            image = load_bitmap(&call, hInst, name, fuLoad);
        } else if (type == IMAGE_ICON || type == IMAGE_CURSOR) {
            IconRequest request = {type == IMAGE_CURSOR, (uint32_t) cx, (uint32_t) cy,
                                   (fuLoad & LR_MONOCHROME) != 0};

            image = load_icon(&call, hInst, name, &request, fuLoad, &created);
        }
    }

    gui_gateway_leave(&call);

    return image;
}

/*
 * The same icon resource loaded twice is the same handle (Q18RES). Windows
 * 95 left the last error 0 after the first icon the probe loaded and alone
 * after every other, a second new icon included; that is kept as seen: the
 * first icon a process loads clears the last error.
 */
DWORD WINAPI u32_LoadIconA(DWORD hInstance, const char *lpIconName)
{
    GuiCall call;
    IconRequest request = {false, 0, 0, false};
    bool created = false;

    gui_gateway_enter(&call, GuiOpLoadResource);

    bool first = gui_icon_owned(icons(), call.context.pid) == 0;
    uint32_t handle =
        load_icon(&call, hInstance, lpIconName, &request, LR_SHARED | LR_DEFAULTSIZE, &created);

    if (handle != 0 && created && first) {
        thread_set_last_error(0);
    }

    gui_gateway_leave(&call);

    return handle;
}

/* A stock cursor's handle never changes (Q07HANDL); a program's is shared, as LoadIconA's. */
DWORD WINAPI u32_LoadCursorA(DWORD hInstance, const char *lpCursorName)
{
    GuiCall call;
    IconRequest request = {true, 0, 0, false};
    bool created;

    gui_gateway_enter(&call, GuiOpLoadCursor);

    uint32_t handle =
        load_icon(&call, hInstance, lpCursorName, &request, LR_SHARED | LR_DEFAULTSIZE, &created);

    gui_gateway_leave(&call);

    return handle;
}

/* LoadImageA from a file (Q107CUR, cff), at the cursor's default size (PROVISIONAL). */
DWORD WINAPI u32_LoadCursorFromFileA(const char *lpFileName)
{
    return u32_LoadImageA(0, lpFileName, IMAGE_CURSOR, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE);
}

uint32_t user32_arrow_cursor(void)
{
    return gui_cursor_system(GUI_IDC_ARROW);
}

/*
 * A copy of a bitmap at a size: stretched as StretchBlt stretches, at its
 * own depth (PROVISIONAL: CopyImage's bitmaps were not measured).
 */
static uint32_t copy_bitmap(const GuiCall *call, uint32_t bitmap, LONG cx, LONG cy, uint32_t flags)
{
    GuiGdiObject object;
    GfxSurface from;
    GfxSurface to;

    if (!gui_gdi_find(&user32_desktop()->gdi, bitmap, &object) || object.kind != GuiGdiBitmap ||
        !user32_bitmap_surface(bitmap, &from)) {
        return 0;
    }

    uint32_t width = cx != 0 ? (uint32_t) cx : object.bitmap.width;
    uint32_t height = cy != 0 ? (uint32_t) cy : object.bitmap.height;

    if ((flags & LR_COPYRETURNORG) != 0 && width == object.bitmap.width &&
        height == object.bitmap.height) {
        return bitmap;
    }

    GuiGdiBitmapInfo info;

    memset(&info, 0, sizeof(info));
    info.width = width;
    info.height = height;
    info.planes = 1;
    info.bits = object.bitmap.bits == 1U ? 1U : SCREEN_BITS_PER_PIXEL;
    info.type = object.bitmap.bits == 1U ? 0U : GUI_BITMAP_TYPE_DEVICE;

    uint32_t copy = user32_bitmap_create(call->context.pid, &info);

    if (copy == 0 || !user32_bitmap_surface(copy, &to)) {
        return copy;
    }
    user32_bitmap_pull(bitmap);
    for (uint32_t y = 0; y < height; y++) {
        uint32_t first_y;
        uint32_t count_y;

        gfx_stretch_span(y, height, from.height, true, &first_y, &count_y);
        for (uint32_t x = 0; x < width; x++) {
            uint32_t first_x;
            uint32_t count_x;

            gfx_stretch_span(x, width, from.width, false, &first_x, &count_x);
            gfx_surface_row(&to, y)[x] =
                gfx_surface_row(&from, first_y + count_y - 1U)[first_x + count_x - 1U];
        }
    }
    user32_bitmap_settle(copy, gfx_surface_bounds(&to));
    if ((flags & LR_COPYDELETEORG) != 0) {
        delete_bitmap(call, bitmap);
    }

    return copy;
}

/* Whether the caller may destroy an object: its own, and not one it shares. */
static bool own_unshared(const GuiCall *call, uint32_t handle)
{
    const GuiIcon *icon = gui_icon_find(icons(), handle, NULL);
    uint32_t slot;

    return icon != NULL && !icon->shared && gui_icon_find(icons(), handle, &slot) != NULL &&
           icons()->slots[slot].owner == call->context.pid;
}

/*
 * A copy of an icon or cursor: the same picture at the size asked (its own
 * for 0), resized as LoadImageA resizes (Q37ICON copy16: 2x2 blocks
 * averaged); with LR_COPYFROMRESOURCE loaded again from the resource it came
 * from, which may hold a picture of that size; with LR_COPYRETURNORG the
 * original when the size is its own (Q37ICON copy, org=yes). It is what the
 * type asked for says it is: a cursor copied as an icon keeps its hot spot
 * and reads back as an icon (Q113SMAL cursor).
 */
static uint32_t copy_icon(const GuiCall *call, uint32_t handle, uint32_t type, LONG cx, LONG cy,
                          uint32_t flags)
{
    const GfxIconImage *from = user32_icon_image(handle);
    const GuiIcon *origin = gui_icon_find(icons(), handle, NULL);
    bool cursor = type == IMAGE_CURSOR || is_cursor(handle);

    if (from == NULL) {
        return 0;
    }

    IconRequest request = {cursor, cx != 0 ? (uint32_t) cx : from->width,
                           cy != 0 ? (uint32_t) cy : from->height, (flags & LR_MONOCHROME) != 0};

    if ((flags & LR_COPYRETURNORG) != 0 && request.width == from->width &&
        request.height == from->height && !request.mono) {
        return handle;
    }

    GuiIcon *copy = NULL;
    bool cursor_system;
    uint32_t index;

    if ((flags & LR_COPYFROMRESOURCE) != 0 &&
        gui_icon_system_index(handle, &cursor_system, &index)) {
        copy = icon_from_system(call->context.pid, handle, &request);
    } else if ((flags & LR_COPYFROMRESOURCE) != 0 && origin != NULL && origin->instance != 0) {
        copy = icon_from_group(call->context.pid, origin->instance, origin->resource, &request);
    }
    if (copy == NULL) {
        copy = icon_resized(call->context.pid, from, request.width, request.height,
                            from->mono || request.mono, cursor);
    }
    if (copy == NULL) {
        return 0;
    }
    copy->cursor = type == IMAGE_CURSOR;
    if ((flags & LR_COPYDELETEORG) != 0 && own_unshared(call, handle)) {
        icon_destroy(handle);
    }

    return copy->handle;
}

DWORD WINAPI u32_CopyImage(DWORD h, DWORD type, LONG cx, LONG cy, DWORD flags)
{
    GuiCall call;
    DWORD copy = 0;

    gui_gateway_enter(&call, GuiOpLoadResource);

    if (cx >= 0 && cy >= 0) {
        if (type == IMAGE_BITMAP) {
            copy = copy_bitmap(&call, h, cx, cy, flags);
        } else if (type == IMAGE_ICON || type == IMAGE_CURSOR) {
            copy = copy_icon(&call, h, type, cx, cy, flags);
        }
    }

    gui_gateway_leave(&call);

    return copy;
}

/* CopyImage asked for an icon, whatever it is given (Q113SMAL, icon). */
DWORD WINAPI u32_CopyIcon(DWORD hIcon)
{
    return u32_CopyImage(hIcon, IMAGE_ICON, 0, 0, 0);
}

/*
 * An icon or a cursor made from two of the caller's bitmaps. With no colour
 * bitmap it is monochrome, its mask bitmap twice as tall: the AND mask above
 * the XOR image. The pixels are copied, so the bitmaps may be deleted after.
 * An icon's hot spot is its middle whatever ICONINFO says (Q37ICON indirect,
 * hot 16,16 for 3,9).
 */
DWORD WINAPI u32_CreateIconIndirect(const ICONINFO *piconinfo)
{
    GuiCall call;
    ICONINFO info;
    GuiGdiObject mask_object;
    GuiGdiObject color_object;
    GfxSurface mask;
    GfxSurface color;
    DWORD made = 0;

    gui_gateway_enter(&call, GuiOpLoadResource);

    GuiGdiObjects *gdi = &user32_desktop()->gdi;

    if (!process_copy_in(&info, piconinfo, sizeof(info)) ||
        !gui_gdi_find(gdi, info.hbmMask, &mask_object) || mask_object.kind != GuiGdiBitmap ||
        !user32_bitmap_surface(info.hbmMask, &mask)) {
        gui_gateway_leave(&call);
        return 0;
    }

    bool mono = info.hbmColor == 0;
    uint32_t width = mask.width;
    uint32_t height = mono ? mask.height / 2U : mask.height;

    if (!mono) {
        if (!gui_gdi_find(gdi, info.hbmColor, &color_object) || color_object.kind != GuiGdiBitmap ||
            !user32_bitmap_surface(info.hbmColor, &color)) {
            gui_gateway_leave(&call);
            return 0;
        }
        width = color.width;
        height = color.height;
        user32_bitmap_pull(info.hbmColor);
    }
    user32_bitmap_pull(info.hbmMask);

    GfxIconImage *image;
    GuiIcon *icon = width <= mask.width && height <= mask.height
                        ? icon_make(call.context.pid, width, height, mono, &image)
                        : NULL;

    if (icon != NULL) {
        for (uint32_t y = 0; y < height; y++) {
            for (uint32_t x = 0; x < width; x++) {
                bool masked = gfx_mono_is_white(gfx_surface_read(&mask, x, y));
                GfxColor xor_color =
                    mono ? gfx_surface_read(&mask, x, y + height) : gfx_surface_read(&color, x, y);

                gfx_icon_set(image, x, y, masked, xor_color);
            }
        }
        icon->cursor = info.fIcon == 0;
        if (icon->cursor) {
            image->hot_x = (int32_t) info.xHotspot;
            image->hot_y = (int32_t) info.yHotspot;
        }
        made = icon->handle;
    }

    gui_gateway_leave(&call);

    return made;
}

/*
 * A picture from bits in the caller's memory, rows top first and WORD-aligned
 * as a device-dependent bitmap's: the AND mask's, then the XOR image's at one
 * bit (monochrome, as Q37ICON's createicon) or at 24 or 32 bits a pixel. NULL
 * where the bits cannot be read, or a side is not one an icon has.
 */
static GuiIcon *icon_of_bits(const GuiCall *call, LONG width_asked, LONG height_asked,
                             uint32_t bits, const uint8_t *and_bits, const uint8_t *xor_bits,
                             GfxIconImage **image_out)
{
    uint8_t row[GFX_ICON_SIDE_MAX * 4U];

    if (width_asked <= 0 || height_asked <= 0 || width_asked > (LONG) GFX_ICON_SIDE_MAX ||
        height_asked > (LONG) GFX_ICON_SIDE_MAX) {
        return NULL;
    }

    uint32_t width = (uint32_t) width_asked;
    uint32_t height = (uint32_t) height_asked;
    uint32_t mask_stride = gfx_ddb_stride(width, 1);
    uint32_t xor_stride = gfx_ddb_stride(width, bits);
    GfxRowFormat format = {bits, NULL, 0, GfxFieldsNone};
    GfxColor mono_table[2] = {MONO_BLACK, MONO_WHITE};
    GfxIconImage *image;
    GuiIcon *icon = icon_make(call->context.pid, width, height, bits == 1U, &image);
    bool read = icon != NULL;

    if (bits == 1U) {
        format.table = mono_table;
        format.table_count = 2;
    }
    for (uint32_t y = 0; read && y < height; y++) {
        read = process_copy_in(row, and_bits + y * mask_stride, mask_stride);
        for (uint32_t x = 0; read && x < width; x++) {
            gfx_icon_set(image, x, y, ((row[x / 8U] >> (7U - x % 8U)) & 1U) != 0, MONO_BLACK);
        }
        read = read && process_copy_in(row, xor_bits + y * xor_stride, xor_stride);
        for (uint32_t x = 0; read && x < width; x++) {
            gfx_icon_set(image, x, y, gfx_icon_masked(image, x, y), gfx_row_read(row, x, &format));
        }
    }
    if (!read) {
        if (icon != NULL) {
            icon_destroy(icon->handle);
        }
        return NULL;
    }
    *image_out = image;

    return icon;
}

/*
 * Any other depth is refused (PROVISIONAL: it would need the system palette),
 * but no planes and no depth are the screen's (Q119ODD). Both are BYTEs: what
 * the caller's push left above them says nothing.
 */
DWORD WINAPI u32_CreateIcon(DWORD hInstance, LONG nWidth, LONG nHeight, DWORD cPlanes,
                            DWORD cBitsPixel, const uint8_t *lpbANDbits, const uint8_t *lpbXORbits)
{
    GuiCall call;
    GuiIcon *icon = NULL;
    GfxIconImage *image;
    uint32_t planes = cPlanes & 0xFFU;
    uint32_t depth = cBitsPixel & 0xFFU;
    uint32_t bits = planes == 0 && depth == 0 ? SCREEN_BITS_PER_PIXEL : planes * depth;

    (void) hInstance;
    gui_gateway_enter(&call, GuiOpLoadResource);

    if (bits == 1U || bits == 24U || bits == 32U) {
        icon = icon_of_bits(&call, nWidth, nHeight, bits, lpbANDbits, lpbXORbits, &image);
    }

    DWORD made = icon != NULL ? icon->handle : 0;

    gui_gateway_leave(&call);

    return made;
}

/*
 * A cursor of one bit a pixel, of the size asked for, whatever the pointer's
 * is; with no size it is one pixel (Q119CUR c16, c48, c0; that this pixel is
 * clear is PROVISIONAL). A hot spot outside the picture makes none (far;
 * PROVISIONAL which side counts: it was past one and below 0 on the other).
 */
DWORD WINAPI u32_CreateCursor(DWORD hInst, LONG xHotSpot, LONG yHotSpot, LONG nWidth, LONG nHeight,
                              const uint8_t *pvANDPlane, const uint8_t *pvXORPlane)
{
    GuiCall call;
    GfxIconImage *image;
    GuiIcon *icon;

    (void) hInst;
    gui_gateway_enter(&call, GuiOpLoadResource);

    if (nWidth == 0 && nHeight == 0) {
        icon = icon_make(call.context.pid, 1, 1, true, &image);
    } else {
        icon = icon_of_bits(&call, nWidth, nHeight, 1, pvANDPlane, pvXORPlane, &image);
    }
    if (icon != NULL && (xHotSpot < 0 || yHotSpot < 0 || (uint32_t) xHotSpot >= image->width ||
                         (uint32_t) yHotSpot >= image->height)) {
        icon_destroy(icon->handle);
        icon = NULL;
    }
    if (icon != NULL) {
        icon->cursor = true;
        image->hot_x = xHotSpot;
        image->hot_y = yHotSpot;
    }

    DWORD made = icon != NULL ? icon->handle : 0;

    gui_gateway_leave(&call);

    return made;
}

/*
 * A new bitmap of the caller's holding a picture's mask (@p masks: the mask,
 * then for a taller bitmap the XOR image below it) or its XOR image, or 0.
 */
static uint32_t info_bitmap(uint32_t pid, uint32_t width, uint32_t height, bool mono,
                            const GfxIconImage *image, bool masks)
{
    GuiGdiBitmapInfo info;
    GfxSurface surface;

    memset(&info, 0, sizeof(info));
    info.width = width;
    info.height = height;
    info.planes = 1;
    info.bits = mono ? 1U : SCREEN_BITS_PER_PIXEL;
    info.type = mono ? 0U : GUI_BITMAP_TYPE_DEVICE;

    uint32_t bitmap = user32_bitmap_create(pid, &info);

    if (bitmap == 0 || !user32_bitmap_surface(bitmap, &surface)) {
        return bitmap;
    }
    for (uint32_t y = 0; y < height; y++) {
        uint32_t *row = gfx_surface_row(&surface, y);

        for (uint32_t x = 0; x < width; x++) {
            GfxColor color;

            if (masks && y < image->height) {
                color = gfx_icon_masked(image, x, y) ? MONO_WHITE : MONO_BLACK;
            } else {
                color = gfx_icon_xor(image, x, masks ? y - image->height : y);
            }
            row[x] = gfx_surface_pack(&surface, color);
        }
    }
    user32_bitmap_settle(bitmap, gfx_surface_bounds(&surface));

    return bitmap;
}

/*
 * Two new bitmaps of the caller's, which it deletes: the mask, monochrome,
 * and the image at the screen's depth; a monochrome picture's mask bitmap
 * holds its XOR image below the mask, and it has no colour bitmap (Q37ICON
 * system: a cursor's mask is 32x64).
 */
BOOL WINAPI u32_GetIconInfo(DWORD hIcon, ICONINFO *piconinfo)
{
    GuiCall call;
    ICONINFO info;
    BOOL answered = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    const GfxIconImage *image = user32_icon_image(hIcon);

    if (image != NULL && process_user_writable(piconinfo, sizeof(info))) {
        memset(&info, 0, sizeof(info));
        info.fIcon = is_cursor(hIcon) ? FALSE : TRUE;
        info.xHotspot = (uint32_t) image->hot_x;
        info.yHotspot = (uint32_t) image->hot_y;
        info.hbmMask =
            info_bitmap(call.context.pid, image->width,
                        image->mono ? 2U * image->height : image->height, true, image, true);
        if (!image->mono) {
            info.hbmColor =
                info_bitmap(call.context.pid, image->width, image->height, false, image, false);
        }
        answered = process_copy_out(piconinfo, &info, sizeof(info)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return answered;
}

/*
 * The caller's own icon goes and answers TRUE, and so does one it destroyed
 * already (Q37ICON destroy, second=1). A system icon stays and answers FALSE
 * (shared=0). One the caller loaded shared answers TRUE and stays, as a
 * class may still name it (PROVISIONAL: Q37ICON's cursor=1 cannot tell).
 */
static BOOL destroy(const GuiCall *call, uint32_t handle)
{
    bool cursor;
    uint32_t index;
    uint32_t slot;
    GuiIcon *icon = gui_icon_find(icons(), handle, &slot);

    if (gui_icon_system_index(handle, &cursor, &index)) {
        return FALSE;
    }
    if (icon == NULL) {
        return gui_icon_was(icons(), handle) ? TRUE : FALSE;
    }
    if (icons()->slots[slot].owner != call->context.pid) {
        return FALSE;
    }
    if (!icon->shared) {
        icon_destroy(handle);
    }

    return TRUE;
}

BOOL WINAPI u32_DestroyIcon(DWORD hIcon)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpLoadResource);

    BOOL destroyed = destroy(&call, hIcon);

    gui_gateway_leave(&call);

    return destroyed;
}

BOOL WINAPI u32_DestroyCursor(DWORD hCursor)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpLoadResource);

    BOOL destroyed = destroy(&call, hCursor);

    gui_gateway_leave(&call);

    return destroyed;
}

/*
 * A class registered with no small icon gets one made from its icon, the
 * caller's: SM_CXSMICON square, loaded again from the resource the icon came
 * from, which picks that resource's own small picture (Q37ICON small: w1's
 * caption shows Q37I's 16x16 picture, and GCL_HICONSM answers a handle that
 * is neither NULL nor the icon).
 */
uint32_t user32_icon_small_of(const GuiCall *call, uint32_t icon)
{
    if (user32_icon_image(icon) == NULL) {
        return 0;
    }

    return copy_icon(call, icon, IMAGE_ICON, gui_metric(GUI_SM_CXSMICON),
                     gui_metric(GUI_SM_CYSMICON), LR_COPYFROMRESOURCE);
}

void user32_icon_forget(uint32_t icon)
{
    icon_destroy(icon);
}

#define DI_MASK 0x0001U
#define DI_IMAGE 0x0002U
#define DI_NORMAL 0x0003U
#define DI_DEFAULTSIZE 0x0008U

/* Whether a DC draws into a monochrome bitmap, which keeps every result black or white. */
static bool mono_destination(const GuiDc *dc)
{
    GuiGdiObject object;

    return dc->memory && gui_gdi_find(&user32_desktop()->gdi, dc->bitmap, &object) &&
           object.kind == GuiGdiBitmap && object.bitmap.bits * object.bitmap.planes == 1U;
}

void user32_dc_draw_icon(GuiDc *dc, RECT area, const GfxIconImage *image, uint32_t parts_drawn,
                         const GfxBrush *ground)
{
    GfxSurface *surface = user32_dc_surface(dc);
    GuiRegion visible;
    User32Parts parts;
    const GuiRegion *part;

    user32_dc_drawing(dc, area);
    if (surface == NULL || !user32_dc_visible(dc, area, &visible)) {
        return;
    }

    bool mono = mono_destination(dc);

    user32_dc_begin(dc, &visible);
    user32_parts_begin(&parts, dc, &visible);
    while ((part = user32_parts_next(&parts)) != NULL) {
        for (uint32_t index = 0; index < part->count; index++) {
            RECT piece = part->rects[index];
            GfxRect limit = gfx_rect(piece.left, piece.top, piece.right, piece.bottom);

            gfx_icon_draw(surface, &limit, area.left, area.top, (uint32_t) (area.right - area.left),
                          (uint32_t) (area.bottom - area.top), image, parts_drawn, ground, mono);
        }
    }
    user32_dc_end(dc, &visible, area);
}

/* A side's device units, @p at becoming the first of them: one below 0 ends at @p at. */
static uint32_t icon_side(int32_t *at, int32_t extent)
{
    if (extent < 0) {
        *at += extent + 1;
        return 0U - (uint32_t) extent;
    }

    return (uint32_t) extent;
}

/*
 * DrawIconEx (Q37ICON draw): the mask ANDed and the image XORed, or either
 * alone copied (DI_MASK, DI_IMAGE), nothing for neither; at the picture's
 * own size for 0, SM_CXICON's with DI_DEFAULTSIZE, stretched to any other.
 * Whichever it is goes through the DC's mapping, which may turn the picture
 * round (Q119MDR icon).
 * A flicker-free brush fills the icon's box first, as drawing it offscreen
 * and copying it does. FALSE when nothing is drawn (PROVISIONAL, Wine's: the
 * probe did not read the answer).
 */
static BOOL draw_icon(const GuiCall *call, DWORD hdc, LONG x, LONG y, DWORD icon, LONG cx, LONG cy,
                      DWORD brush, DWORD flags)
{
    GuiDc *dc = gdi32_own_dc(call, hdc);
    const GfxIconImage *image = user32_icon_image(icon);
    GfxBrush ground;
    bool grounded = brush != 0 && dc != NULL && gdi32_brush(dc, brush, &ground);

    if (dc == NULL || image == NULL || (flags & DI_NORMAL) == 0 || cx < 0 || cy < 0) {
        return FALSE;
    }

    uint32_t width = (uint32_t) cx;
    uint32_t height = (uint32_t) cy;

    if (width == 0) {
        width = (flags & DI_DEFAULTSIZE) != 0 ? (uint32_t) gui_metric(GUI_SM_CXICON) : image->width;
    }
    if (height == 0) {
        height =
            (flags & DI_DEFAULTSIZE) != 0 ? (uint32_t) gui_metric(GUI_SM_CYICON) : image->height;
    }
    int32_t left = gui_dc_screen_x(dc, x);
    int32_t top = gui_dc_screen_y(dc, y);
    int32_t across = gui_dc_device_width(dc, x, (int32_t) width);
    int32_t down = gui_dc_device_height(dc, y, (int32_t) height);
    uint32_t parts_drawn = (flags & DI_MASK) != 0 ? GFX_ICON_DRAW_MASK : 0U;

    if ((flags & DI_IMAGE) != 0) {
        parts_drawn |= GFX_ICON_DRAW_IMAGE;
    }
    parts_drawn |= across < 0 ? GFX_ICON_DRAW_MIRRORED : 0U;
    parts_drawn |= down < 0 ? GFX_ICON_DRAW_FLIPPED : 0U;
    width = icon_side(&left, across);
    height = icon_side(&top, down);

    RECT area = {left, top, left + (int32_t) width, top + (int32_t) height};

    user32_dc_draw_icon(dc, area, image, parts_drawn, grounded ? &ground : NULL);

    return TRUE;
}

BOOL WINAPI u32_DrawIconEx(DWORD hdc, LONG xLeft, LONG yTop, DWORD hIcon, LONG cxWidth,
                           LONG cyWidth, DWORD istepIfAniCur, DWORD hbrFlickerFreeDraw,
                           DWORD diFlags)
{
    GuiCall call;

    (void) istepIfAniCur;
    gui_gateway_enter(&call, GuiOpDraw);

    BOOL drawn =
        draw_icon(&call, hdc, xLeft, yTop, hIcon, cxWidth, cyWidth, hbrFlickerFreeDraw, diFlags);

    gui_gateway_leave(&call);

    return drawn;
}

/* At SM_CXICON's size, with its top left at x, y (Q37ICON drawicon: the 32x32 area). */
BOOL WINAPI u32_DrawIcon(DWORD hDC, LONG X, LONG Y, DWORD hIcon)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDraw);

    BOOL drawn = draw_icon(&call, hDC, X, Y, hIcon, 0, 0, 0, DI_NORMAL | DI_DEFAULTSIZE);

    gui_gateway_leave(&call);

    return drawn;
}

static const GuiClass *class_of(const GuiWindow *window)
{
    return gui_class_find_atom(&user32_desktop()->classes, window->owner_pid, window->class_atom,
                               window->class_instance);
}

uint32_t user32_caption_ex_style(const GuiWindow *window)
{
    const GuiClass *window_class = class_of(window);
    bool given = window->icon_small != 0 || window->icon_big != 0 ||
                 (window_class != NULL && window_class->icon_small != 0);

    return given ? window->ex_style & ~WS_EX_DLGMODALFRAME : window->ex_style;
}

bool user32_caption_shows_icon(const GuiWindow *window)
{
    return gui_frame_has_icon(window->style, user32_caption_ex_style(window));
}

const GfxIconImage *user32_caption_icon(const GuiWindow *window)
{
    const GuiClass *window_class = class_of(window);
    uint32_t candidates[5] = {window->icon_small, window->icon_made,
                              window_class != NULL ? window_class->icon_small : 0, window->icon_big,
                              window_class != NULL ? window_class->icon : 0};

    for (uint32_t index = 0; index < 5U; index++) {
        const GfxIconImage *image =
            candidates[index] != 0 ? user32_icon_image(candidates[index]) : NULL;

        if (image != NULL) {
            return image;
        }
    }

    return gfx_icon_system(GfxIconWinLogo, 16);
}
