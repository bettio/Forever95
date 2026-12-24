/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "component_suites.h"

#include "component.h"
#include "component_boot.h"
#include "component_pci.h"
#include "cpu.h"
#include "ioport.h"
#include "irq.h"
#include "libk.h"
#include "pci_config.h"
#include "phys.h"
#include "physmap.h"
#include "pic.h"
#include "process.h"
#include "qemu_test.h"
#include "ring.h"
#include "scheduler.h"
#include "serial.h"
#include "thread.h"
#include "tss.h"

#ifdef CONFIG_VM86
#include "low.h"
#endif

#ifdef CONFIG_GUI
#include "card_memory.h"
#include "cpu_wc.h"
#include "display.h"
#include "display_server.h"
#include "draw.h"
#include "gfx_scene.h"
#include "gfx_suites.h"
#include "paging.h"
#include "served.h"
#include "user32_internal.h"
#endif

#define COMPONENT_HELLO_SUITE "component.hello"
#define COMPONENT_WIN32_CALL_SUITE "component.win32_call"
#define COMPONENT_ORDER_SUITE "component.order"
#define COMPONENT_NOTIFY_SUITE "component.notify"
#define COMPONENT_PPC_SUITE "component.ppc"
#define COMPONENT_REGIONS_SUITE "component.regions"
#define COMPONENT_QUEUE_SUITE "component.queue"
#define COMPONENT_STUCK_SUITE "component.stuck"
#define COMPONENT_IOPORT_SUITE "component.ioport"
#define COMPONENT_IRQ_SUITE "component.irq"
#define COMPONENT_BIOS_SUITE "component.vm86_bios"
#define COMPONENT_DISPLAY_SUITE "component.display_protocol"
#define COMPONENT_DISPLAY_DRIVER_SUITE "component.display"
#define COMPONENT_DISPLAY_HEADLESS_SUITE "component.display_headless"
#define COMPONENT_DISPLAY_TEXT_SUITE "component.display_text"
#define COMPONENT_CARD_MEMORY_SUITE "component.card_memory"
#define COMPONENT_DMA_REGION_SUITE "component.dma_region"
#define COMPONENT_SOUND_S16_SUITE "component.sound_s16"
#define COMPONENT_SOUND_U8_SUITE "component.sound_u8"
#define COMPONENT_SOUND_TAIL_SUITE "component.sound_tail"
#define COMPONENT_SOUND_REFUSALS_SUITE "component.sound_refusals"
#define COMPONENT_SOUND_NONE_SUITE "component.sound_none"
#define COMPONENT_ATA_SUITE "component.ata"
#define COMPONENT_ATA_NONE_SUITE "component.ata_none"
#define COMPONENT_ATA_SLAVE_SUITE "component.ata_slave"
#define COMPONENT_ATAPI_SUITE "component.atapi"
#define COMPONENT_ATAPI_EMPTY_SUITE "component.atapi_empty"
#define COMPONENT_ATAPI_CHANGE_SUITE "component.atapi_change"
#define COMPONENT_PROTECT_SUITE "component.protect"
#define COMPONENT_MODULE_READ_SUITE "component.module_read"
#define COMPONENT_RAMDISK_SUITE "component.ramdisk"
#define PCI_ENUMERATE_SUITE "pci.enumerate"
#define COMPONENT_PCI_PORTS_SUITE "component.pci_ports"
#define COMPONENT_PCI_IRQ_SUITE "component.pci_irq"
#define COMPONENT_PCI_IRQ_TAKEN_SUITE "component.pci_irq_taken"
#define COMPONENT_PCI_IRQ_SHARED_SUITE "component.pci_irq_shared"
#define COMPONENT_NET_SUITE "component.net"
#define COMPONENT_NET_BUSY_SUITE "component.net_busy"
#define COMPONENT_NET_ABSENT_SUITE "component.net_absent"
#define COMPONENT_TCPIP_ABSENT_SUITE "component.tcpip_absent"
#define COMPONENT_WAIT_CHANNEL_SUITE "component.wait_channel"
#define COMPONENT_TIMER_SUITE "component.timer"
#define COMPONENT_MEMORY_SUITE "component.memory"
#define COMPONENT_RANDOM_SUITE "component.random"
#define COMPONENT_LEAVE_SUITE "component.leave"
#define COMPONENT_MISUSE_SUITE "component.misuse"
#define COMPONENT_TCPIP_SELF_SUITE "component.tcpip_self"
#define COMPONENT_TCPIP_CHECKED_SUITE "component.tcpip_self_checked"
#define COMPONENT_TCPIP_SOCKETS_SUITE "component.tcpip_sockets"

#define HELLO_COMPONENT "hello.elf"
#define WIN32_CALL_COMPONENT "win32_call.elf"
#define SCRIBBLE_COMPONENT "scribble.elf"
#define MODREAD_COMPONENT "modread.elf"

typedef struct
{
    uint64_t bytes;
    size_t frames;
    size_t ranges;
} ComponentMemory;

static ComponentMemory memory_now(const PhysAllocator *allocator)
{
    ComponentMemory memory = {phys_available_bytes(allocator), phys_free_frames(allocator),
                              phys_available_count(allocator)};

    return memory;
}

static bool memory_equal(ComponentMemory left, ComponentMemory right)
{
    return left.bytes == right.bytes && left.frames == right.frames && left.ranges == right.ranges;
}

static Win32Process *start_named(const SuiteContext *context, const char *name)
{
    const BootObject *object = boot_objects_find(context->catalog, name);
    Win32Process *process = NULL;
    component_elf_error_t image_error = ComponentElfOk;

    qemu_test_check("component_module", object != NULL);
    if (object == NULL) {
        return NULL;
    }

    Component *component = component_reserve(name);
    component_start_error_t started =
        component != NULL
            ? component_start(context->allocator, context->catalog, component, object->bytes,
                              COMPONENT_STACK_SIZE_DEFAULT, NULL, &process, &image_error)
            : ComponentStartNoRoom;

    qemu_test_check("component_started", started == ComponentStartOk);
    if (started != ComponentStartOk && component != NULL) {
        component_unreserve(component);
    }

    return started == ComponentStartOk ? process : NULL;
}

/*
 * Whatever a run left, ended and collected, with every frame it took given
 * back: a component is collected as a program's child is (ADR-168).
 */
static void end_components(const SuiteContext *context, ComponentMemory before)
{
    process_end_others(NULL);

    qemu_test_check("components_released", components_live() == 0 &&
                                               component_regions_live() == 0 &&
                                               process_count() == 0 && thread_current() == NULL);
    qemu_test_check("component_space_destroyed",
                    memory_equal(memory_now(context->allocator), before));
}

/*
 * One component that says hello: built beside whatever runs, so it is not the
 * current thread until the scheduler runs it, and ready once it waits for its
 * first event, which in a component with no channels never comes.
 */
