/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ADR-358: a mapping's pages as the video memory of a DOS program. The code
 * at 0700:0000 reads a byte at A000:SI into AL, writes BL at A000:DI and
 * halts. It is run with the 64 KB at A0000h the mapping's first, then its
 * second, its last pages with nothing past them, not there at all, and the
 * low megabyte's own again. Then the mapping has neither handle nor view
 * left, and still is what the program sees; the process ends so. Each check
 * is a bit of the exit code (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall CreateFileMappingA(void *hFile, void *lpAttributes,
                                                         unsigned long flProtect,
                                                         unsigned long dwMaximumSizeHigh,
                                                         unsigned long dwMaximumSizeLow,
                                                         const char *lpName);
__declspec(dllimport) void *__stdcall MapViewOfFile(void *hFileMappingObject,
                                                    unsigned long dwDesiredAccess,
                                                    unsigned long dwFileOffsetHigh,
                                                    unsigned long dwFileOffsetLow,
                                                    unsigned long dwNumberOfBytesToMap);
__declspec(dllimport) int __stdcall UnmapViewOfFile(const void *lpBaseAddress);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall GetCurrentProcess(void);

#define SYSCALL_LOW_MEGABYTE 0xF02AUL
#define SYSCALL_VM86_RUN 0xF02BUL
#define SYSCALL_VIDEO_WINDOW 0xF034UL
#define WINDOW_CLOSED ((void *) 0)
#define WINDOW_OWN ((void *) 0xFFFFFFFFUL)
#define EVENT_HALT 3UL
#define EVENT_FAULT 4UL
#define PAGE_FAULT 14UL
#define FAULT_WRITING 2UL
#define PAGE_READONLY 0x02UL
#define PAGE_READWRITE 0x04UL
#define FILE_MAP_WRITE 0x0002UL
#define NO_FILE ((void *) 0xFFFFFFFFUL)

#define CODE_SEGMENT 0x0700U
#define CODE_LINEAR 0x7000UL
#define VIDEO_LINEAR 0xA0000UL
#define PAGE_SIZE 0x1000UL
/* Two windows of 64 KB, and two pages: from the last on, 64 KB reach into the next mapping's. */
#define MEMORY_SIZE 0x22000UL
#define LAST_PAGE 0x21000UL
#define AT_READ 5UL
#define AT_WRITE 8UL
#define PAST_HALT 12UL

typedef struct
{
    unsigned long eax, ebx, ecx, edx, esi, edi, ebp, esp, eip, eflags;
    unsigned short cs, ss, ds, es, fs, gs;
    unsigned long vector;
    unsigned long error;
    unsigned long address;
} Block;

/* mov ax, 0A000h; mov es, ax; mov al, es:[si]; mov es:[di], bl; hlt */
static const unsigned char program[] = {0xB8, 0x00, 0xA0, 0x8E, 0xC0, 0x26,
                                        0x8A, 0x04, 0x26, 0x88, 0x1D, 0xF4};

static unsigned long call(unsigned long id, void *first, unsigned long second)
{
    unsigned long answer = id;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(first), "+d"(second) : : "memory", "cc");

    return answer;
}

/* The program run once: AL from A000:@p from, @p value to A000:@p to. */
static unsigned long run(Block *block, unsigned long from, unsigned long to, unsigned long value)
{
    app_fill(block, 0, sizeof(*block));
    block->cs = CODE_SEGMENT;
    block->ds = CODE_SEGMENT;
    block->ss = CODE_SEGMENT;
    block->esp = 0x0F00UL;
    block->esi = from;
    block->edi = to;
    block->ebx = value;

    return call(SYSCALL_VM86_RUN, block, 0);
}

static int sees(unsigned long from, unsigned long expected, unsigned long to, unsigned long value)
{
    Block block;

    return run(&block, from, to, value) == EVENT_HALT && block.eip == PAST_HALT &&
           (block.eax & 0xFFUL) == expected;
}

static int faults(unsigned long from, unsigned long to, unsigned long eip, unsigned long at,
                  unsigned long error_bit)
{
    Block block;

    return run(&block, from, to, 0x99) == EVENT_FAULT && block.vector == PAGE_FAULT &&
           block.eip == eip && block.address == VIDEO_LINEAR + at &&
           (block.error & FAULT_WRITING) == error_bit;
}

