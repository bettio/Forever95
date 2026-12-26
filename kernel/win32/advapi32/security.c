/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "advapi32.h"

#include "thread.h"

/* What the registry says each one removes is what its stub's dwords remove. */
#define ADVAPI32_ARG_BYTES_OF(name, arg_bytes, ordinal) Advapi32ArgBytes##name = (arg_bytes),

enum
{
    ADVAPI32_EXPORTS(ADVAPI32_ARG_BYTES_OF) Advapi32ArgBytesEnd
};

#define ADVAPI32_CHECK_W95_STUB(name, dwords, answer)                                              \
    _Static_assert(4 * (dwords) == Advapi32ArgBytes##name,                                         \
                   #name "'s stub removes what the registry says it does");

ADVAPI32_W95_STUBS(ADVAPI32_CHECK_W95_STUB)

#define ADV32_W95_STUB_UNUSED __attribute__((unused))
#define ADV32_W95_STUB_ARGS_1 DWORD a0 ADV32_W95_STUB_UNUSED
#define ADV32_W95_STUB_ARGS_2 ADV32_W95_STUB_ARGS_1, DWORD a1 ADV32_W95_STUB_UNUSED
#define ADV32_W95_STUB_ARGS_3 ADV32_W95_STUB_ARGS_2, DWORD a2 ADV32_W95_STUB_UNUSED
#define ADV32_W95_STUB_ARGS_4 ADV32_W95_STUB_ARGS_3, DWORD a3 ADV32_W95_STUB_UNUSED
#define ADV32_W95_STUB_ARGS_5 ADV32_W95_STUB_ARGS_4, DWORD a4 ADV32_W95_STUB_UNUSED
#define ADV32_W95_STUB_ARGS_6 ADV32_W95_STUB_ARGS_5, DWORD a5 ADV32_W95_STUB_UNUSED
#define ADV32_W95_STUB_ARGS_8                                                                      \
    ADV32_W95_STUB_ARGS_6, DWORD a6 ADV32_W95_STUB_UNUSED, DWORD a7 ADV32_W95_STUB_UNUSED
#define ADV32_W95_STUB_ARGS_9                                                                      \
    ADV32_W95_STUB_ARGS_6, DWORD a6 ADV32_W95_STUB_UNUSED, DWORD a7 ADV32_W95_STUB_UNUSED,         \
        DWORD a8 ADV32_W95_STUB_UNUSED
#define ADV32_W95_STUB_ARGS_11                                                                     \
    ADV32_W95_STUB_ARGS_6, DWORD a6 ADV32_W95_STUB_UNUSED, DWORD a7 ADV32_W95_STUB_UNUSED,         \
        DWORD a8 ADV32_W95_STUB_UNUSED, DWORD a9 ADV32_W95_STUB_UNUSED,                            \
        DWORD a10 ADV32_W95_STUB_UNUSED

/*
 * The answer and the last error are the whole of what they do: no argument
 * is read, so no pointer a program passes is ever written through.
 */
#define ADVAPI32_DEFINE_W95_STUB(name, dwords, answer)                                             \
    DWORD WINAPI adv32_##name(ADV32_W95_STUB_ARGS_##dwords)                                        \
    {                                                                                              \
        thread_set_last_error(ERROR_CALL_NOT_IMPLEMENTED);                                         \
        return (answer);                                                                           \
    }

ADVAPI32_W95_STUBS(ADVAPI32_DEFINE_W95_STUB)