static void run_hello(const SuiteContext *context)
{
    ComponentMemory before = memory_now(context->allocator);
    Win32Process *process = start_named(context, HELLO_COMPONENT);

    if (process == NULL) {
        return;
    }

    qemu_test_check("component_beside", thread_current() == NULL);

    scheduler_run();

    const Component *component = component_of(process);

    qemu_test_check("component_ready", process_running(process) && component != NULL &&
                                           component->ready && component_waiting(component));

    end_components(context, before);
}

/* A component's Win32 call is refused and ends it, and nothing it would have said follows. */
static void run_win32_call(const SuiteContext *context)
{
    ComponentMemory before = memory_now(context->allocator);
    Win32Process *process = start_named(context, WIN32_CALL_COMPONENT);

    if (process == NULL) {
        return;
    }

    process_hold(process);
    scheduler_run();

    qemu_test_check("component_refused",
                    !process_running(process) && process_outcome(process) == ProcessFailed);
    process_drop(process);

    end_components(context, before);
}

/*
 * A component reads the module booted beside it (ADR-178), and the bytes it
 * asks for into memory it does not have end it.
 */
static void run_module_read(const SuiteContext *context)
{
    ComponentMemory before = memory_now(context->allocator);
    Win32Process *process = start_named(context, MODREAD_COMPONENT);

    if (process == NULL) {
        return;
    }

    process_hold(process);
    scheduler_run();

    qemu_test_check("component_refused",
                    !process_running(process) && process_outcome(process) == ProcessFailed);
    process_drop(process);
    qemu_test_check("boot_objects_intact", boot_objects_intact(context->catalog));

    end_components(context, before);
}

component_boot_result_t suite_start_components(const SuiteContext *context,
                                               ComponentBootReport *report)
{
    component_boot_result_t result =
        component_boot_start(context->catalog, context->allocator, report);

    scheduler_run_until(NULL, NULL);

    return result;
}

/* The list started, and whether the components ready are the ones named, in that order. */
static bool started_in_order(const SuiteContext *context, component_boot_result_t expected_result,
                             const char *const *expected, uint32_t expected_len,
                             ComponentBootReport *report)
{
    component_boot_result_t result = suite_start_components(context, report);
    bool ordered = result == expected_result && report->ready_len == expected_len;

    for (uint32_t i = 0; ordered && i < report->ready_len; i++) {
        const Component *component = component_of(report->ready[i]);

        ordered = component != NULL && component->ready && component_waiting(component) &&
                  component->pending == 0 && component->serving == NULL &&
                  wait_queue_count(&component->callers) == 0 &&
                  strcmp(component->name, expected[i]) == 0;
    }

    return ordered;
}

/*
 * Notifications (components/tests/notify.system): a hundred rounds of ping
 * and pong, pong's answers every other one deferred; three to late before it
 * starts, which it takes as two; raw's refused. Every component left waiting
 * has taken all that came to it.
 */
static void run_notify(const SuiteContext *context)
{
    static const char *const expected[] = {"pong", "ping", "late"};
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;

    qemu_test_check("components_notified",
                    started_in_order(context, ComponentBootStopped, expected,
                                     sizeof(expected) / sizeof(expected[0]), &report));

    end_components(context, before);
}

/*
 * Protected calls (components/tests/ppc.system): two clients call a server of
 * higher priority from init(), then again together, when kick wakes both;
 * raw's call over a channel that only notifies is refused. The server is left
 * waiting with no call unanswered, and every client with its answers.
 */
static void run_ppc(const SuiteContext *context)
{
    static const char *const expected[] = {"server", "client_a", "client_b", "kick"};
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    bool started = started_in_order(context, ComponentBootStopped, expected,
                                    sizeof(expected) / sizeof(expected[0]), &report);

    qemu_test_check("components_called", started);

    end_components(context, before);
}

/*
 * The RAM disk (components/tests/ramdisk.system, ADR-180) serves its client's
 * blocks from the image the boot carries and from its store; the client
 * says what it read. Both are left waiting, the disk with no call unanswered.
 */
static void run_ramdisk(const SuiteContext *context)
{
    static const char *const expected[] = {"ramdisk", "blkclient"};
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    bool started = started_in_order(context, ComponentBootStarted, expected,
                                    sizeof(expected) / sizeof(expected[0]), &report);

    qemu_test_check("components_blocks", started);
    qemu_test_check("boot_objects_intact", boot_objects_intact(context->catalog));

    end_components(context, before);
}

/*
 * Shared memory (components/tests/regions.system): the writer's words reach the
 * reader through one region mapped at two addresses, which starts zeroed
 * however its frames were left; the reader's init()
 * spins until the writer, started before it, sets a flag, which only
 * preemption lets it do; the vandal's write through its read-only map ends
 * it alone. The region stays while the writer and the reader map it.
 */
static void run_regions(const SuiteContext *context)
{
    static const char *const expected[] = {"writer", "reader"};
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    PhysRange dirty;

    /*
     * The frames the region will take, highest first, written over and given
     * back: what the reader finds where nobody wrote is the kernel's zero.
     */
    if (phys_allocate_aligned_range(context->allocator, 2 * PHYS_FRAME_SIZE, PHYS_FRAME_SIZE,
                                    &dirty) == PhysOk) {
        memset(phys_to_virt(dirty.base), 0xA5, dirty.size);
        phys_release_range(context->allocator, dirty);
    }

    bool started = started_in_order(context, ComponentBootStopped, expected,
                                    sizeof(expected) / sizeof(expected[0]), &report);

    qemu_test_check("components_shared", started && component_regions_live() == 1);

    end_components(context, before);
}

/*
 * Requests through a queue (components/tests/queue.system): fifty, from the
 * client to the server and back, through two rings in a region both map,
 * after a protected call for the rings' size. The client counts what came
 * back in the region, and the suite reads it there: the client prints no
 * verdicts. Each side notified the other, and never more often than entries
 * passed; both rings are empty, and both components wait with nothing owed.
 */
static void run_queue(const SuiteContext *context)
{
    static const char *const expected[] = {"queue_server", "queue_client"};
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    bool started = started_in_order(context, ComponentBootStarted, expected,
                                    sizeof(expected) / sizeof(expected[0]), &report);
    const Component *client = started ? component_of(report.ready[1]) : NULL;
    const Queues *queues = client != NULL && client->mapped_len == 1
                               ? phys_to_virt(client->mapped[0]->frames.base)
                               : NULL;

    qemu_test_check("queue_started", queues != NULL);
    qemu_test_check("queue_answered", queues != NULL && queues->answered == QUEUE_REQUESTS &&
                                          queues->out_of_order == 0 && queues->wrong == 0);
    qemu_test_check("queue_notified_when_asked",
                    queues != NULL && queues->client_notifications != 0 &&
                        queues->client_notifications <= QUEUE_REQUESTS &&
                        queues->server_notifications != 0 &&
                        queues->server_notifications <= QUEUE_REQUESTS);
    qemu_test_check("queue_drained", queues != NULL && ring_empty(&queues->requests) &&
                                         ring_empty(&queues->responses));

    end_components(context, before);
}

/*
 * A start list of five, given out of order (components/tests/order.system):
 * three become ready in descending priority, two of equal priority in the
 * file's order; the fourth makes a Win32 call and ends before it is ready,
 * which stops the list, so the fifth never starts.
 */
