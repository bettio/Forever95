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
 * Program Manager's DDE, which Windows 95's Explorer serves and installers
 * use to make their groups (ADR-230; win95-winrar-measured.md §10): raw DDE
 * on Progman, the desktop's window, with a window of its own for each
 * partner that initiates PROGMAN. A group is a folder of the Start menu's
 * Programs and an item a shortcut in it.
 *
 * Executes: CreateGroup makes the group's folder and opens its window before
 * answering, an existing one nothing; ShowGroup opens it as its show command
 * says (0 hidden, 1 normal, 2 and 7 minimized, 3 maximized, each in front; 6
 * minimized behind; 4, 5 and 8 nothing, PROVISIONAL); AddItem, nine arguments at
 * most, writes its shortcut in the last group named, through the kernel's
 * private call (the command line's first word the target, its rest the
 * arguments, the icon, the folder, the hot key, show 7 for "minimized");
 * DeleteItem and ReplaceItem delete the shortcut for good; DeleteGroup the
 * folder and its shortcuts; ExitProgman is acknowledged and does nothing;
 * Reload and anything else are refused. Requests: "Groups" lists the
 * groups, a group's name its folder and items, CR LF after each line.
 */

#include "shell.h"

#include "fileops.h"
#include "folder.h"
#include "link_read.h"
#include "progman_parse.h"

#define PROGMAN_CLASS "ProgmanDdeServer"
#define PROGMAN_NAME "PROGMAN"
#define PROGRAMS_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Shell Folders"
#define CSIDL_PROGRAMS 0x0002
#define SHELL_ITEM_LINK 0xF01DUL
#define ADDITEM_ARGUMENTS_MAX 9
#define ANSWER_MAX 8192
/* DDEDATA's flags: fResponse and fRelease (the client frees the block). */
#define DATA_FLAGS 0x3000U
#define LINK_BYTES_MAX 4096

/* What AddItem hands the kernel (ADR-230): five paths, the icon's index, the show and hot key. */
typedef struct
{
    char link[MAX_PATH];
    char target[MAX_PATH];
    char arguments[MAX_PATH];
    char working[MAX_PATH];
    char icon[MAX_PATH];
    LONG icon_index;
    DWORD show;
    DWORD hot_key;
} ItemLinkRequest;

/* A conversation's state, in its window's extra bytes: the group AddItem adds to. */
typedef struct
{
    HWND client;
    char group[MAX_PATH];
} Conversation;

static HINSTANCE progman_instance;
static ProgmanCommand command;

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static DWORD private_call(DWORD id, DWORD first, DWORD second)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(first), "+d"(second) : : "memory");

    return id;
}

/* The Start menu's Programs folder, as SHELL32 names it. */
static BOOL programs_folder(char out[MAX_PATH])
{
    void *list = 0;

    out[0] = '\0';
    if (SHGetSpecialFolderLocation(0, CSIDL_PROGRAMS, &list) != 0 || list == 0) {
        return FALSE;
    }
    SHGetPathFromIDListA(list, out);
    SHFree(list);

    return out[0] != '\0';
}

static BOOL group_folder(const char *name, char out[MAX_PATH])
{
    char programs[MAX_PATH];

    return name[0] != '\0' && programs_folder(programs) && fileops_join(out, programs, name);
}

