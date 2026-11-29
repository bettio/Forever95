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
 * Changing a folder's files, as the desktop and the folder windows both do
 * (ADR-227; specs/win95-explorer-measured.md, "Rename, new items and
 * selection"): a new folder or text document under the first free name, a
 * rename refused with Windows 95's three boxes, and deleting into the
 * Recycle Bin or for good through SHFileOperationA, which asks first.
 */

#include "shell.h"

#include "fileops.h"

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

BOOL fileops_join(char *out, const char *folder, const char *name)
{
    int length = text_length(folder);

    if (length + 1 + text_length(name) + 1 > MAX_PATH) {
        return FALSE;
    }
    lstrcpynA(out, folder, MAX_PATH);
    if (length == 0 || out[length - 1] != '\\') {
        out[length++] = '\\';
    }
    lstrcpynA(out + length, name, MAX_PATH - length);

    return TRUE;
}

/* A name the folder does not have yet: @p base, then "@p base (2)" and on. */
static BOOL fresh_name(const char *folder, const char *base, const char *extension, char *name)
{
    char path[MAX_PATH];

    for (int number = 1; number < 100; number++) {
        if (number == 1) {
            wsprintfA(name, "%s%s", base, extension);
        } else {
            wsprintfA(name, "%s (%d)%s", base, number, extension);
        }
        if (fileops_join(path, folder, name) && GetFileAttributesA(path) == 0xFFFFFFFFUL) {
            return TRUE;
        }
    }

    return FALSE;
}

BOOL fileops_make_new(const char *folder, BOOL make_folder, char name[MAX_PATH])
{
    char path[MAX_PATH];

    if (folder[0] == '\0' ||
        !fresh_name(folder, make_folder ? "New Folder" : "New Text Document",
                    make_folder ? "" : ".txt", name) ||
        !fileops_join(path, folder, name)) {
        return FALSE;
    }
    if (make_folder) {
        return CreateDirectoryA(path, 0);
    }

    HANDLE made = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, 0);

    if (made == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    CloseHandle(made);

    return TRUE;
}

fileops_rename_t fileops_rename(HWND owner, const char *folder, const char *name, const char *shown,
                                const char *typed, char renamed[MAX_PATH])
{
    static const char forbidden[] = "\\/:*?\"<>|";
    int shown_length = text_length(shown);
    const char *hidden = name + shown_length;
    char from[MAX_PATH];
    char to[MAX_PATH];
    char text[MAX_PATH + 160];

    /* Explorer's boxes come to the foreground (SHOTSW7's W34, W35; SHOTSW15's W38). */
    if (typed[0] == '\0') {
        MessageBoxA(owner, "You must type a filename.", "Rename",
                    MB_OK | MB_ICONSTOP | MB_SETFOREGROUND);
        return FileopsRefused;
    }
    for (int index = 0; typed[index] != '\0'; index++) {
        for (int bad = 0; forbidden[bad] != '\0'; bad++) {
            if (typed[index] == forbidden[bad]) {
                MessageBoxA(owner,
                            "A filename cannot contain any of the following characters:\n"
                            "\t\\ / : * ? \" < > |",
                            "Rename", MB_OK | MB_ICONSTOP | MB_SETFOREGROUND);
                return FileopsRefused;
            }
        }
    }

    /* A registered extension the label hides goes back on (SW15:69-71). */
    if (text_length(name) <= shown_length || hidden[0] != '.') {
        hidden = "";
    }
    wsprintfA(renamed, "%s%s", typed, hidden);
    if (!fileops_join(from, folder, name) || !fileops_join(to, folder, renamed)) {
        return FileopsFailed;
    }
    if (lstrcmpiA(from, to) != 0 && GetFileAttributesA(to) != 0xFFFFFFFFUL) {
        wsprintfA(text,
                  "Cannot rename %s: A file with the name you specified already exists. Specify "
                  "a different filename.",
                  shown);
        MessageBoxA(owner, text, "Error Renaming File", MB_OK | MB_ICONSTOP | MB_SETFOREGROUND);
        return FileopsRefused;
    }

    return MoveFileA(from, to) ? FileopsRenamed : FileopsFailed;
}

BOOL fileops_delete(HWND owner, const char *folder, const char *const *names, int count,
                    BOOL for_good)
{
    SHFILEOPSTRUCTA operation;
    char *from;
    int size = 1;
    int at = 0;
    int result;

    for (int index = 0; index < count; index++) {
        size += text_length(folder) + 1 + text_length(names[index]) + 1;
    }
    from = HeapAlloc(GetProcessHeap(), 0, (DWORD) size);
    if (from == 0 || count == 0) {
        if (from != 0) {
            HeapFree(GetProcessHeap(), 0, from);
        }
        return FALSE;
    }
    for (int index = 0; index < count; index++) {
        if (fileops_join(from + at, folder, names[index])) {
            at += text_length(from + at) + 1;
        }
    }
    from[at] = '\0';
    operation.hwnd = owner;
    operation.wFunc = FO_DELETE;
    operation.pFrom = from;
    operation.pTo = 0;
    operation.fFlags = for_good ? 0 : FOF_ALLOWUNDO;
    operation.fAnyOperationsAborted = FALSE;
    operation.hNameMappings = 0;
    operation.lpszProgressTitle = 0;
    result = SHFileOperationA(&operation);
    HeapFree(GetProcessHeap(), 0, from);

    return result == 0 && !operation.fAnyOperationsAborted;
}