static void run_order(const SuiteContext *context)
{
    static const char *const expected[] = {"beta", "alpha", "gamma"};
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;

    qemu_test_check("components_in_order",
                    started_in_order(context, ComponentBootStopped, expected,
                                     sizeof(expected) / sizeof(expected[0]), &report));

    end_components(context, before);
}

/*
 * Stuck (components/tests/stuck.system): its init() calls a server that faults
 * without answering, so it waits for good, its process running, never ready,
 * and the list stops there. The server was ready; it has ended.
 */
static void run_stuck(const SuiteContext *context)
{
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);

    qemu_test_check("component_stuck", result == ComponentBootStopped && report.ready_len == 1 &&
                                           !process_running(report.ready[0]));

    end_components(context, before);
}

/*
 * Ioport (components/tests/ioport.system): ports, given the primary ATA
 * channel's ports, reads one and is ready; ports2, given the secondary
 * channel's, reads one of those after it and is ready; noports, given none
 * and started last, reads the primary channel's one and ends before it is
 * ready (ADR-193).
 */
static void run_ioport(const SuiteContext *context)
{
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);

    qemu_test_check("component_ioport", result == ComponentBootStopped && report.ready_len == 2);

    end_components(context, before);
}

/* The Sound Blaster 16's line, which irq.system gives irqtest. */
#define COMPONENT_IRQ_LINE 5U

static void spare_top_half(uint32_t line, void *context, const TrapFrame *frame)
{
    (void) line;
    (void) context;
    (void) frame;
}

/* Masked again, and free for another top half. */
static bool line_given_back(uint32_t line)
{
    bool masked = (pic_open_lines() & (1U << line)) == 0;
    bool free = irq_register(line, spare_top_half, NULL) == IrqOk;

    if (free) {
        irq_unregister(line);
    }

    return masked && free;
}

/*
 * Irq (components/tests/irq.system): irqtest takes the five interrupts it
 * has the card raise, the fifth only once the kick has it acknowledge the
 * fourth, and is ready, as irqkick is after it, though the kernel ends
 * irqtest for acknowledging the kick's channel; raw_ack ends before it is
 * ready (ADR-380). Once they have gone, the line is masked again and free
 * for another top half.
 */
static void run_irq(const SuiteContext *context)
{
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);

    qemu_test_check("component_irq", result == ComponentBootStopped && report.ready_len == 2);

    end_components(context, before);
    qemu_test_check("component_irq_released", line_given_back(COMPONENT_IRQ_LINE));
}

#ifdef CONFIG_VM86
/*
 * Bios (components/tests/bios.system): biosprobe, given the BIOS's megabyte,
 * calls the video BIOS through the real interrupt table and says what it was
 * answered; nobios, given no BIOS, is ended for asking (ADR-401). Once they
 * have gone, the megabyte is nobody's again.
 */
static void run_bios(const SuiteContext *context)
{
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);

    qemu_test_check("component_bios", result == ComponentBootStopped && report.ready_len == 1 &&
                                          vm86_low_physical_held());

    end_components(context, before);

    qemu_test_check("component_bios_released", !vm86_low_physical_held());
}
#endif

#ifdef CONFIG_GUI
#define PROBE_BACKGROUND GFX_RGB(0x10, 0x20, 0x30)
#define PROBE_DRAWN GFX_RGB(0xFF, 0x80, 0x00)
#define PROBE_SURFACE_MAP 1U

static bool desktop_shows(const GfxSurface *desktop, uint32_t x, uint32_t y, GfxColor color)
{
    return gfx_surface_row(desktop, y)[x] == gfx_surface_pack(desktop, color);
}

/*
 * Display_probe (components/tests/display_probe.system): a display server of
 * the tests' own takes the desktop, which keeps what it showed; what the
 * kernel draws is posted, a rectangle at a time, and a frame waits for the
 * whole desktop to be presented; when the server goes, the desktop is back in
 * the kernel's memory with what it showed (ADR-402). The server says what it
 * was posted, and the sum of the pixels there. What USER32 draws inside its
 * drawing's brackets is posted too, from the brackets' bounds. Version 2
 * (ADR-404): the server's sizes, an unusable one left out; a change to one,
 * the desktop moved into a surface of the kernel's with what it showed; a
 * size not listed, and one the server refuses, leaving the desktop where it
 * was; and back to the boot's size, in the server's own region again.
 */
static void run_display_protocol(const SuiteContext *context)
{
    GfxSurface *desktop = display_desktop();

    /* The window system paints its desktop the first time it is asked for it: before, not after. */
    (void) user32_desktop();
    gfx_fill_rect(desktop, NULL,
                  gfx_rect(0, 0, (int32_t) desktop->width, (int32_t) desktop->height),
                  PROBE_BACKGROUND);

    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);
    const Component *probe = result == ComponentBootStarted && report.ready_len == 1
                                 ? component_of(report.ready[0])
                                 : NULL;
    const uint8_t *surface = probe != NULL && probe->mapped_len > PROBE_SURFACE_MAP
                                 ? phys_to_virt(probe->mapped[PROBE_SURFACE_MAP]->frames.base)
                                 : NULL;

    qemu_test_check("display_offered", display_is_served() && surface != NULL &&
                                           desktop == display_desktop() &&
                                           desktop->pixels == surface &&
                                           desktop_shows(desktop, 0, 0, PROBE_BACKGROUND));

    gfx_fill_rect(desktop, NULL, gfx_rect(10, 20, 110, 70), PROBE_DRAWN);
    display_damage(10, 20, 110, 70);
    display_serve_pending();
    scheduler_run();
    qemu_test_check("display_flushed", display_flush());

    /* What USER32 draws is posted from its drawing's bounds, without a flush. */
    GuiRegion area;
    RECT bounds = {200, 100, 300, 150};

    gui_region_init(&area, bounds);
    user32_draw_begin(&area);
    gfx_fill_rect(desktop, NULL, gfx_rect(200, 100, 300, 150), PROBE_DRAWN);
    user32_draw_end();
    display_serve_pending();
    scheduler_run();

    DisplaySize sizes[DISPLAY_SERVER_MODES];
    uint32_t count = display_sizes(sizes, DISPLAY_SERVER_MODES);

    qemu_test_check("display_sizes_listed", count == 3 && sizes[0].width == 640 &&
                                                sizes[0].height == 480 && sizes[1].width == 800 &&
                                                sizes[1].height == 600 && sizes[2].width == 1024 &&
                                                sizes[2].height == 768);

    display_change_t changed = display_change(800, 600);
    const uint8_t *bigger = desktop->pixels;

    qemu_test_check("display_changed", changed == DisplayChangeDone && desktop->width == 800 &&
                                           desktop->height == 600 && bigger != surface &&
                                           desktop_shows(desktop, 10, 20, PROBE_DRAWN) &&
                                           desktop_shows(desktop, 0, 0, PROBE_BACKGROUND) &&
                                           desktop_shows(desktop, 700, 500, GFX_RGB(0, 0, 0)));
    qemu_test_check("display_change_unlisted",
                    display_change(1280, 1024) == DisplayChangeNotListed && desktop->width == 800);
    qemu_test_check("display_change_refused", display_change(1024, 768) == DisplayChangeRefused &&
                                                  desktop->width == 800 && desktop->height == 600 &&
                                                  desktop->pixels == bigger &&
                                                  desktop_shows(desktop, 10, 20, PROBE_DRAWN));

    changed = display_change(640, 480);
    qemu_test_check("display_back_at_its_size",
                    changed == DisplayChangeDone && desktop->width == 640 &&
                        desktop->height == 480 && desktop->pixels == surface &&
                        desktop_shows(desktop, 10, 20, PROBE_DRAWN) &&
                        desktop_shows(desktop, 0, 0, PROBE_BACKGROUND));

    end_components(context, before);

    qemu_test_check("display_back_in_memory",
                    !display_is_served() && desktop == display_desktop() &&
                        desktop->pixels != surface && desktop_shows(desktop, 10, 20, PROBE_DRAWN) &&
                        desktop_shows(desktop, 0, 0, PROBE_BACKGROUND));
}
#endif

