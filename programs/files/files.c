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
 * FILES.EXE's window and its commands (ADR-190). Its argument, if any, is
 * the folder to open; without one it opens on the drives. A double click
 * or Enter opens the row: a drive or a folder in this window, ".." or
 * Backspace the folder above, anything else through ShellExecuteA, which
 * starts a program or opens a document with the program the registry names
 * for it. File makes a folder, renames and deletes.
 */

#include "files.h"

#define FILES_CLASS "F95Files"

/* The menu's commands. */
#define ID_OPEN 101
#define ID_NEW_FOLDER 102
#define ID_RENAME 103
#define ID_DELETE 104
#define ID_CLOSE 105
#define ID_REFRESH 111
#define ID_UP 112

/* The list box, and the name dialog's edit (its resource 200, files.rc). */
#define ID_LIST 1
#define DIALOG_NAME 200
#define ID_NAME 201

#define WINDOW_WIDTH 520
#define WINDOW_HEIGHT 340

/* A program started from a row, as ShellExecuteA answers a start: above 32. */
#define SHELL_STARTED 32

void WinMainCRTStartup(void);

static Files files;
/* The name asked for, or the old name a rename starts from. */
static char asked_name[MAX_PATH];

static BOOL WINAPI name_procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) lparam;

    if (message == WM_INITDIALOG) {
        SetDlgItemTextA(dialog, ID_NAME, asked_name);
        SendDlgItemMessageA(dialog, ID_NAME, EM_SETSEL, 0, -1);
        return TRUE;
    }
    if (message == WM_COMMAND && (wparam & 0xFFFF) == IDOK) {
        GetDlgItemTextA(dialog, ID_NAME, asked_name, MAX_PATH);
        EndDialog(dialog, IDOK);
        return TRUE;
    }
    if (message == WM_COMMAND && (wparam & 0xFFFF) == IDCANCEL) {
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }

    return FALSE;
}

/* A name asked for in the name dialog, starting from @p start: FALSE when cancelled or empty. */
static BOOL ask_name(const char *start)
{
    lstrcpyA(asked_name, start);

    return DialogBoxParamA(files.instance, MAKEINTRESOURCEA(DIALOG_NAME), files.window,
                           name_procedure, 0) == IDOK &&
           asked_name[0] != '\0';
}

static void complain(const char *what, const char *name)
{
    static char text[MAX_PATH + 64];

    wsprintfA(text, "%s %s: error %lu.", what, name, (unsigned long) GetLastError());
    MessageBoxA(files.window, text, "Files", MB_OK | MB_ICONSTOP);
}

static const FilesEntry *selected_entry(void)
{
    int row = (int) SendMessageA(files.list, LB_GETCURSEL, 0, 0);
    int index = row >= 0 ? (int) SendMessageA(files.list, LB_GETITEMDATA, (WPARAM) row, 0) : -1;

    return index >= 0 && index < files.count ? &files.entries[index] : 0;
}

/* The folder above, or the drives from a drive's root. */
static void go_up(void)
{
    int length = lstrlenA(files.path);
    int cut = length;

    if (length <= 3) {
        files.path[0] = '\0';
    } else {
        while (cut > 0 && files.path[cut - 1] != '\\') {
            cut--;
        }
        files.path[cut > 3 ? cut - 1 : cut] = '\0';
    }
    files_refresh(&files);
}

static void open_entry(const FilesEntry *entry)
{
    static char full[MAX_PATH];

    if (entry == 0) {
        return;
    }
    switch (entry->kind) {
    case FilesUp:
        go_up();
        return;
    case FilesDrive:
        lstrcpyA(files.path, entry->name);
        files_refresh(&files);
        return;
    case FilesFolder:
        files_path_of(&files, entry, full);
        lstrcpyA(files.path, full);
        files_refresh(&files);
        return;
    case FilesMore:
        return;
    default:
        break;
    }

    files_path_of(&files, entry, full);
    if ((DWORD) ShellExecuteA(files.window, "open", full, 0, files.path, SW_SHOWNORMAL) <=
        SHELL_STARTED) {
        complain("Cannot open", entry->name);
    }
}

