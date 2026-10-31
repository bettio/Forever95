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

/*
 * COMDLG32's exports, listed as the other system DLLs' are: append only, each
 * name's place being its syscall ID within COMDLG32's namespace. Only what a
 * measured program calls is here: Notepad's six.
 */
#define COMDLG32_EXPORTS(X)                                                                        \
    X(GetOpenFileNameA, 4)                                                                         \
    X(GetSaveFileNameA, 4)                                                                         \
    X(PageSetupDlgA, 4)                                                                            \
    X(FindTextA, 4)                                                                                \
    X(CommDlgExtendedError, 0)                                                                     \
    X(GetFileTitleA, 12)

/*
 * Where COMDLG32 sits: the free slot between GDI32 and SHELL32. Windows 95's
 * own was 0x7FE90000, a place a system DLL here cannot have.
 */
#define COMDLG32_IMAGE_BASE 0xBFF40000U

#define COMDLG32_INDEX(name, arg_bytes) Comdlg32Index##name,

typedef enum
{
    COMDLG32_EXPORTS(COMDLG32_INDEX) Comdlg32IndexCount
} comdlg32_index_t;

uint32_t comdlg32_registry_count(void);

const char *comdlg32_registry_name(uint32_t index);

uint32_t comdlg32_registry_arg_bytes(uint32_t index);

#ifdef __cplusplus
}
#endif

#endif /* _COMDLG32_REGISTRY_H_ */
