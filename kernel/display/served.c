/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The desktop a display server presents (ADR-402). The server offers its
 * page and its surface; the kernel moves the desktop into the surface and
 * draws there from then on, and tells the server what it drew: one rectangle,
 * the union of what was drawn since the last, posted where the kernel lock is
 * given up once the server has answered the last post. The page's post is
 * written only while nothing is out, so the server never reads half of one.
 */

#include "served.h"

#include "address_space.h"
#include "display.h"
#include "display_server.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "scheduler.h"
#include "serial.h"
#include "thread.h"
#include "thread_pool.h"

/* How long a frame waits for the server, in ticks: two seconds. */
#define FLUSH_TICKS 200U
/* How long a mode request waits for its answer, in ticks: the card's own call has two seconds. */
#define CHANGE_TICKS 500U

/*
 * Where a surface the kernel takes for another size is mapped in the server's
 * space (ADR-404): two places, the new one where the old one is not, so both
 * are mapped while the server changes over; 16 MiB at most, as a framebuffer.
 */
#define SURFACE_SLOT_A 0x30000000U
#define SURFACE_SLOT_B 0x38000000U
/* An exclusive program's buffers in the server's space, each as far apart as a surface may be.
 */
#define BUFFER_SLOT_FIRST 0x40000000U
/* Pixels a shown buffer's hash widens at a time, on the stack. */
#define HASH_CHUNK 256U
#define SURFACE_MAX 0x1000000U
#define SIDE_MIN 64U
#define SIDE_MAX 8192U

/* Where the desktop's pixels are: the server's own region, or frames the kernel took. */
typedef struct
{
    bool taken;
    PhysRange range;
    uint32_t server_at;
} ServedSurface;

static struct
{
    bool in_use;
    Component *server;
    uint32_t server_generation;
    uint32_t channel;
    ComponentRegion *control;
    ComponentRegion *pixels;
    DisplayServerHeader *header;
    GfxSurface surface;
    /* The surface the desktop is in, and the server's own region's address in its space. */
    ServedSurface current;
    uint32_t region_at;
    /* A mode request is out: nothing is posted until it is answered. */
    bool changing;
    /* What was drawn and not posted yet. */
    bool pending;
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
    /*
     * An exclusive program's screen (ADR-415): its buffers, which one the screen
     * shows (0 the desktop, whose posts wait meanwhile), what was drawn in it
     * and not posted, and the pointer's state to write with the next post.
     */
    DisplayBuffers buffers;
    /* The server's copy of the words the screen shows, taken with the buffers (version 4). */
    PhysRange copy;
    bool copy_taken;
    uint32_t shown;
    bool buffer_pending;
    int32_t buffer_left;
    int32_t buffer_top;
    int32_t buffer_right;
    int32_t buffer_bottom;
    bool pointer_pending;
    bool pointer_shown;
    int32_t pointer_left;
    int32_t pointer_top;
    const GfxIconImage *pointer_image;
    bool pointer_sent;
    /* The desktop over a shown buffer: the windows above an exclusive program's (version 5). */
    DisplayRect overlay[DISPLAY_OVERLAY_MAX];
    uint32_t overlay_count;
    uint32_t overlay_changed;
    /* What a 256-colour buffer's bytes show, 0x00RRGGBB, written with the next post (version 6). */
    uint32_t colours[DISPLAY_BUFFER_COLOURS];
    bool colours_pending;
} served;

/* The desktop's posts as a suite counts them; with no clock nothing is. */
static struct
{
    uint64_t (*clock)(void);
    DisplayTraffic seen;
    /* When what is not posted yet, and what the post now out tells of, were first drawn. */
    uint64_t pending_since;
    uint64_t posted_since;
    bool out;
} traffic;

void display_traffic_watch(uint64_t (*clock)(void))
{
    memset(&traffic, 0, sizeof(traffic));
    traffic.clock = clock;
    if (clock != NULL) {
        traffic.pending_since = clock();
    }
}

DisplayTraffic display_traffic(void)
{
    return traffic.seen;
}

static void traffic_posted(void)
{
    if (traffic.clock == NULL) {
        return;
    }

    uint32_t pixels =
        (uint32_t) (served.right - served.left) * (uint32_t) (served.bottom - served.top);

    traffic.seen.posts++;
    traffic.seen.pixels += pixels;
    if (pixels <= DISPLAY_TRAFFIC_SMALL) {
        traffic.seen.small_posts++;
    }
    traffic.posted_since = traffic.pending_since;
    traffic.out = true;
}

static void traffic_answered(void)
{
    if (!traffic.out || served.header->presented != served.header->posted) {
        return;
    }

    uint64_t waited = traffic.clock() - traffic.posted_since;

    traffic.out = false;
    traffic.seen.waited += waited;
    if (waited > traffic.seen.longest) {
        traffic.seen.longest = waited;
    }
}