static void new_folder(void)
{
    static char full[MAX_PATH];
    FilesEntry entry;

    if (files.path[0] == '\0' || !ask_name("New Folder")) {
        return;
    }
    lstrcpyA(entry.name, asked_name);
    files_path_of(&files, &entry, full);
    if (!CreateDirectoryA(full, 0)) {
        complain("Cannot make", asked_name);
    }
    lstrcpyA(files.select, asked_name);
    files_refresh(&files);
}

static void rename_entry(const FilesEntry *entry)
{
    static char from[MAX_PATH];
    static char to[MAX_PATH];
    FilesEntry renamed;

    if (entry == 0 || entry->kind == FilesUp || entry->kind == FilesDrive ||
        entry->kind == FilesMore || !ask_name(entry->name)) {
        return;
    }
    files_path_of(&files, entry, from);
    lstrcpyA(renamed.name, asked_name);
    files_path_of(&files, &renamed, to);
    if (!MoveFileA(from, to)) {
        complain("Cannot rename", entry->name);
    }
    lstrcpyA(files.select, asked_name);
    files_refresh(&files);
}

static void delete_entry(const FilesEntry *entry)
{
    static char full[MAX_PATH];
    static char question[MAX_PATH + 32];
    BOOL deleted;

    if (entry == 0 || entry->kind == FilesUp || entry->kind == FilesDrive ||
        entry->kind == FilesMore) {
        return;
    }
    wsprintfA(question, "Delete %s?", entry->name);
    if (MessageBoxA(files.window, question, "Confirm Delete", MB_YESNO | MB_ICONQUESTION) !=
        IDYES) {
        return;
    }
    files_path_of(&files, entry, full);
    deleted = entry->kind == FilesFolder ? RemoveDirectoryA(full) : DeleteFileA(full);
    if (!deleted) {
        complain("Cannot delete", entry->name);
    }
    files_refresh(&files);
}

static void command(UINT id)
{
    switch (id) {
    case ID_OPEN:
        open_entry(selected_entry());
        break;
    case ID_NEW_FOLDER:
        new_folder();
        break;
    case ID_RENAME:
        rename_entry(selected_entry());
        break;
    case ID_DELETE:
        delete_entry(selected_entry());
        break;
    case ID_CLOSE:
        DestroyWindow(files.window);
        break;
    case ID_REFRESH:
        files_refresh(&files);
        break;
    case ID_UP:
        if (files.path[0] != '\0') {
            go_up();
        }
        break;
    default:
        break;
    }
}

/* Enter opens, Backspace goes up and Delete deletes; anything else is the list's own. */
static LRESULT key_in_list(WPARAM key)
{
    switch (key & 0xFFFF) {
    case VK_RETURN:
        command(ID_OPEN);
        return -2;
    case VK_BACK:
        command(ID_UP);
        return -2;
    case VK_DELETE:
        command(ID_DELETE);
        return -2;
    default:
        return -1;
    }
}

static void lay_out(void)
{
    RECT client;

    GetClientRect(files.window, &client);
    MoveWindow(files.list, 0, 0, client.right, client.bottom - FILES_STATUS_HEIGHT, TRUE);
    client.top = client.bottom - FILES_STATUS_HEIGHT;
    InvalidateRect(files.window, &client, TRUE);
}

static LRESULT WINAPI window_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_SIZE:
        if (files.list != 0) {
            lay_out();
        }
        return 0;
    case WM_SETFOCUS:
        SetFocus(files.list);
        return 0;
    case WM_MEASUREITEM:
        ((MEASUREITEMSTRUCT *) lparam)->itemHeight = FILES_ROW_HEIGHT;
        return TRUE;
    case WM_DRAWITEM:
        files_draw_row(&files, (const DRAWITEMSTRUCT *) lparam);
        return TRUE;
    case WM_VKEYTOITEM:
        return key_in_list(wparam);
    case WM_COMMAND:
        if ((wparam & 0xFFFF) == ID_LIST) {
            if (((wparam >> 16) & 0xFFFF) == LBN_DBLCLK) {
                command(ID_OPEN);
            }
            return 0;
        }
        command(wparam & 0xFFFF);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(hwnd, &paint);

        files_paint_status(&files, dc);
        EndPaint(hwnd, &paint);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(hwnd, message, wparam, lparam);
    }
}

