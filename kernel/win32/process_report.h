/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PROCESS_REPORT_H_
#define _PROCESS_REPORT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "format.h"

/**
 * @brief Report why the current process could not be loaded
 *
 * Emits "PE_ERROR: <text>", followed by the DLL, and for a missing import
 * the symbol, that the failure is about.
 *
 * @param error What the loader returned
 */
void process_report_load_error(pe_error_t error);

/**
 * @brief Report the exit code of the current process, which has exited
 *
 * Emits "APP_EXIT: <code>" in decimal.
 */
void process_report_exit(void);

#ifdef __cplusplus
}
#endif

#endif /* _PROCESS_REPORT_H_ */
