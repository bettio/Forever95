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
 * Each entry is the undecorated name, the bytes of arguments the __stdcall
 * callee removes, and the ordinal Windows 95's own KERNEL32 gives the name,
 * read from its export table (ADR-164). The export table, the user thunks and
 * the syscall dispatch table are all generated from these lists, so a name,
 * its ordinal, its thunk and the body it reaches cannot drift apart, and a
 * name in neither list fails to link.
 *
 * A name's position is its syscall ID (PRABI-1 §8, KERNEL32 namespace). The
 * IDs are baked into the thunks, so names are only ever appended, and only to
 * the extensions.
 */
#define KERNEL32_HISTORICAL(X)                                                                     \
    X(GetCPInfo, 8, 282)                                                                           \
    X(GetCommandLineA, 0, 289)                                                                     \
    X(GetVersion, 0, 429)                                                                          \
    X(ExitProcess, 4, 214)                                                                         \
    X(RtlUnwind, 16, 592)                                                                          \
    X(UnhandledExceptionFilter, 4, 704)                                                            \
    X(GetModuleFileNameA, 12, 350)                                                                 \
    X(GetACP, 0, 276)                                                                              \
    X(GetOEMCP, 0, 361)                                                                            \
    X(GetEnvironmentStrings, 0, 321)                                                               \
    X(GetStdHandle, 4, 397)                                                                        \
    X(GetFileType, 4, 334)                                                                         \
    X(GetStartupInfoA, 4, 395)                                                                     \
    X(VirtualFree, 12, 714)                                                                        \
    X(VirtualAlloc, 16, 713)                                                                       \
    X(WriteFile, 20, 740)                                                                          \
    X(GetLastError, 0, 342)

/*
 * Names beyond the historical set, each added with its own milestone or task
 * group and never as a stub of mine: kernel32-api-contract.md section 25 lists
 * the first extensions and the protected-runtime specification's section 21
 * the later ones, and a program built only against the seventeen never imports
 * them. The names Windows 95 itself exports only as failing stubs answer as
 * its stubs do (KERNEL32_W95_STUBS in kernel32/kernel32.h).
 */
