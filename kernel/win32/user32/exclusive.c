/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * An exclusive DirectDraw program's screen (M4, ADR-415), for DDRAW.DLL's
 * private calls: the window whose process took the screen with
 * DDSCL_EXCLUSIVE, the mode a process set and the desktop's size to put back,
 * the buffers of 16-bit words, or of bytes that name 256 colours, shared with
 * the display server, and the word the program reads, (generation << 1) | held,
 * to see them lost without a call. As Windows 95 with DirectX 6 does it (M3's
 * Q106FULL and Q106LOST): giving the level back keeps the mode;
 * RestoreDisplayMode and the end of the process that set it put the desktop's
 * back; when the owner's application loses the foreground its window is
 * minimized (unless DDSCL_NOWINDOWCHANGES) and the desktop and its mode come
 * back; active again as an icon it changes nothing, and open again it brings
 * its mode with it (Q124OWN, Q124BAR). 16 bits are 5:5:5, as on QEMU's Cirrus.
 * What waits for the display server is done where nothing holds the window
 * system: a call of the owner's, or the gate's settle step at any thread's
 * next call.
 */

#include "user32_internal.h"

#include "address_space.h"
#include "display.h"
#include "gui_gateway.h"
#include "gui_screen.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "scheduler.h"
#include "served.h"
#include "thread.h"
#include "user_startup.h"
#include "vm.h"

#define DESKTOP_BITS 32U

/* What 0xF046 fills in the program, as user_startup.h lays it out. */
typedef struct
{
    uint32_t format;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint32_t count;
    uint32_t buffers[DISPLAY_SERVER_BUFFERS];
    uint32_t state;
} DisplayBuffersAnswer;

static struct
{
    /* The level's holder: its process, window and DDSCL word; 0 when none. */
    uint32_t pid;
    uint32_t hwnd;
    uint32_t level;
    /* The screen is the owner's: its mode set and not lost since. */
    bool held;
    uint32_t generation;
    /* The process whose mode the screen shows, and the desktop's size before it. */
    uint32_t mode_pid;
    uint32_t kept_width;
    uint32_t kept_height;
    /* The mode the owner last set at this level, to come back to; no width when it set none. */
    uint32_t mode_width;
    uint32_t mode_height;
    uint32_t mode_bits;
    /* The buffers, where they are in the owner's space, and the state word's page. */
    DisplayBuffers buffers;
    uint32_t buffer_at[DISPLAY_SERVER_BUFFERS];
    uint32_t state_pid;
    uint32_t state_at;
    /* Work the window system cannot wait for, done at the next settle. */
    bool show_desktop;
    bool restore_mode;
    bool minimize;
    bool come_back;
    bool release;
    uint32_t release_pid;
} exclusive;

bool user32_exclusive_pending;

static AddressSpace *space_of(uint32_t pid)
{
    Win32Process *process = process_find_running(pid);

    return process != NULL ? process_address_space_of(process) : NULL;
}

static void write_state(void)
{
    AddressSpace *space = space_of(exclusive.state_pid);
    uint32_t frame;

    /* Looked up at each write: the page is the program's, which may have freed it. */
    if (space != NULL && vm_lookup(&space->vm, exclusive.state_at, &frame, NULL)) {
        *(volatile uint32_t *) phys_to_virt(frame) =
            (exclusive.generation << 1) | (exclusive.held ? 1U : 0U);
    }
}

static void lose(void)
{
    exclusive.held = false;
    exclusive.generation++;
    write_state();
}

/* A page map of the largest buffer the display takes: 16 MiB of 4 KiB pages. */
#define SCAN_MAP_BYTES 512U

/*
 * The shown buffer scanned out as a card scans its video memory: what the
 * owner wrote there since the last look reaches the screen whether a
 * DirectDraw call presented it or not (a movie player decodes into the
 * primary through a pointer kept from a Lock). The rows its dirtied pages
 * hold are presented at the next post and the pages marked clean again, at
 * most once a tick, from where pending work is served with interrupts off:
 * the owner cannot write between the look and the clearing.
 */
