/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* The signals' contexts and the memory calls are not in standard C. */
#define _GNU_SOURCE

#include "native.h"

#include <stddef.h>

#if defined(__x86_64__) && defined(__linux__)

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <asm/ldt.h>
#include <asm/prctl.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <ucontext.h>

#define CODE_64 0x33U
#define STACK_64 0x2BU
#define FLAGS_OWN 0x202U
#define PAGE_FAULT 14U
#define LDT_WRITE 0x11
#define SIGNAL_STACK_SIZE 0x10000U
/* Of this process's own running time, which a busy machine does not eat up. */
#define TICK_MICROSECONDS 20000
#define TICKS_MOST 3

/* What the launch loads, and the stack it left; its assembly knows each place. */
typedef struct
{
    /* Where IRETQ finds RIP, CS, RFLAGS, RSP and SS: in low memory (NATIVE_ESP_HIGH). */
    uint64_t *frame;
    uint64_t stack;
    uint32_t edi;
    uint32_t esi;
    uint32_t ebp;
    uint32_t ebx;
    uint32_t edx;
    uint32_t ecx;
    uint32_t eax;
    uint16_t ds;
    uint16_t es;
    uint16_t fs;
    uint16_t gs;
} NativeLaunch;

_Static_assert(offsetof(NativeLaunch, stack) == 8 && offsetof(NativeLaunch, edi) == 16 &&
                   offsetof(NativeLaunch, eax) == 40 && offsetof(NativeLaunch, ds) == 44 &&
                   offsetof(NativeLaunch, gs) == 50,
               "native_launch reads these places");

NativeLaunch native_launched;
void native_launch(void);
void native_back(void);

/* clang-format off */
__asm__(
    ".text\n"
    ".globl native_launch\n"
    "native_launch:\n"
    "    push %rbx\n"
    "    push %rbp\n"
    "    push %r12\n"
    "    push %r13\n"
    "    push %r14\n"
    "    push %r15\n"
    "    mov %rsp, native_launched+8(%rip)\n"
    "    mov native_launched(%rip), %rsp\n"
    "    mov native_launched+44(%rip), %ds\n"
    "    mov native_launched+46(%rip), %es\n"
    "    mov native_launched+48(%rip), %fs\n"
    "    mov native_launched+50(%rip), %gs\n"
    "    mov native_launched+16(%rip), %edi\n"
    "    mov native_launched+20(%rip), %esi\n"
    "    mov native_launched+24(%rip), %ebp\n"
    "    mov native_launched+28(%rip), %ebx\n"
    "    mov native_launched+32(%rip), %edx\n"
    "    mov native_launched+36(%rip), %ecx\n"
    "    mov native_launched+40(%rip), %eax\n"
    "    iretq\n"
    /* Where the fault's handler goes on, as if native_launch had returned. */
    ".globl native_back\n"
    "native_back:\n"
    "    mov native_launched+8(%rip), %rsp\n"
    /* Linux leaves the guest's NT flag as it was, and the next IRETQ would fault for it. */
    "    pushq $0x202\n"
    "    popfq\n"
    "    pop %r15\n"
    "    pop %r14\n"
    "    pop %r13\n"
    "    pop %r12\n"
    "    pop %rbp\n"
    "    pop %rbx\n"
    "    fninit\n"
    "    ret\n");
/* clang-format on */

static uint8_t *guest;
static uint64_t *frame_page;
static uint8_t *signal_stack;
/* This code's thread block, which a guest's FS takes the place of. */
static unsigned long thread_base;
static GuestRegs *run_regs;
static CpuEvent *run_event;
static volatile sig_atomic_t ticks;

static const int faults[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP};
#define FAULTS_LEN (sizeof(faults) / sizeof(faults[0]))

/*
 * Out of guest code and back to native_run(). Nothing may be called before the
 * thread block is there again: it is what FS reaches in our own code.
 */
