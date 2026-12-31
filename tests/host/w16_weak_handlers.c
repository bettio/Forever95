/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The entries whose handlers call Win32 themselves (USER's windows, GDI's)
 * are built into W16HOST.EXE alone, while the host's tests link the
 * registries that name every handler. Each handler has a weak stand-in
 * here, which a handler built into the tests replaces.
 */

#include "g16_registry.h"
#include "k16_registry.h"
#include "kb16_registry.h"
#include "u16_registry.h"
#include "w16_handlers.h"

#define W16_WEAK(ordinal, name, kind, bytes, handler)                                              \
    __attribute__((weak)) cpu_next_t handler(W16Host *host, GuestRegs *regs)                       \
    {                                                                                              \
        (void) host;                                                                               \
        (void) regs;                                                                               \
        return CpuStop;                                                                            \
    }

W16_KERNEL_ENTRIES(W16_WEAK)
W16_USER_ENTRIES(W16_WEAK)
W16_GDI_ENTRIES(W16_WEAK)

/* MMSYSTEM's (mm16.c, over WINMM), some of which serve several entries, each once. */
#define W16_WEAK_HANDLER(handler) W16_WEAK(0, none, W16Pascal, 0, handler)

W16_WEAK_HANDLER(mm16_Wep)
W16_WEAK_HANDLER(mm16_sndPlaySound)
W16_WEAK_HANDLER(mm16_PlaySound)
W16_WEAK_HANDLER(mm16_mmsystemGetVersion)
W16_WEAK_HANDLER(mm16_NoDevices)
W16_WEAK_HANDLER(mm16_waveOutGetNumDevs)
W16_WEAK_HANDLER(mm16_waveOutGetDevCaps)
W16_WEAK_HANDLER(mm16_waveOutGetErrorText)
W16_WEAK_HANDLER(mm16_timeGetSystemTime)
W16_WEAK_HANDLER(mm16_timeGetDevCaps)
W16_WEAK_HANDLER(mm16_timePeriod)
W16_WEAK_HANDLER(mm16_timeGetTime)
W16_WEAK_HANDLER(mm16_mciSendCommand)
W16_WEAK_HANDLER(mm16_mciGetErrorString)
W16_WEAK_HANDLER(mm16_mmioAscend)
W16_WEAK_HANDLER(mm16_mmioClose)
W16_WEAK_HANDLER(mm16_mmioDescend)
W16_WEAK_HANDLER(mm16_mmioOpen)
W16_WEAK_HANDLER(mm16_mmioRead)
W16_WEAK_HANDLER(mm16_mmioSeek)
W16_WEAK_HANDLER(mm16_timeSetEvent)
W16_WEAK_HANDLER(mm16_timeKillEvent)

/* KEYBOARD's that ask USER32 and KERNEL32 (input16.c). */
W16_WEAK_HANDLER(kb16_VkKeyScan)
W16_WEAK_HANDLER(kb16_GetKBCodePage)
W16_WEAK_HANDLER(kb16_GetKeyboardType)
W16_WEAK_HANDLER(kb16_MapVirtualKey)
W16_WEAK_HANDLER(kb16_GetKeyNameText)
W16_WEAK_HANDLER(kb16_ToAscii)

/* SHELL's registry (reg16.c, over ADVAPI32) and its icons (icon16.c, over SHELL32). */
W16_WEAK_HANDLER(sh16_RegOpenKey)
W16_WEAK_HANDLER(sh16_RegCreateKey)
W16_WEAK_HANDLER(sh16_RegCloseKey)
W16_WEAK_HANDLER(sh16_RegDeleteKey)
W16_WEAK_HANDLER(sh16_RegSetValue)
W16_WEAK_HANDLER(sh16_RegQueryValue)
W16_WEAK_HANDLER(sh16_RegEnumKey)
W16_WEAK_HANDLER(sh16_ExtractIcon)
W16_WEAK_HANDLER(sh16_DragAcceptFiles)
W16_WEAK_HANDLER(sh16_ShellExecute)
W16_WEAK_HANDLER(sh16_FindExecutable)

