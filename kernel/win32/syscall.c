/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "syscall.h"

#include <stddef.h>
#include <stdbool.h>

#include "advapi32.h"
#include "component.h"
#include "cpu.h"
#include "execution_context.h"
#include "fm.h"
#include "gdt.h"
#include "idt.h"
#include "init_services.h"
#include "k32_registry.h"
#include "kernel32.h"
#include "ldt_table.h"
#include "libk.h"
#include "network_call.h"
#include "panic.h"
#include "process.h"
#include "registry.h"
#include "scheduler.h"
#include "sections.h"
#include "sound_buffers.h"
#include "syscall_limits.h"
#include "system_sounds.h"
#include "thread.h"
#include "user_access.h"
#include "user_frame.h"
#include "user_startup.h"
#include "vm_host.h"
#include "wave.h"

#ifdef CONFIG_VM86
#include "low.h"
#include "protected.h"
#include "run.h"
#include "video_window.h"
#endif

#ifdef CONFIG_GUI
#include "gdi32.h"
#include "served.h"
#include "shell32.h"
#include "user32.h"
#endif

_Static_assert(
    USER_STARTUP_SYSCALL_ENTERED / SYSCALL_NAMESPACE_SIZE == SYSCALL_PRIVATE_NAMESPACE &&
        USER_STARTUP_SYSCALL_ATTACH_REFUSED / SYSCALL_NAMESPACE_SIZE == SYSCALL_PRIVATE_NAMESPACE &&
        USER_STARTUP_SYSCALL_DETACHED / SYSCALL_NAMESPACE_SIZE == SYSCALL_PRIVATE_NAMESPACE &&
        USER_STARTUP_SYSCALL_CALLBACK_RETURN / SYSCALL_NAMESPACE_SIZE ==
            SYSCALL_PRIVATE_NAMESPACE &&
        USER_STARTUP_SYSCALL_THREAD_RETURNED / SYSCALL_NAMESPACE_SIZE == SYSCALL_PRIVATE_NAMESPACE,
    "the startup code's calls are in the private namespace");

/*
 * Each body is called with its own __stdcall signature, which only the
 * assembly below knows how to honour: it pushes the copied arguments and
 * checks that the body took exactly that many bytes off again.
 */
typedef void (*SyscallBody)(void);

uint32_t syscall_invoke(SyscallBody body, const uint32_t *arguments, uint32_t arg_bytes);

void syscall_abi_violation(void);

#define KERNEL32_BODY(name, arg_bytes, ordinal) (SyscallBody) k32_##name,

/* The exports that are KERNEL32's own code come after these and have no body. */
static const SyscallBody kernel32_bodies[] = {KERNEL32_GATED(KERNEL32_BODY)};

#define KERNEL32_BODIES_LEN (sizeof(kernel32_bodies) / sizeof(kernel32_bodies[0]))

#define ADVAPI32_BODY(name, arg_bytes, ordinal) (SyscallBody) adv32_##name,

static const SyscallBody advapi32_bodies[] = {ADVAPI32_EXPORTS(ADVAPI32_BODY)};

typedef struct
{
    const SyscallBody *bodies;
    uint32_t bodies_len;
    uint32_t (*arg_bytes)(uint32_t index);
} SyscallNamespace;

#ifdef CONFIG_GUI
/* Indexed by registry position; an export with no body yet is a NULL entry. */
#define USER32_BODY(name) [User32Index##name] = (SyscallBody) u32_##name,
#define GDI32_BODY(name) [Gdi32Index##name] = (SyscallBody) g32_##name,
#define SHELL32_BODY(name) [Shell32Index##name] = (SyscallBody) sh32_##name,

static const SyscallBody user32_bodies[User32IndexCount] = {USER32_BODIES(USER32_BODY)};
static const SyscallBody gdi32_bodies[Gdi32IndexCount] = {GDI32_BODIES(GDI32_BODY)};
static const SyscallBody shell32_bodies[Shell32IndexCount] = {SHELL32_BODIES(SHELL32_BODY)};
#endif