void user32_exclusive_scan_out(void)
{
    static uint32_t looked_at;
    uint32_t shown = display_shown();
    uint32_t now = scheduler_ticks();

    if (exclusive.buffers.count == 0 || shown == 0 || shown > exclusive.buffers.count ||
        now == looked_at) {
        return;
    }
    looked_at = now;

    AddressSpace *space = space_of(exclusive.pid);
    uint32_t index = shown - 1U;
    uint32_t pitch = exclusive.buffers.pitch;
    uint32_t size = pitch * exclusive.buffers.height;
    uint32_t pages = (size + PHYS_FRAME_SIZE - 1U) / PHYS_FRAME_SIZE;
    uint8_t map[SCAN_MAP_BYTES];

    if (space == NULL || exclusive.buffer_at[index] == 0 || pages > SCAN_MAP_BYTES * 8U ||
        vm_dirty_pages(&space->vm, exclusive.buffer_at[index], size, map, pages) == 0) {
        return;
    }
    vm_clear_dirty_range(&space->vm, exclusive.buffer_at[index], size);

    uint32_t first = pages;
    uint32_t last = 0;

    for (uint32_t page = 0; page < pages; page++) {
        if ((map[page / 8U] & (1U << (page % 8U))) != 0) {
            first = page < first ? page : first;
            last = page;
        }
    }

    uint32_t bottom = ((last + 1U) * PHYS_FRAME_SIZE + pitch - 1U) / pitch;

    display_buffer_rows(index, first * PHYS_FRAME_SIZE / pitch,
                        bottom < exclusive.buffers.height ? bottom : exclusive.buffers.height);
}

/* The buffers given back: out of the owner's space while it is there, the screen the desktop's. */
static void free_buffers(uint32_t pid)
{
    AddressSpace *space = space_of(pid);

    if (exclusive.buffers.count == 0) {
        return;
    }
    for (uint32_t i = 0; i < exclusive.buffers.count; i++) {
        if (space != NULL) {
            (void) address_space_release(space, exclusive.buffer_at[i]);
        }
        exclusive.buffer_at[i] = 0;
    }
    display_buffers_give();
    exclusive.buffers.count = 0;
}

static void put_mode_back(void)
{
    if (exclusive.mode_pid == 0) {
        return;
    }
    exclusive.mode_pid = 0;
    display_report_bits(DESKTOP_BITS);
    (void) user32_change_screen(exclusive.kept_width, exclusive.kept_height);
}

/* Whether the owner's window is the active one; an icon can be. */
static bool in_front(bool open)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDisplayChange);
    const GuiWindow *window = user32_window(exclusive.hwnd);
    bool answer = window != NULL && user32_desktop()->active == exclusive.hwnd &&
                  (!open || (window->style & WS_MINIMIZE) == 0);

    gui_gateway_leave(&call);

    return answer;
}

/*
 * The owner's window made an icon by its own thread, with no WM_SYSCOMMAND,
 * which a program may keep to itself: Q106LOST shows none. It comes after the
 * desktop's mode, so that the place it opens at again is on that screen.
 */
static void minimize_window(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDisplayChange);
    GuiWindow *window = user32_window(exclusive.hwnd);

    if (window != NULL && user32_desktop()->active != exclusive.hwnd) {
        user32_hand_command(window, SW_SHOWMINNOACTIVE);
    }
    gui_gateway_leave(&call);
}

/* A mode shown for the owner, whose screen it is from then on, its surfaces lost by it. */
static bool show_mode(uint32_t width, uint32_t height, uint32_t bits)
{
    const GfxSurface *desktop = display_desktop();

    if (desktop == NULL) {
        return false;
    }
    if (exclusive.mode_pid == 0) {
        exclusive.kept_width = desktop->width;
        exclusive.kept_height = desktop->height;
    }
    exclusive.mode_pid = exclusive.pid;
    /* A new mode loses the buffers of the old one, as a mode change loses surfaces. */
    free_buffers(exclusive.pid);
    display_report_bits(bits);
    if (user32_change_screen(width, height) != 0) {
        return false;
    }
    exclusive.held = true;
    exclusive.generation++;
    write_state();

    return true;
}

