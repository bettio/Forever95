/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows library, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A DLL with a flat thunk to a 16-bit half: its DllMain connects the thunk
 * first, for every reason, and refuses to attach when ThunkConnect32 says no.
 * Its thunk data begins as the thunk compiler's 32-bit LS01 data does: the
 * magic, a checksum, the target table, LB01, and the offsets of the two stubs
 * ThunkConnect32 writes, with the stubs' room after them.
 */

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

#define INT3_4 0xCC, 0xCC, 0xCC, 0xCC
#define INT3_32 INT3_4, INT3_4, INT3_4, INT3_4, INT3_4, INT3_4, INT3_4, INT3_4

static ThunkData32 thunk_data = {
    {'L', 'S', '0', '1'}, 0x1E9A, 0, {'L', 'B', '0', '1'}, {0, 0, 0}, 0x24, 0x44,
    {INT3_32},            {INT3_32},
};

__declspec(dllimport) int __stdcall ThunkConnect32(void *pThunkData, const char *pszThunkFun16,
                                                   const char *pszDll16, const char *pszDll32,
                                                   void *hInst32, unsigned long dwReason);

int __stdcall DllMain(void *instance, unsigned long reason, void *reserved)
{
    (void) reserved;
    return ThunkConnect32(&thunk_data, "Thunk_ThunkData16", "thunk16.dll", "thunkls.dll",
                          instance, reason) != 0;
}

/* Where the program finds the data, to see what ThunkConnect32 left there. */
void *__stdcall ThunkData(void)
{
    return &thunk_data;
}
