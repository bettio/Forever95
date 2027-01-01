/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: the spelling below is what a PE32 binary compiled against
 * the Windows headers expects to be calling, so it keeps the Windows names
 * and casing (ADR-016). Everything the kernel owns follows the house style.
 */

#ifndef _ABI_H_
#define _ABI_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

/*
 * Win32 entry points take their arguments on the stack and remove them
 * themselves. This is applied per function at the boundary and never enabled
 * globally: -mrtd would silently change every kernel-internal call as well.
 */
#define WINAPI __attribute__((stdcall))

typedef uint32_t DWORD;
typedef uint32_t UINT;
typedef int32_t BOOL;
typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef uint32_t SIZE_T;
typedef int32_t LONG;
typedef uint16_t WCHAR;

#define TRUE 1
#define FALSE 0

/*
 * The error codes kernel32-api-contract.md gives numbers for, as they are
 * needed. ERROR_ACCESS_DENIED is the contract's gap: a write to the stdin
 * handle is a valid handle in the wrong direction, which the contract leaves
 * unclassified and real Win32 calls access denied (ADR-015). ERROR_NOACCESS
 * answers a pointer that is not null but that the program itself could not
 * use, which is Win32's code for an invalid access to memory (ADR-057).
 */
#define ERROR_SUCCESS 0
#define ERROR_INVALID_FUNCTION 1
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_TOO_MANY_OPEN_FILES 4
#define ERROR_ACCESS_DENIED 5
#define ERROR_INVALID_HANDLE 6
#define ERROR_NOT_ENOUGH_MEMORY 8
#define ERROR_BAD_FORMAT 11
#define ERROR_INVALID_DATA 13
#define ERROR_INVALID_DRIVE 15
#define ERROR_CURRENT_DIRECTORY 16
#define ERROR_NOT_SAME_DEVICE 17
#define ERROR_NO_MORE_FILES 18
#define ERROR_NOT_READY 21
#define ERROR_BAD_LENGTH 24
#define ERROR_GEN_FAILURE 31
#define ERROR_SHARING_VIOLATION 32
#define ERROR_BAD_NETPATH 53
#define ERROR_LOCK_VIOLATION 33
#define ERROR_NOT_SUPPORTED 50
#define ERROR_INVALID_PARAMETER 87
#define ERROR_NOT_OWNER 288
#define ERROR_CALL_NOT_IMPLEMENTED 120
#define ERROR_NO_MORE_SEARCH_HANDLES 113
#define ERROR_INSUFFICIENT_BUFFER 122
#define ERROR_INVALID_NAME 123
#define ERROR_MOD_NOT_FOUND 126
#define ERROR_PROC_NOT_FOUND 127
#define ERROR_BAD_PATHNAME 161
#define ERROR_BAD_EXE_FORMAT 193
#define ERROR_ENVVAR_NOT_FOUND 203
#define ERROR_LOCKED 212
#define ERROR_NO_MORE_ITEMS 259
#define ERROR_SIGNAL_REFUSED 156
#define ERROR_MR_MID_NOT_FOUND 317
#define ERROR_INVALID_ADDRESS 487
#define ERROR_IO_INCOMPLETE 996
#define ERROR_IO_PENDING 997
#define ERROR_NOACCESS 998
#define ERROR_INVALID_FLAGS 1004
#define ERROR_BADDB 1009
#define ERROR_FILENAME_EXCED_RANGE 206
#define ERROR_ALREADY_EXISTS 183
#define ERROR_DIRECTORY 267
#define ERROR_DLL_INIT_FAILED 1114
#define ERROR_FILE_INVALID 1006
#define ERROR_MAPPED_ALIGNMENT 1132
#define ERROR_DLL_NOT_FOUND 1157
#define ERROR_INVALID_WINDOW_HANDLE 1400
#define ERROR_INVALID_MENU_HANDLE 1401
#define ERROR_INVALID_INDEX 1413
#define ERROR_INVALID_PRIORITY 1800

/*
 * The selectors are negative numbers passed as a DWORD, which is how a program
 * compiled against the Windows headers spells them.
 */
#define STD_INPUT_HANDLE ((DWORD) (-10))
#define STD_OUTPUT_HANDLE ((DWORD) (-11))
#define STD_ERROR_HANDLE ((DWORD) (-12))

#define INVALID_HANDLE_VALUE ((DWORD) 0xFFFFFFFF)

