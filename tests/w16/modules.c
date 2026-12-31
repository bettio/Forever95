/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * TOOLHELP's modules and global blocks: the program's own module by its
 * handle, its instance and its name, the walk over all of them, and what a
 * block, a code segment, the data segment and a resource say of themselves.
 */
#include "kit.h"
#include <toolhelp.h>

const char w16_name[] = "W16MODUL";

static MODULEENTRY module;
static GLOBALENTRY entry;

static void show_module(const char *tag, HMODULE answer, HMODULE own)
{
    char path[MAX_PATH + 1];

    path[0] = '\0';
    GetModuleFileName((HINSTANCE) answer, path, sizeof(path));
    w16_line(tag);
    w16_dec("found", answer != 0);
    w16_dec("own", answer == own && module.hModule == own);
    w16_text("name", answer != 0 ? module.szModule : "-");
    w16_dec("used", answer != 0 && module.wcUsage != 0);
    w16_dec("path", answer != 0 && lstrcmpi(module.szExePath, path) == 0);
    w16_flush();
}

static void show_block(const char *tag, BOOL answer, HGLOBAL block, HMODULE own)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];

    w16_line(tag);
    w16_dec("found", answer);
    w16_dec("block", entry.hBlock == block);
    if (entry.wType == GT_UNKNOWN) {
        w16_dec("size", entry.dwBlockSize);
    }
    w16_dec("whole", entry.dwBlockSize == GlobalSize(block));
    w16_dec("base", entry.dwAddress == GetSelectorBase((UINT) block | 1));
    w16_dec("locks", entry.wcLock);
    w16_dec("pages", entry.wcPageLock);
    w16_hex("flags", entry.wFlags, 4);
    w16_dec("local", entry.wHeapPresent);
    w16_text("owner", entry.hOwner == own                                   ? "module"
                      : entry.hOwner == (HGLOBAL) instance                  ? "instance"
                      : entry.hOwner == (HGLOBAL) GetCurrentPDB()           ? "psp"
                      : entry.hOwner == (HGLOBAL) GetCurrentTask()          ? "task"
                                                                            : "other");
    w16_dec("type", entry.wType);
    w16_dec("data", entry.wData);
    w16_flush();
}

static void start(void)
{
    BYTE FAR *at = (BYTE FAR *) &entry;
    int i;

    for (i = 0; i < sizeof(entry); i++) {
        at[i] = 0xEE;
    }
    entry.dwSize = sizeof(entry);
}

static WORD own_cs(void);
#pragma aux own_cs = "mov ax, cs" value[ax];

static void modules(HMODULE own)
{
    BOOL more;
    int count = 0;
    BOOL user = FALSE;
    BOOL self = FALSE;

    module.dwSize = sizeof(module);
    show_module("handle", ModuleFindHandle(&module, own), own);
    show_module("instance", ModuleFindHandle(&module, (HMODULE) w16_init[5]), own);
    show_module("name", ModuleFindName(&module, w16_name), own);
    show_module("lower", ModuleFindName(&module, "w16modul"), own);
    show_module("user", ModuleFindName(&module, "USER"), own);
    show_module("nobody", ModuleFindName(&module, "NOBODY"), own);
    show_module("longer", ModuleFindName(&module, "USERS"), own);
    show_module("shorter", ModuleFindName(&module, "USE"), own);
    show_module("zero", ModuleFindHandle(&module, 0), own);
    show_module("wrong", ModuleFindHandle(&module, (HMODULE) 0x1234), own);
    module.dwSize = 10;
    show_module("small", ModuleFindHandle(&module, own), own);
    module.dwSize = sizeof(module);
    for (more = ModuleFirst(&module); more && count < 500; more = ModuleNext(&module)) {
        if (count == 0) {
            w16_line("first");
            w16_text("name", module.szModule);
            w16_flush();
        }
        user = user || lstrcmp(module.szModule, "USER") == 0;
        self = self || module.hModule == own;
        count++;
    }
    w16_line("walk");
    w16_dec("several", count > 4);
    w16_dec("ends", count < 500);
    w16_dec("user", user);
    w16_dec("self", self);
    w16_flush();
}

