/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The component calls (component_abi.h, ADR-176): the only way a component
 * reaches the kernel. A component is no Win32 program, so every other ID it
 * could send, a system DLL's or a private call's, is refused, and so is a
 * component call that breaks the calls' rules; a refusal ends the component.
 */

#include "component.h"
#include "component_irq.h"
#include "component_time.h"

#include "abi.h"
#include "address_space.h"
#include "entropy.h"
#include "fm.h"
#include "fm_server.h"
#include "libk.h"
#include "net_client.h"
#include "panic.h"
#include "physmap.h"
#include "scheduler.h"
#include "serial.h"
#include "sound_buffers.h"
#include "sound_server.h"
#include "thread.h"
#include "user_access.h"
#include "vm.h"
#include "volume.h"
#include "wave.h"

#ifdef CONFIG_GUI
#include "boot_info.h"
#include "card_memory.h"
#include "display.h"
#include "display_server.h"
#include "served.h"
#endif

#ifdef CONFIG_VM86
#include "bios_run.h"
#include "low.h"
#include "run.h"
#include "user_startup.h"
#endif

/* The line a component writes, its framing and name included, as one serial line. */
#define COMPONENT_OUTPUT_MARKER "COMPONENT_OUT: "

__attribute__((noreturn)) static void refuse(const Component *component, const char *reason,
                                             uint32_t value)
{
    serial_write("COMPONENT: ");
    serial_write(component->name);
    serial_write(" refused ");
    serial_write(reason);
    serial_write_hex8(value);
    serial_putc('\n');

    process_stop();
}

/*
 * One line, which nothing in it can end early or turn into another: a line
 * break or any other control character becomes a question mark, so a
 * component can never start a line of its own on the serial line (ADR-029's
 * reasoning for programs).
 */
static void serve_debug(const Component *component, const TrapFrame *frame)
{
    char text[COMPONENT_DEBUG_LINE_MAX];
    uint32_t length = frame->edx < sizeof(text) ? frame->edx : sizeof(text);

    if (!user_copy_from(process_space_of(component->process), text, frame->ecx, length)) {
        refuse(component, "debug text at ", frame->ecx);
    }

    serial_write(COMPONENT_OUTPUT_MARKER);
    serial_write(component->name);
    serial_write(": ");
    for (uint32_t i = 0; i < length; i++) {
        char c = text[i];

        serial_putc(c >= ' ' && c != 0x7F ? c : '?');
    }
    serial_putc('\n');
}

/*
 * A boot module's bytes, copied into the component's memory (ADR-178): from
 * an offset, as many as there are before the module's end. The catalog itself
 * is never written (ADR-048), so whatever a component changes it keeps in its
 * own memory. Asking for no bytes answers the module's size.
 */
static void serve_module_read(const Component *component, TrapFrame *frame)
{
    char name[COMPONENT_MODULE_NAME_SIZE];
    const VmSpace *space = process_space_of(component->process);
    uint32_t length = frame->edx;

    if (length == 0 || length >= sizeof(name)) {
        refuse(component, "a module name of length ", length);
    }
    if (!user_copy_from(space, name, frame->ecx, length)) {
        refuse(component, "a module name at ", frame->ecx);
    }
    name[length] = '\0';

    const BootObject *object =
        component->catalog != NULL ? boot_objects_find(component->catalog, name) : NULL;

    if (object == NULL) {
        frame->eax = COMPONENT_NO_MODULE;
        return;
    }

    uint32_t size = object->bytes.size;

    if (frame->edi == 0) {
        frame->eax = size;
        return;
    }

    uint32_t offset = frame->ebx;
    uint32_t count = offset < size ? size - offset : 0;

    if (count > frame->edi) {
        count = frame->edi;
    }
    if (count != 0 && !user_copy_to(space, frame->esi, boot_object_data(object) + offset, count)) {
        refuse(component, "module bytes to ", frame->esi);
    }
    frame->eax = count;
}

/*
 * The kernel's end of the channels file systems' servers offer it (ADR-178):
 * no component, but a link to it says which drive notified.
 */
static Component kernel_end;

/*
 * The kernel's end of the channel the audio server offers it (ADR-386): no
 * component either, and the one sound device it serves.
 */
static Component wave_end;

/* The kernel's end of the channel the network process offers it (ADR-702). */
static Component network_end;

/* The kernel's end of the channel an FM chip's driver offers it (ADR-729). */
static Component fm_end;