#ifdef CONFIG_GUI
/* The display driver ready and the desktop served: its process, or NULL. */
static const Win32Process *start_display_driver(const SuiteContext *context)
{
    (void) user32_desktop();

    ComponentBootReport report;
    bool ready = suite_start_components(context, &report) == ComponentBootStarted &&
                 report.ready_len == 1 && display_is_served();

    qemu_test_check("display_driver_ready", ready);

    return ready ? report.ready[0] : NULL;
}

/* The memory of a text screen: a character, then its attribute. */
#define TEXT_SCREEN_BASE 0xB8000U

/*
 * The display driver (components/system/display.system, ADR-403): ready, the
 * desktop served; scene A drawn there is what the screen shows, which the host
 * holds to the scene's hash by a screendump. Headless, it serves the desktop
 * with no screen, and nothing is captured.
 */
static void run_display_driver(const SuiteContext *context, bool capture)
{
    if (start_display_driver(context) == NULL || !capture) {
        return;
    }

    GfxSurface *desktop = display_desktop();

    gfx_scene_draw_primitives(desktop);
    display_damage(0, 0, (int32_t) desktop->width, (int32_t) desktop->height);
    gfx_suites_report_frame("primitives", desktop);
    gfx_suites_wait_for_capture("primitives");
}

/*
 * The driver where the boot loader left a text screen: that is no framebuffer
 * to show the desktop in, and the driver says so there, in characters.
 */
static void run_display_text(const SuiteContext *context)
{
    static const char words[] = "Forever95 has started, but";
    const uint8_t *cells = phys_to_virt(TEXT_SCREEN_BASE);

    if (start_display_driver(context) == NULL) {
        return;
    }

    bool said = true;

    for (uint32_t i = 0; words[i] != '\0'; i++) {
        said = said && cells[i * 2U] == (uint8_t) words[i];
    }
    qemu_test_check("display_says_so_in_text", said);
}

/* The suites' own, apart from what they hold (cpu_tsc_probe.S, cpu_wc_probe.S). */
uint32_t cpu_tsc_leaf1_edx_for_test(void);
uint32_t cpu_wc_leaf1_ecx_for_test(void);
void cpu_wc_msr_write_for_test(uint32_t msr, uint64_t value);

#define CPUID_EDX_RANGES 0x00001000U
#define CPUID_EDX_PAGE_ATTRIBUTES 0x00010000U
#define CPUID_ECX_VIRTUAL_MACHINE 0x80000000U

#define MSR_PAGE_ATTRIBUTES 0x277U
/* The table as a reset leaves it, and with its second entry, write-through until then, changed. */
#define PAGE_ATTRIBUTES_AT_RESET 0x0007040600070406ULL
#define PAGE_ATTRIBUTES_COMBINING 0x0007040600070106ULL

#define MSR_RANGES 0x200U
#define MSR_RANGE_DEFAULT 0x2FFU
#define RANGE_REGISTERS 8U
#define RAM_RANGE_BASE 0x000000006ULL
#define RAM_RANGE_MASK 0xFE0000800ULL
#define RANGES_ON_UNCACHED 0xC00ULL
#define COMBINING_RANGE_TYPE 1U
/* The mask of a range of 16 MiB, valid. */
#define CARD_RANGE_MASK 0xFFF000800ULL

/* Where the driver has the card's memory (display.c), and how much QEMU's standard card has. */
#define CARD_MEMORY_AT 0x20000000U
#define CARD_MEMORY_SIZE 0x01000000U

/*
 * The range registers as the firmware of the PCs that need one leaves them:
 * everything uncached but RAM. QEMU's own caches everything but a range that
 * holds every card, and inside that one no other counts.
 */
static void ranges_as_those_pcs(void)
{
    for (uint32_t i = 1; i < RANGE_REGISTERS; i++) {
        cpu_wc_msr_write_for_test(MSR_RANGES + i * 2U + 1U, 0);
    }
    cpu_wc_msr_write_for_test(MSR_RANGES, RAM_RANGE_BASE);
    cpu_wc_msr_write_for_test(MSR_RANGES + 1U, RAM_RANGE_MASK);
    cpu_wc_msr_write_for_test(MSR_RANGE_DEFAULT, RANGES_ON_UNCACHED);
}

/* How many pages a directory shows as write combined, wherever they are. */
static uint32_t combined_pages(const VmSpace *space)
{
    uint32_t pages = 0;

    for (uint32_t table = 0; table < 1024U; table++) {
        if ((vm_directory_flags(space, table << 22) & VmPagePresent) == 0) {
            continue;
        }
        for (uint32_t page = 0; page < 1024U; page++) {
            uint32_t flags;

            if (vm_lookup(space, table << 22 | page << 12, NULL, &flags) &&
                (flags & VmPageWriteCombined) != 0) {
                pages++;
            }
        }
    }

    return pages;
}

static bool card_mapped_with(const VmSpace *space, uint32_t card, uint32_t wanted)
{
    for (uint32_t offset = 0; offset < CARD_MEMORY_SIZE; offset += VM_PAGE_SIZE) {
        uint32_t pa;
        uint32_t flags;

        if (!vm_lookup(space, CARD_MEMORY_AT + offset, &pa, &flags) || pa != card + offset ||
            flags != wanted) {
            return false;
        }
    }

    return true;
}

/* The first range still RAM's, the second the card's, the rest free. */
static bool card_has_a_range(uint32_t card)
{
    bool others = cpu_wc_msr_read(MSR_RANGES) == RAM_RANGE_BASE &&
                  cpu_wc_msr_read(MSR_RANGES + 1U) == RAM_RANGE_MASK &&
                  cpu_wc_msr_read(MSR_RANGE_DEFAULT) == RANGES_ON_UNCACHED;

    for (uint32_t i = 2; i < RANGE_REGISTERS; i++) {
        others = others && cpu_wc_msr_read(MSR_RANGES + i * 2U + 1U) == 0;
    }

    return others && cpu_wc_msr_read(MSR_RANGES + 2U) == (card | COMBINING_RANGE_TYPE) &&
           cpu_wc_msr_read(MSR_RANGES + 3U) == CARD_RANGE_MASK;
}

