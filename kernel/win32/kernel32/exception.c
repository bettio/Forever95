/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

#include "kernel32.h"

#include "process.h"
#include "serial.h"

/*
 * Nothing in this kernel turns a CPU exception into Win32 exception state, so
 * the only caller is a program handing over a record of its own. The contract
 * asks for deterministic diagnostics and EXCEPTION_EXECUTE_HANDLER, which lets
 * the caller's handler run; the marker is ADR-033.
 *
 * Both pointers are the caller's and are checked before use: with paging off a
 * null one reads low memory rather than faulting (ADR-031).
 */
LONG WINAPI k32_UnhandledExceptionFilter(EXCEPTION_POINTERS *ExceptionInfo)
{
    /* Anything the program has written but not ended stays ahead of this. */
    process_flush_output();

    serial_write("APP: unhandled_exception");

    /* Said outright rather than left blank, so each form has its own line. */
    if (ExceptionInfo == NULL || ExceptionInfo->ExceptionRecord == NULL) {
        serial_write_line(" no_record");
    } else {
        serial_write(" code=");
        serial_write_hex8(ExceptionInfo->ExceptionRecord->ExceptionCode);
        serial_putc('\n');
    }

    return EXCEPTION_EXECUTE_HANDLER;
}