bool display_is_served(void)
{
    return served.in_use;
}

/* The pointer's picture as a card's cursor takes it: see-through where the mask is set or past it.
 */
static void write_pointer(DisplayServerHeader *header)
{
    const GfxIconImage *image = served.pointer_image;

    header->pointer_shown = served.pointer_shown ? 1U : 0U;
    header->pointer_left = served.pointer_left;
    header->pointer_top = served.pointer_top;
    /* The picture only when it changed: a move is its place alone. */
    if (served.pointer_sent) {
        return;
    }

    DisplayPointerColours *colours =
        (DisplayPointerColours *) ((uint8_t *) header + DISPLAY_POINTER_COLOURS_AT);

    for (uint32_t y = 0; y < DISPLAY_POINTER_SIZE; y++) {
        for (uint32_t x = 0; x < DISPLAY_POINTER_SIZE; x++) {
            uint32_t bit = y * DISPLAY_POINTER_SIZE + x;
            bool inside = image != NULL && x < image->width && y < image->height;
            uint8_t flag = (uint8_t) (0x80U >> (bit % 8U));

            if (!inside || gfx_icon_masked(image, x, y)) {
                header->pointer_and[bit / 8U] |= flag;
            } else {
                header->pointer_and[bit / 8U] &= (uint8_t) ~flag;
            }
            colours->xor_colour[bit] = inside ? gfx_icon_xor(image, x, y) & 0x00FFFFFFU : 0;
        }
    }
    header->pointer_picture++;
    served.pointer_sent = true;
}

/* A 256-colour buffer's colours for the server, counted so that it sees they are new. */
static void write_colours(DisplayServerHeader *header)
{
    DisplayBufferColours *page =
        (DisplayBufferColours *) ((uint8_t *) header + DISPLAY_BUFFER_COLOURS_AT);

    for (uint32_t index = 0; index < DISPLAY_BUFFER_COLOURS; index++) {
        page->colour[index] = served.colours[index];
    }
    header->colours_changed++;
}

static void post(void)
{
    if (!served.in_use) {
        return;
    }

    DisplayServerHeader *header = served.header;
    uint32_t posted = header->posted;

    if (served.changing || header->presented != posted) {
        return;
    }
    if (served.shown == 0) {
        if (!served.pending) {
            return;
        }
        header->source = 0;
        header->left = served.left;
        header->top = served.top;
        header->right = served.right;
        header->bottom = served.bottom;
        traffic_posted();
        served.pending = false;
    } else {
        if (!served.buffer_pending) {
            return;
        }
        if (served.pointer_pending) {
            write_pointer(header);
            served.pointer_pending = false;
        }
        if (served.colours_pending) {
            write_colours(header);
            served.colours_pending = false;
        }
        if (header->version >= 5U) {
            for (uint32_t i = 0; i < served.overlay_count; i++) {
                header->overlay[i].left = served.overlay[i].left;
                header->overlay[i].top = served.overlay[i].top;
                header->overlay[i].right = served.overlay[i].right;
                header->overlay[i].bottom = served.overlay[i].bottom;
            }
            header->overlay_count = served.overlay_count;
            header->overlay_changed = served.overlay_changed;
        }
        header->source = served.shown;
        header->left = served.buffer_left;
        header->top = served.buffer_top;
        header->right = served.buffer_right;
        header->bottom = served.buffer_bottom;
        served.buffer_pending = false;
    }
    /* The rectangle is whole before the number says there is one. */
    __asm__ __volatile__("" : : : "memory");
    header->posted = posted + 1U;
    component_notify_from_kernel(served.server, served.server_generation, served.channel);
}

/* A rectangle of the shown buffer to post, cut to the buffer. */
static void buffer_damage(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    if (left < 0) {
        left = 0;
    }
    if (top < 0) {
        top = 0;
    }
    if (right > (int32_t) served.buffers.width) {
        right = (int32_t) served.buffers.width;
    }
    if (bottom > (int32_t) served.buffers.height) {
        bottom = (int32_t) served.buffers.height;
    }
    if (left >= right || top >= bottom) {
        return;
    }
    if (!served.buffer_pending) {
        served.buffer_left = left;
        served.buffer_top = top;
        served.buffer_right = right;
        served.buffer_bottom = bottom;
        served.buffer_pending = true;
        return;
    }
    served.buffer_left = left < served.buffer_left ? left : served.buffer_left;
    served.buffer_top = top < served.buffer_top ? top : served.buffer_top;
    served.buffer_right = right > served.buffer_right ? right : served.buffer_right;
    served.buffer_bottom = bottom > served.buffer_bottom ? bottom : served.buffer_bottom;
}

