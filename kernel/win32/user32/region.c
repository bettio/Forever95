/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The rectangles of every region the window system keeps. A few fit in
 * place. A region that outgrows them moves to physical memory, whole pages
 * at a time, as list boxes and bitmaps do, so a region costs the kernel
 * image nothing however many rectangles it holds (ADR-147). The work is
 * the pure engine's (gui_rgn.h); an operation it cannot fit is done again
 * with twice the room.
 */

#include "gdi32_internal.h"
#include "user32_internal.h"

#include "gui_rgn.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "syscall.h"
#include "thread.h"

/* Region objects, and the DCs' and windows' regions to come. */
#define REGION_BODIES 384U

#define REGION_IN_PLACE 4U

/* PROVISIONAL: past this many rectangles an operation fails. */
#define REGION_MOST 16384U

typedef struct RegionBody
{
    bool held;
    /*
     * For one that goes with a running call (ADR-674): a place in the call's
     * part of its thread's kernel stack, and the thread.
     */
    uint32_t local;
    uint32_t tid;
    GuiRgn rgn;
    RECT in_place[REGION_IN_PLACE];
    bool paged;
    PhysRange range;
} RegionBody;

static RegionBody bodies[REGION_BODIES];

/* How many of them go with a call. */
static uint32_t locals;

static PhysAllocator *pages;

static void unpage(RegionBody *body)
{
    if (body->paged) {
        phys_release_range(pages, body->range);
        body->paged = false;
    }

    gui_rgn_init(&body->rgn, body->in_place, REGION_IN_PLACE);
}

static RegionBody *body_of(uint32_t region)
{
    if (region == 0 || region > REGION_BODIES || !bodies[region - 1].held) {
        return NULL;
    }

    return &bodies[region - 1];
}

uint32_t user32_region_new(void)
{
    for (uint32_t index = 0; index < REGION_BODIES; index++) {
        RegionBody *body = &bodies[index];

        if (!body->held) {
            body->held = true;
            body->paged = false;
            gui_rgn_init(&body->rgn, body->in_place, REGION_IN_PLACE);
            return index + 1;
        }
    }

    return 0;
}

void user32_region_free(uint32_t region)
{
    RegionBody *body = body_of(region);

    if (body == NULL) {
        return;
    }

    unpage(body);
    body->held = false;
    if (body->local != 0) {
        body->local = 0;
        locals--;
    }
}

GuiRgn *user32_region(uint32_t region)
{
    RegionBody *body = body_of(region);

    return body != NULL ? &body->rgn : NULL;
}

uint32_t user32_regions_held(void)
{
    uint32_t held = 0;

    for (uint32_t index = 0; index < REGION_BODIES; index++) {
        held += bodies[index].held ? 1U : 0U;
    }

    return held;
}

