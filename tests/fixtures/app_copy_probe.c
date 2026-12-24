/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG20 copy lifetime program. The private copy probe copies a source in,
 * calls back into the program, yields, and copies what it holds out to a
 * destination. Between the copy in and the copy out, the program does its
 * worst:
 * - the callback of the first round scribbles over the source and releases
 *   its pages;
 * - in the second round a worker thread scribbles over the source while the
 *   kernel yields to it, and the kernel yields until the worker says so;
 * - the callback of the third round decommits the destination, which the
 *   copy out must then refuse rather than write or fault on.
 * A kernel that read the source through the program's pointer after the
 * callback or the yield would copy out the scribbles, or fault.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) int __stdcall VirtualFree(void *lpAddress, unsigned long dwSize,
                                                unsigned long dwFreeType);

#define INFINITE 0xFFFFFFFFUL
#define YIELD 0xF005UL
#define COPY_PROBE 0xF009UL

#define MEM_COMMIT 0x00001000UL
#define MEM_RESERVE 0x00002000UL
#define MEM_DECOMMIT 0x00004000UL
#define MEM_RELEASE 0x00008000UL
#define PAGE_READWRITE 0x04UL
#define PAGE_SIZE 0x1000UL

#define PROBE_SIZE 32UL

/* The probe's answer: it copied out; its word was set before that. */
#define COPIED 1UL
#define TOLD 2UL

/* The kernel's CopyProbeRequest. */
typedef struct
{
    unsigned char *source;
    unsigned long size;
    unsigned char *destination;
    unsigned long(__stdcall *callback)(unsigned char *source);
    volatile unsigned long *told;
} CopyProbeRequest;

static unsigned char source_second[PROBE_SIZE];
static unsigned char destination[PROBE_SIZE];
static volatile unsigned long callback_ran;
static volatile unsigned long worker_armed;
static volatile unsigned long worker_scribbled;
static volatile unsigned long worker_stop;
static unsigned char *third_page;

static void yield(void)
{
    unsigned long id = YIELD;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");
}

static unsigned long copy_probe(CopyProbeRequest *request)
{
    unsigned long result = COPY_PROBE;

    __asm__ __volatile__("int $0x30" : "+a"(result), "+c"(request) : : "edx", "memory", "cc");

    return result;
}

static void fill(unsigned char *bytes, unsigned char first)
{
    unsigned long i;

    for (i = 0; i < PROBE_SIZE; i++) {
        bytes[i] = (unsigned char) (first + i);
    }
}

static int holds(const unsigned char *bytes, unsigned char first)
{
    unsigned long i;

    for (i = 0; i < PROBE_SIZE; i++) {
        if (bytes[i] != (unsigned char) (first + i)) {
            return 0;
        }
    }

    return 1;
}

static unsigned long __stdcall scribble_and_release(unsigned char *source)
{
    fill(source, 0xE0);
    VirtualFree(source, 0, MEM_RELEASE);
    callback_ran = 1;

    return 0;
}

/* Runs once the kernel has its copy, so the worker cannot scribble too early. */
static unsigned long __stdcall arm_worker(unsigned char *source)
{
    (void) source;
    worker_armed = 1;

    return 0;
}

static unsigned long __stdcall decommit_destination(unsigned char *source)
{
    (void) source;
    VirtualFree(third_page, PAGE_SIZE, MEM_DECOMMIT);
    callback_ran = 1;

    return 0;
}

static unsigned long __stdcall worker(void *argument)
{
    (void) argument;

    while (!worker_stop) {
        if (worker_armed && !worker_scribbled) {
            fill(source_second, 0xE0);
            /* The compiler may not say that it is done before it is. */
            __asm__ __volatile__("" : : : "memory");
            worker_scribbled = 1;
        }
        yield();
    }

    return 0;
}

static unsigned long callback_round(void)
{
    CopyProbeRequest request;
    unsigned char *source = VirtualAlloc(0, PAGE_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);

    if (source == 0) {
        return 0;
    }

    fill(source, 0x10);
    request.source = source;
    request.size = PROBE_SIZE;
    request.destination = destination;
    request.callback = scribble_and_release;
    request.told = 0;
    callback_ran = 0;

    if (copy_probe(&request) == COPIED && callback_ran && holds(destination, 0x10)) {
        return APP_COPY_CALLBACK;
    }

    return 0;
}

static unsigned long block_round(void)
{
    CopyProbeRequest request;
    unsigned long answer;
    unsigned long bits = 0;
    void *thread = CreateThread(0, 0, worker, 0, 0, 0);

    if (thread == 0) {
        return 0;
    }

    fill(source_second, 0x40);
    request.source = source_second;
    request.size = PROBE_SIZE;
    request.destination = destination;
    request.callback = arm_worker;
    request.told = &worker_scribbled;

    answer = copy_probe(&request);
    if ((answer & TOLD) && holds(source_second, 0xE0)) {
        bits |= APP_COPY_SCRIBBLED;
    }
    if ((answer & COPIED) && holds(destination, 0x40)) {
        bits |= APP_COPY_BLOCK;
    }

    worker_stop = 1;
    WaitForSingleObject(thread, INFINITE);

    return bits;
}

static unsigned long revalidate_round(void)
{
    CopyProbeRequest request;

    third_page = VirtualAlloc(0, PAGE_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (third_page == 0) {
        return 0;
    }

    fill(source_second, 0x70);
    request.source = source_second;
    request.size = PROBE_SIZE;
    request.destination = third_page;
    request.callback = decommit_destination;
    request.told = 0;
    callback_ran = 0;

    if (copy_probe(&request) == 0 && callback_ran) {
        return APP_COPY_REVALIDATED;
    }

    return 0;
}

static unsigned long refusal_round(void)
{
    CopyProbeRequest request;

    request.source = 0;
    request.size = PROBE_SIZE;
    request.destination = destination;
    request.callback = 0;
    request.told = 0;

    return copy_probe(&request) == 0 ? APP_COPY_REFUSED : 0;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;

    bits |= callback_round();
    bits |= block_round();
    bits |= revalidate_round();
    bits |= refusal_round();

    ExitProcess(APP_CHECKS_STATUS(bits));
}