/*
 * Without the GUI, the GUI's DLLs hold their IDs but nothing answers to them;
 * COMDLG32's never answer.
 */
static const SyscallNamespace namespaces[] = {
    {kernel32_bodies, KERNEL32_BODIES_LEN, k32_registry_arg_bytes},
#ifdef CONFIG_GUI
    {user32_bodies, User32IndexCount, user32_registry_arg_bytes},
    {gdi32_bodies, Gdi32IndexCount, gdi32_registry_arg_bytes},
    {shell32_bodies, Shell32IndexCount, shell32_registry_arg_bytes},
#else
    {NULL, 0, NULL},
    {NULL, 0, NULL},
    {NULL, 0, NULL},
#endif
    /* COMDLG32's, empty for good: its DLL is ring 3 code that enters no body (ADR-237). */
    {NULL, 0, NULL},
    {advapi32_bodies, Advapi32IndexCount, advapi32_registry_arg_bytes},
};

#define NAMESPACES_LEN (sizeof(namespaces) / sizeof(namespaces[0]))

/* Incremented only under the kernel lock, which no top half touches. */
static uint32_t dispatched;

static SyscallOrigins origins;

/* Whether a program may park its thread and hand the CPU back (ADR-059). */
static bool yield_allowed;

/* Whether a program may measure copy lifetimes (ADR-065). */
static bool copy_probe_allowed;

/* Whether a program may be switched away inside the kernel by hand (ADR-352). */
static bool kernel_probe_allowed;

/* Kernel probe bodies begun and ended since boot, which orders the threads' probes. */
static uint32_t kernel_probe_count;

#ifdef CONFIG_GUI
/* Whether a program may make a GUI operation break its class (ADR-072). */
static bool gui_class_probe_allowed;
#endif

/* What SYSCALL_COPY_PROBE reads from the program, every field a user address or a count. */
typedef struct
{
    uint32_t source;
    uint32_t size;
    uint32_t destination;
    uint32_t callback;
    uint32_t told;
} CopyProbeRequest;

#define COPY_PROBE_MAX_SIZE 64U

/* Far more turns than a thread needs to write a few bytes, however short a tick cuts them. */
#define COPY_PROBE_MAX_TURNS 1000U

/*
 * The CPU put the frame where the TSS told it to, so a frame from ring 3 that
 * is anywhere but right below the stack the thread's state says it enters on
 * came in on a stack the TSS should not have named.
 */
static void count_origin(const TrapFrame *frame)
{
    if (!trap_frame_from_user(frame)) {
        origins.from_kernel++;
        return;
    }

    origins.from_user++;

    if ((uint32_t) (uintptr_t) frame + trap_frame_size(frame) != thread_entry_stack()) {
        origins.off_kernel_stack++;
    }
    if (cpu_read_fs() != 0 || cpu_read_gs() != 0) {
        origins.with_program_segments++;
    }
    if (!scheduler_lock_owned()) {
        origins.without_lock++;
    }
}

/* "syscall " and eight hex digits, the reason an unknown ID gives for stopping. */
#define REASON_PREFIX "syscall "
#define REASON_SIZE (sizeof(REASON_PREFIX) - 1 + LIBK_HEX8_SIZE)

__attribute__((noreturn)) static void refuse(uint32_t id)
{
    char reason[REASON_SIZE];

    memcpy(reason, REASON_PREFIX, sizeof(REASON_PREFIX) - 1);
    libk_u32_to_hex8(id, &reason[sizeof(REASON_PREFIX) - 1]);

    process_abort(reason);
}

