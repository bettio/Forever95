/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 *
 * An entry point that returns rather than calling ExitProcess, which the ABI
 * says is an implicit ExitProcess(0). Nothing else in the suite exercises the
 * address the entry point was given to return to.
 */

void mainCRTStartup(void)
{
}