/* The owner's window over the whole screen again, by its own thread, and above every other. */
static void cover_screen(void)
{
    User32Desktop *state = user32_desktop();
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDisplayChange);
    GuiWindow *window = user32_window(exclusive.hwnd);

    if (window != NULL) {
        GuiHanded handed = {.command = window->handed.command,
                            .shown = window->style & (WS_MINIMIZE | WS_MAXIMIZE),
                            .flags = SWP_NOZORDER | SWP_NOACTIVATE,
                            .placed = gui_screen_rect()};

        gui_window_set_topmost(&state->windows, window, true);
        gui_window_raise(&state->windows, window);
        user32_hand_placement(window, &handed);
    }
    gui_gateway_leave(&call);
}

/*
 * The owner's window is open and in front again, and its mode with it, as
 * DirectDraw sets it on Windows 95 (Q124OWN, Q124BAR). The surfaces stay lost
 * until the program restores them. A window that went meanwhile, or gave the
 * foreground up again, brings nothing back.
 */
static void come_back(void)
{
    if (exclusive.pid == 0 || exclusive.held || !in_front(true)) {
        return;
    }
    if (show_mode(exclusive.mode_width, exclusive.mode_height, exclusive.mode_bits)) {
        cover_screen();
    } else {
        put_mode_back();
    }
}

static void settle_later(void)
{
    user32_exclusive_pending = true;
}

void user32_exclusive_settle(void)
{
    if (!user32_exclusive_pending) {
        return;
    }
    user32_exclusive_pending = false;
    if (exclusive.release) {
        exclusive.release = false;
        free_buffers(exclusive.release_pid);
    }
    if (exclusive.show_desktop) {
        exclusive.show_desktop = false;
        display_desktop_show();
    }
    if (exclusive.restore_mode) {
        exclusive.restore_mode = false;
        put_mode_back();
    }
    if (exclusive.minimize) {
        exclusive.minimize = false;
        minimize_window();
    }
    if (exclusive.come_back) {
        exclusive.come_back = false;
        come_back();
    }
}

/* The level given up: the screen the desktop's again, the mode left as it is (Q106FULL lvnull). */
static void give_up_level(void)
{
    lose();
    exclusive.release = true;
    exclusive.release_pid = exclusive.pid;
    exclusive.show_desktop = true;
    exclusive.pid = 0;
    exclusive.hwnd = 0;
    exclusive.level = 0;
    exclusive.mode_width = 0;
    settle_later();
}