static bool find_body(uint32_t id, SyscallBody *body_out, uint32_t *arg_bytes_out)
{
    uint32_t namespace_index = id / SYSCALL_NAMESPACE_SIZE;
    uint32_t index = id % SYSCALL_NAMESPACE_SIZE;

    if (namespace_index >= NAMESPACES_LEN || index >= namespaces[namespace_index].bodies_len) {
        return false;
    }

    *body_out = namespaces[namespace_index].bodies[index];
    *arg_bytes_out = namespaces[namespace_index].arg_bytes(index);

    return *body_out != NULL;
}

/*
 * One turn of another thread may end before it gets anywhere: a tick can take
 * the CPU from it at its first instruction. So the probe goes on yielding
 * until that thread says that it is done.
 */
static bool yield_until_told(const TrapFrame *frame, uint32_t told)
{
    uint32_t word = 0;

    for (uint32_t turn = 0; word == 0 && turn < COPY_PROBE_MAX_TURNS; turn++) {
        scheduler_yield(frame);
        if (!process_copy_in(&word, (const void *) (uintptr_t) told, sizeof(word))) {
            return false;
        }
    }

    return word != 0;
}

/*
 * Everything the probe uses after the callback and the yields is its own copy:
 * the request included, since the program may rewrite that too. Only the
 * destination and the word it waits for are touched afterwards, and only
 * through copies that check them again then. Not inlined: what it holds would
 * be in the frame of every private call, and those that run a window's
 * procedure nest.
 */
__attribute__((noinline)) static uint32_t serve_copy_probe(TrapFrame *frame)
{
    CopyProbeRequest request;
    uint8_t data[COPY_PROBE_MAX_SIZE];
    uint32_t answer = 0;

    if (!process_copy_in(&request, (const void *) (uintptr_t) frame->ecx, sizeof(request)) ||
        request.size > COPY_PROBE_MAX_SIZE ||
        !process_copy_in(data, (const void *) (uintptr_t) request.source, request.size)) {
        return 0;
    }

    if (request.callback != 0) {
        uint32_t argument = request.source;
        uint32_t ignored;

        if (!process_call_user(request.callback, &argument, 1, &ignored)) {
            return 0;
        }
    }

    if (request.told == 0) {
        scheduler_yield(frame);
    } else if (yield_until_told(frame, request.told)) {
        answer |= COPY_PROBE_TOLD;
    }

    if (process_copy_out((void *) (uintptr_t) request.destination, data, request.size)) {
        answer |= COPY_PROBE_COPIED;
    }

    return answer;
}

/*
 * The thread is switched away inside the kernel ECX times, as an interrupt
 * would switch it, and each time comes back with the kernel lock and the
 * space it had (ADR-352).
 */
static void serve_kernel_probe(TrapFrame *frame)
{
    uint32_t turns = frame->ecx;
    uint32_t mode = frame->edx;
    uint32_t answer = KERNEL_PROBE_HELD | KERNEL_PROBE_SPACE_KEPT;
    uint32_t start = ++kernel_probe_count;
    uint32_t switches = scheduler_stats()->switches;
    Win32Process *own = process_current();

    if (mode == KERNEL_PROBE_NO_SWITCH) {
        scheduler_no_switch_enter();
    }
    if (mode == KERNEL_PROBE_FOREIGN_SPACE) {
        execution_context_load_space(NULL);
    }

    for (uint32_t turn = 0; turn < turns; turn++) {
        VmSpace *space_before;
        VmSpace *space_after;
        Win32Process *loaded_before;
        Win32Process *loaded_after;

        execution_context_save(&space_before, &loaded_before);

        uint32_t flags = cpu_interrupts_save();

        scheduler_preempt_kernel();
        cpu_interrupts_restore(flags);

        execution_context_save(&space_after, &loaded_after);
        if (space_after != space_before || loaded_after != loaded_before) {
            answer &= ~KERNEL_PROBE_SPACE_KEPT;
        }
        if (!scheduler_lock_owned()) {
            answer &= ~KERNEL_PROBE_HELD;
        }
    }

    if (mode == KERNEL_PROBE_STOP) {
        process_stop();
    }
    if (scheduler_stats()->switches != switches) {
        answer |= KERNEL_PROBE_SWITCHED;
    }
    if (mode == KERNEL_PROBE_FOREIGN_SPACE) {
        execution_context_load_space(own);
    }
    if (mode == KERNEL_PROBE_NO_SWITCH) {
        scheduler_no_switch_leave();
    }

    frame->eax = answer;
    frame->ecx = start;
    frame->edx = ++kernel_probe_count;
}

