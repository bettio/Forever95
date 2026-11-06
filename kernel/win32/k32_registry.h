/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _K32_REGISTRY_H_
#define _K32_REGISTRY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * The historical Visual C++ 2.0 import set, in the order Matt Pietrek's
 * August 1995 article lists it. All seventeen are registered from the start,
 * whether or not they do anything yet: a program that imports one of them has
 * to load, and then has to fail at the call rather than at load time, which
 * is what the contract calls RESOLVE behaviour. See ADR-026.
 *
 * Each entry is the undecorated name and the bytes of arguments the __stdcall
 * callee removes. The export table, the user thunks and the syscall dispatch
 * table are all generated from these lists, so a name, its thunk and the body
 * it reaches cannot drift apart, and a name in neither list fails to link.
 *
 * A name's position is its syscall ID (PRABI-1 §8, KERNEL32 namespace). The
 * IDs are baked into the thunks, so names are only ever appended, and only to
 * the extensions.
 */
#define KERNEL32_HISTORICAL(X)                                                                     \
    X(GetCPInfo, 8)                                                                                \
    X(GetCommandLineA, 0)                                                                          \
    X(GetVersion, 0)                                                                               \
    X(ExitProcess, 4)                                                                              \
    X(RtlUnwind, 16)                                                                               \
    X(UnhandledExceptionFilter, 4)                                                                 \
    X(GetModuleFileNameA, 12)                                                                      \
    X(GetACP, 0)                                                                                   \
    X(GetOEMCP, 0)                                                                                 \
    X(GetEnvironmentStrings, 0)                                                                    \
    X(GetStdHandle, 4)                                                                             \
    X(GetFileType, 4)                                                                              \
    X(GetStartupInfoA, 4)                                                                          \
    X(VirtualFree, 12)                                                                             \
    X(VirtualAlloc, 16)                                                                            \
    X(WriteFile, 20)                                                                               \
    X(GetLastError, 0)

/*
 * Names beyond the historical set, each added with its own milestone or task
 * group and never as a stub of mine: kernel32-api-contract.md section 25 lists
 * the first extensions and the protected-runtime specification's section 21
 * the later ones, and a program built only against the seventeen never imports
 * them. The names Windows 95 itself exports only as failing stubs answer as
 * its stubs do (KERNEL32_W95_STUBS in kernel32/kernel32.h).
 */