#ifdef CONFIG_GUI
/* The kernel's end of the channel a display server offers it (ADR-402): the one desktop. */
static Component display_end;
#endif

/* The region of the component's own that is mapped at address, or NULL. */
static ComponentRegion *region_at(const Component *component, uint32_t address)
{
    uint32_t frame;

    if ((address & (PHYS_FRAME_SIZE - 1U)) != 0 ||
        !vm_lookup(process_space_of(component->process), address, &frame, NULL)) {
        return NULL;
    }
    for (uint32_t i = 0; i < component->mapped_len; i++) {
        if (component->mapped[i]->frames.base == frame) {
            return component->mapped[i];
        }
    }

    return NULL;
}

/*
 * A file system's server offers a drive (ADR-178): its request region must be
 * one of its maps, which nobody else maps, large enough and laid out as the
 * protocol says, and its channel one the start list left unused. The channel
 * then reaches the kernel's end, and the kernel writes requests into the
 * region through the direct map, which a contiguous region makes one range.
 */
static void serve_offer_drive(Component *component, TrapFrame *frame)
{
    uint32_t letter = frame->ecx & ~0x20U;
    uint32_t channel = frame->ebx;

    if (letter < 'A' || letter > 'Z') {
        refuse(component, "a drive letter ", frame->ecx);
    }
    if (channel >= COMPONENT_CHANNELS || component->links[channel].peer != NULL) {
        refuse(component, "a channel taken: ", channel);
    }

    ComponentRegion *region = region_at(component, frame->edx);

    if (region == NULL || region->references != 1 || region->frames.size < sizeof(FsRegion)) {
        refuse(component, "a request region at ", frame->edx);
    }

    const FsRegion *view = phys_to_virt(region->frames.base);

    if (view->magic != FS_REGION_MAGIC || view->version != FS_REGION_VERSION ||
        view->slots != FS_SLOTS) {
        refuse(component, "a request region of another protocol at ", frame->edx);
    }
    if (!volume_offer(component, letter, region, channel)) {
        frame->eax = 0;
        return;
    }

    ComponentLink link = {&kernel_end, 0, letter - 'A'};

    component->links[channel] = link;
    component->notifies |= (uint64_t) 1 << channel;
    frame->eax = 1;
}

#ifdef CONFIG_VM86
_Static_assert(sizeof(BiosRun) == 64, "a component's run is the monitor's block");
_Static_assert(BIOS_EVENT_NOT_RUN == VM86_EVENT_NOT_RUN &&
                   BIOS_EVENT_INTERRUPT == VM86_EVENT_INTERRUPT &&
                   BIOS_EVENT_PORT == VM86_EVENT_PORT && BIOS_EVENT_HALT == VM86_EVENT_HALT &&
                   BIOS_EVENT_FAULT == VM86_EVENT_FAULT &&
                   BIOS_EVENT_STOPPED == VM86_EVENT_STOPPED &&
                   BIOS_STOPPED_DEADLINE == VM86_STOPPED_DEADLINE,
               "a component's events are the monitor's");

/* GetTickCount's step, which the monitor's deadlines are counted in. */
#define BIOS_MILLISECONDS_PER_TICK 10U

/* The BIOS's megabyte (ADR-401): for the component its list gives it to, one space at a time. */
static void serve_bios_megabyte(Component *component, TrapFrame *frame)
{
    if (!component->bios) {
        refuse(component, "the BIOS without a grant ", 0);
    }

    switch (vm86_low_give_physical(process_space(), process_vm86_low(process_current()))) {
    case Vm86PhysicalGiven:
        frame->eax = COMPONENT_BIOS_GIVEN;
        return;
    case Vm86PhysicalBusy:
        frame->eax = COMPONENT_BIOS_BUSY;
        return;
    case Vm86PhysicalNoMemory:
        frame->eax = COMPONENT_BIOS_NO_MEMORY;
        return;
    default:
        refuse(component, "the BIOS over a megabyte of its own ", 0);
    }
}

/* A run there, DOSHOST's timed one (ADR-303), its time capped and counted from now. */
static void serve_bios_run(Component *component, TrapFrame *frame)
{
    if (!component->bios) {
        refuse(component, "a BIOS run without a grant ", 0);
    }

    uint32_t milliseconds =
        frame->edx < COMPONENT_BIOS_TIMEOUT_MAX ? frame->edx : COMPONENT_BIOS_TIMEOUT_MAX;
    uint32_t until = scheduler_ticks() * BIOS_MILLISECONDS_PER_TICK + milliseconds;

    frame->eax = vm86_run_serve(frame->ecx, true, until);
}
#endif

