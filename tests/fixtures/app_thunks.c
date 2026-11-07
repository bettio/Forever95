/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * KERNEL32's flat-thunk connection with no Win16 behind it (ADR-165): a DLL
 * whose DllMain connects a 32-to-16 thunk first still attaches, as on a
 * Windows 95 where its 16-bit half loaded, with its two stubs written to lead
 * to QT_Thunk and FT_Prolog; one whose thunk data is not a thunk's does not
 * attach. Detaching, and the reasons with nothing to connect, answer TRUE.
 * MapSLFix finds no 16-bit selector to map. It reports what it found in its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

#define STUB_SIZE 0x20

typedef struct
{
    char magic[4];
    unsigned long checksum;
    unsigned long target_table;
    char lb01[4];
    unsigned long reserved[3];
    unsigned long qt_stub;
    unsigned long ft_stub;
    unsigned char qt_area[STUB_SIZE];
    unsigned char ft_area[STUB_SIZE];
} ThunkData32;

__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) int __stdcall FreeLibrary(void *hLibModule);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) int __stdcall ThunkConnect32(void *pThunkData, const char *pszThunkFun16,
                                                   const char *pszDll16, const char *pszDll32,
                                                   void *hInst32, unsigned long dwReason);
__declspec(dllimport) void *__stdcall MapSLFix(unsigned long sptr);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);

typedef ThunkData32 *(__stdcall *ThunkDataProc)(void);

#define DLL_PROCESS_DETACH 0
#define DLL_PROCESS_ATTACH 1
#define DLL_THREAD_ATTACH 2
#define DLL_THREAD_DETACH 3
#define ERROR_DLL_INIT_FAILED 1114

static ThunkData32 sl_data = {{'S', 'L', '0', '1'}, 0x1E9A, 0, {'L', 'B', '0', '1'}, {0, 0, 0},
                              0x24, 0x44};
static ThunkData32 bad_data = {{'L', 'S', '0', '2'}, 0x1E9A, 0, {'L', 'B', '0', '1'}, {0, 0, 0},
                               0x24, 0x44};

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int connect(void *data, unsigned long reason)
{
    int answer;

    CALL(answer = ThunkConnect32(data, "Thunk_ThunkData16", "thunk16.dll", "app.exe", 0, reason));

    return answer;
}

static unsigned long stub_target(const unsigned char *stub, unsigned int at)
{
    unsigned long target = 0;
    unsigned int byte;

    for (byte = 0; byte < 4; byte++) {
        target |= (unsigned long) stub[at + byte] << (8 * byte);
    }
    return target;
}

static int rest_untouched(const unsigned char *stub, unsigned int from)
{
    unsigned int at;

    for (at = from; at < STUB_SIZE; at++) {
        if (stub[at] != 0xCC) {
            return 0;
        }
    }
    return 1;
}

/*
 * mov eax, QT_Thunk; jmp eax, and push FT_Prolog; ret, the rest of each room
 * left as it was, and no 16-bit target table.
 */
static int stubs_written(void *library)
{
    void *kernel32 = GetModuleHandleA("KERNEL32");
    unsigned long qt_thunk = (unsigned long) GetProcAddress(kernel32, "QT_Thunk");
    unsigned long ft_prolog = (unsigned long) GetProcAddress(kernel32, "FT_Prolog");
    ThunkDataProc find = (ThunkDataProc) GetProcAddress(library, "ThunkData");
    const ThunkData32 *data = find != 0 ? find() : 0;

    return data != 0 && qt_thunk != 0 && ft_prolog != 0 && data->target_table == 0 &&
           data->qt_area[0] == 0xB8 && stub_target(data->qt_area, 1) == qt_thunk &&
           data->qt_area[5] == 0xFF && data->qt_area[6] == 0xE0 && rest_untouched(data->qt_area, 7) &&
           data->ft_area[0] == 0x68 && stub_target(data->ft_area, 1) == ft_prolog &&
           data->ft_area[5] == 0xC3 && rest_untouched(data->ft_area, 6);
}

/* A DLL that connects its thunk in DllMain loads, and frees; one that cannot does not. */
static unsigned long check_dlls(void)
{
    unsigned long checks = 0;
    void *good;
    void *bad;
    unsigned long bad_error;
    int freed = 0;

    CALL(good = LoadLibraryA("THUNKLS.DLL"));
    if (good != 0 && stubs_written(good)) {
        checks |= APP_THUNKS_STUBS;
    }
    if (good != 0) {
        CALL(freed = FreeLibrary(good));
    }
    if (good != 0 && freed) {
        checks |= APP_THUNKS_ATTACH;
    }

    SetLastError(0);
    CALL(bad = LoadLibraryA("THUNKBAD.DLL"));
    bad_error = GetLastError();
    if (bad == 0 && bad_error == ERROR_DLL_INIT_FAILED) {
        checks |= APP_THUNKS_REFUSED;
    }

    return checks;
}

/*
 * Attaching reads the magic: a 16-to-32 thunk connects too, any other magic
 * and an unreadable structure do not. The other reasons read nothing.
 */
static unsigned long check_reasons(void)
{
    void *nowhere = (void *) 0x00001000UL;

    return connect(&sl_data, DLL_PROCESS_ATTACH) == 1 &&
                   connect(&bad_data, DLL_PROCESS_ATTACH) == 0 &&
                   connect(nowhere, DLL_PROCESS_ATTACH) == 0 &&
                   connect(nowhere, DLL_PROCESS_DETACH) == 1 &&
                   connect(nowhere, DLL_THREAD_ATTACH) == 1 &&
                   connect(nowhere, DLL_THREAD_DETACH) == 1
               ? APP_THUNKS_REASONS
               : 0;
}

/* A 16:16 pointer with selector 0 is its own offset; every other selector names nothing here. */
static unsigned long check_map_fix(void)
{
    void *zero;
    void *offset;
    void *ldt;
    void *top;

    CALL(zero = MapSLFix(0));
    CALL(offset = MapSLFix(0x0000FFFFUL));
    CALL(ldt = MapSLFix(0x00071234UL));
    CALL(top = MapSLFix(0xFFFF0000UL));

    return zero == 0 && offset == (void *) 0x0000FFFFUL && ldt == 0 && top == 0
               ? APP_THUNKS_MAP_FIX
               : 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    checks |= check_dlls();
    checks |= check_reasons();
    checks |= check_map_fix();
    if (stack_balanced) {
        checks |= APP_THUNKS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