/* SetFilePointer's failure result, which is also a valid low half on success. */
#define INVALID_SET_FILE_POINTER ((DWORD) 0xFFFFFFFF)

/* GetFileSize's failure result, which is also a valid low half on success. */
#define INVALID_FILE_SIZE ((DWORD) 0xFFFFFFFF)

#define FILE_TYPE_UNKNOWN 0x0000
#define FILE_TYPE_DISK 0x0001
#define FILE_TYPE_CHAR 0x0002
#define FILE_TYPE_PIPE 0x0003

/* What WaitForSingleObject gives, and the timeout that never runs out. */
#define WAIT_OBJECT_0 0x00000000
#define WAIT_IO_COMPLETION 0x000000C0
#define WAIT_TIMEOUT 0x00000102
#define WAIT_FAILED ((DWORD) 0xFFFFFFFF)
#define INFINITE ((DWORD) 0xFFFFFFFF)

/* GetExitCodeThread's answer for a thread that has not ended yet. */
#define STILL_ACTIVE 0x00000103

/*
 * The values SetThreadPriority takes besides -2 to 2, and GetThreadPriority's
 * answer for a handle that names no thread.
 */
#define THREAD_PRIORITY_IDLE (-15)
#define THREAD_PRIORITY_TIME_CRITICAL 15
#define THREAD_PRIORITY_ERROR_RETURN 0x7FFFFFFF

/* The classes SetPriorityClass takes. */
#define NORMAL_PRIORITY_CLASS 0x00000020
#define IDLE_PRIORITY_CLASS 0x00000040
#define HIGH_PRIORITY_CLASS 0x00000080
#define REALTIME_PRIORITY_CLASS 0x00000100

/*
 * The layout the Windows headers give a program, which allocates the object
 * itself. The state lives in an object of the kernel's. As on Windows 95,
 * Initialize writes 4 in DebugInfo and the object's name in OwningThread, and
 * every other field stays 0 (ADR-160).
 */
typedef struct
{
    DWORD DebugInfo;
    LONG LockCount;
    LONG RecursionCount;
    DWORD OwningThread;
    DWORD LockSemaphore;
    DWORD SpinCount;
} CRITICAL_SECTION;

_Static_assert(sizeof(CRITICAL_SECTION) == 24, "CRITICAL_SECTION is 24 bytes");
_Static_assert(offsetof(CRITICAL_SECTION, LockCount) == 4, "LockCount is at offset 4");
_Static_assert(offsetof(CRITICAL_SECTION, RecursionCount) == 8, "RecursionCount is at offset 8");
_Static_assert(offsetof(CRITICAL_SECTION, OwningThread) == 12, "OwningThread is at offset 12");

/*
 * The TLS slots every process has, the count Win32 guarantees, and what
 * TlsAlloc gives when they are all taken.
 */
#define TLS_MINIMUM_AVAILABLE 64
#define TLS_OUT_OF_INDEXES ((DWORD) 0xFFFFFFFF)

/*
 * The layout is the one a program compiled against the Windows headers will
 * write into, so it is asserted field by field rather than trusted to the
 * compiler agreeing with Microsoft by coincidence (kernel-abi.md section 19).
 * The handle members are plain 32-bit values because that is what a handle is
 * here; naming them HANDLE would suggest the kernel has a pointer to something.
 */
typedef struct
{
    DWORD cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    DWORD dwX;
    DWORD dwY;
    DWORD dwXSize;
    DWORD dwYSize;
    DWORD dwXCountChars;
    DWORD dwYCountChars;
    DWORD dwFillAttribute;
    DWORD dwFlags;
    WORD wShowWindow;
    WORD cbReserved2;
    BYTE *lpReserved2;
    DWORD hStdInput;
    DWORD hStdOutput;
    DWORD hStdError;
} STARTUPINFOA;