/*
 * The audio server offers a sound device (ADR-386): its region for the
 * kernel must be one of its maps, which nobody else maps, large enough and
 * marked as sound_server.h says; its data region one of its maps, which the
 * driver maps too; its channel one the start list left unused. The kernel
 * reaches both regions through the direct map, which a contiguous region
 * makes one range each.
 */
static void serve_offer_sound(Component *component, TrapFrame *frame)
{
    uint32_t channel = frame->ebx;

    if (channel >= COMPONENT_CHANNELS || component->links[channel].peer != NULL) {
        refuse(component, "a channel taken: ", channel);
    }

    ComponentRegion *control = region_at(component, frame->ecx);
    ComponentRegion *data = region_at(component, frame->edx);

    if (control == NULL || control->references != 1 ||
        control->frames.size < SOUND_SERVER_REGION_SIZE) {
        refuse(component, "a sound region at ", frame->ecx);
    }
    if (data == NULL || data == control) {
        refuse(component, "a data region at ", frame->edx);
    }

    const SoundServerHeader *view = phys_to_virt(control->frames.base);

    if (view->magic != SOUND_SERVER_MAGIC || view->version != SOUND_SERVER_VERSION) {
        refuse(component, "a sound region of another protocol at ", frame->ecx);
    }
    if (!wave_offer(component, control, data, channel)) {
        frame->eax = 0;
        return;
    }

    ComponentLink link = {&wave_end, 0, 0};

    component->links[channel] = link;
    component->notifies |= (uint64_t) 1 << channel;
    frame->eax = 1;
}

/*
 * The network process offers the machine's network (ADR-702): its region must
 * be one of its maps, which nobody else maps and which holds a NetRegion, its
 * channel one the start list left unused. What the region says is looked at
 * when the process notifies the kernel, as it may not serve it yet.
 */
static void serve_offer_network(Component *component, TrapFrame *frame)
{
    uint32_t channel = frame->ebx;

    if (channel >= COMPONENT_CHANNELS || component->links[channel].peer != NULL) {
        refuse(component, "a channel taken: ", channel);
    }

    ComponentRegion *region = region_at(component, frame->ecx);

    if (region == NULL || region->references != 1 || region->frames.size < sizeof(NetRegion)) {
        refuse(component, "a network region at ", frame->ecx);
    }
    if (!net_client_offer(component, region, channel)) {
        frame->eax = 0;
        return;
    }

    ComponentLink link = {&network_end, 0, 0};

    component->links[channel] = link;
    component->notifies |= (uint64_t) 1 << channel;
    frame->eax = 1;
}

/*
 * An FM chip's driver offers it to the kernel (ADR-729): its page, one of its
 * maps that nobody else maps, marked as fm_server.h says, and a channel the
 * start list left unused. The driver has nothing to tell the kernel, so the
 * channel goes one way.
 */
static void serve_offer_fm(Component *component, TrapFrame *frame)
{
    uint32_t channel = frame->edx;

    if (channel >= COMPONENT_CHANNELS || component->links[channel].peer != NULL) {
        refuse(component, "a channel taken: ", channel);
    }

    ComponentRegion *region = region_at(component, frame->ecx);

    if (region == NULL || region->references != 1 || region->frames.size < FM_SERVER_REGION_SIZE) {
        refuse(component, "an FM region at ", frame->ecx);
    }

    const FmServer *view = phys_to_virt(region->frames.base);

    if (view->magic != FM_SERVER_MAGIC || view->version != FM_SERVER_VERSION) {
        refuse(component, "an FM region of another protocol at ", frame->ecx);
    }
    if (!fm_offer(component, region, channel)) {
        frame->eax = 0;
        return;
    }

    ComponentLink link = {&fm_end, 0, 0};

    component->links[channel] = link;
    frame->eax = 1;
}

#ifdef CONFIG_GUI
/*
 * A display server offers the kernel a display (ADR-402): its page for the
 * kernel and its surface, each one of its maps that nobody else maps, the
 * page marked as display_server.h says, the surface the desktop's size; its
 * channel one the start list left unused. The kernel reaches both through
 * the direct map, a contiguous region being one range.
 */