__attribute__((no_stack_protector)) static void leave(ucontext_t *context, uint32_t vector)
{
    greg_t *registers = context->uc_mcontext.gregs;
    uint64_t selectors = (uint64_t) registers[REG_CSGSFS];
    GuestRegs *regs = run_regs;
    long result;

    /* The signal's frame has CS and SS alone: the others are still as the guest had them. */
    __asm__ volatile("mov %%ds, %0" : "=r"(regs->ds));
    __asm__ volatile("mov %%es, %0" : "=r"(regs->es));
    __asm__ volatile("mov %%fs, %0" : "=r"(regs->fs));
    __asm__ volatile("mov %%gs, %0" : "=r"(regs->gs));
    __asm__ volatile("syscall"
                     : "=a"(result)
                     : "a"((long) SYS_arch_prctl), "D"((long) ARCH_SET_FS), "S"(thread_base)
                     : "rcx", "r11", "memory");
    (void) result;
    regs->eax = (uint32_t) registers[REG_RAX];
    regs->ebx = (uint32_t) registers[REG_RBX];
    regs->ecx = (uint32_t) registers[REG_RCX];
    regs->edx = (uint32_t) registers[REG_RDX];
    regs->esi = (uint32_t) registers[REG_RSI];
    regs->edi = (uint32_t) registers[REG_RDI];
    regs->ebp = (uint32_t) registers[REG_RBP];
    regs->esp = (uint32_t) registers[REG_RSP];
    regs->eip = (uint32_t) registers[REG_RIP];
    regs->eflags = (uint32_t) registers[REG_EFL];
    regs->cs = (uint16_t) selectors;
    regs->ss = (uint16_t) (selectors >> 48);
    run_event->vector = vector;
    run_event->error = vector != NATIVE_ENDLESS ? (uint32_t) registers[REG_ERR] : 0;
    run_event->address = vector == PAGE_FAULT ? (uint32_t) registers[REG_CR2] : 0;

    registers[REG_RIP] = (greg_t) (uintptr_t) native_back;
    registers[REG_RSP] = (greg_t) native_launched.stack;
    registers[REG_EFL] = FLAGS_OWN;
    registers[REG_CSGSFS] = (greg_t) (((uint64_t) STACK_64 << 48) | CODE_64);
}

/* A guest that loads Linux's own 64-bit code segment is still one: it is below 4 GB, and we are
 * not. */
__attribute__((no_stack_protector)) static bool in_guest(const ucontext_t *context)
{
    const greg_t *registers = context->uc_mcontext.gregs;

    return (uint16_t) registers[REG_CSGSFS] != CODE_64 ||
           (uint64_t) registers[REG_RIP] <= 0xFFFFFFFFU;
}

__attribute__((no_stack_protector)) static void on_fault(int number, siginfo_t *info, void *context)
{
    (void) info;
    if (!in_guest(context)) {
        /* A fault of our own: again, without this handler. */
        signal(number, SIG_DFL);
        return;
    }
    leave(context, (uint32_t) ((ucontext_t *) context)->uc_mcontext.gregs[REG_TRAPNO]);
}

__attribute__((no_stack_protector)) static void on_tick(int number, siginfo_t *info, void *context)
{
    (void) number;
    (void) info;
    if (in_guest(context) && ++ticks > TICKS_MOST) {
        leave(context, NATIVE_ENDLESS);
    }
}

bool native_segment(uint32_t index, CpuDescriptor descriptor)
{
    struct user_desc wanted = {0};

    wanted.entry_number = index;
    wanted.base_addr = (descriptor.low >> 16) | ((descriptor.high & 0xFFU) << 16) |
                       (descriptor.high & 0xFF000000U);
    wanted.limit = (descriptor.low & 0xFFFFU) | (descriptor.high & 0x000F0000U);
    wanted.seg_32bit = descriptor.high >> 22 & 1U;
    wanted.contents = descriptor.high >> 10 & 3U;
    wanted.read_exec_only = (descriptor.high >> 9 & 1U) ^ 1U;
    wanted.limit_in_pages = descriptor.high >> 23 & 1U;
    wanted.seg_not_present = (descriptor.high >> 15 & 1U) ^ 1U;
    wanted.useable = descriptor.high >> 20 & 1U;

    return syscall(SYS_modify_ldt, LDT_WRITE, &wanted, sizeof(wanted)) == 0;
}

void native_page(uint32_t linear, bool readable, bool writable)
{
    int access = readable ? PROT_READ | (writable ? PROT_WRITE : 0) : PROT_NONE;

    if (mprotect(&guest[linear - NATIVE_BASE], NATIVE_PAGE, access) != 0) {
        perror("mprotect");
        abort();
    }
}