_Static_assert(sizeof(STARTUPINFOA) == 68, "the Win32 i386 structure is 68 bytes");
_Static_assert(offsetof(STARTUPINFOA, cb) == 0, "cb is first and is the size");
_Static_assert(offsetof(STARTUPINFOA, lpReserved) == 4, "lpReserved follows cb");
_Static_assert(offsetof(STARTUPINFOA, lpDesktop) == 8, "lpDesktop follows lpReserved");
_Static_assert(offsetof(STARTUPINFOA, lpTitle) == 12, "lpTitle follows lpDesktop");
_Static_assert(offsetof(STARTUPINFOA, dwX) == 16, "the placement fields begin at 16");
_Static_assert(offsetof(STARTUPINFOA, dwY) == 20, "dwY follows dwX");
_Static_assert(offsetof(STARTUPINFOA, dwXSize) == 24, "dwXSize follows dwY");
_Static_assert(offsetof(STARTUPINFOA, dwYSize) == 28, "dwYSize follows dwXSize");
_Static_assert(offsetof(STARTUPINFOA, dwXCountChars) == 32, "dwXCountChars follows dwYSize");
_Static_assert(offsetof(STARTUPINFOA, dwYCountChars) == 36, "dwYCountChars follows dwXCountChars");
_Static_assert(offsetof(STARTUPINFOA, dwFillAttribute) == 40, "dwFillAttribute follows the counts");
_Static_assert(offsetof(STARTUPINFOA, dwFlags) == 44, "dwFlags follows dwFillAttribute");
_Static_assert(offsetof(STARTUPINFOA, wShowWindow) == 48, "the two words share one dword");
_Static_assert(offsetof(STARTUPINFOA, cbReserved2) == 50, "cbReserved2 follows wShowWindow");
_Static_assert(offsetof(STARTUPINFOA, lpReserved2) == 52, "lpReserved2 is realigned to 52");
_Static_assert(offsetof(STARTUPINFOA, hStdInput) == 56, "the three handles end the structure");
_Static_assert(offsetof(STARTUPINFOA, hStdOutput) == 60, "hStdOutput follows hStdInput");
_Static_assert(offsetof(STARTUPINFOA, hStdError) == 64, "hStdError is last");

/*
 * The console's structures (wincon.h). A COORD travels by value as one DWORD,
 * X in the low half and Y in the high half, each signed.
 */
typedef struct
{
    int16_t X;
    int16_t Y;
} COORD;

typedef struct
{
    int16_t Left;
    int16_t Top;
    int16_t Right;
    int16_t Bottom;
} SMALL_RECT;

/* The character sits in the low byte of a 16-bit union with the wide one. */
typedef struct
{
    WORD Char;
    WORD Attributes;
} CHAR_INFO;

typedef struct
{
    COORD dwSize;
    COORD dwCursorPosition;
    WORD wAttributes;
    SMALL_RECT srWindow;
    COORD dwMaximumWindowSize;
} CONSOLE_SCREEN_BUFFER_INFO;

typedef struct
{
    DWORD dwSize;
    BOOL bVisible;
} CONSOLE_CURSOR_INFO;

_Static_assert(sizeof(COORD) == 4, "a COORD is two shorts");
_Static_assert(sizeof(SMALL_RECT) == 8, "a SMALL_RECT is four shorts");
_Static_assert(sizeof(CHAR_INFO) == 4, "a CHAR_INFO is two words");
_Static_assert(sizeof(CONSOLE_SCREEN_BUFFER_INFO) == 22, "the structure is 22 bytes");
_Static_assert(offsetof(CONSOLE_SCREEN_BUFFER_INFO, wAttributes) == 8, "after two COORDs");
_Static_assert(offsetof(CONSOLE_SCREEN_BUFFER_INFO, srWindow) == 10, "the window follows unpadded");
_Static_assert(offsetof(CONSOLE_SCREEN_BUFFER_INFO, dwMaximumWindowSize) == 18,
               "the maximum window is last");
_Static_assert(sizeof(CONSOLE_CURSOR_INFO) == 8, "a size and a flag");

/* CreateProcessA's creation flags about a child's console. */
#define DETACHED_PROCESS 0x00000008
#define CREATE_NEW_CONSOLE 0x00000010

/* What makes the three handle members meaningful to a program. */
#define STARTF_USESTDHANDLES 0x00000100

/* What makes wShowWindow meaningful. */
#define STARTF_USESHOWWINDOW 0x00000001

/* What a program says of a handle it makes: here, only whether a child inherits it. */
typedef struct
{
    DWORD nLength;
    void *lpSecurityDescriptor;
    BOOL bInheritHandle;
} SECURITY_ATTRIBUTES;

_Static_assert(sizeof(SECURITY_ATTRIBUTES) == 12, "the Win32 i386 structure is 12 bytes");

/* CreateProcessA's and CreateThread's flag for a thread held until ResumeThread. */
#define CREATE_SUSPENDED 0x00000004U

