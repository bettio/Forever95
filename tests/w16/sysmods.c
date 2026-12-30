/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Windows' own modules by their names, as a program reaches a call it did not
 * import: which names LoadLibrary and GetModuleHandle take, where each
 * module's file is, and entries by name, by ordinal and by a number in a name.
 */
#include "kit.h"

const char w16_name[] = "W16SMODS";

static char path[80];

static void module(LPCSTR name)
{
    HINSTANCE instance = LoadLibrary(name);
    HMODULE handle = GetModuleHandle(name);

    w16_line("module");
    w16_text("name", name);
    w16_dec("loaded", (WORD) instance >= 32 ? 1 : -(int) instance);
    w16_dec("handle", handle != NULL);
    w16_dec("same", (WORD) instance == (WORD) handle);
    path[0] = 0;
    w16_dec("length", GetModuleFileName((HMODULE) instance, path, sizeof(path)));
    w16_text("path", path);
    w16_dec("used", GetModuleUsage(handle) != 0);
    w16_flush();
    if ((WORD) instance >= 32) {
        FreeLibrary(instance);
    }
}

static void entry(const char *key, LPCSTR name, FARPROC known)
{
    HMODULE user = GetModuleHandle("USER");
    HINSTANCE instance = LoadLibrary("USER");
    FARPROC found = GetProcAddress(user, name);

    w16_line("entry");
    w16_text("by", key);
    w16_dec("found", found != NULL);
    w16_dec("known", found == known);
    w16_dec("instance", GetProcAddress(instance, name) == found);
    w16_flush();
    FreeLibrary(instance);
}

int w16_main(void)
{
    static const char *const names[] = {
        "KERNEL",    "KERNEL.EXE", "KRNL386",      "KRNL386.EXE",
        "User.exe",  "USER.DLL",   "GDI",          "KEYBOARD",
        "SHELL.DLL", "MMSYSTEM",   "commdlg.dll",  "TOOLHELP.DLL",
        "SOUND",     "WIN87EM.DLL", "C:\\WINDOWS\\SYSTEM\\GDI.EXE", "NOSUCH"};
    HBRUSH(FAR PASCAL * color)(COLORREF);
    HBRUSH brush;
    LOGBRUSH facts;
    int index;

    for (index = 0; index < sizeof(names) / sizeof(names[0]); index++) {
        module(names[index]);
    }
    entry("name", "GetFocus", (FARPROC) GetFocus);
    entry("CASE", "GETFOCUS", (FARPROC) GetFocus);
    entry("ordinal", MAKEINTRESOURCE(23), (FARPROC) GetFocus);
    entry("number", "#23", (FARPROC) GetFocus);
    entry("none", "NoSuchCall", NULL);
    entry("no_ordinal", MAKEINTRESOURCE(999), NULL);

    /* An entry found so is called as one imported is. */
    color = (HBRUSH(FAR PASCAL *)(COLORREF)) GetProcAddress(GetModuleHandle("GDI"),
                                                            "CreateSolidBrush");
    brush = color(RGB(1, 2, 3));
    GetObject(brush, sizeof(facts), &facts);
    w16_line("called");
    w16_dec("brush", brush != NULL);
    w16_hex("color", facts.lbColor, 6);
    w16_dec("null", GetProcAddress(NULL, "GetVersion") != NULL);
    w16_flush();
    DeleteObject(brush);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