/*
 * More cards' memory asked for from here, once with interrupts off and once
 * with them on: the interrupts are as they were after each, and the caches on
 * as before the driver's own, which an emulated CPU runs as well without.
 */
static bool range_leaves_the_cpu_as_it_was(uint32_t card, uint32_t controls)
{
    card_memory_combine_range(card + CARD_MEMORY_SIZE, VM_PAGE_SIZE);

    bool kept = cpu_read_cr0() == controls && !cpu_interrupts_enabled();

    irq_window_enter();
    card_memory_combine_range(card + 2U * CARD_MEMORY_SIZE, VM_PAGE_SIZE);
    kept = kept && cpu_read_cr0() == controls && cpu_interrupts_enabled();
    irq_window_leave();

    return kept && cpu_wc_msr_read(MSR_RANGES + 7U) != 0;
}

/*
 * The display driver's screen write combined by what the CPU says it has
 * (ADR-785): the page attribute table with write combining in its second
 * entry and nothing else changed, every page of the card's memory and no other
 * page of the machine's picking it, and, on a CPU with range registers, one of
 * them for the card. A 486 has none of it and is asked for none, and in a
 * virtual machine that says it is one nothing is changed.
 */
static void run_card_memory(const SuiteContext *context)
{
    uint32_t features = cpu_tsc_leaf1_edx_for_test();
    bool has_table = (features & CPUID_EDX_PAGE_ATTRIBUTES) != 0;
    bool has_ranges = (features & CPUID_EDX_RANGES) != 0;
    bool virtual_machine =
        features != 0 && (cpu_wc_leaf1_ecx_for_test() & CPUID_ECX_VIRTUAL_MACHINE) != 0;
    bool table = has_table && !virtual_machine;
    bool ranges = has_ranges && !virtual_machine;

    serial_write("CARD_MEMORY: page attributes ");
    serial_write(has_table ? "yes" : "no");
    serial_write(", ranges ");
    serial_write(has_ranges ? "yes" : "no");
    serial_write(", virtual machine ");
    serial_write_line(virtual_machine ? "yes" : "no");
    if (has_ranges) {
        ranges_as_those_pcs();
    }

    uint32_t controls = cpu_read_cr0();
    const Win32Process *driver = start_display_driver(context);

    if (driver == NULL) {
        return;
    }

    const VmSpace *space = process_space_of(driver);
    uint64_t table_says = table ? PAGE_ATTRIBUTES_COMBINING : PAGE_ATTRIBUTES_AT_RESET;
    uint32_t wanted = VmPagePresent | VmPageWritable | VmPageUser;
    uint32_t card = 0;

    if (table) {
        wanted |= VmPageWriteCombined;
    }
    qemu_test_check("card_memory_mapped", vm_lookup(space, CARD_MEMORY_AT, &card, NULL) &&
                                              card_mapped_with(space, card, wanted));
    qemu_test_check("card_memory_no_other_page",
                    combined_pages(space) == (table ? CARD_MEMORY_SIZE / VM_PAGE_SIZE : 0U) &&
                        combined_pages(paging_kernel_space()) == 0);
    qemu_test_check("card_memory_table",
                    !has_table || cpu_wc_msr_read(MSR_PAGE_ATTRIBUTES) == table_says);
    qemu_test_check("card_memory_range", !has_ranges || card_has_a_range(card) == ranges);
    qemu_test_check("card_memory_cpu_as_it_was",
                    !ranges || range_leaves_the_cpu_as_it_was(card, controls));
}
#endif

/* What an ISA device's DMA reaches, and the regions dma.system gives dmaprobe. */
#define COMPONENT_ISA_DMA_LIMIT 0x01000000U
#define COMPONENT_SMALL_REGION_SIZE 0x3000U
#define COMPONENT_SMALL_REGION_ALIGNMENT 0x4000U
#define COMPONENT_DMA_REGION_SIZE 0x10000U

static bool dma_region_held(const ComponentRegion *region, uint32_t size, uint32_t alignment)
{
    return region->frames.size == size &&
           region->frames.base + region->frames.size <= COMPONENT_ISA_DMA_LIMIT &&
           region->frames.base % alignment == 0 &&
           *(const uint32_t *) phys_to_virt(region->frames.base) == region->frames.base;
}

/*
 * Dma (components/tests/dma.system): each region whose physical address a
 * component is told is one range of frames below 16 MiB, aligned to the
 * power of two that holds it, the 12 KiB one to 16 KiB and the 64 KiB one
 * both components share to its size; and the address dmaprobe was told of
 * each, which it wrote into the region's first word, is that range's
 * (ADR-381).
 */
static void run_dma_region(const SuiteContext *context)
{
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);
    const Component *probe = result == ComponentBootStarted && report.ready_len == 2
                                 ? component_of(report.ready[0])
                                 : NULL;
    bool mapped = probe != NULL && probe->mapped_len == 2;

    qemu_test_check("component_dma_started", mapped);
    qemu_test_check("component_dma_region",
                    mapped &&
                        dma_region_held(probe->mapped[0], COMPONENT_SMALL_REGION_SIZE,
                                        COMPONENT_SMALL_REGION_ALIGNMENT) &&
                        dma_region_held(probe->mapped[1], COMPONENT_DMA_REGION_SIZE,
                                        COMPONENT_DMA_REGION_SIZE));

    end_components(context, before);
}

/*
 * Sound_s16, sound_u8 and sound_tail (components/tests/sound.system, each with
 * a tune of its own): the Sound Blaster 16's driver and a client playing its
 * tune through it, both ready. The run lasts while the card interrupts (ADR-385),
 * so the whole tune is played before the list's start ends; what the card
 * played the harness holds to the tune (ADR-382). Sound_refusals the same
 * with a client asking first for what the driver refuses
 * (components/tests/sound_misuse.system), sound_none sound_s16's with no
 * card: each says what it was answered itself.
 */
static void run_sound(const SuiteContext *context)
{
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);

    qemu_test_check("component_sound", result == ComponentBootStarted && report.ready_len == 2);

    end_components(context, before);
}

/*
 * Ata_blocks (components/tests/ata_blocks.system): the ATA component and a
 * client of its block calls, all ready, with an IDE disk or without one
 * (ADR-194); ata_two the same with a client on each drive of the channel
 * (ADR-195); atapi_blocks the ATAPI component with a client on each drive of
 * the secondary channel (ADR-465). What a client was answered it says itself.
 */
static void run_ata(const SuiteContext *context, uint32_t components)
{
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);

    qemu_test_check("component_ata",
                    result == ComponentBootStarted && report.ready_len == components);

    end_components(context, before);
}