/* What CreateProcessA hands back: the two handles, then the two ids. */
typedef struct
{
    DWORD hProcess;
    DWORD hThread;
    DWORD dwProcessId;
    DWORD dwThreadId;
} PROCESS_INFORMATION;

_Static_assert(sizeof(PROCESS_INFORMATION) == 16, "the Win32 i386 structure is 16 bytes");

/*
 * Naturally aligned, not packed: the two default-character bytes and the twelve
 * lead bytes are byte arrays, so the structure is 20 bytes with MaxCharSize
 * first. A packed declaration would be the same size here and wrong for the
 * wrong reason.
 */
typedef struct
{
    UINT MaxCharSize;
    BYTE DefaultChar[2];
    BYTE LeadByte[12];
} CPINFO;

_Static_assert(sizeof(CPINFO) == 20, "the Win32 i386 structure is 20 bytes");
_Static_assert(offsetof(CPINFO, MaxCharSize) == 0, "MaxCharSize is first");
_Static_assert(offsetof(CPINFO, DefaultChar) == 4, "DefaultChar follows MaxCharSize");
_Static_assert(offsetof(CPINFO, LeadByte) == 6, "LeadByte follows the two default bytes");

#define CP_ACP 0
#define CP_OEMCP 1

/*
 * The WideCharToMultiByte flags a Windows 95 program can pass. All four are
 * about composed characters, and nothing here decomposes (ADR-041).
 */
#define WC_DISCARDNS 0x00000010
#define WC_SEPCHARS 0x00000020
#define WC_DEFAULTCHAR 0x00000040
#define WC_COMPOSITECHECK 0x00000200

/*
 * The MultiByteToWideChar flags. Neither page has composed forms or glyph
 * variants to choose between, so they change nothing (Q17HEAP).
 */
#define MB_PRECOMPOSED 0x00000001
#define MB_COMPOSITE 0x00000002
#define MB_USEGLYPHCHARS 0x00000004
#define MB_ERR_INVALID_CHARS 0x00000008

/* CompareStringA's flags and answers. */
#define NORM_IGNORECASE 0x00000001
#define NORM_IGNORENONSPACE 0x00000002
#define NORM_IGNORESYMBOLS 0x00000004
#define SORT_STRINGSORT 0x00001000
#define NORM_IGNOREKANATYPE 0x00010000
#define NORM_IGNOREWIDTH 0x00020000
#define CSTR_LESS_THAN 1
#define CSTR_EQUAL 2
#define CSTR_GREATER_THAN 3
#define LOCALE_USER_DEFAULT 0x00000400

#define MEM_COMMIT 0x00001000
#define MEM_RESERVE 0x00002000
#define MEM_DECOMMIT 0x00004000
#define MEM_RELEASE 0x00008000
#define MEM_FREE 0x00010000
#define MEM_PRIVATE 0x00020000
#define MEM_IMAGE 0x01000000

/*
 * The heap flags. HEAP_NO_SERIALIZE changes nothing: a KERNEL32 body is never
 * interrupted by another thread (ADR-099).
 */
#define HEAP_NO_SERIALIZE 0x00000001
#define HEAP_GENERATE_EXCEPTIONS 0x00000004
#define HEAP_ZERO_MEMORY 0x00000008
#define HEAP_REALLOC_IN_PLACE_ONLY 0x00000010

/*
 * What GetSystemInfo fills in. dwOemId is the first two fields read as one,
 * which is how a Windows 95 program sees it.
 */
typedef struct
{
    WORD wProcessorArchitecture;
    WORD wReserved;
    DWORD dwPageSize;
    void *lpMinimumApplicationAddress;
    void *lpMaximumApplicationAddress;
    DWORD dwActiveProcessorMask;
    DWORD dwNumberOfProcessors;
    DWORD dwProcessorType;
    DWORD dwAllocationGranularity;
    WORD wProcessorLevel;
    WORD wProcessorRevision;
} SYSTEM_INFO;

_Static_assert(sizeof(SYSTEM_INFO) == 36, "the Win32 i386 structure is 36 bytes");
_Static_assert(offsetof(SYSTEM_INFO, dwPageSize) == 4, "the page size follows the OEM id");
_Static_assert(offsetof(SYSTEM_INFO, dwAllocationGranularity) == 28,
               "the granularity follows the processor type");

