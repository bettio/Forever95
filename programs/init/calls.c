/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * Init's private calls (ADR-174, ADR-183, ADR-184). Each takes its arguments
 * in ECX and EDX and answers in EAX; the kernel refuses them from any other
 * process.
 */

#include "init.h"

#define SYSCALL_INIT_LOG_READ 0xF00FUL
#define SYSCALL_INIT_LOG_WRITE 0xF010UL
#define SYSCALL_INIT_END_OTHERS 0xF011UL
#define SYSCALL_INIT_MOUNT 0xF012UL
#define SYSCALL_INIT_UNMOUNT 0xF013UL
#define SYSCALL_INIT_WAIT_END 0xF014UL
#define SYSCALL_INIT_RESTART 0xF015UL
#define SYSCALL_INIT_REGISTRY_SNAPSHOT 0xF016UL
#define SYSCALL_INIT_REGISTRY_WAIT 0xF017UL
#define SYSCALL_INIT_SESSION_END 0xF018UL

static unsigned long call(unsigned long id, unsigned long first, unsigned long second)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(first), "+d"(second) : : "memory");

    return id;
}

/* A call whose answer comes in EDX too. */
static unsigned long call_both(unsigned long id, unsigned long first, unsigned long second,
                               unsigned long *second_out)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(first), "+d"(second) : : "memory");
    *second_out = second;

    return id;
}

DWORD init_registry_snapshot(void *buffer, DWORD size, DWORD *generation_out)
{
    return call_both(SYSCALL_INIT_REGISTRY_SNAPSHOT, (unsigned long) buffer, size, generation_out);
}

DWORD init_registry_wait(DWORD saved)
{
    return call(SYSCALL_INIT_REGISTRY_WAIT, saved, 0);
}

DWORD init_log_read(char *buffer, DWORD size)
{
    return call(SYSCALL_INIT_LOG_READ, (unsigned long) buffer, size);
}

void init_log_write(const char *text, DWORD length)
{
    call(SYSCALL_INIT_LOG_WRITE, (unsigned long) text, length);
}

void init_log_write_text(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    init_log_write(text, length);
}

void init_end_others(void)
{
    call(SYSCALL_INIT_END_OTHERS, 0, 0);
}

DWORD init_session_end(void)
{
    return call(SYSCALL_INIT_SESSION_END, 0, 0);
}

DWORD init_mount(char letter)
{
    return call(SYSCALL_INIT_MOUNT, (unsigned char) letter, 0);
}

DWORD init_unmount(char letter)
{
    return call(SYSCALL_INIT_UNMOUNT, (unsigned char) letter, 0);
}

DWORD init_wait_end(char *name, DWORD size)
{
    return call(SYSCALL_INIT_WAIT_END, (unsigned long) name, size);
}

DWORD init_restart(const char *name)
{
    DWORD length = 0;

    while (name[length] != '\0') {
        length++;
    }

    return call(SYSCALL_INIT_RESTART, (unsigned long) name, length);
}
