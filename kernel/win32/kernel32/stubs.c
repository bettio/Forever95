/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "process.h"
#include "thread.h"

/*
 * Each of these exists so that an image importing it loads. Reaching one is a
 * real failure and is reported as one; returning a plausible value instead
 * would move the failure to wherever the caller first relied on the answer.
 */
#define KERNEL32_DEFINE_STUB(name)                                                                 \
    void WINAPI k32_##name(void)                                                                   \
    {                                                                                              \
        process_unimplemented(#name);                                                              \
    }

KERNEL32_STUBS(KERNEL32_DEFINE_STUB)

/*
 * Windows 95's own stubs, which a program may call and carry on from: the
 * answer and the last error are the whole of what they do.
 */
#define K32_W95_STUB_UNUSED __attribute__((unused))
#define K32_W95_STUB_ARGS_0 void
#define K32_W95_STUB_ARGS_1 DWORD a0 K32_W95_STUB_UNUSED
#define K32_W95_STUB_ARGS_2 K32_W95_STUB_ARGS_1, DWORD a1 K32_W95_STUB_UNUSED
#define K32_W95_STUB_ARGS_3 K32_W95_STUB_ARGS_2, DWORD a2 K32_W95_STUB_UNUSED
#define K32_W95_STUB_ARGS_4 K32_W95_STUB_ARGS_3, DWORD a3 K32_W95_STUB_UNUSED
#define K32_W95_STUB_ARGS_5 K32_W95_STUB_ARGS_4, DWORD a4 K32_W95_STUB_UNUSED
#define K32_W95_STUB_ARGS_6                                                                        \
    K32_W95_STUB_ARGS_4, DWORD a4 K32_W95_STUB_UNUSED, DWORD a5 K32_W95_STUB_UNUSED
#define K32_W95_STUB_ARGS_7 K32_W95_STUB_ARGS_6, DWORD a6 K32_W95_STUB_UNUSED
#define K32_W95_STUB_ARGS_10                                                                       \
    K32_W95_STUB_ARGS_7, DWORD a7 K32_W95_STUB_UNUSED, DWORD a8 K32_W95_STUB_UNUSED,               \
        DWORD a9 K32_W95_STUB_UNUSED

#define KERNEL32_DEFINE_W95_STUB(name, dwords, answer)                                             \
    DWORD WINAPI k32_##name(K32_W95_STUB_ARGS_##dwords)                                            \
    {                                                                                              \
        thread_set_last_error(ERROR_CALL_NOT_IMPLEMENTED);                                         \
        return (answer);                                                                           \
    }

KERNEL32_W95_STUBS(KERNEL32_DEFINE_W95_STUB)
