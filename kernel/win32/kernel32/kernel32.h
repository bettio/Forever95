/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _KERNEL32_H_
#define _KERNEL32_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "abi.h"
#include "boot_objects.h"
#include "format.h"
#include "fs_protocol.h"
#include "k32_registry.h"

/* What a module loaded as data adds to its base to make its handle (LoadLibraryExA). */
#define K32_DATA_MODULE 0x1U

/*
 * The calls that would run 16-bit code stay here: there is no Win16 here, so
 * there is nothing for them to call or free (ADR-165). RtlUnwind's export is
 * KERNEL32's own code, which unwinds in the program's ring (ADR-247); its
 * gate ID keeps this body, so a program that calls the ID itself is stopped.
 */
#define KERNEL32_STUBS(X)                                                                          \
    X(RtlUnwind)                                                                                   \
    X(FT_Thunk)                                                                                    \
    X(FT_Exit20)                                                                                   \
    X(FT_Exit24)                                                                                   \
    X(FreeLibrary16)                                                                               \
    X(QT_Thunk)                                                                                    \
    X(FT_Prolog)

/*
 * A stub takes no arguments and never returns, so the byte count it would
 * otherwise have to remove from the stack cannot be got wrong. That is what
 * makes generating all of them from one list safe.
 */
#define KERNEL32_DECLARE_STUB(name) void WINAPI k32_##name(void);

KERNEL32_STUBS(KERNEL32_DECLARE_STUB)

/*
 * The names Windows 95 exports only as failing stubs: each sets the last error
 * to ERROR_CALL_NOT_IMPLEMENTED, does nothing and removes its arguments. Each
 * entry here is the name, how many DWORDs its arguments take and its answer; a
 * program that calls one sees what it would see there. The registry lists the
 * same names, in the same order, with their argument bytes.
 */
#define K32_W95_STUB_INVALID 0xFFFFFFFFU

#define KERNEL32_W95_STUBS(X)                                                                      \
    X(GetModuleFileNameW, 3, 0)                                                                    \
    X(FindNextFileW, 2, 0)                                                                         \
    X(FindFirstFileW, 2, K32_W95_STUB_INVALID)                                                     \
    X(FreeEnvironmentStringsW, 1, 0)                                                               \
    X(GetEnvironmentStringsW, 0, 0)                                                                \
    X(GetStringTypeW, 4, 0)                                                                        \
    X(LCMapStringW, 6, 0)                                                                          \
    X(SetEnvironmentVariableW, 2, 0)                                                               \
    X(GetLocaleInfoW, 4, 0)                                                                        \
    X(CompareStringW, 6, 0)                                                                        \
    X(GetCurrentDirectoryW, 2, 0)                                                                  \
    X(SetCurrentDirectoryW, 1, 0)                                                                  \
    X(SetFileAttributesW, 2, 0)                                                                    \
    X(GetFullPathNameW, 4, 0)                                                                      \
    X(CreateDirectoryW, 2, 0)                                                                      \
    X(DeleteFileW, 1, 0)                                                                           \
    X(MoveFileW, 2, 0)                                                                             \
    X(RemoveDirectoryW, 1, 0)                                                                      \
    X(GetDriveTypeW, 1, 0)                                                                         \
    X(HeapUnlock, 1, 0)                                                                            \
    X(HeapWalk, 2, 0)                                                                              \
    X(HeapLock, 1, 0)                                                                              \
    X(HeapCompact, 2, 0)                                                                           \
    X(CreateFileW, 7, 0)                                                                           \
    X(HeapValidate, 3, K32_W95_STUB_INVALID)                                                       \
    X(GetFileAttributesW, 1, K32_W95_STUB_INVALID)                                                 \
    X(CreateProcessW, 10, 0)                                                                       \
    X(FillConsoleOutputCharacterW, 5, 0)                                                           \
    X(GetConsoleTitleW, 2, 0)                                                                      \
    X(PeekConsoleInputW, 4, 0)                                                                     \
    X(ReadConsoleInputW, 4, 0)                                                                     \
    X(ReadConsoleOutputCharacterW, 5, 0)                                                           \
    X(ReadConsoleOutputW, 5, 0)                                                                    \
    X(ReadConsoleW, 5, 0)                                                                          \
    X(ScrollConsoleScreenBufferW, 5, 0)                                                            \
    X(SetConsoleCP, 1, 0)                                                                          \
    X(SetConsoleOutputCP, 1, 0)                                                                    \
    X(SetConsoleTitleW, 1, 0)                                                                      \
    X(WriteConsoleInputW, 4, 0)                                                                    \
    X(WriteConsoleOutputCharacterW, 5, 0)                                                          \
    X(WriteConsoleOutputW, 5, 0)                                                                   \
    X(WriteConsoleW, 5, 0)                                                                         \
    X(SystemTimeToTzSpecificLocalTime, 3, 0)                                                       \
    X(lstrcpyW, 2, 0)                                                                              \
    X(GetTempPathW, 2, 0)                                                                          \
    X(CopyFileW, 3, 0)                                                                             \
    X(GetHandleInformation, 2, 0)                                                                  \
    X(GetProcessHeaps, 2, 0)                                                                       \
    X(GetProcessWorkingSetSize, 3, 0)                                                              \
    X(SetProcessWorkingSetSize, 3, 0)                                                              \
    X(FormatMessageW, 7, 0)                                                                        \
    X(GetStringTypeExW, 5, 0)                                                                      \
    X(lstrcmpiW, 2, 0)                                                                             \
    X(LoadLibraryW, 1, 0)

#define K32_W95_STUB_PARAMS_0 void
#define K32_W95_STUB_PARAMS_1 DWORD
#define K32_W95_STUB_PARAMS_2 DWORD, DWORD
#define K32_W95_STUB_PARAMS_3 DWORD, DWORD, DWORD
#define K32_W95_STUB_PARAMS_4 DWORD, DWORD, DWORD, DWORD
#define K32_W95_STUB_PARAMS_5 DWORD, DWORD, DWORD, DWORD, DWORD
#define K32_W95_STUB_PARAMS_6 DWORD, DWORD, DWORD, DWORD, DWORD, DWORD
#define K32_W95_STUB_PARAMS_7 DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD
#define K32_W95_STUB_PARAMS_10 K32_W95_STUB_PARAMS_7, DWORD, DWORD, DWORD

#define KERNEL32_DECLARE_W95_STUB(name, dwords, answer)                                            \
    DWORD WINAPI k32_##name(K32_W95_STUB_PARAMS_##dwords);

KERNEL32_W95_STUBS(KERNEL32_DECLARE_W95_STUB)

/* Implemented, so declared with the signatures their callers were compiled
   against rather than as generated stubs. The registry repeats the argument
   bytes each one removes, and the fixture .def files, which programs link
   against, are checked against it. */
void WINAPI k32_ExitProcess(UINT uExitCode);
void WINAPI k32_FatalAppExitA(UINT uAction, const char *lpMessageText);

/** @brief What GetStringTypeA's CT_CTYPE1 says of a character of code page 1252 */
uint16_t k32_character_type(uint8_t character);

/**
 * @brief Whether SECURITY_ATTRIBUTES ask for a handle a child inherits
 *
 * No attributes, or attributes the program cannot read, ask for none
 * (PROVISIONAL for the unreadable).
 */
