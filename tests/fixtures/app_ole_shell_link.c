/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The shell's link class, which our OLE32.DLL serves (ADR-289), driven as an
 * installer's Start menu helper drives it: three links made with SetPath,
 * SetArguments, SetWorkingDirectory, SetShowCmd and SetIconLocation and saved
 * through IPersistFile; their bytes against W1's three shortcuts (flags 1Bh,
 * 3Bh with arguments, the target's attributes and size, show 1, no icon or
 * hot key, the local path in the file system's own names, the path from the
 * link's folder, the working directory, the arguments, nothing after); each
 * loaded into a new object and read back through the Get calls; Resolve on a
 * target that is there and on one that is gone; the class only while the
 * registry names SHELL32.DLL its server; the class's refusals; and a
 * description, which W1's links do not have, written first among the strings
 * and flagged 04h (PROVISIONAL). It reports through its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long Data1;
    unsigned short Data2;
    unsigned short Data3;
    unsigned char Data4[8];
} GUID;

typedef struct
{
    unsigned long dwFileAttributes;
    unsigned long ftCreationTime[2];
    unsigned long ftLastAccessTime[2];
    unsigned long ftLastWriteTime[2];
    unsigned long nFileSizeHigh;
    unsigned long nFileSizeLow;
    unsigned long dwReserved0;
    unsigned long dwReserved1;
    char cFileName[260];
    char cAlternateFileName[14];
} FIND_DATA;

typedef struct IShellLinkA IShellLinkA;
typedef struct IPersistFile IPersistFile;

typedef struct
{
    long(__stdcall *QueryInterface)(IShellLinkA *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(IShellLinkA *This);
    unsigned long(__stdcall *Release)(IShellLinkA *This);
    long(__stdcall *GetPath)(IShellLinkA *This, char *pszFile, int cchMaxPath, FIND_DATA *pfd,
                             unsigned long fFlags);
    long(__stdcall *GetIDList)(IShellLinkA *This, void **ppidl);
    long(__stdcall *SetIDList)(IShellLinkA *This, const void *pidl);
    long(__stdcall *GetDescription)(IShellLinkA *This, char *pszName, int cchMaxName);
    long(__stdcall *SetDescription)(IShellLinkA *This, const char *pszName);
    long(__stdcall *GetWorkingDirectory)(IShellLinkA *This, char *pszDir, int cchMaxPath);
    long(__stdcall *SetWorkingDirectory)(IShellLinkA *This, const char *pszDir);
    long(__stdcall *GetArguments)(IShellLinkA *This, char *pszArgs, int cchMaxPath);
    long(__stdcall *SetArguments)(IShellLinkA *This, const char *pszArgs);
    long(__stdcall *GetHotkey)(IShellLinkA *This, unsigned short *pwHotkey);
    long(__stdcall *SetHotkey)(IShellLinkA *This, unsigned short wHotkey);
    long(__stdcall *GetShowCmd)(IShellLinkA *This, int *piShowCmd);
    long(__stdcall *SetShowCmd)(IShellLinkA *This, int iShowCmd);
    long(__stdcall *GetIconLocation)(IShellLinkA *This, char *pszIconPath, int cchIconPath,
                                     int *piIcon);
    long(__stdcall *SetIconLocation)(IShellLinkA *This, const char *pszIconPath, int iIcon);
    long(__stdcall *SetRelativePath)(IShellLinkA *This, const char *pszPathRel,
                                     unsigned long dwReserved);
    long(__stdcall *Resolve)(IShellLinkA *This, void *hwnd, unsigned long fFlags);
    long(__stdcall *SetPath)(IShellLinkA *This, const char *pszFile);
} IShellLinkAVtbl;

struct IShellLinkA
{
    const IShellLinkAVtbl *lpVtbl;
};

typedef struct
{
    long(__stdcall *QueryInterface)(IPersistFile *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(IPersistFile *This);
    unsigned long(__stdcall *Release)(IPersistFile *This);
    long(__stdcall *GetClassID)(IPersistFile *This, GUID *pClassID);
    long(__stdcall *IsDirty)(IPersistFile *This);
    long(__stdcall *Load)(IPersistFile *This, const unsigned short *pszFileName,
                          unsigned long dwMode);
    long(__stdcall *Save)(IPersistFile *This, const unsigned short *pszFileName, int fRemember);
    long(__stdcall *SaveCompleted)(IPersistFile *This, const unsigned short *pszFileName);
    long(__stdcall *GetCurFile)(IPersistFile *This, unsigned short **ppszFileName);
} IPersistFileVtbl;

struct IPersistFile
{
    const IPersistFileVtbl *lpVtbl;
};

__declspec(dllimport) long __stdcall CoInitialize(void *pvReserved);
__declspec(dllimport) void __stdcall CoUninitialize(void);
__declspec(dllimport) long __stdcall CoCreateInstance(const GUID *rclsid, void *pUnkOuter,
                                                      unsigned long dwClsContext,
                                                      const GUID *riid, void **ppv);
__declspec(dllimport) void __stdcall CoTaskMemFree(void *pv);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName, void *security);
__declspec(dllimport) void *__stdcall CreateFileA(const char *name, unsigned long access,
                                                  unsigned long share, void *security,
                                                  unsigned long disposition,
                                                  unsigned long attributes, void *template_file);
__declspec(dllimport) int __stdcall ReadFile(void *file, void *buffer, unsigned long size,
                                             unsigned long *read, void *overlapped);
__declspec(dllimport) int __stdcall WriteFile(void *file, const void *buffer, unsigned long size,
                                              unsigned long *written, void *overlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *handle);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) int __stdcall MultiByteToWideChar(unsigned int CodePage,
                                                        unsigned long dwFlags,
                                                        const char *lpMultiByteStr,
                                                        int cbMultiByte,
                                                        unsigned short *lpWideCharStr,
                                                        int cchWideChar);
