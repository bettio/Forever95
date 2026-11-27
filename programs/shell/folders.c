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
 * Which folders have a window, and opening one (ADR-227). Each window has a
 * thread of its own, as Explorer's have (17 windows on 17 threads, R11:2404),
 * and a folder has one window however it is spelt: by case, by its 8.3 name,
 * with a trailing backslash; C:\ and My Computer's (C:) are one (SW19, SW20).
 * Opened again, its window comes to the front, restored if it was minimized
 * (SW19:5-20). A folder is known by its 8.3 path in capitals; My Computer and
 * the Recycle Bin by names of their own. The kernel's SHELL32 hands the shell
 * the folders programs open with ShellExecuteA (ADR-228), and the desktop's
 * icons and a window's own items open the rest.
 */

#include "shell.h"

#include "folder.h"

/* As many as the threads a process may have, less the shell's and its watcher's (PROVISIONAL). */
#define FOLDERS_MAX 30
/* A folder window's thread's stack: what the views and the boxes need. */
#define FOLDER_STACK 65536UL
/* How long CreateGroup's opener waits for the window it asked for (PROVISIONAL). */
#define MADE_WAIT_MS 5000UL
/* What the kernel's SHELL32 sends the desktop (ADR-228): a folder to open, a change. */
#define COPYDATA_OPEN_FOLDER 2UL
#define COPYDATA_CHANGE 3UL

typedef struct
{
    BOOL used;
    char key[MAX_PATH];
    HWND window;
} FolderSlot;

static FolderSlot slots[FOLDERS_MAX];
static CRITICAL_SECTION lock;
static HINSTANCE folders_instance;

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

/*
 * The name a folder is known by: My Computer's and the bin's own, else the
 * folder's 8.3 path in capitals with no trailing backslash but a root's.
 * FALSE when the folder is not there.
 */
static BOOL key_of(const char *path, char key[MAX_PATH])
{
    char full[MAX_PATH];
    char *part = 0;
    int length;

    if (lstrcmpiA(path, FOLDER_DRIVES) == 0 || lstrcmpiA(path, FOLDER_BIN) == 0) {
        lstrcpynA(key, path, MAX_PATH);
        CharUpperA(key);
        return TRUE;
    }
    if (GetFullPathNameA(path, MAX_PATH, full, &part) == 0) {
        return FALSE;
    }
    length = text_length(full);
    if (length > 3 && full[length - 1] == '\\') {
        full[length - 1] = '\0';
    }

    DWORD attributes = GetFileAttributesA(full);

    if (attributes == 0xFFFFFFFFUL || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        return FALSE;
    }
    if (GetShortPathNameA(full, key, MAX_PATH) == 0) {
        lstrcpynA(key, full, MAX_PATH);
    }
    CharUpperA(key);

    return TRUE;
}

static FolderSlot *slot_of(const char *key)
{
    for (int index = 0; index < FOLDERS_MAX; index++) {
        if (slots[index].used && lstrcmpiA(slots[index].key, key) == 0) {
            return &slots[index];
        }
    }

    return 0;
}

/* Its window to the front, restored if minimized, and active (SW19:5-20, 83-87). */
static void bring_up(HWND window)
{
    if (IsIconic(window)) {
        ShowWindow(window, SW_RESTORE);
    }
    SetForegroundWindow(window);
}

static DWORD WINAPI folder_thread(void *parameter)
{
    FolderOpen *open = (FolderOpen *) parameter;
    HWND window = folder_window_make(folders_instance, open);

    EnterCriticalSection(&lock);

    FolderSlot *slot = slot_of(open->key);

    if (slot != 0) {
        if (window != 0) {
            slot->window = window;
        } else {
            slot->used = FALSE;
        }
    }
    LeaveCriticalSection(&lock);
    if (open->made != 0) {
        SetEvent(open->made);
    }
    if (window != 0) {
        folder_window_loop(window);
    }

    EnterCriticalSection(&lock);
    slot = slot_of(open->key);
    if (slot != 0 && slot->window == window) {
        slot->used = FALSE;
        slot->window = 0;
    }
    LeaveCriticalSection(&lock);
    HeapFree(GetProcessHeap(), 0, open);

    return 0;
}

/*
 * The caller's thread answers what is sent to it while it waits for the new
 * window: the folder's thread may send to the desktop or the taskbar as its
 * window is made.
 */
static void wait_answering(HANDLE made)
{
    DWORD started = GetTickCount();

    while (GetTickCount() - started < MADE_WAIT_MS) {
        MSG message;

        if (MsgWaitForMultipleObjects(1, &made, FALSE, MADE_WAIT_MS, QS_SENDMESSAGE) ==
            WAIT_OBJECT_0) {
            return;
        }
        PeekMessageA(&message, 0, 0, 0, PM_NOREMOVE);
    }
}

HWND shell_folders_window(const char *path)
{
    char key[MAX_PATH];
    HWND window = 0;

    if (!key_of(path, key)) {
        return 0;
    }
    EnterCriticalSection(&lock);

    FolderSlot *slot = slot_of(key);

    if (slot != 0) {
        window = slot->window;
    }
    LeaveCriticalSection(&lock);

    return window;
}