static uint32_t take(uint32_t hwnd, uint32_t level)
{
    uint32_t pid = process_id(process_current());
    GuiCall call;
    bool mine;

    if ((level & DISPLAY_DDSCL_EXCLUSIVE) == 0) {
        if (exclusive.pid == pid) {
            give_up_level();
            user32_exclusive_settle();
        }
        return DISPLAY_CALL_DONE;
    }
    gui_gateway_enter(&call, GuiOpDisplayChange);
    GuiWindow *window = user32_window(hwnd);

    mine = window != NULL && window->owner_pid == pid;
    gui_gateway_leave(&call);
    if (!mine || (exclusive.pid != 0 && exclusive.pid != pid)) {
        return DISPLAY_CALL_NOT_OWNER;
    }
    exclusive.pid = pid;
    exclusive.hwnd = hwnd;
    exclusive.level = level;

    return DISPLAY_CALL_DONE;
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

static uint32_t set_mode(uint32_t width, uint32_t height, uint32_t bits)
{
    uint32_t pid = process_id(process_current());

    if (width == 0 && height == 0 && bits == 0) {
        if (exclusive.mode_pid == pid) {
            put_mode_back();
        }
        if (exclusive.pid == pid) {
            exclusive.mode_width = 0;
        }
        return DISPLAY_CALL_DONE;
    }
    if (exclusive.pid != pid) {
        return DISPLAY_CALL_NOT_OWNER;
    }
    if (!in_front(false)) {
        return DISPLAY_CALL_NOT_IN_FRONT;
    }
    if ((bits != 8U && bits != 16U && bits != DESKTOP_BITS) || !listed(width, height) ||
        !show_mode(width, height, bits)) {
        return DISPLAY_CALL_NOT_LISTED;
    }
    exclusive.mode_width = width;
    exclusive.mode_height = height;
    exclusive.mode_bits = bits;

    return DISPLAY_CALL_DONE;
}

/*
 * The word's page, the program's own and read only to it, made once a program:
 * it stays when the level goes with the window, since a surface kept from
 * before still reads there that it is lost.
 */
static bool make_state(AddressSpace *space)
{
    uint32_t pid = process_id(process_current());
    uint32_t base;

    if (exclusive.state_pid == pid) {
        return true;
    }
    if (address_space_reserve(space, 0, PHYS_FRAME_SIZE, RegionReservation, PAGE_READONLY, &base) !=
        RegionsOk) {
        return false;
    }
    if (address_space_commit(space, base, PHYS_FRAME_SIZE, PAGE_READONLY, VmPageUser) !=
        RegionsOk) {
        (void) address_space_release(space, base);
        return false;
    }
    exclusive.state_pid = pid;
    exclusive.state_at = base;

    return true;
}

static uint32_t make_buffers(uint32_t count, uint32_t answer_at)
{
    Win32Process *caller = process_current();
    AddressSpace *space = process_address_space_of(caller);
    const GfxSurface *desktop = display_desktop();
    DisplayBuffersAnswer answer;

    if (exclusive.pid != process_id(caller)) {
        return DISPLAY_CALL_NOT_OWNER;
    }
    free_buffers(process_id(caller));
    if (count == 0) {
        return DISPLAY_CALL_DONE;
    }
    if (!exclusive.held || desktop == NULL) {
        return DISPLAY_CALL_NOT_IN_FRONT;
    }
    uint32_t bits = display_reported_bits();

    if ((bits != 8U && bits != 16U) || count > DISPLAY_SERVER_BUFFERS) {
        return DISPLAY_CALL_NOT_LISTED;
    }
    if (!make_state(space) ||
        !display_buffers_take(count, desktop->width, desktop->height,
                              bits == 8U ? DISPLAY_FORMAT_INDEX8 : DISPLAY_FORMAT_RGB555,
                              &exclusive.buffers)) {
        return DISPLAY_CALL_NO_MEMORY;
    }
    memset(&answer, 0, sizeof(answer));
    for (uint32_t i = 0; i < count; i++) {
        if (address_space_share_anywhere(space, exclusive.buffers.frames[i].size,
                                         exclusive.buffers.frames[i].base, PAGE_READWRITE,
                                         VmPageUser | VmPageWritable,
                                         &exclusive.buffer_at[i]) != RegionsOk) {
            exclusive.buffers.count = i;
            free_buffers(process_id(caller));
            return DISPLAY_CALL_NO_MEMORY;
        }
        answer.buffers[i] = exclusive.buffer_at[i];
    }
    answer.format = exclusive.buffers.format;
    answer.width = exclusive.buffers.width;
    answer.height = exclusive.buffers.height;
    answer.pitch = exclusive.buffers.pitch;
    answer.count = count;
    answer.state = exclusive.state_at;
    write_state();
    if (!process_copy_out((void *) answer_at, &answer, sizeof(answer))) {
        free_buffers(process_id(caller));
        return DISPLAY_CALL_NO_MEMORY;
    }

    return DISPLAY_CALL_DONE;
}

/*
 * The windows above the program's own, which Windows 95's GDI draws on the
 * screen over its picture (ADR-417): every top-level window shown and stacked
 * above it, by its frame; past DISPLAY_OVERLAY_MAX the last takes in the rest.
 * Read with the window system held: inside a drawing, or the gateway entered.
 */
static uint32_t windows_above(DisplayRect *rects)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindow *own = user32_window(exclusive.hwnd);
    uint32_t count = 0;

    if (own == NULL) {
        return 0;
    }

    uint32_t depth = gui_window_depth(windows, own);

    for (uint32_t at = 0; at < depth; at++) {
        const GuiWindow *window = gui_window_at_depth(windows, at);

        if (window == NULL || !gui_window_shown(windows, window) ||
            window->window.left >= window->window.right ||
            window->window.top >= window->window.bottom) {
            continue;
        }

        DisplayRect rect = {window->window.left, window->window.top, window->window.right,
                            window->window.bottom};

        if (count < DISPLAY_OVERLAY_MAX) {
            rects[count++] = rect;
            continue;
        }

        DisplayRect *last = &rects[count - 1];

        last->left = rect.left < last->left ? rect.left : last->left;
        last->top = rect.top < last->top ? rect.top : last->top;
        last->right = rect.right > last->right ? rect.right : last->right;
        last->bottom = rect.bottom > last->bottom ? rect.bottom : last->bottom;
    }

    return count;
}