bool k32_inherit_requested(const void *attributes);

struct Console;
struct ConsoleBuffer;

/**
 * @brief The console whose input a handle names, while that console lasts
 *
 * @return NULL for a handle that names no console input, or one whose
 *         console has ended (Q57CON `after`)
 */
struct Console *k32_console_input(DWORD handle);

/**
 * @brief The screen buffer a handle names, while its console lasts
 *
 * @return NULL for a handle that names no screen buffer, or one whose
 *         console has ended
 */
struct ConsoleBuffer *k32_console_output(DWORD handle);
uint32_t k32_console_mirror_serve(uint32_t block_address);
uint32_t k32_console_raw_serve(uint32_t handle, uint32_t take);
uint32_t k32_console_raw_offer(uint32_t handle, uint32_t record_address);
uint32_t k32_console_raw_read(uint32_t block_address);
uint32_t k32_console_host_serve(uint32_t handle, uint32_t word);

/**
 * @brief Write a program's bytes onto a screen buffer, as WriteFile and WriteConsoleA do
 *
 * @return false with the last error set when the buffer's console has
 *         ended or the bytes cannot be read
 */
bool k32_console_write(struct ConsoleBuffer *buffer, const void *lpBuffer, DWORD count,
                       DWORD *written_out);

/**
 * @brief Read from a console's input into a program's buffer, as ReadFile and ReadConsoleA do
 *
 * @param file Whether the read is ReadFile's, which reads a ^Z line as the end
 * @return false with the last error set when the console has ended or the
 *         buffer cannot be written
 */
bool k32_console_read(struct Console *console, void *lpBuffer, DWORD size, DWORD *read_out,
                      bool file);

/**
 * @brief The Win32 error for why a program or a DLL could not be loaded
 */
DWORD k32_load_error(pe_error_t error);

/* What GetCurrentProcess and GetCurrentThread answer on Windows 95. */
#define K32_PSEUDO_PROCESS 0x7FFFFFFFU
#define K32_PSEUDO_THREAD 0xFFFFFFFEU

/* The most handles SetHandleCount grants (Q53GAME handlecount). */
#define K32_HANDLE_COUNT_MAX 256U

#define DUPLICATE_CLOSE_SOURCE 0x00000001U
#define DUPLICATE_SAME_ACCESS 0x00000002U

DWORD WINAPI k32_GetCurrentProcess(void);

DWORD WINAPI k32_GetCurrentThread(void);

BOOL WINAPI k32_DuplicateHandle(DWORD hSourceProcessHandle, DWORD hSourceHandle,
                                DWORD hTargetProcessHandle, DWORD *lpTargetHandle,
                                DWORD dwDesiredAccess, BOOL bInheritHandle, DWORD dwOptions);

UINT WINAPI k32_SetHandleCount(UINT uNumber);

#define CT_CTYPE1 0x00000001U
#define CT_CTYPE2 0x00000002U
#define CT_CTYPE3 0x00000004U
#define LCMAP_LOWERCASE 0x00000100U
#define LCMAP_UPPERCASE 0x00000200U
#define LCMAP_SORTKEY 0x00000400U
#define LCID_INSTALLED 0x00000001U
#define LCID_SUPPORTED 0x00000002U
#define LOCALE_US_ENGLISH 0x00000409U

BOOL WINAPI k32_GetStringTypeA(DWORD Locale, DWORD dwInfoType, const char *lpSrcStr, int cchSrc,
                               WORD *lpCharType);

BOOL WINAPI k32_GetStringTypeExA(DWORD Locale, DWORD dwInfoType, const char *lpSrcStr, int cchSrc,
                                 WORD *lpCharType);

int WINAPI k32_LCMapStringA(DWORD Locale, DWORD dwMapFlags, const char *lpSrcStr, int cchSrc,
                            char *lpDestStr, int cchDest);

BOOL WINAPI k32_IsValidCodePage(UINT CodePage);

BOOL WINAPI k32_IsValidLocale(DWORD Locale, DWORD dwFlags);

DWORD WINAPI k32_GetUserDefaultLCID(void);

BOOL WINAPI k32_FindNextFileA(DWORD hFindFile, void *lpFindFileData);

BOOL WINAPI k32_SetEndOfFile(DWORD hFile);

BOOL WINAPI k32_GetDiskFreeSpaceA(const char *lpRootPathName, DWORD *lpSectorsPerCluster,
                                  DWORD *lpBytesPerSector, DWORD *lpNumberOfFreeClusters,
                                  DWORD *lpTotalNumberOfClusters);

BOOL WINAPI k32_GetDiskFreeSpaceExA(const char *lpDirectoryName, void *lpFreeBytesAvailableToCaller,
                                    void *lpTotalNumberOfBytes, void *lpTotalNumberOfFreeBytes);
DWORD WINAPI k32_CreateToolhelp32Snapshot(DWORD dwFlags, DWORD th32ProcessID);
BOOL WINAPI k32_Process32First(DWORD hSnapshot, void *lppe);
BOOL WINAPI k32_Process32Next(DWORD hSnapshot, void *lppe);

DWORD WINAPI k32_GetLogicalDrives(void);
DWORD WINAPI k32_GetLogicalDriveStringsA(DWORD nBufferLength, char *lpBuffer);

DWORD WINAPI k32_GetFileAttributesA(const char *lpFileName);

/**
 * @brief CreateFileA for a name of the form \\.\NAME, a virtual device driver's (ADR-601)
 *
 * @param[out] handle_out The driver's handle, or INVALID_HANDLE_VALUE with the last error set
 * @return false, with nothing done, for any other name
 */
bool k32_open_driver(const char *lpFileName, void *lpSecurityAttributes, DWORD *handle_out);

/**
 * @brief SYSCALL_DISK: a drive's disk, its size and the sectors outside its partitions (ADR-602)
 *
 * @param request Where the program's five words are (user_startup.h)
 * @return 0, or a Win32 error
 */
uint32_t k32_disk_serve(uint32_t request);

BOOL WINAPI k32_DeviceIoControl(DWORD hDevice, DWORD dwIoControlCode, const void *lpInBuffer,
                                DWORD nInBufferSize, void *lpOutBuffer, DWORD nOutBufferSize,
                                DWORD *lpBytesReturned, void *lpOverlapped);

DWORD WINAPI k32_GetCurrentDirectoryA(DWORD nBufferLength, char *lpBuffer);

BOOL WINAPI k32_SetCurrentDirectoryA(const char *lpPathName);

BOOL WINAPI k32_SetFileAttributesA(const char *lpFileName, DWORD dwFileAttributes);

DWORD WINAPI k32_GetFullPathNameA(const char *lpFileName, DWORD nBufferLength, char *lpBuffer,
                                  char **lpFilePart);

DWORD WINAPI k32_GetDriveTypeA(const char *lpRootPathName);

BOOL WINAPI k32_CreateDirectoryA(const char *lpPathName, void *lpSecurityAttributes);

BOOL WINAPI k32_RemoveDirectoryA(const char *lpPathName);

BOOL WINAPI k32_MoveFileA(const char *lpExistingFileName, const char *lpNewFileName);

