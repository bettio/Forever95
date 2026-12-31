/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The built entries' handlers, one per registry line. Each reads its
 * arguments from the guest's stack (a Pascal caller's: the last one nearest
 * the return address) and answers in the guest's registers; a register-based
 * one also returns itself.
 */
#ifndef _W16HOST_W16_HANDLERS_H_
#define _W16HOST_W16_HANDLERS_H_

#include "w16_host.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The word and the doubleword @p at bytes above the caller's return address. */
uint16_t w16_arg16(W16Host *host, const GuestRegs *regs, uint32_t at);
uint32_t w16_arg32(W16Host *host, const GuestRegs *regs, uint32_t at);

void w16_set_ax(GuestRegs *regs, uint16_t value);
void w16_set_dx_ax(GuestRegs *regs, uint32_t value);

cpu_next_t k16_InitTask(W16Host *host, GuestRegs *regs);
cpu_next_t k16_WaitEvent(W16Host *host, GuestRegs *regs);
cpu_next_t k16_DOS3Call(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetCurrentTask(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetCurrentPDB(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetModuleHandle(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetModuleUsage(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetModuleFileName(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetDOSEnvironment(W16Host *host, GuestRegs *regs);
cpu_next_t k16_lstrlen(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetVersion(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LocalInit(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LocalAlloc(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LocalReAlloc(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LocalFree(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LocalLock(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LocalUnlock(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LocalSize(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LocalHandle(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LocalFlags(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LocalCompact(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalAlloc(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalReAlloc(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalFree(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalLock(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalUnlock(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalSize(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalHandle(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalFlags(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalDOSAlloc(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalDOSFree(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LoadLibraryEx32W(W16Host *host, GuestRegs *regs);
cpu_next_t k16_FreeLibrary32W(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetProcAddress32W(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetVDMPointer32W(W16Host *host, GuestRegs *regs);
cpu_next_t k16_CallProc32W(W16Host *host, GuestRegs *regs);
cpu_next_t k16__CallProcEx32W(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LockSegment(W16Host *host, GuestRegs *regs);
cpu_next_t k16_UnlockSegment(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalCompact(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetFreeSpace(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetWinFlags(W16Host *host, GuestRegs *regs);
cpu_next_t k16_OpenFile(W16Host *host, GuestRegs *regs);
cpu_next_t k16__lopen(W16Host *host, GuestRegs *regs);
cpu_next_t k16__lcreat(W16Host *host, GuestRegs *regs);
cpu_next_t k16__lclose(W16Host *host, GuestRegs *regs);
cpu_next_t k16__lread(W16Host *host, GuestRegs *regs);
cpu_next_t k16__lwrite(W16Host *host, GuestRegs *regs);
cpu_next_t k16__hread(W16Host *host, GuestRegs *regs);
cpu_next_t k16__hwrite(W16Host *host, GuestRegs *regs);
cpu_next_t k16__llseek(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetDriveType(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetWindowsDirectory(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetSystemDirectory(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetProfileString(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetPrivateProfileString(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetProfileInt(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetPrivateProfileInt(W16Host *host, GuestRegs *regs);
cpu_next_t k16_WriteProfileString(W16Host *host, GuestRegs *regs);
cpu_next_t k16_WritePrivateProfileString(W16Host *host, GuestRegs *regs);
cpu_next_t k16_lstrcpy(W16Host *host, GuestRegs *regs);
cpu_next_t k16_lstrcat(W16Host *host, GuestRegs *regs);
cpu_next_t k16_lstrcpyn(W16Host *host, GuestRegs *regs);
cpu_next_t k16_hmemcpy(W16Host *host, GuestRegs *regs);
cpu_next_t k16_IsDBCSLeadByte(W16Host *host, GuestRegs *regs);
cpu_next_t k16_SetErrorMode(W16Host *host, GuestRegs *regs);
cpu_next_t k16_OutputDebugString(W16Host *host, GuestRegs *regs);
cpu_next_t k16_Yield(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LoadLibrary(W16Host *host, GuestRegs *regs);
cpu_next_t k16_FreeLibrary(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetProcAddress(W16Host *host, GuestRegs *regs);
cpu_next_t k16_MakeProcInstance(W16Host *host, GuestRegs *regs);
cpu_next_t k16_FreeProcInstance(W16Host *host, GuestRegs *regs);
cpu_next_t k16_WinExec(W16Host *host, GuestRegs *regs);
cpu_next_t k16_Catch(W16Host *host, GuestRegs *regs);
cpu_next_t k16_Throw(W16Host *host, GuestRegs *regs);
cpu_next_t k16_AllocSelector(W16Host *host, GuestRegs *regs);
cpu_next_t k16_FreeSelector(W16Host *host, GuestRegs *regs);
cpu_next_t k16_AllocCStoDSAlias(W16Host *host, GuestRegs *regs);
cpu_next_t k16_AllocDStoCSAlias(W16Host *host, GuestRegs *regs);
cpu_next_t k16_PrestoChangoSelector(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetSelectorBase(W16Host *host, GuestRegs *regs);
cpu_next_t k16_SetSelectorBase(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetSelectorLimit(W16Host *host, GuestRegs *regs);
cpu_next_t k16_SetSelectorLimit(W16Host *host, GuestRegs *regs);
cpu_next_t k16_FindResource(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LoadResource(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LockResource(W16Host *host, GuestRegs *regs);
cpu_next_t k16_FreeResource(W16Host *host, GuestRegs *regs);
cpu_next_t k16_SizeofResource(W16Host *host, GuestRegs *regs);
cpu_next_t k16_FatalAppExit(W16Host *host, GuestRegs *regs);
cpu_next_t u16_MessageBox(W16Host *host, GuestRegs *regs);
cpu_next_t u16_LoadString(W16Host *host, GuestRegs *regs);
cpu_next_t u16_LoadAccelerators(W16Host *host, GuestRegs *regs);
cpu_next_t u16_TranslateAccelerator(W16Host *host, GuestRegs *regs);
cpu_next_t u16_wsprintf(W16Host *host, GuestRegs *regs);
cpu_next_t u16_wvsprintf(W16Host *host, GuestRegs *regs);
cpu_next_t u16_InitApp(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetFreeSystemResources(W16Host *host, GuestRegs *regs);
cpu_next_t u16_AnsiNext(W16Host *host, GuestRegs *regs);
cpu_next_t u16_AnsiPrev(W16Host *host, GuestRegs *regs);
cpu_next_t u16_AnsiUpper(W16Host *host, GuestRegs *regs);
cpu_next_t u16_AnsiLower(W16Host *host, GuestRegs *regs);
cpu_next_t u16_AnsiUpperBuff(W16Host *host, GuestRegs *regs);
cpu_next_t u16_AnsiLowerBuff(W16Host *host, GuestRegs *regs);
cpu_next_t u16_lstrcmp(W16Host *host, GuestRegs *regs);
cpu_next_t u16_lstrcmpi(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetSystemMetrics(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CreateWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CreateWindowEx(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ShowWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DestroyWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_RegisterClass(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetClassName(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetClassInfo(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DefWindowProc(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CallWindowProc(W16Host *host, GuestRegs *regs);
cpu_next_t u16_UpdateWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetWindowWord(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetWindowWord(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetWindowLong(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetWindowLong(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetSysColor(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_PeekMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_TranslateMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DispatchMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_PostQuitMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_InSendMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetTimer(W16Host *host, GuestRegs *regs);
cpu_next_t u16_KillTimer(W16Host *host, GuestRegs *regs);
cpu_next_t u16_WinHelp(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GlobalAddAtom(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GlobalDeleteAtom(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GlobalFindAtom(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GlobalGetAtomName(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetCursorPos(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetCursorPos(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetSystemMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetScrollPos(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetScrollPos(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetScrollRange(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetScrollRange(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ShowScrollBar(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DrawFocusRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetLastActivePopup(W16Host *host, GuestRegs *regs);
cpu_next_t u16_UnregisterClass(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetProp(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetProp(W16Host *host, GuestRegs *regs);
cpu_next_t u16_RemoveProp(W16Host *host, GuestRegs *regs);
cpu_next_t u16_WaitMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_AdjustWindowRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_AdjustWindowRectEx(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetNextWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ScrollWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CreateCaret(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DestroyCaret(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetCaretPos(W16Host *host, GuestRegs *regs);
cpu_next_t u16_HideCaret(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ShowCaret(W16Host *host, GuestRegs *regs);
cpu_next_t u16_AppendMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_InsertMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ModifyMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DeleteMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_RemoveMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CreateMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CreatePopupMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetMessageQueue(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetMenuCheckMarkDimensions(W16Host *host, GuestRegs *regs);
cpu_next_t u16_InvalidateRgn(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ValidateRgn(W16Host *host, GuestRegs *regs);
cpu_next_t u16_RedrawWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ChildWindowFromPoint(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DialogBox(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EndDialog(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CreateDialog(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsDialogMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetDlgItem(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetDlgItemText(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetDlgItemText(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetDlgItemInt(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetDlgItemInt(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CheckRadioButton(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CheckDlgButton(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsDlgButtonChecked(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SendDlgItemMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_MapDialogRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetNextDlgGroupItem(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetNextDlgTabItem(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DialogBoxParam(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CreateDialogParam(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetDialogBaseUnits(W16Host *host, GuestRegs *regs);
cpu_next_t u16_LoadMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DestroyMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CheckMenuItem(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EnableMenuItem(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetSubMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DrawMenuBar(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetMenuString(W16Host *host, GuestRegs *regs);
cpu_next_t u16_LoadBitmap(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetMenuState(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetMenuItemCount(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetMenuItemID(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DrawIcon(W16Host *host, GuestRegs *regs);
cpu_next_t u16_LoadCursor(W16Host *host, GuestRegs *regs);
cpu_next_t u16_LoadIcon(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DestroyIcon(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DestroyCursor(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SelectPalette(W16Host *host, GuestRegs *regs);
cpu_next_t u16_RealizePalette(W16Host *host, GuestRegs *regs);
cpu_next_t u16_BeginPaint(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EndPaint(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetDC(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetWindowDC(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ReleaseDC(W16Host *host, GuestRegs *regs);
cpu_next_t u16_FillRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_InvertRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_FrameRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DrawText(W16Host *host, GuestRegs *regs);
cpu_next_t u16_InvalidateRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ValidateRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetUpdateRect(W16Host *host, GuestRegs *regs);

/* GDI's entries (gdi16.c). */
cpu_next_t g16_SetBkColor(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetBkMode(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetTextColor(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SaveDC(W16Host *host, GuestRegs *regs);
cpu_next_t g16_RestoreDC(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SelectClipRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SelectObject(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateBitmap(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateCompatibleDC(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateFontIndirect(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreatePen(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateRectRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CombineRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetRectRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateIC(W16Host *host, GuestRegs *regs);
cpu_next_t k16_RegEnumKey(W16Host *host, GuestRegs *regs);
cpu_next_t k16_RegOpenKey(W16Host *host, GuestRegs *regs);
cpu_next_t k16_RegCreateKey(W16Host *host, GuestRegs *regs);
cpu_next_t k16_RegDeleteKey(W16Host *host, GuestRegs *regs);
cpu_next_t k16_RegCloseKey(W16Host *host, GuestRegs *regs);
cpu_next_t k16_RegSetValue(W16Host *host, GuestRegs *regs);
cpu_next_t k16_RegDeleteValue(W16Host *host, GuestRegs *regs);
cpu_next_t k16_RegEnumValue(W16Host *host, GuestRegs *regs);
cpu_next_t k16_RegQueryValue(W16Host *host, GuestRegs *regs);
cpu_next_t k16_RegQueryValueEx(W16Host *host, GuestRegs *regs);
cpu_next_t k16_RegSetValueEx(W16Host *host, GuestRegs *regs);
cpu_next_t k16_RegFlushKey(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetTempDrive(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetTempFileName(W16Host *host, GuestRegs *regs);
cpu_next_t k16_SetHandleCount(W16Host *host, GuestRegs *regs);
cpu_next_t k16_IsBadReadPtr(W16Host *host, GuestRegs *regs);
cpu_next_t k16_IsBadWritePtr(W16Host *host, GuestRegs *regs);
cpu_next_t k16_IsBadCodePtr(W16Host *host, GuestRegs *regs);
cpu_next_t k16_AccessResource(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalFix(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalUnfix(W16Host *host, GuestRegs *regs);
cpu_next_t k16_IsTask(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetNumTasks(W16Host *host, GuestRegs *regs);
cpu_next_t k16_FreeModule(W16Host *host, GuestRegs *regs);
cpu_next_t k16_IsBadStringPtr(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetCodeHandle(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetInstanceData(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalWire(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GlobalUnWire(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LoadModule(W16Host *host, GuestRegs *regs);
cpu_next_t k16_IsBadHugeReadPtr(W16Host *host, GuestRegs *regs);
cpu_next_t k16_IsBadHugeWritePtr(W16Host *host, GuestRegs *regs);
cpu_next_t k16_DirectedYield(W16Host *host, GuestRegs *regs);
cpu_next_t k16_AddAtom(W16Host *host, GuestRegs *regs);
cpu_next_t k16_DeleteAtom(W16Host *host, GuestRegs *regs);
cpu_next_t k16_FindAtom(W16Host *host, GuestRegs *regs);
cpu_next_t k16_GetAtomName(W16Host *host, GuestRegs *regs);
cpu_next_t k16_InitAtomTable(W16Host *host, GuestRegs *regs);
cpu_next_t k16_LocalShrink(W16Host *host, GuestRegs *regs);
cpu_next_t k16_SetSwapAreaSize(W16Host *host, GuestRegs *regs);
cpu_next_t k16_NetBIOSCall(W16Host *host, GuestRegs *regs);
cpu_next_t k16_DebugBreak(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateSolidBrush(W16Host *host, GuestRegs *regs);
cpu_next_t g16_DeleteDC(W16Host *host, GuestRegs *regs);
cpu_next_t g16_DeleteObject(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetBkColor(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetBkMode(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetDeviceCaps(W16Host *host, GuestRegs *regs);
cpu_next_t g16_PatBlt(W16Host *host, GuestRegs *regs);
cpu_next_t g16_StretchBlt(W16Host *host, GuestRegs *regs);
cpu_next_t g16_Rectangle(W16Host *host, GuestRegs *regs);
cpu_next_t g16_Ellipse(W16Host *host, GuestRegs *regs);
cpu_next_t g16_RoundRect(W16Host *host, GuestRegs *regs);
cpu_next_t g16_Polygon(W16Host *host, GuestRegs *regs);
cpu_next_t g16_Polyline(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetROP2(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetStretchBltMode(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetTextAlign(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetTextAlign(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetNearestColor(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetNearestPaletteIndex(W16Host *host, GuestRegs *regs);
cpu_next_t g16_ExtFloodFill(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetMapMode(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetMapMode(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetClipBox(W16Host *host, GuestRegs *regs);
cpu_next_t g16_IntersectClipRect(W16Host *host, GuestRegs *regs);
cpu_next_t g16_ExcludeClipRect(W16Host *host, GuestRegs *regs);
cpu_next_t g16_RectVisible(W16Host *host, GuestRegs *regs);
cpu_next_t g16_PtVisible(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateCompatibleBitmap(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateFont(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreatePatternBrush(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateHatchBrush(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateBrushIndirect(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreatePenIndirect(W16Host *host, GuestRegs *regs);
cpu_next_t g16_MulDiv(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetPaletteEntries(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreatePalette(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetSystemPaletteEntries(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateDIBitmap(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetDIBitsToDevice(W16Host *host, GuestRegs *regs);
cpu_next_t g16_LineTo(W16Host *host, GuestRegs *regs);
cpu_next_t g16_MoveTo(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetPixel(W16Host *host, GuestRegs *regs);
cpu_next_t g16_TextOut(W16Host *host, GuestRegs *regs);
cpu_next_t g16_BitBlt(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetCurrentPosition(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetDCOrg(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetBrushOrg(W16Host *host, GuestRegs *regs);
cpu_next_t g16_LineDDA(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetPixel(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetTextExtent(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetTextFace(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetTextMetrics(W16Host *host, GuestRegs *regs);
cpu_next_t g16_ExtTextOut(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetTextExtentPoint(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetObject(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetStockObject(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetTextColor(W16Host *host, GuestRegs *regs);
cpu_next_t g16_UnrealizeObject(W16Host *host, GuestRegs *regs);
cpu_next_t g16_DeleteMetaFile(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CopyMetaFile(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetMetaFileBits(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetMetaFileBits(W16Host *host, GuestRegs *regs);
cpu_next_t g16_EnumMetaFile(W16Host *host, GuestRegs *regs);
cpu_next_t g16_PlayMetaFileRecord(W16Host *host, GuestRegs *regs);
cpu_next_t g16_PlayMetaFile(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateMetaFile(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CloseMetaFile(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetWindowOrg(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetViewportOrg(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetViewportExt(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetWindowExt(W16Host *host, GuestRegs *regs);
cpu_next_t g16_OffsetWindowOrg(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetWindowOrg(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetViewportExtEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetWindowExtEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_OffsetWindowOrgEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetViewportExtEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetViewportOrgEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetWindowExtEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetWindowOrgEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_MoveToEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_ScaleViewportExtEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_LPtoDP(W16Host *host, GuestRegs *regs);
cpu_next_t g16_Arc(W16Host *host, GuestRegs *regs);
cpu_next_t g16_Pie(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetROP2(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateRectRgnIndirect(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateEllipticRgnIndirect(W16Host *host, GuestRegs *regs);
cpu_next_t g16_FillRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_OffsetRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetBitmapBits(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetBitmapBits(W16Host *host, GuestRegs *regs);
cpu_next_t g16_StretchDIBits(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetDIBits(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetDIBits(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateDiscardableBitmap(W16Host *host, GuestRegs *regs);
cpu_next_t g16_Escape(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateDC(W16Host *host, GuestRegs *regs);
cpu_next_t g16_EnumFonts(W16Host *host, GuestRegs *regs);
cpu_next_t g16_ResetDC(W16Host *host, GuestRegs *regs);
cpu_next_t g16_StartDoc(W16Host *host, GuestRegs *regs);
cpu_next_t g16_EndDoc(W16Host *host, GuestRegs *regs);
cpu_next_t g16_StartPage(W16Host *host, GuestRegs *regs);
cpu_next_t g16_EndPage(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetAbortProc(W16Host *host, GuestRegs *regs);
cpu_next_t g16_AbortDoc(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetMapperFlags(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetBitmapDimensionEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetBitmapDimensionEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetWindowOrgEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_EnumFontFamilies(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetCurrentPositionEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_RectInRegion(W16Host *host, GuestRegs *regs);
cpu_next_t g16_OffsetViewportOrg(W16Host *host, GuestRegs *regs);
cpu_next_t g16_OffsetViewportOrgEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_ScaleViewportExt(W16Host *host, GuestRegs *regs);
cpu_next_t g16_ScaleWindowExt(W16Host *host, GuestRegs *regs);
cpu_next_t g16_ScaleWindowExtEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetViewportOrg(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetViewportOrgEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetViewportExt(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetWindowExt(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetBitmapDimension(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetBitmapDimension(W16Host *host, GuestRegs *regs);
cpu_next_t g16_DPtoLP(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetMetaFile(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetMetaFileBitsBetter(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateBitmapIndirect(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetCharWidth(W16Host *host, GuestRegs *regs);
cpu_next_t g16_UpdateColors(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetPolyFillMode(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetPolyFillMode(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetStretchBltMode(W16Host *host, GuestRegs *regs);
cpu_next_t g16_AddFontResource(W16Host *host, GuestRegs *regs);
cpu_next_t g16_RemoveFontResource(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateScalableFontResource(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetAspectRatioFilter(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreatePolygonRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateRoundRectRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreatePolyPolygonRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateEllipticRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetRgnBox(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetClipRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_InvertRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_PaintRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_PtInRegion(W16Host *host, GuestRegs *regs);
cpu_next_t g16_EqualRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_OffsetClipRgn(W16Host *host, GuestRegs *regs);
cpu_next_t g16_PolyPolygon(W16Host *host, GuestRegs *regs);
cpu_next_t g16_CreateDIBPatternBrush(W16Host *host, GuestRegs *regs);
cpu_next_t g16_AnimatePalette(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetPaletteEntries(W16Host *host, GuestRegs *regs);
cpu_next_t g16_ResizePalette(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetSystemPaletteUse(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetSystemPaletteUse(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetOutlineTextMetrics(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetTextJustification(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetCharABCWidths(W16Host *host, GuestRegs *regs);
cpu_next_t g16_SetTextCharacterExtra(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetTextCharacterExtra(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetBrushOrg(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetBrushOrgEx(W16Host *host, GuestRegs *regs);
cpu_next_t g16_IsGDIObject(W16Host *host, GuestRegs *regs);
cpu_next_t g16_EnumObjects(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetRasterizerCaps(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetFontData(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetGlyphOutline(W16Host *host, GuestRegs *regs);
cpu_next_t g16_GetKerningPairs(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetCapture(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ReleaseCapture(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetFocus(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetFocus(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ClientToScreen(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ScreenToClient(W16Host *host, GuestRegs *regs);
cpu_next_t u16_WindowFromPoint(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsIconic(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetWindowRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetClientRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetWindowPlacement(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EnableWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsWindowEnabled(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetWindowText(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetWindowText(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetWindowTextLength(W16Host *host, GuestRegs *regs);
cpu_next_t u16_BringWindowToTop(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetParent(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsChild(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsWindowVisible(W16Host *host, GuestRegs *regs);
cpu_next_t u16_FindWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_MoveWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetActiveWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetActiveWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetCursor(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ShowCursor(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetSysModalWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetSysModalWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SysErrorBox(W16Host *host, GuestRegs *regs);

/* SysErrorBox's button codes (Windows 3.1's SEB_), and the mark of the default one. */
#define SEB_OK 1U
#define SEB_CANCEL 2U
#define SEB_RETRY 5U
#define SEB_IGNORE 7U
#define SEB_CLOSE 8U
#define SEB_DEFBUTTON 0x8000U

/**
 * @brief The white box (ADR-294): system-modal, up to three buttons by their SEB_ codes, 0
 * for none; the one chosen, by its slot in @p codes from 1
 */
int w16_white_box(W16Host *host, const char *title, const char *text, const uint16_t *codes);
cpu_next_t u16_FlashWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SystemParametersInfo(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetRectEmpty(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CopyRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsRectEmpty(W16Host *host, GuestRegs *regs);
cpu_next_t u16_PtInRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_OffsetRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_InflateRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IntersectRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_UnionRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_MessageBeep(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetKeyState(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetTopWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetWindowPos(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetParent(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetCapture(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EqualRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsZoomed(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetDlgCtrlID(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetDesktopWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SubtractRect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetTickCount(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetCurrentTime(W16Host *host, GuestRegs *regs);
cpu_next_t u16_RegisterWindowMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SendMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_PostMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetDoubleClickTime(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetClassWord(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetClassLong(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetCaretPos(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetKeyboardState(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetKeyboardState(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetWindowTask(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetUpdateRgn(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CreateIcon(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsCharAlphaNumeric(W16Host *host, GuestRegs *regs);
cpu_next_t u16_TrackPopupMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_TabbedTextOut(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetTabbedTextExtent(W16Host *host, GuestRegs *regs);
cpu_next_t u16_PostAppMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetMessagePos(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetMessageTime(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetCursor(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetAsyncKeyState(W16Host *host, GuestRegs *regs);
cpu_next_t u16_MapWindowPoints(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DialogBoxIndirectParam(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EnumChildWindows(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GrayString(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetCaretBlinkTime(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetCaretBlinkTime(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ClipCursor(W16Host *host, GuestRegs *regs);
cpu_next_t u16_OpenClipboard(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CloseClipboard(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EmptyClipboard(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetClipboardData(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetClipboardData(W16Host *host, GuestRegs *regs);
cpu_next_t u16_RegisterClipboardFormat(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsClipboardFormatAvailable(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetClipboardFormatName(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetClipboardViewer(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ChangeClipboardChain(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetWindowsHook(W16Host *host, GuestRegs *regs);
cpu_next_t u16_UnhookWindowsHook(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DefHookProc(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetWindowsHookEx(W16Host *host, GuestRegs *regs);
cpu_next_t u16_UnhookWindowsHookEx(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CallNextHookEx(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CallMsgFilter(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DefFrameProc(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DefMDIChildProc(W16Host *host, GuestRegs *regs);
cpu_next_t u16_TranslateMDISysAccel(W16Host *host, GuestRegs *regs);
cpu_next_t u16_BeginDeferWindowPos(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DeferWindowPos(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EndDeferWindowPos(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EnumTaskWindows(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetClassLong(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsCharAlpha(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EnumWindows(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ShowOwnedPopups(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ScrollWindowEx(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CreateCursor(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CreateDialogIndirect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CreateDialogIndirectParam(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DialogBoxIndirect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CountClipboardFormats(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EnumClipboardFormats(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetClipboardOwner(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ScrollDC(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EnableScrollBar(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetClassWord(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetDCEx(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetWindowPlacement(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DefDlgProc(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EnumProps(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetMenuItemBitmaps(W16Host *host, GuestRegs *regs);
cpu_next_t u16_LoadMenuIndirect(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ChangeMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EndMenu(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ExitWindows(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ExitWindowsExec(W16Host *host, GuestRegs *regs);
cpu_next_t u16_DlgDirList(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetQueueStatus(W16Host *host, GuestRegs *regs);
cpu_next_t u16_WNetGetConnection(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetMessageExtraInfo(W16Host *host, GuestRegs *regs);
cpu_next_t u16_OpenIcon(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CloseWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ArrangeIconicWindows(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CopyIcon(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CopyCursor(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetInputState(W16Host *host, GuestRegs *regs);
cpu_next_t u16_Keybd_Event(W16Host *host, GuestRegs *regs);
cpu_next_t u16_Mouse_Event(W16Host *host, GuestRegs *regs);
cpu_next_t u16_HiliteMenuItem(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsCharLower(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetPriorityClipboardFormat(W16Host *host, GuestRegs *regs);
cpu_next_t u16_LockWindowUpdate(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetDoubleClickTime(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetSysColors(W16Host *host, GuestRegs *regs);
cpu_next_t u16_WNetAddConnection(W16Host *host, GuestRegs *regs);
cpu_next_t u16_WNetGetCaps(W16Host *host, GuestRegs *regs);
cpu_next_t u16_WNetConnectDialog(W16Host *host, GuestRegs *regs);
cpu_next_t u16_WNetConnectionDialog(W16Host *host, GuestRegs *regs);
cpu_next_t u16_WNetCancelConnection(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ExcludeUpdateRgn(W16Host *host, GuestRegs *regs);
cpu_next_t u16_IsCharUpper(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ReplyMessage(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetOpenClipboardWindow(W16Host *host, GuestRegs *regs);
cpu_next_t u16_OpenComm(W16Host *host, GuestRegs *regs);
cpu_next_t u16_CloseComm(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EscapeCommFunction(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ReadComm(W16Host *host, GuestRegs *regs);
cpu_next_t u16_WriteComm(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetCommError(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetCommState(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetCommState(W16Host *host, GuestRegs *regs);
cpu_next_t u16_FlushComm(W16Host *host, GuestRegs *regs);
cpu_next_t u16_TransmitCommChar(W16Host *host, GuestRegs *regs);
cpu_next_t u16_UngetCommChar(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetCommBreak(W16Host *host, GuestRegs *regs);
cpu_next_t u16_ClearCommBreak(W16Host *host, GuestRegs *regs);
cpu_next_t u16_SetCommEventMask(W16Host *host, GuestRegs *regs);
cpu_next_t u16_GetCommEventMask(W16Host *host, GuestRegs *regs);
cpu_next_t u16_EnableCommNotification(W16Host *host, GuestRegs *regs);
cpu_next_t kb16_AnsiToOem(W16Host *host, GuestRegs *regs);
cpu_next_t kb16_OemToAnsi(W16Host *host, GuestRegs *regs);
cpu_next_t kb16_AnsiToOemBuff(W16Host *host, GuestRegs *regs);
cpu_next_t kb16_OemToAnsiBuff(W16Host *host, GuestRegs *regs);
cpu_next_t kb16_VkKeyScan(W16Host *host, GuestRegs *regs);
cpu_next_t kb16_GetKBCodePage(W16Host *host, GuestRegs *regs);
cpu_next_t kb16_GetKeyboardType(W16Host *host, GuestRegs *regs);
cpu_next_t kb16_MapVirtualKey(W16Host *host, GuestRegs *regs);
cpu_next_t kb16_GetKeyNameText(W16Host *host, GuestRegs *regs);
cpu_next_t kb16_ToAscii(W16Host *host, GuestRegs *regs);

/* SHELL (shell16.c). */
cpu_next_t sh16_ShellAbout(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_RegOpenKey(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_RegCreateKey(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_RegCloseKey(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_RegDeleteKey(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_RegSetValue(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_RegQueryValue(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_RegEnumKey(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_ExtractIcon(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_DragAcceptFiles(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_ShellExecute(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_FindExecutable(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_DragQueryFile(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_DragFinish(W16Host *host, GuestRegs *regs);
cpu_next_t sh16_DragQueryPoint(W16Host *host, GuestRegs *regs);

/* SOUND (sound16.c). */
cpu_next_t snd16_OpenSound(W16Host *host, GuestRegs *regs);
cpu_next_t snd16_NoDevice(W16Host *host, GuestRegs *regs);
cpu_next_t snd16_Wep(W16Host *host, GuestRegs *regs);

/* WinExec's children (exec16.c): the one an instance stands for, its usage and its path. */
W16Child *w16_child_of(W16Host *host, uint16_t instance);
uint16_t w16_child_usage(W16Host *host, const W16Child *child);
uint32_t w16_child_path(W16Host *host, const W16Child *child, char *out, uint32_t size);

/* Where OpenFile and LoadLibrary find a bare name (file16.c). */
void w16_search(W16Host *host, const char *name, char *found, uint32_t size);

/*
 * KERNEL's OpenFile for the host's own calls (file16.c): @p name a string of
 * the host's, the OFSTRUCT written at @p report, 0 for none; DOS's handle, or
 * FFFFh.
 */
uint16_t w16_open_file(W16Host *host, const char *name, uint32_t report, uint16_t style);

/* Where a resource lies: its module and its entry, the same for it every time. */
typedef struct
{
    const void *module;
    uint32_t entry;
} W16ResourcePlace;

/*
 * The bytes, in the module's own file, of the resource of @p type_far named
 * @p name_far (each a far name, or a number with no selector) in the module
 * @p instance names; NULL when it has none (res16.c).
 */
const uint8_t *w16_resource_bytes(W16Host *host, uint16_t instance, uint32_t type_far,
                                  uint32_t name_far, uint32_t *length_out, W16ResourcePlace *place);

/*
 * The same for the type numbered @p type and a name that the host has:
 * @p name, @p length long, or with NULL the number @p number (res16.c).
 */
const uint8_t *w16_resource_called(W16Host *host, uint16_t instance, uint16_t type,
                                   const char *name, uint32_t length, uint16_t number,
                                   uint32_t *length_out);

/*
 * The same for a type named by @p type, a host string, as "WAVE" (res16.c).
 */
const uint8_t *w16_resource_of_type(W16Host *host, uint16_t instance, const char *type,
                                    uint32_t name_far, uint32_t *length_out);

/* MMSYSTEM's built entries (mm16.c, ADR-392). */
cpu_next_t mm16_Wep(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_sndPlaySound(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_PlaySound(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_mmsystemGetVersion(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_NoDevices(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_waveOutGetNumDevs(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_waveOutGetDevCaps(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_waveOutGetErrorText(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_timeGetSystemTime(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_timeGetDevCaps(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_timePeriod(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_mciSendCommand(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_mciGetErrorString(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_timeGetTime(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_timeSetEvent(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_timeKillEvent(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_mmioAscend(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_mmioClose(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_mmioDescend(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_mmioOpen(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_mmioRead(W16Host *host, GuestRegs *regs);
cpu_next_t mm16_mmioSeek(W16Host *host, GuestRegs *regs);

/* COMMDLG's built entries (comm16.c, ADR-891). */
cpu_next_t cd16_GetOpenFileName(W16Host *host, GuestRegs *regs);
cpu_next_t cd16_GetSaveFileName(W16Host *host, GuestRegs *regs);
cpu_next_t cd16_ChooseColor(W16Host *host, GuestRegs *regs);
cpu_next_t cd16_ChooseFont(W16Host *host, GuestRegs *regs);
cpu_next_t cd16_FindText(W16Host *host, GuestRegs *regs);
cpu_next_t cd16_ReplaceText(W16Host *host, GuestRegs *regs);
cpu_next_t cd16_PrintDlg(W16Host *host, GuestRegs *regs);
cpu_next_t cd16_CommDlgExtendedError(W16Host *host, GuestRegs *regs);
cpu_next_t cd16_GetFileTitle(W16Host *host, GuestRegs *regs);

/* TOOLHELP's built entries (tool16.c). */
cpu_next_t th16_TaskFirst(W16Host *host, GuestRegs *regs);
cpu_next_t th16_TaskNext(W16Host *host, GuestRegs *regs);
cpu_next_t th16_TaskFindHandle(W16Host *host, GuestRegs *regs);
cpu_next_t th16_MemManInfo(W16Host *host, GuestRegs *regs);
cpu_next_t th16_TerminateApp(W16Host *host, GuestRegs *regs);
/* A program told of its faults (told16.c). */
cpu_next_t th16_InterruptRegister(W16Host *host, GuestRegs *regs);
cpu_next_t th16_InterruptUnRegister(W16Host *host, GuestRegs *regs);
/* Whether @p task, or NULL for the caller's own, is this program's. */
bool w16_task_is_own(const W16Host *host, uint16_t task);
/* The fault at @p regs told to the task's routine, which @p regs then enter; false for none. */
bool w16_fault_told(W16Host *host, GuestRegs *regs, uint16_t number);
/* The routine has returned without taking the fault. */
cpu_next_t w16_fault_back(W16Host *host, GuestRegs *regs);
/* The modules and the global blocks (walk16.c). */
cpu_next_t th16_GlobalHandleToSel(W16Host *host, GuestRegs *regs);
cpu_next_t th16_GlobalFirst(W16Host *host, GuestRegs *regs);
cpu_next_t th16_GlobalNext(W16Host *host, GuestRegs *regs);
cpu_next_t th16_GlobalInfo(W16Host *host, GuestRegs *regs);
cpu_next_t th16_GlobalEntryHandle(W16Host *host, GuestRegs *regs);
cpu_next_t th16_GlobalEntryModule(W16Host *host, GuestRegs *regs);
cpu_next_t th16_ModuleFirst(W16Host *host, GuestRegs *regs);
cpu_next_t th16_ModuleNext(W16Host *host, GuestRegs *regs);
cpu_next_t th16_ModuleFindName(W16Host *host, GuestRegs *regs);
cpu_next_t th16_ModuleFindHandle(W16Host *host, GuestRegs *regs);
cpu_next_t th16_SystemHeapInfo(W16Host *host, GuestRegs *regs);
cpu_next_t th16_TimerCount(W16Host *host, GuestRegs *regs);

/* DDEML's built entries (ddeml16.c). */
cpu_next_t dd16_DdeInitialize(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeUninitialize(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeConnect(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeDisconnect(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeQueryConvInfo(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeSetUserHandle(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeClientTransaction(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeAbandonTransaction(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdePostAdvise(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeCreateDataHandle(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeAddData(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeGetData(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeAccessData(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeUnaccessData(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeFreeDataHandle(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeGetLastError(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeCreateStringHandle(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeFreeStringHandle(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeQueryString(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeKeepStringHandle(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeNameService(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeCmpStringHandles(W16Host *host, GuestRegs *regs);
cpu_next_t dd16_DdeEnableCallback(W16Host *host, GuestRegs *regs);

/* LZEXPAND's built entries (lz16.c). */
cpu_next_t lz16_LZCopy(W16Host *host, GuestRegs *regs);
cpu_next_t lz16_LZOpenFile(W16Host *host, GuestRegs *regs);
cpu_next_t lz16_LZInit(W16Host *host, GuestRegs *regs);
cpu_next_t lz16_LZSeek(W16Host *host, GuestRegs *regs);
cpu_next_t lz16_LZRead(W16Host *host, GuestRegs *regs);
cpu_next_t lz16_LZClose(W16Host *host, GuestRegs *regs);
cpu_next_t lz16_LZStart(W16Host *host, GuestRegs *regs);
cpu_next_t lz16_LZDone(W16Host *host, GuestRegs *regs);
cpu_next_t lz16_GetExpandedName(W16Host *host, GuestRegs *regs);

cpu_next_t sy16_InquireSystem(W16Host *host, GuestRegs *regs);
cpu_next_t sy16_GetSystemMSecCount(W16Host *host, GuestRegs *regs);

/* VER's built entries (ver16.c, ADR-511). */
cpu_next_t ver16_GetFileVersionInfoSize(W16Host *host, GuestRegs *regs);
cpu_next_t ver16_GetFileVersionInfo(W16Host *host, GuestRegs *regs);
cpu_next_t ver16_VerLanguageName(W16Host *host, GuestRegs *regs);
cpu_next_t fp16_FPMath(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_accept(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_bind(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_closesocket(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_connect(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_getpeername(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_getsockname(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_getsockopt(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_swap_long(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_swap_word(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_inet_addr(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_inet_ntoa(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_ioctlsocket(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_listen(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_recv(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_recvfrom(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_select(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_send(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_sendto(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_setsockopt(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_shutdown(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_socket(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_gethostbyaddr(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_gethostbyname(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_getprotobyname(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_getprotobynumber(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_getservbyname(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_getservbyport(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_gethostname(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSAAsyncSelect(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSAAsyncGetHostByAddr(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSAAsyncGetHostByName(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSAAsyncGetProtoByNumber(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSAAsyncGetProtoByName(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSAAsyncGetServByPort(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSAAsyncGetServByName(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSACancelAsyncRequest(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSASetBlockingHook(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSAUnhookBlockingHook(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSAGetLastError(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSASetLastError(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSACancelBlockingCall(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSAIsBlocking(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSAStartup(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16_WSACleanup(W16Host *host, GuestRegs *regs);
cpu_next_t wsk16___WSAFDIsSet(W16Host *host, GuestRegs *regs);
cpu_next_t ver16_VerQueryValue(W16Host *host, GuestRegs *regs);
cpu_next_t ver16_VerFindFile(W16Host *host, GuestRegs *regs);

/* The task's libraries (module16.c): -1 when none is the one asked for. By its module's name; by
 * that or its file's, as GetModuleHandle finds one; and by a handle. */
int32_t w16_library_named(const W16Host *host, const char *name, uint32_t length);
int32_t w16_library_called(const W16Host *host, const char *name, uint32_t length);
int32_t w16_library_imported(const W16Host *host, const char *name, uint32_t length);
int32_t w16_library_of(const W16Host *host, uint16_t handle);

/* Whether @p name is the program's own module, from which its libraries may import. */
bool w16_is_program(const W16Host *host, const char *name, uint32_t length);

/** @brief The bytes of a segment, by its selector; 0 for one that is none. */
uint32_t w16_segment_size(W16Host *host, uint16_t selector);

/**
 * @brief The number by which USER32 knows the module that @p handle names:
 * its handle, its instance, or any segment or block that is its own.
 *
 * @return False when it names none.
 */
bool w16_module32(W16Host *host, uint16_t handle, uint32_t *module_out);

/**
 * @brief The 32-bit procedure USER32 is to call for 16-bit procedure @p far16
 * of @p kind: its thunk, made once; a THUNK entry's own 32-bit procedure.
 */
uint32_t w16_proc32(W16Host *host, uint32_t far16, w16_proc_t kind);

/**
 * @brief The 16-bit procedure 16-bit code is to call for 32-bit procedure @p
 * proc32: its THUNK entry, made once; a thunk's own 16-bit procedure.
 */
uint32_t w16_proc16(W16Host *host, uint32_t proc32);

/**
 * @brief The thunk that stands before 32-bit procedure @p proc32 and shows a
 * hook what it is sent, made once; @p proc32 itself when it is a thunk, or
 * with no room for one.
 */
uint32_t w16_proc_shown(W16Host *host, uint32_t proc32);

/** @brief Whether two messages are one: their window, their number and both parameters. */
bool w16_message_same(const W16Message *a, const W16Message *b);

/**
 * @brief A 32-bit message for 16-bit code: converted, its structures and
 * texts copied below @p stack's SP, which it lowers; or one Win16 lacks, or
 * one it cannot convert (no room).
 */
w16_message_t w16_message_to16(W16Host *host, const W16Message *in, W16Converted *out,
                               GuestRegs *stack);

/** @brief @p given, a text or a buffer of 16-bit code's, holds until w16_take_back. */
void w16_give(W16Host *host, W16Given *given, uint32_t flat, uint32_t far);
void w16_take_back(W16Host *host, const W16Given *given);

/**
 * @brief A 16-bit message for 32-bit code: converted, its structures copied
 * into @p out's buffer; or one whose conversion is not built.
 */
w16_message_t w16_message_to32(W16Host *host, const W16Message *in, W16Converted *out);

/**
 * @brief A Throw goes on (catch16.c): the registers Catch left when this is
 * its level of calls, else the level stops, as the ones around it will.
 */
cpu_next_t w16_throw_on(W16Host *host, GuestRegs *regs);

/** @brief As w16_message_to32, for a message that 16-bit code gives 32-bit procedure @p proc32. */
w16_message_t w16_message_for(W16Host *host, uint32_t proc32, const W16Message *in,
                              W16Converted *out);

/** @brief 16-bit code's answer (DX:AX) to a message, as its 32-bit sender takes it. */
uint32_t w16_answer_to32(W16Host *host, const W16Message *message32, uint32_t answer16,
                         const W16Converted *converted);

/** @brief 32-bit code's answer to a message, as its 16-bit sender takes it in DX:AX. */
uint32_t w16_answer_to16(W16Host *host, const W16Message *message16, uint32_t answer32,
                         const W16Converted *converted);

/**
 * @brief A queue's message as MSG16: false for one Win16 lacks, which its
 * caller hands to 32-bit code's own answer. A timer's procedure in lParam is
 * the procedure 16-bit code knows; a message whose parameters cannot cross
 * goes as it is, wParam cut (PROVISIONAL).
 */
bool w16_queue_to16(W16Host *host, const W16QueueMessage *in, uint8_t *out);

/** @brief MSG16 as a queue's message; false for one whose conversion is not built. */
bool w16_queue_to32(W16Host *host, const uint8_t *in, W16QueueMessage *out);

/** @brief An MDI client's CLIENTCREATESTRUCT at @p far, as the eight bytes USER32's client reads.
 */
bool w16_client_to32(W16Host *host, uint32_t far, uint8_t *out);

/**
 * @brief The MSG at @p flat that a message hook is shown, as MSG16 below
 * @p stack's SP; false for a message Win16 lacks.
 */
bool w16_filtered_to16(W16Host *host, uint32_t flat, GuestRegs *stack, uint32_t *far_out);

/** @brief What a hook left in that MSG16, back in the MSG at @p flat. */
bool w16_filtered_back(W16Host *host, uint32_t far, uint32_t flat);

/** @brief A WH_CALLWNDPROC hook's CWPSTRUCT of @p message16, below @p stack's SP. */
bool w16_sent_to16(W16Host *host, const W16Message *message16, GuestRegs *stack, uint32_t *far_out);

/** @brief What the hook left in the CWPSTRUCT at @p far, as the message. */
void w16_sent_back(W16Host *host, uint32_t far, W16Message *message16);

/**
 * @brief A WH_CBT hook's parameters for 16-bit code, their structures copied
 * below @p stack's SP; false for a code whose own have no copy.
 */
bool w16_training_to16(W16Host *host, uint32_t code, uint32_t wparam, uint32_t lparam,
                       GuestRegs *stack, uint16_t *wparam_out, uint32_t *lparam_out);

/** @brief The file of the task's module or of a library's, by its module or its instance. */
const char *w16_module_path(W16Host *host, uint16_t handle);

/**
 * @brief The system module that @p name names: by its file's name, or its own,
 * with any extension or none @p to_load it, exactly for GetModuleHandle.
 */
bool w16_system_named(const char *name, uint32_t length, bool to_load, w16_module_t *module_out);

/** @brief A system module's handle, or its instance, made when it is first asked for. */
uint16_t w16_system_handle(W16Host *host, w16_module_t module, bool instance);

/** @brief The system module whose handle or instance @p handle is; false for none. */
bool w16_system_of(const W16Host *host, uint16_t handle, w16_module_t *module_out);

/** @brief Where Windows has a system module's file, till the next call. */
const char *w16_system_path(W16Host *host, w16_module_t module);

/** @brief A DOS handle of the file at @p path, its next byte read @p offset's; or HFILE_ERROR. */
uint16_t w16_open_at(W16Host *host, GuestRegs *regs, const char *path, uint32_t offset);

/** @brief "USER!MSG_xxxx", the name an unconvertible 16-bit message ends its task with. */
void w16_message_name(uint32_t message16, char *out, uint32_t size);

/** @brief The end of a task whose code sent a message that cannot be converted, which it names. */
cpu_next_t w16_unconvertible(W16Host *host, uint32_t message16);

/** @brief A 32-bit thunk's call: its 16-bit procedure called on the task's stack. */
uint32_t w16_proc_call(W16Host *host, uint32_t slot, uint32_t hwnd, uint32_t message,
                       uint32_t wparam, uint32_t lparam);

/*
 * A 16-bit procedure that an entry calls while it serves its caller, once for
 * each thing of a walk: EnumChildWindows' and its like.
 */
typedef struct
{
    W16Host *host;
    /* The task's registers as each call begins: the entry's, AX and DS its DGROUP. */
    GuestRegs regs;
    uint32_t proc;
    /* What the program asked to be handed with each call. */
    uint32_t data;
} W16Callback;

/** @brief A callback to @p proc for the entry @p regs called. */
W16Callback w16_callback(W16Host *host, const GuestRegs *regs, uint32_t proc, uint32_t data);

/**
 * @brief One call of it, @p count words pushed in order: its answer, DX:AX;
 * 0 where there is no procedure, or the call did not come back.
 */
uint32_t w16_call_back(const W16Callback *callback, const uint16_t *words, uint32_t count);

/** @brief The THUNK block's entry @p index, called from 16-bit code. */
cpu_next_t w16_thunk_entry(W16Host *host, uint16_t index, GuestRegs *regs);

/** @brief A window's low word for 16-bit code, remembered so that it widens back. */
uint16_t w16_window16(W16Host *host, uint32_t hwnd);

/**
 * @brief The window 16-bit code's @p low names: the value last seen for it
 * while that window lives, else any process's window found with that low
 * word, else @p low as it is.
 */
uint32_t w16_window32(W16Host *host, uint16_t low);

/** @brief A DC's, a menu's or an icon's low word for 16-bit code, remembered. */
uint16_t w16_object16(W16Host *host, w16_handle_t kind, uint32_t full);

/** @brief The DC, menu or icon @p low names: the value last seen for it, else @p low. */
uint32_t w16_object32(W16Host *host, w16_handle_t kind, uint16_t low);

/** @brief The global block with @p icon's picture (iconmem16.c); 0 for what is no icon or cursor.
 */
uint16_t w16_icon_memory(W16Host *host, uint16_t icon);

/** @brief The block that @p handle locks: its own, or an icon's (heap16.c). */
uint16_t w16_block_of(W16Host *host, uint16_t handle);

/** @brief The block of an icon that is destroyed goes with it. */
void w16_icon_forget(W16Host *host, uint16_t icon);
uint16_t w16_library_instance(const W16Library *library);
/**
 * @brief A library and what it needs, loaded unless they are already: by its
 * file's name, or as a module @p imported from, whose file is its name with
 * .DLL. It counts as used, and starts, with w16_library_begin.
 */
bool w16_library_load(W16Host *host, const char *name, uint32_t length, bool imported,
                      uint32_t *index_out, uint16_t *error_out);
/** @brief The libraries that the program imports from, loaded; false when one cannot be. */
bool w16_program_needs(W16Host *host);
/**
 * @brief One use more of @p library, or for NULL of the program's, and of all
 * that it needs; those not started yet start, each after what it needs, on
 * the stack @p stack names. False when one refused.
 */
bool w16_library_begin(W16Host *host, W16Library *library, const GuestRegs *stack);
void w16_library_free(W16Host *host, uint32_t index, const GuestRegs *stack);
/** @brief The task's end: every library's WEP, the last loaded first. */
void w16_libraries_end(W16Host *host, const GuestRegs *stack);

/**
 * @brief WIN87EM's own start, before a module that imports it runs: the
 * task's coprocessor as the library leaves it. Nothing when no module wants
 * it, and once a task: a library loaded later finds the coprocessor in use.
 */
bool w16_float_start(W16Host *host, const GuestRegs *stack);

/**
 * @brief INT 3Dh, a program's wait for the coprocessor, @p regs behind it: an
 * error its control word does not mask is told to its handler, where @p regs
 * then are. False when one waits and no handler can take it.
 */
bool w16_float_wait(W16Host *host, GuestRegs *regs);

/**
 * @brief An error the processor raised at @p regs: the task goes on there, or
 * at the instruction that made it, with the coprocessor's own answer. False
 * when no module of the task's has WIN87EM.
 */
bool w16_float_error(W16Host *host, GuestRegs *regs);

/*
 * What Windows 95 tells a 16-bit program (W1, Q101VERS): Windows 3.95 on DOS
 * 7.10, and the flags of enhanced mode in protected mode on a 486 with a
 * coprocessor and paging. A tile's selectors are 8 apart, 1 << 3.
 */
#define W16_VERSION 0x070A5F03UL
#define W16_WINFLAGS 0x2C29U
#define W16_AHSHIFT 3U

/* KERNEL's constant entries this host gives values: their ordinals. */
#define W16_KERNEL_AHSHIFT 113U
#define W16_KERNEL_AHINCR 114U
#define W16_KERNEL_WINFLAGS 178U

/**
 * @brief The value of KERNEL's constant entry @p ordinal, false for one not
 * built, whose references get 0 (PROVISIONAL: the real-mode selectors such
 * as __0040H need bases in the low megabyte).
 */
bool k16_constant(uint16_t ordinal, uint16_t *value_out);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_W16_HANDLERS_H_ */