/*
 * Windows 95's GDI draws on the screen, which the exclusive program's front
 * buffer is: an edit box that is a child of its window shows over its picture,
 * until the program draws there again. A child's drawing is told by its
 * bounds, which its frame holds; what the window itself draws stays on the
 * desktop behind (ADR-850), and so do 16-bit screens' children.
 */
void user32_exclusive_child_drawn(const RECT *drawn)
{
    if (exclusive.pid == 0 || !exclusive.held || display_shown() == 0 ||
        exclusive.buffers.format != DISPLAY_FORMAT_INDEX8) {
        return;
    }

    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *own = user32_window(exclusive.hwnd);
    const GuiWindow *child;

    for (uint32_t depth = 0;
         own != NULL && (child = gui_window_child_at(windows, own, depth)) != NULL; depth++) {
        const RECT *frame = &child->window;

        if (!gui_window_shown(windows, child) || drawn->left < frame->left ||
            drawn->top < frame->top || drawn->right > frame->right ||
            drawn->bottom > frame->bottom) {
            continue;
        }

        GuiRegion region;

        user32_visible(child, *drawn, &region);
        for (uint32_t i = 0; i < region.count; i++) {
            DisplayRect rect = {region.rects[i].left, region.rects[i].top, region.rects[i].right,
                                region.rects[i].bottom};

            display_buffer_draw(&rect);
        }
        return;
    }
}

void user32_exclusive_overlay(const RECT *drawn)
{
    if (exclusive.pid == 0 || !exclusive.held || display_shown() == 0) {
        return;
    }

    DisplayRect rects[DISPLAY_OVERLAY_MAX];
    uint32_t count = windows_above(rects);

    if (drawn == NULL) {
        display_overlay_set(rects, count, NULL);
        return;
    }

    DisplayRect at = {drawn->left, drawn->top, drawn->right, drawn->bottom};

    display_overlay_set(rects, count, &at);
}

static uint32_t present(uint32_t index, uint32_t rect_at)
{
    RECT rect = {0, 0, 0, 0};

    if (exclusive.pid != process_id(process_current())) {
        return DISPLAY_CALL_NOT_OWNER;
    }
    if (index == DISPLAY_PRESENT_DESKTOP) {
        /* The level, the mode and the buffers stay; a buffer's next present shows it again. */
        display_desktop_show();
        return DISPLAY_CALL_DONE;
    }
    if (!exclusive.held || index >= exclusive.buffers.count) {
        return DISPLAY_CALL_NOT_IN_FRONT;
    }
    if (rect_at != 0 && !process_copy_in(&rect, (const void *) rect_at, sizeof(rect))) {
        return DISPLAY_CALL_NOT_LISTED;
    }

    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);
    user32_exclusive_overlay(NULL);
    gui_gateway_leave(&call);

    return display_buffer_show(index, rect_at == 0, rect.left, rect.top, rect.right, rect.bottom)
               ? DISPLAY_CALL_DONE
               : DISPLAY_CALL_NOT_IN_FRONT;
}