BOOL WINAPI k32_MoveFileExA(const char *lpExistingFileName, const char *lpNewFileName,
                            DWORD dwFlags);

/**
 * @brief Whether App Paths names a file a drive holds for the bare @p program
 *
 * The key is HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\@p program;
 * k32_start_program starts what it names when its search finds nothing.
 */
bool k32_app_paths_known(const char *program);

BOOL WINAPI k32_GetExitCodeProcess(DWORD hProcess, DWORD *lpExitCode);

BOOL WINAPI k32_CreateProcessA(const char *lpApplicationName, char *lpCommandLine,
                               void *lpProcessAttributes, void *lpThreadAttributes,
                               BOOL bInheritHandles, DWORD dwCreationFlags, void *lpEnvironment,
                               const char *lpCurrentDirectory, void *lpStartupInfo,
                               void *lpProcessInformation);

/* What WinExec answers for a program it started: above 31, Q54PROC measured no more. */
#define WINEXEC_STARTED 33U

UINT WINAPI k32_WinExec(const char *lpCmdLine, UINT uCmdShow);
DWORD WINAPI k32_LoadModule(const char *lpModuleName, const void *lpParameterBlock);

DWORD WINAPI k32_OpenProcess(DWORD dwDesiredAccess, BOOL bInheritHandle, DWORD dwProcessId);

BOOL WINAPI k32_GetProcessAffinityMask(DWORD hProcess, DWORD *lpProcessAffinityMask,
                                       DWORD *lpSystemAffinityMask);

DWORD WINAPI k32_GetProcessVersion(DWORD dwProcessId);

BOOL WINAPI k32_ReadConsoleA(DWORD hConsoleInput, void *lpBuffer, DWORD nNumberOfCharsToRead,
                             DWORD *lpNumberOfCharsRead, void *lpReserved);

BOOL WINAPI k32_SetConsoleMode(DWORD hConsoleHandle, DWORD dwMode);

BOOL WINAPI k32_GetConsoleMode(DWORD hConsoleHandle, DWORD *lpMode);

BOOL WINAPI k32_WriteConsoleA(DWORD hConsoleOutput, const void *lpBuffer,
                              DWORD nNumberOfCharsToWrite, DWORD *lpNumberOfCharsWritten,
                              void *lpReserved);

BOOL WINAPI k32_GetFileInformationByHandle(DWORD hFile, void *lpFileInformation);

BOOL WINAPI k32_PeekNamedPipe(DWORD hNamedPipe, void *lpBuffer, DWORD nBufferSize,
                              DWORD *lpBytesRead, DWORD *lpTotalBytesAvail,
                              DWORD *lpBytesLeftThisMessage);

BOOL WINAPI k32_ReadConsoleInputA(DWORD hConsoleInput, void *lpBuffer, DWORD nLength,
                                  DWORD *lpNumberOfEventsRead);

BOOL WINAPI k32_PeekConsoleInputA(DWORD hConsoleInput, void *lpBuffer, DWORD nLength,
                                  DWORD *lpNumberOfEventsRead);

BOOL WINAPI k32_GetNumberOfConsoleInputEvents(DWORD hConsoleInput, DWORD *lpNumberOfEvents);

BOOL WINAPI k32_LockFile(DWORD hFile, DWORD dwFileOffsetLow, DWORD dwFileOffsetHigh,
                         DWORD nNumberOfBytesToLockLow, DWORD nNumberOfBytesToLockHigh);

BOOL WINAPI k32_UnlockFile(DWORD hFile, DWORD dwFileOffsetLow, DWORD dwFileOffsetHigh,
                           DWORD nNumberOfBytesToUnlockLow, DWORD nNumberOfBytesToUnlockHigh);

BOOL WINAPI k32_CreatePipe(DWORD *hReadPipe, DWORD *hWritePipe, void *lpPipeAttributes,
                           DWORD nSize);

BOOL WINAPI k32_SetFileTime(DWORD hFile, const void *lpCreationTime, const void *lpLastAccessTime,
                            const void *lpLastWriteTime);

BOOL WINAPI k32_TerminateProcess(DWORD hProcess, UINT uExitCode);

DWORD WINAPI k32_ResumeThread(DWORD hThread);
BOOL WINAPI k32_TerminateThread(DWORD hThread, DWORD dwExitCode);
DWORD WINAPI k32_SuspendThread(DWORD hThread);

BOOL WINAPI k32_SetConsoleCtrlHandler(DWORD HandlerRoutine, BOOL Add);

BOOL WINAPI k32_GetConsoleScreenBufferInfo(DWORD hConsoleOutput,
                                           CONSOLE_SCREEN_BUFFER_INFO *lpConsoleScreenBufferInfo);

BOOL WINAPI k32_SetConsoleCursorPosition(DWORD hConsoleOutput, DWORD dwCursorPosition);

BOOL WINAPI k32_GetConsoleCursorInfo(DWORD hConsoleOutput,
                                     CONSOLE_CURSOR_INFO *lpConsoleCursorInfo);

BOOL WINAPI k32_SetConsoleCursorInfo(DWORD hConsoleOutput,
                                     const CONSOLE_CURSOR_INFO *lpConsoleCursorInfo);

BOOL WINAPI k32_SetConsoleTextAttribute(DWORD hConsoleOutput, DWORD wAttributes);

DWORD WINAPI k32_GetLargestConsoleWindowSize(DWORD hConsoleOutput);

DWORD WINAPI k32_GetConsoleTitleA(char *lpConsoleTitle, DWORD nSize);

BOOL WINAPI k32_SetConsoleTitleA(const char *lpConsoleTitle);

BOOL WINAPI k32_FillConsoleOutputCharacterA(DWORD hConsoleOutput, DWORD cCharacter, DWORD nLength,
                                            DWORD dwWriteCoord, DWORD *lpNumberOfCharsWritten);

BOOL WINAPI k32_FillConsoleOutputAttribute(DWORD hConsoleOutput, DWORD wAttribute, DWORD nLength,
                                           DWORD dwWriteCoord, DWORD *lpNumberOfAttrsWritten);

BOOL WINAPI k32_ReadConsoleOutputCharacterA(DWORD hConsoleOutput, char *lpCharacter, DWORD nLength,
                                            DWORD dwReadCoord, DWORD *lpNumberOfCharsRead);

BOOL WINAPI k32_ReadConsoleOutputAttribute(DWORD hConsoleOutput, WORD *lpAttribute, DWORD nLength,
                                           DWORD dwReadCoord, DWORD *lpNumberOfAttrsRead);

BOOL WINAPI k32_WriteConsoleOutputCharacterA(DWORD hConsoleOutput, const char *lpCharacter,
                                             DWORD nLength, DWORD dwWriteCoord,
                                             DWORD *lpNumberOfCharsWritten);

BOOL WINAPI k32_WriteConsoleOutputAttribute(DWORD hConsoleOutput, const WORD *lpAttribute,
                                            DWORD nLength, DWORD dwWriteCoord,
                                            DWORD *lpNumberOfAttrsWritten);

BOOL WINAPI k32_ReadConsoleOutputA(DWORD hConsoleOutput, CHAR_INFO *lpBuffer, DWORD dwBufferSize,
                                   DWORD dwBufferCoord, SMALL_RECT *lpReadRegion);