__declspec(dllimport) long __stdcall RegSetValueA(void *hKey, const char *lpSubKey,
                                                  unsigned long dwType, const char *lpData,
                                                  unsigned long cbData);

#define S_OK 0L
#define S_FALSE 1L
#define E_INVALIDARG ((long) 0x80070057UL)
#define E_FAIL ((long) 0x80004005UL)
#define REGDB_E_CLASSNOTREG ((long) 0x80040154UL)
#define CLASS_E_NOAGGREGATION ((long) 0x80040110UL)
#define STG_E_FILENOTFOUND ((long) 0x80030002UL)
#define CLSCTX_INPROC_SERVER 0x1UL
#define SW_SHOWMAXIMIZED 3
/* Ctrl+Alt+A: HOTKEYF_CONTROL and HOTKEYF_ALT in the high byte. */
#define FIELDS_HOT_KEY 0x0641U
#define CLSCTX_LOCAL_SERVER 0x4UL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define HKEY_CLASSES_ROOT ((void *) 0x80000000UL)
#define REG_SZ 1UL
#define SLR_NO_UI_3000 0x0BB80001UL
#define SLGP_SHORTPATH 0x1UL
#define LINK_MAX 1024UL
#define SERVER_KEY "CLSID\\{00021401-0000-0000-C000-000000000046}\\InProcServer32"