static void pointer_box_damage(void)
{
    if (served.pointer_shown) {
        buffer_damage(served.pointer_left, served.pointer_top,
                      served.pointer_left + (int32_t) DISPLAY_POINTER_SIZE,
                      served.pointer_top + (int32_t) DISPLAY_POINTER_SIZE);
    }
}

void display_pointer(bool shown, int32_t x, int32_t y, const GfxIconImage *image)
{
    int32_t left = image != NULL ? x - image->hot_x : x;
    int32_t top = image != NULL ? y - image->hot_y : y;

    if (served.pointer_sent && shown == served.pointer_shown && left == served.pointer_left &&
        top == served.pointer_top && image == served.pointer_image) {
        return;
    }
    if (served.shown != 0) {
        pointer_box_damage();
    }
    if (image != served.pointer_image) {
        served.pointer_sent = false;
    }
    served.pointer_shown = shown;
    served.pointer_left = left;
    served.pointer_top = top;
    served.pointer_image = image;
    served.pointer_pending = true;
    if (served.shown != 0) {
        pointer_box_damage();
        post();
    }
}

void display_damage(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    if (!served.in_use) {
        return;
    }
    if (left < 0) {
        left = 0;
    }
    if (top < 0) {
        top = 0;
    }
    if (right > (int32_t) served.surface.width) {
        right = (int32_t) served.surface.width;
    }
    if (bottom > (int32_t) served.surface.height) {
        bottom = (int32_t) served.surface.height;
    }
    if (left >= right || top >= bottom) {
        return;
    }
    if (!served.pending) {
        if (traffic.clock != NULL) {
            traffic.pending_since = traffic.clock();
        }
        served.left = left;
        served.top = top;
        served.right = right;
        served.bottom = bottom;
        served.pending = true;
        return;
    }
    served.left = left < served.left ? left : served.left;
    served.top = top < served.top ? top : served.top;
    served.right = right > served.right ? right : served.right;
    served.bottom = bottom > served.bottom ? bottom : served.bottom;
}

void display_serve_pending(void)
{
    post();
}

bool display_served_offer(Component *server, ComponentRegion *control, ComponentRegion *surface,
                          uint32_t surface_at, uint32_t channel)
{
    GfxSurface view;

    if (served.in_use ||
        gfx_surface_init(&view, phys_to_virt(surface->frames.base), DISPLAY_DESKTOP_WIDTH,
                         DISPLAY_DESKTOP_HEIGHT, DISPLAY_DESKTOP_WIDTH * GFX_BYTES_PER_PIXEL,
                         gfx_format_xrgb8888()) != GfxSurfaceOk) {
        return false;
    }

    served.in_use = true;
    served.server = server;
    served.server_generation = server->generation;
    served.channel = channel;
    served.control = control;
    served.pixels = surface;
    served.header = phys_to_virt(control->frames.base);
    served.surface = view;
    served.region_at = surface_at;
    served.current = (ServedSurface) {.taken = false, .server_at = surface_at};
    served.changing = false;
    component_region_hold(control);
    component_region_hold(surface);

    DisplayServerHeader *header = served.header;

    header->width = view.width;
    header->height = view.height;
    header->pitch = view.pitch;
    header->format = DISPLAY_FORMAT_XRGB8888;
    header->posted = 0;
    header->presented = 0;
    header->requested = 0;
    header->answered = 0;
    display_desktop_move(&view);

    serial_write("GUI: desktop served by ");
    serial_write(server->name);
    serial_write(" ");
    serial_write_dec(view.width);
    serial_putc('x');
    serial_write_dec(view.height);
    serial_putc('\n');

    served.pending = false;
    display_damage(0, 0, (int32_t) view.width, (int32_t) view.height);
    post();

    return true;
}

void display_served_notified(void)
{
    if (served.in_use) {
        traffic_answered();
    }
    post();
}

void display_served_server_ended(const Component *server)
{
    if (!served.in_use || served.server != server) {
        return;
    }
    served.in_use = false;
    served.shown = 0;
    /* With no memory for it, the desktop stays in the surface, which is never given back. */
    if (!display_desktop_to_memory()) {
        serial_write_line("GUI: desktop stays in the display server's surface");
        return;
    }
    if (served.current.taken) {
        (void) phys_release_range(display_memory(), served.current.range);
        served.current.taken = false;
    }
    component_region_unhold(served.control);
    component_region_unhold(served.pixels);
    serial_write_line("GUI: desktop back in memory");
}

static bool in_thread(void)
{
    Thread *thread = thread_current();

    return thread != NULL && thread->state == ThreadRunning;
}

bool display_settle(void)
{
    if (!served.in_use) {
        return true;
    }
    for (uint32_t tick = 0; tick < FLUSH_TICKS; tick++) {
        post();
        if (!served.in_use) {
            return true;
        }

        bool waiting = served.shown == 0 ? served.pending : served.buffer_pending;

        if (!waiting && served.header->presented == served.header->posted) {
            return true;
        }
        if (in_thread()) {
            thread_sleep(1);
        } else {
            scheduler_run();
        }
    }
    serial_write_line("GUI: the display server did not present in time");

    return false;
}