BOOL WINAPI k32_WriteConsoleOutputA(DWORD hConsoleOutput, const CHAR_INFO *lpBuffer,
                                    DWORD dwBufferSize, DWORD dwBufferCoord,
                                    SMALL_RECT *lpWriteRegion);

BOOL WINAPI k32_ScrollConsoleScreenBufferA(DWORD hConsoleOutput,
                                           const SMALL_RECT *lpScrollRectangle,
                                           const SMALL_RECT *lpClipRectangle,
                                           DWORD dwDestinationOrigin, const CHAR_INFO *lpFill);

DWORD WINAPI k32_CreateConsoleScreenBuffer(DWORD dwDesiredAccess, DWORD dwShareMode,
                                           void *lpSecurityAttributes, DWORD dwFlags,
                                           void *lpScreenBufferData);

BOOL WINAPI k32_SetConsoleActiveScreenBuffer(DWORD hConsoleOutput);

BOOL WINAPI k32_SetConsoleScreenBufferSize(DWORD hConsoleOutput, DWORD dwSize);

BOOL WINAPI k32_SetConsoleWindowInfo(DWORD hConsoleOutput, BOOL bAbsolute,
                                     const SMALL_RECT *lpConsoleWindow);

BOOL WINAPI k32_FlushConsoleInputBuffer(DWORD hConsoleInput);

BOOL WINAPI k32_WriteConsoleInputA(DWORD hConsoleInput, const void *lpBuffer, DWORD nLength,
                                   DWORD *lpNumberOfEventsWritten);

BOOL WINAPI k32_GetNumberOfConsoleMouseButtons(DWORD *lpNumberOfMouseButtons);

UINT WINAPI k32_GetConsoleCP(void);

UINT WINAPI k32_GetConsoleOutputCP(void);

BOOL WINAPI k32_AllocConsole(void);

BOOL WINAPI k32_FreeConsole(void);

BOOL WINAPI k32_GenerateConsoleCtrlEvent(DWORD dwCtrlEvent, DWORD dwProcessGroupId);

UINT WINAPI k32_SetErrorMode(UINT uMode);

DWORD WINAPI k32_SetUnhandledExceptionFilter(DWORD lpTopLevelExceptionFilter);

void WINAPI k32_OutputDebugStringA(const char *lpOutputString);

BOOL WINAPI k32_Beep(DWORD dwFreq, DWORD dwDuration);

uint16_t *WINAPI k32_GetCommandLineW(void);

DWORD WINAPI k32_GetStdHandle(DWORD nStdHandle);

DWORD WINAPI k32_GetFileType(DWORD hFile);

BOOL WINAPI k32_WriteFile(DWORD hFile, const void *lpBuffer, DWORD nNumberOfBytesToWrite,
                          DWORD *lpNumberOfBytesWritten, void *lpOverlapped);

BOOL WINAPI k32_ReadFile(DWORD hFile, void *lpBuffer, DWORD nNumberOfBytesToRead,
                         DWORD *lpNumberOfBytesRead, void *lpOverlapped);

BOOL WINAPI k32_SetStdHandle(DWORD nStdHandle, DWORD hHandle);

BOOL WINAPI k32_CloseHandle(DWORD hObject);

BOOL WINAPI k32_FlushFileBuffers(DWORD hFile);

DWORD WINAPI k32_SetFilePointer(DWORD hFile, LONG lDistanceToMove, LONG *lpDistanceToMoveHigh,
                                DWORD dwMoveMethod);

DWORD WINAPI k32_GetModuleHandleA(const char *lpModuleName);

DWORD WINAPI k32_GetProcAddress(DWORD hModule, const char *lpProcName);

DWORD WINAPI k32_LoadLibraryA(const char *lpLibFileName);
DWORD WINAPI k32_LoadLibraryExA(const char *lpLibFileName, DWORD hFile, DWORD dwFlags);

BOOL WINAPI k32_FreeLibrary(DWORD hLibModule);

void WINAPI k32_FreeLibraryAndExitThread(DWORD hLibModule, DWORD dwExitCode);

char *WINAPI k32_GetCommandLineA(void);

char *WINAPI k32_GetEnvironmentStrings(void);

DWORD WINAPI k32_GetModuleFileNameA(DWORD hModule, char *lpFilename, DWORD nSize);

void WINAPI k32_GetStartupInfoA(STARTUPINFOA *lpStartupInfo);

DWORD WINAPI k32_GetVersion(void);

BOOL WINAPI k32_GetVersionExA(void *lpVersionInformation);

DWORD WINAPI k32_GetLastError(void);

void WINAPI k32_SetLastError(DWORD dwErrCode);
DWORD WINAPI k32_GetEnvironmentVariableA(const char *lpName, char *lpBuffer, DWORD nSize);
BOOL WINAPI k32_FreeEnvironmentStringsA(char *lpszEnvironmentBlock);

UINT WINAPI k32_GetACP(void);

UINT WINAPI k32_GetOEMCP(void);

BOOL WINAPI k32_GetCPInfo(UINT CodePage, CPINFO *lpCPInfo);

int WINAPI k32_WideCharToMultiByte(UINT CodePage, DWORD dwFlags, const WCHAR *lpWideCharStr,
                                   int cchWideChar, char *lpMultiByteStr, int cbMultiByte,
                                   const char *lpDefaultChar, BOOL *lpUsedDefaultChar);

void *WINAPI k32_VirtualAlloc(void *lpAddress, SIZE_T dwSize, DWORD flAllocationType,
                              DWORD flProtect);

BOOL WINAPI k32_VirtualFree(void *lpAddress, SIZE_T dwSize, DWORD dwFreeType);

BOOL WINAPI k32_VirtualProtect(void *lpAddress, SIZE_T dwSize, DWORD flNewProtect,
                               DWORD *lpflOldProtect);

BOOL WINAPI k32_FlushInstructionCache(DWORD hProcess, const void *lpBaseAddress, SIZE_T dwSize);

SIZE_T WINAPI k32_VirtualQuery(const void *lpAddress, MEMORY_BASIC_INFORMATION *lpBuffer,
                               SIZE_T dwLength);

void WINAPI k32_GetSystemInfo(SYSTEM_INFO *lpSystemInfo);

void WINAPI k32_GlobalMemoryStatus(MEMORYSTATUS *lpBuffer);

LONG WINAPI k32_UnhandledExceptionFilter(EXCEPTION_POINTERS *ExceptionInfo);
void WINAPI k32_RaiseException(DWORD dwExceptionCode, DWORD dwExceptionFlags,
                               DWORD nNumberOfArguments, const DWORD *lpArguments);

DWORD WINAPI k32_CreateThread(void *lpThreadAttributes, DWORD dwStackSize, DWORD lpStartAddress,
                              void *lpParameter, DWORD dwCreationFlags, DWORD *lpThreadId);

void WINAPI k32_ExitThread(DWORD dwExitCode);

DWORD WINAPI k32_GetCurrentThreadId(void);
DWORD WINAPI k32_GetCurrentProcessId(void);

int WINAPI k32_MulDiv(int nNumber, int nNumerator, int nDenominator);

BOOL WINAPI k32_IsBadReadPtr(const void *lp, DWORD ucb);

