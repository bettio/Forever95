/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "dos_os.h"

#include "dll_stub.h"

#define STDERR_HANDLE 2U

bool dos_os_write(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                  uint32_t *written_out)
{
    const DosHandles *handles = context;
    DWORD written = 0;
    BOOL ok = WriteFile(handle == STDERR_HANDLE ? handles->error : handles->output, bytes, count,
                        &written, 0);

    *written_out = ok ? (uint32_t) written : 0;

    return ok != FALSE;
}

/* `DLL_STUB: DOS!...`, through the call our DLLs' stubs make (0xF024). */
void dos_os_stub(void *context, const char *name)
{
    unsigned long id = DLL_STUB_CALL;
    const char *argument = name;

    (void) context;
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(argument) : : "edx", "memory");
}

const DosOs dos_os = {.write = dos_os_write, .stub = dos_os_stub};
