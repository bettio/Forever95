/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _USER32_H_
#define _USER32_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "abi.h"
#include "gui_scrollbar.h"
#include "user32_abi.h"
#include "user32_registry.h"

/*
 * The USER32 exports that have a body, which the syscall table is built from.
 * An export with none is refused at the gate like an unknown ID;
 * DispatchMessageA and IsDialogMessageA never need one, since they run in
 * USER32's own code.
 */
#define USER32_BODIES(X)                                                                           \
    X(RegisterClassA)                                                                              \
    X(CreateWindowExA)                                                                             \
    X(ShowWindow)                                                                                  \
    X(UpdateWindow)                                                                                \
    X(DestroyWindow)                                                                               \
    X(GetMessageA)                                                                                 \
    X(TranslateMessage)                                                                            \
    X(PostQuitMessage)                                                                             \
    X(DefWindowProcA)                                                                              \
    X(GetClientRect)                                                                               \
    X(BeginPaint)                                                                                  \
    X(EndPaint)                                                                                    \
    X(SetTimer)                                                                                    \
    X(KillTimer)                                                                                   \
    X(LoadCursorA)                                                                                 \
    X(PostMessageA)                                                                                \
    X(InvalidateRect)                                                                              \
    X(IsWindow)                                                                                    \
    X(GetWindowRect)                                                                               \
    X(GetTopWindow)                                                                                \
    X(MoveWindow)                                                                                  \
    X(SetWindowTextA)                                                                              \
    X(mouse_event)                                                                                 \
    X(GetFocus)                                                                                    \
    X(SetFocus)                                                                                    \
    X(GetKeyState)                                                                                 \
    X(keybd_event)                                                                                 \
    X(GetWindowTextA)                                                                              \
    X(GetDC)                                                                                       \
    X(ReleaseDC)                                                                                   \
    X(GetWindowDC)                                                                                 \
    X(GetCaretPos)                                                                                 \
    X(SendMessageA)                                                                                \
    X(PeekMessageA)                                                                                \
    X(GetActiveWindow)                                                                             \
    X(GetCapture)                                                                                  \
    X(SetCapture)                                                                                  \
    X(ReleaseCapture)                                                                              \
    X(GetDlgCtrlID)                                                                                \
    X(GetDesktopWindow)                                                                            \
    X(GetUpdateRect)                                                                               \
    X(ClientToScreen)                                                                              \
    X(ScreenToClient)                                                                              \
    X(GetClassInfoA)                                                                               \
    X(GetSystemMetrics)                                                                            \
    X(GetSysColor)                                                                                 \
    X(GetSysColorBrush)                                                                            \
    X(AdjustWindowRect)                                                                            \
    X(LoadStringA)                                                                                 \
    X(LoadIconA)                                                                                   \
    X(LoadAcceleratorsA)                                                                           \
    X(TranslateAcceleratorA)                                                                       \
    X(LoadMenuA)                                                                                   \
    X(GetMenu)                                                                                     \
    X(GetSubMenu)                                                                                  \
    X(CheckMenuItem)                                                                               \
    X(EnableMenuItem)                                                                              \
    X(DestroyMenu)                                                                                 \
    X(IsIconic)                                                                                    \
    X(SetRect)                                                                                     \
    X(RegisterClassExA)                                                                            \
    X(CreateDialogParamA)                                                                          \
    X(MapDialogRect)                                                                               \
    X(GetDlgItem)                                                                                  \
    X(SetDlgItemTextA)                                                                             \
    X(CheckRadioButton)                                                                            \
    X(CheckDlgButton)                                                                              \
    X(FillRect)                                                                                    \
    X(CharUpperA)                                                                                  \
    X(MessageBeep)                                                                                 \
    X(SetCursor)                                                                                   \
    X(ShowCursor)                                                                                  \
    X(WinHelpA)                                                                                    \
    X(OpenClipboard)                                                                               \
    X(CloseClipboard)                                                                              \
    X(IsClipboardFormatAvailable)                                                                  \
    X(GetClipboardData)                                                                            \
    X(DrawEdge)                                                                                    \
    X(DrawFrameControl)                                                                            \
    X(SetWindowPos)                                                                                \
    X(EnableWindow)                                                                                \
    X(TrackPopupMenuEx)                                                                            \
    X(MessageBoxA)                                                                                 \
    X(MessageBoxExA)                                                                               \
    X(MessageBoxW)                                                                                 \
    X(CharNextA)                                                                                   \
    X(CharPrevA)                                                                                   \
    X(RegisterWindowMessageA)                                                                      \
    X(wvsprintfA)                                                                                  \
    X(GetWindowLongA)                                                                              \
    X(SetWindowLongA)                                                                              \
    X(SendDlgItemMessageA)                                                                         \
    X(GetDlgItemTextA)                                                                             \
    X(GetCursorPos)                                                                                \
    X(ChildWindowFromPoint)                                                                        \
    X(GetLastActivePopup)                                                                          \
    X(SetForegroundWindow)                                                                         \
    X(TabbedTextOutA)                                                                              \
    X(GetSystemMenu)                                                                               \
    X(EndDialog)                                                                                   \
    X(SetScrollInfo)                                                                               \
    X(GetScrollInfo)                                                                               \
    X(SetScrollPos)                                                                                \
    X(GetScrollPos)                                                                                \
    X(SetScrollRange)                                                                              \
    X(GetScrollRange)                                                                              \
    X(ShowScrollBar)                                                                               \
    X(EnableScrollBar)                                                                             \
    X(GetDoubleClickTime)                                                                          \
    X(IsZoomed)                                                                                    \
    X(EmptyClipboard)                                                                              \
    X(SetClipboardData)                                                                            \
    X(GetClipboardOwner)                                                                           \
    X(CountClipboardFormats)                                                                       \
    X(EnumClipboardFormats)                                                                        \
    X(GetClassNameA)                                                                               \
    X(GetWindow)                                                                                   \
    X(IsWindowEnabled)                                                                             \
    X(IsWindowVisible)                                                                             \
    X(PtInRect)                                                                                    \
    X(GetMenuItemCount)                                                                            \
    X(GetMenuItemID)                                                                               \
    X(GetMenuState)                                                                                \
    X(GetMenuStringA)                                                                              \
    X(DialogBoxParamA)                                                                             \
    X(DefDlgProcA)                                                                                 \
    X(GetDlgItemInt)                                                                               \
    X(SetDlgItemInt)                                                                               \
    X(IsDlgButtonChecked)                                                                          \
    X(GetNextDlgTabItem)                                                                           \
    X(SetRectEmpty)                                                                                \
    X(CopyRect)                                                                                    \
    X(InflateRect)                                                                                 \
    X(OffsetRect)                                                                                  \
    X(IsRectEmpty)                                                                                 \
    X(EqualRect)                                                                                   \
    X(IntersectRect)                                                                               \
    X(UnionRect)                                                                                   \
    X(SubtractRect)                                                                                \
    X(CharLowerA)                                                                                  \
    X(CharUpperBuffA)                                                                              \
    X(GetParent)                                                                                   \
    X(IsChild)                                                                                     \
    X(GetWindowTextLengthA)                                                                        \
    X(FindWindowA)                                                                                 \
    X(MapWindowPoints)                                                                             \
    X(WindowFromPoint)                                                                             \
    X(GetWindowThreadProcessId)                                                                    \
    X(GetForegroundWindow)                                                                         \
    X(SetActiveWindow)                                                                             \
    X(BringWindowToTop)                                                                            \
    X(EnumWindows)                                                                                 \
    X(EnumChildWindows)                                                                            \
    X(GetClassLongA)                                                                               \
    X(SetClassLongA)                                                                               \
    X(SetPropA)                                                                                    \
    X(GetPropA)                                                                                    \
    X(RemovePropA)                                                                                 \
    X(GetWindowPlacement)                                                                          \
    X(SetWindowPlacement)                                                                          \
    X(GetMessagePos)                                                                               \
    X(GetMessageTime)                                                                              \
    X(CreateMenu)                                                                                  \
    X(CreatePopupMenu)                                                                             \
    X(AppendMenuA)                                                                                 \
    X(InsertMenuA)                                                                                 \
    X(ModifyMenuA)                                                                                 \
    X(DeleteMenu)                                                                                  \
    X(RemoveMenu)                                                                                  \
    X(SetMenu)                                                                                     \
    X(DrawMenuBar)                                                                                 \
    X(IsMenu)                                                                                      \
    X(GetMenuItemInfoA)                                                                            \
    X(SetMenuDefaultItem)                                                                          \
    X(DrawTextA)                                                                                   \
    X(DrawFocusRect)                                                                               \
    X(FrameRect)                                                                                   \
    X(InvertRect)                                                                                  \
    X(CreateCaret)                                                                                 \
    X(DestroyCaret)                                                                                \
    X(ShowCaret)                                                                                   \
    X(HideCaret)                                                                                   \
    X(SetCaretPos)                                                                                 \
    X(GetCaretBlinkTime)                                                                           \
    X(SetCaretBlinkTime)                                                                           \
    X(ValidateRect)                                                                                \
    X(RedrawWindow)                                                                                \
    X(ScrollWindowEx)                                                                              \
    X(ScrollWindow)                                                                                \
    X(BeginDeferWindowPos)                                                                         \
    X(DeferWindowPos)                                                                              \
    X(EndDeferWindowPos)                                                                           \
    X(CreateDialogIndirectParamA)                                                                  \
    X(DialogBoxIndirectParamA)                                                                     \
    X(GetNextDlgGroupItem)                                                                         \
    X(SystemParametersInfoA)                                                                       \
    X(SwitchToThisWindow)                                                                          \
    X(SetCursorPos)                                                                                \
    X(RegisterClipboardFormatA)                                                                    \
    X(LoadBitmapA)                                                                                 \
    X(GetDialogBaseUnits)                                                                          \
    X(InvalidateRgn)                                                                               \
    X(ValidateRgn)                                                                                 \
    X(GetUpdateRgn)                                                                                \
    X(GetDCEx)                                                                                     \
    X(LoadImageA)                                                                                  \
    X(CopyImage)                                                                                   \
    X(CreateIconIndirect)                                                                          \
    X(CreateIcon)                                                                                  \
    X(GetIconInfo)                                                                                 \
    X(DestroyIcon)                                                                                 \
    X(DestroyCursor)                                                                               \
    X(DrawIcon)                                                                                    \
    X(DrawIconEx)                                                                                  \
    X(GetCursor)                                                                                   \
    X(FlashWindow)                                                                                 \
    X(GetKeyboardState)                                                                            \
    X(SetKeyboardState)                                                                            \
    X(GetAsyncKeyState)                                                                            \
    X(GetKeyboardLayout)                                                                           \
    X(GetKeyboardLayoutNameA)                                                                      \
    X(GetKeyboardType)                                                                             \
    X(MapVirtualKeyA)                                                                              \
    X(GetKeyNameTextA)                                                                             \
    X(SetLastErrorEx)                                                                              \
    X(SendNotifyMessageA)                                                                          \
    X(TrackPopupMenu)                                                                              \
    X(AdjustWindowRectEx)                                                                          \
    X(DrawTextExA)                                                                                 \
    X(SetWindowsHookExA)                                                                           \
    X(UnhookWindowsHookEx)                                                                         \
    X(CallNextHookEx)                                                                              \
    X(CallMsgFilterA)                                                                              \
    X(GrayStringA)                                                                                 \
    X(SetParent)                                                                                   \
    X(SendMessageTimeoutA)                                                                         \
    X(InSendMessage)                                                                               \
    X(CloseWindow)                                                                                 \
    X(CascadeWindows)                                                                              \
    X(TileWindows)                                                                                 \
    X(ArrangeIconicWindows)                                                                        \
    X(ExitWindowsEx)                                                                               \
    X(DrawAnimatedRects)                                                                           \
    X(CharToOemA)                                                                                  \
    X(EnumThreadWindows)                                                                           \
    X(DlgDirListA)                                                                                 \
    X(DdeInitializeA)                                                                              \
    X(DdeCreateStringHandleA)                                                                      \
    X(DdeFreeStringHandle)                                                                         \
    X(DdeConnect)                                                                                  \
    X(DdeClientTransaction)                                                                        \
    X(DdeFreeDataHandle)                                                                           \
    X(DdeDisconnect)                                                                               \
    X(DdeGetLastError)                                                                             \
    X(DdeUninitialize)                                                                             \
    X(DdeQueryStringA)                                                                             \
    X(PackDDElParam)                                                                               \
    X(UnpackDDElParam)                                                                             \
    X(FreeDDElParam)                                                                               \
    X(LoadMenuIndirectA)                                                                           \
    X(InsertMenuItemA)                                                                             \
    X(SetMenuItemInfoA)                                                                            \
    X(GetMenuDefaultItem)                                                                          \
    X(CheckMenuRadioItem)                                                                          \
    X(SetMenuItemBitmaps)                                                                          \
    X(GetMenuCheckMarkDimensions)                                                                  \
    X(GetMenuContextHelpId)                                                                        \
    X(SetMenuContextHelpId)                                                                        \
    X(GetMenuItemRect)                                                                             \
    X(MenuItemFromPoint)                                                                           \
    X(HiliteMenuItem)                                                                              \
    X(VkKeyScanA)                                                                                  \
    X(WaitForInputIdle)                                                                            \
    X(GetQueueStatus)                                                                              \
    X(MsgWaitForMultipleObjects)                                                                   \
    X(DdeGetData)                                                                                  \
    X(SetDoubleClickTime)                                                                          \
    X(FindWindowExA)                                                                               \
    X(LockWindowUpdate)                                                                            \
    X(CharLowerBuffA)                                                                              \
    X(OemToCharA)                                                                                  \
    X(GetTabbedTextExtentA)                                                                        \
    X(CopyAcceleratorTableA)                                                                       \
    X(PostThreadMessageA)                                                                          \
    X(WaitMessage)                                                                                 \
    X(SetMessageQueue)                                                                             \
    X(ReuseDDElParam)                                                                              \
    X(ShowOwnedPopups)                                                                             \
    X(ClipCursor)                                                                                  \
    X(DefFrameProcA)                                                                               \
    X(DefMDIChildProcA)                                                                            \
    X(TranslateMDISysAccel)                                                                        \
    X(GetClipboardFormatNameA)                                                                     \
    X(PaintDesktop)                                                                                \
    X(CharToOemBuffA)                                                                              \
    X(OemToCharBuffA)                                                                              \
    X(GetMessageExtraInfo)                                                                         \
    X(SetMessageExtraInfo)                                                                         \
    X(UnregisterClassA)                                                                            \
    X(ScrollDC)                                                                                    \
    X(GetWindowWord)                                                                               \
    X(SetWindowWord)                                                                               \
    X(ActivateKeyboardLayout)                                                                      \
    X(GetKeyboardLayoutList)                                                                       \
    X(ChangeClipboardChain)                                                                        \
    X(SetClipboardViewer)                                                                          \
    X(CreateAcceleratorTableA)                                                                     \
    X(ChangeDisplaySettingsA)                                                                      \
    X(EnumDisplaySettingsA)                                                                        \
    X(LoadStringW)                                                                                 \
    X(wsprintfW)                                                                                   \
    X(LoadCursorFromFileA)                                                                         \
    X(CopyIcon)                                                                                    \
    X(WindowFromDC)                                                                                \
    X(SetWindowContextHelpId)                                                                      \
    X(GetWindowContextHelpId)                                                                      \
    X(DrawTextW)                                                                                   \
    X(RegisterHotKey)                                                                              \
    X(UnregisterHotKey)                                                                            \
    X(AttachThreadInput)                                                                           \
    X(IsCharLowerA)                                                                                \
    X(IsCharAlphaNumericA)                                                                         \
    X(CreateMDIWindowA)                                                                            \
    X(GetWindowTextW)                                                                              \
    X(GetWindowTextLengthW)                                                                        \
    X(SetWindowTextW)                                                                              \
    X(SetDlgItemTextW)                                                                             \
    X(SendMessageW)                                                                                \
    X(DialogBoxParamW)                                                                             \
    X(CreateDialogParamW)                                                                          \
    X(SetWindowRgn)                                                                                \
    X(GetWindowRgn)                                                                                \
    X(DrawCaptionTempA)                                                                            \
    X(SetSysColors)                                                                                \
    X(ChildWindowFromPointEx)                                                                      \
    X(CharLowerBuffW)                                                                              \
    X(CharUpperBuffW)                                                                              \
    X(DispatchMessageW)                                                                            \
    X(FindWindowW)                                                                                 \
    X(GetMessageW)                                                                                 \
    X(PeekMessageW)                                                                                \
    X(PostMessageW)                                                                                \
    X(SetWindowsHookExW)                                                                           \
    X(VkKeyScanW)                                                                                  \
    X(CreateCursor)                                                                                \
    X(IsWindowUnicode)                                                                             \
    X(DdeAbandonTransaction)                                                                       \
    X(DdeCmpStringHandles)                                                                         \
    X(DdeCreateDataHandle)                                                                         \
    X(DdeNameService)                                                                              \
    X(DdePostAdvise)                                                                               \
    X(DdeQueryConvInfo)                                                                            \
    X(DdeSetUserHandle)                                                                            \
    X(IsCharAlphaA)                                                                                \
    X(ToAscii)                                                                                     \
    X(DestroyAcceleratorTable)                                                                     \
    X(GetClassInfoExA)                                                                             \
    X(MessageBoxIndirectA)                                                                         \
    X(EnumPropsA)                                                                                  \
    X(EnumPropsExA)