static void serve_offer_display(Component *component, TrapFrame *frame)
{
    uint32_t channel = frame->ebx;

    if (channel >= COMPONENT_CHANNELS || component->links[channel].peer != NULL) {
        refuse(component, "a channel taken: ", channel);
    }

    ComponentRegion *control = region_at(component, frame->ecx);
    ComponentRegion *surface = region_at(component, frame->edx);

    if (control == NULL || control->references != 1 ||
        control->frames.size < DISPLAY_SERVER_REGION_SIZE) {
        refuse(component, "a display region at ", frame->ecx);
    }
    if (surface == NULL || surface == control || surface->references != 1 ||
        surface->frames.size <
            DISPLAY_DESKTOP_WIDTH * DISPLAY_DESKTOP_HEIGHT * GFX_BYTES_PER_PIXEL) {
        refuse(component, "a surface at ", frame->edx);
    }

    const DisplayServerHeader *view = phys_to_virt(control->frames.base);

    if (view->magic != DISPLAY_SERVER_MAGIC || view->version != DISPLAY_SERVER_VERSION) {
        refuse(component, "a display region of another protocol at ", frame->ecx);
    }
    if (!display_served_offer(component, control, surface, frame->edx, channel)) {
        frame->eax = 0;
        return;
    }

    ComponentLink link = {&display_end, 0, 0};

    component->links[channel] = link;
    component->notifies |= (uint64_t) 1 << channel;
    frame->eax = 1;
}

#define PAGE_MASK 0xFFFU
#define ADDRESSES_END 0x100000000ULL

/*
 * The boot loader's framebuffer, described for the component; false when there
 * is none to map. A text screen, which GRUB hands over where the card has no
 * mode it could set, is none: its memory holds characters.
 */
static bool boot_framebuffer(Component *component, TrapFrame *frame, uint64_t *address,
                             uint64_t *size)
{
    const BootInfo *info = display_boot_info();

    if (info == NULL || !info->has_framebuffer || info->framebuffer.type != BootFramebufferRgb ||
        info->framebuffer.address >= ADDRESSES_END) {
        return false;
    }

    const BootFramebuffer *boot = &info->framebuffer;
    DisplayFramebuffer described;

    memset(&described, 0, sizeof(described));
    described.address = (uint32_t) boot->address;
    described.width = boot->width;
    described.height = boot->height;
    described.pitch = boot->pitch;
    described.bits_per_pixel = boot->bits_per_pixel;
    described.red_shift = boot->red_shift;
    described.red_bits = boot->red_bits;
    described.green_shift = boot->green_shift;
    described.green_bits = boot->green_bits;
    described.blue_shift = boot->blue_shift;
    described.blue_bits = boot->blue_bits;
    if (!user_copy_to(process_space_of(component->process), frame->esi, &described,
                      sizeof(described))) {
        refuse(component, "a framebuffer's description to ", frame->esi);
    }
    *address = boot->address;
    *size = (uint64_t) boot->pitch * boot->height;

    return true;
}

/*
 * A framebuffer into the component that its list gives one (ADR-402): any
 * range of physical memory no RAM of the loader's map is in, page-aligned,
 * no larger than COMPONENT_FRAMEBUFFER_MAX, mapped like a shared region,
 * which leaves its frames alone when it goes, and write combined where the CPU
 * can (ADR-785).
 */
static void serve_map_framebuffer(Component *component, TrapFrame *frame)
{
    if (!component->framebuffer) {
        refuse(component, "a framebuffer without a grant ", 0);
    }

    uint64_t address = frame->ecx;
    uint64_t size = frame->edx;

    frame->eax = 0;
    if (address == 0 && !boot_framebuffer(component, frame, &address, &size)) {
        return;
    }
    size = (size + PAGE_MASK) & ~(uint64_t) PAGE_MASK;
    if (size == 0 || size > COMPONENT_FRAMEBUFFER_MAX || (address & PAGE_MASK) != 0 ||
        address + size > ADDRESSES_END ||
        boot_info_overlaps_ram(display_boot_info(), address, size)) {
        return;
    }
    card_memory_combine_range((uint32_t) address, (uint32_t) size);
    if (address_space_share(process_address_space_of(component->process), frame->ebx,
                            (uint32_t) size, (uint32_t) address, PAGE_READWRITE,
                            VmPageWritable | VmPageUser | card_memory_page_flags()) != RegionsOk) {
        return;
    }
    frame->eax = 1;
}
#endif