/* Room for at least @p count rectangles; what the region held is lost. */
static bool reserve(RegionBody *body, uint32_t count)
{
    if (count <= body->rgn.capacity) {
        return true;
    }
    if (count > REGION_MOST || pages == NULL) {
        return false;
    }

    uint32_t bytes = (uint32_t) (count * sizeof(RECT) + PHYS_FRAME_SIZE - 1U) &
                     ~(uint32_t) (PHYS_FRAME_SIZE - 1U);
    PhysRange range;

    if (phys_allocate_aligned_range(pages, bytes, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }

    unpage(body);
    body->paged = true;
    body->range = range;
    gui_rgn_init(&body->rgn, phys_to_virt(range.base), bytes / (uint32_t) sizeof(RECT));

    return true;
}

static void goes_with(RegionBody *body, uint32_t local, uint32_t tid)
{
    body->local = local;
    body->tid = tid;
    locals++;
}

/* The place noted is just under the call's trap frame, where no local is. */
void user32_region_with_call(uint32_t region, bool with)
{
    RegionBody *body = body_of(region);
    const TrapFrame *frame = syscall_frame();

    if (body == NULL) {
        return;
    }
    if (body->local != 0) {
        body->local = 0;
        locals--;
    }
    if (with && frame != NULL) {
        goes_with(body, (uint32_t) (uintptr_t) frame - sizeof(uint32_t), thread_current()->tid);
    }
}

void user32_regions_left(uint32_t tid, uint32_t address)
{
    user32_rooms_left(tid, address);
    for (uint32_t region = 1; locals != 0 && region <= REGION_BODIES; region++) {
        const RegionBody *body = &bodies[region - 1];

        if (body->held && body->local != 0 && body->tid == tid && body->local < address) {
            user32_region_free(region);
        }
    }
}

/* The older room of a region, and that of any whose place on the stack it has taken. */
static void free_replaced(const GuiRegion *region)
{
    uint32_t local = (uint32_t) (uintptr_t) region;

    for (uint32_t index = 0; locals != 0 && index < REGION_BODIES; index++) {
        const RegionBody *body = &bodies[index];

        if (body->held && body->local < local + sizeof(GuiRegion) &&
            local < body->local + sizeof(GuiRegion) && body->rgn.rects != region->given) {
            user32_region_free(index + 1);
        }
    }
}

/*
 * Room for a visible region's pieces (ADR-674). The region is a local of a
 * kernel call, which only leaves it behind, and which may never come back:
 * a program can end inside a message the call sent. So the room is the
 * thread's, and goes when the call returns or the thread ends. A call can
 * last as long as a dialog box, so it also goes when the region asks again,
 * or another one that lies where it was: a thread never holds room for more
 * regions than its stack does. One that is not on the running thread's
 * stack would outlive its room, and gets none.
 */
static RECT *region_room(const GuiRegion *region, uint32_t rects)
{
    const Thread *thread = thread_current();
    uint32_t local = (uint32_t) (uintptr_t) region;

    if (thread == NULL || local < thread->kernel_stack.base || local >= thread->kernel_stack.top) {
        return NULL;
    }

    free_replaced(region);

    uint32_t room = user32_region_new();
    RegionBody *body = body_of(room);

    if (body == NULL || !reserve(body, rects)) {
        user32_region_free(room);
        return NULL;
    }
    goes_with(body, local, thread->tid);

    return body->rgn.rects;
}

void user32_region_init(PhysAllocator *allocator)
{
    pages = allocator;
    gui_region_set_room(region_room);
}

static bool copy_into(RegionBody *out, const GuiRgn *source)
{
    if (&out->rgn == source) {
        return true;
    }

    return reserve(out, source->count) && gui_rgn_copy(&out->rgn, source);
}

static bool combine_into(RegionBody *out, const GuiRgn *a, const GuiRgn *b, uint32_t mode)
{
    while (!gui_rgn_combine(&out->rgn, a, b, mode)) {
        if (!reserve(out, out->rgn.capacity * 2U)) {
            return false;
        }
    }

    return true;
}

/*
 * A combination into one of its own sources is built in a region of its
 * own first, which gives back whatever room it took once the result is
 * copied over: nothing is kept between calls.
 */
static bool combine_through(RegionBody *into, const GuiRgn *a, const GuiRgn *b, uint32_t mode)
{
    uint32_t spare = user32_region_new();
    RegionBody *body = body_of(spare);
    bool done = body != NULL && combine_into(body, a, b, mode) && copy_into(into, &body->rgn);

    user32_region_free(spare);

    return done;
}

bool user32_region_set_rect(uint32_t region, RECT rect)
{
    RegionBody *body = body_of(region);

    return body != NULL && gui_rgn_set_rect(&body->rgn, rect);
}

bool user32_region_set_round_rect(uint32_t region, RECT box, int32_t corner_width,
                                  int32_t corner_height)
{
    RegionBody *body = body_of(region);

    return body != NULL && reserve(body, gui_rgn_ellipse_rows(box)) &&
           gui_rgn_set_round_rect(&body->rgn, box, corner_width, corner_height);
}

bool user32_region_combine(uint32_t out, uint32_t a, uint32_t b, uint32_t mode)
{
    RegionBody *into = body_of(out);
    RegionBody *first = body_of(a);
    RegionBody *second = mode == GUI_RGN_COPY ? first : body_of(b);

    if (into == NULL || first == NULL || second == NULL) {
        return false;
    }
    if (mode == GUI_RGN_COPY) {
        return copy_into(into, &first->rgn);
    }
    if (into != first && into != second) {
        return combine_into(into, &first->rgn, &second->rgn, mode);
    }

    return combine_through(into, &first->rgn, &second->rgn, mode);
}

bool user32_region_combine_rect(uint32_t region, RECT rect, uint32_t mode)
{
    RegionBody *body = body_of(region);
    RECT one[1];
    GuiRgn shape;

    if (body == NULL) {
        return false;
    }

    gui_rgn_init(&shape, one, 1);
    gui_rgn_set_rect(&shape, rect);

    return combine_through(body, &body->rgn, &shape, mode);
}

bool user32_region_from_pieces(uint32_t region, const RECT *pieces, uint32_t count)
{
    RegionBody *body = body_of(region);

    if (body == NULL) {
        return false;
    }
    while (!gui_rgn_from_pieces(&body->rgn, pieces, count)) {
        if (!reserve(body, body->rgn.capacity * 2U)) {
            return false;
        }
    }

    return true;
}

uint32_t user32_region_and(const GuiRgn *a, const GuiRgn *b)
{
    uint32_t region = user32_region_new();
    RegionBody *body = body_of(region);

    if (body == NULL || !combine_into(body, a, b, GUI_RGN_AND)) {
        user32_region_free(region);
        return 0;
    }

    return region;
}

bool user32_region_copy_rgn(uint32_t region, const GuiRgn *source)
{
    RegionBody *body = body_of(region);

    return body != NULL && copy_into(body, source);
}

void user32_region_offset(uint32_t region, int32_t dx, int32_t dy)
{
    RegionBody *body = body_of(region);

    if (body != NULL) {
        gui_rgn_offset(&body->rgn, dx, dy);
    }
}

uint32_t user32_region_object(uint32_t hrgn)
{
    GuiGdiObject object;

    if (hrgn == 0 || !gui_gdi_find(&user32_desktop()->gdi, hrgn, &object) ||
        object.kind != GuiGdiRegion) {
        return 0;
    }

    return object.region;
}

/* A GDI object is gone: a bitmap's pixels and a region's rectangles go with it. */
void user32_gdi_freed(void *context, const GuiGdiObject *object, uint32_t slot)
{
    user32_bitmap_freed(context, object, slot);
    gdi32_palette_freed(object, slot);
    if (object->kind == GuiGdiRegion) {
        user32_region_free(object->region);
    }
}

/* A DC's state is gone: its own regions go with it. */
void user32_dc_dropped(void *context, const GuiDc *state)
{
    (void) context;
    user32_region_free(state->clip_region);
    user32_region_free(state->meta_region);
    gdi32_path_release(state->path);
}