#define PROCESSOR_ARCHITECTURE_INTEL 0
#define PROCESSOR_INTEL_386 386

/* What GlobalMemoryStatus fills in. */
typedef struct
{
    DWORD dwLength;
    DWORD dwMemoryLoad;
    SIZE_T dwTotalPhys;
    SIZE_T dwAvailPhys;
    SIZE_T dwTotalPageFile;
    SIZE_T dwAvailPageFile;
    SIZE_T dwTotalVirtual;
    SIZE_T dwAvailVirtual;
} MEMORYSTATUS;

_Static_assert(sizeof(MEMORYSTATUS) == 32, "the Win32 i386 structure is 32 bytes");
_Static_assert(offsetof(MEMORYSTATUS, dwAvailVirtual) == 28, "the virtual pair is last");

/* What VirtualQuery fills in, for the page asked about and the run like it. */
typedef struct
{
    void *BaseAddress;
    void *AllocationBase;
    DWORD AllocationProtect;
    SIZE_T RegionSize;
    DWORD State;
    DWORD Protect;
    DWORD Type;
} MEMORY_BASIC_INFORMATION;

_Static_assert(sizeof(MEMORY_BASIC_INFORMATION) == 28, "the Win32 i386 structure is 28 bytes");
_Static_assert(offsetof(MEMORY_BASIC_INFORMATION, RegionSize) == 12, "the size follows the base");
_Static_assert(offsetof(MEMORY_BASIC_INFORMATION, Type) == 24, "the type is last");

/*
 * Only ExceptionCode is ever read, but the layout is the one a program builds
 * on its own stack, so it is declared and asserted whole rather than as the one
 * field that happens to be needed.
 */
#define EXCEPTION_MAXIMUM_PARAMETERS 15

typedef struct EXCEPTION_RECORD
{
    DWORD ExceptionCode;
    DWORD ExceptionFlags;
    struct EXCEPTION_RECORD *ExceptionRecord;
    void *ExceptionAddress;
    DWORD NumberParameters;
    DWORD ExceptionInformation[EXCEPTION_MAXIMUM_PARAMETERS];
} EXCEPTION_RECORD;

_Static_assert(sizeof(EXCEPTION_RECORD) == 80, "the Win32 i386 structure is 80 bytes");
_Static_assert(offsetof(EXCEPTION_RECORD, ExceptionCode) == 0, "the code is first");
_Static_assert(offsetof(EXCEPTION_RECORD, ExceptionAddress) == 12, "the address follows the chain");
_Static_assert(offsetof(EXCEPTION_RECORD, ExceptionInformation) == 20,
               "the parameters follow their count");

typedef struct
{
    EXCEPTION_RECORD *ExceptionRecord;
    void *ContextRecord;
} EXCEPTION_POINTERS;

_Static_assert(sizeof(EXCEPTION_POINTERS) == 8, "two pointers");

#define EXCEPTION_EXECUTE_HANDLER 1

/* The x87 state FNSAVE writes, and the one word Windows keeps after it. */
typedef struct
{
    DWORD ControlWord;
    DWORD StatusWord;
    DWORD TagWord;
    DWORD ErrorOffset;
    DWORD ErrorSelector;
    DWORD DataOffset;
    DWORD DataSelector;
    BYTE RegisterArea[80];
    DWORD Cr0NpxState;
} FLOATING_SAVE_AREA;

_Static_assert(sizeof(FLOATING_SAVE_AREA) == 112, "FNSAVE's 108 bytes and Cr0NpxState");

/* Win32's i386 CONTEXT, the 0xCC bytes Windows 95's headers declare. */
typedef struct
{
    DWORD ContextFlags;
    DWORD Dr0;
    DWORD Dr1;
    DWORD Dr2;
    DWORD Dr3;
    DWORD Dr6;
    DWORD Dr7;
    FLOATING_SAVE_AREA FloatSave;
    DWORD SegGs;
    DWORD SegFs;
    DWORD SegEs;
    DWORD SegDs;
    DWORD Edi;
    DWORD Esi;
    DWORD Ebx;
    DWORD Edx;
    DWORD Ecx;
    DWORD Eax;
    DWORD Ebp;
    DWORD Eip;
    DWORD SegCs;
    DWORD EFlags;
    DWORD Esp;
    DWORD SegSs;
} CONTEXT;