DWORD WINAPI u32_RegisterClassA(const WNDCLASSA *lpWndClass);
DWORD WINAPI u32_LoadCursorFromFileA(const char *lpFileName);
DWORD WINAPI u32_CreateWindowExA(DWORD dwExStyle, const char *lpClassName, const char *lpWindowName,
                                 DWORD dwStyle, LONG X, LONG Y, LONG nWidth, LONG nHeight,
                                 DWORD hWndParent, DWORD hMenu, DWORD hInstance, DWORD lpParam);
BOOL WINAPI u32_ShowWindow(DWORD hWnd, LONG nCmdShow);
BOOL WINAPI u32_UpdateWindow(DWORD hWnd);
BOOL WINAPI u32_DestroyWindow(DWORD hWnd);
LONG WINAPI u32_GetMessageA(MSG *lpMsg, DWORD hWnd, DWORD wMsgFilterMin, DWORD wMsgFilterMax);

BOOL WINAPI u32_PeekMessageA(MSG *lpMsg, DWORD hWnd, DWORD wMsgFilterMin, DWORD wMsgFilterMax,
                             DWORD wRemoveMsg);
DWORD WINAPI u32_GetActiveWindow(void);
DWORD WINAPI u32_GetCapture(void);
DWORD WINAPI u32_SetCapture(DWORD hWnd);
BOOL WINAPI u32_ReleaseCapture(void);
LONG WINAPI u32_GetDlgCtrlID(DWORD hWnd);
DWORD WINAPI u32_GetDesktopWindow(void);
BOOL WINAPI u32_GetUpdateRect(DWORD hWnd, RECT *lpRect, BOOL bErase);
BOOL WINAPI u32_ClientToScreen(DWORD hWnd, POINT *lpPoint);
BOOL WINAPI u32_ScreenToClient(DWORD hWnd, POINT *lpPoint);
BOOL WINAPI u32_GetClassInfoA(DWORD hInstance, const char *lpClassName, WNDCLASSA *lpWndClass);
BOOL WINAPI u32_GetClassInfoExA(DWORD hInstance, const char *lpszClass, WNDCLASSEXA *lpwcx);
LONG WINAPI u32_GetSystemMetrics(LONG nIndex);
DWORD WINAPI u32_GetSysColor(LONG nIndex);
DWORD WINAPI u32_GetSysColorBrush(LONG nIndex);
BOOL WINAPI u32_SetSysColors(LONG cElements, const LONG *lpaElements, const DWORD *lpaRgbValues);
BOOL WINAPI u32_LockWindowUpdate(DWORD hWndLock);
BOOL WINAPI u32_AdjustWindowRect(RECT *lpRect, DWORD dwStyle, BOOL bMenu);
BOOL WINAPI u32_AdjustWindowRectEx(RECT *lpRect, DWORD dwStyle, BOOL bMenu, DWORD dwExStyle);
LONG WINAPI u32_LoadStringA(DWORD hInstance, DWORD uID, char *lpBuffer, LONG cchBufferMax);
DWORD WINAPI u32_LoadIconA(DWORD hInstance, const char *lpIconName);
DWORD WINAPI u32_LoadBitmapA(DWORD hInstance, const char *lpBitmapName);
LONG WINAPI u32_GetDialogBaseUnits(void);
BOOL WINAPI u32_InvalidateRgn(DWORD hWnd, DWORD hRgn, BOOL bErase);
BOOL WINAPI u32_ValidateRgn(DWORD hWnd, DWORD hRgn);
LONG WINAPI u32_GetUpdateRgn(DWORD hWnd, DWORD hRgn, BOOL bErase);
DWORD WINAPI u32_GetDCEx(DWORD hWnd, DWORD hrgnClip, DWORD flags);
DWORD WINAPI u32_LoadImageA(DWORD hInst, const char *name, DWORD type, LONG cx, LONG cy,
                            DWORD fuLoad);
