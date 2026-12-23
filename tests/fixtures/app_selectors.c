/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * KERNEL32's 16:16 pointer calls, which take and give their values in
 * registers (ADR-165), called as a flat thunk calls them, each with its
 * registers read back: with no 16-bit selector to be had, a linear address
 * below 0x10000 is its own pointer and any other gets 0, every token is 0,
 * freeing one keeps EAX and EDX, and UnMapSLFixArray keeps everything but
 * its two arguments. EBX, ESI, EDI and EBP survive each. The pair around a
 * 32-bit routine that 16-bit code calls has no lock to let go of, and keeps
 * the routine's answer. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void __stdcall K32Thk1632Epilog(void);
__declspec(dllimport) void __stdcall K32Thk1632Prolog(void);
__declspec(dllimport) void __stdcall SMapLS(void);
__declspec(dllimport) void __stdcall SMapLS_IP_EBP_12(void);
__declspec(dllimport) void __stdcall SUnMapLS(void);
__declspec(dllimport) void __stdcall SUnMapLS_IP_EBP_12(void);
__declspec(dllimport) void __stdcall UnMapSLFixArray(unsigned long count, unsigned long *array);

#define SENTINEL_ECX 0x5A5A5A5AUL
#define SENTINEL_EDX 0xA5A5A5A5UL
#define SENTINEL_EBX 0x11111111UL
#define SENTINEL_ESI 0x22222222UL
#define SENTINEL_EDI 0x33333333UL
#define LOW_ADDRESS 0x00001234UL
#define HIGH_ADDRESS 0x00402000UL
/* The last address that is its own pointer, and the first that is not. */
#define LAST_LOW 0x0000FFFFUL
#define FIRST_HIGH 0x00010000UL

typedef struct
{
    unsigned long eax;
    unsigned long ecx;
    unsigned long edx;
    unsigned long ebx;
    unsigned long esi;
    unsigned long edi;
    unsigned char zero;
    unsigned char carry;
} Registers;

/* A call with EAX given, every other register a sentinel, and ZF and CF read straight after. */
static void call_with_eax(void *target, unsigned long eax, Registers *out)
{
    unsigned long ecx = SENTINEL_ECX;
    unsigned long edx = SENTINEL_EDX;
    unsigned long ebx = SENTINEL_EBX;
    unsigned long esi = SENTINEL_ESI;
    unsigned long edi = SENTINEL_EDI;
    unsigned char zero;
    unsigned char carry;

    __asm__ __volatile__("call *%[target]\n\t"
                         "setz %[zero]\n\t"
                         "setc %[carry]\n\t"
                         : "+a"(eax), "+c"(ecx), "+d"(edx), "+b"(ebx), "+S"(esi), "+D"(edi),
                           [zero] "=m"(zero), [carry] "=m"(carry)
                         : [target] "m"(target)
                         : "memory", "cc");

    out->eax = eax;
    out->ecx = ecx;
    out->edx = edx;
    out->ebx = ebx;
    out->esi = esi;
    out->edi = edi;
    out->zero = zero;
    out->carry = carry;
}

/* A call made with ECX given too, for the calls that free a token. */
static void call_with_ecx(void *target, unsigned long ecx, Registers *out)
{
    unsigned long eax = 0x12345678UL;
    unsigned long edx = 0x9ABCDEF0UL;
    unsigned long ebx = SENTINEL_EBX;
    unsigned long esi = SENTINEL_ESI;
    unsigned long edi = SENTINEL_EDI;
    unsigned char zero;
    unsigned char carry;

    __asm__ __volatile__("call *%[target]\n\t"
                         "setz %[zero]\n\t"
                         "setc %[carry]\n\t"
                         : "+a"(eax), "+c"(ecx), "+d"(edx), "+b"(ebx), "+S"(esi), "+D"(edi),
                           [zero] "=m"(zero), [carry] "=m"(carry)
                         : [target] "m"(target)
                         : "memory", "cc");

    out->eax = eax;
    out->ecx = ecx;
    out->edx = edx;
    out->ebx = ebx;
    out->esi = esi;
    out->edi = edi;
    out->zero = zero;
    out->carry = carry;
}

/*
 * A call from inside a frame whose [EBP+12] is frame[3], as a flat thunk's
 * frame holds its argument there. The frame and the target are pinned to
 * ESI and EDI, so nothing the asm needs lives in EBP while it points at the
 * frame; EBP as the call left it is read back before it is restored.
 */
static void call_in_frame(void *target, unsigned long *frame, Registers *out,
                          unsigned long *ebp_after)
{
    unsigned long eax = 0x12345678UL;
    unsigned long ecx = SENTINEL_ECX;
    unsigned long edx = 0x9ABCDEF0UL;
    unsigned long ebp = (unsigned long) frame;

    __asm__ __volatile__("pushl %%ebp\n\t"
                         "movl %%esi, %%ebp\n\t"
                         "call *%%edi\n\t"
                         "movl %%ebp, %%esi\n\t"
                         "popl %%ebp\n\t"
                         : "+a"(eax), "+c"(ecx), "+d"(edx), "+S"(ebp)
                         : "D"(target)
                         : "memory", "cc");

    out->eax = eax;
    out->ecx = ecx;
    out->edx = edx;
    *ebp_after = ebp;
}

static int callee_saved_kept(const Registers *seen)
{
    return seen->ebx == SENTINEL_EBX && seen->esi == SENTINEL_ESI && seen->edi == SENTINEL_EDI;
}

/*
 * A low address is its own pointer; a high one gets none, from 0x10000 on.
 * EDX, the token, is 0; ECX is kept.
 */
