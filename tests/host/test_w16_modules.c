/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "w16_host.h"
#include "w16_modules.h"

static uint16_t ordinal_of(w16_module_t module, const char *name)
{
    const W16Export *entry = w16_export_named(module, name, (uint32_t) strlen(name));

    return entry != NULL ? entry->ordinal : 0;
}

/*
 * Windows 95's KRNL386.EXE, USER.EXE, GDI.EXE, KEYBOARD.DRV, SHELL.DLL,
 * MMSOUND.DRV, MMSYSTEM.DLL, VER.DLL, WINSOCK.DLL, WIN87EM.DLL, COMMDLG.DLL,
 * TOOLHELP.DLL, DDEML.DLL, LZEXPAND.DLL and SYSTEM.DRV export this many names.
 */
static void test_counts(void)
{
    host_expect_u32("KERNEL", w16_modules[W16ModuleKernel].count, 274);
    host_expect_u32("USER", w16_modules[W16ModuleUser].count, 501);
    host_expect_u32("GDI", w16_modules[W16ModuleGdi].count, 358);
    host_expect_u32("KEYBOARD", w16_modules[W16ModuleKeyboard].count, 27);
    host_expect_u32("SHELL", w16_modules[W16ModuleShell].count, 34);
    host_expect_u32("SOUND", w16_modules[W16ModuleSound].count, 18);
    host_expect_u32("MMSYSTEM", w16_modules[W16ModuleMmsystem].count, 169);
    host_expect_u32("VER", w16_modules[W16ModuleVer].count, 12);
    host_expect_u32("WINSOCK", w16_modules[W16ModuleWinsock].count, 54);
    host_expect_u32("WIN87EM", w16_modules[W16ModuleWin87em].count, 5);
    host_expect_u32("COMMDLG", w16_modules[W16ModuleCommdlg].count, 13);
    host_expect_u32("TOOLHELP", w16_modules[W16ModuleToolhelp].count, 40);
    host_expect_u32("DDEML", w16_modules[W16ModuleDdeml].count, 39);
    host_expect_u32("LZEXPAND", w16_modules[W16ModuleLzexpand].count, 12);
    host_expect_u32("SYSTEM", w16_modules[W16ModuleSystem].count, 13);
}

/* The calls SETUP.EXE's startup makes first, at the ordinals it imports them by. */
static void test_ordinals(void)
{
    host_expect_u32("InitTask", ordinal_of(W16ModuleKernel, "INITTASK"), 91);
    host_expect_u32("WaitEvent", ordinal_of(W16ModuleKernel, "WAITEVENT"), 30);
    host_expect_u32("DOS3Call", ordinal_of(W16ModuleKernel, "DOS3CALL"), 102);
    host_expect_u32("GetVersion", ordinal_of(W16ModuleKernel, "GETVERSION"), 3);
    host_expect_u32("InitApp", ordinal_of(W16ModuleUser, "INITAPP"), 5);
    host_expect_u32("MessageBox", ordinal_of(W16ModuleUser, "MESSAGEBOX"), 1);
    host_expect_u32("LoadIcon", ordinal_of(W16ModuleUser, "LOADICON"), 174);
    host_expect_u32("GetStockObject", ordinal_of(W16ModuleGdi, "GETSTOCKOBJECT"), 87);
    host_expect_u32("OemToAnsi", ordinal_of(W16ModuleKeyboard, "OEMTOANSI"), 6);
    host_expect_u32("ShellAbout", ordinal_of(W16ModuleShell, "SHELLABOUT"), 22);
    host_expect_u32("OpenSound", ordinal_of(W16ModuleSound, "OPENSOUND"), 1);
    host_expect_u32("SetVoiceNote", ordinal_of(W16ModuleSound, "SETVOICENOTE"), 4);
    host_expect_u32("sndPlaySound", ordinal_of(W16ModuleMmsystem, "SNDPLAYSOUND"), 2);
    host_expect_u32("timeGetTime", ordinal_of(W16ModuleMmsystem, "TIMEGETTIME"), 607);
    host_expect_u32("GetFileVersionInfoSize", ordinal_of(W16ModuleVer, "GETFILEVERSIONINFOSIZE"),
                    6);
    host_expect_u32("VerQueryValue", ordinal_of(W16ModuleVer, "VERQUERYVALUE"), 11);
    host_expect_u32("__fpMath", ordinal_of(W16ModuleWin87em, "__FPMATH"), 1);
    host_expect_u32("ChooseFont", ordinal_of(W16ModuleCommdlg, "CHOOSEFONT"), 15);
    host_expect_u32("TaskFindHandle", ordinal_of(W16ModuleToolhelp, "TASKFINDHANDLE"), 65);
    host_expect_u32("DdeInitialize", ordinal_of(W16ModuleDdeml, "DDEINITIALIZE"), 2);
    host_expect_u32("LZCopy", ordinal_of(W16ModuleLzexpand, "LZCOPY"), 1);
    host_expect_u32("InquireSystem", ordinal_of(W16ModuleSystem, "INQUIRESYSTEM"), 1);

    const W16Export *entry = w16_export_at(W16ModuleUser, 174);

    host_expect("USER.174 found", entry != NULL);
    host_expect_string("is LOADICON", entry != NULL ? w16_export_name(W16ModuleUser, entry) : "",
                       "LOADICON");
    host_expect("no ordinal 0", w16_export_at(W16ModuleKernel, 0) == NULL);
    host_expect("USER.999 is none", w16_export_at(W16ModuleUser, 999) == NULL);
    host_expect(
        "the last of KERNEL's found",
        w16_export_at(
            W16ModuleKernel,
            w16_modules[W16ModuleKernel].exports[w16_modules[W16ModuleKernel].count - 1].ordinal) !=
            NULL);
}

