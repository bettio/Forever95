/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The process heap, held to what Windows 95 answered Q17HEAP and Q17BAD: its
 * handle and region, the sizes and spacing of small blocks, reuse and merging,
 * HEAP_ZERO_MEMORY, reallocation in place and by moving, a block larger than
 * the heap's reservation, every refusal and its last error, a header the
 * program wrote over, and two threads allocating at once (ADR-099).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    void *BaseAddress;
    void *AllocationBase;
    unsigned long AllocationProtect;
    unsigned long RegionSize;
    unsigned long State;
    unsigned long Protect;
    unsigned long Type;
} MEMORY_BASIC_INFORMATION;

__declspec(dllimport) void *__stdcall GetProcessHeap(void);
__declspec(dllimport) void *__stdcall HeapAlloc(void *hHeap, unsigned long dwFlags,
                                                unsigned long dwBytes);
__declspec(dllimport) void *__stdcall HeapReAlloc(void *hHeap, unsigned long dwFlags, void *lpMem,
                                                  unsigned long dwBytes);
__declspec(dllimport) int __stdcall HeapFree(void *hHeap, unsigned long dwFlags, void *lpMem);
__declspec(dllimport) unsigned long __stdcall HeapSize(void *hHeap, unsigned long dwFlags,
                                                       const void *lpMem);
__declspec(dllimport) unsigned long __stdcall VirtualQuery(const void *lpAddress,
                                                           MEMORY_BASIC_INFORMATION *lpBuffer,
                                                           unsigned long dwLength);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define HEAP_ZERO_MEMORY 0x00000008
#define HEAP_REALLOC_IN_PLACE_ONLY 0x00000010
#define MEM_COMMIT 0x00001000
#define PAGE_READWRITE 0x04
#define INFINITE 0xFFFFFFFFUL

#define ERROR_NOT_ENOUGH_MEMORY 8
#define ERROR_INVALID_PARAMETER 87
#define ERROR_LOCKED 212

#define YIELD 0xF005UL

#define SENTINEL 0xDEAD0017UL
#define BIG (2UL * 1024UL * 1024UL)
#define ROUNDS 300
#define THREAD_BLOCKS 8

static unsigned long checks;

static int stack_balanced = 1;

static unsigned long before_call;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *heap;

static unsigned long query_base(const void *address)
{
    MEMORY_BASIC_INFORMATION info;
    unsigned long length;

    app_fill(&info, 0, sizeof(info));
    CALL(length = VirtualQuery(address, &info, sizeof(info)));

    return length == sizeof(info) ? (unsigned long) info.AllocationBase : 0;
}

static int check_handle(void)
{
    MEMORY_BASIC_INFORMATION info;
    void *again;
    unsigned long length;

    CALL(heap = GetProcessHeap());
    CALL(again = GetProcessHeap());
    CALL(length = VirtualQuery(heap, &info, sizeof(info)));

    return heap != 0 && again == heap && ((unsigned long) heap & 0xFFFFUL) == 0 &&
           length == sizeof(info) && info.AllocationBase == heap && info.State == MEM_COMMIT &&
           info.Protect == PAGE_READWRITE;
}

/* Q17HEAP's first blocks: 4-byte headers, bodies of whole words, at least 12. */
static int check_sizes(void)
{
    static const unsigned long sizes[] = {1, 7, 8, 16, 100, 0};
    static const unsigned long expected[] = {12, 12, 12, 16, 100, 12};
    void *blocks[6];
    int ok = 1;
    unsigned long i;

    for (i = 0; i < 6; i++) {
        unsigned long size;

        CALL(blocks[i] = HeapAlloc(heap, 0, sizes[i]));
        CALL(size = HeapSize(heap, 0, blocks[i]));
        ok = ok && blocks[i] != 0 && ((unsigned long) blocks[i] & 3UL) == 0 && size == expected[i];
        if (i > 0) {
            ok = ok && (unsigned long) blocks[i] - (unsigned long) blocks[i - 1] ==
                           expected[i - 1] + 4UL;
        }
    }
    for (i = 0; i < 6; i++) {
        int freed;

        CALL(freed = HeapFree(heap, 0, blocks[i]));
        ok = ok && freed;
    }

    return ok;
}

static int check_reuse(void)
{
    unsigned char *a;
    unsigned char *b;
    unsigned char *c;
    unsigned char *again;
    unsigned char *merged;
    int ok;

    CALL(a = (unsigned char *) HeapAlloc(heap, 0, 64));
    CALL(b = (unsigned char *) HeapAlloc(heap, 0, 64));
    CALL(c = (unsigned char *) HeapAlloc(heap, 0, 64));
    CALL(HeapFree(heap, 0, b));
    CALL(again = (unsigned char *) HeapAlloc(heap, 0, 64));
    ok = again == b;
    CALL(HeapFree(heap, 0, again));
    CALL(HeapFree(heap, 0, a));
    CALL(merged = (unsigned char *) HeapAlloc(heap, 0, 128));
    ok = ok && merged == a;
    CALL(HeapFree(heap, 0, merged));
    CALL(HeapFree(heap, 0, c));

    return ok;
}