/*
 * A notification sets the other end's bit, which stays until that component
 * waits, however many come before: Microkit's notifications are binary
 * semaphores. One to a component not started yet waits for it; one to a
 * component that has ended, or whose entry another has taken, reaches nobody.
 */
static void deliver(const ComponentLink *link)
{
    Component *peer = link->peer;

    if (peer == &kernel_end) {
        volume_notified(link->peer_id);
        return;
    }
    if (peer == &wave_end) {
        wave_notified();
        return;
    }
    if (peer == &network_end) {
        net_client_notified();
        return;
    }
    if (peer == &fm_end) {
        return;
    }
#ifdef CONFIG_GUI
    if (peer == &display_end) {
        display_served_notified();
        return;
    }
#endif
    if (!peer->in_use || peer->generation != link->peer_generation || peer->ended) {
        return;
    }

    peer->pending |= (uint64_t) 1 << link->peer_id;

    Thread *waiter = wait_queue_pop(&peer->waiting);

    if (waiter != NULL) {
        scheduler_wake(waiter, 0);
    }
}

void component_notify_from_kernel(Component *component, uint32_t generation, uint32_t channel)
{
    ComponentLink link = {component, generation, channel};

    deliver(&link);
}

static void notify(Component *component, uint32_t channel)
{
    if (channel >= COMPONENT_CHANNELS || (component->notifies & ((uint64_t) 1 << channel)) == 0) {
        refuse(component, "channel ", channel);
    }

    deliver(&component->links[channel]);
}

/* A component's message registers, through the direct map: its page is always committed. */
static uint64_t *registers_of(const Component *component)
{
    uint32_t page;

    if (!vm_lookup(process_space_of(component->process), COMPONENT_PAGE_ADDRESS, &page, NULL)) {
        panic("a component's page is gone");
    }

    return phys_to_virt(page);
}

/* As many as the message info says, from one page to the other; seL4 carries 120 at most. */
static void copy_registers(const Component *from, const Component *to, uint32_t msginfo)
{
    uint32_t count = msginfo & COMPONENT_MSGINFO_LENGTH;

    if (count > COMPONENT_MESSAGE_REGISTERS) {
        count = COMPONENT_MESSAGE_REGISTERS;
    }
    memcpy(registers_of(to), registers_of(from), count * sizeof(uint64_t));
}

/*
 * A protected call: the caller waits on the callee's queue of callers, and
 * the callee, if it waits, is woken to take it. A callee that has ended
 * leaves its caller waiting for good, as an endpoint on seL4 outlives its
 * server.
 */
static void serve_ppcall(Component *component, TrapFrame *frame)
{
    uint32_t channel = frame->ecx;

    if (channel >= COMPONENT_CHANNELS || (component->calls & ((uint64_t) 1 << channel)) == 0) {
        refuse(component, "channel ", channel);
    }

    const ComponentLink *link = &component->links[channel];
    Component *callee = link->peer;
    bool reachable =
        callee->in_use && callee->generation == link->peer_generation && !callee->ended;

    component->call_id = link->peer_id;
    component->call_msginfo = frame->edx;
    if (reachable) {
        Thread *waiter = wait_queue_pop(&callee->waiting);

        if (waiter != NULL) {
            scheduler_wake(waiter, 0);
        }
    }

    frame->eax = thread_wait_for_reply(reachable ? &callee->callers : NULL);
}

/*
 * The answer to the call the component took last: its registers go to the
 * caller's page, and the caller goes on with the reply's message info. A
 * caller that has ended since hears nothing.
 */
static void reply(Component *component, uint32_t msginfo)
{
    Component *caller = component->serving;

    if (caller == NULL) {
        refuse(component, "a reply to no call: ", msginfo);
    }
    component->serving = NULL;

    if (!caller->in_use || caller->generation != component->serving_generation || caller->ended) {
        return;
    }

    copy_registers(component, caller, msginfo);
    scheduler_wake(process_primary_thread(caller->process), msginfo);
}

/*
 * What libmicrokit's loop does in one system call: the deferred notification
 * goes out, then the reply to the call it served, then the component waits
 * for whatever comes next. Notifications come first, all at once, as seL4's
 * receive takes a bound notification before an endpoint's caller; then the
 * callers, in the order they called. Its first wait is when its init() has
 * returned: it is ready.
 */