/* The loader writes these into the code; a call reaches none of them. */
static void test_constants(void)
{
    const W16Export *winflags = w16_export_at(W16ModuleKernel, 178);
    const W16Export *ahincr = w16_export_at(W16ModuleKernel, 114);
    const W16Export *init_task = w16_export_at(W16ModuleKernel, 91);

    host_expect("__WINFLAGS is KERNEL.178",
                winflags != NULL &&
                    strcmp(w16_export_name(W16ModuleKernel, winflags), "__WINFLAGS") == 0);
    host_expect("a constant", winflags != NULL && (winflags->flags & W16_EXPORT_CONSTANT) != 0);
    host_expect("__AHINCR a constant",
                ahincr != NULL && (ahincr->flags & W16_EXPORT_CONSTANT) != 0);
    host_expect("InitTask is not",
                init_task != NULL && (init_task->flags & W16_EXPORT_CONSTANT) == 0);

    uint32_t constants = 0;

    for (uint32_t module = 0; module < W16ModuleCount; module++) {
        for (uint32_t at = 0; at < w16_modules[module].count; at++) {
            constants += (w16_modules[module].exports[at].flags & W16_EXPORT_CONSTANT) != 0;
        }
    }
    host_expect_u32("KRNL386's thirteen", constants, 13);
}

/* Names and modules match without case, as Windows' GetProcAddress and loader match them. */
static void test_names(void)
{
    w16_module_t module = W16ModuleCount;

    host_expect_u32("inittask", ordinal_of(W16ModuleKernel, "inittask"), 91);
    host_expect_u32("DOS3Call", ordinal_of(W16ModuleKernel, "DOS3Call"), 102);
    host_expect_u32("a prefix is no name", ordinal_of(W16ModuleKernel, "INITTAS"), 0);
    host_expect_u32("nor a longer one", ordinal_of(W16ModuleKernel, "INITTASKX"), 0);
    host_expect("user", w16_module_named("user", 4, &module) && module == W16ModuleUser);
    host_expect("KEYBOARD",
                w16_module_named("KEYBOARD", 8, &module) && module == W16ModuleKeyboard);
    host_expect("PENWIN is none of them", !w16_module_named("PENWIN", 6, &module));
    host_expect("GDI", w16_module_named("GDI", 3, &module) && module == W16ModuleGdi);
    host_expect("shell", w16_module_named("shell", 5, &module) && module == W16ModuleShell);
    /* WinMine imports SOUND, the module MMSOUND.DRV is, never a file of that name. */
    host_expect("SOUND", w16_module_named("SOUND", 5, &module) && module == W16ModuleSound);
    /* FreeCell imports it by this name, its case as Windows 95's SDK spells it. */
    host_expect_u32("ShellAbout by name", ordinal_of(W16ModuleShell, "ShellAbout"), 22);
    host_expect("GDIX is none", !w16_module_named("GDIX", 4, &module));
}

/* Each module's ordinals strictly ascend, so the lookup's halving finds every one. */
static void test_order(void)
{
    bool ascending = true;
    bool all_found = true;

    for (uint32_t module = 0; module < W16ModuleCount; module++) {
        const W16Module *table = &w16_modules[module];

        for (uint32_t at = 0; at < table->count; at++) {
            if (at > 0 && table->exports[at].ordinal <= table->exports[at - 1].ordinal) {
                ascending = false;
            }
            if (w16_export_at((w16_module_t) module, table->exports[at].ordinal) !=
                &table->exports[at]) {
                all_found = false;
            }
        }
    }
    host_expect("ascending", ascending);
    host_expect("each found at its ordinal", all_found);
}

/* Every built entry is a Windows 95 export, at its ordinal and under its name: nothing else can be
 * built. */
static void test_registries(void)
{
    uint32_t lines = 0;

    for (uint32_t module = 0; module < W16ModuleCount; module++) {
        const W16Registry *registry = &w16_registries[module];

        for (uint32_t at = 0; at < registry->count; at++) {
            const W16Built *built = &registry->built[at];
            const W16Export *entry = w16_export_at((w16_module_t) module, built->ordinal);

            host_expect(built->name, entry != NULL &&
                                         strcmp(w16_export_name((w16_module_t) module, entry),
                                                built->name) == 0 &&
                                         (entry->flags & W16_EXPORT_CONSTANT) == 0);
            if (at > 0) {
                host_expect("in ordinal order", built->ordinal > registry->built[at - 1U].ordinal);
            }
            lines++;
        }
    }
    host_expect("some built", lines > 0);
}

void test_w16_modules(void)
{
    test_counts();
    test_ordinals();
    test_constants();
    test_names();
    test_order();
    test_registries();
}