DWORD WINAPI u32_CopyImage(DWORD h, DWORD type, LONG cx, LONG cy, DWORD flags);
DWORD WINAPI u32_CopyIcon(DWORD hIcon);
DWORD WINAPI u32_CreateIconIndirect(const ICONINFO *piconinfo);
DWORD WINAPI u32_CreateIcon(DWORD hInstance, LONG nWidth, LONG nHeight, DWORD cPlanes,
                            DWORD cBitsPixel, const uint8_t *lpbANDbits, const uint8_t *lpbXORbits);
DWORD WINAPI u32_CreateCursor(DWORD hInst, LONG xHotSpot, LONG yHotSpot, LONG nWidth, LONG nHeight,
                              const uint8_t *pvANDPlane, const uint8_t *pvXORPlane);
BOOL WINAPI u32_GetIconInfo(DWORD hIcon, ICONINFO *piconinfo);
BOOL WINAPI u32_DestroyIcon(DWORD hIcon);
BOOL WINAPI u32_DestroyCursor(DWORD hCursor);
BOOL WINAPI u32_DrawIcon(DWORD hDC, LONG X, LONG Y, DWORD hIcon);
DWORD WINAPI u32_GetCursor(void);
BOOL WINAPI u32_DrawIconEx(DWORD hdc, LONG xLeft, LONG yTop, DWORD hIcon, LONG cxWidth,
                           LONG cyWidth, DWORD istepIfAniCur, DWORD hbrFlickerFreeDraw,
                           DWORD diFlags);
DWORD WINAPI u32_LoadAcceleratorsA(DWORD hInstance, const char *lpTableName);
BOOL WINAPI u32_TranslateAcceleratorA(DWORD hWnd, DWORD hAccTable, const MSG *lpMsg);
DWORD WINAPI u32_LoadMenuA(DWORD hInstance, const char *lpMenuName);
DWORD WINAPI u32_GetMenu(DWORD hWnd);
DWORD WINAPI u32_GetSubMenu(DWORD hMenu, LONG nPos);
DWORD WINAPI u32_CheckMenuItem(DWORD hMenu, DWORD uIDCheckItem, DWORD uCheck);
BOOL WINAPI u32_EnableMenuItem(DWORD hMenu, DWORD uIDEnableItem, DWORD uEnable);
LONG WINAPI u32_GetMenuItemCount(DWORD hMenu);
DWORD WINAPI u32_GetMenuItemID(DWORD hMenu, LONG nPos);
DWORD WINAPI u32_GetMenuState(DWORD hMenu, DWORD uId, DWORD uFlags);
LONG WINAPI u32_GetMenuStringA(DWORD hMenu, DWORD uIDItem, char *lpString, LONG nMaxCount,
                               DWORD uFlag);
BOOL WINAPI u32_DestroyMenu(DWORD hMenu);
BOOL WINAPI u32_IsIconic(DWORD hWnd);
BOOL WINAPI u32_SetRect(RECT *lprc, LONG xLeft, LONG yTop, LONG xRight, LONG yBottom);
DWORD WINAPI u32_RegisterClassExA(const WNDCLASSEXA *lpWndClass);
DWORD WINAPI u32_CreateDialogParamA(DWORD hInstance, const char *lpTemplateName, DWORD hWndParent,
                                    DWORD lpDialogFunc, DWORD dwInitParam);
BOOL WINAPI u32_MapDialogRect(DWORD hDlg, RECT *lpRect);
DWORD WINAPI u32_GetDlgItem(DWORD hDlg, LONG nIDDlgItem);
BOOL WINAPI u32_SetDlgItemTextA(DWORD hDlg, LONG nIDDlgItem, const char *lpString);
BOOL WINAPI u32_CheckRadioButton(DWORD hDlg, LONG nIDFirstButton, LONG nIDLastButton,
                                 LONG nIDCheckButton);