static void serve_wait(Component *component, TrapFrame *frame)
{
    if (frame->ecx != COMPONENT_NO_CHANNEL) {
        notify(component, frame->ecx);
    }
    if (frame->ebx != 0) {
        reply(component, frame->edx);
    }

    if (!component->ready) {
        component_irqs_open(component);
    }
    component->ready = true;
    for (;;) {
        if (component->pending != 0) {
            uint64_t channels = component->pending;

            component->pending = 0;
            frame->eax = COMPONENT_EVENT_NOTIFIED;
            frame->ecx = (uint32_t) channels;
            frame->edx = (uint32_t) (channels >> 32);
            return;
        }

        Thread *calling = wait_queue_pop(&component->callers);

        if (calling != NULL) {
            Component *caller = component_of(calling->process);

            copy_registers(caller, component, caller->call_msginfo);
            component->serving = caller;
            component->serving_generation = caller->generation;
            frame->eax = COMPONENT_EVENT_PROTECTED;
            frame->ecx = caller->call_id;
            frame->edx = caller->call_msginfo;
            return;
        }

        thread_wait_for_component(&component->waiting);
    }
}

/*
 * A timed wait for one channel inside an entry point (ADR-572): the channel's
 * notification is taken when it comes, the others are left for the next
 * wait, and callers stay queued, so the call being answered is never
 * replaced. The wait blocks with a deadline, the one way a deadline is set.
 */
#define WAIT_CHANNEL_TICK_MS 10U

static void serve_wait_channel(Component *component, TrapFrame *frame)
{
    uint32_t channel = frame->ecx;
    uint32_t milliseconds = frame->edx;

    if (channel >= COMPONENT_CHANNELS ||
        (!component_irq_channel(component, channel) && component->links[channel].peer == NULL)) {
        refuse(component, "to wait for channel ", channel);
    }
    if (milliseconds == 0 || milliseconds > COMPONENT_WAIT_CHANNEL_MAX) {
        refuse(component, "to wait for milliseconds ", milliseconds);
    }

    uint64_t bit = (uint64_t) 1 << channel;
    uint32_t ticks = (milliseconds + WAIT_CHANNEL_TICK_MS - 1U) / WAIT_CHANNEL_TICK_MS;
    uint32_t deadline = scheduler_ticks() + ticks;

    component->awaiting = channel;
    component_irq_awaited(component, channel);
    for (;;) {
        if ((component->pending & bit) != 0) {
            component->pending &= ~bit;
            frame->eax = 1;
            break;
        }

        int32_t left = (int32_t) (deadline - scheduler_ticks());

        if (left <= 0 || thread_wait_for_component_timed(&component->waiting, (uint32_t) left)) {
            /* A notification that came with the deadline is still taken. */
            frame->eax = (component->pending & bit) != 0 ? 1U : 0U;
            component->pending &= ~bit;
            break;
        }
    }
    component->awaiting = COMPONENT_NO_CHANNEL;
}

/* The channel is the component's own: none of its interrupts, and nobody at its other end. */
static void serve_timeout(Component *component, TrapFrame *frame)
{
    uint32_t channel = frame->ecx;

    if (channel >= COMPONENT_CHANNELS || component->links[channel].peer != NULL ||
        component_irq_channel(component, channel)) {
        refuse(component, "a timeout on channel ", channel);
    }
    if (frame->edx > COMPONENT_TIMEOUT_MAX) {
        refuse(component, "a timeout of milliseconds ", frame->edx);
    }

    component_timeout_set(component, channel, frame->edx);
    frame->eax = 0;
}

static void serve_time(TrapFrame *frame)
{
    uint64_t counts = scheduler_counts();

    frame->eax = (uint32_t) counts;
    frame->edx = (uint32_t) (counts >> 32);
}

/* A region of its own for each piece, which the component gives back by its address. */
static void serve_memory_take(const Component *component, TrapFrame *frame)
{
    AddressSpace *space = process_address_space_of(component->process);
    uint32_t size = frame->ecx;
    uint32_t base;

    if (size == 0) {
        frame->eax = (uint32_t) phys_usable_bytes(space->allocator);
        return;
    }

    frame->eax = 0;
    if (size > COMPONENT_ARENA_END - COMPONENT_ARENA_BASE) {
        return;
    }
    size = (size + PHYS_FRAME_SIZE - 1U) & ~(PHYS_FRAME_SIZE - 1U);
    if (address_space_reserve(space, 0, size, RegionTaken, PAGE_READWRITE, &base) != RegionsOk) {
        return;
    }
    if (address_space_commit(space, base, size, PAGE_READWRITE, VmPageWritable | VmPageUser) !=
        RegionsOk) {
        address_space_release(space, base);
        return;
    }
    frame->eax = base;
}