/* INT 30h's gate in an error code, and the instruction's length. */
#define SYSCALL_GATE_ERROR ((0x30U << 3) | 2U)
#define SYSCALL_GATE_INSTRUCTION_SIZE 2U

/*
 * Their arguments are in registers: nothing called them, so nothing pushed
 * any. Not inlined: a call of a system DLL nests in the program's callbacks
 * as deep as THREAD_USER_CALL_DEPTH, and each time through the gate would
 * carry what these keep.
 */
__attribute__((noinline)) static void serve_private(TrapFrame *frame, uint32_t id)
{
    switch (id) {
    case USER_STARTUP_SYSCALL_ENTERED:
        process_startup_entered(frame);
        return;

    case USER_STARTUP_SYSCALL_CALLBACK_RETURN:
        if (!thread_in_user_call()) {
            refuse(id);
        }
        thread_return_from_user(frame->ecx);

    case USER_STARTUP_SYSCALL_ATTACH_REFUSED:
        process_attach_refused(frame->ecx);

    case USER_STARTUP_SYSCALL_DETACHED:
        process_detached();

    case SYSCALL_CONTROLLER_YIELD:
        if (!yield_allowed) {
            refuse(id);
        }
        thread_park();
        return;

    case SYSCALL_YIELD:
        scheduler_yield(frame);
        return;

    case SYSCALL_KERNEL_PROBE:
        if (!kernel_probe_allowed) {
            refuse(id);
        }
        serve_kernel_probe(frame);
        return;

    case SYSCALL_COPY_PROBE: {
        if (!copy_probe_allowed) {
            refuse(id);
        }

        TrapFrame *outer = thread_current()->serving;

        thread_current()->serving = frame;
        frame->eax = serve_copy_probe(frame);
        thread_current()->serving = outer;
        return;
    }

    case SYSCALL_TICKS:
        frame->eax = scheduler_ticks();
        return;

    case SYSCALL_SEH_UNHANDLED:
        process_end_unhandled(frame->ecx, frame->edx);

    case SYSCALL_DLL_STUB:
        process_report_stub(frame->ecx);
        return;

    case SYSCALL_SEH_CONTINUE:
        user_frame_continue(frame, frame->ecx);
        return;

#ifdef CONFIG_VM86
    case SYSCALL_LOW_MEGABYTE:
        frame->eax = vm86_low_give(process_space(), process_vm86_low(process_current()));
        return;

    case SYSCALL_VIDEO_WINDOW:
        frame->eax = vm86_video_serve(frame->ecx, frame->edx);
        return;

    case SYSCALL_VM86_RUN:
    case SYSCALL_VM86_RUN_TIMED:
    case SYSCALL_PROTECTED_RUN: {
        TrapFrame *outer = thread_current()->serving;

        thread_current()->serving = frame;
        if (id == SYSCALL_PROTECTED_RUN) {
            frame->eax = vm86_protected_serve(frame->ecx, frame->edx);
        } else {
            frame->eax = vm86_run_serve(frame->ecx, id == SYSCALL_VM86_RUN_TIMED, frame->edx);
        }
        thread_current()->serving = outer;
        return;
    }
#endif

    case SYSCALL_FOREIGN_PROGRAM:
        frame->eax = vm_host_serve_program(process_vm_host_program(process_current()), frame->ecx);
        return;

    case SYSCALL_BOOT_MODULE:
        frame->eax = vm_host_serve_module(process_vm_host_program(process_current()), frame->ecx);
        return;

    case SYSCALL_DISK:
        frame->eax = k32_disk_serve(frame->ecx);
        return;

    case SYSCALL_CONSOLE_ORIGIN:
        frame->eax = process_console_origin(process_current());
        return;

    case SYSCALL_CONSOLE_MIRROR:
        frame->eax = k32_console_mirror_serve(frame->ecx);
        return;

    case SYSCALL_CONSOLE_RAW:
        frame->eax = k32_console_raw_serve(frame->ecx, frame->edx);
        return;

    case SYSCALL_CONSOLE_RAW_KEY:
        frame->eax = k32_console_raw_offer(frame->ecx, frame->edx);
        return;

    case SYSCALL_CONSOLE_RAW_READ:
        frame->eax = k32_console_raw_read(frame->ecx);
        return;

    case SYSCALL_CONSOLE_HOST:
        frame->eax = k32_console_host_serve(frame->ecx, frame->edx);
        return;

    case SYSCALL_SYSTEM_SOUNDS: {
        uint32_t value;

        frame->eax = system_sounds_serve(frame->ecx, &value);
        frame->edx = value;
        return;
    }

#ifdef CONFIG_GUI
    case SYSCALL_DISPLAY_EXCLUSIVE:
    case SYSCALL_DISPLAY_MODE:
    case SYSCALL_DISPLAY_BUFFERS:
    case SYSCALL_DISPLAY_PRESENT:
    case SYSCALL_DISPLAY_COLOURS: {
        /*
         * A mode change tells windows, calling into programs from this call;
         * a window procedure may make another display call meanwhile, whose
         * end gives the outer call its own frame back.
         */
        TrapFrame *outer = thread_current()->serving;

        thread_current()->serving = frame;
        frame->eax = user32_display_call(id, frame->ecx, frame->edx, frame->ebx);
        thread_current()->serving = outer;
        return;
    }

    case SYSCALL_DISPLAY_VISIBLE:
        frame->eax = user32_visible_rects(frame->ecx, frame->edx, frame->ebx);
        return;

    case SYSCALL_DISPLAY_MEMORY:
        frame->eax = display_card_memory();
        return;
#endif

    case SYSCALL_TIME_MS:
        frame->eax = scheduler_milliseconds();
        return;

    case SYSCALL_WAVE: {
        uint32_t value;

        frame->eax = wave_serve(frame->ecx, frame->edx, frame->ebx, &value);
        frame->edx = value;
        return;
    }

    case SYSCALL_NETWORK:
        frame->eax = network_call_serve(frame->ecx, frame->edx);
        return;

    case SYSCALL_FM: {
        uint32_t value;

        frame->eax = fm_serve(frame->ecx, frame->edx, frame->ebx, &value);
        frame->edx = value;
        return;
    }

    case SYSCALL_SOUND_BUFFER: {
        uint32_t value;

        frame->eax = sound_buffers_serve(frame->ecx, frame->edx, frame->ebx, &value);
        frame->edx = value;
        return;
    }

#ifdef CONFIG_GUI
    case SYSCALL_SYSTEM_MODAL:
        frame->eax = user32_system_modal_serve(frame->ecx);
        return;

    case SYSCALL_SHELL_MALLOC_ALLOC:
        frame->eax = shell32_malloc_alloc(frame->ecx);
        return;

    case SYSCALL_SHELL_MALLOC_REALLOC:
        frame->eax = shell32_malloc_realloc(frame->ecx, frame->edx);
        return;

    case SYSCALL_SHELL_MALLOC_FREE:
        shell32_malloc_free(frame->ecx);
        return;

    case SYSCALL_SHELL_MALLOC_SIZE:
        frame->eax = shell32_malloc_size(frame->ecx);
        return;

    case SYSCALL_SHELL_MALLOC_QUERY:
        frame->eax = shell32_malloc_query(frame->ecx, frame->edx);
        return;

    case SYSCALL_SHELL_FOLDER:
        frame->eax = shell32_folder_serve(frame->ecx, frame->edx);
        return;

    case SYSCALL_SHELL_FOLDER_LIST:
        frame->eax = shell32_folder_list_serve(frame->ecx, frame->edx);
        return;
#endif

    case SYSCALL_LDT_SET:
        frame->eax = ldt_table_serve_set(process_ldt(process_current()), process_space()->allocator,
                                         frame->ecx);
        return;

    case SYSCALL_LDT_CLEAR:
        ldt_table_serve_clear(process_ldt(process_current()), frame->ecx, frame->edx);
        frame->eax = 0;
        return;

    case SYSCALL_FLAT_STACK_FIELD:
        frame->eax = thread_current()->tib + THREAD_FLAT_STACK_OFFSET;
        return;

    case SYSCALL_WAIT_THREAD:
        frame->eax = thread_wait(frame->ecx);
        return;

    case SYSCALL_SECTION_WAIT:
        frame->eax = section_wait(frame->edx) ? 1 : 0;
        return;

    case SYSCALL_SECTION_NEXT:
        section_next(frame->edx);
        return;

    case SYSCALL_INIT_LOG_READ:
        if (!init_services_is_init()) {
            refuse(id);
        }
        frame->eax = init_services_read_log(frame->ecx, frame->edx);
        return;

    case SYSCALL_INIT_LOG_WRITE:
        if (!init_services_is_init()) {
            refuse(id);
        }
        frame->eax = init_services_write_log(frame->ecx, frame->edx) ? 1 : 0;
        return;

    case SYSCALL_INIT_END_OTHERS:
        if (!init_services_is_init()) {
            refuse(id);
        }
        init_services_end_others();
        return;

    case SYSCALL_INIT_MOUNT:
        if (!init_services_is_init()) {
            refuse(id);
        }
        frame->eax = init_services_mount(frame->ecx);
        return;

    case SYSCALL_INIT_UNMOUNT:
        if (!init_services_is_init()) {
            refuse(id);
        }
        frame->eax = init_services_unmount(frame->ecx);
        return;

    case SYSCALL_INIT_WAIT_END:
        if (!init_services_is_init()) {
            refuse(id);
        }
        frame->eax = init_services_wait_end(frame->ecx, frame->edx);
        return;

    case SYSCALL_INIT_SESSION_END:
        if (!init_services_is_init()) {
            refuse(id);
        }
        frame->eax = init_services_session_end();
        return;

    case SYSCALL_INIT_RESTART:
        if (!init_services_is_init()) {
            refuse(id);
        }
        frame->eax = init_services_restart(frame->ecx, frame->edx);
        return;

    case SYSCALL_INIT_REGISTRY_SNAPSHOT: {
        uint32_t generation;

        if (!init_services_is_init()) {
            refuse(id);
        }
        frame->eax = registry_keep_snapshot(frame->ecx, frame->edx, &generation);
        frame->edx = generation;
        return;
    }

    case SYSCALL_INIT_REGISTRY_WAIT:
        if (!init_services_is_init()) {
            refuse(id);
        }
        frame->eax = registry_keep_wait(frame->ecx);
        return;

#ifdef CONFIG_GUI
    case SYSCALL_DISPATCH_TARGET:
        frame->eax = user32_dispatch_target(frame->ecx);
        return;

    case SYSCALL_GUI_CLASS_PROBE:
        if (!gui_class_probe_allowed) {
            refuse(id);
        }
        user32_class_probe();
        return;

    case SYSCALL_DIALOG_MESSAGE: {
        /* The dialog sends to the program's windows, which calls back into it. */
        Thread *thread = thread_current();
        TrapFrame *outer = thread->serving;

        thread->serving = frame;
        frame->eax = user32_dialog_message(frame->ecx, frame->edx);
        thread->serving = outer;
        return;
    }

    case SYSCALL_CONSOLE_KEY:
        frame->eax = user32_console_key(frame->ecx, frame->edx);
        return;

    case SYSCALL_SHELL_ITEM_LINK:
        frame->eax = shell32_item_link(frame->ecx);
        return;
    case SYSCALL_SHELL_BIN_LIST:
    case SYSCALL_SHELL_BIN_RESTORE:
    case SYSCALL_SHELL_BIN_DELETE:
    case SYSCALL_SHELL_BIN_EMPTY: {
        /* Their boxes send to the program's windows, which calls back into it. */
        Thread *thread = thread_current();
        TrapFrame *outer = thread->serving;

        thread->serving = frame;
        frame->eax = id == SYSCALL_SHELL_BIN_LIST      ? shell32_bin_list(frame->ecx, frame->edx)
                     : id == SYSCALL_SHELL_BIN_RESTORE ? shell32_bin_restore(frame->ecx)
                     : id == SYSCALL_SHELL_BIN_DELETE  ? shell32_bin_delete(frame->ecx)
                                                       : shell32_bin_empty(frame->ecx);
        thread->serving = outer;
        return;
    }

    case SYSCALL_SHELL_END_SESSION:
        shell32_end_session(frame->ecx);
        return;

    case SYSCALL_CLASS_PROCEDURE: {
        /* The procedure may send to the program's windows, which calls back into it. */
        Thread *thread = thread_current();
        TrapFrame *outer = thread->serving;

        thread->serving = frame;
        frame->eax = user32_class_procedure(frame->ecx,
                                            trap_frame_interrupted_esp(frame) + sizeof(uint32_t));
        thread->serving = outer;
        return;
    }
#endif

    case USER_STARTUP_SYSCALL_THREAD_RETURNED:
        if (thread_current() == process_primary_thread(process_current())) {
            refuse(id);
        }

        /*
         * The last thread's return ends the process, and its DLLs hear that
         * through this frame.
         */
        thread_current()->serving = frame;
        process_end_thread(frame->ecx);
        thread_current()->serving = NULL;
        return;

    default:
        refuse(id);
    }
}

