/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "process_report.h"

#include "modules.h"
#include "serial.h"

/*
 * The specification spells an unknown import DLL!Symbol. The DLL is named
 * canonically rather than as the image spelled it, and it is the innermost
 * one: when a DLL's own import fails, that is the name worth reading, not the
 * program's import that led to it. An error about a whole DLL names the DLL
 * alone (ADR-043).
 */
void process_report_load_error(Win32Process *process, pe_error_t error)
{
    const char *dll;
    const char *symbol;

    serial_write("PE_ERROR: ");
    serial_write(pe_error_text(error));

    if (modules_failure(process_modules_of(process), &dll, &symbol)) {
        serial_putc(' ');
        serial_write(dll);

        if (error == PeUnknownImport || error == PeForwardedExport ||
            error == PeOrdinalImportUnsupported) {
            serial_putc('!');
            serial_write(symbol);
        }
    }

    serial_putc('\n');
}

void process_report_exit(const Win32Process *process)
{
    serial_write("APP_EXIT: ");
    serial_write_dec(process_exit_code_of(process));
    serial_putc('\n');
}