static int check_zero(void)
{
    unsigned char *block;
    unsigned char *zeroed;
    int ok;

    CALL(block = (unsigned char *) HeapAlloc(heap, 0, 200));
    if (block == 0) {
        return 0;
    }
    app_fill(block, 0xAB, 200);
    CALL(HeapFree(heap, 0, block));
    CALL(zeroed = (unsigned char *) HeapAlloc(heap, HEAP_ZERO_MEMORY, 200));
    ok = zeroed == block && app_all_bytes_are(zeroed, 0, 200);
    CALL(HeapFree(heap, 0, zeroed));

    return ok;
}

static int check_realloc(void)
{
    unsigned char *block;
    unsigned char *next;
    unsigned char *result;
    unsigned long error;
    unsigned long size;
    int ok;

    CALL(block = (unsigned char *) HeapAlloc(heap, 0, 100));
    CALL(next = (unsigned char *) HeapAlloc(heap, 0, 16));
    if (block == 0 || next == 0) {
        return 0;
    }
    app_fill(block, 0x5C, 100);

    CALL(SetLastError(SENTINEL));
    CALL(result = (unsigned char *) HeapReAlloc(heap, HEAP_REALLOC_IN_PLACE_ONLY, block, 200));
    CALL(error = GetLastError());
    ok = result == 0 && error == ERROR_LOCKED;

    CALL(SetLastError(SENTINEL));
    CALL(result = (unsigned char *) HeapReAlloc(heap, HEAP_ZERO_MEMORY, block, 200));
    CALL(error = GetLastError());
    ok = ok && result != 0 && result != block && error == SENTINEL &&
         app_all_bytes_are(result, 0x5C, 100) && app_all_bytes_are(result + 100, 0, 100);
    if (result == 0) {
        return 0;
    }
    block = result;

    CALL(result = (unsigned char *) HeapReAlloc(heap, 0, block, 40));
    CALL(size = HeapSize(heap, 0, block));
    ok = ok && result == block && size == 40;
    CALL(result = (unsigned char *) HeapReAlloc(heap, HEAP_REALLOC_IN_PLACE_ONLY, block, 180));
    ok = ok && result == block && app_all_bytes_are(block, 0x5C, 40);
    CALL(result = (unsigned char *) HeapReAlloc(heap, 0, block, 0));
    CALL(size = HeapSize(heap, 0, block));
    ok = ok && result == block && size == 12;

    CALL(HeapFree(heap, 0, block));
    CALL(HeapFree(heap, 0, next));

    return ok;
}

static int check_big(void)
{
    unsigned char *big;
    void *huge;
    unsigned long size;
    unsigned long error;
    int freed;
    int ok;

    CALL(big = (unsigned char *) HeapAlloc(heap, 0, BIG));
    if (big == 0) {
        return 0;
    }
    CALL(size = HeapSize(heap, 0, big));
    big[0] = 1;
    big[BIG - 1] = 2;
    ok = size == BIG && query_base(big) != (unsigned long) heap && big[BIG - 1] == 2;
    CALL(freed = HeapFree(heap, 0, big));

    CALL(SetLastError(SENTINEL));
    CALL(huge = HeapAlloc(heap, 0, 0x7FFFFFF0UL));
    CALL(error = GetLastError());

    return ok && freed && huge == 0 && error == ERROR_NOT_ENOUGH_MEMORY;
}

/*
 * Each wrong argument answers FALSE, 0 or NULL with ERROR_INVALID_PARAMETER.
 * Called from inside CALL, so it makes its own calls plainly.
 */
static int refused(int answer)
{
    unsigned long error = GetLastError();

    SetLastError(SENTINEL);

    return answer == 0 && error == ERROR_INVALID_PARAMETER;
}

static int check_refusals(void)
{
    unsigned long local[4];
    void *freed;
    void *block;
    int ok;

    CALL(freed = HeapAlloc(heap, 0, 32));
    CALL(block = HeapAlloc(heap, 0, 32));
    CALL(HeapFree(heap, 0, freed));

    CALL(SetLastError(SENTINEL));
    CALL(ok = refused(HeapFree(heap, 0, 0)));
    CALL(ok = ok & refused(HeapFree(heap, 0, &local[2])));
    CALL(ok = ok & refused(HeapFree(heap, 0, freed)));
    CALL(ok = ok & refused((int) HeapSize(heap, 0, &local[2])));
    CALL(ok = ok & refused((int) HeapSize(heap, 0, freed)));
    CALL(ok = ok & refused(HeapReAlloc(heap, 0, &local[2], 64) != 0));
    CALL(ok = ok & refused(HeapReAlloc(heap, 0, 0, 64) != 0));
    CALL(ok = ok & refused(HeapFree(0, 0, block)));
    CALL(ok = ok & refused(HeapAlloc(0, 0, 32) != 0));
    CALL(ok = ok & refused(HeapAlloc(local, 0, 32) != 0));
    CALL(ok = ok & HeapFree(heap, 0, block));

    return ok;
}

