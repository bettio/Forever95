/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: the functions are named, and take what they take, as
 * sys/atomic.h has them.
 */

/*
 * NetBSD's atomic_ops(3) and membar_ops(3), whose own for the i386 are made
 * of instructions the 80386 lacks (ADR-697). All of the kernel here runs in
 * one thread, and none of its fibers stops but where it waits: nothing can
 * come between the reading and the writing, and a call keeps the compiler
 * from moving anything across it.
 */

#include <sys/atomic.h>
#include <sys/types.h>

/* The types that have names of their own there are all of 32 bits here, but one. */

#define DEFINE_ADD(name, type, change)                                                             \
    void atomic_add_##name(volatile type *at, change by)                                           \
    {                                                                                              \
        *at += (type) by;                                                                          \
    }                                                                                              \
    type atomic_add_##name##_nv(volatile type *at, change by)                                      \
    {                                                                                              \
        return *at += (type) by;                                                                   \
    }

DEFINE_ADD(32, uint32_t, int32_t)
DEFINE_ADD(int, unsigned int, int)
DEFINE_ADD(long, unsigned long, long)

#define DEFINE_UPDATES(name, type)                                                                 \
    void atomic_inc_##name(volatile type *at)                                                      \
    {                                                                                              \
        ++*at;                                                                                     \
    }                                                                                              \
    type atomic_inc_##name##_nv(volatile type *at)                                                 \
    {                                                                                              \
        return ++*at;                                                                              \
    }                                                                                              \
    void atomic_dec_##name(volatile type *at)                                                      \
    {                                                                                              \
        --*at;                                                                                     \
    }                                                                                              \
    type atomic_dec_##name##_nv(volatile type *at)                                                 \
    {                                                                                              \
        return --*at;                                                                              \
    }                                                                                              \
    void atomic_and_##name(volatile type *at, type bits)                                           \
    {                                                                                              \
        *at &= bits;                                                                               \
    }                                                                                              \
    type atomic_and_##name##_nv(volatile type *at, type bits)                                      \
    {                                                                                              \
        return *at &= bits;                                                                        \
    }                                                                                              \
    void atomic_or_##name(volatile type *at, type bits)                                            \
    {                                                                                              \
        *at |= bits;                                                                               \
    }                                                                                              \
    type atomic_or_##name##_nv(volatile type *at, type bits)                                       \
    {                                                                                              \
        return *at |= bits;                                                                        \
    }                                                                                              \
    type atomic_swap_##name(volatile type *at, type value)                                         \
    {                                                                                              \
        type old = *at;                                                                            \
                                                                                                   \
        *at = value;                                                                               \
        return old;                                                                                \
    }

DEFINE_UPDATES(32, uint32_t)
DEFINE_UPDATES(uint, unsigned int)
DEFINE_UPDATES(ulong, unsigned long)

/* The second is the first without the barriers that a processor of several may need. */
#define DEFINE_COMPARE_AND_SWAP(name, type)                                                        \
    type atomic_cas_##name(volatile type *at, type expected, type value)                           \
    {                                                                                              \
        type old = *at;                                                                            \
                                                                                                   \
        if (old == expected) {                                                                     \
            *at = value;                                                                           \
        }                                                                                          \
        return old;                                                                                \
    }                                                                                              \
    type atomic_cas_##name##_ni(volatile type *at, type expected, type value)                      \
    {                                                                                              \
        return atomic_cas_##name(at, expected, value);                                             \
    }

DEFINE_COMPARE_AND_SWAP(32, uint32_t)
DEFINE_COMPARE_AND_SWAP(64, uint64_t)
DEFINE_COMPARE_AND_SWAP(uint, unsigned int)
DEFINE_COMPARE_AND_SWAP(ulong, unsigned long)

void *atomic_swap_ptr(volatile void *at, void *value)
{
    return (void *) atomic_swap_ulong(at, (unsigned long) value);
}

void *atomic_cas_ptr(volatile void *at, void *expected, void *value)
{
    return (void *) atomic_cas_ulong(at, (unsigned long) expected, (unsigned long) value);
}

void *atomic_cas_ptr_ni(volatile void *at, void *expected, void *value)
{
    return atomic_cas_ptr(at, expected, value);
}

void membar_acquire(void)
{
}

void membar_release(void)
{
}

void membar_producer(void)
{
}

void membar_consumer(void)
{
}

void membar_sync(void)
{
}