/* A component that writes to its own constants faults: its image keeps its protections. */
static void run_protect(const SuiteContext *context)
{
    ComponentMemory before = memory_now(context->allocator);
    Win32Process *process = start_named(context, SCRIBBLE_COMPONENT);

    if (process == NULL) {
        return;
    }

    process_hold(process);
    scheduler_run();

    qemu_test_check("component_protected",
                    !process_running(process) && process_outcome(process) == ProcessFaulted);
    process_drop(process);

    end_components(context, before);
}

static void write_hex(uint32_t value, uint32_t digits)
{
    static const char hex[] = "0123456789ABCDEF";

    while (digits != 0) {
        digits--;
        serial_putc(hex[(value >> (4U * digits)) & 0xFU]);
    }
}

/*
 * Pci.enumerate: the walk the boot made (ADR-570), each function it found
 * said as bus:device.function, vendor:device and class:subclass:interface;
 * on QEMU's pc machine the i440FX first, at 00:00.0, and the PIIX3's IDE
 * function, a bus master whose channels are in compatibility mode, its
 * fifth register sixteen ports above the ISA ones.
 */
static void run_pci_enumerate(void)
{
    uint32_t count = component_pci_count();

    for (uint32_t i = 0; i < count; i++) {
        const PciFunction *function = component_pci_function(i);

        serial_write("PCI: ");
        write_hex(function->bus, 2);
        serial_putc(':');
        write_hex(function->device, 2);
        serial_putc('.');
        write_hex(function->function, 1);
        serial_putc(' ');
        write_hex(function->vendor, 4);
        serial_putc(':');
        write_hex(function->device_id, 4);
        serial_putc(' ');
        write_hex(function->class_code, 2);
        serial_putc(':');
        write_hex(function->subclass, 2);
        serial_putc(':');
        write_hex(function->prog_if, 2);
        serial_putc('\n');
    }

    const PciFunction *host = component_pci_function(0);
    PciMatch ide_match = {PCI_ANY_ID, PCI_ANY_ID, 0x01U, 0x01U, 0x80U, 0x85U};
    const PciFunction *ide = component_pci_find(&ide_match);
    PciBar bar = {false, false, 0, 0};

    qemu_test_check("pci_present", pci_config_present() && count != 0);
    qemu_test_check("pci_host_bridge", host != NULL && host->bus == 0 && host->device == 0 &&
                                           host->function == 0 && host->class_code == 0x06U &&
                                           host->subclass == 0x00U);
    qemu_test_check("pci_ide_found", ide != NULL);
    qemu_test_check("pci_ide_bus_master_ports",
                    ide != NULL && pci_bar_read(pci_config_machine(), ide, 4, &bar) &&
                        bar.present && bar.io && bar.size == 16U && bar.base >= 0x400U);
}

#define OTHER_OWNER 0xFFFFFFF0U

static bool command_has(const PciFunction *function, uint32_t bit)
{
    return function != NULL &&
           (pci_config_machine()->read(NULL, pci_address(function->bus, function->device,
                                                         function->function, PCI_COMMAND)) &
            bit) != 0;
}

static bool bus_mastering(const PciFunction *function)
{
    return command_has(function, PCI_COMMAND_BUS_MASTER);
}

/*
 * Pci_ports (components/tests/pci_ports.system): primary, given the IDE
 * controller's bus-master slice for the primary channel, reads it and is
 * ready, its function mastering the bus while it runs; secondary, given the
 * secondary channel's, reads its own, then the primary's, and the CPU
 * refuses it, though the primary's ranges were open before it ran (ADR-571).
 * The TSS's map opens the primary's ports for it alone: closed for a process
 * without ports, as a virtual-8086 host is, and for an owner whose ports are
 * others. Once both have gone, nobody holds bus mastering.
 */
static void run_pci_ports(const SuiteContext *context)
{
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);
    Component *primary = report.ready_len >= 1 ? component_of(report.ready[0]) : NULL;
    PciMatch ide_match = {PCI_ANY_ID, PCI_ANY_ID, 0x01U, 0x01U, 0x80U, 0x81U};
    const PciFunction *ide = component_pci_find(&ide_match);
    bool granted = primary != NULL && primary->ports.high_count == 1 &&
                   primary->ports.high[0].base >= 0x400U && primary->ports.high[0].size == 8U;
    uint32_t base = granted ? primary->ports.high[0].base : 0;

    qemu_test_check("component_pci_ports", result == ComponentBootStopped && report.ready_len == 1);
    qemu_test_check("component_pci_ports_granted", granted);
    qemu_test_check("component_pci_bus_master_held", bus_mastering(ide));

    /* An owner no process ever is, whose ports are none above the ISA ones. */
    TssPorts others;
    bool open_for_it = false;
    bool none_without_ports = false;
    bool closed_for_others = false;

    memset(others.low, 0xFF, sizeof(others.low));
    others.high_count = 0;
    if (granted) {
        tss_set_io_ports(process_id(report.ready[0]), &primary->ports);
        open_for_it = tss_port_open(base) && tss_port_open(base + 7U) && !tss_port_open(base + 8U);
        tss_set_io_ports(process_id(report.ready[0]), NULL);
        none_without_ports = !tss_port_open(base) && !tss_port_open(0x1F0U);
        tss_set_io_ports(OTHER_OWNER, &others);
        closed_for_others = !tss_port_open(base);
        tss_set_io_ports(OTHER_OWNER, NULL);
    }
    qemu_test_check("component_pci_ports_open", open_for_it);
    qemu_test_check("component_pci_ports_none_without_ports", none_without_ports);
    qemu_test_check("component_pci_ports_closed_for_others", closed_for_others);

    end_components(context, before);
    qemu_test_check("component_pci_bus_master_given_back", ide != NULL && !bus_mastering(ide));
}

/* The network cards the harness puts in the machine (PCI_CARDS), whose line is the same. */
static const PciMatch rtl8139_match = {0x10ECU, 0x8139U, 0x02U, 0x00U, 0, 0};
static const PciMatch ne2000_match = {0x10ECU, 0x8029U, 0x02U, 0x00U, 0, 0};

#define NE2000_COMMAND 0x00U
#define NE2000_STATUS 0x07U
#define NE2000_ADDRESS_HIGH 0x09U
#define NE2000_COUNT_LOW 0x0AU
#define NE2000_DATA_CONFIGURATION 0x0EU
#define NE2000_MASK 0x0FU
#define NE2000_DATA 0x10U
#define NE2000_TRANSFERRED 0x40U

/*
 * The NE2000 left raising its line, as firmware that tried to start the
 * machine from a card may leave it: two bytes read from its memory, and the
 * interrupt that says so not taken.
 */
static bool raise_ne2000(const PciFunction *card)
{
    PciBar bar = {false, false, 0, 0};

    if (!pci_bar_read(pci_config_machine(), card, 0, &bar) || !bar.present || !bar.io) {
        return false;
    }

    uint16_t base = (uint16_t) bar.base;

    ioport_outb((uint16_t) (base + NE2000_COMMAND), 0x21);
    ioport_outb((uint16_t) (base + NE2000_DATA_CONFIGURATION), 0x49);
    ioport_outb((uint16_t) (base + NE2000_MASK), NE2000_TRANSFERRED);
    ioport_outb((uint16_t) (base + NE2000_ADDRESS_HIGH), 0x40);
    ioport_outb((uint16_t) (base + NE2000_COUNT_LOW), 2);
    ioport_outb((uint16_t) (base + NE2000_COMMAND), 0x0A);
    (void) ioport_inw((uint16_t) (base + NE2000_DATA));

    return (ioport_inb((uint16_t) (base + NE2000_STATUS)) & NE2000_TRANSFERRED) != 0;
}