/* The 256 colours of the owner's buffers, kept for the next ones when it has none yet. */
static uint32_t set_colours(uint32_t colours_at)
{
    uint32_t colours[DISPLAY_BUFFER_COLOURS];

    if (exclusive.pid != process_id(process_current())) {
        return DISPLAY_CALL_NOT_OWNER;
    }
    if (!process_copy_in(colours, (const void *) colours_at, sizeof(colours))) {
        return DISPLAY_CALL_NOT_LISTED;
    }
    display_colours_set(colours);

    return DISPLAY_CALL_DONE;
}

uint32_t user32_visible_rects(uint32_t hwnd, uint32_t rects_at, uint32_t room)
{
    GuiCall call;
    GuiRegion region;
    uint32_t count = DISPLAY_VISIBLE_NONE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hwnd);

    if (window != NULL) {
        user32_visible(window, window->client, &region);

        uint32_t written = region.count < room ? region.count : room;

        if (written == 0 ||
            process_copy_out((void *) rects_at, region.rects, written * sizeof(region.rects[0]))) {
            count = region.count;
        }
    }
    gui_gateway_leave(&call);

    return count;
}

uint32_t user32_display_call(uint32_t id, uint32_t ecx, uint32_t edx, uint32_t ebx)
{
    user32_exclusive_settle();
    switch (id) {
    case SYSCALL_DISPLAY_EXCLUSIVE:
        return take(ecx, edx);
    case SYSCALL_DISPLAY_MODE:
        return set_mode(ecx, edx, ebx);
    case SYSCALL_DISPLAY_BUFFERS:
        return make_buffers(ecx, edx);
    case SYSCALL_DISPLAY_COLOURS:
        return set_colours(ecx);
    default:
        return present(ecx, edx);
    }
}

void user32_exclusive_activated(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (hwnd == 0 || hwnd != exclusive.hwnd || exclusive.held || exclusive.mode_width == 0 ||
        window == NULL || (window->style & WS_MINIMIZE) != 0) {
        return;
    }
    exclusive.come_back = true;
    settle_later();
}

void user32_exclusive_deactivated(uint32_t tid)
{
    GuiWindow *window = user32_window(exclusive.hwnd);

    if (exclusive.pid == 0 || !exclusive.held || window == NULL || window->owner_tid != tid) {
        return;
    }
    lose();
    if ((exclusive.level & DISPLAY_DDSCL_NOWINDOWCHANGES) == 0) {
        exclusive.minimize = true;
    }
    exclusive.show_desktop = true;
    exclusive.restore_mode = exclusive.mode_pid != 0;
    settle_later();
}

bool user32_exclusive_held(void)
{
    return exclusive.held;
}

void user32_exclusive_window_gone(uint32_t hwnd)
{
    if (hwnd != 0 && hwnd == exclusive.hwnd) {
        give_up_level();
    }
}

void user32_exclusive_process_gone(uint32_t pid)
{
    const Thread *thread = thread_current();

    if (pid == exclusive.pid) {
        give_up_level();
    }
    if (pid == exclusive.mode_pid) {
        exclusive.restore_mode = true;
        settle_later();
    }
    if (pid == exclusive.state_pid) {
        exclusive.state_pid = 0;
        exclusive.state_at = 0;
    }
    /*
     * Its own thread ending it in a call of its own (ExitProcess), with no
     * GUI operation open, puts the screen back at once, telling windows as a
     * mode change does; ended any other way (a fault no handler took, the
     * controller's reap), it waits for a thread's next call.
     */
    if (user32_exclusive_pending && thread != NULL && thread->state == ThreadRunning &&
        thread->serving != NULL && !gui_gateway_held()) {
        user32_exclusive_settle();
    }
}

uint32_t user32_exclusive_state(void)
{
    return (exclusive.generation << 1) | (exclusive.held ? 1U : 0U);
}