static const GUID clsid_shell_link = {0x00021401, 0x0000, 0x0000,
                                      {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const GUID iid_shell_link_a = {0x000214EE, 0x0000, 0x0000,
                                      {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const GUID iid_persist_file = {0x0000010B, 0x0000, 0x0000,
                                      {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const GUID iid_unknown = {0x00000000, 0x0000, 0x0000,
                                 {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

/* A link as an installer makes it, and what W1's shortcut of that shape holds. */
typedef struct
{
    const char *link;
    /* The target as the file system names it, and as SetPath is given it. */
    const char *target;
    const char *given;
    unsigned long size;
    const char *arguments;
    const char *working;
    unsigned long flags;
    const char *relative;
} LinkCase;

#define GROUP "C:\\WINDOWS\\Start Menu\\Programs\\Link Group"

static const LinkCase cases[] = {
    {GROUP "\\Viewer.lnk", "C:\\LINKTEST\\READER\\VIEWER.EXE", "C:\\LINKTEST\\READER\\VIEWER.EXE",
     2318, "", "C:\\LINKTEST\\READER", 0x1BUL, "..\\..\\..\\..\\LINKTEST\\READER\\VIEWER.EXE"},
    {GROUP "\\Read Me.lnk", "C:\\WINDOWS\\LINKNOTE.EXE", "C:\\WINDOWS\\LINKNOTE.EXE", 512,
     "C:\\LINKTEST\\READER\\README.TXT", "C:\\WINDOWS", 0x3BUL, "..\\..\\..\\LINKNOTE.EXE"},
    /* Named in capitals, made in small letters: the link holds the file's own name (W1's LNK3). */
    {GROUP "\\Remove.lnk", "C:\\WINDOWS\\linkdel.exe", "c:\\windows\\LINKDEL.EXE", 300,
     "-fC:\\LINKTEST\\READER\\REMOVE.LOG", "C:\\WINDOWS", 0x3BUL, "..\\..\\..\\linkdel.exe"},
};

#define CASES (sizeof(cases) / sizeof(cases[0]))

static unsigned char bytes[LINK_MAX];
static char text[260];
static unsigned short wide[260];

static unsigned short *wide_of(const char *name)
{
    if (MultiByteToWideChar(0, 0, name, -1, wide, 260) == 0) {
        wide[0] = 0;
    }

    return wide;
}

static int same_guid(const GUID *left, const GUID *right)
{
    const unsigned char *a = (const unsigned char *) left;
    const unsigned char *b = (const unsigned char *) right;

    for (unsigned long at = 0; at < sizeof(GUID); at++) {
        if (a[at] != b[at]) {
            return 0;
        }
    }

    return 1;
}

static int same_text(const char *left, const char *right)
{
    while (*left != '\0' && *left == *right) {
        left++;
        right++;
    }

    return *left == *right;
}

/* The short path GetPath answers is the same names in upper case. */
static int same_text_any_case(const char *left, const char *right)
{
    for (;; left++, right++) {
        char a = *left >= 'a' && *left <= 'z' ? (char) (*left - 'a' + 'A') : *left;
        char b = *right >= 'a' && *right <= 'z' ? (char) (*right - 'a' + 'A') : *right;

        if (a != b) {
            return 0;
        }
        if (a == '\0') {
            return 1;
        }
    }
}

static int same_counted(const unsigned char *at, const char *want)
{
    unsigned long length = app_strlen(want);

    if ((unsigned long) (at[0] | (at[1] << 8)) != length) {
        return 0;
    }
    for (unsigned long index = 0; index < length; index++) {
        if (at[2 + index] != (unsigned char) want[index]) {
            return 0;
        }
    }

    return 1;
}

static unsigned long read32(const unsigned char *at)
{
    return (unsigned long) at[0] | ((unsigned long) at[1] << 8) | ((unsigned long) at[2] << 16) |
           ((unsigned long) at[3] << 24);
}

static int make_file(const char *name, unsigned long size)
{
    void *file = CreateFileA(name, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    unsigned long written = 0;
    int right;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    app_fill(bytes, 'x', sizeof(bytes));
    right = 1;
    while (right && size != 0) {
        unsigned long part = size < sizeof(bytes) ? size : sizeof(bytes);

        right = WriteFile(file, bytes, part, &written, 0) && written == part;
        size -= part;
    }
    (void) CloseHandle(file);

    return right;
}

/* The link's bytes, read whole: how many, 0 when it is not there. */
static unsigned long read_link(const char *name)
{
    void *file = CreateFileA(name, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
    unsigned long read = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    if (!ReadFile(file, bytes, sizeof(bytes), &read, 0)) {
        read = 0;
    }
    (void) CloseHandle(file);

    return read;
}

static IShellLinkA *new_link(void)
{
    IShellLinkA *link = 0;

    if (CoCreateInstance(&clsid_shell_link, 0, CLSCTX_INPROC_SERVER, &iid_shell_link_a,
                         (void **) &link) != S_OK) {
        return 0;
    }

    return link;
}

/* SetPath to Save in the order the helper calls them, with no hot key and no icon. */
static int made(const LinkCase *made_case)
{
    IShellLinkA *link = new_link();
    IPersistFile *file = 0;
    int right;

    if (link == 0) {
        return 0;
    }
    right = link->lpVtbl->SetPath(link, made_case->given) == S_OK &&
            link->lpVtbl->SetArguments(link, made_case->arguments) == S_OK &&
            link->lpVtbl->SetWorkingDirectory(link, made_case->working) == S_OK &&
            link->lpVtbl->SetShowCmd(link, 1) == S_OK &&
            link->lpVtbl->SetIconLocation(link, "", 0) == S_OK &&
            link->lpVtbl->QueryInterface(link, &iid_persist_file, (void **) &file) == S_OK &&
            file->lpVtbl->Save(file, wide_of(made_case->link), 0) == S_OK &&
            file->lpVtbl->IsDirty(file) == S_FALSE;
    if (file != 0) {
        (void) file->lpVtbl->Release(file);
    }
    (void) link->lpVtbl->Release(link);

    return right;
}

/* W1's layout: the header's fields, the local path, then the counted strings and no more. */
static int bytes_right(const LinkCase *made_case)
{
    unsigned long size = read_link(made_case->link);
    unsigned long at = 0x4C;
    unsigned long info;

    if (size < at + 2 || read32(bytes) != 0x4C || read32(bytes + 0x14) != made_case->flags ||
        read32(bytes + 0x18) != 0x20 || read32(bytes + 0x34) != made_case->size ||
        read32(bytes + 0x38) != 0 || read32(bytes + 0x3C) != 1 || bytes[0x40] != 0 ||
        bytes[0x41] != 0) {
        return 0;
    }
    at += 2 + (bytes[at] | (bytes[at + 1] << 8));
    if (at + 0x1C > size) {
        return 0;
    }
    info = read32(bytes + at);
    if (at + info > size || !same_text((const char *) bytes + at + read32(bytes + at + 0x10),
                                       made_case->target)) {
        return 0;
    }
    at += info;
    if (!same_counted(bytes + at, made_case->relative)) {
        return 0;
    }
    at += 2 + app_strlen(made_case->relative);
    if (!same_counted(bytes + at, made_case->working)) {
        return 0;
    }
    at += 2 + app_strlen(made_case->working);
    if (made_case->arguments[0] != '\0') {
        if (!same_counted(bytes + at, made_case->arguments)) {
            return 0;
        }
        at += 2 + app_strlen(made_case->arguments);
    }

    return at == size;
}

/* A new object loads the link and answers what was set; the find data is the target's. */
static int loaded_right(const LinkCase *made_case)
{
    IShellLinkA *link = new_link();
    IPersistFile *file = 0;
    FIND_DATA found;
    unsigned short *current = 0;
    unsigned short hot_key = 0xFFFF;
    int show = 0;
    int icon = -1;
    GUID clsid;
    int right;

    if (link == 0) {
        return 0;
    }
    app_fill(&found, 0, sizeof(found));
    right = link->lpVtbl->QueryInterface(link, &iid_persist_file, (void **) &file) == S_OK &&
            file->lpVtbl->Load(file, wide_of(made_case->link), 0) == S_OK &&
            file->lpVtbl->IsDirty(file) == S_FALSE &&
            file->lpVtbl->GetClassID(file, &clsid) == S_OK &&
            same_guid(&clsid, &clsid_shell_link) &&
            file->lpVtbl->GetCurFile(file, &current) == S_OK && current != 0;
    if (current != 0) {
        CoTaskMemFree(current);
    }
    right = right &&
            link->lpVtbl->GetPath(link, text, sizeof(text), &found, SLGP_SHORTPATH) == S_OK &&
            same_text_any_case(text, made_case->target) && found.nFileSizeLow == made_case->size &&
            found.dwFileAttributes == 0x20;
    right = right && link->lpVtbl->GetArguments(link, text, sizeof(text)) == S_OK &&
            same_text(text, made_case->arguments);
    right = right && link->lpVtbl->GetWorkingDirectory(link, text, sizeof(text)) == S_OK &&
            same_text(text, made_case->working);
    right = right && link->lpVtbl->GetIconLocation(link, text, sizeof(text), &icon) == S_OK &&
            text[0] == '\0' && icon == 0;
    right = right && link->lpVtbl->GetHotkey(link, &hot_key) == S_OK && hot_key == 0 &&
            link->lpVtbl->GetShowCmd(link, &show) == S_OK && show == 1;
    if (file != 0) {
        (void) file->lpVtbl->Release(file);
    }
    (void) link->lpVtbl->Release(link);

    return right;
}

/*
 * A show command and a hot key other than the helper's: written into the
 * header (the show command's DWORD at 3Ch, the hot key's WORD at 40h) and
 * given back by a link loaded from it.
 */
static int fields_right(void)
{
    static const char name[] = GROUP "\\Fields.lnk";
    IShellLinkA *link = new_link();
    IPersistFile *file = 0;
    unsigned short hot_key = 0;
    int show = 0;
    int right;

    if (link == 0) {
        return 0;
    }
    right = link->lpVtbl->SetPath(link, cases[0].target) == S_OK &&
            link->lpVtbl->SetShowCmd(link, SW_SHOWMAXIMIZED) == S_OK &&
            link->lpVtbl->SetHotkey(link, FIELDS_HOT_KEY) == S_OK &&
            link->lpVtbl->QueryInterface(link, &iid_persist_file, (void **) &file) == S_OK &&
            file->lpVtbl->Save(file, wide_of(name), 0) == S_OK;
    if (file != 0) {
        (void) file->lpVtbl->Release(file);
    }
    (void) link->lpVtbl->Release(link);
    if (!right || read_link(name) < 0x4CUL || read32(bytes + 0x3C) != (unsigned long) SW_SHOWMAXIMIZED ||
        (unsigned int) (bytes[0x40] | (bytes[0x41] << 8)) != FIELDS_HOT_KEY) {
        return 0;
    }

    link = new_link();
    file = 0;
    right = link != 0 &&
            link->lpVtbl->QueryInterface(link, &iid_persist_file, (void **) &file) == S_OK &&
            file->lpVtbl->Load(file, wide_of(name), 0) == S_OK &&
            link->lpVtbl->GetShowCmd(link, &show) == S_OK && show == SW_SHOWMAXIMIZED &&
            link->lpVtbl->GetHotkey(link, &hot_key) == S_OK &&
            hot_key == (unsigned short) FIELDS_HOT_KEY;
    if (file != 0) {
        (void) file->lpVtbl->Release(file);
    }
    if (link != 0) {
        (void) link->lpVtbl->Release(link);
    }

    return right;
}

/* The helper's Resolve: the target is there, then it is gone. */
static int resolve_right(void)
{
    IShellLinkA *link = new_link();
    IPersistFile *file = 0;
    int right;

    if (link == 0) {
        return 0;
    }
    right = link->lpVtbl->QueryInterface(link, &iid_persist_file, (void **) &file) == S_OK &&
            file->lpVtbl->Load(file, wide_of(cases[2].link), 0) == S_OK &&
            link->lpVtbl->Resolve(link, 0, SLR_NO_UI_3000) == S_OK &&
            DeleteFileA(cases[2].target) &&
            link->lpVtbl->Resolve(link, 0, SLR_NO_UI_3000) == S_FALSE;
    if (file != 0) {
        (void) file->lpVtbl->Release(file);
    }
    (void) link->lpVtbl->Release(link);

    return right;
}

/*
 * One object answers for both interfaces; no aggregation, no local server;
 * Save with no name before any file, Load of a file that is not there and
 * of one that is not a link.
 */
static int refusals_right(void)
{
    IShellLinkA *link = new_link();
    IPersistFile *file = 0;
    void *unknown = 0;
    void *other = 0;
    int right;

    if (link == 0) {
        return 0;
    }
    right = link->lpVtbl->QueryInterface(link, &iid_unknown, &unknown) == S_OK &&
            unknown == (void *) link &&
            link->lpVtbl->QueryInterface(link, &iid_persist_file, (void **) &file) == S_OK &&
            file->lpVtbl->QueryInterface(file, &iid_unknown, &other) == S_OK && other == unknown;
    right = right && file->lpVtbl->Save(file, 0, 0) == E_INVALIDARG &&
            file->lpVtbl->Load(file, wide_of("C:\\LINKTEST\\NONE.LNK"), 0) == STG_E_FILENOTFOUND &&
            file->lpVtbl->Load(file, wide_of(cases[0].target), 0) == E_FAIL;
    if (other != 0) {
        (void) ((IShellLinkA *) other)->lpVtbl->Release((IShellLinkA *) other);
    }
    if (unknown != 0) {
        (void) ((IShellLinkA *) unknown)->lpVtbl->Release((IShellLinkA *) unknown);
    }
    if (file != 0) {
        (void) file->lpVtbl->Release(file);
    }
    (void) link->lpVtbl->Release(link);
    other = (void *) 1;
    right = right &&
            CoCreateInstance(&clsid_shell_link, (void *) &other, CLSCTX_INPROC_SERVER,
                             &iid_unknown, &other) == CLASS_E_NOAGGREGATION &&
            other == 0;
    other = (void *) 1;

    return right &&
           CoCreateInstance(&clsid_shell_link, 0, CLSCTX_LOCAL_SERVER, &iid_shell_link_a,
                            &other) == REGDB_E_CLASSNOTREG &&
           other == 0;
}

/*
 * A link saved through a name with "." in it, as an installer named its Start
 * menu links on Windows 95: the file where the name leads, its relative path
 * counted from the folder as named, the "." one ".." more.
 */
static int dot_right(void)
{
    static const char named[] = "C:\\WINDOWS\\Start Menu\\Programs\\.\\Link Group\\Dot.lnk";
    static const char relative[] = "..\\..\\..\\..\\LINKNOTE.EXE";
    IShellLinkA *link = new_link();
    IPersistFile *file = 0;
    unsigned long size;
    unsigned long at = 0x4C;
    int right;

    if (link == 0) {
        return 0;
    }
    right = link->lpVtbl->SetPath(link, cases[1].given) == S_OK &&
            link->lpVtbl->SetWorkingDirectory(link, cases[1].working) == S_OK &&
            link->lpVtbl->QueryInterface(link, &iid_persist_file, (void **) &file) == S_OK &&
            file->lpVtbl->Save(file, wide_of(named), 0) == S_OK;
    if (file != 0) {
        (void) file->lpVtbl->Release(file);
    }
    (void) link->lpVtbl->Release(link);
    size = right ? read_link(GROUP "\\Dot.lnk") : 0;
    if (size < at + 2) {
        return 0;
    }
    at += 2 + (bytes[at] | (bytes[at + 1] << 8));
    at += read32(bytes + at);

    return at + 2 <= size && same_counted(bytes + at, relative);
}

/*
 * A link given no working directory, as an installer's uninstall link on
 * Windows 95: none written (no 10h flag), the arguments straight after the
 * relative path (a target still there, so named as the file system names it).
 */
static int no_working_right(void)
{
    static const char name[] = GROUP "\\Bare.lnk";
    IShellLinkA *link = new_link();
    IPersistFile *file = 0;
    unsigned long size;
    unsigned long at = 0x4C;
    int right;

    if (link == 0) {
        return 0;
    }
    right = link->lpVtbl->SetPath(link, cases[1].given) == S_OK &&
            link->lpVtbl->SetWorkingDirectory(link, "") == S_OK &&
            link->lpVtbl->SetArguments(link, cases[1].arguments) == S_OK &&
            link->lpVtbl->QueryInterface(link, &iid_persist_file, (void **) &file) == S_OK &&
            file->lpVtbl->Save(file, wide_of(name), 0) == S_OK;
    if (file != 0) {
        (void) file->lpVtbl->Release(file);
    }
    (void) link->lpVtbl->Release(link);
    size = right ? read_link(name) : 0;
    if (size < at + 2 || read32(bytes + 0x14) != 0x2BUL) {
        return 0;
    }
    at += 2 + (bytes[at] | (bytes[at + 1] << 8));
    at += read32(bytes + at);
    if (at + 2 > size || !same_counted(bytes + at, cases[1].relative)) {
        return 0;
    }
    at += 2 + app_strlen(cases[1].relative);

    return at + 2 <= size && same_counted(bytes + at, cases[1].arguments);
}

/* SetDescription's text in the link, counted before the relative path, and loaded back. */
static int description_right(void)
{
    static const char words[] = "Views the test's files";
    static const char name[] = GROUP "\\Described.lnk";
    IShellLinkA *link = new_link();
    IPersistFile *file = 0;
    unsigned long size;
    unsigned long at = 0x4C;
    int right;

    if (link == 0) {
        return 0;
    }
    right = link->lpVtbl->SetPath(link, cases[0].target) == S_OK &&
            link->lpVtbl->SetDescription(link, words) == S_OK &&
            link->lpVtbl->SetWorkingDirectory(link, cases[0].working) == S_OK &&
            link->lpVtbl->QueryInterface(link, &iid_persist_file, (void **) &file) == S_OK &&
            file->lpVtbl->Save(file, wide_of(name), 0) == S_OK;
    if (file != 0) {
        (void) file->lpVtbl->Release(file);
    }
    (void) link->lpVtbl->Release(link);
    size = right ? read_link(name) : 0;
    if (size < at + 2 || read32(bytes + 0x14) != 0x1FUL) {
        return 0;
    }
    at += 2 + (bytes[at] | (bytes[at + 1] << 8));
    at += read32(bytes + at);
    if (at + 2 > size || !same_counted(bytes + at, words)) {
        return 0;
    }
    at += 2 + app_strlen(words);
    if (!same_counted(bytes + at, cases[0].relative)) {
        return 0;
    }

    link = new_link();
    file = 0;
    right = link != 0 &&
            link->lpVtbl->QueryInterface(link, &iid_persist_file, (void **) &file) == S_OK &&
            file->lpVtbl->Load(file, wide_of(name), 0) == S_OK &&
            link->lpVtbl->GetDescription(link, text, sizeof(text)) == S_OK &&
            same_text(text, words);
    if (file != 0) {
        (void) file->lpVtbl->Release(file);
    }
    if (link != 0) {
        (void) link->lpVtbl->Release(link);
    }

    return right;
}

/* The class is SHELL32.DLL's: served while the registry names it, by any folder or case. */
static int server_right(void)
{
    IShellLinkA *link;
    int right;

    if (RegSetValueA(HKEY_CLASSES_ROOT, SERVER_KEY, REG_SZ, "other.dll", 9) != 0) {
        return 0;
    }
    link = new_link();
    right = link == 0;
    if (link != 0) {
        (void) link->lpVtbl->Release(link);
    }
    if (RegSetValueA(HKEY_CLASSES_ROOT, SERVER_KEY, REG_SZ, "C:\\WINDOWS\\SYSTEM\\SHELL32.DLL",
                     30) != 0) {
        return 0;
    }
    link = new_link();
    right = right && link != 0;
    if (link != 0) {
        (void) link->lpVtbl->Release(link);
    }

    return right;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    int all_made = 1;
    int all_bytes = 1;
    int all_loaded = 1;

    (void) CreateDirectoryA("C:\\WINDOWS", 0);
    (void) CreateDirectoryA("C:\\LINKTEST", 0);
    (void) CreateDirectoryA("C:\\LINKTEST\\READER", 0);
    (void) CreateDirectoryA("C:\\WINDOWS\\Start Menu", 0);
    (void) CreateDirectoryA("C:\\WINDOWS\\Start Menu\\Programs", 0);
    (void) CreateDirectoryA(GROUP, 0);
    for (unsigned long index = 0; index < CASES; index++) {
        if (!make_file(cases[index].target, cases[index].size)) {
            ExitProcess(APP_CHECKS_STATUS(0));
        }
    }
    if (CoInitialize(0) != S_OK) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    for (unsigned long index = 0; index < CASES; index++) {
        all_made = all_made && made(&cases[index]);
        all_bytes = all_bytes && all_made && bytes_right(&cases[index]);
        all_loaded = all_loaded && all_made && loaded_right(&cases[index]);
    }
    if (all_made) {
        checks |= APP_SHELL_LINK_MADE;
    }
    if (all_bytes) {
        checks |= APP_SHELL_LINK_BYTES;
    }
    if (all_loaded && fields_right()) {
        checks |= APP_SHELL_LINK_LOADED;
    }
    if (resolve_right()) {
        checks |= APP_SHELL_LINK_RESOLVE;
    }
    if (refusals_right()) {
        checks |= APP_SHELL_LINK_REFUSED;
    }
    if (server_right()) {
        checks |= APP_SHELL_LINK_SERVER;
    }
    if (description_right()) {
        checks |= APP_SHELL_LINK_DESCRIPTION;
    }
    if (dot_right()) {
        checks |= APP_SHELL_LINK_DOT;
    }
    if (no_working_right()) {
        checks |= APP_SHELL_LINK_NO_WORKING;
    }
    CoUninitialize();

    ExitProcess(APP_CHECKS_STATUS(checks));
}