BOOL WINAPI k32_IsBadWritePtr(void *lp, DWORD ucb);

BOOL WINAPI k32_IsBadCodePtr(const void *lpfn);

BOOL WINAPI k32_GetExitCodeThread(DWORD hThread, DWORD *lpExitCode);

DWORD WINAPI k32_WaitForSingleObject(DWORD hHandle, DWORD dwMilliseconds);
DWORD WINAPI k32_WaitForSingleObjectEx(DWORD hHandle, DWORD dwMilliseconds, BOOL bAlertable);

DWORD WINAPI k32_WaitForMultipleObjects(DWORD nCount, const DWORD *lpHandles, BOOL bWaitAll,
                                        DWORD dwMilliseconds);

DWORD WINAPI k32_CreateMutexA(const void *lpMutexAttributes, BOOL bInitialOwner,
                              const char *lpName);

DWORD WINAPI k32_OpenMutexA(DWORD dwDesiredAccess, BOOL bInheritHandle, const char *lpName);

BOOL WINAPI k32_ReleaseMutex(DWORD hMutex);

DWORD WINAPI k32_CreateSemaphoreA(const void *lpSemaphoreAttributes, LONG lInitialCount,
                                  LONG lMaximumCount, const char *lpName);

DWORD WINAPI k32_OpenSemaphoreA(DWORD dwDesiredAccess, BOOL bInheritHandle, const char *lpName);

BOOL WINAPI k32_ReleaseSemaphore(DWORD hSemaphore, LONG lReleaseCount, LONG *lpPreviousCount);

DWORD WINAPI k32_FindFirstChangeNotificationA(const char *lpPathName, BOOL bWatchSubtree,
                                              DWORD dwNotifyFilter);

BOOL WINAPI k32_FindNextChangeNotification(DWORD hChangeHandle);

BOOL WINAPI k32_FindCloseChangeNotification(DWORD hChangeHandle);

DWORD WINAPI k32_WaitForMultipleObjectsEx(DWORD nCount, const DWORD *lpHandles, BOOL bWaitAll,
                                          DWORD dwMilliseconds, BOOL bAlertable);

DWORD WINAPI k32_TlsAlloc(void);

BOOL WINAPI k32_TlsFree(DWORD dwTlsIndex);

DWORD WINAPI k32_TlsGetValue(DWORD dwTlsIndex);

BOOL WINAPI k32_TlsSetValue(DWORD dwTlsIndex, DWORD lpTlsValue);

void WINAPI k32_InitializeCriticalSection(CRITICAL_SECTION *lpCriticalSection);

BOOL WINAPI k32_EnterCriticalSection(CRITICAL_SECTION *lpCriticalSection);

void WINAPI k32_LeaveCriticalSection(CRITICAL_SECTION *lpCriticalSection);

void WINAPI k32_DeleteCriticalSection(CRITICAL_SECTION *lpCriticalSection);

DWORD WINAPI k32_GetProcessHeap(void);

DWORD WINAPI k32_HeapCreate(DWORD flOptions, DWORD dwInitialSize, DWORD dwMaximumSize);

BOOL WINAPI k32_HeapDestroy(DWORD hHeap);

void *WINAPI k32_HeapAlloc(DWORD hHeap, DWORD dwFlags, SIZE_T dwBytes);

void *WINAPI k32_HeapReAlloc(DWORD hHeap, DWORD dwFlags, void *lpMem, SIZE_T dwBytes);

BOOL WINAPI k32_HeapFree(DWORD hHeap, DWORD dwFlags, void *lpMem);

SIZE_T WINAPI k32_HeapSize(DWORD hHeap, DWORD dwFlags, const void *lpMem);

DWORD WINAPI k32_GlobalAlloc(UINT uFlags, SIZE_T dwBytes);

void *WINAPI k32_GlobalLock(DWORD hMem);

BOOL WINAPI k32_GlobalUnlock(DWORD hMem);

DWORD WINAPI k32_GlobalFree(DWORD hMem);

DWORD WINAPI k32_GlobalReAlloc(DWORD hMem, SIZE_T dwBytes, UINT uFlags);

SIZE_T WINAPI k32_GlobalSize(DWORD hMem);

SIZE_T WINAPI k32_GlobalCompact(DWORD dwMinFree);

UINT WINAPI k32_GlobalFlags(DWORD hMem);

DWORD WINAPI k32_GlobalHandle(const void *pMem);

DWORD WINAPI k32_LocalAlloc(UINT uFlags, SIZE_T uBytes);

DWORD WINAPI k32_LocalFree(DWORD hMem);

DWORD WINAPI k32_LocalReAlloc(DWORD hMem, SIZE_T uBytes, UINT uFlags);

void *WINAPI k32_LocalLock(DWORD hMem);

BOOL WINAPI k32_LocalUnlock(DWORD hMem);

SIZE_T WINAPI k32_LocalSize(DWORD hMem);

UINT WINAPI k32_LocalFlags(DWORD hMem);

DWORD WINAPI k32_LocalHandle(const void *pMem);

int WINAPI k32_MultiByteToWideChar(UINT CodePage, DWORD dwFlags, const char *lpMultiByteStr,
                                   int cbMultiByte, WCHAR *lpWideCharStr, int cchWideChar);

BOOL WINAPI k32_SetEnvironmentVariableA(const char *lpName, const char *lpValue);

int WINAPI k32_CompareStringA(DWORD Locale, DWORD dwCmpFlags, const char *lpString1, int cchCount1,
                              const char *lpString2, int cchCount2);

void WINAPI k32_Sleep(DWORD dwMilliseconds);
DWORD WINAPI k32_SleepEx(DWORD dwMilliseconds, BOOL bAlertable);
DWORD WINAPI k32_QueueUserAPC(DWORD pfnAPC, DWORD hThread, DWORD dwData);

DWORD WINAPI k32_GetTickCount(void);
BOOL WINAPI k32_QueryPerformanceFrequency(uint32_t *lpFrequency);
BOOL WINAPI k32_QueryPerformanceCounter(uint32_t *lpPerformanceCount);

int WINAPI k32_lstrlenA(const char *lpString);
int WINAPI k32_lstrlenW(const WCHAR *lpString);

char *WINAPI k32_lstrcpyA(char *lpString1, const char *lpString2);

char *WINAPI k32_lstrcatA(char *lpString1, const char *lpString2);

int WINAPI k32_lstrcmpA(const char *lpString1, const char *lpString2);

int WINAPI k32_lstrcmpiA(const char *lpString1, const char *lpString2);

char *WINAPI k32_lstrcpynA(char *lpString1, const char *lpString2, int iMaxLength);

DWORD WINAPI k32_FindResourceA(DWORD hModule, const char *lpName, const char *lpType);

DWORD WINAPI k32_FindResourceExA(DWORD hModule, const char *lpType, const char *lpName,
                                 WORD wLanguage);

DWORD WINAPI k32_LoadResource(DWORD hModule, DWORD hResInfo);

void *WINAPI k32_LockResource(DWORD hResData);

DWORD WINAPI k32_SizeofResource(DWORD hModule, DWORD hResInfo);

BOOL WINAPI k32_FreeResource(DWORD hResData);

