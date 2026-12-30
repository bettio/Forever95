/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What the calls cost that only read or write a word of the program's own, in
 * instructions of the processor's, as run.lock_price has it for a lock. The most
 * that each may take is what it was seen to take, the loop here among it, and a
 * third over that: a call of the kernel would be 760.
 */

#include "app_support.h"

typedef struct
{
    unsigned long low;
    unsigned long high;
} LARGE_INTEGER;

__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) long __stdcall InterlockedDecrement(long *lpAddend);
__declspec(dllimport) long __stdcall InterlockedExchange(long *Target, long Value);
__declspec(dllimport) long __stdcall InterlockedIncrement(long *lpAddend);
__declspec(dllimport) int __stdcall QueryPerformanceCounter(LARGE_INTEGER *count);
__declspec(dllimport) int __stdcall QueryPerformanceFrequency(LARGE_INTEGER *frequency);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall TlsGetValue(unsigned long dwTlsIndex);
__declspec(dllimport) int __stdcall TlsSetValue(unsigned long dwTlsIndex, void *lpTlsValue);

#define CALLS 200000UL

static volatile unsigned long kept;

static void get_last_error(void)
{
    for (unsigned long call = 0; call < CALLS; call++) {
        kept = GetLastError();
    }
}

static void set_last_error(void)
{
    for (unsigned long call = 0; call < CALLS; call++) {
        SetLastError(call);
    }
}

static void get_thread_id(void)
{
    for (unsigned long call = 0; call < CALLS; call++) {
        kept = GetCurrentThreadId();
    }
}

static void tls_get_value(void)
{
    for (unsigned long call = 0; call < CALLS; call++) {
        kept = (unsigned long) TlsGetValue(1);
    }
}

static void tls_set_value(void)
{
    for (unsigned long call = 0; call < CALLS; call++) {
        TlsSetValue(1, (void *) call);
    }
}

static long number;

static void increment(void)
{
    for (unsigned long call = 0; call < CALLS; call++) {
        InterlockedIncrement(&number);
    }
}

static void decrement(void)
{
    for (unsigned long call = 0; call < CALLS; call++) {
        InterlockedDecrement(&number);
    }
}

static void exchange(void)
{
    for (unsigned long call = 0; call < CALLS; call++) {
        InterlockedExchange(&number, 1);
    }
}

static const struct
{
    const char *name;
    void (*make_calls)(void);
    unsigned long most;
} prices[] = {
    {"GetLastError: ", get_last_error, 8},
    {"SetLastError: ", set_last_error, 11},
    {"GetCurrentThreadId: ", get_thread_id, 7},
    {"TlsGetValue: ", tls_get_value, 15},
    {"TlsSetValue: ", tls_set_value, 19},
    {"InterlockedIncrement: ", increment, 14},
    {"InterlockedDecrement: ", decrement, 14},
    {"InterlockedExchange: ", exchange, 11},
};

#define PRICES (sizeof(prices) / sizeof(prices[0]))

void mainCRTStartup(void)
{
    void *output = GetStdHandle(STD_OUTPUT_HANDLE);
    LARGE_INTEGER frequency;
    unsigned long too_dear = 0;

    QueryPerformanceFrequency(&frequency);
    for (unsigned long index = 0; index < PRICES; index++) {
        LARGE_INTEGER began;
        LARGE_INTEGER ended;
        unsigned long price;
        char text[11];

        QueryPerformanceCounter(&began);
        prices[index].make_calls();
        QueryPerformanceCounter(&ended);
        price = (ended.low - began.low) * (1000000000UL / frequency.low / 8UL) / (CALLS / 8UL);
        app_dec(price, text);
        app_report(output, prices[index].name, text);
        too_dear += price > prices[index].most ? 1UL : 0UL;
    }
    app_report(output, "none dearer than it may be: ", too_dear == 0 ? "yes" : "no");

    ExitProcess(0);
}
