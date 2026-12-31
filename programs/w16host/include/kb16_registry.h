/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* KEYBOARD's built entries, as KERNEL's are listed (k16_registry.h). */
#ifndef _W16HOST_KB16_REGISTRY_H_
#define _W16HOST_KB16_REGISTRY_H_

#define W16_KEYBOARD_ENTRIES(X)                                                                    \
    X(4, TOASCII, W16Pascal, 14, kb16_ToAscii)                                                     \
    X(5, ANSITOOEM, W16Pascal, 8, kb16_AnsiToOem)                                                  \
    X(6, OEMTOANSI, W16Pascal, 8, kb16_OemToAnsi)                                                  \
    X(129, VKKEYSCAN, W16Pascal, 2, kb16_VkKeyScan)                                                \
    X(130, GETKEYBOARDTYPE, W16Pascal, 2, kb16_GetKeyboardType)                                    \
    X(131, MAPVIRTUALKEY, W16Pascal, 4, kb16_MapVirtualKey)                                        \
    X(132, GETKBCODEPAGE, W16Pascal, 0, kb16_GetKBCodePage)                                        \
    X(133, GETKEYNAMETEXT, W16Pascal, 10, kb16_GetKeyNameText)                                     \
    X(134, ANSITOOEMBUFF, W16Pascal, 10, kb16_AnsiToOemBuff)                                       \
    X(135, OEMTOANSIBUFF, W16Pascal, 10, kb16_OemToAnsiBuff)

#endif /* _W16HOST_KB16_REGISTRY_H_ */