static HMENU make_menu(void)
{
    HMENU bar = CreateMenu();
    HMENU file = CreatePopupMenu();
    HMENU view = CreatePopupMenu();

    AppendMenuA(file, MF_STRING, ID_OPEN, "&Open");
    AppendMenuA(file, MF_STRING, ID_NEW_FOLDER, "New &Folder...");
    AppendMenuA(file, MF_SEPARATOR, 0, 0);
    AppendMenuA(file, MF_STRING, ID_DELETE, "&Delete");
    AppendMenuA(file, MF_STRING, ID_RENAME, "Rena&me...");
    AppendMenuA(file, MF_SEPARATOR, 0, 0);
    AppendMenuA(file, MF_STRING, ID_CLOSE, "&Close");
    AppendMenuA(view, MF_STRING, ID_REFRESH, "&Refresh");
    AppendMenuA(view, MF_STRING, ID_UP, "&Up One Level");
    AppendMenuA(bar, MF_POPUP, (UINT) file, "&File");
    AppendMenuA(bar, MF_POPUP, (UINT) view, "&View");

    return bar;
}

/* The folder the command line names, after the program's own name; none opens the drives. */
static void start_path(void)
{
    const char *line = GetCommandLineA();
    BOOL quoted = FALSE;

    while (*line != '\0' && (quoted || *line != ' ')) {
        if (*line == '"') {
            quoted = !quoted;
        }
        line++;
    }
    while (*line == ' ') {
        line++;
    }
    lstrcpyA(files.path, line);
}

static HICON our_icon(int id)
{
    return (HICON) LoadImageA(files.instance, MAKEINTRESOURCEA(id), IMAGE_ICON, 16, 16, 0);
}

void WinMainCRTStartup(void)
{
    static WNDCLASSA class_info;
    MSG message;

    files.instance = GetModuleHandleA(0);
    files.font = GetStockObject(DEFAULT_GUI_FONT);
    files.program = our_icon(1);
    files.folder = our_icon(2);
    files.document = our_icon(3);
    files.drive = our_icon(4);

    class_info.lpfnWndProc = window_procedure;
    class_info.hInstance = files.instance;
    class_info.hIcon = LoadIconA(files.instance, MAKEINTRESOURCEA(1));
    class_info.hCursor = LoadCursorA(0, IDC_ARROW);
    class_info.hbrBackground = (HBRUSH) (COLOR_3DFACE + 1);
    class_info.lpszClassName = FILES_CLASS;
    if (RegisterClassA(&class_info) == 0) {
        ExitProcess(1);
    }

    files.window = CreateWindowExA(0, FILES_CLASS, FILES_COMPUTER_TITLE, WS_OVERLAPPEDWINDOW,
                                   CW_USEDEFAULT, CW_USEDEFAULT, WINDOW_WIDTH, WINDOW_HEIGHT, 0,
                                   make_menu(), files.instance, 0);
    if (files.window == 0) {
        ExitProcess(1);
    }
    files.list = CreateWindowExA(WS_EX_CLIENTEDGE, "LISTBOX", "",
                                 WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY |
                                     LBS_OWNERDRAWFIXED | LBS_NOINTEGRALHEIGHT |
                                     LBS_WANTKEYBOARDINPUT,
                                 0, 0, 0, 0, files.window, (HMENU) ID_LIST, files.instance, 0);
    lay_out();
    start_path();
    files_refresh(&files);
    ShowWindow(files.window, SW_SHOWNORMAL);
    UpdateWindow(files.window);

    while (GetMessageA(&message, 0, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }

    ExitProcess(0);
}