bool display_flush(void)
{
    /*
     * While a buffer is shown the desktop is not on the screen: its posts wait
     * for its return, and the flush waits for the buffer's own, the pointer the
     * server draws over it included.
     */
    if (served.in_use && served.shown == 0) {
        display_damage(0, 0, (int32_t) served.surface.width, (int32_t) served.surface.height);
    }

    return display_settle();
}

uint32_t display_sizes(DisplaySize *out, uint32_t max)
{
    const GfxSurface *desktop = display_desktop();

    if (max == 0 || desktop == NULL) {
        return 0;
    }
    if (!served.in_use) {
        out[0] = (DisplaySize) {desktop->width, desktop->height};
        return 1;
    }

    uint32_t count = served.header->mode_count;
    uint32_t written = 0;

    if (count > DISPLAY_SERVER_MODES) {
        count = DISPLAY_SERVER_MODES;
    }
    for (uint32_t i = 0; i < count && written < max; i++) {
        uint32_t width = served.header->modes[i].width;
        uint32_t height = served.header->modes[i].height;

        if (width >= SIDE_MIN && width <= SIDE_MAX && height >= SIDE_MIN && height <= SIDE_MAX) {
            out[written++] = (DisplaySize) {width, height};
        }
    }
    if (written == 0) {
        out[0] = (DisplaySize) {desktop->width, desktop->height};
        written = 1;
    }

    return written;
}

static bool listed(uint32_t width, uint32_t height)
{
    DisplaySize sizes[DISPLAY_SERVER_MODES];
    uint32_t count = display_sizes(sizes, DISPLAY_SERVER_MODES);

    for (uint32_t i = 0; i < count; i++) {
        if (sizes[i].width == width && sizes[i].height == height) {
            return true;
        }
    }

    return false;
}

/*
 * A surface of the new size: the server's own region again when the desktop
 * has left it and it is big enough, so a boot's size costs nothing more; else
 * frames of the kernel's, mapped in the server's space where the current
 * surface is not.
 */