BOOL WINAPI u32_CheckDlgButton(DWORD hDlg, LONG nIDButton, DWORD uCheck);
LONG WINAPI u32_FillRect(DWORD hDC, const RECT *lprc, DWORD hbr);
char *WINAPI u32_CharUpperA(char *lpsz);
BOOL WINAPI u32_IsCharLowerA(DWORD ch);
BOOL WINAPI u32_IsCharAlphaNumericA(DWORD ch);
BOOL WINAPI u32_IsCharAlphaA(DWORD ch);
BOOL WINAPI u32_MessageBeep(DWORD uType);
DWORD WINAPI u32_SetCursor(DWORD hCursor);
LONG WINAPI u32_ShowCursor(BOOL bShow);
BOOL WINAPI u32_WinHelpA(DWORD hWndMain, const char *lpszHelp, DWORD uCommand, DWORD dwData);
BOOL WINAPI u32_OpenClipboard(DWORD hWndNewOwner);
BOOL WINAPI u32_CloseClipboard(void);
BOOL WINAPI u32_IsClipboardFormatAvailable(DWORD format);
DWORD WINAPI u32_GetClipboardData(DWORD uFormat);
BOOL WINAPI u32_DrawEdge(DWORD hdc, RECT *qrc, DWORD edge, DWORD grfFlags);
BOOL WINAPI u32_DrawFrameControl(DWORD hdc, RECT *lprc, DWORD uType, DWORD uState);
BOOL WINAPI u32_SetWindowPos(DWORD hWnd, DWORD hWndInsertAfter, LONG X, LONG Y, LONG cx, LONG cy,
                             DWORD uFlags);
BOOL WINAPI u32_EnableWindow(DWORD hWnd, BOOL bEnable);

BOOL WINAPI u32_FlashWindow(DWORD hWnd, BOOL bInvert);
BOOL WINAPI u32_GetKeyboardState(BYTE *lpKeyState);
BOOL WINAPI u32_SetKeyboardState(const BYTE *lpKeyState);
LONG WINAPI u32_GetAsyncKeyState(LONG vKey);
DWORD WINAPI u32_GetKeyboardLayout(DWORD idThread);
BOOL WINAPI u32_GetKeyboardLayoutNameA(char *pwszKLID);
LONG WINAPI u32_GetKeyboardType(LONG nTypeFlag);
DWORD WINAPI u32_MapVirtualKeyA(DWORD uCode, DWORD uMapType);
LONG WINAPI u32_GetKeyNameTextA(LONG lParam, char *lpString, LONG nSize);
void WINAPI u32_SetLastErrorEx(DWORD dwErrCode, DWORD dwType);
BOOL WINAPI u32_SendNotifyMessageA(DWORD hWnd, DWORD Msg, DWORD wParam, DWORD lParam);
BOOL WINAPI u32_TrackPopupMenu(DWORD hMenu, DWORD uFlags, LONG x, LONG y, LONG nReserved,
                               DWORD hWnd, const RECT *prcRect);
LONG WINAPI u32_MessageBoxA(DWORD hWnd, const char *lpText, const char *lpCaption, DWORD uType);

LONG WINAPI u32_MessageBoxW(DWORD hWnd, const WCHAR *lpText, const WCHAR *lpCaption, DWORD uType);
LONG WINAPI u32_MessageBoxIndirectA(const MSGBOXPARAMSA *lpMsgBoxParams);
LONG WINAPI u32_MessageBoxExA(DWORD hWnd, const char *lpText, const char *lpCaption, DWORD uType,
                              DWORD wLanguageId);

char *WINAPI u32_CharNextA(const char *lpsz);

char *WINAPI u32_CharPrevA(const char *lpszStart, const char *lpszCurrent);

UINT WINAPI u32_RegisterWindowMessageA(const char *lpString);

int WINAPI u32_wvsprintfA(char *lpOutput, const char *lpFmt, const DWORD *arglist);

DWORD WINAPI u32_GetWindowLongA(DWORD hWnd, LONG nIndex);

DWORD WINAPI u32_SetWindowLongA(DWORD hWnd, LONG nIndex, DWORD dwNewLong);

DWORD WINAPI u32_SendDlgItemMessageA(DWORD hDlg, LONG nIDDlgItem, DWORD Msg, DWORD wParam,
                                     DWORD lParam);

LONG WINAPI u32_GetDlgItemTextA(DWORD hDlg, LONG nIDDlgItem, char *lpString, LONG nMaxCount);

BOOL WINAPI u32_GetCursorPos(POINT *lpPoint);

DWORD WINAPI u32_ChildWindowFromPoint(DWORD hWndParent, LONG x, LONG y);
DWORD WINAPI u32_ChildWindowFromPointEx(DWORD hWndParent, LONG x, LONG y, DWORD uFlags);

DWORD WINAPI u32_GetLastActivePopup(DWORD hWnd);

BOOL WINAPI u32_SetForegroundWindow(DWORD hWnd);

DWORD WINAPI u32_TabbedTextOutA(DWORD hDC, LONG X, LONG Y, const char *lpString, LONG nCount,
                                LONG nTabPositions, const LONG *lpnTabStopPositions,
                                LONG nTabOrigin);

DWORD WINAPI u32_GetSystemMenu(DWORD hWnd, BOOL bRevert);

BOOL WINAPI u32_EndDialog(DWORD hDlg, LONG nResult);
LONG WINAPI u32_DialogBoxParamA(DWORD hInstance, const char *lpTemplateName, DWORD hWndParent,
                                DWORD lpDialogFunc, DWORD dwInitParam);
DWORD WINAPI u32_DefDlgProcA(DWORD hDlg, DWORD Msg, DWORD wParam, DWORD lParam);
UINT WINAPI u32_GetDlgItemInt(DWORD hDlg, LONG nIDDlgItem, BOOL *lpTranslated, BOOL bSigned);
BOOL WINAPI u32_SetDlgItemInt(DWORD hDlg, LONG nIDDlgItem, UINT uValue, BOOL bSigned);
UINT WINAPI u32_IsDlgButtonChecked(DWORD hDlg, LONG nIDButton);
DWORD WINAPI u32_GetNextDlgTabItem(DWORD hDlg, DWORD hCtl, BOOL bPrevious);
BOOL WINAPI u32_SetRectEmpty(RECT *lprc);
BOOL WINAPI u32_CopyRect(RECT *lprcDst, const RECT *lprcSrc);
BOOL WINAPI u32_InflateRect(RECT *lprc, LONG dx, LONG dy);
BOOL WINAPI u32_OffsetRect(RECT *lprc, LONG dx, LONG dy);
BOOL WINAPI u32_IsRectEmpty(const RECT *lprc);
BOOL WINAPI u32_EqualRect(const RECT *lprc1, const RECT *lprc2);
BOOL WINAPI u32_IntersectRect(RECT *lprcDst, const RECT *lprcSrc1, const RECT *lprcSrc2);
BOOL WINAPI u32_UnionRect(RECT *lprcDst, const RECT *lprcSrc1, const RECT *lprcSrc2);
BOOL WINAPI u32_SubtractRect(RECT *lprcDst, const RECT *lprcSrc1, const RECT *lprcSrc2);
char *WINAPI u32_CharLowerA(char *lpsz);
DWORD WINAPI u32_CharUpperBuffA(char *lpsz, DWORD cchLength);
DWORD WINAPI u32_CharLowerBuffA(char *lpsz, DWORD cchLength);
BOOL WINAPI u32_CharToOemA(const char *lpszSrc, char *lpszDst);
BOOL WINAPI u32_OemToCharA(const char *lpszSrc, char *lpszDst);
DWORD WINAPI u32_GetTabbedTextExtentA(DWORD hDC, const char *lpString, LONG nCount,
                                      LONG nTabPositions, const LONG *lpnTabStopPositions);