static BOOL is_folder(const char *path)
{
    DWORD attributes = GetFileAttributesA(path);

    return attributes != 0xFFFFFFFFUL && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

/* CreateGroup: a new group's folder made and its window open before the answer (98P2:18-24). */
static BOOL create_group(Conversation *talk)
{
    char folder[MAX_PATH];

    if (command.count < 1 || !group_folder(command.arguments[0], folder)) {
        return FALSE;
    }
    lstrcpynA(talk->group, folder, MAX_PATH);
    if (is_folder(folder)) {
        return TRUE;
    }

    return CreateDirectoryA(folder, 0) && shell_folders_open(folder, SW_SHOWNORMAL, TRUE);
}

/* ShowGroup: the group's window as its show command says (98P3:8-28). */
static BOOL show_group(Conversation *talk)
{
    char folder[MAX_PATH];
    int show = progman_number(&command, 1, SW_SHOWNORMAL);

    if (command.count < 2 || !group_folder(command.arguments[0], folder) || !is_folder(folder)) {
        return FALSE;
    }
    lstrcpynA(talk->group, folder, MAX_PATH);
    if (show == 4 || show == 5 || show == 8) {
        return TRUE;
    }
    if (!shell_folders_open(folder, show, TRUE)) {
        return FALSE;
    }

    /* In front even hidden or minimized, but for 6, whose minimizing hands it on (98P3:8-28). */
    HWND window = shell_folders_window(folder);

    if (window != 0 && show != 6) {
        SetForegroundWindow(window);
    }

    return TRUE;
}

/*
 * The command line's target and arguments: in quotes, all of it is the target
 * (98P2:145-162, "Q98 Long"); else its first word, the rest the arguments,
 * even when that cuts a long path at its first space ("Q98 Long2").
 */
static void split_command(const char *line, BOOL quoted, char *target, char *rest)
{
    int at = 0;
    int length = 0;

    if (quoted) {
        lstrcpynA(target, line, MAX_PATH);
        rest[0] = '\0';
        return;
    }
    while (line[at] == ' ') {
        at++;
    }
    while (line[at] != '\0' && line[at] != ' ') {
        if (length + 1 < MAX_PATH) {
            target[length++] = line[at];
        }
        at++;
    }
    target[length] = '\0';
    while (line[at] == ' ') {
        at++;
    }
    lstrcpynA(rest, line + at, MAX_PATH);
}

/* An item's name when none is given: the target's file name without its extension. */
static void name_of(const char *target, char *out)
{
    const char *name = target;
    int length;

    for (const char *at = target; *at != '\0'; at++) {
        if (*at == '\\') {
            name = at + 1;
        }
    }
    lstrcpynA(out, name, MAX_PATH);
    for (length = text_length(out); length > 0; length--) {
        if (out[length - 1] == '.') {
            out[length - 1] = '\0';
            break;
        }
    }
}

/*
 * AddItem(command line, name, icon file, icon index, x, y, folder, hot key,
 * minimized): its shortcut in the conversation's group; ten arguments are
 * refused whole (98P2:25-27).
 */
static BOOL add_item(Conversation *talk)
{
    static ItemLinkRequest request;
    char name[MAX_PATH];
    char file[MAX_PATH];
    char *fill = (char *) &request;

    if (command.count < 1 || command.count > ADDITEM_ARGUMENTS_MAX || talk->group[0] == '\0') {
        return FALSE;
    }
    for (unsigned at = 0; at < sizeof(request); at++) {
        fill[at] = 0;
    }
    split_command(command.arguments[0], command.quoted[0], request.target, request.arguments);
    if (command.count >= 2 && command.given[1]) {
        lstrcpynA(name, command.arguments[1], MAX_PATH);
    } else {
        name_of(request.target, name);
    }
    wsprintfA(file, "%s.lnk", name);
    if (!fileops_join(request.link, talk->group, file)) {
        return FALSE;
    }
    if (command.count >= 3 && command.given[2]) {
        lstrcpynA(request.icon, command.arguments[2], MAX_PATH);
    }
    request.icon_index = progman_number(&command, 3, 0);
    if (command.count >= 7 && command.given[6]) {
        lstrcpynA(request.working, command.arguments[6], MAX_PATH);
    }
    request.hot_key = (DWORD) progman_number(&command, 7, 0);
    request.show = progman_number(&command, 8, 0) != 0 ? 7 : 1;

    return private_call(SHELL_ITEM_LINK, (DWORD) &request, 0) == 0;
}

/* DeleteItem and ReplaceItem: the shortcut gone for good, not binned (98P2:207-226). */
static BOOL delete_item(const Conversation *talk)
{
    char file[MAX_PATH];
    char path[MAX_PATH];

    if (command.count < 1 || talk->group[0] == '\0') {
        return FALSE;
    }
    wsprintfA(file, "%s.lnk", command.arguments[0]);

    return fileops_join(path, talk->group, file) && DeleteFileA(path);
}

/* DeleteGroup: the folder and its shortcuts gone, not binned, and no window (98P2:279-283). */
static BOOL delete_group(void)
{
    char folder[MAX_PATH];
    char pattern[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE search;

    if (command.count < 1 || !group_folder(command.arguments[0], folder) || !is_folder(folder) ||
        !fileops_join(pattern, folder, "*.*")) {
        return FALSE;
    }
    search = FindFirstFileA(pattern, &found);
    while (search != INVALID_HANDLE_VALUE) {
        char path[MAX_PATH];

        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 &&
            fileops_join(path, folder, found.cFileName)) {
            DeleteFileA(path);
        }
        if (!FindNextFileA(search, &found)) {
            FindClose(search);
            search = INVALID_HANDLE_VALUE;
        }
    }

    return RemoveDirectoryA(folder);
}

/*
 * Each command in turn; the first one refused stops the rest, and the answer
 * says so (PROVISIONAL: each of run 11's executes held a single command).
 */
static BOOL execute(Conversation *talk, const char *text)
{
    uint32_t at = 0;
    BOOL done = TRUE;

    while (done && progman_parse_next(text, &at, &command)) {
        if (progman_is(&command, "CreateGroup")) {
            done = create_group(talk);
        } else if (progman_is(&command, "ShowGroup")) {
            done = show_group(talk);
        } else if (progman_is(&command, "AddItem")) {
            done = add_item(talk);
        } else if (progman_is(&command, "DeleteItem") || progman_is(&command, "ReplaceItem")) {
            done = delete_item(talk);
        } else if (progman_is(&command, "DeleteGroup")) {
            done = delete_group();
        } else {
            /* ExitProgman changes nothing; Reload and the rest are refused (98P2:264, 266). */
            done = progman_is(&command, "ExitProgman");
        }
    }

    return done;
}

static int put(char *out, int at, const char *text)
{
    while (*text != '\0' && at + 3 < ANSWER_MAX) {
        out[at++] = *text++;
    }
    out[at] = '\0';

    return at;
}

/* "Groups": the Programs folder's folders, a line each (98P2:6-9). */
static int answer_groups(char *out)
{
    char programs[MAX_PATH];
    char pattern[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE search;
    int at = 0;

    out[0] = '\0';
    if (!programs_folder(programs) || !fileops_join(pattern, programs, "*.*")) {
        return 0;
    }
    search = FindFirstFileA(pattern, &found);
    while (search != INVALID_HANDLE_VALUE) {
        if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 && found.cFileName[0] != '.') {
            at = put(out, at, found.cFileName);
            at = put(out, at, "\r\n");
        }
        if (!FindNextFileA(search, &found)) {
            FindClose(search);
            search = INVALID_HANDLE_VALUE;
        }
    }

    return at;
}

static void icon_file_of(const ShellLink *link, const char *short_target, char *out)
{
    int length = text_length(short_target);

    out[0] = '\0';
    if (link->icon_file[0] != '\0') {
        if (GetShortPathNameA(link->icon_file, out, MAX_PATH) == 0) {
            lstrcpynA(out, link->icon_file, MAX_PATH);
        }
    } else if (length > 4 && lstrcmpiA(short_target + length - 4, ".EXE") == 0) {
        lstrcpynA(out, short_target, MAX_PATH);
    }
}

/*
 * A group: its quoted name, its folder's 8.3 path, its items and 1; then an
 * item a line, the last found first: name, command line, folder, icon file,
 * x 32 + 64k by the folder's order, y 32, icon index, hot key, minimized
 * (98P2:10-17, 194-206, 267-278).
 */
static int answer_group(const char *name, char *out)
{
    /* Static: only the desktop's thread answers, and the stack would need _alloca past 4 KiB. */
    static char lines[ANSWER_MAX];
    static uint8_t bytes[LINK_BYTES_MAX];
    static char line[4 * MAX_PATH + 64];
    static ShellLink link;
    static char path[MAX_PATH];
    static char shown[MAX_PATH];
    static char short_target[MAX_PATH];
    static char icon_file[MAX_PATH];
    char folder[MAX_PATH];
    char short_folder[MAX_PATH];
    char pattern[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE search;
    int count = 0;
    int at = 0;

    out[0] = '\0';
    lines[0] = '\0';
    if (!group_folder(name, folder) || !is_folder(folder) ||
        !fileops_join(pattern, folder, "*.lnk")) {
        return 0;
    }
    if (GetShortPathNameA(folder, short_folder, MAX_PATH) == 0) {
        lstrcpynA(short_folder, folder, MAX_PATH);
    }
    search = FindFirstFileA(pattern, &found);
    while (search != INVALID_HANDLE_VALUE) {
        DWORD read = 0;
        HANDLE file;

        if (fileops_join(path, folder, found.cFileName) &&
            (file = CreateFileA(path, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0)) !=
                INVALID_HANDLE_VALUE) {
            ReadFile(file, bytes, sizeof(bytes), &read, 0);
            CloseHandle(file);
            if (link_read(bytes, read, &link)) {
                name_of(found.cFileName, shown);
                if (GetShortPathNameA(link.target, short_target, MAX_PATH) == 0) {
                    lstrcpynA(short_target, link.target, MAX_PATH);
                }
                /* The icon's file: the link's, else a program's own (PROVISIONAL for documents). */
                icon_file_of(&link, short_target, icon_file);
                wsprintfA(line, "\"%s\",\"%s%s%s\",%s,%s,%d,32,%d,%u,%d\r\n", shown, short_target,
                          link.arguments[0] != '\0' ? " " : "", link.arguments,
                          link.working_directory, icon_file, 32 + 64 * count,
                          (int) link.icon_index, (unsigned) link.hot_key,
                          link.show == 7 ? 1 : 0);
                /* The last found first. */
                int length = text_length(line);
                int kept = text_length(lines);

                if (kept + length + 1 < ANSWER_MAX) {
                    for (int index = kept; index >= 0; index--) {
                        lines[index + length] = lines[index];
                    }
                    for (int index = 0; index < length; index++) {
                        lines[index] = line[index];
                    }
                }
                count++;
            }
        }
        if (!FindNextFileA(search, &found)) {
            FindClose(search);
            search = INVALID_HANDLE_VALUE;
        }
    }
    wsprintfA(line, "\"%s\",%s,%d,1\r\n", name, short_folder, count);
    at = put(out, 0, line);

    return put(out, at, lines);
}

static LRESULT WINAPI conversation_procedure(HWND window, UINT message, WPARAM wparam,
                                             LPARAM lparam)
{
    Conversation *talk = (Conversation *) GetWindowLongA(window, 0);

    switch (message) {
    case WM_DDE_EXECUTE: {
        HANDLE commands = (HANDLE) lparam;
        const char *text = (const char *) GlobalLock(commands);
        BOOL done = text != 0 && talk != 0 && execute(talk, text);

        if (text != 0) {
            GlobalUnlock(commands);
        }
        PostMessageA((HWND) wparam, WM_DDE_ACK, (WPARAM) window,
                     PackDDElParam(WM_DDE_ACK, done ? DDE_FACK : 0, (UINT) (DWORD) commands));
        return 0;
    }
    case WM_DDE_REQUEST: {
        static char text[ANSWER_MAX];
        char item[MAX_PATH];
        WORD atom = HIWORD(lparam);
        int length;
        HANDLE block;
        BYTE *bytes;

        item[0] = '\0';
        GlobalGetAtomNameA(atom, item, MAX_PATH);
        length = lstrcmpiA(item, "Groups") == 0 ? answer_groups(text) : answer_group(item, text);
        block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, (DWORD) (4 + length + 1));
        bytes = block != 0 ? (BYTE *) GlobalLock(block) : 0;
        if (bytes == 0 || (length == 0 && LOWORD(lparam) != CF_TEXT)) {
            PostMessageA((HWND) wparam, WM_DDE_ACK, (WPARAM) window,
                         PackDDElParam(WM_DDE_ACK, 0, atom));
            return 0;
        }
        bytes[0] = (BYTE) (DATA_FLAGS & 0xFFU);
        bytes[1] = (BYTE) (DATA_FLAGS >> 8);
        bytes[2] = (BYTE) CF_TEXT;
        bytes[3] = 0;
        for (int at = 0; at <= length; at++) {
            bytes[4 + at] = (BYTE) text[at];
        }
        GlobalUnlock(block);
        PostMessageA((HWND) wparam, WM_DDE_DATA, (WPARAM) window,
                     PackDDElParam(WM_DDE_DATA, (UINT) (DWORD) block, atom));
        return 0;
    }
    case WM_DDE_TERMINATE:
        PostMessageA((HWND) wparam, WM_DDE_TERMINATE, (WPARAM) window, 0);
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        if (talk != 0) {
            SetWindowLongA(window, 0, 0);
            HeapFree(GetProcessHeap(), 0, talk);
        }
        return 0;
    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

static BOOL named_progman(WORD atom)
{
    char name[16];

    return atom == 0 ||
           (GlobalGetAtomNameA(atom, name, sizeof(name)) != 0 && lstrcmpiA(name, PROGMAN_NAME) == 0);
}

void shell_progman_initiate(HWND desktop, HWND client, LPARAM names)
{
    Conversation *talk;
    HWND window;

    (void) desktop;
    if (!named_progman(LOWORD(names)) || !named_progman(HIWORD(names)) ||
        (talk = HeapAlloc(GetProcessHeap(), 0, sizeof(Conversation))) == 0) {
        return;
    }
    talk->client = client;
    talk->group[0] = '\0';
    window = CreateWindowExA(0, PROGMAN_CLASS, "", 0, 0, 0, 0, 0, 0, 0, progman_instance, 0);
    if (window == 0) {
        HeapFree(GetProcessHeap(), 0, talk);
        return;
    }
    SetWindowLongA(window, 0, (LONG) talk);
    SendMessageA(client, WM_DDE_ACK, (WPARAM) window,
                 MAKELONG(GlobalAddAtomA(PROGMAN_NAME), GlobalAddAtomA(PROGMAN_NAME)));
}

BOOL shell_progman_start(HINSTANCE instance)
{
    WNDCLASSA server;
    char *fill = (char *) &server;

    for (unsigned index = 0; index < sizeof(server); index++) {
        fill[index] = 0;
    }
    progman_instance = instance;
    server.lpfnWndProc = conversation_procedure;
    server.cbWndExtra = 4;
    server.hInstance = instance;
    server.lpszClassName = PROGMAN_CLASS;

    return RegisterClassA(&server) != 0;
}