static bool take_surface(uint32_t size, ServedSurface *out)
{
    if (served.current.taken && size <= served.pixels->frames.size) {
        *out = (ServedSurface) {
            .taken = false, .range = served.pixels->frames, .server_at = served.region_at};
        memset(phys_to_virt(out->range.base), 0, size);
        return true;
    }

    uint32_t slot = served.current.server_at == SURFACE_SLOT_A ? SURFACE_SLOT_B : SURFACE_SLOT_A;
    PhysRange range;

    if (phys_allocate_aligned_range(display_memory(), size, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }
    memset(phys_to_virt(range.base), 0, range.size);
    /* Read only, as the start list maps a server's surface. */
    if (address_space_share(process_address_space_of(served.server->process), slot, range.size,
                            range.base, PAGE_READONLY, VmPageUser) != RegionsOk) {
        (void) phys_release_range(display_memory(), range);
        return false;
    }
    *out = (ServedSurface) {.taken = true, .range = range, .server_at = slot};

    return true;
}

static void give_surface(const ServedSurface *surface)
{
    if (!surface->taken) {
        return;
    }
    (void) address_space_release(process_address_space_of(served.server->process),
                                 surface->server_at);
    (void) phys_release_range(display_memory(), surface->range);
}

/* Whether the server did request @p number, waited for as a frame waits for its post. */
static bool request_done(uint32_t number)
{
    for (uint32_t tick = 0; tick < CHANGE_TICKS; tick++) {
        if (!served.in_use) {
            return false;
        }
        if (served.header->answered == number) {
            return served.header->answer == 0;
        }
        if (in_thread()) {
            thread_sleep(1);
        } else {
            scheduler_run();
        }
    }
    serial_write_line("GUI: the display server did not answer a mode in time");

    return false;
}

static void describe(const GfxSurface *view)
{
    DisplayServerHeader *header = served.header;

    header->width = view->width;
    header->height = view->height;
    header->pitch = view->pitch;
}

display_change_t display_change(uint32_t width, uint32_t height)
{
    const GfxSurface *desktop = display_desktop();

    if (desktop != NULL && width == desktop->width && height == desktop->height) {
        return DisplayChangeDone;
    }
    if (!served.in_use || !listed(width, height) ||
        (uint64_t) width * height * GFX_BYTES_PER_PIXEL > SURFACE_MAX) {
        return DisplayChangeNotListed;
    }

    uint32_t pitch = width * GFX_BYTES_PER_PIXEL;
    ServedSurface next;
    GfxSurface view;

    /* What the old size shows is on the screen before it changes. */
    (void) display_flush();
    if (!served.in_use) {
        return DisplayChangeRefused;
    }
    if (!take_surface(pitch * height, &next)) {
        return DisplayChangeNoMemory;
    }
    (void) gfx_surface_init(&view, phys_to_virt(next.range.base), width, height, pitch,
                            gfx_format_xrgb8888());

    GfxSurface old_view = served.surface;
    ServedSurface old = served.current;
    DisplayServerHeader *header = served.header;

    served.changing = true;
    display_desktop_move(&view);
    describe(&view);
    header->request_width = width;
    header->request_height = height;
    header->request_surface = next.server_at;
    header->request_pitch = pitch;

    uint32_t number = header->requested + 1U;

    /* The request is whole before its number says there is one. */
    __asm__ __volatile__("" : : : "memory");
    header->requested = number;
    component_notify_from_kernel(served.server, served.server_generation, served.channel);

    bool done = request_done(number);

    if (!served.in_use) {
        /* The server ended meanwhile: the desktop went back to memory, at its new size. */
        if (next.taken) {
            (void) phys_release_range(display_memory(), next.range);
        }
        return DisplayChangeRefused;
    }
    if (!done) {
        display_desktop_move(&old_view);
        describe(&old_view);
        give_surface(&next);
        served.changing = false;
        return DisplayChangeRefused;
    }
    give_surface(&old);
    served.current = next;
    served.surface = view;
    served.changing = false;
    serial_write("GUI: desktop served at ");
    serial_write_dec(width);
    serial_putc('x');
    serial_write_dec(height);
    serial_putc('\n');
    display_damage(0, 0, (int32_t) width, (int32_t) height);
    post();

    return DisplayChangeDone;
}

/* How many bytes a buffer's pixel takes. */
static uint32_t buffer_pixel_bytes(uint32_t format)
{
    return format == DISPLAY_FORMAT_INDEX8 ? 1U : 2U;
}

static uint32_t buffer_slot(uint32_t index)
{
    return BUFFER_SLOT_FIRST + index * SURFACE_MAX;
}

static void give_buffer(uint32_t index)
{
    if (served.in_use) {
        (void) address_space_release(process_address_space_of(served.server->process),
                                     buffer_slot(index));
    }
    (void) phys_release_range(display_memory(), served.buffers.frames[index]);
}

/*
 * The server's copy of the words the screen shows (version 4): as large as a
 * buffer, mapped in the server's space alone, read and written by the server,
 * which then writes the card's memory only where the words change. Without
 * one the server writes every row a post names.
 */
static bool take_copy(AddressSpace *space, uint32_t size)
{
    if (phys_allocate_aligned_range(display_memory(), size, PHYS_FRAME_SIZE, &served.copy) !=
        PhysOk) {
        return false;
    }
    memset(phys_to_virt(served.copy.base), 0, served.copy.size);
    if (address_space_share(space, buffer_slot(DISPLAY_SERVER_BUFFERS), size, served.copy.base,
                            PAGE_READWRITE, VmPageUser | VmPageWritable) != RegionsOk) {
        (void) phys_release_range(display_memory(), served.copy);
        return false;
    }
    served.copy_taken = true;

    return true;
}

static void give_copy(void)
{
    if (!served.copy_taken) {
        return;
    }
    if (served.in_use) {
        served.header->shown_copy_at = 0;
        (void) address_space_release(process_address_space_of(served.server->process),
                                     buffer_slot(DISPLAY_SERVER_BUFFERS));
    }
    (void) phys_release_range(display_memory(), served.copy);
    served.copy_taken = false;
}

bool display_buffers_take(uint32_t count, uint32_t width, uint32_t height, uint32_t format,
                          DisplayBuffers *out)
{
    if (!served.in_use || served.header->version < 3U || served.buffers.count != 0 || count == 0 ||
        count > DISPLAY_SERVER_BUFFERS || width < SIDE_MIN || width > SIDE_MAX ||
        height < SIDE_MIN || height > SIDE_MAX ||
        (format != DISPLAY_FORMAT_RGB565 && format != DISPLAY_FORMAT_RGB555 &&
         format != DISPLAY_FORMAT_INDEX8)) {
        return false;
    }

    /* Rows of whole dwords, as a card's modes keep them. */
    uint32_t pitch = (width * buffer_pixel_bytes(format) + 3U) & ~3U;
    uint32_t size = (pitch * height + PHYS_FRAME_SIZE - 1U) & ~(PHYS_FRAME_SIZE - 1U);
    AddressSpace *space = process_address_space_of(served.server->process);
    DisplayServerHeader *header = served.header;
    DisplayBuffers made = {count, format, width, height, pitch, {{0}}};

    if (size > SURFACE_MAX) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        bool taken = phys_allocate_aligned_range(display_memory(), size, PHYS_FRAME_SIZE,
                                                 &made.frames[i]) == PhysOk;

        if (taken) {
            memset(phys_to_virt(made.frames[i].base), 0, made.frames[i].size);
        }
        if (!taken || address_space_share(space, buffer_slot(i), size, made.frames[i].base,
                                          PAGE_READONLY, VmPageUser) != RegionsOk) {
            if (taken) {
                (void) phys_release_range(display_memory(), made.frames[i]);
            }
            for (uint32_t before = 0; before < i; before++) {
                (void) address_space_release(space, buffer_slot(before));
                (void) phys_release_range(display_memory(), made.frames[before]);
            }
            return false;
        }
        header->buffer_at[i] = buffer_slot(i);
    }
    header->buffer_format = format;
    header->buffer_width = width;
    header->buffer_height = height;
    header->buffer_pitch = pitch;
    header->shown_copy_at = 0;
    if (header->version >= 4U && take_copy(space, size)) {
        header->shown_copy_at = buffer_slot(DISPLAY_SERVER_BUFFERS);
    }
    served.buffers = made;
    *out = made;

    return true;
}

