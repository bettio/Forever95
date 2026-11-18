/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _COMDLG32_REGISTRY_H_
#define _COMDLG32_REGISTRY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "sysdll_image.h"

/*
 * COMDLG32's exports, listed as the other system DLLs' are: append only, each
 * name's place being its syscall ID within COMDLG32's namespace. Only what a
 * measured program calls is here: Notepad's six.
 */
#define COMDLG32_EXPORTS(X)                                                                        \
    X(GetOpenFileNameA, 4, 10)                                                                     \
    X(GetSaveFileNameA, 4, 12)                                                                     \
    X(PageSetupDlgA, 4, 14)                                                                        \
    X(FindTextA, 4, 6)                                                                             \
    X(CommDlgExtendedError, 0, 5)                                                                  \
    X(GetFileTitleA, 12, 8)

/*
 * Where COMDLG32 sits: the free slot between GDI32 and SHELL32. Windows 95's
 * own was 0x7FE90000, a place a system DLL here cannot have.
 */
#define COMDLG32_IMAGE_BASE 0xBFF40000U

/*
 * Windows 95's COMDLG32 numbers 20 functions from 1, and a program may
 * import any of them by its number (ADR-164): this one's export table has a
 * slot for each, empty where it has nothing to give.
 */
#define COMDLG32_REGISTRY_ORDINAL_BASE 1U
#define COMDLG32_REGISTRY_ORDINALS 20U

#define COMDLG32_INDEX(name, arg_bytes, ordinal) Comdlg32Index##name,

typedef enum
{
    COMDLG32_EXPORTS(COMDLG32_INDEX) Comdlg32IndexCount
} comdlg32_index_t;

uint32_t comdlg32_registry_count(void);

const char *comdlg32_registry_name(uint32_t index);

uint32_t comdlg32_registry_arg_bytes(uint32_t index);

/**
 * @brief Windows 95's ordinal for the export at an index, or 0
 */
uint32_t comdlg32_registry_ordinal(uint32_t index);

/**
 * @brief The second ordinals Windows 95 gives some of the exports' functions
 *
 * @param[out] count_out Receives how many there are
 */
const SysDllAlias *comdlg32_registry_aliases(uint32_t *count_out);

#ifdef __cplusplus
}
#endif

#endif /* _COMDLG32_REGISTRY_H_ */
