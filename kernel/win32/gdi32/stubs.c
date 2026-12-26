/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "thread.h"

/* What the registry says each one removes is what its stub's dwords remove. */
#define GDI32_ARG_BYTES_OF(name, arg_bytes, ordinal) Gdi32ArgBytes##name = (arg_bytes),

enum
{
    GDI32_EXPORTS(GDI32_ARG_BYTES_OF) Gdi32ArgBytesEnd
};

#define GDI32_CHECK_W95_STUB(name, dwords, answer)                                                 \
    _Static_assert(4 * (dwords) == Gdi32ArgBytes##name,                                            \
                   #name "'s stub removes what the registry says it does");

GDI32_W95_STUBS(GDI32_CHECK_W95_STUB)

#define G32_W95_STUB_UNUSED __attribute__((unused))
#define G32_W95_STUB_ARGS_1 DWORD a0 G32_W95_STUB_UNUSED
#define G32_W95_STUB_ARGS_2 G32_W95_STUB_ARGS_1, DWORD a1 G32_W95_STUB_UNUSED
#define G32_W95_STUB_ARGS_3 G32_W95_STUB_ARGS_2, DWORD a2 G32_W95_STUB_UNUSED
#define G32_W95_STUB_ARGS_6                                                                        \
    DWORD a0 G32_W95_STUB_UNUSED, DWORD a1 G32_W95_STUB_UNUSED, DWORD a2 G32_W95_STUB_UNUSED,      \
        DWORD a3 G32_W95_STUB_UNUSED, DWORD a4 G32_W95_STUB_UNUSED, DWORD a5 G32_W95_STUB_UNUSED

/* The answer and the last error are the whole of what they do: no argument is read. */
#define GDI32_DEFINE_W95_STUB(name, dwords, answer)                                                \
    DWORD WINAPI g32_##name(G32_W95_STUB_ARGS_##dwords)                                            \
    {                                                                                              \
        thread_set_last_error(ERROR_CALL_NOT_IMPLEMENTED);                                         \
        return (answer);                                                                           \
    }

GDI32_W95_STUBS(GDI32_DEFINE_W95_STUB)