void display_buffers_give(void)
{
    if (served.buffers.count == 0) {
        return;
    }
    display_desktop_show();
    for (uint32_t i = 0; i < served.buffers.count; i++) {
        give_buffer(i);
    }
    give_copy();
    served.buffers.count = 0;
    served.overlay_count = 0;
}

/* Whatever was posted is on the screen, waited for as a flush waits. */
static bool wait_presented(void)
{
    for (uint32_t tick = 0; tick < FLUSH_TICKS; tick++) {
        post();
        if (!served.in_use) {
            return false;
        }
        if (!served.buffer_pending && served.header->presented == served.header->posted) {
            return true;
        }
        if (in_thread()) {
            thread_sleep(1);
        } else {
            scheduler_run();
        }
    }
    serial_write_line("GUI: the display server did not present a buffer in time");

    return false;
}

bool display_buffer_show(uint32_t index, bool whole, int32_t left, int32_t top, int32_t right,
                         int32_t bottom)
{
    if (!served.in_use || index >= served.buffers.count) {
        return false;
    }
    if (served.shown != index + 1U) {
        /* Another buffer, or the first: all of it, and the pointer over it. */
        served.shown = index + 1U;
        served.pointer_pending = true;
        served.pointer_sent = false;
        whole = true;
    }
    if (whole) {
        buffer_damage(0, 0, (int32_t) served.buffers.width, (int32_t) served.buffers.height);
    } else {
        buffer_damage(left, top, right, bottom);
    }

    return wait_presented();
}

static bool rects_meet(const DisplayRect *a, const DisplayRect *b)
{
    return a->left < b->right && b->left < a->right && a->top < b->bottom && b->top < a->bottom;
}

void display_overlay_set(const DisplayRect *rects, uint32_t count, const DisplayRect *drawn)
{
    bool same = count == served.overlay_count;
    bool met = false;

    if (count > DISPLAY_OVERLAY_MAX) {
        count = DISPLAY_OVERLAY_MAX;
        same = false;
    }
    for (uint32_t i = 0; i < count; i++) {
        const DisplayRect *now = &rects[i];

        if (same) {
            const DisplayRect *was = &served.overlay[i];

            same = now->left == was->left && now->top == was->top && now->right == was->right &&
                   now->bottom == was->bottom;
        }
        met = met || (drawn != NULL && rects_meet(now, drawn));
    }
    if (same && !met) {
        return;
    }

    bool showing = served.in_use && served.shown != 0;

    /* The areas the windows leave show the buffer again, and those they take the desktop. */
    for (uint32_t i = 0; showing && i < served.overlay_count; i++) {
        buffer_damage(served.overlay[i].left, served.overlay[i].top, served.overlay[i].right,
                      served.overlay[i].bottom);
    }
    for (uint32_t i = 0; i < count; i++) {
        served.overlay[i] = rects[i];
        if (showing) {
            buffer_damage(rects[i].left, rects[i].top, rects[i].right, rects[i].bottom);
        }
    }
    served.overlay_count = count;
    served.overlay_changed++;
    if (showing) {
        post();
    }
}

uint32_t display_overlay_count(void)
{
    return served.overlay_count;
}

void display_buffer_rows(uint32_t index, uint32_t top, uint32_t bottom)
{
    if (!served.in_use || served.shown != index + 1U || top >= bottom) {
        return;
    }
    buffer_damage(0, (int32_t) top, (int32_t) served.buffers.width, (int32_t) bottom);
}

static uint8_t nearest_index(uint32_t xrgb)
{
    uint32_t best = 0;
    uint32_t best_distance = UINT32_MAX;

    for (uint32_t index = 0; index < DISPLAY_BUFFER_COLOURS && best_distance != 0; index++) {
        uint32_t distance = 0;

        for (uint32_t shift = 0; shift < 24U; shift += 8U) {
            int32_t apart = (int32_t) (xrgb >> shift & 0xFFU) -
                            (int32_t) (served.colours[index] >> shift & 0xFFU);

            distance += (uint32_t) (apart * apart);
        }
        if (distance < best_distance) {
            best_distance = distance;
            best = index;
        }
    }

    return (uint8_t) best;
}

