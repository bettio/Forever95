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

#include "sysdll_image.h"

/*
 * SHELL32's exports, as USER32's and GDI32's are listed: append only, each
 * name's place being its syscall ID within SHELL32's namespace. Only what a
 * measured program calls is here: the Calculator's about box, and Notepad's
 * calls for starting a program and for files dropped on it, and the icons
 * a shell shows of other programs (ADR-189).
 */
#define SHELL32_EXPORTS(X)                                                                         \
    X(ShellAboutA, 16, 243)                                                                        \
    X(ShellExecuteA, 24, 245)                                                                      \
    X(DragAcceptFiles, 8, 41)                                                                      \
    X(DragQueryFileA, 16, 50)                                                                      \
    X(DragFinish, 4, 42)                                                                           \
    X(ExtractIconA, 12, 133)                                                                       \
    X(ExtractIconExA, 20, 138)                                                                     \
    X(ArrangeWindows, 20, 184 | SHELL32_ORDINAL_NO_NAME)                                           \
    X(PathSetDlgItemPath, 12, 48 | SHELL32_ORDINAL_NO_NAME)                                        \
    X(RegisterShellHook, 8, 181 | SHELL32_ORDINAL_NO_NAME)                                         \
    X(SHFree, 4, 195 | SHELL32_ORDINAL_NO_NAME)                                                    \
    X(RunFileDlg, 24, 61 | SHELL32_ORDINAL_NO_NAME)                                                \
    X(ExitWindowsDialog, 4, 60 | SHELL32_ORDINAL_NO_NAME)                                          \
    X(FindExecutableA, 12, 186)                                                                    \
    X(Shell_NotifyIconA, 8, 250)                                                                   \
    X(SHAppBarMessage, 8, 207)                                                                     \
    X(SHGetFileInfoA, 20, 218)                                                                     \
    X(SHFileOperationA, 4, 212)                                                                    \
    X(SHGetSpecialFolderLocation, 12, 223)                                                         \
    X(SHGetPathFromIDListA, 8, 222)                                                                \
    X(SHAddToRecentDocs, 8, 206)                                                                   \
    X(SHChangeNotify, 16, 210)                                                                     \
    X(ILCreateFromPath, 4, 157 | SHELL32_ORDINAL_NO_NAME)                                          \
    X(DragQueryPoint, 8, 76)                                                                       \
    X(SHGetMalloc, 4, 220)                                                                         \
    X(SHBrowseForFolderA, 4, 209)                                                                  \
    X(SHFreeNameMappings, 4, 214)                                                                  \
    X(SHGetDesktopFolder, 4, 216)                                                                  \
    X(SHGetDataFromIDListA, 20, 215)                                                               \
    X(ShellExecuteExA, 4, 247)

/*
 * Where SHELL32 sits: in the system DLLs' range, clear of the others. Windows
 * 95's own place was not measured (PROVISIONAL).
 */
#define SHELL32_IMAGE_BASE 0xBFF50000U

/*
 * Windows 95's SHELL32 numbers 1216 functions from 2, and a program may
 * import any of them by its number (ADR-164): this one's export table has a
 * slot for each, empty where it has nothing to give.
 */
#define SHELL32_REGISTRY_ORDINAL_BASE 2U
#define SHELL32_REGISTRY_ORDINALS 1216U

/* Set in an entry's ordinal when Windows 95 exports the function by ordinal only. */
#define SHELL32_ORDINAL_NO_NAME 0x10000U

#define SHELL32_INDEX(name, arg_bytes, ordinal) Shell32Index##name,

typedef enum
{
    SHELL32_EXPORTS(SHELL32_INDEX) Shell32IndexCount
} shell32_index_t;

uint32_t shell32_registry_count(void);

const char *shell32_registry_name(uint32_t index);

uint32_t shell32_registry_arg_bytes(uint32_t index);

/**
 * @brief Windows 95's ordinal for the export at an index, or 0
 */
uint32_t shell32_registry_ordinal(uint32_t index);

/**
 * @brief Whether Windows 95 exports the function at an index by its name too
 */
bool shell32_registry_named(uint32_t index);

/**
 * @brief The second ordinals Windows 95 gives some of the exports' functions
 *
 * @param[out] count_out Receives how many there are
 */
const SysDllAlias *shell32_registry_aliases(uint32_t *count_out);

#ifdef __cplusplus
}
#endif

#endif /* _SHELL32_REGISTRY_H_ */