#define KERNEL32_EXTENSIONS(X)                                                                     \
    X(ReadFile, 20, 579)                                                                           \
    X(SetStdHandle, 8, 665)                                                                        \
    X(CloseHandle, 4, 137)                                                                         \
    X(FlushFileBuffers, 4, 260)                                                                    \
    X(SetFilePointer, 16, 651)                                                                     \
    X(WideCharToMultiByte, 32, 729)                                                                \
    X(GetModuleHandleA, 4, 352)                                                                    \
    X(GetProcAddress, 8, 374)                                                                      \
    X(LoadLibraryA, 4, 497)                                                                        \
    X(FreeLibrary, 4, 271)                                                                         \
    X(VirtualProtect, 16, 716)                                                                     \
    X(VirtualQuery, 12, 718)                                                                       \
    X(GetSystemInfo, 4, 406)                                                                       \
    X(GlobalMemoryStatus, 4, 450)                                                                  \
    X(SetLastError, 4, 656)                                                                        \
    X(GetEnvironmentVariableA, 12, 324)                                                            \
    X(FreeEnvironmentStringsA, 4, 268)                                                             \
    X(CreateThread, 24, 178)                                                                       \
    X(ExitThread, 4, 215)                                                                          \
    X(GetCurrentThreadId, 0, 309)                                                                  \
    X(GetExitCodeThread, 8, 328)                                                                   \
    X(WaitForSingleObject, 8, 725)                                                                 \
    X(TlsAlloc, 0, 691)                                                                            \
    X(TlsFree, 4, 693)                                                                             \
    X(TlsGetValue, 4, 695)                                                                         \
    X(TlsSetValue, 8, 696)                                                                         \
    X(InitializeCriticalSection, 4, 474)                                                           \
    X(EnterCriticalSection, 4, 195)                                                                \
    X(LeaveCriticalSection, 4, 496)                                                                \
    X(GetProcessHeap, 0, 377)                                                                      \
    X(HeapAlloc, 12, 461)                                                                          \
    X(HeapReAlloc, 16, 467)                                                                        \
    X(HeapFree, 12, 465)                                                                           \
    X(HeapSize, 12, 469)                                                                           \
    X(GlobalAlloc, 8, 438)                                                                         \
    X(GlobalLock, 4, 449)                                                                          \
    X(GlobalUnlock, 4, 455)                                                                        \
    X(GlobalFree, 4, 445)                                                                          \
    X(GlobalReAlloc, 12, 451)                                                                      \
    X(GlobalSize, 4, 452)                                                                          \
    X(GlobalCompact, 4, 439)                                                                       \
    X(GlobalFlags, 4, 444)                                                                         \
    X(GlobalHandle, 4, 448)                                                                        \
    X(LocalAlloc, 8, 503)                                                                          \
    X(LocalFree, 4, 507)                                                                           \
    X(LocalReAlloc, 12, 510)                                                                       \
    X(LocalLock, 4, 509)                                                                           \
    X(LocalUnlock, 4, 513)                                                                         \
    X(LocalSize, 4, 512)                                                                           \
    X(LocalFlags, 4, 506)                                                                          \
    X(MultiByteToWideChar, 24, 536)                                                                \
    X(SetEnvironmentVariableA, 8, 643)                                                             \
    X(CompareStringA, 24, 143)                                                                     \
    X(Sleep, 4, 681)                                                                               \
    X(GetTickCount, 0, 423)                                                                        \
    X(lstrlenA, 4, 781)                                                                            \
    X(lstrcpyA, 8, 775)                                                                            \
    X(lstrcatA, 8, 766)                                                                            \
    X(lstrcmpA, 8, 769)                                                                            \
    X(GetProfileIntA, 12, 384)                                                                     \
    X(GetProfileStringA, 20, 388)                                                                  \
    X(WriteProfileStringA, 12, 751)                                                                \
    X(RaiseException, 16, 569)                                                                     \
    X(GetLocalTime, 4, 343)                                                                        \
    X(GetLocaleInfoA, 16, 344)                                                                     \
    X(GetDateFormatA, 24, 310)                                                                     \
    X(GetTimeFormatA, 24, 424)                                                                     \
    X(lstrcmpiA, 8, 772)                                                                           \
    X(lstrcpynA, 12, 778)                                                                          \
    X(CreateFileA, 28, 158)                                                                        \
    X(DeleteFileA, 4, 186)                                                                         \
    X(FindFirstFileA, 8, 250)                                                                      \
    X(FindClose, 4, 246)                                                                           \
    X(_lopen, 8, 761)                                                                              \
    X(_lcreat, 8, 759)                                                                             \
    X(_lread, 12, 762)                                                                             \
    X(_lwrite, 12, 763)                                                                            \
    X(_llseek, 12, 760)                                                                            \
    X(_lclose, 4, 758)                                                                             \
    X(GetCurrentProcessId, 0, 307)                                                                 \
    X(GetModuleFileNameW, 12, 351)                                                                 \
    X(FindNextFileW, 8, 254)                                                                       \
    X(FindFirstFileW, 8, 251)                                                                      \
    X(FreeEnvironmentStringsW, 4, 269)                                                             \
    X(GetEnvironmentStringsW, 0, 323)                                                              \
    X(GetStringTypeW, 16, 401)                                                                     \
    X(LCMapStringW, 24, 495)                                                                       \
    X(SetEnvironmentVariableW, 8, 644)                                                             \
    X(GetLocaleInfoW, 16, 345)                                                                     \
    X(CompareStringW, 24, 144)                                                                     \
    X(GetCurrentDirectoryW, 8, 305)                                                                \
    X(SetCurrentDirectoryW, 4, 638)                                                                \
    X(SetFileAttributesW, 8, 650)                                                                  \
    X(GetFullPathNameW, 16, 336)                                                                   \
    X(CreateDirectoryW, 8, 155)                                                                    \
    X(DeleteFileW, 4, 187)                                                                         \
    X(MoveFileW, 8, 534)                                                                           \
    X(RemoveDirectoryW, 4, 587)                                                                    \
    X(GetDriveTypeW, 4, 320)                                                                       \
    X(HeapUnlock, 4, 470)                                                                          \
    X(HeapWalk, 8, 472)                                                                            \
    X(HeapLock, 4, 466)                                                                            \
    X(HeapCompact, 8, 462)                                                                         \
    X(CreateFileW, 28, 161)                                                                        \
    X(MulDiv, 12, 535)                                                                             \
    X(IsBadReadPtr, 8, 482)                                                                        \
    X(IsBadWritePtr, 8, 485)                                                                       \
    X(IsBadCodePtr, 4, 479)                                                                        \
    X(HeapCreate, 12, 463)                                                                         \
    X(HeapDestroy, 4, 464)                                                                         \
    X(HeapValidate, 12, 471)                                                                       \
    X(DeleteCriticalSection, 4, 185)                                                               \
    X(GetCurrentProcess, 0, 306)                                                                   \
    X(GetCurrentThread, 0, 308)                                                                    \
    X(DuplicateHandle, 28, 192)                                                                    \
    X(SetHandleCount, 4, 654)                                                                      \
    X(SetErrorMode, 4, 645)                                                                        \
    X(SetUnhandledExceptionFilter, 4, 676)                                                         \
    X(OutputDebugStringA, 4, 550)                                                                  \
    X(Beep, 8, 110)                                                                                \
    X(GetCommandLineW, 0, 290)                                                                     \
    X(GetTimeZoneInformation, 4, 426)                                                              \
    X(GetSystemTime, 4, 408)                                                                       \
    X(SystemTimeToFileTime, 8, 684)                                                                \
    X(FileTimeToSystemTime, 8, 240)                                                                \
    X(FileTimeToLocalFileTime, 8, 239)                                                             \
    X(LocalFileTimeToFileTime, 8, 505)                                                             \
    X(SetLocalTime, 4, 657)                                                                        \
    X(GetStringTypeA, 20, 398)                                                                     \
    X(LCMapStringA, 24, 494)                                                                       \
    X(IsValidCodePage, 4, 490)                                                                     \
    X(IsValidLocale, 8, 491)                                                                       \
    X(GetUserDefaultLCID, 0, 427)                                                                  \
    X(FindNextFileA, 8, 253)                                                                       \
    X(SetEndOfFile, 4, 642)                                                                        \
    X(GetDiskFreeSpaceA, 20, 315)                                                                  \
    X(GetLogicalDrives, 0, 348)                                                                    \
    X(GetFileAttributesA, 4, 329)                                                                  \
    X(GetCurrentDirectoryA, 8, 304)                                                                \
    X(SetCurrentDirectoryA, 4, 637)                                                                \
    X(SetFileAttributesA, 8, 649)                                                                  \
    X(GetFullPathNameA, 16, 335)                                                                   \
    X(GetDriveTypeA, 4, 319)                                                                       \
    X(CreateDirectoryA, 8, 152)                                                                    \
    X(RemoveDirectoryA, 4, 586)                                                                    \
    X(GetFileAttributesW, 4, 330)                                                                  \
    X(MoveFileA, 8, 531)                                                                           \
    X(GetExitCodeProcess, 8, 327)                                                                  \
    X(CreateProcessA, 40, 171)                                                                     \
    X(CreateProcessW, 40, 172)                                                                     \
    X(ReadConsoleA, 20, 570)                                                                       \
    X(SetConsoleMode, 8, 630)                                                                      \
    X(GetConsoleMode, 8, 297)                                                                      \
    X(WriteConsoleA, 20, 731)                                                                      \
    X(GetFileInformationByHandle, 8, 331)                                                          \
    X(PeekNamedPipe, 24, 554)                                                                      \
    X(ReadConsoleInputA, 16, 571)                                                                  \
    X(PeekConsoleInputA, 16, 552)                                                                  \
    X(GetNumberOfConsoleInputEvents, 8, 359)                                                       \
    X(LockFile, 20, 514)                                                                           \
    X(UnlockFile, 20, 706)                                                                         \
    X(CreatePipe, 16, 170)                                                                         \
    X(SetFileTime, 16, 652)                                                                        \
    X(TerminateProcess, 8, 686)                                                                    \
    X(ResumeThread, 4, 589)                                                                        \
    X(SetConsoleCtrlHandler, 8, 627)                                                               \
    X(GetPrivateProfileIntA, 16, 364)                                                              \
    X(GetPrivateProfileStringA, 24, 370)                                                           \
    X(WritePrivateProfileStringA, 16, 744)                                                         \
    X(FindResourceA, 12, 255)                                                                      \
    X(LoadResource, 8, 502)                                                                        \
    X(LockResource, 4, 516)                                                                        \
    X(SizeofResource, 8, 680)                                                                      \
    X(FreeResource, 4, 273)                                                                        \
    X(InterlockedIncrement, 4, 477)                                                                \
    X(InterlockedDecrement, 4, 475)                                                                \
    X(InterlockedExchange, 8, 476)                                                                 \
    X(RtlMoveMemory, 12, 591)                                                                      \
    X(DisableThreadLibraryCalls, 4, 189)                                                           \
    X(DebugBreak, 0, 181)                                                                          \
    X(GetThreadLocale, 0, 419)                                                                     \
    X(GetSystemDefaultLCID, 0, 402)                                                                \
    X(GetUserDefaultLangID, 0, 428)                                                                \
    X(GetSystemDefaultLangID, 0, 403)                                                              \
    X(IsDBCSLeadByte, 4, 486)                                                                      \
    X(IsDBCSLeadByteEx, 8, 487)                                                                    \
    X(IsBadStringPtrA, 8, 483)                                                                     \
    X(GetFileSize, 8, 332)                                                                         \
    X(CreateEventA, 16, 156)                                                                       \
    X(SetEvent, 4, 646)                                                                            \
    X(ResetEvent, 4, 588)                                                                          \
    X(CreateFileMappingA, 24, 159)                                                                 \
    X(OpenFileMappingA, 12, 541)                                                                   \
    X(MapViewOfFile, 20, 527)                                                                      \
    X(FlushViewOfFile, 8, 262)                                                                     \
    X(UnmapViewOfFile, 4, 708)                                                                     \
    X(GlobalAddAtomA, 4, 436)                                                                      \
    X(GlobalFindAtomA, 4, 441)                                                                     \
    X(GlobalDeleteAtom, 4, 440)                                                                    \
    X(GlobalGetAtomNameA, 12, 446)                                                                 \
    X(AddAtomA, 4, 50)                                                                             \
    X(FindAtomA, 4, 244)                                                                           \
    X(DeleteAtom, 4, 184)                                                                          \
    X(GetAtomNameA, 12, 277)                                                                       \
    X(InitAtomTable, 4, 473)                                                                       \
    X(ReinitializeCriticalSection, 4, 583)                                                         \
    X(ThunkConnect32, 24, 690)                                                                     \
    X(MapSLFix, 4, 526)                                                                            \
    X(FT_Thunk, 0, 234)                                                                            \
    X(FT_Exit20, 20, 221)                                                                          \
    X(FT_Exit24, 24, 222)                                                                          \
    X(FreeLibrary16, 4, 36 | K32_ORDINAL_NO_NAME)                                                  \
    X(QT_Thunk, 0, 561)                                                                            \
    X(FT_Prolog, 0, 233)                                                                           \
    X(WinExec, 8, 730)                                                                             \
    X(OpenProcess, 12, 545)                                                                        \
    X(FillConsoleOutputCharacterW, 20, 243)                                                        \
    X(GetConsoleTitleW, 8, 301)                                                                    \
    X(PeekConsoleInputW, 16, 553)                                                                  \
    X(ReadConsoleInputW, 16, 572)                                                                  \
    X(ReadConsoleOutputCharacterW, 20, 576)                                                        \
    X(ReadConsoleOutputW, 20, 577)                                                                 \
    X(ReadConsoleW, 20, 578)                                                                       \
    X(ScrollConsoleScreenBufferW, 20, 615)                                                         \
    X(SetConsoleCP, 4, 626)                                                                        \
    X(SetConsoleOutputCP, 4, 631)                                                                  \
    X(SetConsoleTitleW, 4, 635)                                                                    \
    X(WriteConsoleInputW, 16, 733)                                                                 \
    X(WriteConsoleOutputCharacterW, 20, 737)                                                       \
    X(WriteConsoleOutputW, 20, 738)                                                                \
    X(WriteConsoleW, 20, 739)                                                                      \
    X(GetConsoleScreenBufferInfo, 8, 299)                                                          \
    X(SetConsoleCursorPosition, 8, 629)                                                            \
    X(GetConsoleCursorInfo, 8, 296)                                                                \
    X(SetConsoleCursorInfo, 8, 628)                                                                \
    X(SetConsoleTextAttribute, 8, 633)                                                             \
    X(GetLargestConsoleWindowSize, 4, 341)                                                         \
    X(GetConsoleTitleA, 8, 300)                                                                    \
    X(SetConsoleTitleA, 4, 634)                                                                    \
    X(FillConsoleOutputCharacterA, 20, 242)                                                        \
    X(FillConsoleOutputAttribute, 20, 241)                                                         \
    X(ReadConsoleOutputCharacterA, 20, 575)                                                        \
    X(ReadConsoleOutputAttribute, 20, 574)                                                         \
    X(WriteConsoleOutputCharacterA, 20, 736)                                                       \
    X(WriteConsoleOutputAttribute, 20, 735)                                                        \
    X(ReadConsoleOutputA, 20, 573)                                                                 \
    X(WriteConsoleOutputA, 20, 734)                                                                \
    X(ScrollConsoleScreenBufferA, 20, 614)                                                         \
    X(CreateConsoleScreenBuffer, 20, 151)                                                          \
    X(SetConsoleActiveScreenBuffer, 4, 625)                                                        \
    X(SetConsoleScreenBufferSize, 8, 632)                                                          \
    X(SetConsoleWindowInfo, 12, 636)                                                               \
    X(FlushConsoleInputBuffer, 4, 259)                                                             \
    X(WriteConsoleInputA, 16, 732)                                                                 \
    X(GetNumberOfConsoleMouseButtons, 4, 360)                                                      \
    X(GetConsoleCP, 0, 295)                                                                        \
    X(GetConsoleOutputCP, 0, 298)                                                                  \
    X(AllocConsole, 0, 103)                                                                        \
    X(FreeConsole, 0, 267)                                                                         \
    X(GenerateConsoleCtrlEvent, 8, 275)                                                            \
    X(FileTimeToDosDateTime, 12, 238)                                                              \
    X(DosDateTimeToFileTime, 12, 191)                                                              \
    X(CompareFileTime, 8, 142)                                                                     \
    X(GetFileTime, 16, 333)                                                                        \
    X(GetVolumeInformationA, 32, 432)                                                              \
    X(GetShortPathNameA, 12, 393)                                                                  \
    X(CopyFileA, 12, 149)                                                                          \
    X(GetPrivateProfileSectionA, 16, 366)                                                          \
    X(GetPrivateProfileSectionNamesA, 12, 367)                                                     \
    X(WritePrivateProfileSectionA, 12, 742)                                                        \
    X(GetProfileSectionA, 12, 386)                                                                 \
    X(WriteProfileSectionA, 8, 749)                                                                \
    X(GetWindowsDirectoryA, 8, 434)                                                                \
    X(_hread, 12, 756)                                                                             \
    X(_hwrite, 12, 757)                                                                            \
    X(GetSystemDirectoryA, 8, 404)                                                                 \
    X(GetTempPathA, 8, 416)                                                                        \
    X(GetTempFileNameA, 16, 414)                                                                   \
    X(SearchPathA, 24, 616)                                                                        \
    X(OpenFile, 12, 540)                                                                           \
    X(FormatMessageA, 28, 265)                                                                     \
    X(GetComputerNameA, 8, 293)                                                                    \
    X(SetThreadPriority, 8, 674)                                                                   \
    X(GetThreadPriority, 4, 420)                                                                   \
    X(SetPriorityClass, 8, 662)                                                                    \
    X(GetPriorityClass, 4, 363)                                                                    \
    X(LoadLibraryExA, 12, 498)                                                                     \
    X(WaitForMultipleObjects, 16, 723)                                                             \
    X(WaitForMultipleObjectsEx, 20, 724)                                                           \
    X(CreateMutexA, 12, 166)                                                                       \
    X(OpenMutexA, 12, 543)                                                                         \
    X(ReleaseMutex, 4, 584)                                                                        \
    X(CreateSemaphoreA, 16, 174)                                                                   \
    X(OpenSemaphoreA, 12, 547)                                                                     \
    X(ReleaseSemaphore, 12, 585)                                                                   \
    X(FindFirstChangeNotificationA, 12, 248)                                                       \
    X(FindNextChangeNotification, 4, 252)                                                          \
    X(FindCloseChangeNotification, 4, 247)                                                         \
    X(GetDiskFreeSpaceExA, 16, 316)                                                                \
    X(CreateToolhelp32Snapshot, 8, 179)                                                            \
    X(Process32First, 8, 557)                                                                      \
    X(Process32Next, 8, 558)                                                                       \
    X(GetVersionExA, 4, 430)                                                                       \
    X(EnumDateFormatsA, 12, 198)                                                                   \
    X(EnumTimeFormatsA, 12, 210)                                                                   \
    X(GetNumberFormatA, 24, 357)                                                                   \
    X(OpenEventA, 12, 538)                                                                         \
    X(MoveFileExA, 12, 532)                                                                        \
    X(FindResourceExA, 16, 256)                                                                    \
    X(lstrlenW, 4, 782)                                                                            \
    X(RtlZeroMemory, 8, 593)                                                                       \
    X(QueryPerformanceFrequency, 4, 567)                                                           \
    X(QueryPerformanceCounter, 4, 566)                                                             \
    X(PulseEvent, 4, 559)                                                                          \
    X(GetLogicalDriveStringsA, 8, 346)                                                             \
    X(EnumSystemLocalesA, 8, 208)                                                                  \
    X(LoadModule, 8, 501)                                                                          \
    X(SuspendThread, 4, 683)                                                                       \
    X(DeviceIoControl, 32, 188)                                                                    \
    X(EnumResourceNamesA, 16, 202)                                                                 \
    X(GetProcessAffinityMask, 12, 375)                                                             \
    X(GetProcessVersion, 4, 381)                                                                   \
    X(GetStringTypeExA, 20, 399)                                                                   \
    X(SystemTimeToTzSpecificLocalTime, 12, 685)                                                    \
    X(lstrcpyW, 8, 776)                                                                            \
    X(FatalAppExitA, 8, 235)                                                                       \
    X(ExpandEnvironmentStringsA, 12, 216)                                                          \
    X(GetSystemTimeAsFileTime, 4, 410)                                                             \
    X(WritePrivateProfileStructA, 20, 746)                                                         \
    X(GetPrivateProfileStructA, 20, 372)                                                           \
    X(GetTempPathW, 8, 417)                                                                        \
    X(CopyFileW, 12, 150)                                                                          \
    X(TerminateThread, 8, 687)                                                                     \
    X(GetOverlappedResult, 16, 362)                                                                \
    X(GetHandleInformation, 8, 338)                                                                \
    X(LocalHandle, 4, 508)                                                                         \
    X(SleepEx, 8, 682)                                                                             \
    X(WaitForSingleObjectEx, 12, 726)                                                              \
    X(QueueUserAPC, 12, 568)                                                                       \
    X(GetProcessHeaps, 8, 378)                                                                     \
    X(GetProcessWorkingSetSize, 12, 382)                                                           \
    X(SetProcessWorkingSetSize, 12, 664)                                                           \
    X(FormatMessageW, 28, 266)                                                                     \
    X(GetStringTypeExW, 20, 400)                                                                   \
    X(lstrcmpiW, 8, 773)                                                                           \
    X(LoadLibraryW, 4, 500)                                                                        \
    X(FlushInstructionCache, 12, 261)                                                              \
    X(FreeLibraryAndExitThread, 8, 272)