static int refuses(void *mapping, unsigned long offset)
{
    return call(SYSCALL_VIDEO_WINDOW, mapping, offset) == 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    volatile unsigned char *low = (volatile unsigned char *) CODE_LINEAR;
    void *mapping = CreateFileMappingA(NO_FILE, 0, PAGE_READWRITE, 0, MEMORY_SIZE, 0);
    void *read_only = CreateFileMappingA(NO_FILE, 0, PAGE_READONLY, 0, MEMORY_SIZE, 0);
    volatile unsigned char *view = MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);

    if (view == 0 || read_only == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    if (refuses(mapping, 0) && refuses(WINDOW_CLOSED, 0) && refuses(WINDOW_OWN, 0) &&
        call(SYSCALL_LOW_MEGABYTE, 0, 0) == 0) {
        checks |= APP_V86V_NONE;
    }
    for (unsigned long at = 0; at < sizeof(program); at++) {
        low[at] = program[at];
    }

    /* The program first writes in its own pages, which nothing below may change. */
    int own = sees(0x0000, 0, 0x0000, 0x11) && sees(0x0000, 0x11, 0xFFFF, 0x12);

    view[0x00000] = 0x21;
    view[0x0FFFF] = 0x22;
    view[0x10000] = 0x23;
    view[0x1FFFF] = 0x24;
    view[LAST_PAGE] = 0x25;
    if (call(SYSCALL_VIDEO_WINDOW, mapping, 0) == 1 && sees(0x0000, 0x21, 0x1234, 0x31) &&
        sees(0xFFFF, 0x22, 0xF000, 0x32) && view[0x01234] == 0x31 && view[0x0F000] == 0x32) {
        checks |= APP_V86V_SHOWN;
    }
    if (call(SYSCALL_VIDEO_WINDOW, mapping, 0x10000) == 1 && sees(0x0000, 0x23, 0x1234, 0x33) &&
        sees(0xFFFF, 0x24, 0x0000, 0x34) && view[0x11234] == 0x33 && view[0x01234] == 0x31 &&
        view[0x10000] == 0x34 && view[0x00000] == 0x21) {
        checks |= APP_V86V_MOVED;
    }

    /* Any page may be the first. From the last on, nothing is behind it, nor another mapping's. */
    if (call(SYSCALL_VIDEO_WINDOW, mapping, 0x11000) == 1 && sees(0x0234, 0x33, 0xF000, 0x35) &&
        view[0x20000] == 0x35 && call(SYSCALL_VIDEO_WINDOW, mapping, LAST_PAGE) == 1 &&
        sees(0x0000, 0x25, 0x0FFF, 0x36) && view[LAST_PAGE + 0xFFF] == 0x36 &&
        faults(0x1000, 0x0000, AT_READ, 0x1000, 0) &&
        faults(0x0000, 0xF000, AT_WRITE, 0xF000, FAULT_WRITING)) {
        checks |= APP_V86V_END;
    }
    if (call(SYSCALL_VIDEO_WINDOW, WINDOW_CLOSED, 0) == 1 &&
        faults(0x0000, 0x0000, AT_READ, 0x0000, 0) && faults(0xFFFF, 0, AT_READ, 0xFFFF, 0) &&
        view[0x00000] == 0x21) {
        checks |= APP_V86V_CLOSED;
    }
    if (own && call(SYSCALL_VIDEO_WINDOW, WINDOW_OWN, 0) == 1 && sees(0x0000, 0x11, 0x1234, 0x41) &&
        sees(0xFFFF, 0x12, 0x0000, 0x11) && view[0x01234] == 0x31) {
        checks |= APP_V86V_OWN;
    }

    /* Refused, and what shows stays: the program's own pages. */
    if (refuses(mapping, 0x0800) && refuses(mapping, MEMORY_SIZE) && refuses(read_only, 0) &&
        refuses(GetCurrentProcess(), 0) && refuses((void *) 0x7FF0UL, 0) &&
        sees(0x1234, 0x41, 0x1234, 0x41)) {
        checks |= APP_V86V_REFUSED;
    }
    CloseHandle(read_only);

    /* Pages given back would be the next mapping's, which come zeroed. */
    int shown = call(SYSCALL_VIDEO_WINDOW, mapping, 0) == 1 && UnmapViewOfFile((void *) view) &&
                CloseHandle(mapping);
    void *next = CreateFileMappingA(NO_FILE, 0, PAGE_READWRITE, 0, MEMORY_SIZE, 0);

    if (shown && next != 0 && sees(0x1234, 0x31, 0x1234, 0x51) && sees(0x1234, 0x51, 0, 0x52)) {
        checks |= APP_V86V_HELD;
    }
    CloseHandle(next);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