/*
 * Pci_irq (components/tests/pci_irq.system): timer takes the interrupts of
 * its RTL8139 on the line the firmware gave the card, which the kernel makes
 * level-triggered though it finds it at edge; the first, acknowledged with
 * the card still raising it, comes again (ADR-690). The NE2000 on the same
 * line, which nobody drives and which was left raising it, is stopped. Once
 * timer has gone, its card is stopped too, the line masked and free.
 */
static void run_pci_irq(const SuiteContext *context)
{
    const PciFunction *card = component_pci_find(&rtl8139_match);
    const PciFunction *neighbour = component_pci_find(&ne2000_match);
    bool found = card != NULL && neighbour != NULL &&
                 card->interrupt_line == neighbour->interrupt_line && raise_ne2000(neighbour);

    qemu_test_check("component_pci_irq_cards", found);
    if (!found) {
        return;
    }

    uint32_t line = card->interrupt_line;

    /* As the end of a driver leaves its card. */
    pci_command_change(pci_config_machine(), card, PCI_COMMAND_INTERRUPT_OFF, 0);
    pic_set_level(line, false);
    qemu_test_check("component_pci_irq_edge_before", (pic_level_lines() & (1U << line)) == 0);

    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);

    qemu_test_check("component_pci_irq", result == ComponentBootStarted && report.ready_len == 1);
    qemu_test_check("component_pci_irq_level", (pic_level_lines() & (1U << line)) != 0);
    qemu_test_check("component_pci_irq_neighbour_stopped",
                    command_has(neighbour, PCI_COMMAND_INTERRUPT_OFF) &&
                        !command_has(card, PCI_COMMAND_INTERRUPT_OFF));

    end_components(context, before);
    qemu_test_check("component_pci_irq_released",
                    line_given_back(line) && command_has(card, PCI_COMMAND_INTERRUPT_OFF));
}

/*
 * A line the kernel has a top half on is not given to a card (ADR-690):
 * timer is told that it has none, and is ready all the same.
 */
static void run_pci_irq_taken(const SuiteContext *context)
{
    const PciFunction *card = component_pci_find(&rtl8139_match);
    bool held = card != NULL && irq_register(card->interrupt_line, spare_top_half, NULL) == IrqOk;

    qemu_test_check("component_pci_irq_held", held);
    if (!held) {
        return;
    }

    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);

    qemu_test_check("component_pci_irq_without",
                    result == ComponentBootStarted && report.ready_len == 1);
    end_components(context, before);
    qemu_test_check("component_pci_irq_kept",
                    irq_register(card->interrupt_line, spare_top_half, NULL) == IrqTaken);
    irq_unregister(card->interrupt_line);
}

/*
 * Pci_irq_shared (components/tests/pci_irq_shared.system): timer and ne2k
 * each take their own card's interrupts from one line (ADR-690). Ne2k raises
 * its first while it cannot take any yet, and ends with its second raised
 * and not acknowledged: its card is stopped, and timer's next one comes.
 */
static void run_pci_irq_shared(const SuiteContext *context)
{
    const PciFunction *card = component_pci_find(&rtl8139_match);
    const PciFunction *other = component_pci_find(&ne2000_match);
    bool found = card != NULL && other != NULL && card->interrupt_line == other->interrupt_line;

    qemu_test_check("component_pci_irq_cards", found);
    if (!found) {
        return;
    }

    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);

    qemu_test_check("component_pci_irq_shared",
                    result == ComponentBootStarted && report.ready_len == 3);
    qemu_test_check("component_pci_irq_ended_stopped",
                    command_has(other, PCI_COMMAND_INTERRUPT_OFF) &&
                        !command_has(card, PCI_COMMAND_INTERRUPT_OFF));

    end_components(context, before);
    qemu_test_check("component_pci_irq_released", line_given_back(card->interrupt_line));
}

/*
 * The RTL8139's driver and a client of its queues (components/system/
 * rtl8139.system, components/tests/net_client.system.in), all ready, with a
 * card or without one (ADR-692), or with a component beside them that never
 * waits (components/tests/netspeed.system); what became of the frames the
 * client says itself. The card writes to memory on its own, so it must be
 * stopped once its driver has gone.
 */
static void run_net(const SuiteContext *context, uint32_t components)
{
    const PciFunction *card = component_pci_find(&rtl8139_match);
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);

    qemu_test_check("component_net",
                    result == ComponentBootStarted && report.ready_len == components);
    qemu_test_check("component_net_card_on", card == NULL || bus_mastering(card));

    end_components(context, before);
    qemu_test_check("component_net_card_stopped",
                    card == NULL ||
                        (!bus_mastering(card) && command_has(card, PCI_COMMAND_INTERRUPT_OFF)));
}

/*
 * A component's timeouts (components/tests/timer.system, ADR-694): it says
 * itself when each came. The last one it asked for is a minute away, and the
 * run has ended all the same.
 */
static void run_timer(const SuiteContext *context)
{
    static const char *const expected[] = {"timeouts", "once", "keeper"};
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    bool started = started_in_order(context, ComponentBootStarted, expected,
                                    sizeof(expected) / sizeof(expected[0]), &report);

    qemu_test_check("components_timed", started);
    qemu_test_check("component_timeout_left",
                    started &&
                        component_of(report.ready[0])->timeout_channel != COMPONENT_NO_CHANNEL);

    end_components(context, before);
}

/* One component by itself (components/tests/alone.system.in), which says what it found. */
static void run_alone(const SuiteContext *context, const char *name)
{
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;

    qemu_test_check("component_alone",
                    started_in_order(context, ComponentBootStarted, &name, 1, &report));

    end_components(context, before);
}

/* The network process and a client of it (components/tests/tcpip_client.system.in, ADR-698). */
static void run_served(const SuiteContext *context, const char *client)
{
    const char *const expected[] = {"tcpip", client};
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;

    qemu_test_check("component_served",
                    started_in_order(context, ComponentBootStarted, expected,
                                     sizeof(expected) / sizeof(expected[0]), &report));

    end_components(context, before);
}

/*
 * One component, which says what it found, and the keeper that holds the run
 * on until it is told (components/tests/tcpip_self.system.in, ADR-697).
 */
static void run_kept(const SuiteContext *context, const char *name)
{
    const char *const expected[] = {name, "keeper"};
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;

    qemu_test_check("component_kept",
                    started_in_order(context, ComponentBootStarted, expected,
                                     sizeof(expected) / sizeof(expected[0]), &report));

    end_components(context, before);
}

