/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* SHELL's built entries, as KERNEL's are listed (k16_registry.h). */
#ifndef _W16HOST_SH16_REGISTRY_H_
#define _W16HOST_SH16_REGISTRY_H_

#define W16_SHELL_ENTRIES(X)                                                                       \
    X(1, REGOPENKEY, W16Pascal, 12, sh16_RegOpenKey)                                               \
    X(2, REGCREATEKEY, W16Pascal, 12, sh16_RegCreateKey)                                           \
    X(3, REGCLOSEKEY, W16Pascal, 4, sh16_RegCloseKey)                                              \
    X(4, REGDELETEKEY, W16Pascal, 8, sh16_RegDeleteKey)                                            \
    X(5, REGSETVALUE, W16Pascal, 20, sh16_RegSetValue)                                             \
    X(6, REGQUERYVALUE, W16Pascal, 16, sh16_RegQueryValue)                                         \
    X(7, REGENUMKEY, W16Pascal, 16, sh16_RegEnumKey)                                               \
    X(9, DRAGACCEPTFILES, W16Pascal, 4, sh16_DragAcceptFiles)                                      \
    X(11, DRAGQUERYFILE, W16Pascal, 10, sh16_DragQueryFile)                                        \
    X(12, DRAGFINISH, W16Pascal, 2, sh16_DragFinish)                                               \
    X(13, DRAGQUERYPOINT, W16Pascal, 6, sh16_DragQueryPoint)                                       \
    X(20, SHELLEXECUTE, W16Pascal, 20, sh16_ShellExecute)                                          \
    X(21, FINDEXECUTABLE, W16Pascal, 12, sh16_FindExecutable)                                      \
    X(22, SHELLABOUT, W16Pascal, 12, sh16_ShellAbout)                                              \
    X(34, EXTRACTICON, W16Pascal, 8, sh16_ExtractIcon)

#endif /* _W16HOST_SH16_REGISTRY_H_ */