void display_buffer_draw(const DisplayRect *rect)
{
    const GfxSurface *desktop = display_desktop();
    const DisplayBuffers *buffers = &served.buffers;

    if (!served.in_use || served.shown == 0 || desktop == NULL || !desktop->plain ||
        buffers->format != DISPLAY_FORMAT_INDEX8) {
        return;
    }

    uint32_t left = rect->left > 0 ? (uint32_t) rect->left : 0;
    uint32_t top = rect->top > 0 ? (uint32_t) rect->top : 0;
    uint32_t right = rect->right > 0 ? (uint32_t) rect->right : 0;
    uint32_t bottom = rect->bottom > 0 ? (uint32_t) rect->bottom : 0;

    right = right < buffers->width ? right : buffers->width;
    right = right < desktop->width ? right : desktop->width;
    bottom = bottom < buffers->height ? bottom : buffers->height;
    bottom = bottom < desktop->height ? bottom : desktop->height;
    if (left >= right || top >= bottom) {
        return;
    }

    /* A window is mostly runs of one colour, so each run is looked up once. */
    uint32_t looked_up = 0;
    uint8_t index = nearest_index(looked_up);
    uint8_t *pixels = phys_to_virt(buffers->frames[served.shown - 1U].base);

    for (uint32_t y = top; y < bottom; y++) {
        const uint32_t *from = (const uint32_t *) (desktop->pixels + y * desktop->pitch);
        uint8_t *to = pixels + y * buffers->pitch;

        for (uint32_t x = left; x < right; x++) {
            uint32_t xrgb = from[x] & 0x00FFFFFFU;

            if (xrgb != looked_up) {
                looked_up = xrgb;
                index = nearest_index(xrgb);
            }
            to[x] = index;
        }
    }
    buffer_damage((int32_t) left, (int32_t) top, (int32_t) right, (int32_t) bottom);
}

/* The part of @p part on an INDEX8 buffer that is shown; false when there is none. */
static bool on_the_picture(const DisplayRect *part, DisplayRect *out)
{
    const DisplayBuffers *buffers = &served.buffers;

    if (!served.in_use || served.shown == 0 || buffers->format != DISPLAY_FORMAT_INDEX8) {
        return false;
    }
    out->left = part->left > 0 ? part->left : 0;
    out->top = part->top > 0 ? part->top : 0;
    out->right = part->right < (int32_t) buffers->width ? part->right : (int32_t) buffers->width;
    out->bottom =
        part->bottom < (int32_t) buffers->height ? part->bottom : (int32_t) buffers->height;

    return out->left < out->right && out->top < out->bottom;
}

static uint8_t *shown_row(int32_t y)
{
    const DisplayBuffers *buffers = &served.buffers;
    uint8_t *pixels = phys_to_virt(buffers->frames[served.shown - 1U].base);

    return pixels + (uint32_t) y * buffers->pitch;
}

void display_buffer_keep(const DisplayRect *kept, const DisplayRect *part, uint32_t *bits,
                         int32_t stride)
{
    DisplayRect rect;

    if (!on_the_picture(part, &rect)) {
        return;
    }
    for (int32_t y = rect.top; y < rect.bottom; y++) {
        const uint8_t *from = shown_row(y);
        uint32_t *to = &bits[(y - kept->top) * stride - kept->left];

        for (int32_t x = rect.left; x < rect.right; x++) {
            to[x] = (to[x] & 0x00FFFFFFU) | (uint32_t) from[x] << 24;
        }
    }
}

void display_buffer_put(const DisplayRect *kept, const DisplayRect *part, const uint32_t *bits,
                        int32_t stride)
{
    DisplayRect rect;

    if (!on_the_picture(part, &rect)) {
        return;
    }
    for (int32_t y = rect.top; y < rect.bottom; y++) {
        const uint32_t *from = &bits[(y - kept->top) * stride - kept->left];
        uint8_t *to = shown_row(y);

        for (int32_t x = rect.left; x < rect.right; x++) {
            to[x] = (uint8_t) (from[x] >> 24);
        }
    }
    buffer_damage(rect.left, rect.top, rect.right, rect.bottom);
}

void display_colours_set(const uint32_t *xrgb)
{
    memcpy(served.colours, xrgb, sizeof(served.colours));
    served.colours_pending = true;
    if (served.in_use && served.shown != 0) {
        /* Every pixel shows its new colour, though no byte changed. */
        buffer_damage(0, 0, (int32_t) served.buffers.width, (int32_t) served.buffers.height);
        post();
    }
}