/* COMMDLG's (comm16.c, over COMDLG32.DLL). */
W16_WEAK_HANDLER(cd16_GetOpenFileName)
W16_WEAK_HANDLER(cd16_GetSaveFileName)
W16_WEAK_HANDLER(cd16_ChooseColor)
W16_WEAK_HANDLER(cd16_ChooseFont)
W16_WEAK_HANDLER(cd16_FindText)
W16_WEAK_HANDLER(cd16_ReplaceText)
W16_WEAK_HANDLER(cd16_PrintDlg)
W16_WEAK_HANDLER(cd16_CommDlgExtendedError)
W16_WEAK_HANDLER(cd16_GetFileTitle)

/* TOOLHELP's (tool16.c, over KERNEL32's snapshot). */
W16_WEAK_HANDLER(th16_TaskFirst)
W16_WEAK_HANDLER(th16_TaskNext)
W16_WEAK_HANDLER(th16_TaskFindHandle)
W16_WEAK_HANDLER(th16_MemManInfo)
W16_WEAK_HANDLER(th16_TerminateApp)
W16_WEAK_HANDLER(th16_GlobalHandleToSel)
W16_WEAK_HANDLER(th16_GlobalFirst)
W16_WEAK_HANDLER(th16_GlobalNext)
W16_WEAK_HANDLER(th16_GlobalInfo)
W16_WEAK_HANDLER(th16_GlobalEntryHandle)
W16_WEAK_HANDLER(th16_GlobalEntryModule)
W16_WEAK_HANDLER(th16_ModuleFirst)
W16_WEAK_HANDLER(th16_ModuleNext)
W16_WEAK_HANDLER(th16_ModuleFindName)
W16_WEAK_HANDLER(th16_ModuleFindHandle)
W16_WEAK_HANDLER(th16_SystemHeapInfo)
W16_WEAK_HANDLER(th16_TimerCount)

/* DDEML's (ddeml16.c, over USER32's). */
W16_WEAK_HANDLER(dd16_DdeInitialize)
W16_WEAK_HANDLER(dd16_DdeUninitialize)
W16_WEAK_HANDLER(dd16_DdeConnect)
W16_WEAK_HANDLER(dd16_DdeDisconnect)
W16_WEAK_HANDLER(dd16_DdeQueryConvInfo)
W16_WEAK_HANDLER(dd16_DdeSetUserHandle)
W16_WEAK_HANDLER(dd16_DdeClientTransaction)
W16_WEAK_HANDLER(dd16_DdeAbandonTransaction)
W16_WEAK_HANDLER(dd16_DdePostAdvise)
W16_WEAK_HANDLER(dd16_DdeCreateDataHandle)
W16_WEAK_HANDLER(dd16_DdeAddData)
W16_WEAK_HANDLER(dd16_DdeGetData)
W16_WEAK_HANDLER(dd16_DdeAccessData)
W16_WEAK_HANDLER(dd16_DdeUnaccessData)
W16_WEAK_HANDLER(dd16_DdeFreeDataHandle)
W16_WEAK_HANDLER(dd16_DdeGetLastError)
W16_WEAK_HANDLER(dd16_DdeCreateStringHandle)
W16_WEAK_HANDLER(dd16_DdeFreeStringHandle)
W16_WEAK_HANDLER(dd16_DdeQueryString)
W16_WEAK_HANDLER(dd16_DdeKeepStringHandle)
W16_WEAK_HANDLER(dd16_DdeNameService)
W16_WEAK_HANDLER(dd16_DdeCmpStringHandles)
W16_WEAK_HANDLER(dd16_DdeEnableCallback)

