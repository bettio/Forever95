/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * COMMDLG's built entries, as KERNEL's are listed (k16_registry.h), each with
 * the bytes its arguments take (ADR-891).
 */
#ifndef _W16HOST_CD16_REGISTRY_H_
#define _W16HOST_CD16_REGISTRY_H_

#define W16_COMMDLG_ENTRIES(X)                                                                     \
    X(1, GETOPENFILENAME, W16Pascal, 4, cd16_GetOpenFileName)                                      \
    X(2, GETSAVEFILENAME, W16Pascal, 4, cd16_GetSaveFileName)                                      \
    X(5, CHOOSECOLOR, W16Pascal, 4, cd16_ChooseColor)                                              \
    X(11, FINDTEXT, W16Pascal, 4, cd16_FindText)                                                   \
    X(12, REPLACETEXT, W16Pascal, 4, cd16_ReplaceText)                                             \
    X(15, CHOOSEFONT, W16Pascal, 4, cd16_ChooseFont)                                               \
    X(20, PRINTDLG, W16Pascal, 4, cd16_PrintDlg)                                                   \
    X(26, COMMDLGEXTENDEDERROR, W16Pascal, 0, cd16_CommDlgExtendedError)                           \
    X(27, GETFILETITLE, W16Pascal, 10, cd16_GetFileTitle)

#endif /* _W16HOST_CD16_REGISTRY_H_ */