LONG WINAPI u32_CopyAcceleratorTableA(DWORD hAccelSrc, void *lpAccelDst, LONG cAccelEntries);
DWORD WINAPI u32_CreateAcceleratorTableA(const void *lpaccl, LONG cEntries);
BOOL WINAPI u32_DestroyAcceleratorTable(DWORD hAccel);
LONG WINAPI u32_ChangeDisplaySettingsA(const void *lpDevMode, DWORD dwFlags);
BOOL WINAPI u32_EnumDisplaySettingsA(const char *lpszDeviceName, DWORD iModeNum, void *lpDevMode);
BOOL WINAPI u32_PostThreadMessageA(DWORD idThread, DWORD Msg, DWORD wParam, DWORD lParam);
LONG WINAPI u32_SetWindowRgn(DWORD hWnd, DWORD hRgn, BOOL bRedraw);
LONG WINAPI u32_GetWindowRgn(DWORD hWnd, DWORD hRgn);
BOOL WINAPI u32_RegisterHotKey(DWORD hWnd, LONG id, UINT fsModifiers, UINT vk);
BOOL WINAPI u32_UnregisterHotKey(DWORD hWnd, LONG id);
BOOL WINAPI u32_AttachThreadInput(DWORD idAttach, DWORD idAttachTo, BOOL fAttach);
BOOL WINAPI u32_WaitMessage(void);
BOOL WINAPI u32_SetMessageQueue(LONG cMessagesMax);
DWORD WINAPI u32_ReuseDDElParam(DWORD lParam, DWORD msgIn, DWORD msgOut, DWORD uiLo, DWORD uiHi);
BOOL WINAPI u32_ShowOwnedPopups(DWORD hWnd, BOOL fShow);
BOOL WINAPI u32_ClipCursor(const RECT *lpRect);
LONG WINAPI u32_DefFrameProcA(DWORD hWnd, DWORD hWndMDIClient, DWORD uMsg, DWORD wParam,
                              LONG lParam);
LONG WINAPI u32_DefMDIChildProcA(DWORD hWnd, DWORD uMsg, DWORD wParam, LONG lParam);
BOOL WINAPI u32_TranslateMDISysAccel(DWORD hWndClient, const MSG *lpMsg);
DWORD WINAPI u32_CreateMDIWindowA(const char *lpClassName, const char *lpWindowName, DWORD dwStyle,
                                  LONG X, LONG Y, LONG nWidth, LONG nHeight, DWORD hWndParent,
                                  DWORD hInstance, LONG lParam);
DWORD WINAPI u32_GetParent(DWORD hWnd);
BOOL WINAPI u32_IsChild(DWORD hWndParent, DWORD hWnd);
LONG WINAPI u32_GetWindowTextLengthA(DWORD hWnd);
DWORD WINAPI u32_FindWindowA(const char *lpClassName, const char *lpWindowName);
DWORD WINAPI u32_FindWindowExA(DWORD hwndParent, DWORD hwndChildAfter, const char *lpszClass,
                               const char *lpszWindow);
LONG WINAPI u32_MapWindowPoints(DWORD hWndFrom, DWORD hWndTo, POINT *lpPoints, DWORD cPoints);
DWORD WINAPI u32_WindowFromPoint(LONG x, LONG y);
DWORD WINAPI u32_WindowFromDC(DWORD hDC);
BOOL WINAPI u32_SetWindowContextHelpId(DWORD hWnd, DWORD dwContextHelpId);
DWORD WINAPI u32_GetWindowContextHelpId(DWORD hWnd);
DWORD WINAPI u32_GetWindowThreadProcessId(DWORD hWnd, DWORD *lpdwProcessId);
DWORD WINAPI u32_GetForegroundWindow(void);
DWORD WINAPI u32_SetActiveWindow(DWORD hWnd);
BOOL WINAPI u32_BringWindowToTop(DWORD hWnd);
BOOL WINAPI u32_EnumWindows(DWORD lpEnumFunc, LONG lParam);
BOOL WINAPI u32_EnumChildWindows(DWORD hWndParent, DWORD lpEnumFunc, LONG lParam);
BOOL WINAPI u32_EnumThreadWindows(DWORD dwThreadId, DWORD lpfn, LONG lParam);
int WINAPI u32_DlgDirListA(DWORD hDlg, char *lpPathSpec, int nIDListBox, int nIDStaticPath,
                           UINT uFileType);
UINT WINAPI u32_DdeInitializeA(DWORD *pidInst, DWORD pfnCallback, DWORD afCmd, DWORD ulRes);
DWORD WINAPI u32_DdeCreateStringHandleA(DWORD idInst, const char *psz, int iCodePage);
BOOL WINAPI u32_DdeFreeStringHandle(DWORD idInst, DWORD hsz);
DWORD WINAPI u32_DdeConnect(DWORD idInst, DWORD hszService, DWORD hszTopic, DWORD pCC);
DWORD WINAPI u32_DdeClientTransaction(DWORD pData, DWORD cbData, DWORD hConv, DWORD hszItem,
                                      DWORD wFmt, DWORD wType, DWORD dwTimeout, DWORD pdwResult);
BOOL WINAPI u32_DdeFreeDataHandle(DWORD hData);
BOOL WINAPI u32_DdeDisconnect(DWORD hConv);
UINT WINAPI u32_DdeGetLastError(DWORD idInst);
DWORD WINAPI u32_DdeGetData(DWORD hData, DWORD pDst, DWORD cbMax, DWORD cbOff);
BOOL WINAPI u32_SetDoubleClickTime(UINT uInterval);
BOOL WINAPI u32_DdeUninitialize(DWORD idInst);
BOOL WINAPI u32_DdeAbandonTransaction(DWORD idInst, DWORD hConv, DWORD idTransaction);
int WINAPI u32_DdeCmpStringHandles(DWORD hsz1, DWORD hsz2);
DWORD WINAPI u32_DdeCreateDataHandle(DWORD idInst, DWORD pSrc, DWORD cb, DWORD cbOff, DWORD hszItem,
                                     DWORD wFmt, DWORD afCmd);
DWORD WINAPI u32_DdeNameService(DWORD idInst, DWORD hsz1, DWORD hsz2, DWORD afCmd);
BOOL WINAPI u32_DdePostAdvise(DWORD idInst, DWORD hszTopic, DWORD hszItem);
UINT WINAPI u32_DdeQueryConvInfo(DWORD hConv, DWORD idTransaction, void *pConvInfo);
BOOL WINAPI u32_DdeSetUserHandle(DWORD hConv, DWORD id, DWORD hUser);
DWORD WINAPI u32_DdeQueryStringA(DWORD idInst, DWORD hsz, char *psz, DWORD cchMax, int iCodePage);
DWORD WINAPI u32_PackDDElParam(DWORD msg, DWORD uiLo, DWORD uiHi);
BOOL WINAPI u32_UnpackDDElParam(DWORD msg, DWORD lParam, DWORD *puiLo, DWORD *puiHi);
BOOL WINAPI u32_FreeDDElParam(DWORD msg, DWORD lParam);
DWORD WINAPI u32_LoadMenuIndirectA(DWORD lpMenuTemplate);
BOOL WINAPI u32_InsertMenuItemA(DWORD hMenu, DWORD uItem, BOOL fByPosition,
                                const MENUITEMINFOA *lpmii);
BOOL WINAPI u32_SetMenuItemInfoA(DWORD hMenu, DWORD uItem, BOOL fByPosition,
                                 const MENUITEMINFOA *lpmii);
DWORD WINAPI u32_GetMenuDefaultItem(DWORD hMenu, DWORD fByPos, DWORD gmdiFlags);
BOOL WINAPI u32_CheckMenuRadioItem(DWORD hMenu, DWORD idFirst, DWORD idLast, DWORD idCheck,
                                   DWORD uFlags);
BOOL WINAPI u32_SetMenuItemBitmaps(DWORD hMenu, DWORD uPosition, DWORD uFlags,
                                   DWORD hBitmapUnchecked, DWORD hBitmapChecked);
LONG WINAPI u32_GetMenuCheckMarkDimensions(void);
DWORD WINAPI u32_GetMenuContextHelpId(DWORD hMenu);
BOOL WINAPI u32_SetMenuContextHelpId(DWORD hMenu, DWORD dwContextHelpId);
BOOL WINAPI u32_GetMenuItemRect(DWORD hWnd, DWORD hMenu, DWORD uItem, RECT *lprcItem);
LONG WINAPI u32_MenuItemFromPoint(DWORD hWnd, DWORD hMenu, LONG x, LONG y);
BOOL WINAPI u32_HiliteMenuItem(DWORD hWnd, DWORD hMenu, DWORD uIDHiliteItem, DWORD uHilite);
DWORD WINAPI u32_VkKeyScanA(DWORD ch);
LONG WINAPI u32_ToAscii(DWORD uVirtKey, DWORD uScanCode, const BYTE *lpKeyState, WORD *lpChar,
                        DWORD uFlags);
