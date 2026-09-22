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

#include "handle_table.h"
#include "process.h"
#include "serial.h"

/*
 * Nothing in this kernel turns a CPU exception into Win32 exception state, so
 * the only caller is a program handing over a record of its own. The contract
 * asks for deterministic diagnostics and EXCEPTION_EXECUTE_HANDLER, which lets
 * the caller's handler run; the marker is ADR-033.
 *
 * Both pointers are the caller's and are checked before they are followed:
 * one the program could not read counts as no record at all (ADR-031,
 * ADR-057).
 */
LONG WINAPI k32_UnhandledExceptionFilter(EXCEPTION_POINTERS *ExceptionInfo)
{
    const EXCEPTION_RECORD *record = NULL;

    if (process_user_readable(ExceptionInfo, sizeof(*ExceptionInfo)) &&
        process_user_readable(ExceptionInfo->ExceptionRecord, sizeof(*record))) {
        record = ExceptionInfo->ExceptionRecord;
    }

    /* Anything the program has written but not ended stays ahead of this. */
    handle_table_flush_output(process_handles());

    serial_write("APP: unhandled_exception");

    /* Said outright rather than left blank, so each form has its own line. */
    if (record == NULL) {
        serial_write_line(" no_record");
    } else {
        serial_write(" code=");
        serial_write_hex8(record->ExceptionCode);
        serial_putc('\n');
    }

    return EXCEPTION_EXECUTE_HANDLER;
}