/* The calls that end the thread or the process, which a program unwound past a call may still make.
 */
static bool ends_thread(uint32_t id)
{
    return id == K32IndexExitProcess || id == K32IndexExitThread ||
           id == USER_STARTUP_SYSCALL_DETACHED || id == SYSCALL_SEH_UNHANDLED;
}

/*
 * A handler that unwound past a call the kernel made into the program leaves
 * that call open while the program runs on above it: the stack pointer it
 * calls in with lies, on its own stack, above the one the open call was made
 * under. Nothing the abandoned call was doing can be finished, so the program
 * ends unless it is ending already (ADR-266, PROVISIONAL: Windows 95's answer
 * is unmeasured). A stack a program keeps elsewhere is no unwind of this.
 */
static bool unwound_past_call(const Thread *caller, const TrapFrame *frame, uint32_t id)
{
    if (caller->serving == NULL || ends_thread(id)) {
        return false;
    }

    uint32_t esp = trap_frame_interrupted_esp(frame);

    return esp > trap_frame_interrupted_esp(caller->serving) && esp >= caller->stack_base &&
           esp - caller->stack_base < caller->stack_size;
}

/* A system DLL's call: its arguments copied, its body run. */
static void serve_export(TrapFrame *frame, uint32_t id)
{
    SyscallBody body;
    uint32_t arg_bytes;

    if (!find_body(id, &body, &arg_bytes)) {
        refuse(id);
    }

    /* Above the return address the program's call pushed on its way into the thunk. */
    uint32_t arguments_at = trap_frame_interrupted_esp(frame) + sizeof(uint32_t);
    uint32_t arguments[SYSCALL_MAX_ARG_BYTES / sizeof(uint32_t)];
    const VmSpace *space = process_space();

    if (space == NULL || !user_copy_from(space, arguments, arguments_at, arg_bytes)) {
        process_abort("syscall stack");
    }

    /*
     * A call into the program made while serving this one nests another. The
     * frame is the thread's: another thread may run and make calls of its own
     * before this one returns.
     */
    Thread *thread = thread_current();
    TrapFrame *outer = thread->serving;

    dispatched++;
    thread->serving = frame;
    frame->eax = syscall_invoke(body, arguments, arg_bytes);
    thread->serving = outer;
}