DWORD WINAPI u32_WaitForInputIdle(DWORD hProcess, DWORD dwMilliseconds);

DWORD WINAPI u32_GetQueueStatus(UINT flags);

DWORD WINAPI u32_MsgWaitForMultipleObjects(DWORD nCount, const DWORD *pHandles, BOOL fWaitAll,
                                           DWORD dwMilliseconds, DWORD dwWakeMask);
DWORD WINAPI u32_GetClassLongA(DWORD hWnd, LONG nIndex);
DWORD WINAPI u32_SetClassLongA(DWORD hWnd, LONG nIndex, LONG dwNewLong);
BOOL WINAPI u32_SetPropA(DWORD hWnd, const char *lpString, DWORD hData);
DWORD WINAPI u32_GetPropA(DWORD hWnd, const char *lpString);
DWORD WINAPI u32_RemovePropA(DWORD hWnd, const char *lpString);
LONG WINAPI u32_EnumPropsA(DWORD hWnd, DWORD lpEnumFunc);
LONG WINAPI u32_EnumPropsExA(DWORD hWnd, DWORD lpEnumFunc, LONG lParam);
BOOL WINAPI u32_GetWindowPlacement(DWORD hWnd, WINDOWPLACEMENT *lpwndpl);
BOOL WINAPI u32_SetWindowPlacement(DWORD hWnd, const WINDOWPLACEMENT *lpwndpl);
DWORD WINAPI u32_GetMessagePos(void);
LONG WINAPI u32_GetMessageTime(void);
DWORD WINAPI u32_CreateMenu(void);
DWORD WINAPI u32_CreatePopupMenu(void);
BOOL WINAPI u32_AppendMenuA(DWORD hMenu, DWORD uFlags, DWORD uIDNewItem, const char *lpNewItem);
BOOL WINAPI u32_InsertMenuA(DWORD hMenu, DWORD uPosition, DWORD uFlags, DWORD uIDNewItem,
                            const char *lpNewItem);
BOOL WINAPI u32_ModifyMenuA(DWORD hMnu, DWORD uPosition, DWORD uFlags, DWORD uIDNewItem,
                            const char *lpNewItem);
BOOL WINAPI u32_DeleteMenu(DWORD hMenu, DWORD uPosition, DWORD uFlags);
BOOL WINAPI u32_RemoveMenu(DWORD hMenu, DWORD uPosition, DWORD uFlags);
BOOL WINAPI u32_SetMenu(DWORD hWnd, DWORD hMenu);
BOOL WINAPI u32_DrawMenuBar(DWORD hWnd);
BOOL WINAPI u32_IsMenu(DWORD hMenu);
BOOL WINAPI u32_GetMenuItemInfoA(DWORD hMenu, DWORD uItem, BOOL fByPosition, MENUITEMINFOA *lpmii);
BOOL WINAPI u32_SetMenuDefaultItem(DWORD hMenu, DWORD uItem, DWORD fByPos);
LONG WINAPI u32_DrawTextA(DWORD hDC, const char *lpString, LONG nCount, RECT *lpRect,
                          DWORD uFormat);
LONG WINAPI u32_DrawTextExA(DWORD hdc, char *lpchText, LONG cchText, RECT *lprc, DWORD dwDTFormat,
                            DRAWTEXTPARAMS *lpDTParams);
DWORD WINAPI u32_SetWindowsHookExA(LONG idHook, DWORD lpfn, DWORD hMod, DWORD dwThreadId);
BOOL WINAPI u32_UnhookWindowsHookEx(DWORD hhk);
LONG WINAPI u32_CallNextHookEx(DWORD hhk, LONG nCode, DWORD wParam, LONG lParam);
BOOL WINAPI u32_CallMsgFilterA(const MSG *lpMsg, LONG nCode);
BOOL WINAPI u32_DrawCaptionTempA(DWORD hWnd, DWORD hDC, const RECT *lprc, DWORD hFont, DWORD hIcon,
                                 const char *lpString, DWORD uFlags);
BOOL WINAPI u32_GrayStringA(DWORD hDC, DWORD hBrush, DWORD lpOutputFunc, DWORD lpData, LONG nCount,
                            LONG X, LONG Y, LONG nWidth, LONG nHeight);
DWORD WINAPI u32_SetParent(DWORD hWndChild, DWORD hWndNewParent);
BOOL WINAPI u32_DrawFocusRect(DWORD hDC, const RECT *lprc);
LONG WINAPI u32_FrameRect(DWORD hDC, const RECT *lprc, DWORD hbr);
BOOL WINAPI u32_InvertRect(DWORD hDC, const RECT *lprc);
BOOL WINAPI u32_CreateCaret(DWORD hWnd, DWORD hBitmap, LONG nWidth, LONG nHeight);
BOOL WINAPI u32_DestroyCaret(void);
BOOL WINAPI u32_ShowCaret(DWORD hWnd);
BOOL WINAPI u32_HideCaret(DWORD hWnd);
BOOL WINAPI u32_SetCaretPos(LONG X, LONG Y);
DWORD WINAPI u32_GetCaretBlinkTime(void);
BOOL WINAPI u32_SetCaretBlinkTime(DWORD uMSeconds);
BOOL WINAPI u32_ValidateRect(DWORD hWnd, const RECT *lpRect);
BOOL WINAPI u32_RedrawWindow(DWORD hWnd, const RECT *lprcUpdate, DWORD hrgnUpdate, DWORD flags);
LONG WINAPI u32_ScrollWindowEx(DWORD hWnd, LONG dx, LONG dy, const RECT *prcScroll,
                               const RECT *prcClip, DWORD hrgnUpdate, RECT *prcUpdate, DWORD flags);
BOOL WINAPI u32_ScrollWindow(DWORD hWnd, LONG XAmount, LONG YAmount, const RECT *lpRect,
                             const RECT *lpClipRect);
DWORD WINAPI u32_BeginDeferWindowPos(LONG nNumWindows);
DWORD WINAPI u32_DeferWindowPos(DWORD hWinPosInfo, DWORD hWnd, DWORD hWndInsertAfter, LONG x,
                                LONG y, LONG cx, LONG cy, DWORD uFlags);
BOOL WINAPI u32_EndDeferWindowPos(DWORD hWinPosInfo);
DWORD WINAPI u32_CreateDialogIndirectParamA(DWORD hInstance, DWORD lpTemplate, DWORD hWndParent,
                                            DWORD lpDialogFunc, DWORD dwInitParam);
LONG WINAPI u32_DialogBoxIndirectParamA(DWORD hInstance, DWORD lpTemplate, DWORD hWndParent,
                                        DWORD lpDialogFunc, DWORD dwInitParam);
DWORD WINAPI u32_GetNextDlgGroupItem(DWORD hDlg, DWORD hCtl, BOOL bPrevious);
BOOL WINAPI u32_SystemParametersInfoA(DWORD uiAction, DWORD uiParam, void *pvParam, DWORD fWinIni);
void WINAPI u32_SwitchToThisWindow(DWORD hWnd, BOOL fAltTab);
BOOL WINAPI u32_SetCursorPos(LONG X, LONG Y);
UINT WINAPI u32_RegisterClipboardFormatA(const char *lpszFormat);
int WINAPI u32_GetClipboardFormatNameA(UINT format, char *lpszFormatName, int cchMaxCount);
BOOL WINAPI u32_PaintDesktop(DWORD hdc);
BOOL WINAPI u32_CharToOemBuffA(const char *lpszSrc, char *lpszDst, DWORD cchDstLength);
BOOL WINAPI u32_OemToCharBuffA(const char *lpszSrc, char *lpszDst, DWORD cchDstLength);
DWORD WINAPI u32_GetMessageExtraInfo(void);
DWORD WINAPI u32_SetMessageExtraInfo(DWORD lParam);
BOOL WINAPI u32_UnregisterClassA(const char *lpClassName, DWORD hInstance);
BOOL WINAPI u32_ScrollDC(DWORD hDC, LONG dx, LONG dy, const RECT *lprcScroll, const RECT *lprcClip,
                         DWORD hrgnUpdate, RECT *lprcUpdate);
