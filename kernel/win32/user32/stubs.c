/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "thread.h"

/* What the registry says each one removes is what its stub's dwords remove. */
#define USER32_ARG_BYTES_OF(name, arg_bytes, ordinal) User32ArgBytes##name = (arg_bytes),

enum
{
    USER32_EXPORTS(USER32_ARG_BYTES_OF) User32ArgBytesEnd
};

#define USER32_CHECK_W95_STUB(name, dwords, answer)                                                \
    _Static_assert(4 * (dwords) == User32ArgBytes##name,                                           \
                   #name "'s stub removes what the registry says it does");

USER32_W95_STUBS(USER32_CHECK_W95_STUB)

#define U32_W95_STUB_UNUSED __attribute__((unused))
#define U32_W95_STUB_ARGS_0 void
#define U32_W95_STUB_ARGS_1 DWORD a0 U32_W95_STUB_UNUSED
#define U32_W95_STUB_ARGS_2 U32_W95_STUB_ARGS_1, DWORD a1 U32_W95_STUB_UNUSED
#define U32_W95_STUB_ARGS_3 U32_W95_STUB_ARGS_2, DWORD a2 U32_W95_STUB_UNUSED
#define U32_W95_STUB_ARGS_4 U32_W95_STUB_ARGS_3, DWORD a3 U32_W95_STUB_UNUSED
#define U32_W95_STUB_ARGS_5 U32_W95_STUB_ARGS_4, DWORD a4 U32_W95_STUB_UNUSED

/*
 * The answer and the last error are the whole of what they do: no argument
 * is read, so no pointer a program passes is ever written through.
 */
#define USER32_DEFINE_W95_STUB(name, dwords, answer)                                               \
    DWORD WINAPI u32_##name(U32_W95_STUB_ARGS_##dwords)                                            \
    {                                                                                              \
        thread_set_last_error(ERROR_CALL_NOT_IMPLEMENTED);                                         \
        return (answer);                                                                           \
    }

USER32_W95_STUBS(USER32_DEFINE_W95_STUB)