BOOL WINAPI k32_EnumResourceNamesA(DWORD hModule, const char *lpType, DWORD lpEnumFunc,
                                   DWORD lParam);

UINT WINAPI k32_GetPrivateProfileIntA(const char *lpAppName, const char *lpKeyName, LONG nDefault,
                                      const char *lpFileName);

DWORD WINAPI k32_GetPrivateProfileStringA(const char *lpAppName, const char *lpKeyName,
                                          const char *lpDefault, char *lpReturnedString,
                                          DWORD nSize, const char *lpFileName);

BOOL WINAPI k32_WritePrivateProfileStringA(const char *lpAppName, const char *lpKeyName,
                                           const char *lpString, const char *lpFileName);

UINT WINAPI k32_GetProfileIntA(const char *lpAppName, const char *lpKeyName, LONG nDefault);

DWORD WINAPI k32_GetProfileStringA(const char *lpAppName, const char *lpKeyName,
                                   const char *lpDefault, char *lpReturnedString, DWORD nSize);

BOOL WINAPI k32_WriteProfileStringA(const char *lpAppName, const char *lpKeyName,
                                    const char *lpString);

DWORD WINAPI k32_GetPrivateProfileSectionA(const char *lpAppName, char *lpReturnedString,
                                           DWORD nSize, const char *lpFileName);

DWORD WINAPI k32_GetPrivateProfileSectionNamesA(char *lpszReturnBuffer, DWORD nSize,
                                                const char *lpFileName);

BOOL WINAPI k32_WritePrivateProfileStructA(const char *lpszSection, const char *lpszKey,
                                           const void *lpStruct, UINT uSizeStruct,
                                           const char *szFile);

BOOL WINAPI k32_GetPrivateProfileStructA(const char *lpszSection, const char *lpszKey,
                                         void *lpStruct, UINT uSizeStruct, const char *szFile);

BOOL WINAPI k32_WritePrivateProfileSectionA(const char *lpAppName, const char *lpString,
                                            const char *lpFileName);

DWORD WINAPI k32_GetProfileSectionA(const char *lpAppName, char *lpReturnedString, DWORD nSize);

BOOL WINAPI k32_WriteProfileSectionA(const char *lpAppName, const char *lpString);

UINT WINAPI k32_GetWindowsDirectoryA(char *lpBuffer, UINT uSize);

UINT WINAPI k32_GetSystemDirectoryA(char *lpBuffer, UINT uSize);

DWORD WINAPI k32_GetTempPathA(DWORD nBufferLength, char *lpBuffer);

UINT WINAPI k32_GetTempFileNameA(const char *lpPathName, const char *lpPrefixString, UINT uUnique,
                                 char *lpTempFileName);

DWORD WINAPI k32_SearchPathA(const char *lpPath, const char *lpFileName, const char *lpExtension,
                             DWORD nBufferLength, char *lpBuffer, DWORD *lpFilePart);

DWORD WINAPI k32_OpenFile(const char *lpFileName, void *lpReOpenBuff, UINT uStyle);

/**
 * @brief An environment variable's value, read from the running process's block
 *
 * @return false when the block has no such variable, or its value and terminator do not fit
 */
bool kernel32_environment_value(const char *name, char *out, size_t size);

/**
 * @brief @p text with each %NAME% in it replaced by the running process's
 *        variable of that name, as ExpandEnvironmentStringsA replaces them (Q113KRN)
 *
 * @return The bytes the whole takes, its NUL included. Where that is more than
 *         @p size, what @p out holds is of no use, and may lack a NUL.
 */
uint32_t kernel32_expand_environment(const char *text, char *out, uint32_t size);

DWORD WINAPI k32_ExpandEnvironmentStringsA(const char *lpSrc, char *lpDst, DWORD nSize);

void WINAPI k32_GetLocalTime(SYSTEMTIME *lpSystemTime);

DWORD WINAPI k32_GetTimeZoneInformation(TIME_ZONE_INFORMATION *lpTimeZoneInformation);

void WINAPI k32_GetSystemTime(SYSTEMTIME *lpSystemTime);

void WINAPI k32_GetSystemTimeAsFileTime(FILETIME *lpSystemTimeAsFileTime);

BOOL WINAPI k32_SystemTimeToFileTime(const SYSTEMTIME *lpSystemTime, FILETIME *lpFileTime);

BOOL WINAPI k32_FileTimeToSystemTime(const FILETIME *lpFileTime, SYSTEMTIME *lpSystemTime);

BOOL WINAPI k32_FileTimeToLocalFileTime(const FILETIME *lpFileTime, FILETIME *lpLocalFileTime);

BOOL WINAPI k32_LocalFileTimeToFileTime(const FILETIME *lpLocalFileTime, FILETIME *lpFileTime);

BOOL WINAPI k32_SetLocalTime(const SYSTEMTIME *lpSystemTime);

BOOL WINAPI k32_FileTimeToDosDateTime(const FILETIME *lpFileTime, WORD *lpFatDate, WORD *lpFatTime);

BOOL WINAPI k32_DosDateTimeToFileTime(DWORD wFatDate, DWORD wFatTime, FILETIME *lpFileTime);

LONG WINAPI k32_CompareFileTime(const FILETIME *lpFileTime1, const FILETIME *lpFileTime2);

BOOL WINAPI k32_GetFileTime(DWORD hFile, FILETIME *lpCreationTime, FILETIME *lpLastAccessTime,
                            FILETIME *lpLastWriteTime);

BOOL WINAPI k32_GetVolumeInformationA(const char *lpRootPathName, char *lpVolumeNameBuffer,
                                      DWORD nVolumeNameSize, DWORD *lpVolumeSerialNumber,
                                      DWORD *lpMaximumComponentLength, DWORD *lpFileSystemFlags,
                                      char *lpFileSystemNameBuffer, DWORD nFileSystemNameSize);

DWORD WINAPI k32_GetShortPathNameA(const char *lpszLongPath, char *lpszShortPath, DWORD cchBuffer);

BOOL WINAPI k32_CopyFileA(const char *lpExistingFileName, const char *lpNewFileName,
                          BOOL bFailIfExists);

int WINAPI k32_GetLocaleInfoA(DWORD Locale, DWORD LCType, char *lpLCData, int cchData);

int WINAPI k32_GetDateFormatA(DWORD Locale, DWORD dwFlags, const SYSTEMTIME *lpDate,
                              const char *lpFormat, char *lpDateStr, int cchDate);

int WINAPI k32_GetTimeFormatA(DWORD Locale, DWORD dwFlags, const SYSTEMTIME *lpTime,
                              const char *lpFormat, char *lpTimeStr, int cchTime);

BOOL WINAPI k32_EnumDateFormatsA(DWORD lpDateFmtEnumProc, DWORD Locale, DWORD dwFlags);
BOOL WINAPI k32_EnumSystemLocalesA(DWORD lpLocaleEnumProc, DWORD dwFlags);

BOOL WINAPI k32_EnumTimeFormatsA(DWORD lpTimeFmtEnumProc, DWORD Locale, DWORD dwFlags);

int WINAPI k32_GetNumberFormatA(DWORD Locale, DWORD dwFlags, const char *lpValue,
                                const void *lpFormat, char *lpNumberStr, int cchNumber);

