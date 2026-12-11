/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * The shell's link object, CLSID_ShellLink (ADR-289). On Windows 95 SHELL32
 * serves it, as SHELL.INF registers it; here OLE32 serves it while that
 * registration names SHELL32.DLL, until SHELL32 runs in ring 3. It is
 * IShellLinkA over a link's fields and IPersistFile over its file: Save has
 * the kernel write the link as the shell writes its own (ADR-230), and Load
 * reads one as the shell reads them. Installers make their Start menu's
 * shortcuts with it: SetPath, SetArguments, SetWorkingDirectory, SetHotkey,
 * SetShowCmd and SetIconLocation, then Save; and they read one back with
 * Load, Resolve and the Get calls.
 */

#include "ole32.h"

#include "dll_stub.h"
#include "item_link.h"
#include "link_read.h"

#define KEY_SIZE 160
#define LINK_BYTES_MAX 4096UL
#define SLGP_SHORTPATH 0x1UL
#define HEAP_ZERO_MEMORY 0x00000008UL
#define CLASS_E_NOAGGREGATION ((HRESULT) 0x80040110UL)

static const CLSID clsid_shell_link = {0x00021401, 0x0000, 0x0000,
                                       {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const IID iid_shell_link_a = {0x000214EE, 0x0000, 0x0000,
                                     {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const IID iid_persist_file = {0x0000010B, 0x0000, 0x0000,
                                     {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const IID iid_persist = {0x0000010C, 0x0000, 0x0000,
                                {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

typedef struct LinkObject
{
    /* First: the object's own pointer, which IUnknown answers with. */
    IShellLinkA link;
    IPersistFile file;
    LONG references;
    BOOL dirty;
    int show;
    int icon_index;
    WORD hot_key;
    char path[MAX_PATH];
    char arguments[MAX_PATH];
    char working[MAX_PATH];
    char icon[MAX_PATH];
    char description[MAX_PATH];
    /* The file it was loaded from or saved to, empty for none. */
    char current[MAX_PATH];
} LinkObject;

enum
{
    StubGetIDList,
    StubSetIDList,
    StubSetRelativePath,
    StubCount
};

static unsigned char said[StubCount];

static const IShellLinkAVtbl link_methods;
static const IPersistFileVtbl file_methods;

static LinkObject *link_of(IShellLinkA *This)
{
    return (LinkObject *) This;
}

static LinkObject *file_of(IPersistFile *This)
{
    return (LinkObject *) ((BYTE *) This - sizeof(IShellLinkA));
}

/* At most @p size - 1 characters of @p text, NULL being empty; FALSE when there is no room. */
static BOOL copy_text(char *out, int size, const char *text)
{
    int at = 0;

    if (out == 0 || size <= 0) {
        return FALSE;
    }
    if (text != 0) {
        for (; at < size - 1 && text[at] != '\0'; at++) {
            out[at] = text[at];
        }
    }
    out[at] = '\0';

    return TRUE;
}

static HRESULT WINAPI link_query(IShellLinkA *This, REFIID riid, void **ppvObject)
{
    LinkObject *object = link_of(This);

    if (ppvObject == 0) {
        return E_INVALIDARG;
    }
    if (ole_guid_equal(riid, &ole32_iid_unknown) || ole_guid_equal(riid, &iid_shell_link_a)) {
        *ppvObject = &object->link;
    } else if (ole_guid_equal(riid, &iid_persist_file) || ole_guid_equal(riid, &iid_persist)) {
        *ppvObject = &object->file;
    } else {
        *ppvObject = 0;
        return E_NOINTERFACE;
    }
    object->references++;

    return S_OK;
}

static ULONG WINAPI link_add_ref(IShellLinkA *This)
{
    return (ULONG) ++link_of(This)->references;
}

static ULONG WINAPI link_release(IShellLinkA *This)
{
    LinkObject *object = link_of(This);
    LONG left = --object->references;

    if (left == 0) {
        (void) HeapFree(GetProcessHeap(), 0, object);
    }

    return (ULONG) left;
}

/*
 * The target's path, its short form for SLGP_SHORTPATH, and what a search
 * finds of it now (PROVISIONAL: Windows 95 answers what the link kept of it
 * when it was made, the same for a link it made itself). No path is S_FALSE.
 */
static HRESULT WINAPI link_get_path(IShellLinkA *This, char *pszFile, int cchMaxPath,
                                    WIN32_FIND_DATAA *pfd, DWORD fFlags)
{
    LinkObject *object = link_of(This);
    char shorter[MAX_PATH];
    const char *path = object->path;

    if (pfd != 0) {
        BYTE *fill = (BYTE *) pfd;
        HANDLE search = object->path[0] != '\0' ? FindFirstFileA(object->path, pfd)
                                                : INVALID_HANDLE_VALUE;

        if (search != INVALID_HANDLE_VALUE) {
            (void) FindClose(search);
        } else {
            for (unsigned int at = 0; at < sizeof(*pfd); at++) {
                fill[at] = 0;
            }
        }
    }
    if ((fFlags & SLGP_SHORTPATH) != 0 && object->path[0] != '\0') {
        DWORD length = GetShortPathNameA(object->path, shorter, sizeof(shorter));

        if (length != 0 && length < sizeof(shorter)) {
            path = shorter;
        }
    }
    if (!copy_text(pszFile, cchMaxPath, path)) {
        return E_INVALIDARG;
    }

    return object->path[0] != '\0' ? S_OK : S_FALSE;
}

static HRESULT WINAPI link_get_id_list(IShellLinkA *This, void **ppidl)
{
    (void) This;
    dll_stub_said("OLE32!IShellLinkA::GetIDList", &said[StubGetIDList]);
    if (ppidl != 0) {
        *ppidl = 0;
    }

    return E_NOTIMPL;
}

static HRESULT WINAPI link_set_id_list(IShellLinkA *This, const void *pidl)
{
    (void) This;
    (void) pidl;
    dll_stub_said("OLE32!IShellLinkA::SetIDList", &said[StubSetIDList]);

    return E_NOTIMPL;
}

static HRESULT WINAPI link_get_description(IShellLinkA *This, char *pszName, int cchMaxName)
{
    return copy_text(pszName, cchMaxName, link_of(This)->description) ? S_OK : E_INVALIDARG;
}

static HRESULT WINAPI link_set_description(IShellLinkA *This, const char *pszName)
{
    LinkObject *object = link_of(This);

    (void) copy_text(object->description, MAX_PATH, pszName);
    object->dirty = TRUE;

    return S_OK;
}

static HRESULT WINAPI link_get_working_directory(IShellLinkA *This, char *pszDir, int cchMaxPath)
{
    return copy_text(pszDir, cchMaxPath, link_of(This)->working) ? S_OK : E_INVALIDARG;
}

static HRESULT WINAPI link_set_working_directory(IShellLinkA *This, const char *pszDir)
{
    LinkObject *object = link_of(This);

    (void) copy_text(object->working, MAX_PATH, pszDir);
    object->dirty = TRUE;

    return S_OK;
}

static HRESULT WINAPI link_get_arguments(IShellLinkA *This, char *pszArgs, int cchMaxPath)
{
    return copy_text(pszArgs, cchMaxPath, link_of(This)->arguments) ? S_OK : E_INVALIDARG;
}

static HRESULT WINAPI link_set_arguments(IShellLinkA *This, const char *pszArgs)
{
    LinkObject *object = link_of(This);

    (void) copy_text(object->arguments, MAX_PATH, pszArgs);
    object->dirty = TRUE;

    return S_OK;
}

static HRESULT WINAPI link_get_hotkey(IShellLinkA *This, WORD *pwHotkey)
{
    if (pwHotkey == 0) {
        return E_INVALIDARG;
    }
    *pwHotkey = link_of(This)->hot_key;

    return S_OK;
}

static HRESULT WINAPI link_set_hotkey(IShellLinkA *This, WORD wHotkey)
{
    LinkObject *object = link_of(This);

    object->hot_key = wHotkey;
    object->dirty = TRUE;

    return S_OK;
}

static HRESULT WINAPI link_get_show_cmd(IShellLinkA *This, int *piShowCmd)
{
    if (piShowCmd == 0) {
        return E_INVALIDARG;
    }
    *piShowCmd = link_of(This)->show;

    return S_OK;
}

static HRESULT WINAPI link_set_show_cmd(IShellLinkA *This, int iShowCmd)
{
    LinkObject *object = link_of(This);

    object->show = iShowCmd;
    object->dirty = TRUE;

    return S_OK;
}

static HRESULT WINAPI link_get_icon_location(IShellLinkA *This, char *pszIconPath,
                                             int cchIconPath, int *piIcon)
{
    LinkObject *object = link_of(This);

    if (piIcon != 0) {
        *piIcon = object->icon_index;
    }

    return copy_text(pszIconPath, cchIconPath, object->icon) ? S_OK : E_INVALIDARG;
}

/* An empty path, or NULL, is no icon of its own: the link shows its target's. */
static HRESULT WINAPI link_set_icon_location(IShellLinkA *This, const char *pszIconPath,
                                             int iIcon)
{
    LinkObject *object = link_of(This);

    (void) copy_text(object->icon, MAX_PATH, pszIconPath);
    object->icon_index = iIcon;
    object->dirty = TRUE;

    return S_OK;
}

static HRESULT WINAPI link_set_relative_path(IShellLinkA *This, const char *pszPathRel,
                                             DWORD dwReserved)
{
    (void) This;
    (void) pszPathRel;
    (void) dwReserved;
    dll_stub_said("OLE32!IShellLinkA::SetRelativePath", &said[StubSetRelativePath]);

    return E_NOTIMPL;
}

/*
 * A target that is there is found where the link says (S_OK); one that is
 * gone is not looked for elsewhere, and answers S_FALSE whatever the flags
 * (PROVISIONAL: Windows 95 searches for a moved target, with a box unless
 * SLR_NO_UI).
 */
static HRESULT WINAPI link_resolve(IShellLinkA *This, HWND hwnd, DWORD fFlags)
{
    LinkObject *object = link_of(This);

    (void) hwnd;
    (void) fFlags;
    if (object->path[0] == '\0') {
        return E_FAIL;
    }

    return GetFileAttributesA(object->path) != 0xFFFFFFFFUL ? S_OK : S_FALSE;
}

/*
 * A full path as the file system names it: the drive's letter in capitals,
 * then each part that is there in the case it was made with, as Windows 95's
 * links have it (W1: Acrobat Reader 3.01's installer gave "UNINST.EXE" and its
 * link holds "uninst.exe"). From the first part that is not there on, and for
 * any other path, as given.
 */
static void path_as_named(const char *given, char *out, int size)
{
    WIN32_FIND_DATAA found;
    int at = 3;
    int from = 3;
    BOOL there = TRUE;

    (void) copy_text(out, size, given);
    if (size <= 3 || !(((given[0] | 0x20) >= 'a' && (given[0] | 0x20) <= 'z') &&
                       given[1] == ':' && given[2] == '\\')) {
        return;
    }
    out[0] = (char) (given[0] & ~0x20);
    while (given[from] != '\0' && there && at < size - 1) {
        int end = from;
        int length;
        HANDLE search;

        while (given[end] != '\0' && given[end] != '\\') {
            end++;
        }
        length = end - from;
        if (length == 0 || at + length >= size) {
            return;
        }
        for (int index = 0; index < length; index++) {
            if (given[from + index] == '*' || given[from + index] == '?') {
                return;
            }
            out[at + index] = given[from + index];
        }
        out[at + length] = '\0';
        search = FindFirstFileA(out, &found);
        there = search != INVALID_HANDLE_VALUE;
        if (there) {
            int named = lstrlenA(found.cFileName);

            (void) FindClose(search);
            if (at + named >= size) {
                (void) copy_text(out, size, given);
                return;
            }
            for (int index = 0; index <= named; index++) {
                out[at + index] = found.cFileName[index];
            }
            length = named;
        }
        at += length;
        if (given[end] == '\0') {
            out[at] = '\0';
            return;
        }
        out[at++] = '\\';
        out[at] = '\0';
        from = end + 1;
    }
    /* A part that is not there: the rest as given. */
    if (given[from] != '\0') {
        (void) copy_text(out + at, size - at, given + from);
    }
}

static HRESULT WINAPI link_set_path(IShellLinkA *This, const char *pszFile)
{
    LinkObject *object = link_of(This);

    if (pszFile == 0) {
        return E_INVALIDARG;
    }
    path_as_named(pszFile, object->path, MAX_PATH);
    object->dirty = TRUE;

    return S_OK;
}

static const IShellLinkAVtbl link_methods = {
    link_query,
    link_add_ref,
    link_release,
    link_get_path,
    link_get_id_list,
    link_set_id_list,
    link_get_description,
    link_set_description,
    link_get_working_directory,
    link_set_working_directory,
    link_get_arguments,
    link_set_arguments,
    link_get_hotkey,
    link_set_hotkey,
    link_get_show_cmd,
    link_set_show_cmd,
    link_get_icon_location,
    link_set_icon_location,
    link_set_relative_path,
    link_resolve,
    link_set_path,
};

static HRESULT WINAPI file_query(IPersistFile *This, REFIID riid, void **ppvObject)
{
    return link_query(&file_of(This)->link, riid, ppvObject);
}

static ULONG WINAPI file_add_ref(IPersistFile *This)
{
    return link_add_ref(&file_of(This)->link);
}

static ULONG WINAPI file_release(IPersistFile *This)
{
    return link_release(&file_of(This)->link);
}

static HRESULT WINAPI file_get_class_id(IPersistFile *This, CLSID *pClassID)
{
    (void) This;
    if (pClassID == 0) {
        return E_INVALIDARG;
    }
    *pClassID = clsid_shell_link;

    return S_OK;
}

static HRESULT WINAPI file_is_dirty(IPersistFile *This)
{
    return file_of(This)->dirty ? S_OK : S_FALSE;
}

/*
 * A link's fields as the shell reads them (link_read.c). A file that is not
 * there is STG_E_FILENOTFOUND, one that is not a link E_FAIL (PROVISIONAL:
 * which errors Windows 95 gives was not measured).
 */
static HRESULT WINAPI file_load(IPersistFile *This, const OLECHAR *pszFileName, DWORD dwMode)
{
    LinkObject *object = file_of(This);
    char name[MAX_PATH];
    BYTE *bytes;
    DWORD read = 0;
    ShellLink parsed;
    HANDLE file;
    BOOL right;

    (void) dwMode;
    if (pszFileName == 0 || !ole32_text_of_wide(pszFileName, name, sizeof(name))) {
        return E_INVALIDARG;
    }
    file = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (file == INVALID_HANDLE_VALUE) {
        return STG_E_FILENOTFOUND;
    }
    bytes = HeapAlloc(GetProcessHeap(), 0, LINK_BYTES_MAX);
    right = bytes != 0 && ReadFile(file, bytes, LINK_BYTES_MAX, &read, 0) &&
            link_read(bytes, read, &parsed);
    (void) CloseHandle(file);
    if (bytes != 0) {
        (void) HeapFree(GetProcessHeap(), 0, bytes);
    }
    if (!right) {
        return E_FAIL;
    }
    (void) copy_text(object->path, MAX_PATH, parsed.target);
    (void) copy_text(object->working, MAX_PATH, parsed.working_directory);
    (void) copy_text(object->arguments, MAX_PATH, parsed.arguments);
    (void) copy_text(object->icon, MAX_PATH, parsed.icon_file);
    (void) copy_text(object->description, MAX_PATH, parsed.description);
    object->icon_index = parsed.icon_index;
    object->show = (int) parsed.show;
    object->hot_key = (WORD) parsed.hot_key;
    (void) copy_text(object->current, MAX_PATH, name);
    object->dirty = FALSE;

    return S_OK;
}

/*
 * The kernel writes the link (ADR-230), into its file or, with no name, the
 * one it came from; fRemember makes a new name its file. A link with no
 * target is not written.
 */
static HRESULT WINAPI file_save(IPersistFile *This, const OLECHAR *pszFileName, BOOL fRemember)
{
    LinkObject *object = file_of(This);
    ItemLinkRequest *request;
    char name[MAX_PATH];
    DWORD error;

    if (pszFileName != 0) {
        if (!ole32_text_of_wide(pszFileName, name, sizeof(name))) {
            return E_INVALIDARG;
        }
    } else if (!copy_text(name, sizeof(name), object->current) || name[0] == '\0') {
        return E_INVALIDARG;
    }
    request = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*request));
    if (request == 0) {
        return E_OUTOFMEMORY;
    }
    (void) copy_text(request->link, MAX_PATH, name);
    (void) copy_text(request->target, MAX_PATH, object->path);
    (void) copy_text(request->arguments, MAX_PATH, object->arguments);
    (void) copy_text(request->working, MAX_PATH, object->working);
    (void) copy_text(request->icon, MAX_PATH, object->icon);
    (void) copy_text(request->description, MAX_PATH, object->description);
    request->icon_index = object->icon_index;
    request->show = (DWORD) object->show;
    request->hot_key = object->hot_key;
    error = item_link_write(request);
    (void) HeapFree(GetProcessHeap(), 0, request);
    if (error != 0) {
        return (HRESULT) (0x80070000UL | (error & 0xFFFFUL));
    }
    object->dirty = FALSE;
    if (pszFileName == 0 || fRemember) {
        (void) copy_text(object->current, MAX_PATH, name);
    }

    return S_OK;
}

static HRESULT WINAPI file_save_completed(IPersistFile *This, const OLECHAR *pszFileName)
{
    (void) This;
    (void) pszFileName;

    return S_OK;
}

static HRESULT WINAPI file_get_cur_file(IPersistFile *This, OLECHAR **ppszFileName)
{
    LinkObject *object = file_of(This);

    if (ppszFileName == 0) {
        return E_INVALIDARG;
    }
    *ppszFileName = 0;
    if (object->current[0] == '\0') {
        return S_FALSE;
    }
    *ppszFileName = ole32_wide_copy(object->current);

    return *ppszFileName != 0 ? S_OK : E_OUTOFMEMORY;
}

static const IPersistFileVtbl file_methods = {
    file_query,   file_add_ref,  file_release,        file_get_class_id,
    file_is_dirty, file_load,    file_save,           file_save_completed,
    file_get_cur_file,
};

static HRESULT WINAPI factory_query(IClassFactory *This, REFIID riid, void **ppvObject)
{
    if (ppvObject == 0) {
        return E_INVALIDARG;
    }
    if (ole_guid_equal(riid, &ole32_iid_unknown) ||
        ole_guid_equal(riid, &ole32_iid_class_factory)) {
        *ppvObject = This;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

/* The factory is one object for the life of the DLL: its count does not matter. */
static ULONG WINAPI factory_add_ref(IClassFactory *This)
{
    (void) This;

    return 2;
}

static ULONG WINAPI factory_release(IClassFactory *This)
{
    (void) This;

    return 1;
}

/* A new link: no fields, shown normally, as Windows 95's starts. */
static HRESULT WINAPI factory_create(IClassFactory *This, IUnknown *pUnkOuter, REFIID riid,
                                     void **ppvObject)
{
    LinkObject *object;
    HRESULT answer;

    (void) This;
    if (ppvObject == 0) {
        return E_INVALIDARG;
    }
    *ppvObject = 0;
    if (pUnkOuter != 0) {
        return CLASS_E_NOAGGREGATION;
    }
    object = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(LinkObject));
    if (object == 0) {
        return E_OUTOFMEMORY;
    }
    object->link.lpVtbl = &link_methods;
    object->file.lpVtbl = &file_methods;
    object->references = 1;
    object->show = SW_SHOWNORMAL;
    answer = link_query(&object->link, riid, ppvObject);
    (void) link_release(&object->link);

    return answer;
}

static HRESULT WINAPI factory_lock(IClassFactory *This, BOOL fLock)
{
    (void) This;
    (void) fLock;

    return S_OK;
}

static const IClassFactoryVtbl factory_methods = {
    factory_query, factory_add_ref, factory_release, factory_create, factory_lock,
};

static IClassFactory factory = {&factory_methods};

/* Whether a server's path names SHELL32.DLL, whatever its folder and case. */
static BOOL names_shell32(const char *server)
{
    const char *name = server;
    const char *want = "shell32.dll";
    int at = 0;

    for (const char *scan = server; *scan != '\0'; scan++) {
        if (*scan == '\\' || *scan == '/' || *scan == ':') {
            name = scan + 1;
        }
    }
    for (; want[at] != '\0'; at++) {
        char c = name[at];

        if (c >= 'A' && c <= 'Z') {
            c = (char) (c - 'A' + 'a');
        }
        if (c != want[at]) {
            return FALSE;
        }
    }

    return name[at] == '\0';
}

HRESULT ole32_served_class(REFCLSID rclsid, REFIID riid, void **ppv)
{
    char key[KEY_SIZE];
    char server[MAX_PATH];
    LONG size = sizeof(server);

    if (!ole_guid_equal(rclsid, &clsid_shell_link)) {
        return REGDB_E_CLASSNOTREG;
    }
    ole32_class_key(rclsid, "InprocServer32", key, sizeof(key));
    if (RegQueryValueA(HKEY_CLASSES_ROOT, key, server, &size) != ERROR_SUCCESS ||
        !names_shell32(server)) {
        return REGDB_E_CLASSNOTREG;
    }

    return factory_query(&factory, riid, ppv);
}
