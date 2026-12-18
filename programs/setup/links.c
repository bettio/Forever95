/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The Start menu's shortcuts, made as a Windows 95 installer makes them:
 * the shell link class's IShellLinkA, saved through its IPersistFile, which
 * OLE32 serves while the registry names SHELL32.DLL its server (ADR-289).
 * Each one's folders are made first, the Games folder inside Accessories
 * included.
 */

#include "f95setup.h"

#define CLSCTX_INPROC_SERVER 1UL
#define CP_ACP 0U

typedef long HRESULT;

typedef struct GUID
{
    DWORD Data1;
    WORD Data2;
    WORD Data3;
    BYTE Data4[8];
} GUID;

typedef struct IShellLinkA IShellLinkA;
typedef struct IPersistFile IPersistFile;

/* IShellLinkA's methods, in Windows 95's order; only those Setup calls are typed. */
typedef struct IShellLinkAVtbl
{
    HRESULT(WINAPI *QueryInterface)(IShellLinkA *link, const GUID *iid, void **out);
    DWORD(WINAPI *AddRef)(IShellLinkA *link);
    DWORD(WINAPI *Release)(IShellLinkA *link);
    void *GetPath;
    void *GetIDList;
    void *SetIDList;
    void *GetDescription;
    void *SetDescription;
    void *GetWorkingDirectory;
    HRESULT(WINAPI *SetWorkingDirectory)(IShellLinkA *link, const char *folder);
    void *GetArguments;
    void *SetArguments;
    void *GetHotkey;
    void *SetHotkey;
    void *GetShowCmd;
    void *SetShowCmd;
    void *GetIconLocation;
    void *SetIconLocation;
    void *SetRelativePath;
    void *Resolve;
    HRESULT(WINAPI *SetPath)(IShellLinkA *link, const char *path);
} IShellLinkAVtbl;

struct IShellLinkA
{
    const IShellLinkAVtbl *lpVtbl;
};

typedef struct IPersistFileVtbl
{
    void *QueryInterface;
    void *AddRef;
    DWORD(WINAPI *Release)(IPersistFile *file);
    void *GetClassID;
    void *IsDirty;
    void *Load;
    HRESULT(WINAPI *Save)(IPersistFile *file, const WORD *name, BOOL remember);
} IPersistFileVtbl;

struct IPersistFile
{
    const IPersistFileVtbl *lpVtbl;
};

__declspec(dllimport) HRESULT WINAPI CoInitialize(void *reserved);
__declspec(dllimport) void WINAPI CoUninitialize(void);
__declspec(dllimport) HRESULT WINAPI CoCreateInstance(const GUID *clsid, void *outer, DWORD context,
                                                      const GUID *iid, void **out);

static const GUID CLSID_ShellLink = {0x00021401, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID IID_IShellLinkA = {0x000214EE, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID IID_IPersistFile = {0x0000010B, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

/* The folders a path needs, made where they are not there yet. */
static BOOL make_folders(const char *path)
{
    char folder[SETUP_PATH_SIZE];

    for (DWORD at = 3; path[at] != '\0'; at++) {
        if (path[at] != '\\') {
            continue;
        }
        for (DWORD i = 0; i < at; i++) {
            folder[i] = path[i];
        }
        folder[at] = '\0';
        if (GetFileAttributesA(folder) == INVALID_FILE_ATTRIBUTES && !CreateDirectoryA(folder, 0)) {
            return FALSE;
        }
    }

    return TRUE;
}

/* The folder a program is in, where its shortcut starts it. */
static void folder_of(const char *path, char *out)
{
    DWORD cut = 0;

    for (DWORD at = 0; path[at] != '\0'; at++) {
        out[at] = path[at];
        if (path[at] == '\\') {
            cut = at;
        }
    }
    out[cut] = '\0';
}

static BOOL make_one(const SetupShortcut *shortcut)
{
    static WORD wide[SETUP_PATH_SIZE];
    char folder[SETUP_PATH_SIZE];
    IShellLinkA *link = 0;
    IPersistFile *file = 0;
    BOOL made = FALSE;

    if (!make_folders(shortcut->path) ||
        MultiByteToWideChar(CP_ACP, 0, shortcut->path, -1, wide, SETUP_PATH_SIZE) == 0 ||
        CoCreateInstance(&CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, &IID_IShellLinkA,
                         (void **) &link) < 0) {
        return FALSE;
    }
    folder_of(shortcut->target, folder);
    if (link->lpVtbl->SetPath(link, shortcut->target) >= 0 &&
        link->lpVtbl->SetWorkingDirectory(link, folder) >= 0 &&
        link->lpVtbl->QueryInterface(link, &IID_IPersistFile, (void **) &file) >= 0) {
        made = file->lpVtbl->Save(file, wide, TRUE) >= 0;
        file->lpVtbl->Release(file);
    }
    link->lpVtbl->Release(link);

    return made;
}

BOOL setup_links_make(const SetupShortcut *shortcuts, DWORD count)
{
    BOOL made = TRUE;

    if (CoInitialize(0) < 0) {
        return FALSE;
    }
    for (DWORD i = 0; made && i < count; i++) {
        made = make_one(&shortcuts[i]);
    }
    CoUninitialize();

    return made;
}