#define KERNEL32_EXTENSIONS(X)                                                                     \
    X(ReadFile, 20)                                                                                \
    X(SetStdHandle, 8)                                                                             \
    X(CloseHandle, 4)                                                                              \
    X(FlushFileBuffers, 4)                                                                         \
    X(SetFilePointer, 16)                                                                          \
    X(WideCharToMultiByte, 32)                                                                     \
    X(GetModuleHandleA, 4)                                                                         \
    X(GetProcAddress, 8)                                                                           \
    X(LoadLibraryA, 4)                                                                             \
    X(FreeLibrary, 4)                                                                              \
    X(VirtualProtect, 16)                                                                          \
    X(VirtualQuery, 12)                                                                            \
    X(GetSystemInfo, 4)                                                                            \
    X(GlobalMemoryStatus, 4)                                                                       \
    X(SetLastError, 4)                                                                             \
    X(GetEnvironmentVariableA, 12)                                                                 \
    X(FreeEnvironmentStringsA, 4)                                                                  \
    X(CreateThread, 24)                                                                            \
    X(ExitThread, 4)                                                                               \
    X(GetCurrentThreadId, 0)                                                                       \
    X(GetExitCodeThread, 8)                                                                        \
    X(WaitForSingleObject, 8)                                                                      \
    X(TlsAlloc, 0)                                                                                 \
    X(TlsFree, 4)                                                                                  \
    X(TlsGetValue, 4)                                                                              \
    X(TlsSetValue, 8)                                                                              \
    X(InitializeCriticalSection, 4)                                                                \
    X(EnterCriticalSection, 4)                                                                     \
    X(LeaveCriticalSection, 4)                                                                     \
    X(GetProcessHeap, 0)                                                                           \
    X(HeapAlloc, 12)                                                                               \
    X(HeapReAlloc, 16)                                                                             \
    X(HeapFree, 12)                                                                                \
    X(HeapSize, 12)                                                                                \
    X(GlobalAlloc, 8)                                                                              \
    X(GlobalLock, 4)                                                                               \
    X(GlobalUnlock, 4)                                                                             \
    X(GlobalFree, 4)                                                                               \
    X(GlobalReAlloc, 12)                                                                           \
    X(GlobalSize, 4)                                                                               \
    X(GlobalCompact, 4)                                                                            \
    X(GlobalFlags, 4)                                                                              \
    X(GlobalHandle, 4)                                                                             \
    X(LocalAlloc, 8)                                                                               \
    X(LocalFree, 4)                                                                                \
    X(LocalReAlloc, 12)                                                                            \
    X(LocalLock, 4)                                                                                \
    X(LocalUnlock, 4)                                                                              \
    X(LocalSize, 4)                                                                                \
    X(LocalFlags, 4)                                                                               \
    X(MultiByteToWideChar, 24)                                                                     \
    X(SetEnvironmentVariableA, 8)                                                                  \
    X(CompareStringA, 24)                                                                          \
    X(Sleep, 4)                                                                                    \
    X(GetTickCount, 0)                                                                             \
    X(lstrlenA, 4)                                                                                 \
    X(lstrcpyA, 8)                                                                                 \
    X(lstrcatA, 8)                                                                                 \
    X(lstrcmpA, 8)                                                                                 \
    X(GetProfileIntA, 12)                                                                          \
    X(GetProfileStringA, 20)                                                                       \
    X(WriteProfileStringA, 12)                                                                     \
    X(RaiseException, 16)                                                                          \
    X(GetLocalTime, 4)                                                                             \
    X(GetLocaleInfoA, 16)                                                                          \
    X(GetDateFormatA, 24)                                                                          \
    X(GetTimeFormatA, 24)                                                                          \
    X(lstrcmpiA, 8)                                                                                \
    X(lstrcpynA, 12)                                                                               \
    X(CreateFileA, 28)                                                                             \
    X(DeleteFileA, 4)                                                                              \
    X(FindFirstFileA, 8)                                                                           \
    X(FindClose, 4)                                                                                \
    X(_lopen, 8)                                                                                   \
    X(_lcreat, 8)                                                                                  \
    X(_lread, 12)                                                                                  \
    X(_lwrite, 12)                                                                                 \
    X(_llseek, 12)                                                                                 \
    X(_lclose, 4)                                                                                  \
    X(GetCurrentProcessId, 0)                                                                      \
    X(GetModuleFileNameW, 12)                                                                      \
    X(FindNextFileW, 8)                                                                            \
    X(FindFirstFileW, 8)                                                                           \
    X(FreeEnvironmentStringsW, 4)                                                                  \
    X(GetEnvironmentStringsW, 0)                                                                   \
    X(GetStringTypeW, 16)                                                                          \
    X(LCMapStringW, 24)                                                                            \
    X(SetEnvironmentVariableW, 8)                                                                  \
    X(GetLocaleInfoW, 16)                                                                          \
    X(CompareStringW, 24)                                                                          \
    X(GetCurrentDirectoryW, 8)                                                                     \
    X(SetCurrentDirectoryW, 4)                                                                     \
    X(SetFileAttributesW, 8)                                                                       \
    X(GetFullPathNameW, 16)                                                                        \
    X(CreateDirectoryW, 8)                                                                         \
    X(DeleteFileW, 4)                                                                              \
    X(MoveFileW, 8)                                                                                \
    X(RemoveDirectoryW, 4)                                                                         \
    X(GetDriveTypeW, 4)                                                                            \
    X(HeapUnlock, 4)                                                                               \
    X(HeapWalk, 8)                                                                                 \
    X(HeapLock, 4)                                                                                 \
    X(HeapCompact, 8)                                                                              \
    X(CreateFileW, 28)                                                                             \
    X(MulDiv, 12)                                                                                  \
    X(IsBadReadPtr, 8)                                                                             \
    X(IsBadWritePtr, 8)                                                                            \
    X(IsBadCodePtr, 4)                                                                             \
    X(HeapCreate, 12)                                                                              \
    X(HeapDestroy, 4)                                                                              \
    X(HeapValidate, 12)                                                                            \
    X(DeleteCriticalSection, 4)                                                                    \
    X(GetCurrentProcess, 0)                                                                        \
    X(GetCurrentThread, 0)                                                                         \
    X(DuplicateHandle, 28)                                                                         \
    X(SetHandleCount, 4)                                                                           \
    X(SetErrorMode, 4)                                                                             \
    X(SetUnhandledExceptionFilter, 4)                                                              \
    X(OutputDebugStringA, 4)                                                                       \
    X(Beep, 8)                                                                                     \
    X(GetCommandLineW, 0)                                                                          \
    X(GetTimeZoneInformation, 4)                                                                   \
    X(GetSystemTime, 4)                                                                            \
    X(SystemTimeToFileTime, 8)                                                                     \
    X(FileTimeToSystemTime, 8)                                                                     \
    X(FileTimeToLocalFileTime, 8)                                                                  \
    X(LocalFileTimeToFileTime, 8)                                                                  \
    X(SetLocalTime, 4)                                                                             \
    X(GetStringTypeA, 20)                                                                          \
    X(LCMapStringA, 24)                                                                            \
    X(IsValidCodePage, 4)                                                                          \
    X(IsValidLocale, 8)                                                                            \
    X(GetUserDefaultLCID, 0)                                                                       \
    X(FindNextFileA, 8)                                                                            \
    X(SetEndOfFile, 4)                                                                             \
    X(GetDiskFreeSpaceA, 20)                                                                       \
    X(GetLogicalDrives, 0)                                                                         \
    X(GetFileAttributesA, 4)                                                                       \
    X(GetCurrentDirectoryA, 8)                                                                     \
    X(SetCurrentDirectoryA, 4)                                                                     \
    X(SetFileAttributesA, 8)                                                                       \
    X(GetFullPathNameA, 16)                                                                        \
    X(GetDriveTypeA, 4)                                                                            \
    X(CreateDirectoryA, 8)                                                                         \
    X(RemoveDirectoryA, 4)                                                                         \
    X(GetFileAttributesW, 4)                                                                       \
    X(MoveFileA, 8)                                                                                \
    X(GetExitCodeProcess, 8)                                                                       \
    X(CreateProcessA, 40)                                                                          \
    X(CreateProcessW, 40)                                                                          \
    X(ReadConsoleA, 20)                                                                            \
    X(SetConsoleMode, 8)                                                                           \
    X(GetConsoleMode, 8)                                                                           \
    X(WriteConsoleA, 20)                                                                           \
    X(GetFileInformationByHandle, 8)                                                               \
    X(PeekNamedPipe, 24)                                                                           \
    X(ReadConsoleInputA, 16)                                                                       \
    X(PeekConsoleInputA, 16)                                                                       \
    X(GetNumberOfConsoleInputEvents, 8)                                                            \
    X(LockFile, 20)                                                                                \
    X(UnlockFile, 20)                                                                              \
    X(CreatePipe, 16)                                                                              \
    X(SetFileTime, 16)                                                                             \
    X(TerminateProcess, 8)                                                                         \
    X(ResumeThread, 4)                                                                             \
    X(SetConsoleCtrlHandler, 8)                                                                    \
    X(GetPrivateProfileIntA, 16)                                                                   \
    X(GetPrivateProfileStringA, 24)                                                                \
    X(WritePrivateProfileStringA, 16)                                                              \
    X(FindResourceA, 12)                                                                           \
    X(LoadResource, 8)                                                                             \
    X(LockResource, 4)                                                                             \
    X(SizeofResource, 8)                                                                           \
    X(FreeResource, 4)                                                                             \
    X(InterlockedIncrement, 4)                                                                     \
    X(InterlockedDecrement, 4)                                                                     \
    X(InterlockedExchange, 8)                                                                      \
    X(RtlMoveMemory, 12)                                                                           \
    X(DisableThreadLibraryCalls, 4)                                                                \
    X(DebugBreak, 0)                                                                               \
    X(GetThreadLocale, 0)                                                                          \
    X(GetSystemDefaultLCID, 0)                                                                     \
    X(GetUserDefaultLangID, 0)                                                                     \
    X(GetSystemDefaultLangID, 0)                                                                   \
    X(IsDBCSLeadByte, 4)                                                                           \
    X(IsDBCSLeadByteEx, 8)                                                                         \
    X(IsBadStringPtrA, 8)                                                                          \
    X(GetFileSize, 8)                                                                              \
    X(CreateEventA, 16)                                                                            \
    X(SetEvent, 4)                                                                                 \
    X(ResetEvent, 4)                                                                               \
    X(CreateFileMappingA, 24)                                                                      \
    X(OpenFileMappingA, 12)                                                                        \
    X(MapViewOfFile, 20)                                                                           \
    X(FlushViewOfFile, 8)                                                                          \
    X(UnmapViewOfFile, 4)                                                                          \
    X(GlobalAddAtomA, 4)                                                                           \
    X(GlobalFindAtomA, 4)                                                                          \
    X(GlobalDeleteAtom, 4)                                                                         \
    X(GlobalGetAtomNameA, 12)                                                                      \
    X(AddAtomA, 4)                                                                                 \
    X(FindAtomA, 4)                                                                                \
    X(DeleteAtom, 4)                                                                               \
    X(GetAtomNameA, 12)                                                                            \
    X(InitAtomTable, 4)                                                                            \
    X(ReinitializeCriticalSection, 4)

#define KERNEL32_EXPORTS(X) KERNEL32_HISTORICAL(X) KERNEL32_EXTENSIONS(X)

/* PRABI-1 §14 gives KERNEL32 the IDs from 0x0000 to 0x0FFF. */
#define K32_REGISTRY_ID_LIMIT 0x1000U

/**
 * @brief Number of registered KERNEL32 names
 *
 * IDs run from 0 to one less than this.
 */
uint32_t k32_registry_count(void);

/**
 * @brief Find a registered name
 *
 * Exported names are matched exactly, as the loader matches them (ADR-014).
 *
 * @param name NUL-terminated undecorated name
 * @param[out] id_out Receives the syscall ID when found
 * @return true when KERNEL32 exports the name
 */
bool k32_registry_find(const char *name, uint32_t *id_out);

/**
 * @brief Name registered at an ID
 *
 * @return the name, or NULL when the ID is not registered
 */
const char *k32_registry_name(uint32_t id);

/**
 * @brief Argument bytes the callee at an ID removes
 *
 * Meaningless for an unregistered ID, which callers check first.
 */
uint32_t k32_registry_arg_bytes(uint32_t id);

#ifdef __cplusplus
}
#endif

#endif /* _K32_REGISTRY_H_ */
