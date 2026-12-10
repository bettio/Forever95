/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* USER's built entries, as KERNEL's are listed (k16_registry.h). */
#ifndef _W16HOST_U16_REGISTRY_H_
#define _W16HOST_U16_REGISTRY_H_

#define W16_USER_ENTRIES(X)                                                                        \
    X(1, MESSAGEBOX, W16Pascal, 12, u16_MessageBox)                                                \
    X(5, INITAPP, W16Pascal, 2, u16_InitApp)                                                       \
    X(6, POSTQUITMESSAGE, W16Pascal, 2, u16_PostQuitMessage)                                                       \
    X(13, GETTICKCOUNT, W16Pascal, 0, u16_GetTickCount)                                            \
    X(41, CREATEWINDOW, W16Pascal, 30, u16_CreateWindow)                                           \
    X(42, SHOWWINDOW, W16Pascal, 4, u16_ShowWindow)                                                \
    X(47, ISWINDOW, W16Pascal, 2, u16_IsWindow)                                                    \
    X(53, DESTROYWINDOW, W16Pascal, 2, u16_DestroyWindow)                                          \
    X(57, REGISTERCLASS, W16Pascal, 4, u16_RegisterClass)                                          \
    X(58, GETCLASSNAME, W16Pascal, 8, u16_GetClassName)                                            \
    X(107, DEFWINDOWPROC, W16Pascal, 10, u16_DefWindowProc)                                        \
    X(108, GETMESSAGE, W16Pascal, 10, u16_GetMessage)                                              \
    X(109, PEEKMESSAGE, W16Pascal, 12, u16_PeekMessage)                                            \
    X(110, POSTMESSAGE, W16Pascal, 10, u16_PostMessage)                                            \
    X(111, SENDMESSAGE, W16Pascal, 10, u16_SendMessage)                                            \
    X(113, TRANSLATEMESSAGE, W16Pascal, 4, u16_TranslateMessage)                                   \
    X(114, DISPATCHMESSAGE, W16Pascal, 4, u16_DispatchMessage)                                     \
    X(118, REGISTERWINDOWMESSAGE, W16Pascal, 4, u16_RegisterWindowMessage)                         \
    X(122, CALLWINDOWPROC, W16Pascal, 14, u16_CallWindowProc)                                      \
    X(124, UPDATEWINDOW, W16Pascal, 2, u16_UpdateWindow)                                           \
    X(133, GETWINDOWWORD, W16Pascal, 4, u16_GetWindowWord)                                         \
    X(134, SETWINDOWWORD, W16Pascal, 6, u16_SetWindowWord)                                         \
    X(135, GETWINDOWLONG, W16Pascal, 4, u16_GetWindowLong)                                         \
    X(136, SETWINDOWLONG, W16Pascal, 8, u16_SetWindowLong)                                         \
    X(176, LOADSTRING, W16Pascal, 10, u16_LoadString)                                              \
    X(179, GETSYSTEMMETRICS, W16Pascal, 2, u16_GetSystemMetrics)                                   \
    X(180, GETSYSCOLOR, W16Pascal, 2, u16_GetSysColor)                                             \
    X(192, INSENDMESSAGE, W16Pascal, 0, u16_InSendMessage)                                             \
    X(404, GETCLASSINFO, W16Pascal, 10, u16_GetClassInfo)                                          \
    X(420, _WSPRINTF, W16Cdecl, 0, u16_wsprintf)                                                   \
    X(421, WVSPRINTF, W16Pascal, 12, u16_wvsprintf)                                                \
    X(430, LSTRCMP, W16Pascal, 8, u16_lstrcmp)                                                     \
    X(431, ANSIUPPER, W16Pascal, 4, u16_AnsiUpper)                                                 \
    X(432, ANSILOWER, W16Pascal, 4, u16_AnsiLower)                                                 \
    X(437, ANSIUPPERBUFF, W16Pascal, 6, u16_AnsiUpperBuff)                                         \
    X(438, ANSILOWERBUFF, W16Pascal, 6, u16_AnsiLowerBuff)                                         \
    X(452, CREATEWINDOWEX, W16Pascal, 34, u16_CreateWindowEx)                                      \
    X(471, LSTRCMPI, W16Pascal, 8, u16_lstrcmpi)                                                   \
    X(472, ANSINEXT, W16Pascal, 4, u16_AnsiNext)                                                   \
    X(473, ANSIPREV, W16Pascal, 8, u16_AnsiPrev)

#endif /* _W16HOST_U16_REGISTRY_H_ */