/* A header the program zeroes is refused, and stands again once put back. */
static int check_header(void)
{
    unsigned long *block;
    unsigned long saved;
    unsigned long size;
    int ok;

    CALL(block = (unsigned long *) HeapAlloc(heap, 0, 32));
    if (block == 0) {
        return 0;
    }
    saved = block[-1];
    block[-1] = 0;
    CALL(SetLastError(SENTINEL));
    CALL(ok = refused(HeapFree(heap, 0, block)));
    CALL(ok = ok & refused((int) HeapSize(heap, 0, block)));
    block[-1] = saved;
    CALL(size = HeapSize(heap, 0, block));
    CALL(ok = ok & HeapFree(heap, 0, block));

    return ok && size == 32;
}

/* Rounds each thread has finished, so each can see the other mid-way. */
static volatile unsigned long progress[2];

static void yield(void)
{
    unsigned long id = YIELD;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");
}

/*
 * Blocks filled with the owner's own byte, reallocated and checked while the
 * other thread does the same, the two taking turns every round: two heap
 * calls that overlapped would hand both threads one block, or lose a header.
 */
static int churn(unsigned char mark, unsigned long self)
{
    unsigned long other = 1 - self;
    int interleaved = 0;
    unsigned char *blocks[THREAD_BLOCKS];
    unsigned long sizes[THREAD_BLOCKS];
    unsigned long round;
    unsigned long i;
    int ok = 1;

    for (i = 0; i < THREAD_BLOCKS; i++) {
        blocks[i] = 0;
    }
    for (round = 0; round < ROUNDS; round++) {
        i = round % THREAD_BLOCKS;
        if (blocks[i] != 0) {
            ok = ok && app_all_bytes_are(blocks[i], mark, sizes[i]);
            if (round % 3 == 0) {
                unsigned char *grown;

                grown = (unsigned char *) HeapReAlloc(heap, 0, blocks[i], sizes[i] + 40);
                ok = ok && grown != 0 && app_all_bytes_are(grown, mark, sizes[i]);
                if (grown != 0) {
                    blocks[i] = grown;
                    sizes[i] += 40;
                    app_fill(blocks[i], mark, sizes[i]);
                }
                progress[self] = round + 1;
                yield();
                continue;
            }
            ok = ok && HeapFree(heap, 0, blocks[i]);
        }
        sizes[i] = 8 + (round * 13) % 300;
        blocks[i] = (unsigned char *) HeapAlloc(heap, 0, sizes[i]);
        ok = ok && blocks[i] != 0;
        if (blocks[i] != 0) {
            app_fill(blocks[i], mark, sizes[i]);
        }
        progress[self] = round + 1;
        yield();
        interleaved = interleaved || (progress[other] > 0 && progress[other] < ROUNDS);
    }
    for (i = 0; i < THREAD_BLOCKS; i++) {
        if (blocks[i] != 0) {
            ok = ok && app_all_bytes_are(blocks[i], mark, sizes[i]) && HeapFree(heap, 0, blocks[i]);
        }
    }
    progress[self] = ROUNDS;

    return ok && interleaved;
}

static unsigned long __stdcall worker(void *parameter)
{
    (void) parameter;

    return churn(0x77, 1) ? 1 : 0;
}

static int check_threads(void)
{
    void *thread;
    unsigned long code = 0;
    int mine;

    CALL(thread = CreateThread(0, 0, worker, 0, 0, 0));
    if (thread == 0) {
        return 0;
    }
    mine = churn(0x33, 0);
    CALL(WaitForSingleObject(thread, INFINITE));
    CALL(GetExitCodeThread(thread, &code));
    CALL(CloseHandle(thread));

    return mine && code == 1;
}

void mainCRTStartup(void)
{
    if (check_handle()) {
        checks |= APP_HEAP_HANDLE;
    }
    if (check_sizes()) {
        checks |= APP_HEAP_SIZES;
    }
    if (check_reuse()) {
        checks |= APP_HEAP_REUSE;
    }
    if (check_zero()) {
        checks |= APP_HEAP_ZERO;
    }
    if (check_realloc()) {
        checks |= APP_HEAP_REALLOC;
    }
    if (check_big()) {
        checks |= APP_HEAP_BIG;
    }
    if (check_refusals()) {
        checks |= APP_HEAP_REFUSALS;
    }
    if (check_header()) {
        checks |= APP_HEAP_HEADER;
    }
    if (check_threads()) {
        checks |= APP_HEAP_THREADS;
    }
    if (stack_balanced) {
        checks |= APP_HEAP_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
