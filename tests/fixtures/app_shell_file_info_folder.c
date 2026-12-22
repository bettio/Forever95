/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SHGetFileInfoA for a folder whose path ends in a backslash, as a picture
 * viewer asks for the names its folder tree starts with. On Windows 95 the
 * backslash adds no item to a path (Q113PARS, windows_slash), so the folder is
 * named as it is without one. Given the file's attributes, the path is only
 * read, and what follows its last backslash is the name: nothing (Q86FIND, gft
 * root). One line a path.
 */

#include "app_support.h"

#define SHGFI_USEFILEATTRIBUTES 0x00000010U
#define SHGFI_DISPLAYNAME 0x00000200U
#define SHGFI_TYPENAME 0x00000400U

#define FILE_ATTRIBUTE_DIRECTORY 0x00000010UL

typedef struct
{
    void *hIcon;
    int iIcon;
    unsigned long dwAttributes;
    char szDisplayName[260];
    char szTypeName[80];
} SHFILEINFOA;

__declspec(dllimport) unsigned long __stdcall SHGetFileInfoA(const char *pszPath,
                                                            unsigned long dwFileAttributes,
                                                            SHFILEINFOA *psfi,
                                                            unsigned int cbFileInfo,
                                                            unsigned int uFlags);

static SHFILEINFOA info;
static char line[512];
static unsigned long used;

static void put(const char *text)
{
    while (*text != '\0' && used < sizeof(line) - 1) {
        line[used++] = *text++;
    }
}

static void show(const char *path, unsigned long attributes, unsigned int flags)
{
    unsigned long written;
    unsigned long answer;

    used = 0;
    info.szDisplayName[0] = '?';
    info.szDisplayName[1] = '\0';
    info.szTypeName[0] = '?';
    info.szTypeName[1] = '\0';
    answer = SHGetFileInfoA(path, attributes, &info, sizeof(info),
                            flags | SHGFI_DISPLAYNAME | SHGFI_TYPENAME);
    put(path);
    put(attributes != 0 ? " as a folder" : "");
    put(answer != 0 ? " <" : " refused <");
    put(info.szDisplayName);
    put("> <");
    put(info.szTypeName);
    put(">\r\n");
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
}

void mainCRTStartup(void)
{
    show("C:\\FOLD", 0, 0);
    show("C:\\FOLD\\", 0, 0);
    show("C:\\FOLD\\Sub Folder\\", 0, 0);
    show("C:\\WINDOWS\\Desktop\\", 0, 0);
    show("C:\\NOWHERE\\", 0, 0);
    show("C:\\", 0, 0);
    show("C:\\FOLD", FILE_ATTRIBUTE_DIRECTORY, SHGFI_USEFILEATTRIBUTES);
    show("C:\\FOLD\\", FILE_ATTRIBUTE_DIRECTORY, SHGFI_USEFILEATTRIBUTES);

    ExitProcess(0);
}