void syscall_dispatch(TrapFrame *frame)
{
    uint32_t id = frame->eax;

    count_origin(frame);

    /*
     * Only a running thread enters the gate, and only with its own process's
     * directory loaded: the arguments are read, and the call served, for the
     * process the thread belongs to and no other (ADR-064).
     */
    const Thread *caller = thread_current();

    if (caller == NULL || caller->state != ThreadRunning ||
        execution_context_loaded() != caller->process) {
        panic("the syscall gate was entered outside its thread's own process");
    }

    /* A component is no Win32 program: the component calls are all it may make (ADR-176). */
    if (component_of(caller->process) != NULL) {
        component_calls_serve(frame);
        return;
    }

    /*
     * The gate serves flat code only: it reads arguments, and makes calls into
     * the program, on the flat stack. INT 30h from a VM host's 16-bit code is
     * the #GP its gate would raise were it closed, at the instruction, for the
     * host to serve as it serves INT 21h (ADR-267).
     */
    if (TRAP_FRAME_SELECTOR(frame->cs) != GDT_SELECTOR_USER_CODE ||
        TRAP_FRAME_SELECTOR(frame->user_ss) != GDT_SELECTOR_USER_DATA) {
        frame->vector = IDT_VECTOR_GENERAL_PROTECTION;
        frame->error_code = SYSCALL_GATE_ERROR;
        frame->eip -= SYSCALL_GATE_INSTRUCTION_SIZE;
        process_fault(frame, 0);
        return;
    }

    if (unwound_past_call(caller, frame, id)) {
        process_abort("callback unwound");
    }

#ifdef CONFIG_GUI
    /*
     * What an exclusive program's screen left for a thread outside the window
     * system (ADR-415). A change of mode tells the thread's own windows, so it is
     * served as a call of its own: with no frame named there would be no stack
     * to call into, and with an outer call's the stack below it is in use.
     */
    if (user32_exclusive_pending) {
        TrapFrame *outer = thread_current()->serving;

        thread_current()->serving = frame;
        user32_exclusive_settle();
        thread_current()->serving = outer;
    }
#endif

    if (id / SYSCALL_NAMESPACE_SIZE == SYSCALL_PRIVATE_NAMESPACE) {
        serve_private(frame, id);
    } else {
        serve_export(frame, id);
    }

#ifdef CONFIG_GUI
    /* The call's locals are gone, and with them what its visible regions were given (ADR-674). */
    user32_regions_left(caller->tid, (uint32_t) (uintptr_t) frame);
#endif
}

TrapFrame *syscall_frame(void)
{
    Thread *thread = thread_current();

    return thread != NULL ? thread->serving : NULL;
}

void syscall_allow_copy_probe(bool allowed)
{
    copy_probe_allowed = allowed;
}

void syscall_allow_kernel_probe(bool allowed)
{
    kernel_probe_allowed = allowed;
}

#ifdef CONFIG_GUI
void syscall_allow_gui_class_probe(bool allowed)
{
    gui_class_probe_allowed = allowed;
}
#endif

void syscall_allow_yield(bool allowed)
{
    yield_allowed = allowed;
}

SyscallOrigins syscall_origins(void)
{
    return origins;
}

uint32_t syscall_dispatch_count(void)
{
    return dispatched;
}

void syscall_abi_violation(void)
{
    panic("a system DLL body removed a different number of argument bytes than registered");
}