/*
 * Components that leave (components/tests/leave.system, ADR-694): the boot
 * goes on past the first, and init is told neither of it nor of the one that
 * left when it was ready. Their processes are gone, so only the last is looked
 * at.
 */
static void run_leave(const SuiteContext *context)
{
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    char ended[COMPONENT_NAME_SIZE];
    component_boot_result_t result = suite_start_components(context, &report);

    /* The one that left last is collected at the kernel's next turn, which is here. */
    process_collect();

    const Component *left = component_next(NULL);

    qemu_test_check("components_left", result == ComponentBootStarted && report.ready_len == 2 &&
                                           components_live() == 1 && left != NULL &&
                                           strcmp(left->name, "stayer") == 0);
    qemu_test_check("components_left_untold", !component_end_take(ended));

    end_components(context, before);
}

/* A component that breaks a rule of a call's is ended for it, and the boot stops there. */
static void run_misuse(const SuiteContext *context)
{
    ComponentMemory before = memory_now(context->allocator);
    ComponentBootReport report;
    component_boot_result_t result = suite_start_components(context, &report);

    qemu_test_check("component_misuse", result == ComponentBootStopped && report.ready_len == 0);

    end_components(context, before);
}

bool component_suites_run(const char *name, const SuiteContext *context)
{
    if (strcmp(name, COMPONENT_HELLO_SUITE) == 0) {
        run_hello(context);
    } else if (strcmp(name, COMPONENT_WIN32_CALL_SUITE) == 0) {
        run_win32_call(context);
    } else if (strcmp(name, COMPONENT_ORDER_SUITE) == 0) {
        run_order(context);
    } else if (strcmp(name, COMPONENT_NOTIFY_SUITE) == 0) {
        run_notify(context);
    } else if (strcmp(name, COMPONENT_PPC_SUITE) == 0) {
        run_ppc(context);
    } else if (strcmp(name, COMPONENT_REGIONS_SUITE) == 0) {
        run_regions(context);
    } else if (strcmp(name, COMPONENT_QUEUE_SUITE) == 0) {
        run_queue(context);
    } else if (strcmp(name, COMPONENT_STUCK_SUITE) == 0) {
        run_stuck(context);
    } else if (strcmp(name, COMPONENT_IRQ_SUITE) == 0) {
        run_irq(context);
#ifdef CONFIG_VM86
    } else if (strcmp(name, COMPONENT_BIOS_SUITE) == 0) {
        run_bios(context);
#endif
#ifdef CONFIG_GUI
    } else if (strcmp(name, COMPONENT_DISPLAY_SUITE) == 0) {
        run_display_protocol(context);
    } else if (strcmp(name, COMPONENT_DISPLAY_DRIVER_SUITE) == 0) {
        run_display_driver(context, true);
    } else if (strcmp(name, COMPONENT_DISPLAY_HEADLESS_SUITE) == 0) {
        run_display_driver(context, false);
    } else if (strcmp(name, COMPONENT_DISPLAY_TEXT_SUITE) == 0) {
        run_display_text(context);
    } else if (strcmp(name, COMPONENT_CARD_MEMORY_SUITE) == 0) {
        run_card_memory(context);
#endif
    } else if (strcmp(name, COMPONENT_DMA_REGION_SUITE) == 0) {
        run_dma_region(context);
    } else if (strcmp(name, COMPONENT_SOUND_S16_SUITE) == 0 ||
               strcmp(name, COMPONENT_SOUND_U8_SUITE) == 0 ||
               strcmp(name, COMPONENT_SOUND_TAIL_SUITE) == 0 ||
               strcmp(name, COMPONENT_SOUND_REFUSALS_SUITE) == 0 ||
               strcmp(name, COMPONENT_SOUND_NONE_SUITE) == 0 ||
               strcmp(name, COMPONENT_WAIT_CHANNEL_SUITE) == 0) {
        run_sound(context);
    } else if (strcmp(name, COMPONENT_TIMER_SUITE) == 0) {
        run_timer(context);
    } else if (strcmp(name, COMPONENT_MEMORY_SUITE) == 0) {
        run_alone(context, "memories");
    } else if (strcmp(name, COMPONENT_RANDOM_SUITE) == 0) {
        run_alone(context, "randoms");
    } else if (strcmp(name, COMPONENT_LEAVE_SUITE) == 0) {
        run_leave(context);
    } else if (strcmp(name, COMPONENT_TCPIP_SELF_SUITE) == 0) {
        run_kept(context, "tcpip_self");
    } else if (strcmp(name, COMPONENT_TCPIP_CHECKED_SUITE) == 0) {
        run_kept(context, "tcpip_self_checked");
    } else if (strcmp(name, COMPONENT_TCPIP_SOCKETS_SUITE) == 0) {
        run_served(context, "netsockets");
    } else if (strcmp(name, COMPONENT_MISUSE_SUITE) == 0) {
        run_misuse(context);
    } else if (strcmp(name, COMPONENT_IOPORT_SUITE) == 0) {
        run_ioport(context);
    } else if (strcmp(name, COMPONENT_ATA_SUITE) == 0 ||
               strcmp(name, COMPONENT_ATA_NONE_SUITE) == 0) {
        run_ata(context, 2);
    } else if (strcmp(name, COMPONENT_ATA_SLAVE_SUITE) == 0 ||
               strcmp(name, COMPONENT_ATAPI_SUITE) == 0 ||
               strcmp(name, COMPONENT_ATAPI_EMPTY_SUITE) == 0 ||
               strcmp(name, COMPONENT_ATAPI_CHANGE_SUITE) == 0) {
        run_ata(context, 3);
    } else if (strcmp(name, COMPONENT_MODULE_READ_SUITE) == 0) {
        run_module_read(context);
    } else if (strcmp(name, COMPONENT_RAMDISK_SUITE) == 0) {
        run_ramdisk(context);
    } else if (strcmp(name, COMPONENT_PROTECT_SUITE) == 0) {
        run_protect(context);
    } else if (strcmp(name, PCI_ENUMERATE_SUITE) == 0) {
        run_pci_enumerate();
    } else if (strcmp(name, COMPONENT_PCI_PORTS_SUITE) == 0) {
        run_pci_ports(context);
    } else if (strcmp(name, COMPONENT_PCI_IRQ_SUITE) == 0) {
        run_pci_irq(context);
    } else if (strcmp(name, COMPONENT_PCI_IRQ_TAKEN_SUITE) == 0) {
        run_pci_irq_taken(context);
    } else if (strcmp(name, COMPONENT_PCI_IRQ_SHARED_SUITE) == 0) {
        run_pci_irq_shared(context);
    } else if (strcmp(name, COMPONENT_NET_SUITE) == 0) {
        run_net(context, 2);
    } else if (strcmp(name, COMPONENT_NET_BUSY_SUITE) == 0) {
        run_net(context, 3);
    } else if (strcmp(name, COMPONENT_NET_ABSENT_SUITE) == 0 ||
               strcmp(name, COMPONENT_TCPIP_ABSENT_SUITE) == 0) {
        run_net(context, 1);
    } else {
        return false;
    }

    return true;
}
