/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SHELL32_REGISTRY_H_
#define _SHELL32_REGISTRY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * SHELL32's exports, as USER32's and GDI32's are listed: append only, each
 * name's place being its syscall ID within SHELL32's namespace. Only what a
 * measured program calls is here: the Calculator's about box, and Notepad's
 * calls for starting a program and for files dropped on it, and the icons
 * a shell shows of other programs (ADR-189).
 */
#define SHELL32_EXPORTS(X)                                                                         \
    X(ShellAboutA, 16)                                                                             \
    X(ShellExecuteA, 24)                                                                           \
    X(DragAcceptFiles, 8)                                                                          \
    X(DragQueryFileA, 16)                                                                          \
    X(DragFinish, 4)                                                                               \
    X(ExtractIconA, 12)                                                                            \
    X(ExtractIconExA, 20)

/*
 * Where SHELL32 sits: in the system DLLs' range, clear of the others. Windows
 * 95's own place was not measured (PROVISIONAL).
 */
#define SHELL32_IMAGE_BASE 0xBFF50000U

#define SHELL32_INDEX(name, arg_bytes) Shell32Index##name,

typedef enum
{
    SHELL32_EXPORTS(SHELL32_INDEX) Shell32IndexCount
} shell32_index_t;

uint32_t shell32_registry_count(void);

const char *shell32_registry_name(uint32_t index);

uint32_t shell32_registry_arg_bytes(uint32_t index);

#ifdef __cplusplus
}
#endif

#endif /* _SHELL32_REGISTRY_H_ */