DWORD WINAPI u32_GetWindowWord(DWORD hWnd, LONG nIndex);
DWORD WINAPI u32_SetWindowWord(DWORD hWnd, LONG nIndex, DWORD wNewWord);
DWORD WINAPI u32_ActivateKeyboardLayout(DWORD hkl, DWORD Flags);
LONG WINAPI u32_GetKeyboardLayoutList(LONG nBuff, DWORD *lpList);
BOOL WINAPI u32_ChangeClipboardChain(DWORD hWndRemove, DWORD hWndNewNext);
DWORD WINAPI u32_SetClipboardViewer(DWORD hWndNewViewer);
LONG WINAPI u32_SetScrollInfo(DWORD hWnd, LONG fnBar, const SCROLLINFO *lpsi, BOOL fRedraw);
BOOL WINAPI u32_GetScrollInfo(DWORD hWnd, LONG fnBar, SCROLLINFO *lpsi);
LONG WINAPI u32_SetScrollPos(DWORD hWnd, LONG nBar, LONG nPos, BOOL bRedraw);
LONG WINAPI u32_GetScrollPos(DWORD hWnd, LONG nBar);
BOOL WINAPI u32_SetScrollRange(DWORD hWnd, LONG nBar, LONG nMinPos, LONG nMaxPos, BOOL bRedraw);
BOOL WINAPI u32_GetScrollRange(DWORD hWnd, LONG nBar, LONG *lpMinPos, LONG *lpMaxPos);
BOOL WINAPI u32_ShowScrollBar(DWORD hWnd, LONG wBar, BOOL bShow);
BOOL WINAPI u32_EnableScrollBar(DWORD hWnd, DWORD wSBflags, DWORD wArrows);
UINT WINAPI u32_GetDoubleClickTime(void);
BOOL WINAPI u32_IsZoomed(DWORD hWnd);
BOOL WINAPI u32_EmptyClipboard(void);
DWORD WINAPI u32_SetClipboardData(DWORD uFormat, DWORD hMem);
DWORD WINAPI u32_GetClipboardOwner(void);
LONG WINAPI u32_CountClipboardFormats(void);
UINT WINAPI u32_EnumClipboardFormats(DWORD format);
BOOL WINAPI u32_TrackPopupMenuEx(DWORD hMenu, DWORD uFlags, LONG x, LONG y, DWORD hWnd,
                                 const void *lptpm);
BOOL WINAPI u32_TranslateMessage(const MSG *lpMsg);
void WINAPI u32_PostQuitMessage(LONG nExitCode);
DWORD WINAPI u32_DefWindowProcA(DWORD hWnd, DWORD Msg, DWORD wParam, DWORD lParam);
BOOL WINAPI u32_GetClientRect(DWORD hWnd, RECT *lpRect);
DWORD WINAPI u32_BeginPaint(DWORD hWnd, PAINTSTRUCT *lpPaint);
BOOL WINAPI u32_EndPaint(DWORD hWnd, const PAINTSTRUCT *lpPaint);
DWORD WINAPI u32_SetTimer(DWORD hWnd, DWORD nIDEvent, DWORD uElapse, DWORD lpTimerFunc);
BOOL WINAPI u32_KillTimer(DWORD hWnd, DWORD uIDEvent);
DWORD WINAPI u32_LoadCursorA(DWORD hInstance, const char *lpCursorName);
BOOL WINAPI u32_PostMessageA(DWORD hWnd, DWORD Msg, DWORD wParam, DWORD lParam);
BOOL WINAPI u32_InvalidateRect(DWORD hWnd, const RECT *lpRect, BOOL bErase);
BOOL WINAPI u32_IsWindow(DWORD hWnd);
BOOL WINAPI u32_IsWindowUnicode(DWORD hWnd);
BOOL WINAPI u32_GetWindowRect(DWORD hWnd, RECT *lpRect);
LONG WINAPI u32_GetClassNameA(DWORD hWnd, char *lpClassName, LONG nMaxCount);
DWORD WINAPI u32_GetWindow(DWORD hWnd, DWORD uCmd);
BOOL WINAPI u32_IsWindowEnabled(DWORD hWnd);
BOOL WINAPI u32_IsWindowVisible(DWORD hWnd);
BOOL WINAPI u32_PtInRect(const RECT *lprc, LONG x, LONG y);
DWORD WINAPI u32_GetTopWindow(DWORD hWnd);
BOOL WINAPI u32_MoveWindow(DWORD hWnd, LONG X, LONG Y, LONG nWidth, LONG nHeight, BOOL bRepaint);
BOOL WINAPI u32_SetWindowTextA(DWORD hWnd, const char *lpString);
void WINAPI u32_mouse_event(DWORD dwFlags, DWORD dx, DWORD dy, DWORD cButtons, DWORD dwExtraInfo);
DWORD WINAPI u32_GetFocus(void);
DWORD WINAPI u32_SetFocus(DWORD hWnd);
LONG WINAPI u32_GetKeyState(LONG nVirtKey);
void WINAPI u32_keybd_event(DWORD bVk, DWORD bScan, DWORD dwFlags, DWORD dwExtraInfo);
LONG WINAPI u32_GetWindowTextA(DWORD hWnd, char *lpString, LONG nMaxCount);
DWORD WINAPI u32_GetDC(DWORD hWnd);
LONG WINAPI u32_ReleaseDC(DWORD hWnd, DWORD hDC);
DWORD WINAPI u32_GetWindowDC(DWORD hWnd);
BOOL WINAPI u32_GetCaretPos(POINT *lpPoint);
DWORD WINAPI u32_SendMessageA(DWORD hWnd, DWORD Msg, DWORD wParam, DWORD lParam);
DWORD WINAPI u32_SendMessageTimeoutA(DWORD hWnd, DWORD Msg, DWORD wParam, DWORD lParam,
                                     DWORD fuFlags, DWORD uTimeout, DWORD lpdwResult);
BOOL WINAPI u32_InSendMessage(void);
BOOL WINAPI u32_CloseWindow(DWORD hWnd);
WORD WINAPI u32_CascadeWindows(DWORD hwndParent, UINT wHow, DWORD lpRect, UINT cKids, DWORD lpKids);
WORD WINAPI u32_TileWindows(DWORD hwndParent, UINT wHow, DWORD lpRect, UINT cKids, DWORD lpKids);
UINT WINAPI u32_ArrangeIconicWindows(DWORD hWnd);
BOOL WINAPI u32_ExitWindowsEx(UINT uFlags, DWORD dwReserved);
BOOL WINAPI u32_DrawAnimatedRects(DWORD hwnd, LONG idAni, const RECT *lprcFrom, const RECT *lprcTo);

/**
 * @brief IsDialogMessageA's part in the kernel (SYSCALL_DIALOG_MESSAGE): 0 when
 *        the message is not the dialog's, 1 when the dialog took it, 2 when
 *        USER32's code is to dispatch it
 */
uint32_t user32_dialog_message(uint32_t dialog, uint32_t message_address);

/* Blink the caret where the kernel runs a person's programs; the test kernel leaves it lit. */
void user32_set_caret_blink(bool blinks);

/**
 * @brief A system class's window procedure, entered from its stub in USER32
 *        (SYSCALL_CLASS_PROCEDURE)
 *
 * @param class_id Which class, USER32_CLASS_*
 * @param arguments_address Where the program's stack holds hwnd, message,
 *                          wParam and lParam
 * @return The procedure's answer
 */
uint32_t user32_class_procedure(uint32_t class_id, uint32_t arguments_address);

/**
 * @brief Whether a thread waits in GetMessageA, for what input could bring
 */
bool user32_any_waiting(void);

/**
 * @brief The title of the window on top of every other, for a test to report
 *
 * @return false when there is no window
 */
bool user32_top_window_title(char *out, uint32_t size);

/**
 * @brief The text of the child with id @p id of the top window, for a test
 *        to read what a program shows, such as the Calculator's display
 */
bool user32_top_window_child_text(uint32_t id, char *out, uint32_t size);

/**
 * @brief The scroll bars of the child with id @p id of the top window,
 *        SB_HORZ then SB_VERT, for a test to read where a press left them
 */
bool user32_top_window_child_scroll(uint32_t id, GuiScrollBar bars_out[2]);

/**
 * @brief Route what the input ring holds to the windows' threads
 *
 * Only at a safe point: in normal kernel context, with interrupts off and
 * no GUI state half changed (ADR-083). The threads are woken to take it.
 */
void user32_route_input(void);

