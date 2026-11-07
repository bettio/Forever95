/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows library, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The same DLL as THUNKLS, but its thunk data's magic is neither a 32-to-16
 * nor a 16-to-32 one, so connecting it fails and so does its attach.
 */

typedef struct
{
    char magic[4];
    unsigned long checksum;
} ThunkData32;

static ThunkData32 thunk_data = {{'X', 'X', '0', '1'}, 0x1E9A};

__declspec(dllimport) int __stdcall ThunkConnect32(void *pThunkData, const char *pszThunkFun16,
                                                   const char *pszDll16, const char *pszDll32,
                                                   void *hInst32, unsigned long dwReason);

int __stdcall DllMain(void *instance, unsigned long reason, void *reserved)
{
    (void) reserved;
    return ThunkConnect32(&thunk_data, "Bad_ThunkData16", "bad16.dll", "thunkbad.dll", instance,
                          reason) != 0;
}

void *__stdcall ThunkData(void)
{
    return &thunk_data;
}