static void blocks(HMODULE own)
{
    HGLOBAL made = GlobalAlloc(GMEM_MOVEABLE, 1000);
    HGLOBAL fixed = GlobalAlloc(GMEM_FIXED, 100);
    HGLOBAL shared = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 64);
    HGLOBAL large = GlobalAlloc(GMEM_MOVEABLE, 100000L);
    LPSTR at;
    BOOL more;
    int count = 0;
    BOOL seen = FALSE;
    GLOBALINFO info;

    start();
    show_block("moveable", GlobalEntryHandle(&entry, made), made, own);
    at = GlobalLock(made);
    start();
    show_block("locked", GlobalEntryHandle(&entry, made), made, own);
    start();
    show_block("selector", GlobalEntryHandle(&entry, (HGLOBAL) HIWORD((DWORD) at)), made, own);
    GlobalUnlock(made);
    GlobalFix(made);
    start();
    show_block("fixed", GlobalEntryHandle(&entry, made), made, own);
    GlobalUnfix(made);
    start();
    show_block("gmemfixed", GlobalEntryHandle(&entry, fixed), fixed, own);
    start();
    show_block("shared", GlobalEntryHandle(&entry, shared), shared, own);
    start();
    show_block("large", GlobalEntryHandle(&entry, large), large, own);
    start();
    show_block("code", GlobalEntryHandle(&entry, (HGLOBAL) (own_cs() & ~1)),
               (HGLOBAL) (own_cs() & ~1), own);
    start();
    show_block("codesel", GlobalEntryHandle(&entry, (HGLOBAL) own_cs()),
               (HGLOBAL) (own_cs() & ~1), own);
    start();
    show_block("dgroup", GlobalEntryHandle(&entry, (HGLOBAL) (w16_ds() & ~1)),
               (HGLOBAL) (w16_ds() & ~1), own);
    start();
    more = GlobalEntryModule(&entry, own, 1);
    show_block("segment1", more, more ? (HGLOBAL) (w16_ds() & ~1) : 0, own);
    start();
    more = GlobalEntryModule(&entry, own, 2);
    show_block("segment2", more, more ? (HGLOBAL) (own_cs() & ~1) : 0, own);
    start();
    w16_line("segment9");
    w16_dec("found", GlobalEntryModule(&entry, own, 9));
    w16_flush();
    start();
    w16_line("nothing");
    w16_dec("zero", GlobalEntryHandle(&entry, 0));
    w16_dec("wrong", GlobalEntryHandle(&entry, (HGLOBAL) 0x1234));
    GlobalFree(fixed);
    w16_dec("freed", GlobalEntryHandle(&entry, fixed));
    entry.dwSize = 10;
    w16_dec("small", GlobalEntryHandle(&entry, made));
    w16_flush();

    start();
    for (more = GlobalFirst(&entry, 0); more && count < 5000; more = GlobalNext(&entry, 0)) {
        seen = seen || (entry.hBlock == made && entry.dwBlockSize == 1024);
        count++;
    }
    info.dwSize = sizeof(info);
    w16_line("heap");
    w16_dec("several", count > 4);
    w16_dec("ends", count < 5000);
    w16_dec("seen", seen);
    w16_dec("info", GlobalInfo(&info));
    w16_dec("near", (int) info.wcItems >= count - 8 && (int) info.wcItems <= count + 8);
    w16_flush();
    GlobalFree(made);
    GlobalFree(shared);
    GlobalFree(large);
}

static void others(void)
{
    static TIMERINFO timer;
    static SYSHEAPINFO heaps;
    DWORD ticks;

    timer.dwSize = sizeof(timer);
    w16_line("timer");
    w16_dec("done", TimerCount(&timer));
    ticks = GetTickCount();
    w16_dec("near", timer.dwmsSinceStart <= ticks + 60 && timer.dwmsSinceStart + 60 >= ticks);
    w16_dec("this", timer.dwmsThisVM <= timer.dwmsSinceStart);
    w16_flush();
    heaps.dwSize = sizeof(heaps);
    w16_line("heaps");
    w16_dec("done", SystemHeapInfo(&heaps));
    w16_dec("user", heaps.wUserFreePercent);
    w16_dec("gdi", heaps.wGDIFreePercent);
    w16_dec("segments", heaps.hUserSegment != 0 && heaps.hGDISegment != 0);
    w16_flush();
}

int w16_main(void)
{
    HMODULE own = GetModuleHandle(w16_name);

    modules(own);
    blocks(own);
    others();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
