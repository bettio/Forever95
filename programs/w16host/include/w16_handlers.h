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
cpu_next_t u16_InitApp(W16Host *host, GuestRegs *regs);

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