void native_run(GuestRegs *regs, CpuEvent *event)
{
    uint64_t *frame = frame_page;

    run_regs = regs;
    run_event = event;
    ticks = 0;
    native_launched.frame = frame;
    native_launched.edi = regs->edi;
    native_launched.esi = regs->esi;
    native_launched.ebp = regs->ebp;
    native_launched.ebx = regs->ebx;
    native_launched.edx = regs->edx;
    native_launched.ecx = regs->ecx;
    native_launched.eax = regs->eax;
    native_launched.ds = regs->ds;
    native_launched.es = regs->es;
    native_launched.fs = regs->fs;
    native_launched.gs = regs->gs;
    frame[0] = regs->eip;
    frame[1] = regs->cs;
    frame[2] = regs->eflags | FLAGS_OWN;
    frame[3] = regs->esp;
    frame[4] = regs->ss;
    native_launch();
}

/* MOV AX, 1234h and HLT in a 16-bit segment, in a child, which alone ends if this machine cannot.
 */
static bool runs_16_bit_code(void)
{
    CpuDescriptor code = {(NATIVE_BASE << 16) | 0xFFFFU, 0x0010FB00U | (NATIVE_BASE & 0xFF000000U)};
    CpuDescriptor data = {code.low, 0x0010F300U | (NATIVE_BASE & 0xFF000000U)};
    int status = 0;
    pid_t child;

    if (!native_segment(1, code) || !native_segment(2, data)) {
        return false;
    }
    fflush(NULL);
    child = fork();
    if (child == 0) {
        GuestRegs regs = {.esp = NATIVE_ESP_HIGH | 0x100U, .cs = 0x0F, .ss = 0x17, .ds = 0x17};
        CpuEvent event;

        memcpy(guest, "\xB8\x34\x12\xF4", 4);
        native_run(&regs, &event);
        _exit(regs.eax == 0x1234U && event.vector == 13 && regs.eip == 3 ? 0 : 1);
    }

    return child > 0 && waitpid(child, &status, 0) == child && WIFEXITED(status) &&
           WEXITSTATUS(status) == 0;
}

uint8_t *native_start(void)
{
    struct itimerval every = {{0, TICK_MICROSECONDS}, {0, TICK_MICROSECONDS}};
    struct sigaction action = {0};
    stack_t stack = {0};

    guest = mmap((void *) (uintptr_t) NATIVE_BASE, NATIVE_SIZE, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    frame_page =
        mmap((void *) (uintptr_t) (NATIVE_ESP_HIGH | 0x8000U), NATIVE_PAGE, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    signal_stack = malloc(SIGNAL_STACK_SIZE);
    if (guest == MAP_FAILED || frame_page == MAP_FAILED || signal_stack == NULL ||
        mprotect(guest, NATIVE_CODE_SIZE, PROT_READ | PROT_WRITE | PROT_EXEC) != 0 ||
        syscall(SYS_arch_prctl, ARCH_GET_FS, &thread_base) != 0) {
        return NULL;
    }
    stack.ss_sp = signal_stack;
    stack.ss_size = SIGNAL_STACK_SIZE;
    sigaltstack(&stack, NULL);
    action.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigfillset(&action.sa_mask);
    action.sa_sigaction = on_fault;
    for (size_t at = 0; at < FAULTS_LEN; at++) {
        sigaction(faults[at], &action, NULL);
    }
    action.sa_flags |= SA_RESTART;
    action.sa_sigaction = on_tick;
    sigaction(SIGVTALRM, &action, NULL);
    if (!runs_16_bit_code()) {
        native_end();
        return NULL;
    }
    setitimer(ITIMER_VIRTUAL, &every, NULL);

    return guest;
}

void native_end(void)
{
    struct itimerval none = {{0, 0}, {0, 0}};
    stack_t off = {.ss_flags = SS_DISABLE};

    setitimer(ITIMER_VIRTUAL, &none, NULL);
    signal(SIGVTALRM, SIG_IGN);
    for (size_t at = 0; at < FAULTS_LEN; at++) {
        signal(faults[at], SIG_DFL);
    }
    sigaltstack(&off, NULL);
    free(signal_stack);
    munmap(guest, NATIVE_SIZE);
    munmap(frame_page, NATIVE_PAGE);
}

#else

uint8_t *native_start(void)
{
    return NULL;
}

void native_end(void)
{
}

bool native_segment(uint32_t index, CpuDescriptor descriptor)
{
    (void) index;
    (void) descriptor;

    return false;
}

void native_page(uint32_t linear, bool readable, bool writable)
{
    (void) linear;
    (void) readable;
    (void) writable;
}

void native_run(GuestRegs *regs, CpuEvent *event)
{
    (void) regs;
    *event = (CpuEvent) {NATIVE_ENDLESS, 0, 0};
}

#endif