/**
 * @brief What DispatchMessageA should call for the program's MSG (SYSCALL_DISPATCH_TARGET)
 *
 * @param msg_address The MSG's address in the program
 * @return The procedure to call in ring 3, or 0 for nothing
 */
uint32_t user32_dispatch_target(uint32_t msg_address);

/**
 * @brief A key a console's view retrieved, handed to the console (SYSCALL_CONSOLE_KEY)
 *
 * @param input The view's handle to the console's input
 * @param msg_address The program's MSG, a WM_KEYDOWN or WM_KEYUP
 * @return 1 when the console took the key, 0 when it was not one to take
 */
uint32_t user32_console_key(uint32_t input, uint32_t msg_address);

/**
 * @brief Make a window of the caller's process system-modal, or none (SYSCALL_SYSTEM_MODAL)
 *
 * @param hwnd The window, 0 for none, or SYSTEM_MODAL_ASK to change nothing
 * @return The system-modal window before, 0 for none or for a window not the caller's
 */
uint32_t user32_system_modal_serve(uint32_t hwnd);

/**
 * @brief Take away everything a process had in the window system
 *
 * Its windows and classes go without a message: the process is gone, and
 * nothing of it may run again (documents/02 §9).
 */
void user32_release_process(uint32_t pid);

/**
 * @brief Take away the windows and the message queue of a thread that ended
 *        while its process goes on (ADR-226)
 *
 * Its windows, and whatever is inside them, go as a process's do: without a
 * message, all before any is uncovered.
 */
void user32_release_thread(uint32_t tid);

/**
 * @brief Take away what a DLL that is being unloaded had in the window system
 *        (ADR-827)
 *
 * The calling thread's windows made from its classes are destroyed as
 * DestroyWindow destroys them, while its code is still there to be told; then
 * the classes go, and it can register them when it is loaded again.
 *
 * @param module Its load base, the instance its classes were registered with
 */
void user32_release_module(uint32_t module);

/**
 * @brief A thread ended: what was sent to it is answered 0, and what it sent
 *        leaves every queue (ADR-202)
 *
 * Called while its kernel stack, which holds its own sends' records, is still
 * there; calling it again for the same thread does nothing more.
 */
void user32_thread_ended(uint32_t tid);

/**
 * @brief A thread has left its kernel stack below an address behind
 *
 * The room that visible regions there were given goes with them (ADR-674),
 * and any that a call has taken for itself: at the end of a call, whose locals
 * all lie below its trap frame, and at the thread's end, whose calls may never
 * return.
 */
void user32_regions_left(uint32_t tid, uint32_t address);

/* An exclusive DirectDraw program's screen (ADR-415, exclusive.c): its private calls, and the
 * work the window system leaves for the gate, done before a call when pending. */
uint32_t user32_display_call(uint32_t id, uint32_t ecx, uint32_t edx, uint32_t ebx);
/* 0xF131: a window's visible part copied out as rectangles; how many it has. */
uint32_t user32_visible_rects(uint32_t hwnd, uint32_t rects_at, uint32_t room);
extern bool user32_exclusive_pending;
void user32_exclusive_settle(void);
/* The shown buffer's pages its owner wrote, presented as a card scans out video memory. */
void user32_exclusive_scan_out(void);
/*
 * The windows above the exclusive program's own, drawn over its buffer (ADR-417):
 * told to the display server at a present, and at a drawing's end with its
 * bounds in @p drawn. With the window system held.
 */
void user32_exclusive_overlay(const RECT *drawn);
uint32_t user32_exclusive_state(void);

/**
 * @brief The clipboard's owner, 0 for none, for the suites
 */
uint32_t user32_clipboard_owner(void);

/**
 * @brief Whether some thread has the clipboard open, for the suites
 */
bool user32_clipboard_open(void);

/** @brief How many kinds of window-system object user32_live_kinds names */
#define USER32_LIVE_KINDS 23

/** @brief One kind of window-system object, and how many of it exist */
typedef struct User32LiveKind
{
    const char *name;
    uint32_t count;
} User32LiveKind;

/**
 * @brief Name every kind of window-system object and how many of it exist,
 * which an empty desktop has none of
 *
 * @param kinds filled with USER32_LIVE_KINDS entries
 * @return USER32_LIVE_KINDS
 */
size_t user32_live_kinds(User32LiveKind kinds[USER32_LIVE_KINDS]);

/**
 * @brief Call hook each time the desktop has settled, until it returns true
 *
 * Settled means a thread is about to wait in GetMessageA, nothing on the
 * desktop is left to paint and no thread has a notice left to deliver: the
 * frame is whole. A test controller hashes it there (ADR-074), once the
 * scene it waits for is up; NULL disarms it.
 */
void user32_on_settled(bool (*hook)(void));

/**
 * @brief How many windows are visible, in every process together
 */
uint32_t user32_visible_windows(void);

/*
 * What keeping DIB sections in step with their owners' bytes has cost since
 * the last reset: the read-ins that copied anything, and the rows copied in
 * and written back. The test kernel's checks read it (ADR-253).
 */
typedef struct
{
    uint32_t reads;
    uint32_t rows_read;
    uint32_t rows_written;
} User32SectionStats;

const User32SectionStats *user32_section_stats(void);
void user32_section_stats_reset(void);

/**
 * @brief Give back the memory every format on the clipboard holds, and drop them
 *
 * What programs put there outlives them; a test controller that counts the
 * machine's memory after a run lets it go first.
 */
void user32_clipboard_release(void);

/**
 * @brief Post WM_CLOSE to every visible top-level window of a process that
 *        no other window owns
 *
 * What a user closing it would cause, for a test controller that stands in
 * for one: each window's own procedure decides what closing means, and the
 * windows a window owns go with it.
 *
 * @return How many windows it was posted to
 */
uint32_t user32_request_close(uint32_t pid);

/**
 * @brief The box a program's last words are shown in, until its Close is
 *        chosen (FatalAppExitA); for the calling thread, outside the gateway
 */
void user32_fatal_box(const char *text);

/**
 * @brief Break a synchronization class on purpose (SYSCALL_GUI_CLASS_PROBE)
 *
 * Never returns: the gateway stops the kernel.
 */
void user32_class_probe(void);

/*
 * The names Windows 95's USER32 exports only as failing stubs: each answers as
 * kernel32.h says of KERNEL32_W95_STUBS. Each is the name, how many DWORDs its
 * arguments take and its answer; wsprintfW's caller removes its arguments
 * itself.
 */
#define USER32_W95_STUBS(X)                                                                        \
    X(LoadStringW, 4, 0)                                                                           \
    X(wsprintfW, 0, 0)                                                                             \
    X(DrawTextW, 5, 0)                                                                             \
    X(GetWindowTextW, 3, 0)                                                                        \
    X(GetWindowTextLengthW, 1, 0)                                                                  \
    X(SetWindowTextW, 2, 0)                                                                        \
    X(SetDlgItemTextW, 3, 0)                                                                       \
    X(SendMessageW, 4, 0)                                                                          \
    X(DialogBoxParamW, 5, 0)                                                                       \
    X(CreateDialogParamW, 5, 0)                                                                    \
    X(CharLowerBuffW, 2, 0)                                                                        \
    X(CharUpperBuffW, 2, 0)                                                                        \
    X(DispatchMessageW, 1, 0)                                                                      \
    X(FindWindowW, 2, 0)                                                                           \
    X(GetMessageW, 4, 0)                                                                           \
    X(PeekMessageW, 5, 0)                                                                          \
    X(PostMessageW, 4, 0)                                                                          \
    X(SetWindowsHookExW, 4, 0)                                                                     \
    X(VkKeyScanW, 1, 0)

#define U32_W95_STUB_PARAMS_0 void
#define U32_W95_STUB_PARAMS_1 DWORD
#define U32_W95_STUB_PARAMS_2 DWORD, DWORD
#define U32_W95_STUB_PARAMS_3 DWORD, DWORD, DWORD
#define U32_W95_STUB_PARAMS_4 DWORD, DWORD, DWORD, DWORD
#define U32_W95_STUB_PARAMS_5 DWORD, DWORD, DWORD, DWORD, DWORD

#define USER32_DECLARE_W95_STUB(name, dwords, answer)                                              \
    DWORD WINAPI u32_##name(U32_W95_STUB_PARAMS_##dwords);

USER32_W95_STUBS(USER32_DECLARE_W95_STUB)

#ifdef __cplusplus
}
#endif

#endif /* _USER32_H_ */
