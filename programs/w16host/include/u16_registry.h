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
    X(6, POSTQUITMESSAGE, W16Pascal, 2, u16_PostQuitMessage)                                       \
    X(10, SETTIMER, W16Pascal, 10, u16_SetTimer)                                                   \
    X(12, KILLTIMER, W16Pascal, 4, u16_KillTimer)                                                  \
    X(13, GETTICKCOUNT, W16Pascal, 0, u16_GetTickCount)                                            \
    X(18, SETCAPTURE, W16Pascal, 2, u16_SetCapture)                                                \
    X(19, RELEASECAPTURE, W16Pascal, 0, u16_ReleaseCapture)                                        \
    X(22, SETFOCUS, W16Pascal, 2, u16_SetFocus)                                                    \
    X(23, GETFOCUS, W16Pascal, 0, u16_GetFocus)                                                    \
    X(28, CLIENTTOSCREEN, W16Pascal, 6, u16_ClientToScreen)                                        \
    X(29, SCREENTOCLIENT, W16Pascal, 6, u16_ScreenToClient)                                        \
    X(30, WINDOWFROMPOINT, W16Pascal, 4, u16_WindowFromPoint)                                      \
    X(31, ISICONIC, W16Pascal, 2, u16_IsIconic)                                                    \
    X(32, GETWINDOWRECT, W16Pascal, 6, u16_GetWindowRect)                                          \
    X(33, GETCLIENTRECT, W16Pascal, 6, u16_GetClientRect)                                          \
    X(34, ENABLEWINDOW, W16Pascal, 4, u16_EnableWindow)                                            \
    X(35, ISWINDOWENABLED, W16Pascal, 2, u16_IsWindowEnabled)                                      \
    X(36, GETWINDOWTEXT, W16Pascal, 8, u16_GetWindowText)                                          \
    X(37, SETWINDOWTEXT, W16Pascal, 6, u16_SetWindowText)                                          \
    X(38, GETWINDOWTEXTLENGTH, W16Pascal, 2, u16_GetWindowTextLength)                              \
    X(39, BEGINPAINT, W16Pascal, 6, u16_BeginPaint)                                                \
    X(40, ENDPAINT, W16Pascal, 6, u16_EndPaint)                                                    \
    X(41, CREATEWINDOW, W16Pascal, 30, u16_CreateWindow)                                           \
    X(42, SHOWWINDOW, W16Pascal, 4, u16_ShowWindow)                                                \
    X(45, BRINGWINDOWTOTOP, W16Pascal, 2, u16_BringWindowToTop)                                    \
    X(46, GETPARENT, W16Pascal, 2, u16_GetParent)                                                  \
    X(47, ISWINDOW, W16Pascal, 2, u16_IsWindow)                                                    \
    X(48, ISCHILD, W16Pascal, 4, u16_IsChild)                                                      \
    X(49, ISWINDOWVISIBLE, W16Pascal, 2, u16_IsWindowVisible)                                      \
    X(50, FINDWINDOW, W16Pascal, 8, u16_FindWindow)                                                \
    X(53, DESTROYWINDOW, W16Pascal, 2, u16_DestroyWindow)                                          \
    X(56, MOVEWINDOW, W16Pascal, 12, u16_MoveWindow)                                               \
    X(57, REGISTERCLASS, W16Pascal, 4, u16_RegisterClass)                                          \
    X(58, GETCLASSNAME, W16Pascal, 8, u16_GetClassName)                                            \
    X(59, SETACTIVEWINDOW, W16Pascal, 2, u16_SetActiveWindow)                                      \
    X(60, GETACTIVEWINDOW, W16Pascal, 0, u16_GetActiveWindow)                                      \
    X(66, GETDC, W16Pascal, 2, u16_GetDC)                                                          \
    X(67, GETWINDOWDC, W16Pascal, 2, u16_GetWindowDC)                                              \
    X(68, RELEASEDC, W16Pascal, 4, u16_ReleaseDC)                                                  \
    X(69, SETCURSOR, W16Pascal, 2, u16_SetCursor)                                                  \
    X(72, SETRECT, W16Pascal, 12, u16_SetRect)                                                     \
    X(73, SETRECTEMPTY, W16Pascal, 4, u16_SetRectEmpty)                                            \
    X(74, COPYRECT, W16Pascal, 8, u16_CopyRect)                                                    \
    X(75, ISRECTEMPTY, W16Pascal, 4, u16_IsRectEmpty)                                              \
    X(76, PTINRECT, W16Pascal, 8, u16_PtInRect)                                                    \
    X(77, OFFSETRECT, W16Pascal, 8, u16_OffsetRect)                                                \
    X(78, INFLATERECT, W16Pascal, 8, u16_InflateRect)                                              \
    X(79, INTERSECTRECT, W16Pascal, 12, u16_IntersectRect)                                         \
    X(80, UNIONRECT, W16Pascal, 12, u16_UnionRect)                                                 \
    X(81, FILLRECT, W16Pascal, 8, u16_FillRect)                                                    \
    X(82, INVERTRECT, W16Pascal, 6, u16_InvertRect)                                                \
    X(83, FRAMERECT, W16Pascal, 8, u16_FrameRect)                                                  \
    X(84, DRAWICON, W16Pascal, 8, u16_DrawIcon)                                                    \
    X(85, DRAWTEXT, W16Pascal, 14, u16_DrawText)                                                   \
    X(104, MESSAGEBEEP, W16Pascal, 2, u16_MessageBeep)                                             \
    X(106, GETKEYSTATE, W16Pascal, 2, u16_GetKeyState)                                             \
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
    X(125, INVALIDATERECT, W16Pascal, 8, u16_InvalidateRect)                                       \
    X(127, VALIDATERECT, W16Pascal, 6, u16_ValidateRect)                                           \
    X(133, GETWINDOWWORD, W16Pascal, 4, u16_GetWindowWord)                                         \
    X(134, SETWINDOWWORD, W16Pascal, 6, u16_SetWindowWord)                                         \
    X(135, GETWINDOWLONG, W16Pascal, 4, u16_GetWindowLong)                                         \
    X(136, SETWINDOWLONG, W16Pascal, 8, u16_SetWindowLong)                                         \
    X(150, LOADMENU, W16Pascal, 6, u16_LoadMenu)                                                   \
    X(152, DESTROYMENU, W16Pascal, 2, u16_DestroyMenu)                                             \
    X(154, CHECKMENUITEM, W16Pascal, 6, u16_CheckMenuItem)                                         \
    X(155, ENABLEMENUITEM, W16Pascal, 6, u16_EnableMenuItem)                                       \
    X(157, GETMENU, W16Pascal, 2, u16_GetMenu)                                                     \
    X(158, SETMENU, W16Pascal, 4, u16_SetMenu)                                                     \
    X(159, GETSUBMENU, W16Pascal, 4, u16_GetSubMenu)                                               \
    X(160, DRAWMENUBAR, W16Pascal, 2, u16_DrawMenuBar)                                             \
    X(161, GETMENUSTRING, W16Pascal, 12, u16_GetMenuString)                                        \
    X(173, LOADCURSOR, W16Pascal, 6, u16_LoadCursor)                                               \
    X(174, LOADICON, W16Pascal, 6, u16_LoadIcon)                                                   \
    X(175, LOADBITMAP, W16Pascal, 6, u16_LoadBitmap)                                               \
    X(176, LOADSTRING, W16Pascal, 10, u16_LoadString)                                              \
    X(179, GETSYSTEMMETRICS, W16Pascal, 2, u16_GetSystemMetrics)                                   \
    X(180, GETSYSCOLOR, W16Pascal, 2, u16_GetSysColor)                                             \
    X(190, GETUPDATERECT, W16Pascal, 8, u16_GetUpdateRect)                                         \
    X(192, INSENDMESSAGE, W16Pascal, 0, u16_InSendMessage)                                         \
    X(229, GETTOPWINDOW, W16Pascal, 2, u16_GetTopWindow)                                           \
    X(232, SETWINDOWPOS, W16Pascal, 14, u16_SetWindowPos)                                          \
    X(233, SETPARENT, W16Pascal, 4, u16_SetParent)                                                 \
    X(236, GETCAPTURE, W16Pascal, 0, u16_GetCapture)                                               \
    X(244, EQUALRECT, W16Pascal, 8, u16_EqualRect)                                                 \
    X(250, GETMENUSTATE, W16Pascal, 6, u16_GetMenuState)                                           \
    X(262, GETWINDOW, W16Pascal, 4, u16_GetWindow)                                                 \
    X(263, GETMENUITEMCOUNT, W16Pascal, 2, u16_GetMenuItemCount)                                   \
    X(264, GETMENUITEMID, W16Pascal, 4, u16_GetMenuItemID)                                         \
    X(272, ISZOOMED, W16Pascal, 2, u16_IsZoomed)                                                   \
    X(277, GETDLGCTRLID, W16Pascal, 2, u16_GetDlgCtrlID)                                           \
    X(282, SELECTPALETTE, W16Pascal, 6, u16_SelectPalette)                                         \
    X(283, REALIZEPALETTE, W16Pascal, 2, u16_RealizePalette)                                       \
    X(286, GETDESKTOPWINDOW, W16Pascal, 0, u16_GetDesktopWindow)                                   \
    X(373, SUBTRACTRECT, W16Pascal, 12, u16_SubtractRect)                                          \
    X(404, GETCLASSINFO, W16Pascal, 10, u16_GetClassInfo)                                          \
    X(420, _WSPRINTF, W16Cdecl, 0, u16_wsprintf)                                                   \
    X(421, WVSPRINTF, W16Pascal, 12, u16_wvsprintf)                                                \
    X(430, LSTRCMP, W16Pascal, 8, u16_lstrcmp)                                                     \
    X(431, ANSIUPPER, W16Pascal, 4, u16_AnsiUpper)                                                 \
    X(432, ANSILOWER, W16Pascal, 4, u16_AnsiLower)                                                 \
    X(437, ANSIUPPERBUFF, W16Pascal, 6, u16_AnsiUpperBuff)                                         \
    X(438, ANSILOWERBUFF, W16Pascal, 6, u16_AnsiLowerBuff)                                         \
    X(452, CREATEWINDOWEX, W16Pascal, 34, u16_CreateWindowEx)                                      \
    X(457, DESTROYICON, W16Pascal, 2, u16_DestroyIcon)                                             \
    X(458, DESTROYCURSOR, W16Pascal, 2, u16_DestroyCursor)                                         \
    X(471, LSTRCMPI, W16Pascal, 8, u16_lstrcmpi)                                                   \
    X(472, ANSINEXT, W16Pascal, 4, u16_AnsiNext)                                                   \
    X(473, ANSIPREV, W16Pascal, 8, u16_AnsiPrev)

#endif /* _W16HOST_U16_REGISTRY_H_ */