static unsigned long check_map(void)
{
    Registers low;
    Registers high;
    Registers last_low;
    Registers first_high;

    call_with_eax((void *) SMapLS, LOW_ADDRESS, &low);
    call_with_eax((void *) SMapLS, HIGH_ADDRESS, &high);
    call_with_eax((void *) SMapLS, LAST_LOW, &last_low);
    call_with_eax((void *) SMapLS, FIRST_HIGH, &first_high);

    return low.eax == LOW_ADDRESS && low.edx == 0 && low.ecx == SENTINEL_ECX && low.zero == 1 &&
                   low.carry == 0 && callee_saved_kept(&low) && high.eax == 0 && high.edx == 0 &&
                   high.ecx == SENTINEL_ECX && high.zero == 1 && callee_saved_kept(&high) &&
                   last_low.eax == LAST_LOW && first_high.eax == 0
               ? APP_SELECTORS_MAP
               : 0;
}

/* The pointer at [EBP+12] comes back in EAX, its slot gets the token, ECX points at the slot. */
static unsigned long check_map_in_frame(void)
{
    static unsigned long frame[4];
    Registers low;
    Registers high;
    unsigned long ebp_low;
    unsigned long ebp_high;

    frame[3] = LOW_ADDRESS;
    call_in_frame((void *) SMapLS_IP_EBP_12, frame, &low, &ebp_low);
    unsigned long low_slot = frame[3];

    frame[3] = HIGH_ADDRESS;
    call_in_frame((void *) SMapLS_IP_EBP_12, frame, &high, &ebp_high);
    unsigned long high_slot = frame[3];

    Registers edge;
    unsigned long ebp_edge;
    unsigned long last_low_eax;

    frame[3] = LAST_LOW;
    call_in_frame((void *) SMapLS_IP_EBP_12, frame, &edge, &ebp_edge);
    last_low_eax = edge.eax;
    frame[3] = FIRST_HIGH;
    call_in_frame((void *) SMapLS_IP_EBP_12, frame, &edge, &ebp_edge);

    return low.eax == LOW_ADDRESS && low.ecx == (unsigned long) &frame[3] && low.edx == 0 &&
                   low_slot == 0 && ebp_low == (unsigned long) frame && high.eax == 0 &&
                   high.edx == 0 && high_slot == 0 && ebp_high == (unsigned long) frame &&
                   last_low_eax == LAST_LOW && edge.eax == 0
               ? APP_SELECTORS_MAP_IN_FRAME
               : 0;
}

/* Freeing a token, 0 or not, keeps EAX and EDX; the frame's one is read into ECX. */
static unsigned long check_unmap(void)
{
    static unsigned long frame[4];
    Registers none;
    Registers some;
    Registers framed;
    unsigned long ebp_after;

    call_with_ecx((void *) SUnMapLS, 0, &none);
    call_with_ecx((void *) SUnMapLS, 5, &some);
    frame[3] = 7;
    call_in_frame((void *) SUnMapLS_IP_EBP_12, frame, &framed, &ebp_after);

    return none.eax == 0x12345678UL && none.edx == 0x9ABCDEF0UL && none.ecx == 0 &&
                   none.zero == 1 && callee_saved_kept(&none) && some.eax == 0x12345678UL &&
                   some.edx == 0x9ABCDEF0UL && some.ecx == 5 && some.zero == 0 &&
                   callee_saved_kept(&some) && framed.eax == 0x12345678UL &&
                   framed.edx == 0x9ABCDEF0UL && framed.ecx == 7 && frame[3] == 7 &&
                   ebp_after == (unsigned long) frame
               ? APP_SELECTORS_UNMAP
               : 0;
}

/*
 * UnMapSLFixArray takes its two arguments off the stack and keeps every
 * register: the array is pointers no MapSLFix fixed, and is not read.
 */
static unsigned long check_unmap_array(void)
{
    static unsigned long pointers[2] = {0x00071234UL, 0xFFFF0000UL};
    unsigned long eax = 0x12345678UL;
    unsigned long ecx = SENTINEL_ECX;
    unsigned long edx = 0x9ABCDEF0UL;
    unsigned long before;
    unsigned long after;
    void *target = (void *) UnMapSLFixArray;

    __asm__ __volatile__("movl %%esp, %%ebx\n\t"
                         "pushl %%esi\n\t"
                         "pushl $2\n\t"
                         "call *%%edi\n\t"
                         "movl %%esp, %%esi\n\t"
                         : "+a"(eax), "+c"(ecx), "+d"(edx), "=b"(before), "=S"(after)
                         : "S"(pointers), "D"(target)
                         : "memory", "cc");

    return before == after && eax == 0x12345678UL && ecx == SENTINEL_ECX &&
                   edx == 0x9ABCDEF0UL && pointers[0] == 0x00071234UL
               ? APP_SELECTORS_UNMAP_ARRAY
               : 0;
}

/* What a thunk from 16-bit code calls before its routine and after it, the answer in EAX and EDX. */
static unsigned long check_no_lock(void)
{
    Registers before;
    Registers after;

    call_with_eax((void *) K32Thk1632Prolog, LOW_ADDRESS, &before);
    call_with_eax((void *) K32Thk1632Epilog, HIGH_ADDRESS, &after);

    return callee_saved_kept(&before) && after.eax == HIGH_ADDRESS && after.edx == SENTINEL_EDX &&
                   callee_saved_kept(&after)
               ? APP_SELECTORS_NO_LOCK
               : 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    checks |= check_map();
    checks |= check_map_in_frame();
    checks |= check_unmap();
    checks |= check_unmap_array();
    checks |= check_no_lock();

    ExitProcess(APP_CHECKS_STATUS(checks));
}