static void serve_memory_give(const Component *component, TrapFrame *frame)
{
    AddressSpace *space = process_address_space_of(component->process);
    const Region *region = regions_lookup(&space->regions, frame->ecx);

    if (region == NULL || region->kind != RegionTaken || region->range.base != frame->ecx) {
        refuse(component, "to give back memory at ", frame->ecx);
    }

    address_space_release(space, frame->ecx);
    frame->eax = 0;
}

static void serve_random(const Component *component, TrapFrame *frame)
{
    uint8_t bytes[COMPONENT_RANDOM_MAX];
    uint32_t size = frame->edx;

    if (size == 0 || size > sizeof(bytes)) {
        refuse(component, "random bytes in number ", size);
    }

    entropy_take(bytes, size);
    if (!user_copy_to(process_space_of(component->process), frame->ecx, bytes, size)) {
        refuse(component, "random bytes to ", frame->ecx);
    }
    frame->eax = 0;
}

void component_calls_serve(TrapFrame *frame)
{
    Component *component = component_of(process_current());

    switch (frame->eax) {
    case COMPONENT_CALL_WAIT:
        serve_wait(component, frame);
        return;

    case COMPONENT_CALL_NOTIFY:
        notify(component, frame->ecx);
        frame->eax = 0;
        return;

    case COMPONENT_CALL_PPCALL:
        serve_ppcall(component, frame);
        return;

    case COMPONENT_CALL_DEBUG:
        serve_debug(component, frame);
        frame->eax = 0;
        return;

    case COMPONENT_CALL_MODULE_READ:
        serve_module_read(component, frame);
        return;

    case COMPONENT_CALL_OFFER_DRIVE:
        serve_offer_drive(component, frame);
        return;

    case COMPONENT_CALL_OFFER_SOUND:
        serve_offer_sound(component, frame);
        return;

    case COMPONENT_CALL_OFFER_NETWORK:
        serve_offer_network(component, frame);
        return;

    case COMPONENT_CALL_OFFER_FM:
        serve_offer_fm(component, frame);
        return;

    case COMPONENT_CALL_SOUND_NEXT:
    case COMPONENT_CALL_SOUND_DONE:
        if (!wave_is_server(component)) {
            refuse(component,
                   "a buffer's call from a component not the sound server: ", frame->eax);
        }
        if (frame->eax == COMPONENT_CALL_SOUND_NEXT) {
            sound_buffers_serve_next(frame);
        } else {
            sound_buffers_serve_done(frame);
        }
        return;

#ifdef CONFIG_GUI
    case COMPONENT_CALL_OFFER_DISPLAY:
        serve_offer_display(component, frame);
        return;

    case COMPONENT_CALL_MAP_FRAMEBUFFER:
        serve_map_framebuffer(component, frame);
        return;
#endif

    case COMPONENT_CALL_WAIT_CHANNEL:
        serve_wait_channel(component, frame);
        return;

    case COMPONENT_CALL_TIMEOUT:
        serve_timeout(component, frame);
        return;

    case COMPONENT_CALL_TIME:
        serve_time(frame);
        return;

    case COMPONENT_CALL_MEMORY_TAKE:
        serve_memory_take(component, frame);
        return;

    case COMPONENT_CALL_MEMORY_GIVE:
        serve_memory_give(component, frame);
        return;

    case COMPONENT_CALL_RANDOM:
        serve_random(component, frame);
        return;

    case COMPONENT_CALL_LEAVE:
        component->left = true;
        process_finish();

    case COMPONENT_CALL_IRQ_ACK:
        if (!component_irq_ack(component, frame->ecx)) {
            refuse(component, "to acknowledge channel ", frame->ecx);
        }
        frame->eax = 0;
        return;

#ifdef CONFIG_VM86
    case COMPONENT_CALL_BIOS_MEGABYTE:
        serve_bios_megabyte(component, frame);
        return;

    case COMPONENT_CALL_BIOS_RUN:
        serve_bios_run(component, frame);
        return;
#endif

    default:
        refuse(component, "syscall ", frame->eax);
    }
}