/*
 * Exports that are code in KERNEL32's own image rather than thunks, since
 * their values come and go in registers (ADR-165), or since they have nothing
 * to ask the kernel (IsBadStringPtrW), or nothing to do here (K32Thk1632Prolog
 * and its pair). They have no syscall bodies, and as they come after every
 * extension their places may move as the extensions grow; nothing holds their
 * IDs.
 */
#define KERNEL32_CODE(X)                                                                           \
    X(SMapLS, 0, 594)                                                                              \
    X(SMapLS_IP_EBP_12, 0, 595)                                                                    \
    X(SUnMapLS, 0, 604)                                                                            \
    X(SUnMapLS_IP_EBP_12, 0, 605)                                                                  \
    X(UnMapSLFixArray, 8, 703)                                                                     \
    X(IsBadStringPtrW, 8, 484)                                                                     \
    X(K32Thk1632Prolog, 0, 493)                                                                    \
    X(K32Thk1632Epilog, 0, 492)

/* The exports with bodies behind the gate, in syscall ID order. */
#define KERNEL32_GATED(X) KERNEL32_HISTORICAL(X) KERNEL32_EXTENSIONS(X)

#define KERNEL32_EXPORTS(X) KERNEL32_GATED(X) KERNEL32_CODE(X)

#define K32_INDEX(name, arg_bytes, ordinal) K32Index##name,