/* LZEXPAND's (lz16.c, over DOS's files). */
W16_WEAK_HANDLER(lz16_LZCopy)
W16_WEAK_HANDLER(lz16_LZOpenFile)
W16_WEAK_HANDLER(lz16_LZInit)
W16_WEAK_HANDLER(lz16_LZSeek)
W16_WEAK_HANDLER(lz16_LZRead)
W16_WEAK_HANDLER(lz16_LZClose)
W16_WEAK_HANDLER(lz16_LZStart)
W16_WEAK_HANDLER(lz16_LZDone)
W16_WEAK_HANDLER(lz16_GetExpandedName)
W16_WEAK_HANDLER(sy16_InquireSystem)
W16_WEAK_HANDLER(sy16_GetSystemMSecCount)

/* VER's (ver16.c, over VERSION.DLL). */
W16_WEAK_HANDLER(ver16_GetFileVersionInfoSize)
W16_WEAK_HANDLER(ver16_GetFileVersionInfo)
W16_WEAK_HANDLER(ver16_VerLanguageName)
W16_WEAK_HANDLER(ver16_VerFindFile)
W16_WEAK_HANDLER(ver16_VerQueryValue)

/* WINSOCK's (winsock16.c, over WSOCK32.DLL). */
W16_WEAK_HANDLER(wsk16_accept)
W16_WEAK_HANDLER(wsk16_bind)
W16_WEAK_HANDLER(wsk16_closesocket)
W16_WEAK_HANDLER(wsk16_connect)
W16_WEAK_HANDLER(wsk16_getpeername)
W16_WEAK_HANDLER(wsk16_getsockname)
W16_WEAK_HANDLER(wsk16_getsockopt)
W16_WEAK_HANDLER(wsk16_swap_long)
W16_WEAK_HANDLER(wsk16_swap_word)
W16_WEAK_HANDLER(wsk16_inet_addr)
W16_WEAK_HANDLER(wsk16_inet_ntoa)
W16_WEAK_HANDLER(wsk16_ioctlsocket)
W16_WEAK_HANDLER(wsk16_listen)
W16_WEAK_HANDLER(wsk16_recv)
W16_WEAK_HANDLER(wsk16_recvfrom)
W16_WEAK_HANDLER(wsk16_select)
W16_WEAK_HANDLER(wsk16_send)
W16_WEAK_HANDLER(wsk16_sendto)
W16_WEAK_HANDLER(wsk16_setsockopt)
W16_WEAK_HANDLER(wsk16_shutdown)
W16_WEAK_HANDLER(wsk16_socket)
W16_WEAK_HANDLER(wsk16_gethostbyaddr)
W16_WEAK_HANDLER(wsk16_gethostbyname)
W16_WEAK_HANDLER(wsk16_getprotobyname)
W16_WEAK_HANDLER(wsk16_getprotobynumber)
W16_WEAK_HANDLER(wsk16_getservbyname)
W16_WEAK_HANDLER(wsk16_getservbyport)
W16_WEAK_HANDLER(wsk16_gethostname)
W16_WEAK_HANDLER(wsk16_WSAAsyncSelect)
W16_WEAK_HANDLER(wsk16_WSAAsyncGetHostByAddr)
W16_WEAK_HANDLER(wsk16_WSAAsyncGetHostByName)
W16_WEAK_HANDLER(wsk16_WSAAsyncGetProtoByNumber)
W16_WEAK_HANDLER(wsk16_WSAAsyncGetProtoByName)
W16_WEAK_HANDLER(wsk16_WSAAsyncGetServByPort)
W16_WEAK_HANDLER(wsk16_WSAAsyncGetServByName)
W16_WEAK_HANDLER(wsk16_WSACancelAsyncRequest)
W16_WEAK_HANDLER(wsk16_WSASetBlockingHook)
W16_WEAK_HANDLER(wsk16_WSAUnhookBlockingHook)
W16_WEAK_HANDLER(wsk16_WSAGetLastError)
W16_WEAK_HANDLER(wsk16_WSASetLastError)
W16_WEAK_HANDLER(wsk16_WSACancelBlockingCall)
W16_WEAK_HANDLER(wsk16_WSAIsBlocking)
W16_WEAK_HANDLER(wsk16_WSAStartup)
W16_WEAK_HANDLER(wsk16_WSACleanup)
W16_WEAK_HANDLER(wsk16___WSAFDIsSet)