BOOL shell_folders_open(const char *path, int show, BOOL wait)
{
    char key[MAX_PATH];
    FolderSlot *slot;
    FolderOpen *open;
    DWORD id = 0;

    if (!key_of(path, key)) {
        return FALSE;
    }
    EnterCriticalSection(&lock);
    slot = slot_of(key);
    if (slot != 0) {
        HWND window = slot->window;

        LeaveCriticalSection(&lock);
        if (window != 0) {
            bring_up(window);
        }
        return TRUE;
    }
    for (int index = 0; index < FOLDERS_MAX && slot == 0; index++) {
        if (!slots[index].used) {
            slot = &slots[index];
        }
    }
    if (slot == 0) {
        LeaveCriticalSection(&lock);
        return FALSE;
    }
    slot->used = TRUE;
    slot->window = 0;
    lstrcpynA(slot->key, key, MAX_PATH);
    LeaveCriticalSection(&lock);

    open = HeapAlloc(GetProcessHeap(), 0, sizeof(FolderOpen));
    if (open == 0) {
        EnterCriticalSection(&lock);
        slot->used = FALSE;
        LeaveCriticalSection(&lock);
        return FALSE;
    }
    lstrcpynA(open->key, key, MAX_PATH);
    lstrcpynA(open->path, path, MAX_PATH);
    open->show = show;
    open->made = wait ? CreateEventA(0, TRUE, FALSE, 0) : 0;

    HANDLE made = open->made;
    HANDLE thread = CreateThread(0, FOLDER_STACK, folder_thread, open, 0, &id);

    if (thread == 0) {
        EnterCriticalSection(&lock);
        slot->used = FALSE;
        LeaveCriticalSection(&lock);
        if (made != 0) {
            CloseHandle(made);
        }
        HeapFree(GetProcessHeap(), 0, open);
        return FALSE;
    }
    CloseHandle(thread);
    if (made != 0) {
        wait_answering(made);
        CloseHandle(made);
    }

    return TRUE;
}

/* The key of the folder that holds @p path, or of @p path itself; FALSE for none. */
static BOOL folder_key_of(const char *path, BOOL itself, char key[MAX_PATH])
{
    char parent[MAX_PATH];
    int length = text_length(path);

    if (itself || length == 0) {
        return length != 0 && key_of(path, key);
    }
    lstrcpynA(parent, path, MAX_PATH);
    while (length > 0 && parent[length - 1] != '\\') {
        length--;
    }
    if (length == 0) {
        return FALSE;
    }
    parent[length > 3 ? length - 1 : length] = '\0';

    return key_of(parent, key);
}

/*
 * SHChangeNotify's change (ADR-228): handed to the windows of the folders
 * that hold its items, or are its item, each looking at it on its own
 * thread (98N2:10-15).
 */
static LRESULT folders_changed(const COPYDATASTRUCT *copy)
{
    const DWORD *words = (const DWORD *) copy->lpData;
    const char *paths = (const char *) copy->lpData + 2 * sizeof(DWORD);
    DWORD size = copy->cbData > 2 * sizeof(DWORD) ? copy->cbData - 2 * sizeof(DWORD) : 0;
    FolderChange change;
    char keys[3][MAX_PATH];
    int first;

    if (size == 0 || paths[size - 1] != '\0' || (words[1] & 0xFFUL) != 1UL) {
        return 0;
    }
    first = text_length(paths) + 1;
    change.event = words[0];
    lstrcpynA(change.path, paths, MAX_PATH);
    lstrcpynA(change.other, (DWORD) first < size ? paths + first : "", MAX_PATH);
    if (!folder_key_of(change.path, FALSE, keys[0])) {
        keys[0][0] = '\0';
    }
    if (!folder_key_of(change.other, FALSE, keys[1])) {
        keys[1][0] = '\0';
    }
    if (!folder_key_of(change.path, TRUE, keys[2])) {
        keys[2][0] = '\0';
    }
    EnterCriticalSection(&lock);
    for (int index = 0; index < FOLDERS_MAX; index++) {
        FolderSlot *slot = &slots[index];
        BOOL holds = FALSE;

        for (int key = 0; key < 3 && slot->used && slot->window != 0; key++) {
            holds = holds || (keys[key][0] != '\0' && lstrcmpiA(slot->key, keys[key]) == 0);
        }
        if (holds) {
            folder_window_told(slot->window, &change);
        }
    }
    LeaveCriticalSection(&lock);

    return TRUE;
}

/*
 * What SHELL32 hands the shell (ADR-228): ShellExecuteA's folder, the show
 * command then the path; or SHChangeNotify's change.
 */
LRESULT shell_folders_copydata(const COPYDATASTRUCT *copy)
{
    const DWORD *words = (const DWORD *) copy->lpData;
    const char *path = (const char *) copy->lpData + sizeof(DWORD);

    if (copy->dwData == COPYDATA_CHANGE) {
        return folders_changed(copy);
    }
    if (copy->dwData != COPYDATA_OPEN_FOLDER || copy->cbData <= sizeof(DWORD) ||
        path[copy->cbData - sizeof(DWORD) - 1] != '\0') {
        return 0;
    }

    return shell_folders_open(path, (int) words[0], FALSE) ? TRUE : FALSE;
}

BOOL shell_folders_start(HINSTANCE instance)
{
    folders_instance = instance;
    InitializeCriticalSection(&lock);
    shell_icons_start();
    folder_streams_start();

    return folder_window_register(instance);
}