_Static_assert(sizeof(CONTEXT) == 0xCC, "the Win32 i386 structure is 0xCC bytes");
_Static_assert(offsetof(CONTEXT, FloatSave) == 0x1C, "the x87 state follows the debug registers");
_Static_assert(offsetof(CONTEXT, SegGs) == 0x8C, "the segments follow the x87 state");
_Static_assert(offsetof(CONTEXT, Eip) == 0xB8, "the control registers follow the integer ones");
_Static_assert(offsetof(CONTEXT, SegSs) == 0xC8, "SS is last");

#define CONTEXT_i386 0x00010000U
#define CONTEXT_FLOATING_POINT (CONTEXT_i386 | 0x08U)

/* The code an int 3 raises, which DebugBreak is on Windows 95. */
#define EXCEPTION_BREAKPOINT 0x80000003U

/* What Windows 95 raises for a critical section it cannot use (ADR-160). */
#define EXCEPTION_ACCESS_VIOLATION 0xC0000005U

/* The x87's errors, one each. */
#define EXCEPTION_FLT_DIVIDE_BY_ZERO 0xC000008EU
#define EXCEPTION_FLT_INEXACT_RESULT 0xC000008FU
#define EXCEPTION_FLT_INVALID_OPERATION 0xC0000090U
#define EXCEPTION_FLT_OVERFLOW 0xC0000091U
#define EXCEPTION_FLT_UNDERFLOW 0xC0000093U

/* A date and time as GetLocalTime and the date and time formats take them. */
typedef struct
{
    WORD wYear;
    WORD wMonth;
    WORD wDayOfWeek;
    WORD wDay;
    WORD wHour;
    WORD wMinute;
    WORD wSecond;
    WORD wMilliseconds;
} SYSTEMTIME;

_Static_assert(sizeof(SYSTEMTIME) == 16, "the Win32 structure is eight WORDs");
_Static_assert(offsetof(SYSTEMTIME, wDay) == 6, "the weekday comes before the day");

typedef struct
{
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME;

_Static_assert(sizeof(FILETIME) == 8, "the Win32 structure is two DWORDs");

/* What FindFirstFileA and FindNextFileA fill in. */
typedef struct
{
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD dwReserved0;
    DWORD dwReserved1;
    char cFileName[260];
    char cAlternateFileName[14];
} WIN32_FIND_DATAA;

_Static_assert(sizeof(WIN32_FIND_DATAA) == 320, "the Win32 structure is 320 bytes");

/* What GetFileInformationByHandle fills in. */
typedef struct
{
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD dwVolumeSerialNumber;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD nNumberOfLinks;
    DWORD nFileIndexHigh;
    DWORD nFileIndexLow;
} BY_HANDLE_FILE_INFORMATION;

_Static_assert(sizeof(BY_HANDLE_FILE_INFORMATION) == 52, "the Win32 structure is 52 bytes");

typedef struct
{
    LONG Bias;
    WORD StandardName[32];
    SYSTEMTIME StandardDate;
    LONG StandardBias;
    WORD DaylightName[32];
    SYSTEMTIME DaylightDate;
    LONG DaylightBias;
} TIME_ZONE_INFORMATION;

_Static_assert(sizeof(TIME_ZONE_INFORMATION) == 172, "the Win32 structure is 172 bytes");

#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFU

#define FILE_ATTRIBUTE_HIDDEN 0x00000002U
#define FILE_ATTRIBUTE_DIRECTORY 0x00000010U
/* What a search finds a device with (Q69NAME dvn). */
#define FILE_ATTRIBUTE_DEVICE 0x00000040U

#define TIME_ZONE_ID_INVALID 0xFFFFFFFFU
#define TIME_ZONE_ID_STANDARD 1

/*
 * Every protection a Win32 program can name. The page tables enforce what an
 * 80386 can: no access, read-only and read-write, with no execute bit, so the
 * execute variants take the nearest of those. Copy-on-write and the two
 * modifiers are refused (ADR-055).
 */
#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04
#define PAGE_WRITECOPY 0x08
#define PAGE_EXECUTE 0x10
#define PAGE_EXECUTE_READ 0x20
#define PAGE_EXECUTE_READWRITE 0x40
#define PAGE_EXECUTE_WRITECOPY 0x80
#define PAGE_GUARD 0x100
#define PAGE_NOCACHE 0x200

#ifdef __cplusplus
}
#endif

#endif /* _ABI_H_ */