void display_desktop_show(void)
{
    if (served.shown == 0) {
        return;
    }
    served.shown = 0;
    served.buffer_pending = false;
    (void) display_flush();
}

uint32_t display_card_memory(void)
{
    return served.in_use && served.header->version >= 4U ? served.header->card_memory : 0;
}

uint32_t display_shown(void)
{
    return served.shown;
}

/* The desktop is drawn at 32 bits whatever programs are told (ADR-415). */
static uint32_t reported_bits = 32U;

uint32_t display_reported_bits(void)
{
    return reported_bits;
}

void display_report_bits(uint32_t bits)
{
    reported_bits = bits;
}

/* A shown buffer's pixel where a window above the program's is: the desktop's (version 5). */
static uint32_t overlaid(uint32_t x, uint32_t y, uint32_t xrgb)
{
    for (uint32_t i = 0; i < served.overlay_count; i++) {
        const DisplayRect *rect = &served.overlay[i];

        if ((int32_t) x >= rect->left && (int32_t) x < rect->right && (int32_t) y >= rect->top &&
            (int32_t) y < rect->bottom && x < served.surface.width && y < served.surface.height) {
            const uint8_t *at = served.surface.pixels + y * served.surface.pitch + x * 4U;

            return *(const uint32_t *) at & 0x00FFFFFFU;
        }
    }

    return xrgb;
}

/* What one pixel of a shown buffer shows: its byte's colour, or its word widened. */
static uint32_t buffer_pixel(const DisplayBuffers *buffers, const uint8_t *row, uint32_t x)
{
    if (buffers->format == DISPLAY_FORMAT_INDEX8) {
        return served.colours[row[x]] & 0x00FFFFFFU;
    }

    bool five_five_five = buffers->format == DISPLAY_FORMAT_RGB555;
    uint32_t word = (uint32_t) row[x * 2U] | ((uint32_t) row[x * 2U + 1U] << 8);
    uint32_t red = five_five_five ? ((word >> 10) & 0x1FU) << 3 : (word >> 11) << 3;
    uint32_t green = five_five_five ? ((word >> 5) & 0x1FU) << 3 : ((word >> 5) & 0x3FU) << 2;

    return red << 16 | green << 8 | (word & 0x1FU) << 3;
}

/*
 * The shown buffer as the screen shows it, hashed as RGB24 rows (a test's
 * GUI_FRAME_HASH): each word widened as the server widens it, its fields moved
 * up, or each byte its colour, the desktop where a window above the program's is, and the pointer
 * over it all as the server draws it.
 */
bool display_shown_hash(uint8_t digest[SHA256_DIGEST_SIZE], uint32_t *width, uint32_t *height)
{
    if (served.shown == 0) {
        return false;
    }

    const DisplayBuffers *buffers = &served.buffers;
    const uint8_t *pixels = phys_to_virt(buffers->frames[served.shown - 1U].base);
    uint8_t chunk[HASH_CHUNK * 3U];
    Sha256 hash;

    sha256_init(&hash);
    for (uint32_t y = 0; y < buffers->height; y++) {
        for (uint32_t x = 0; x < buffers->width; x += HASH_CHUNK) {
            uint32_t count = buffers->width - x < HASH_CHUNK ? buffers->width - x : HASH_CHUNK;

            for (uint32_t i = 0; i < count; i++) {
                uint32_t xrgb =
                    overlaid(x + i, y, buffer_pixel(buffers, pixels + y * buffers->pitch, x + i));
                int32_t in_x = (int32_t) (x + i) - served.pointer_left;
                int32_t in_y = (int32_t) y - served.pointer_top;
                const GfxIconImage *image = served.pointer_image;

                if (served.pointer_shown && in_x >= 0 && in_y >= 0 &&
                    in_x < (int32_t) DISPLAY_POINTER_SIZE &&
                    in_y < (int32_t) DISPLAY_POINTER_SIZE) {
                    bool inside = image != NULL && (uint32_t) in_x < image->width &&
                                  (uint32_t) in_y < image->height;
                    bool keep = !inside || gfx_icon_masked(image, (uint32_t) in_x, (uint32_t) in_y);
                    uint32_t colour =
                        inside ? gfx_icon_xor(image, (uint32_t) in_x, (uint32_t) in_y) & 0x00FFFFFFU
                               : 0;

                    xrgb = (keep ? xrgb : 0U) ^ colour;
                }
                chunk[i * 3U] = (uint8_t) (xrgb >> 16);
                chunk[i * 3U + 1U] = (uint8_t) (xrgb >> 8);
                chunk[i * 3U + 2U] = (uint8_t) xrgb;
            }
            sha256_update(&hash, chunk, count * 3U);
        }
    }
    sha256_final(&hash, digest);
    *width = buffers->width;
    *height = buffers->height;

    return true;
}