/**
 * @brief The local time as GetLocalTime answers it, into kernel memory
 */
void kernel32_local_time(SYSTEMTIME *now);

/**
 * @brief Now, as a FILETIME, on the clock GetSystemTime reads
 */
FILETIME kernel32_now_filetime(void);

DWORD WINAPI k32_CreateFileA(const char *lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                             void *lpSecurityAttributes, DWORD dwCreationDisposition,
                             DWORD dwFlagsAndAttributes, DWORD hTemplateFile);

BOOL WINAPI k32_DeleteFileA(const char *lpFileName);

DWORD WINAPI k32_FindFirstFileA(const char *lpFileName, void *lpFindFileData);

BOOL WINAPI k32_FindClose(DWORD hFindFile);

DWORD WINAPI k32__lopen(const char *lpPathName, LONG iReadWrite);

DWORD WINAPI k32__lcreat(const char *lpPathName, LONG iAttribute);

DWORD WINAPI k32__lread(DWORD hFile, void *lpBuffer, DWORD uBytes);

DWORD WINAPI k32__lwrite(DWORD hFile, const char *lpBuffer, DWORD uBytes);

DWORD WINAPI k32__llseek(DWORD hFile, LONG lOffset, LONG iOrigin);

DWORD WINAPI k32__lclose(DWORD hFile);

DWORD WINAPI k32__hread(DWORD hFile, void *lpBuffer, LONG lBytes);

DWORD WINAPI k32__hwrite(DWORD hFile, const char *lpBuffer, LONG lBytes);

LONG WINAPI k32_InterlockedIncrement(LONG *lpAddend);

LONG WINAPI k32_InterlockedDecrement(LONG *lpAddend);

LONG WINAPI k32_InterlockedExchange(LONG *Target, LONG Value);

void WINAPI k32_RtlMoveMemory(void *Destination, const void *Source, DWORD Length);
void WINAPI k32_RtlZeroMemory(void *Destination, DWORD Length);

BOOL WINAPI k32_DisableThreadLibraryCalls(DWORD hLibModule);

void WINAPI k32_DebugBreak(void);

DWORD WINAPI k32_GetThreadLocale(void);

DWORD WINAPI k32_GetSystemDefaultLCID(void);

DWORD WINAPI k32_GetUserDefaultLangID(void);

DWORD WINAPI k32_GetSystemDefaultLangID(void);

BOOL WINAPI k32_IsDBCSLeadByte(BYTE TestChar);

BOOL WINAPI k32_IsDBCSLeadByteEx(UINT CodePage, BYTE TestChar);

BOOL WINAPI k32_IsBadStringPtrA(const char *lpsz, UINT ucchMax);

DWORD WINAPI k32_GetFileSize(DWORD hFile, DWORD *lpFileSizeHigh);

DWORD WINAPI k32_CreateEventA(const void *lpEventAttributes, BOOL bManualReset, BOOL bInitialState,
                              const char *lpName);

DWORD WINAPI k32_OpenEventA(DWORD dwDesiredAccess, BOOL bInheritHandle, const char *lpName);

BOOL WINAPI k32_SetEvent(DWORD hEvent);

BOOL WINAPI k32_ResetEvent(DWORD hEvent);
BOOL WINAPI k32_PulseEvent(DWORD hEvent);
BOOL WINAPI k32_GetOverlappedResult(DWORD hFile, const void *lpOverlapped,
                                    DWORD *lpNumberOfBytesTransferred, BOOL bWait);

DWORD WINAPI k32_CreateFileMappingA(DWORD hFile, const void *lpFileMappingAttributes,
                                    DWORD flProtect, DWORD dwMaximumSizeHigh,
                                    DWORD dwMaximumSizeLow, const char *lpName);

DWORD WINAPI k32_OpenFileMappingA(DWORD dwDesiredAccess, BOOL bInheritHandle, const char *lpName);

DWORD WINAPI k32_MapViewOfFile(DWORD hFileMappingObject, DWORD dwDesiredAccess,
                               DWORD dwFileOffsetHigh, DWORD dwFileOffsetLow,
                               DWORD dwNumberOfBytesToMap);

BOOL WINAPI k32_FlushViewOfFile(const void *lpBaseAddress, DWORD dwNumberOfBytesToFlush);

BOOL WINAPI k32_UnmapViewOfFile(const void *lpBaseAddress);

DWORD WINAPI k32_GlobalAddAtomA(const char *lpString);

DWORD WINAPI k32_GlobalFindAtomA(const char *lpString);

DWORD WINAPI k32_GlobalDeleteAtom(DWORD nAtom);

UINT WINAPI k32_GlobalGetAtomNameA(DWORD nAtom, char *lpBuffer, int nSize);

DWORD WINAPI k32_AddAtomA(const char *lpString);

DWORD WINAPI k32_FindAtomA(const char *lpString);

DWORD WINAPI k32_DeleteAtom(DWORD nAtom);

UINT WINAPI k32_GetAtomNameA(DWORD nAtom, char *lpBuffer, int nSize);

BOOL WINAPI k32_InitAtomTable(DWORD nSize);

void WINAPI k32_ReinitializeCriticalSection(CRITICAL_SECTION *lpCriticalSection);

BOOL WINAPI k32_ThunkConnect32(DWORD pThunkData, const char *pszThunkFun16, const char *pszDll16,
                               const char *pszDll32, DWORD hInst32, DWORD dwReason);

DWORD WINAPI k32_MapSLFix(DWORD sptr);
DWORD WINAPI k32_FormatMessageA(DWORD dwFlags, DWORD lpSource, DWORD dwMessageId,
                                DWORD dwLanguageId, DWORD lpBuffer, DWORD nSize, DWORD Arguments);
BOOL WINAPI k32_GetComputerNameA(char *lpBuffer, DWORD *nSize);

/* One name a search found, for LB_DIR: its short form and its attributes. */
typedef struct
{
    char name[FS_ALIAS_SIZE];
    uint8_t attributes;
    uint8_t unused;
} Kernel32ListEntry;

/**
 * @brief Every entry a full path's pattern finds on a served drive, in the
 *        order the server found them, before any gateway
 *
 * Each by its alias, or by its name when that is its only one. A drive no
 * server serves holds nothing to find.
 *
 * @param[out] count_out How many were put in @p entries, at most @p capacity
 * @return ERROR_SUCCESS, also when nothing matched; the search's error when its
 *         folder is not there, or ERROR_NOT_READY
 */
DWORD kernel32_list_entries(const char *full, Kernel32ListEntry *entries, uint32_t capacity,
                            uint32_t *count_out);

/* A folder a search found in another, for SHBrowseForFolderA's tree. */
typedef struct
{
    /* Its long name in the caller's pool, terminated, and its alias, empty when that is its only
     * one. */
    uint16_t name_offset;
    uint16_t name_length;
    char alias[FS_ALIAS_SIZE];
    uint16_t written_date;
    uint16_t written_time;
    uint32_t attributes;
    /* Whether a folder is in it in turn. */
    bool has_folders;
} Kernel32Folder;

/**
 * @brief Whether a folder on a served drive holds a folder that is not
 *        hidden; before any gateway
 *
 * @param full The folder, as kernel32_list_folders takes one
 */
bool kernel32_has_folders(const char *full);

