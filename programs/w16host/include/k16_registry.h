/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KERNEL's built entries, in ordinal order: the ordinal, Windows 95's name
 * for it, how it is called, the bytes a Pascal callee drops, and its handler.
 * Every line names an export of Windows 95's KRNL386.EXE at its ordinal,
 * which host.w16_modules holds it to, so nothing Windows 95 lacks is built.
 */
#ifndef _W16HOST_K16_REGISTRY_H_
#define _W16HOST_K16_REGISTRY_H_

#define W16_KERNEL_ENTRIES(X)                                                                      \
    X(3, GETVERSION, W16Pascal, 0, k16_GetVersion)                                                 \
    X(4, LOCALINIT, W16Pascal, 6, k16_LocalInit)                                                   \
    X(5, LOCALALLOC, W16Pascal, 4, k16_LocalAlloc)                                                 \
    X(6, LOCALREALLOC, W16Pascal, 6, k16_LocalReAlloc)                                             \
    X(7, LOCALFREE, W16Pascal, 2, k16_LocalFree)                                                   \
    X(8, LOCALLOCK, W16Pascal, 2, k16_LocalLock)                                                   \
    X(9, LOCALUNLOCK, W16Pascal, 2, k16_LocalUnlock)                                               \
    X(10, LOCALSIZE, W16Pascal, 2, k16_LocalSize)                                                  \
    X(11, LOCALHANDLE, W16Pascal, 2, k16_LocalHandle)                                              \
    X(12, LOCALFLAGS, W16Pascal, 2, k16_LocalFlags)                                                \
    X(13, LOCALCOMPACT, W16Pascal, 2, k16_LocalCompact)                                            \
    X(15, GLOBALALLOC, W16Pascal, 6, k16_GlobalAlloc)                                              \
    X(16, GLOBALREALLOC, W16Pascal, 8, k16_GlobalReAlloc)                                          \
    X(17, GLOBALFREE, W16Pascal, 2, k16_GlobalFree)                                                \
    X(18, GLOBALLOCK, W16Pascal, 2, k16_GlobalLock)                                                \
    X(19, GLOBALUNLOCK, W16Pascal, 2, k16_GlobalUnlock)                                            \
    X(20, GLOBALSIZE, W16Pascal, 2, k16_GlobalSize)                                                \
    X(21, GLOBALHANDLE, W16Pascal, 2, k16_GlobalHandle)                                            \
    X(22, GLOBALFLAGS, W16Pascal, 2, k16_GlobalFlags)                                              \
    X(23, LOCKSEGMENT, W16Pascal, 2, k16_LockSegment)                                              \
    X(24, UNLOCKSEGMENT, W16Pascal, 2, k16_UnlockSegment)                                          \
    X(25, GLOBALCOMPACT, W16Pascal, 4, k16_GlobalCompact)                                          \
    X(29, YIELD, W16Pascal, 0, k16_Yield)                                                          \
    X(30, WAITEVENT, W16Pascal, 2, k16_WaitEvent)                                                  \
    X(36, GETCURRENTTASK, W16Pascal, 0, k16_GetCurrentTask)                                        \
    X(37, GETCURRENTPDB, W16Pascal, 0, k16_GetCurrentPDB)                                          \
    X(45, LOADMODULE, W16Pascal, 8, k16_LoadModule)                                                \
    X(46, FREEMODULE, W16Pascal, 2, k16_FreeModule)                                                \
    X(47, GETMODULEHANDLE, W16Pascal, 4, k16_GetModuleHandle)                                      \
    X(48, GETMODULEUSAGE, W16Pascal, 2, k16_GetModuleUsage)                                        \
    X(49, GETMODULEFILENAME, W16Pascal, 8, k16_GetModuleFileName)                                  \
    X(50, GETPROCADDRESS, W16Pascal, 6, k16_GetProcAddress)                                        \
    X(51, MAKEPROCINSTANCE, W16Pascal, 6, k16_MakeProcInstance)                                    \
    X(52, FREEPROCINSTANCE, W16Pascal, 4, k16_FreeProcInstance)                                    \
    X(54, GETINSTANCEDATA, W16Pascal, 6, k16_GetInstanceData)                                      \
    X(55, CATCH, W16Pascal, 4, k16_Catch)                                                          \
    X(56, THROW, W16Register, 0, k16_Throw)                                                        \
    X(57, GETPROFILEINT, W16Pascal, 10, k16_GetProfileInt)                                         \
    X(58, GETPROFILESTRING, W16Pascal, 18, k16_GetProfileString)                                   \
    X(59, WRITEPROFILESTRING, W16Pascal, 12, k16_WriteProfileString)                               \
    X(60, FINDRESOURCE, W16Pascal, 10, k16_FindResource)                                           \
    X(61, LOADRESOURCE, W16Pascal, 4, k16_LoadResource)                                            \
    X(62, LOCKRESOURCE, W16Pascal, 2, k16_LockResource)                                            \
    X(63, FREERESOURCE, W16Pascal, 2, k16_FreeResource)                                            \
    X(64, ACCESSRESOURCE, W16Pascal, 4, k16_AccessResource)                                        \
    X(65, SIZEOFRESOURCE, W16Pascal, 4, k16_SizeofResource)                                        \
    X(68, INITATOMTABLE, W16Pascal, 2, k16_InitAtomTable)                                          \
    X(69, FINDATOM, W16Pascal, 4, k16_FindAtom)                                                    \
    X(70, ADDATOM, W16Pascal, 4, k16_AddAtom)                                                      \
    X(71, DELETEATOM, W16Pascal, 2, k16_DeleteAtom)                                                \
    X(72, GETATOMNAME, W16Pascal, 8, k16_GetAtomName)                                              \
    X(74, OPENFILE, W16Pascal, 10, k16_OpenFile)                                                   \
    X(81, _LCLOSE, W16Pascal, 2, k16__lclose)                                                      \
    X(82, _LREAD, W16Pascal, 8, k16__lread)                                                        \
    X(83, _LCREAT, W16Pascal, 6, k16__lcreat)                                                      \
    X(84, _LLSEEK, W16Pascal, 8, k16__llseek)                                                      \
    X(85, _LOPEN, W16Pascal, 6, k16__lopen)                                                        \
    X(86, _LWRITE, W16Pascal, 8, k16__lwrite)                                                      \
    X(88, LSTRCPY, W16Pascal, 8, k16_lstrcpy)                                                      \
    X(89, LSTRCAT, W16Pascal, 8, k16_lstrcat)                                                      \
    X(90, LSTRLEN, W16Pascal, 4, k16_lstrlen)                                                      \
    X(91, INITTASK, W16Register, 0, k16_InitTask)                                                  \
    X(92, GETTEMPDRIVE, W16Pascal, 2, k16_GetTempDrive)                                            \
    X(93, GETCODEHANDLE, W16Pascal, 4, k16_GetCodeHandle)                                          \
    X(95, LOADLIBRARY, W16Pascal, 4, k16_LoadLibrary)                                              \
    X(96, FREELIBRARY, W16Pascal, 2, k16_FreeLibrary)                                              \
    X(97, GETTEMPFILENAME, W16Pascal, 12, k16_GetTempFileName)                                     \
    X(102, DOS3CALL, W16Register, 0, k16_DOS3Call)                                                 \
    X(103, NETBIOSCALL, W16Register, 0, k16_NetBIOSCall)                                           \
    X(106, SETSWAPAREASIZE, W16Pascal, 2, k16_SetSwapAreaSize)                                     \
    X(107, SETERRORMODE, W16Pascal, 2, k16_SetErrorMode)                                           \
    X(111, GLOBALWIRE, W16Pascal, 2, k16_GlobalWire)                                               \
    X(112, GLOBALUNWIRE, W16Pascal, 2, k16_GlobalUnWire)                                           \
    X(115, OUTPUTDEBUGSTRING, W16Pascal, 4, k16_OutputDebugString)                                 \
    X(121, LOCALSHRINK, W16Pascal, 4, k16_LocalShrink)                                             \
    X(127, GETPRIVATEPROFILEINT, W16Pascal, 14, k16_GetPrivateProfileInt)                          \
    X(128, GETPRIVATEPROFILESTRING, W16Pascal, 22, k16_GetPrivateProfileString)                    \
    X(129, WRITEPRIVATEPROFILESTRING, W16Pascal, 16, k16_WritePrivateProfileString)                \
    X(131, GETDOSENVIRONMENT, W16Pascal, 0, k16_GetDOSEnvironment)                                 \
    X(132, GETWINFLAGS, W16Pascal, 0, k16_GetWinFlags)                                             \
    X(134, GETWINDOWSDIRECTORY, W16Pascal, 6, k16_GetWindowsDirectory)                             \
    X(135, GETSYSTEMDIRECTORY, W16Pascal, 6, k16_GetSystemDirectory)                               \
    X(136, GETDRIVETYPE, W16Pascal, 2, k16_GetDriveType)                                           \
    X(137, FATALAPPEXIT, W16Pascal, 6, k16_FatalAppExit)                                           \
    X(150, DIRECTEDYIELD, W16Pascal, 2, k16_DirectedYield)                                         \
    X(152, GETNUMTASKS, W16Pascal, 0, k16_GetNumTasks)                                             \
    X(166, WINEXEC, W16Pascal, 6, k16_WinExec)                                                     \
    X(169, GETFREESPACE, W16Pascal, 2, k16_GetFreeSpace)                                           \
    X(170, ALLOCCSTODSALIAS, W16Pascal, 2, k16_AllocCStoDSAlias)                                   \
    X(171, ALLOCDSTOCSALIAS, W16Pascal, 2, k16_AllocDStoCSAlias)                                   \
    X(175, ALLOCSELECTOR, W16Pascal, 2, k16_AllocSelector)                                         \
    X(176, FREESELECTOR, W16Pascal, 2, k16_FreeSelector)                                           \
    X(177, PRESTOCHANGOSELECTOR, W16Pascal, 4, k16_PrestoChangoSelector)                           \
    X(184, GLOBALDOSALLOC, W16Pascal, 4, k16_GlobalDOSAlloc)                                       \
    X(185, GLOBALDOSFREE, W16Pascal, 2, k16_GlobalDOSFree)                                         \
    X(186, GETSELECTORBASE, W16Pascal, 2, k16_GetSelectorBase)                                     \
    X(187, SETSELECTORBASE, W16Pascal, 6, k16_SetSelectorBase)                                     \
    X(188, GETSELECTORLIMIT, W16Pascal, 2, k16_GetSelectorLimit)                                   \
    X(189, SETSELECTORLIMIT, W16Pascal, 6, k16_SetSelectorLimit)                                   \
    X(197, GLOBALFIX, W16Pascal, 2, k16_GlobalFix)                                                 \
    X(198, GLOBALUNFIX, W16Pascal, 2, k16_GlobalUnfix)                                             \
    X(199, SETHANDLECOUNT, W16Pascal, 2, k16_SetHandleCount)                                       \
    X(203, DEBUGBREAK, W16Pascal, 0, k16_DebugBreak)                                               \
    X(207, ISDBCSLEADBYTE, W16Pascal, 2, k16_IsDBCSLeadByte)                                       \
    X(216, REGENUMKEY, W16Pascal, 16, k16_RegEnumKey)                                              \
    X(217, REGOPENKEY, W16Pascal, 12, k16_RegOpenKey)                                              \
    X(218, REGCREATEKEY, W16Pascal, 12, k16_RegCreateKey)                                          \
    X(219, REGDELETEKEY, W16Pascal, 8, k16_RegDeleteKey)                                           \
    X(220, REGCLOSEKEY, W16Pascal, 4, k16_RegCloseKey)                                             \
    X(221, REGSETVALUE, W16Pascal, 20, k16_RegSetValue)                                            \
    X(222, REGDELETEVALUE, W16Pascal, 8, k16_RegDeleteValue)                                       \
    X(223, REGENUMVALUE, W16Pascal, 32, k16_RegEnumValue)                                          \
    X(224, REGQUERYVALUE, W16Pascal, 16, k16_RegQueryValue)                                        \
    X(225, REGQUERYVALUEEX, W16Pascal, 24, k16_RegQueryValueEx)                                    \
    X(226, REGSETVALUEEX, W16Pascal, 24, k16_RegSetValueEx)                                        \
    X(227, REGFLUSHKEY, W16Pascal, 4, k16_RegFlushKey)                                             \
    X(320, ISTASK, W16Pascal, 2, k16_IsTask)                                                       \
    X(334, ISBADREADPTR, W16Pascal, 6, k16_IsBadReadPtr)                                           \
    X(335, ISBADWRITEPTR, W16Pascal, 6, k16_IsBadWritePtr)                                         \
    X(336, ISBADCODEPTR, W16Pascal, 4, k16_IsBadCodePtr)                                           \
    X(337, ISBADSTRINGPTR, W16Pascal, 6, k16_IsBadStringPtr)                                       \
    X(346, ISBADHUGEREADPTR, W16Pascal, 8, k16_IsBadHugeReadPtr)                                   \
    X(347, ISBADHUGEWRITEPTR, W16Pascal, 8, k16_IsBadHugeWritePtr)                                 \
    X(348, HMEMCPY, W16Pascal, 12, k16_hmemcpy)                                                    \
    X(349, _HREAD, W16Pascal, 10, k16__hread)                                                      \
    X(350, _HWRITE, W16Pascal, 10, k16__hwrite)                                                    \
    X(353, LSTRCPYN, W16Pascal, 10, k16_lstrcpyn)                                                  \
    X(513, LOADLIBRARYEX32W, W16Pascal, 12, k16_LoadLibraryEx32W)                                  \
    X(514, FREELIBRARY32W, W16Pascal, 4, k16_FreeLibrary32W)                                       \
    X(515, GETPROCADDRESS32W, W16Pascal, 8, k16_GetProcAddress32W)                                 \
    X(516, GETVDMPOINTER32W, W16Pascal, 6, k16_GetVDMPointer32W)                                   \
    X(517, CALLPROC32W, W16Register, 0, k16_CallProc32W)                                           \
    X(518, _CALLPROCEX32W, W16Cdecl, 0, k16__CallProcEx32W)

#endif /* _W16HOST_K16_REGISTRY_H_ */
