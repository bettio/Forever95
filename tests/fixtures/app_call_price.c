/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a program pays where an engine runs its code (ADR-960), in instructions
 * of the PC's: for one instruction of its own, for a small call of the kernel,
 * and for going to a page that the engine does not remember. On a guest's own
 * time (GUEST_TIME) each instruction takes a nanosecond, so the performance
 * counter counts them, and nothing else that the host does is in it.
 *
 * The command line gives the most that each may be, in this order. A line says
 * what each is, and a bit of the exit code that it is no more. A call that
 * takes too little is wrong as well: it never came to the kernel.
 */

typedef struct
{
    unsigned long low;
    unsigned long high;
} Large;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int exit_code);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long which);
__declspec(dllimport) unsigned long __stdcall GetVersion(void);
__declspec(dllimport) int __stdcall QueryPerformanceCounter(Large *count);
__declspec(dllimport) int __stdcall QueryPerformanceFrequency(Large *frequency);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *address, unsigned long size,
                                                   unsigned long type, unsigned long protection);
__declspec(dllimport) int __stdcall WriteFile(void *file, const void *from, unsigned long size,
                                              unsigned long *written, void *overlapped);

#define PRICES 3U
#define STANDARD_OUTPUT ((unsigned long) -11)
#define MEM_COMMIT 0x1000UL
#define PAGE_READWRITE 4UL

#define LOOPS 200000UL
#define LOOP_INSTRUCTIONS 5UL
#define CALLS 10000UL
#define CALL_LEAST 500UL

/* Pages so far apart take each other's place in an engine's table of 512, or do not. */
#define PAGE_SHIFT 12
#define PAGES_APART 512UL
#define PAGES_BESIDE 256UL
#define PAGES 64UL
#define ROUNDS 100UL

static unsigned long nanoseconds_to_count;
static volatile unsigned long kept;
static char line[64];
static unsigned long line_length;

static unsigned long now(void)
{
    Large count;

    QueryPerformanceCounter(&count);

    return count.low;
}

/* What each of @p times took of the counts since @p began. */
static unsigned long each(unsigned long began, unsigned long times)
{
    unsigned long counts = now() - began;

    /* A count is 838 ns: fewer than five million of them at a time. */
    return counts * (nanoseconds_to_count / 8UL) / (times / 8UL);
}

static void say(const char *text)
{
    while (*text != '\0') {
        line[line_length++] = *text++;
    }
}

static void say_number(unsigned long value)
{
    char digits[12];
    int count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10UL);
        value /= 10UL;
    } while (value != 0UL);
    while (count > 0) {
        line[line_length++] = digits[--count];
    }
}

/* The next number of the command line, behind the program's own name at first. */
static unsigned long next_limit(const char **at)
{
    unsigned long value = 0;

    while (**at != '\0' && **at != ' ') {
        (*at)++;
    }
    while (**at == ' ') {
        (*at)++;
    }
    for (; **at >= '0' && **at <= '9'; (*at)++) {
        value = value * 10UL + (unsigned long) (**at - '0');
    }

    return value;
}

static unsigned long instruction_price(void)
{
    unsigned long left = LOOPS;
    unsigned long words[2] = {0, 0};
    unsigned long began = now();

    __asm__ __volatile__("1:\n\t"
                         "movl (%1), %%eax\n\t"
                         "addl $3, %%eax\n\t"
                         "movl %%eax, 4(%1)\n\t"
                         "decl %0\n\t"
                         "jnz 1b"
                         : "+r"(left)
                         : "r"(words)
                         : "eax", "cc", "memory");

    return each(began, LOOPS * LOOP_INSTRUCTIONS);
}

/* A call that takes nothing and gives a number, for which the kernel has the least to do. */
static unsigned long call_price(void)
{
    unsigned long began = now();

    for (unsigned long call = 0; call < CALLS; call++) {
        kept = GetVersion();
    }

    return each(began, CALLS);
}

/* Two pages in turn, @p apart, over and over. */
static unsigned long pages_price(const volatile unsigned char *memory, unsigned long apart)
{
    unsigned long began = now();

    for (unsigned long round = 0; round < ROUNDS; round++) {
        for (unsigned long page = 0; page < PAGES; page++) {
            kept = memory[page << PAGE_SHIFT];
            kept = memory[(page + apart) << PAGE_SHIFT];
        }
    }

    return each(began, ROUNDS * PAGES * 2UL);
}

/* What the same loop costs more where no page is remembered. */
static unsigned long page_price(void)
{
    volatile unsigned char *memory =
        VirtualAlloc(0, (PAGES_APART + PAGES) << PAGE_SHIFT, MEM_COMMIT, PAGE_READWRITE);
    unsigned long remembered;
    unsigned long forgotten;

    if (memory == 0) {
        return ~0UL;
    }
    for (unsigned long page = 0; page < PAGES_APART + PAGES; page++) {
        memory[page << PAGE_SHIFT] = 1;
    }
    remembered = pages_price(memory, PAGES_BESIDE);
    forgotten = pages_price(memory, PAGES_APART);

    return forgotten > remembered ? forgotten - remembered : 0;
}

void mainCRTStartup(void)
{
    static const char *const names[PRICES] = {"PRICE: instruction=", "PRICE: call=",
                                              "PRICE: page="};
    static unsigned long (*const prices[PRICES])(void) = {instruction_price, call_price,
                                                          page_price};
    static const unsigned long leasts[PRICES] = {0, CALL_LEAST, 0};
    const char *arguments = GetCommandLineA();
    unsigned int within = 0;
    Large frequency;

    QueryPerformanceFrequency(&frequency);
    nanoseconds_to_count = 1000000000UL / frequency.low;
    for (unsigned int index = 0; index < PRICES; index++) {
        unsigned long most = next_limit(&arguments);
        unsigned long price = prices[index]();
        unsigned long written;

        line_length = 0;
        say(names[index]);
        say_number(price);
        say(" most=");
        say_number(most);
        say("\r\n");
        WriteFile(GetStdHandle(STANDARD_OUTPUT), line, line_length, &written, 0);
        if (price >= leasts[index] && price <= most) {
            within |= 1U << index;
        }
    }
    ExitProcess(within);
}