/* Each export's place in the registry, which for a gated one is its syscall ID. */
typedef enum
{
    KERNEL32_EXPORTS(K32_INDEX) K32IndexCount
} k32_index_t;

/* PRABI-1 §14 gives KERNEL32 the IDs from 0x0000 to 0x0FFF. */
#define K32_REGISTRY_ID_LIMIT 0x1000U

/*
 * Windows 95's KERNEL32 numbers 782 functions from 1, and a program may
 * import any of them by its number (ADR-164): this one's export table has a
 * slot for each, empty where it has nothing to give.
 */
#define K32_REGISTRY_ORDINALS 782U

/* Set in an entry's ordinal when Windows 95 exports the function by ordinal only. */
#define K32_ORDINAL_NO_NAME 0x10000U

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
 * A function exported by ordinal only is never found by its name.
 *
 * @param name NUL-terminated undecorated name
 * @param[out] id_out Receives the syscall ID when found
 * @return true when KERNEL32 exports the name
 */
bool k32_registry_find(const char *name, uint32_t *id_out);

/**
 * @brief Find the function Windows 95 numbers @p ordinal
 *
 * @param[out] id_out Receives the syscall ID when found
 * @return true when one of the registered functions has that ordinal
 */
bool k32_registry_find_ordinal(uint32_t ordinal, uint32_t *id_out);

/**
 * @brief Windows 95's ordinal for the function at an ID
 *
 * Meaningless for an unregistered ID, which callers check first.
 */
uint32_t k32_registry_ordinal(uint32_t id);

/**
 * @brief Whether Windows 95 exports the function at an ID by name as well
 */
bool k32_registry_named(uint32_t id);

/**
 * @brief Where in KERNEL32's own code the export at an ID is, or
 *        SYSDLL_IMAGE_THUNKED when it is a thunk into the gate
 */
uint32_t k32_registry_user_entry(uint32_t id);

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
