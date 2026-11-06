/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _USER32_REGISTRY_H_
#define _USER32_REGISTRY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The USER32 names a program may import, with the bytes of arguments each
 * __stdcall callee removes. The first set is what the preserved window
 * programs import through U02PAINT, plus PostMessageA and InvalidateRect,
 * which the posted queue and the update region cannot be tested without
 * (ADR-072). TG23 added what two processes' windows are tested with:
 * IsWindow, GetWindowRect, GetTopWindow and MoveWindow (Q08SCOPE, Q09EXPOS).
 * SetWindowTextA and mouse_event came with the controls and the clicks
 * (U07BCMD, Q11CLICK), and GetFocus, SetFocus, GetKeyState and keybd_event
 * with the keyboard (Q13KEYS). GetWindowTextA came with U03TITLE, and GetDC
 * and ReleaseDC with Q14GDI, which reads its own drawing back.
 *
 * A name's position is its index in USER32's syscall namespace, baked into
 * its thunk, so names are only ever appended.
 */
#define USER32_EXPORTS(X)                                                                          \
    X(RegisterClassA, 4)                                                                           \
    X(CreateWindowExA, 48)                                                                         \
    X(ShowWindow, 8)                                                                               \
    X(UpdateWindow, 4)                                                                             \
    X(DestroyWindow, 4)                                                                            \
    X(GetMessageA, 16)                                                                             \
    X(TranslateMessage, 4)                                                                         \
    X(DispatchMessageA, 4)                                                                         \
    X(PostQuitMessage, 4)                                                                          \
    X(DefWindowProcA, 16)                                                                          \
    X(GetClientRect, 8)                                                                            \
    X(BeginPaint, 8)                                                                               \
    X(EndPaint, 8)                                                                                 \
    X(SetTimer, 16)                                                                                \
    X(KillTimer, 8)                                                                                \
    X(LoadCursorA, 8)                                                                              \
    X(PostMessageA, 16)                                                                            \
    X(InvalidateRect, 12)                                                                          \
    X(IsWindow, 4)                                                                                 \
    X(GetWindowRect, 8)                                                                            \
    X(GetTopWindow, 4)                                                                             \
    X(MoveWindow, 24)                                                                              \
    X(SetWindowTextA, 8)                                                                           \
    X(mouse_event, 20)                                                                             \
    X(GetFocus, 0)                                                                                 \
    X(SetFocus, 4)                                                                                 \
    X(GetKeyState, 4)                                                                              \
    X(keybd_event, 16)                                                                             \
    X(GetWindowTextA, 12)                                                                          \
    X(GetDC, 4)                                                                                    \
    X(ReleaseDC, 8)                                                                                \
    X(GetWindowDC, 4)                                                                              \
    X(GetCaretPos, 4)                                                                              \
    X(SendMessageA, 16)                                                                            \
    X(IsDialogMessageA, 8)                                                                         \
    X(PeekMessageA, 20)                                                                            \
    X(GetActiveWindow, 0)                                                                          \
    X(GetCapture, 0)                                                                               \
    X(SetCapture, 4)                                                                               \
    X(ReleaseCapture, 0)                                                                           \
    X(GetDlgCtrlID, 4)                                                                             \
    X(GetDesktopWindow, 0)                                                                         \
    X(GetUpdateRect, 12)                                                                           \
    X(ClientToScreen, 8)                                                                           \
    X(ScreenToClient, 8)                                                                           \
    X(GetClassInfoA, 12)                                                                           \
    X(CallWindowProcA, 20)                                                                         \
    X(GetSystemMetrics, 4)                                                                         \
    X(GetSysColor, 4)                                                                              \
    X(GetSysColorBrush, 4)                                                                         \
    X(AdjustWindowRect, 12)                                                                        \
    X(LoadStringA, 16)                                                                             \
    X(LoadIconA, 8)                                                                                \
    X(LoadAcceleratorsA, 8)                                                                        \
    X(TranslateAcceleratorA, 12)                                                                   \
    X(LoadMenuA, 8)                                                                                \
    X(GetMenu, 4)                                                                                  \
    X(GetSubMenu, 8)                                                                               \
    X(CheckMenuItem, 12)                                                                           \
    X(EnableMenuItem, 12)                                                                          \
    X(DestroyMenu, 4)                                                                              \
    X(IsIconic, 4)                                                                                 \
    X(SetRect, 20)                                                                                 \
    X(RegisterClassExA, 4)                                                                         \
    X(CreateDialogParamA, 20)                                                                      \
    X(MapDialogRect, 8)                                                                            \
    X(GetDlgItem, 8)                                                                               \
    X(SetDlgItemTextA, 12)                                                                         \
    X(CheckRadioButton, 16)                                                                        \
    X(CheckDlgButton, 12)                                                                          \
    X(FillRect, 12)                                                                                \
    X(CharUpperA, 4)                                                                               \
    X(MessageBeep, 4)                                                                              \
    X(SetCursor, 4)                                                                                \
    X(ShowCursor, 4)                                                                               \
    X(WinHelpA, 16)                                                                                \
    X(OpenClipboard, 4)                                                                            \
    X(CloseClipboard, 0)                                                                           \
    X(IsClipboardFormatAvailable, 4)                                                               \
    X(GetClipboardData, 4)                                                                         \
    X(DrawEdge, 16)                                                                                \
    X(DrawFrameControl, 16)                                                                        \
    X(SetWindowPos, 28)                                                                            \
    X(EnableWindow, 8)                                                                             \
    X(TrackPopupMenuEx, 24)                                                                        \
    X(MessageBoxA, 16)                                                                             \
    X(CharNextA, 4)                                                                                \
    X(CharPrevA, 8)                                                                                \
    X(RegisterWindowMessageA, 4)                                                                   \
    X(wvsprintfA, 12)                                                                              \
    X(wsprintfA, 0)                                                                                \
    X(GetWindowLongA, 8)                                                                           \
    X(SetWindowLongA, 12)                                                                          \
    X(SendDlgItemMessageA, 20)                                                                     \
    X(GetDlgItemTextA, 16)                                                                         \
    X(GetCursorPos, 4)                                                                             \
    X(ChildWindowFromPoint, 12)                                                                    \
    X(GetLastActivePopup, 4)                                                                       \
    X(SetForegroundWindow, 4)                                                                      \
    X(TabbedTextOutA, 32)                                                                          \
    X(GetSystemMenu, 8)                                                                            \
    X(EndDialog, 8)                                                                                \
    X(SetScrollInfo, 16)                                                                           \
    X(GetScrollInfo, 12)                                                                           \
    X(SetScrollPos, 16)                                                                            \
    X(GetScrollPos, 8)                                                                             \
    X(SetScrollRange, 20)                                                                          \
    X(GetScrollRange, 16)                                                                          \
    X(ShowScrollBar, 12)                                                                           \
    X(EnableScrollBar, 12)                                                                         \
    X(GetDoubleClickTime, 0)                                                                       \
    X(IsZoomed, 4)                                                                                 \
    X(EmptyClipboard, 0)                                                                           \
    X(SetClipboardData, 8)                                                                         \
    X(GetClipboardOwner, 0)                                                                        \
    X(CountClipboardFormats, 0)                                                                    \
    X(EnumClipboardFormats, 4)                                                                     \
    X(GetClassNameA, 12)                                                                           \
    X(GetWindow, 8)                                                                                \
    X(IsWindowEnabled, 4)                                                                          \
    X(IsWindowVisible, 4)                                                                          \
    X(PtInRect, 12)                                                                                \
    X(GetMenuItemCount, 4)                                                                         \
    X(GetMenuItemID, 8)                                                                            \
    X(GetMenuState, 12)                                                                            \
    X(GetMenuStringA, 20)                                                                          \
    X(DialogBoxParamA, 20)                                                                         \
    X(DefDlgProcA, 16)                                                                             \
    X(GetDlgItemInt, 16)                                                                           \
    X(SetDlgItemInt, 16)                                                                           \
    X(IsDlgButtonChecked, 8)                                                                       \
    X(GetNextDlgTabItem, 12)                                                                       \
    X(SetRectEmpty, 4)                                                                             \
    X(CopyRect, 8)                                                                                 \
    X(InflateRect, 12)                                                                             \
    X(OffsetRect, 12)                                                                              \
    X(IsRectEmpty, 4)                                                                              \
    X(EqualRect, 8)                                                                                \
    X(IntersectRect, 12)                                                                           \
    X(UnionRect, 12)                                                                               \
    X(SubtractRect, 12)                                                                            \
    X(CharLowerA, 4)                                                                               \
    X(CharUpperBuffA, 8)                                                                           \
    X(GetParent, 4)                                                                                \
    X(IsChild, 8)                                                                                  \
    X(GetWindowTextLengthA, 4)                                                                     \
    X(FindWindowA, 8)                                                                              \
    X(MapWindowPoints, 16)                                                                         \
    X(WindowFromPoint, 8)                                                                          \
    X(GetWindowThreadProcessId, 8)                                                                 \
    X(GetForegroundWindow, 0)                                                                      \
    X(SetActiveWindow, 4)                                                                          \
    X(BringWindowToTop, 4)                                                                         \
    X(EnumWindows, 8)                                                                              \
    X(EnumChildWindows, 12)                                                                        \
    X(GetClassLongA, 8)                                                                            \
    X(SetClassLongA, 12)                                                                           \
    X(SetPropA, 12)                                                                                \
    X(GetPropA, 8)                                                                                 \
    X(RemovePropA, 8)                                                                              \
    X(GetWindowPlacement, 8)                                                                       \
    X(SetWindowPlacement, 8)                                                                       \
    X(GetMessagePos, 0)                                                                            \
    X(GetMessageTime, 0)                                                                           \
    X(CreateMenu, 0)                                                                               \
    X(CreatePopupMenu, 0)                                                                          \
    X(AppendMenuA, 16)                                                                             \
    X(InsertMenuA, 20)                                                                             \
    X(ModifyMenuA, 20)                                                                             \
    X(DeleteMenu, 12)                                                                              \
    X(RemoveMenu, 12)                                                                              \
    X(SetMenu, 8)                                                                                  \
    X(DrawMenuBar, 4)                                                                              \
    X(IsMenu, 4)                                                                                   \
    X(GetMenuItemInfoA, 16)                                                                        \
    X(SetMenuDefaultItem, 12)                                                                      \
    X(DrawTextA, 20)                                                                               \
    X(DrawFocusRect, 8)                                                                            \
    X(FrameRect, 12)                                                                               \
    X(InvertRect, 8)                                                                               \
    X(CreateCaret, 16)                                                                             \
    X(DestroyCaret, 0)                                                                             \
    X(ShowCaret, 4)                                                                                \
    X(HideCaret, 4)                                                                                \
    X(SetCaretPos, 8)                                                                              \
    X(GetCaretBlinkTime, 0)                                                                        \
    X(SetCaretBlinkTime, 4)                                                                        \
    X(ValidateRect, 8)                                                                             \
    X(RedrawWindow, 16)                                                                            \
    X(ScrollWindowEx, 32)                                                                          \
    X(ScrollWindow, 20)                                                                            \
    X(BeginDeferWindowPos, 4)                                                                      \
    X(DeferWindowPos, 32)                                                                          \
    X(EndDeferWindowPos, 4)                                                                        \
    X(CreateDialogIndirectParamA, 20)                                                              \
    X(DialogBoxIndirectParamA, 20)                                                                 \
    X(GetNextDlgGroupItem, 12)                                                                     \
    X(SystemParametersInfoA, 16)                                                                   \
    X(SwitchToThisWindow, 8)                                                                       \
    X(SetCursorPos, 8)                                                                             \
    X(RegisterClipboardFormatA, 4)                                                                 \
    X(LoadBitmapA, 8)                                                                              \
    X(GetDialogBaseUnits, 0)                                                                       \
    X(InvalidateRgn, 12)                                                                           \
    X(ValidateRgn, 8)                                                                              \
    X(GetUpdateRgn, 12)                                                                            \
    X(GetDCEx, 12)                                                                                 \
    X(LoadImageA, 24)                                                                              \
    X(CopyImage, 20)                                                                               \
    X(CreateIconIndirect, 4)                                                                       \
    X(CreateIcon, 28)                                                                              \
    X(GetIconInfo, 8)                                                                              \
    X(DestroyIcon, 4)                                                                              \
    X(DestroyCursor, 4)                                                                            \
    X(DrawIcon, 16)                                                                                \
    X(DrawIconEx, 36)                                                                              \
    X(GetCursor, 0)                                                                                \
    X(FlashWindow, 8)                                                                              \
    X(GetKeyboardState, 4)                                                                         \
    X(SetKeyboardState, 4)                                                                         \
    X(GetAsyncKeyState, 4)                                                                         \
    X(GetKeyboardLayout, 4)                                                                        \
    X(GetKeyboardLayoutNameA, 4)                                                                   \
    X(GetKeyboardType, 4)                                                                          \
    X(MapVirtualKeyA, 8)                                                                           \
    X(GetKeyNameTextA, 12)                                                                         \
    X(SetLastErrorEx, 8)                                                                           \
    X(SendNotifyMessageA, 16)                                                                      \
    X(TrackPopupMenu, 28)                                                                          \
    X(AdjustWindowRectEx, 16)                                                                      \
    X(DrawTextExA, 24)                                                                             \
    X(SetWindowsHookExA, 16)                                                                       \
    X(UnhookWindowsHookEx, 4)                                                                      \
    X(CallNextHookEx, 16)                                                                          \
    X(CallMsgFilterA, 8)                                                                           \
    X(GrayStringA, 36)                                                                             \
    X(SetParent, 8)

/* Windows 95's USER32 lives here, as Q07HANDL measured. */
#define USER32_IMAGE_BASE 0xBFF60000U

#define USER32_INDEX(name, arg_bytes) User32Index##name,

typedef enum
{
    USER32_EXPORTS(USER32_INDEX) User32IndexCount
} user32_index_t;

/**
 * @brief Number of registered USER32 names
 */
uint32_t user32_registry_count(void);

/**
 * @brief Name registered at an index, or NULL
 */
const char *user32_registry_name(uint32_t index);

/**
 * @brief Argument bytes the callee at an index removes
 */
uint32_t user32_registry_arg_bytes(uint32_t index);

/**
 * @brief Where in USER32's own code an export runs, or SYSDLL_IMAGE_THUNKED
 *
 * DispatchMessageA calls the window procedure itself, and wsprintfA, the one
 * export whose caller pops its arguments, hands its list to wvsprintfA
 * (user32_code.h).
 */
uint32_t user32_registry_user_entry(uint32_t index);

#ifdef __cplusplus
}
#endif

#endif /* _USER32_REGISTRY_H_ */
