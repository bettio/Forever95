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

#include "sysdll_image.h"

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
    X(RegisterClassA, 4, 423)                                                                      \
    X(CreateWindowExA, 48, 84)                                                                     \
    X(ShowWindow, 8, 525)                                                                          \
    X(UpdateWindow, 4, 557)                                                                        \
    X(DestroyWindow, 4, 135)                                                                       \
    X(GetMessageA, 16, 266)                                                                        \
    X(TranslateMessage, 4, 547)                                                                    \
    X(DispatchMessageA, 4, 140)                                                                    \
    X(PostQuitMessage, 4, 418)                                                                     \
    X(DefWindowProcA, 16, 126)                                                                     \
    X(GetClientRect, 8, 218)                                                                       \
    X(BeginPaint, 8, 10)                                                                           \
    X(EndPaint, 8, 176)                                                                            \
    X(SetTimer, 16, 503)                                                                           \
    X(KillTimer, 8, 354)                                                                           \
    X(LoadCursorA, 8, 359)                                                                         \
    X(PostMessageA, 16, 416)                                                                       \
    X(InvalidateRect, 12, 328)                                                                     \
    X(IsWindow, 4, 349)                                                                            \
    X(GetWindowRect, 8, 305)                                                                       \
    X(GetTopWindow, 4, 293)                                                                        \
    X(MoveWindow, 24, 396)                                                                         \
    X(SetWindowTextA, 8, 514)                                                                      \
    X(mouse_event, 20, 576)                                                                        \
    X(GetFocus, 0, 237)                                                                            \
    X(SetFocus, 4, 475)                                                                            \
    X(GetKeyState, 4, 246)                                                                         \
    X(keybd_event, 16, 575)                                                                        \
    X(GetWindowTextA, 12, 307)                                                                     \
    X(GetDC, 4, 227)                                                                               \
    X(ReleaseDC, 8, 437)                                                                           \
    X(GetWindowDC, 4, 301)                                                                         \
    X(GetCaretPos, 4, 208)                                                                         \
    X(SendMessageA, 16, 449)                                                                       \
    X(IsDialogMessageA, 8, 342)                                                                    \
    X(PeekMessageA, 20, 413)                                                                       \
    X(GetActiveWindow, 0, 204)                                                                     \
    X(GetCapture, 0, 206)                                                                          \
    X(SetCapture, 4, 458)                                                                          \
    X(ReleaseCapture, 0, 436)                                                                      \
    X(GetDlgCtrlID, 4, 231)                                                                        \
    X(GetDesktopWindow, 0, 229)                                                                    \
    X(GetUpdateRect, 12, 294)                                                                      \
    X(ClientToScreen, 8, 54)                                                                       \
    X(ScreenToClient, 8, 443)                                                                      \
    X(GetClassInfoA, 12, 209)                                                                      \
    X(CallWindowProcA, 20, 18)                                                                     \
    X(GetSystemMetrics, 4, 289)                                                                    \
    X(GetSysColor, 4, 286)                                                                         \
    X(GetSysColorBrush, 4, 287)                                                                    \
    X(AdjustWindowRect, 12, 2)                                                                     \
    X(LoadStringA, 16, 373)                                                                        \
    X(LoadIconA, 8, 363)                                                                           \
    X(LoadAcceleratorsA, 8, 355)                                                                   \
    X(TranslateAcceleratorA, 12, 544)                                                              \
    X(LoadMenuA, 8, 369)                                                                           \
    X(GetMenu, 4, 254)                                                                             \
    X(GetSubMenu, 8, 285)                                                                          \
    X(CheckMenuItem, 12, 48)                                                                       \
    X(EnableMenuItem, 12, 171)                                                                     \
    X(DestroyMenu, 4, 134)                                                                         \
    X(IsIconic, 4, 346)                                                                            \
    X(SetRect, 20, 493)                                                                            \
    X(RegisterClassExA, 4, 424)                                                                    \
    X(CreateDialogParamA, 20, 74)                                                                  \
    X(MapDialogRect, 8, 379)                                                                       \
    X(GetDlgItem, 8, 232)                                                                          \
    X(SetDlgItemTextA, 12, 472)                                                                    \
    X(CheckRadioButton, 16, 50)                                                                    \
    X(CheckDlgButton, 12, 47)                                                                      \
    X(FillRect, 12, 196)                                                                           \
    X(CharUpperA, 4, 43)                                                                           \
    X(MessageBeep, 4, 386)                                                                         \
    X(SetCursor, 4, 466)                                                                           \
    X(ShowCursor, 4, 522)                                                                          \
    X(WinHelpA, 16, 569)                                                                           \
    X(OpenClipboard, 4, 404)                                                                       \
    X(CloseClipboard, 0, 56)                                                                       \
    X(IsClipboardFormatAvailable, 4, 340)                                                          \
    X(GetClipboardData, 4, 220)                                                                    \
    X(DrawEdge, 16, 156)                                                                           \
    X(DrawFrameControl, 16, 159)                                                                   \
    X(SetWindowPos, 28, 512)                                                                       \
    X(EnableWindow, 8, 173)                                                                        \
    X(TrackPopupMenuEx, 24, 542)                                                                   \
    X(MessageBoxA, 16, 387)                                                                        \
    X(CharNextA, 4, 31)                                                                            \
    X(CharPrevA, 8, 35)                                                                            \
    X(RegisterWindowMessageA, 4, 434)                                                              \
    X(wvsprintfA, 12, 579)                                                                         \
    X(wsprintfA, 0, 577)                                                                           \
    X(GetWindowLongA, 8, 302)                                                                      \
    X(SetWindowLongA, 12, 509)                                                                     \
    X(SendDlgItemMessageA, 20, 447)                                                                \
    X(GetDlgItemTextA, 16, 234)                                                                    \
    X(GetCursorPos, 4, 226)                                                                        \
    X(ChildWindowFromPoint, 12, 51)                                                                \
    X(GetLastActivePopup, 4, 253)                                                                  \
    X(SetForegroundWindow, 4, 476)                                                                 \
    X(TabbedTextOutA, 32, 534)                                                                     \
    X(GetSystemMenu, 8, 288)                                                                       \
    X(EndDialog, 8, 175)                                                                           \
    X(SetScrollInfo, 16, 495)                                                                      \
    X(GetScrollInfo, 12, 281)                                                                      \
    X(SetScrollPos, 16, 496)                                                                       \
    X(GetScrollPos, 8, 282)                                                                        \
    X(SetScrollRange, 20, 497)                                                                     \
    X(GetScrollRange, 16, 283)                                                                     \
    X(ShowScrollBar, 12, 524)                                                                      \
    X(EnableScrollBar, 12, 172)                                                                    \
    X(GetDoubleClickTime, 0, 236)                                                                  \
    X(IsZoomed, 4, 353)                                                                            \
    X(EmptyClipboard, 0, 170)                                                                      \
    X(SetClipboardData, 8, 464)                                                                    \
    X(GetClipboardOwner, 0, 223)                                                                   \
    X(CountClipboardFormats, 0, 65)                                                                \
    X(EnumClipboardFormats, 4, 179)                                                                \
    X(GetClassNameA, 12, 215)                                                                      \
    X(GetWindow, 8, 299)                                                                           \
    X(IsWindowEnabled, 4, 350)                                                                     \
    X(IsWindowVisible, 4, 352)                                                                     \
    X(PtInRect, 12, 421)                                                                           \
    X(GetMenuItemCount, 4, 258)                                                                    \
    X(GetMenuItemID, 8, 259)                                                                       \
    X(GetMenuState, 12, 263)                                                                       \
    X(GetMenuStringA, 20, 264)                                                                     \
    X(DialogBoxParamA, 20, 138)                                                                    \
    X(DefDlgProcA, 16, 120)                                                                        \
    X(GetDlgItemInt, 16, 233)                                                                      \
    X(SetDlgItemInt, 16, 471)                                                                      \
    X(IsDlgButtonChecked, 8, 344)                                                                  \
    X(GetNextDlgTabItem, 12, 272)                                                                  \
    X(SetRectEmpty, 4, 494)                                                                        \
    X(CopyRect, 8, 64)                                                                             \
    X(InflateRect, 12, 319)                                                                        \
    X(OffsetRect, 12, 403)                                                                         \
    X(IsRectEmpty, 4, 348)                                                                         \
    X(EqualRect, 8, 193)                                                                           \
    X(IntersectRect, 12, 327)                                                                      \
    X(UnionRect, 12, 550)                                                                          \
    X(SubtractRect, 12, 527)                                                                       \
    X(CharLowerA, 4, 27)                                                                           \
    X(CharUpperBuffA, 8, 44)                                                                       \
    X(GetParent, 4, 275)                                                                           \
    X(IsChild, 8, 339)                                                                             \
    X(GetWindowTextLengthA, 4, 308)                                                                \
    X(FindWindowA, 8, 197)                                                                         \
    X(MapWindowPoints, 16, 384)                                                                    \
    X(WindowFromPoint, 8, 573)                                                                     \
    X(GetWindowThreadProcessId, 8, 311)                                                            \
    X(GetForegroundWindow, 0, 238)                                                                 \
    X(SetActiveWindow, 4, 457)                                                                     \
    X(BringWindowToTop, 4, 11)                                                                     \
    X(EnumWindows, 8, 192)                                                                         \
    X(EnumChildWindows, 12, 178)                                                                   \
    X(GetClassLongA, 8, 213)                                                                       \
    X(SetClassLongA, 12, 461)                                                                      \
    X(SetPropA, 12, 491)                                                                           \
    X(GetPropA, 8, 278)                                                                            \
    X(RemovePropA, 8, 439)                                                                         \
    X(GetWindowPlacement, 8, 304)                                                                  \
    X(SetWindowPlacement, 8, 511)                                                                  \
    X(GetMessagePos, 0, 268)                                                                       \
    X(GetMessageTime, 0, 269)                                                                      \
    X(CreateMenu, 0, 82)                                                                           \
    X(CreatePopupMenu, 0, 83)                                                                      \
    X(AppendMenuA, 16, 5)                                                                          \
    X(InsertMenuA, 20, 322)                                                                        \
    X(ModifyMenuA, 20, 394)                                                                        \
    X(DeleteMenu, 12, 129)                                                                         \
    X(RemoveMenu, 12, 438)                                                                         \
    X(SetMenu, 8, 481)                                                                             \
    X(DrawMenuBar, 4, 162)                                                                         \
    X(IsMenu, 4, 347)                                                                              \
    X(GetMenuItemInfoA, 16, 260)                                                                   \
    X(SetMenuDefaultItem, 12, 483)                                                                 \
    X(DrawTextA, 20, 165)                                                                          \
    X(DrawFocusRect, 8, 157)                                                                       \
    X(FrameRect, 12, 202)                                                                          \
    X(InvertRect, 8, 330)                                                                          \
    X(CreateCaret, 16, 68)                                                                         \
    X(DestroyCaret, 0, 131)                                                                        \
    X(ShowCaret, 4, 521)                                                                           \
    X(HideCaret, 4, 315)                                                                           \
    X(SetCaretPos, 8, 460)                                                                         \
    X(GetCaretBlinkTime, 0, 207)                                                                   \
    X(SetCaretBlinkTime, 4, 459)                                                                   \
    X(ValidateRect, 8, 560)                                                                        \
    X(RedrawWindow, 16, 422)                                                                       \
    X(ScrollWindowEx, 32, 446)                                                                     \
    X(ScrollWindow, 20, 445)                                                                       \
    X(BeginDeferWindowPos, 4, 9)                                                                   \
    X(DeferWindowPos, 32, 128)                                                                     \
    X(EndDeferWindowPos, 4, 174)                                                                   \
    X(CreateDialogIndirectParamA, 20, 72)                                                          \
    X(DialogBoxIndirectParamA, 20, 136)                                                            \
    X(GetNextDlgGroupItem, 12, 271)                                                                \
    X(SystemParametersInfoA, 16, 532)                                                              \
    X(SwitchToThisWindow, 8, 530)                                                                  \
    X(SetCursorPos, 8, 467)                                                                        \
    X(RegisterClipboardFormatA, 4, 427)                                                            \
    X(LoadBitmapA, 8, 357)                                                                         \
    X(GetDialogBaseUnits, 0, 230)                                                                  \
    X(InvalidateRgn, 12, 329)                                                                      \
    X(ValidateRgn, 8, 561)                                                                         \
    X(GetUpdateRgn, 12, 295)                                                                       \
    X(GetDCEx, 12, 228)                                                                            \
    X(LoadImageA, 24, 365)                                                                         \
    X(CopyImage, 20, 63)                                                                           \
    X(CreateIconIndirect, 4, 79)                                                                   \
    X(CreateIcon, 28, 76)                                                                          \
    X(GetIconInfo, 8, 239)                                                                         \
    X(DestroyIcon, 4, 133)                                                                         \
    X(DestroyCursor, 4, 132)                                                                       \
    X(DrawIcon, 16, 160)                                                                           \
    X(DrawIconEx, 36, 161)                                                                         \
    X(GetCursor, 0, 225)                                                                           \
    X(FlashWindow, 8, 201)                                                                         \
    X(GetKeyboardState, 4, 251)                                                                    \
    X(SetKeyboardState, 4, 478)                                                                    \
    X(GetAsyncKeyState, 4, 205)                                                                    \
    X(GetKeyboardLayout, 4, 247)                                                                   \
    X(GetKeyboardLayoutNameA, 4, 249)                                                              \
    X(GetKeyboardType, 4, 252)                                                                     \
    X(MapVirtualKeyA, 8, 380)                                                                      \
    X(GetKeyNameTextA, 12, 244)                                                                    \
    X(SetLastErrorEx, 8, 479)                                                                      \
    X(SendNotifyMessageA, 16, 455)                                                                 \
    X(TrackPopupMenu, 28, 541)                                                                     \
    X(AdjustWindowRectEx, 16, 3)                                                                   \
    X(DrawTextExA, 24, 166)                                                                        \
    X(SetWindowsHookExA, 16, 518)                                                                  \
    X(UnhookWindowsHookEx, 4, 549)                                                                 \
    X(CallNextHookEx, 16, 17)                                                                      \
    X(CallMsgFilterA, 8, 15)                                                                       \
    X(GrayStringA, 36, 313)                                                                        \
    X(SetParent, 8, 489)                                                                           \
    X(SendMessageTimeoutA, 28, 452)                                                                \
    X(InSendMessage, 0, 318)                                                                       \
    X(CloseWindow, 4, 58)                                                                          \
    X(CascadeWindows, 20, 21)                                                                      \
    X(TileWindows, 20, 537)                                                                        \
    X(ArrangeIconicWindows, 4, 7)                                                                  \
    X(ExitWindowsEx, 8, 195)                                                                       \
    X(DrawAnimatedRects, 16, 152)                                                                  \
    X(CharToOemA, 8, 39)                                                                           \
    X(EnumThreadWindows, 12, 189)                                                                  \
    X(DlgDirListA, 20, 142)                                                                        \
    X(DdeInitializeA, 16, 106)                                                                     \
    X(DdeCreateStringHandleA, 12, 96)                                                              \
    X(DdeFreeStringHandle, 8, 102)                                                                 \
    X(DdeConnect, 16, 93)                                                                          \
    X(DdeClientTransaction, 32, 91)                                                                \
    X(DdeFreeDataHandle, 4, 101)                                                                   \
    X(DdeDisconnect, 4, 98)                                                                        \
    X(DdeGetLastError, 4, 104)                                                                     \
    X(DdeUninitialize, 4, 119)                                                                     \
    X(DdeQueryStringA, 20, 113)                                                                    \
    X(PackDDElParam, 12, 411)                                                                      \
    X(UnpackDDElParam, 16, 553)                                                                    \
    X(FreeDDElParam, 8, 203)                                                                       \
    X(LoadMenuIndirectA, 4, 370)                                                                   \
    X(InsertMenuItemA, 16, 323)                                                                    \
    X(SetMenuItemInfoA, 16, 485)                                                                   \
    X(GetMenuDefaultItem, 12, 257)                                                                 \
    X(CheckMenuRadioItem, 20, 49)                                                                  \
    X(SetMenuItemBitmaps, 20, 484)                                                                 \
    X(GetMenuCheckMarkDimensions, 0, 255)                                                          \
    X(GetMenuContextHelpId, 4, 256)                                                                \
    X(SetMenuContextHelpId, 8, 482)                                                                \
    X(GetMenuItemRect, 16, 262)                                                                    \
    X(MenuItemFromPoint, 16, 385)                                                                  \
    X(HiliteMenuItem, 16, 316)                                                                     \
    X(VkKeyScanA, 4, 562)                                                                          \
    X(WaitForInputIdle, 8, 567)                                                                    \
    X(GetQueueStatus, 4, 280)                                                                      \
    X(MsgWaitForMultipleObjects, 20, 397)                                                          \
    X(DdeGetData, 16, 103)                                                                         \
    X(SetDoubleClickTime, 4, 474)                                                                  \
    X(FindWindowExA, 16, 198)                                                                      \
    X(LockWindowUpdate, 4, 376)                                                                    \
    X(CharLowerBuffA, 8, 28)                                                                       \
    X(OemToCharA, 8, 399)                                                                          \
    X(GetTabbedTextExtentA, 20, 290)                                                               \
    X(CopyAcceleratorTableA, 12, 60)                                                               \
    X(PostThreadMessageA, 16, 419)                                                                 \
    X(WaitMessage, 0, 568)                                                                         \
    X(SetMessageQueue, 4, 488)                                                                     \
    X(ReuseDDElParam, 20, 442)                                                                     \
    X(ShowOwnedPopups, 8, 523)                                                                     \
    X(ClipCursor, 4, 55)                                                                           \
    X(DefFrameProcA, 20, 122)                                                                      \
    X(DefMDIChildProcA, 16, 124)                                                                   \
    X(TranslateMDISysAccel, 8, 546)                                                                \
    X(GetClipboardFormatNameA, 12, 221)                                                            \
    X(PaintDesktop, 4, 412)                                                                        \
    X(CharToOemBuffA, 12, 40)                                                                      \
    X(OemToCharBuffA, 12, 400)                                                                     \
    X(GetMessageExtraInfo, 0, 267)                                                                 \
    X(SetMessageExtraInfo, 4, 487)                                                                 \
    X(UnregisterClassA, 8, 554)                                                                    \
    X(ScrollDC, 28, 444)                                                                           \
    X(GetWindowWord, 8, 312)                                                                       \
    X(SetWindowWord, 12, 516)                                                                      \
    X(ActivateKeyboardLayout, 8, 1)                                                                \
    X(GetKeyboardLayoutList, 8, 248)                                                               \
    X(ChangeClipboardChain, 8, 22)                                                                 \
    X(SetClipboardViewer, 4, 465)                                                                  \
    X(CreateAcceleratorTableA, 8, 66)                                                              \
    X(ChangeDisplaySettingsA, 8, 23)                                                               \
    X(EnumDisplaySettingsA, 12, 183)                                                               \
    X(LoadStringW, 16, 374)                                                                        \
    X(wsprintfW, 0, 578)                                                                           \
    X(LoadCursorFromFileA, 4, 360)                                                                 \
    X(CopyIcon, 4, 62)                                                                             \
    X(WindowFromDC, 4, 572)                                                                        \
    X(SetWindowContextHelpId, 8, 507)                                                              \
    X(GetWindowContextHelpId, 4, 300)                                                              \
    X(DrawTextW, 20, 168)                                                                          \
    X(RegisterHotKey, 16, 429)                                                                     \
    X(UnregisterHotKey, 8, 556)                                                                    \
    X(AttachThreadInput, 12, 8)                                                                    \
    X(IsCharLowerA, 4, 335)                                                                        \
    X(IsCharAlphaNumericA, 4, 332)                                                                 \
    X(CreateMDIWindowA, 40, 80)                                                                    \
    X(GetWindowTextW, 12, 310)                                                                     \
    X(GetWindowTextLengthW, 4, 309)                                                                \
    X(SetWindowTextW, 8, 515)                                                                      \
    X(SetDlgItemTextW, 12, 473)                                                                    \
    X(SendMessageW, 16, 454)                                                                       \
    X(DialogBoxParamW, 20, 139)                                                                    \
    X(CreateDialogParamW, 20, 75)                                                                  \
    X(SetWindowRgn, 12, 513)                                                                       \
    X(GetWindowRgn, 8, 306)                                                                        \
    X(DrawCaptionTempA, 28, 154)                                                                   \
    X(MessageBoxExA, 20, 388)                                                                      \
    X(SetSysColors, 12, 499)                                                                       \
    X(MessageBoxW, 16, 392)                                                                        \
    X(ChildWindowFromPointEx, 16, 52)                                                              \
    X(CharLowerBuffW, 8, 29)                                                                       \
    X(CharUpperBuffW, 8, 45)                                                                       \
    X(DispatchMessageW, 4, 141)                                                                    \
    X(FindWindowW, 8, 200)                                                                         \
    X(GetMessageW, 16, 270)                                                                        \
    X(PeekMessageW, 20, 414)                                                                       \
    X(PostMessageW, 16, 417)                                                                       \
    X(SetWindowsHookExW, 16, 519)                                                                  \
    X(VkKeyScanW, 4, 565)                                                                          \
    X(CreateCursor, 28, 69)                                                                        \
    X(IsWindowUnicode, 4, 351)                                                                     \
    X(DdeAbandonTransaction, 12, 88)                                                               \
    X(DdeCmpStringHandles, 8, 92)                                                                  \
    X(DdeCreateDataHandle, 28, 95)                                                                 \
    X(DdeNameService, 16, 109)                                                                     \
    X(DdePostAdvise, 12, 110)                                                                      \
    X(DdeQueryConvInfo, 12, 111)                                                                   \
    X(DdeSetUserHandle, 12, 117)                                                                   \
    X(IsCharAlphaA, 4, 331)                                                                        \
    X(ToAscii, 20, 538)                                                                            \
    X(DestroyAcceleratorTable, 4, 130)                                                             \
    X(GetClassInfoExA, 12, 210)                                                                    \
    X(MessageBoxIndirectA, 4, 390)                                                                 \
    X(EnumPropsA, 8, 185)                                                                          \
    X(EnumPropsExA, 12, 186)

/* Windows 95's USER32 lives here, as Q07HANDL measured. */
#define USER32_IMAGE_BASE 0xBFF60000U

/*
 * Windows 95's USER32 numbers 580 functions from 1, and a program may
 * import any of them by its number (ADR-164): this one's export table has a
 * slot for each, empty where it has nothing to give.
 */
#define USER32_REGISTRY_ORDINAL_BASE 1U
#define USER32_REGISTRY_ORDINALS 580U

#define USER32_INDEX(name, arg_bytes, ordinal) User32Index##name,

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
 * @brief Windows 95's ordinal for the export at an index, or 0
 */
uint32_t user32_registry_ordinal(uint32_t index);

/**
 * @brief The second ordinals Windows 95 gives some of the exports' functions
 *
 * @param[out] count_out Receives how many there are
 */
const SysDllAlias *user32_registry_aliases(uint32_t *count_out);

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