/**
 * @brief The folders in a folder on a served drive, in the order the server
 *        found them, "." and ".." and the hidden ones left out, each with
 *        whether it holds a folder in turn; before any gateway
 *
 * @param full The folder: a drive's root, "C:\", or a full path with no
 *        backslash at its end
 * @param names A pool of @p names_size bytes the long names go in, from
 *        @p names_used on, which grows past them
 * @param[out] count_out How many were put in @p folders, at most @p capacity
 * @return ERROR_SUCCESS, also for a folder with none; the search's error when
 *         the folder is not there, or ERROR_NOT_READY
 */
DWORD kernel32_list_folders(const char *full, Kernel32Folder *folders, uint32_t capacity,
                            char *names, uint32_t names_size, uint32_t *names_used,
                            uint32_t *count_out);

/**
 * @brief SetCurrentDirectoryA's change for a name the kernel holds
 *
 * @return ERROR_SUCCESS, or the error SetCurrentDirectoryA would leave
 */
DWORD kernel32_change_directory(const char *name);

/**
 * @brief Whether a name the kernel holds is a folder on a served drive
 */
bool kernel32_is_folder(const char *name);
BOOL WINAPI k32_SetThreadPriority(DWORD hThread, int nPriority);
int WINAPI k32_GetThreadPriority(DWORD hThread);
BOOL WINAPI k32_SetPriorityClass(DWORD hProcess, DWORD dwPriorityClass);
DWORD WINAPI k32_GetPriorityClass(DWORD hProcess);

struct SharedObject;

/**
 * @brief Give a file mapping's pages and its place in the window back
 *
 * The machine's object table calls it with each object whose last reference
 * goes; anything but a mapping is left alone.
 */
void kernel32_mapping_teardown(struct SharedObject *object);

/**
 * @brief Where Windows 95 looks for a bare name, the first place that has it
 *
 * Q70FIO sp and Q73LOAD: the directory of @p program, then @p current, the
 * system directory, the Windows directory and each of @p path_list's,
 * separated by ';'; NULL for none. SearchPathA asks with the caller's own
 * places, a child's imports with the child's, and ShellExecuteA with no
 * program, never looking beside the caller's own (Q79SHEX bare).
 *
 * @param[out] full FILE_PATH_MAX bytes: where it was found
 */
bool kernel32_search(const char *program, const char *current, const char *path_list,
                     const char *name, char *full);

/**
 * @brief Give back a start's load set, its holds closed, for a thread destroyed while it read
 */
void kernel32_load_set_abandon(void *set);

/**
 * @brief Give back a copy across drives, its opens closed and its frame freed, for a thread
 *        destroyed while it copied
 */
void kernel32_file_copy_abandon(void *copy);

struct FileObject;

/**
 * @brief Copy bytes just written to a file into its mappings' pages nothing has touched
 *
 * Windows 95 fills a mapping's page from its file at the page's first use
 * (Q74MAP fill); a page any process has read or written keeps what it has
 * (ADR-201).
 *
 * @param file The open the bytes went through
 * @param where Where in the file they went
 * @param except A mapping whose pages are left alone, or NULL
 */
void kernel32_mappings_patch(struct FileObject *file, uint32_t where, const void *bytes,
                             uint32_t count, const struct SharedObject *except);

/**
 * @brief Write back what a process's views of files hold that the files do not
 *
 * The process's own last call makes it, before anything waiting for the
 * process wakes (Q74MAP unflushed child_exited).
 */
void kernel32_mappings_process_ended(uint32_t pid);

/**
 * @brief VirtualQuery's answer for an address in one of the current process's views
 *
 * @return false when the address is in none of them
 */
bool kernel32_mapping_query(uint32_t address, MEMORY_BASIC_INFORMATION *info);

/* The module the boot carries SYSTEM.INI as, and the file it stands for. */
#define K32_SYSTEM_INI_MODULE_NAME "SYSTEM.INI"
#define K32_SYSTEM_INI_PATH "C:\\WINDOWS\\SYSTEM.INI"

/* Where Windows 95 keeps itself and its system files (Q70FIO dir). */
#define K32_WINDOWS_DIRECTORY "C:\\WINDOWS"
#define K32_SYSTEM_DIRECTORY "C:\\WINDOWS\\SYSTEM"

/**
 * @brief Take the profile calls' memory from boot frames, and make WIN.INI's
 *        text and SYSTEM.INI's, from the file's bytes the boot carries (NULL
 *        for none)
 *
 * GetPrivateProfileStringA then reads its keys as it would read the file in
 * the Windows directory (ADR-174, ADR-191).
 */
bool k32_profiles_boot(PhysAllocator *allocator, const uint8_t *system_ini, uint32_t size);

/**
 * @brief Write back the profile cache's text if its file is on @p letter's
 *        drive, before that drive is unmounted (ADR-191); it may wait
 */
void k32_profile_drive_closing(uint32_t letter);

/**
 * @brief Give back the profile calls' lock for a thread destroyed holding it
 */
void k32_profile_abandon(void);

/**
 * @brief WIN.INI's key in a section set to a value, all three the kernel's own strings
 *
 * WriteProfileStringA's work for a USER32 body (SPI_SETDESKWALLPAPER's
 * SPIF_UPDATEINIFILE), which may wait for the drive as that call does: it
 * runs outside the gateway. It may set the thread's last error.
 */
bool k32_win_ini_write(const char *section, const char *key, const char *value);

/**
 * @brief WIN.INI's value for a key in a section, into the kernel's own @p out
 *
 * GetProfileStringA's work for a USER32 body (SPI_SETDESKPATTERN's NULL),
 * which may wait for the drive as that call does: it runs outside the
 * gateway. The caller's last error is left alone.
 *
 * @return false when the key has no value there; @p out is cut at @p size - 1
 */
bool k32_win_ini_read(const char *section, const char *key, char *out, uint32_t size);

/**
 * @brief Write the INI cache back before a request of its drive, once it has
 *        held a change for half a second; it may wait
 */
void k32_profile_catch_up(uint32_t letter);

/*
 * The program a name stands for, found as CreateProcessA finds one: in the
 * root of C: or bare, among the boot's modules (ADR-168); NULL for none.
 */
const BootObject *k32_program_named(const char *name);

/** @brief Whether k32_start_program would find @p program, asked for in @p directory */
bool k32_program_found(const char *program, const char *directory);

/**
 * @brief Start a command line the kernel holds, as WinExec starts one
 *
 * @param process_out Where the child's handle goes, the caller's to close, or
 *        NULL for none
 * @return The error, or ERROR_SUCCESS
 */
DWORD k32_start_command(const char *command_line, const char *directory, UINT show,
                        DWORD *process_out);

/**
 * @brief Start a program as ShellExecuteA does, by its name and the
 *        parameters given apart (Q79SHEX)
 *
 * @param directory Where it starts, and where a bare name is looked for
 *        first; empty for the caller's current directory
 * @param process_out As k32_start_command's
 * @return The error, or ERROR_SUCCESS
 */
DWORD k32_start_program(const char *program, const char *parameters, const char *directory,
                        UINT show, DWORD *process_out);

#ifdef __cplusplus
}
#endif

#endif /* _KERNEL32_H_ */
