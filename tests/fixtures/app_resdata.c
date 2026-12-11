/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The resource data program: Q53GAME's four resources, numbered, named, of a
 * type of their own and of a numbered type, found, loaded, locked, sized and
 * freed, then ones that are not there, a NULL module, and NULL handles, held
 * to Windows 95's answers, and a resource in several languages, of which the
 * one Windows 95's order takes is found, by FindResourceA and by
 * FindResourceExA with a language asked for. It reports what it found in its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall FindResourceA(void *hModule, const char *lpName,
                                                    const char *lpType);
__declspec(dllimport) void *__stdcall FindResourceExA(void *hModule, const char *lpType,
                                                      const char *lpName,
                                                      unsigned short wLanguage);
__declspec(dllimport) void *__stdcall LoadResource(void *hModule, void *hResInfo);
__declspec(dllimport) void *__stdcall LockResource(void *hResData);
__declspec(dllimport) unsigned long __stdcall SizeofResource(void *hModule, void *hResInfo);
__declspec(dllimport) int __stdcall FreeResource(void *hResData);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define RT_RCDATA ((const char *) 10)
#define KEPT 0xF00DUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int same(const char *a, const char *b)
{
    int i;

    for (i = 0; i < 8; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }

    return 1;
}

/* Q53GAME res and resd, one resource. */
static int found_right(void *module, const char *name, const char *type, const char *bytes)
{
    unsigned char *base = (unsigned char *) module;
    void *found;
    void *loaded;
    void *again;
    const char *data;
    unsigned long size;
    int freed;
    int right;

    SetLastError(KEPT);
    CALL(found = FindResourceA(module, name, type));
    right = found != 0 && (unsigned char *) found > base && GetLastError() == KEPT;
    if (!right) {
        return 0;
    }
    CALL(loaded = LoadResource(module, found));
    CALL(again = LoadResource(module, found));
    CALL(data = LockResource(loaded));
    CALL(size = SizeofResource(module, found));
    right = loaded == again && (const void *) data == loaded && size == 8 && same(data, bytes) &&
            (const unsigned char *) data > base;
    CALL(freed = FreeResource(loaded));
    right = right && freed == 0;
    CALL(found = FindResourceA(module, name, type));

    return right && LockResource(LoadResource(module, found)) == data;
}

/* FindResourceExA in one language: the resource's data, and the last error kept. */
static int found_ex_right(void *module, unsigned long id, unsigned short language,
                          const char *bytes)
{
    void *found;

    SetLastError(KEPT);
    CALL(found = FindResourceExA(module, RT_RCDATA, (const char *) id, language));

    return found != 0 && GetLastError() == KEPT &&
           same(LockResource(LoadResource(module, found)), bytes);
}

/* A language it lacks finds nothing, and the last error is still kept. */
static int missing_ex_right(void *module, unsigned long id, unsigned short language)
{
    void *found;

    SetLastError(KEPT);
    CALL(found = FindResourceExA(module, RT_RCDATA, (const char *) id, language));

    return found == 0 && GetLastError() == KEPT;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *module;

    CALL(module = GetModuleHandleA(0));
    if (found_right(module, (const char *) 300, RT_RCDATA, "W95T-300") &&
        found_right(module, "Q53NAMED", RT_RCDATA, "W95T-NAM") &&
        found_right(module, "q53named", "#10", "W95T-NAM") &&
        found_right(module, "#7", "GAMEDAT", "W95T-GAM") &&
        found_right(module, "#301", "#400", "W95T-400")) {
        checks |= APP_RESDATA_FOUND;
    }

    /* A resource in several languages: the one Windows 95's order takes. */
    if (found_right(module, (const char *) 320, RT_RCDATA, "LANG-409") &&
        found_right(module, (const char *) 321, RT_RCDATA, "LANG-800") &&
        found_right(module, (const char *) 322, RT_RCDATA, "LANG-40C")) {
        checks |= APP_RESDATA_LANGUAGES;
    }

    /*
     * FindResourceExA: the language asked for first, its primary language,
     * then FindResourceA's list; only a neutral primary language falls back to
     * the first one the resource has, so German finds nothing in French and
     * British (PROVISIONAL).
     */
    if (found_ex_right(module, 320, 0x401, "LANG-401") &&
        found_ex_right(module, 320, 0x409, "LANG-409") &&
        found_ex_right(module, 320, 0x407, "LANG-409") &&
        found_ex_right(module, 321, 0x401, "LANG-401") &&
        found_ex_right(module, 321, 0, "LANG-800") &&
        found_ex_right(module, 322, 0x809, "LANG-809") &&
        found_ex_right(module, 322, 0x400, "LANG-40C") && missing_ex_right(module, 322, 0x407) &&
        missing_ex_right(module, 322, 0x00C)) {
        checks |= APP_RESDATA_EX_LANGUAGES;
    }

    /* Q53GAME missing and null_mod. */
    {
        void *name;
        void *type;
        void *number;
        void *own;

        SetLastError(KEPT);
        CALL(name = FindResourceA(module, "NOPE", RT_RCDATA));
        CALL(type = FindResourceA(module, "Q53NAMED", "NOTYPE"));
        CALL(number = FindResourceA(module, (const char *) 999, RT_RCDATA));
        CALL(own = FindResourceA(0, "Q53NAMED", RT_RCDATA));
        if (name == 0 && type == 0 && number == 0 && own != 0 && GetLastError() == KEPT) {
            checks |= APP_RESDATA_MISSING;
        }
    }

    /* Q53GAME load_null: LoadResource of no HRSRC is not NULL, locking NULL is NULL. */
    {
        void *loaded;
        void *locked;

        SetLastError(KEPT);
        CALL(loaded = LoadResource(module, 0));
        CALL(locked = LockResource(0));
        if (loaded != 0 && locked == 0 && GetLastError() == KEPT) {
            checks |= APP_RESDATA_NULLS;
        }
    }

    if (stack_balanced) {
        checks |= APP_RESDATA_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
