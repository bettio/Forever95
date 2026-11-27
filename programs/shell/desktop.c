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
 * The desktop, made of Explorer's windows as run 9's SHOTSD found them
 * (SD:8-30, ADR-220): Progman over the whole screen at the bottom of the
 * stack, 0x96000000 and a tool window; SHELLDLL_DefView inside it over the
 * work area, and the SysListView32 numbered 1 that fills the view, holding
 * My Computer and the Recycle Bin. The desktop is the shell's (RegisterShellHook
 * type 2): the window system leaves it where it is as it is activated, and
 * asks it to take the activation when a program ends holding it. A right
 * press shows the item's menu or the background's, as SHOTSD read them
 * (SD:152-162, 194-201; SD2:35-44), the rows nothing here does yet grayed.
 * After the two come the desktop folder's own files and folders, each named
 * and pictured as SHELL32 gives them; F2 renames one in its label, Delete
 * sends it to the Recycle Bin, and New makes a folder or a text document in
 * the next free cell, in its rename at once (SW15, SW16, SW7).
 */

#include "shell.h"

#include "folder.h"
#include "views.h"

#define DESKTOP_STYLE 0x96000000UL
#define DESKTOP_EX_STYLE 0x00000080UL
#define VIEW_STYLE 0x56010000UL
#define LIST_STYLE 0x52002A40UL
#define LIST_ID 1

#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_ACTIVATE 0x0006U
#define WA_INACTIVE 0
#define TPM_RIGHTBUTTON 0x0002U
/* Grayed as Explorer grays the desktop's rows: MF_GRAYED alone (st=0x1, SD:199; SD2:38-39). */
#define ROW_UNBUILT (MF_STRING | MF_GRAYED)

/* The context menus' commands. */
enum
{
    MENU_OPEN = 1,
    MENU_UNBUILT,
    MENU_ARRANGE_BY_NAME,
    MENU_ARRANGE_BY_TYPE,
    MENU_ARRANGE_BY_SIZE,
    MENU_ARRANGE_BY_DATE,
    MENU_LINE_UP,
    MENU_RENAME,
    MENU_DELETE,
    MENU_NEW_FOLDER,
    MENU_NEW_TEXT,
    MENU_AUTO_ARRANGE
};
/* A refused name's edit opened again, after its box (SW7:73, 137). */
#define WM_EDIT_AGAIN (WM_USER + 1)
#define WM_USER 0x0400U
#define HWND_BOTTOM ((HWND) 1)

/* The desktop's items, in their order (SD:27-30). */
enum
{
    DESKTOP_COMPUTER,
    DESKTOP_BIN,
    /* The desktop folder's entries, from this value on. */
    DESKTOP_FILE_BASE = 16
};

#define DESKTOP_FILES 64

/* A file or folder of the desktop folder: its name there, and how it is shown and sorted. */
typedef struct
{
    BOOL used;
    char name[MAX_PATH];
    /* The extension the shown name leaves out, a registered type's (SW15:69-71), or "". */
    char hidden[16];
    BOOL folder;
    DWORD size;
    FILETIME written;
} DesktopFile;

static DesktopFile files[DESKTOP_FILES];
static char desktop_folder[MAX_PATH];
static char typed_again[MAX_PATH];
static int typed_item = -1;

/* WINDOWPOS, as WM_WINDOWPOSCHANGING points at it. */
typedef struct
{
    HWND hwnd;
    HWND hwndInsertAfter;
    int x;
    int y;
    int cx;
    int cy;
    UINT flags;
} DESKTOP_WINDOWPOS;

static HWND desktop;
static HWND view;
static HWND list;
static UINT activate_shell;

static int text_length(const char *text)
{
    int length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

/* @p folder, a backslash and @p name, into MAX_PATH bytes; FALSE when too long. */
static BOOL join(char *out, const char *folder, const char *name)
{
    int at = 0;

    for (int index = 0; folder[index] != '\0'; index++) {
        out[at++] = folder[index];
    }
    if (at + 1 + text_length(name) + 1 > MAX_PATH) {
        return FALSE;
    }
    out[at++] = '\\';
    for (int index = 0; name[index] != '\0'; index++) {
        out[at++] = name[index];
    }
    out[at] = '\0';

    return TRUE;
}

static DesktopFile *file_of(int item)
{
    LPARAM data = listview_data(list, item);
    int index = (int) data - DESKTOP_FILE_BASE;

    return item >= 0 && index >= 0 && index < DESKTOP_FILES && files[index].used ? &files[index]
                                                                                 : 0;
}

static BOOL file_path(const DesktopFile *file, char *out)
{
    return join(out, desktop_folder, file->name);
}

/*
 * A desktop folder's entry made an item: SHELL32's display name, which
 * leaves a registered type's extension out, and its large icon. Its index,
 * or -1.
 */
static int add_file(const char *name)
{
    SHFILEINFOA info;
    WIN32_FIND_DATAA found;
    char path[MAX_PATH];
    int slot = 0;

    while (slot < DESKTOP_FILES && files[slot].used) {
        slot++;
    }
    if (slot == DESKTOP_FILES || !join(path, desktop_folder, name)) {
        return -1;
    }

    HANDLE search = FindFirstFileA(path, &found);

    if (search == INVALID_HANDLE_VALUE) {
        return -1;
    }
    FindClose(search);

    DesktopFile *file = &files[slot];
    int length = text_length(found.cFileName);

    file->used = TRUE;
    lstrcpynA(file->name, found.cFileName, MAX_PATH);
    file->folder = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    file->size = found.nFileSizeLow;
    file->written = found.ftLastWriteTime;
    file->hidden[0] = '\0';
    info.hIcon = 0;
    info.szDisplayName[0] = '\0';
    SHGetFileInfoA(path, 0, &info, sizeof(info), SHGFI_DISPLAYNAME | SHGFI_ICON | SHGFI_LARGEICON);
    if (info.szDisplayName[0] == '\0') {
        lstrcpynA(info.szDisplayName, found.cFileName, MAX_PATH);
    }

    int shown = text_length(info.szDisplayName);

    if (shown < length && found.cFileName[shown] == '.' && length - shown < 16) {
        lstrcpynA(file->hidden, found.cFileName + shown, 16);
    }

    return listview_add(list, info.szDisplayName, info.hIcon, DESKTOP_FILE_BASE + slot);
}

/* The desktop folder's entries after the two (SV:375-464). */
static void add_folder_files(void)
{
    WIN32_FIND_DATAA found;
    char pattern[MAX_PATH];
    void *pidl = 0;

    desktop_folder[0] = '\0';
    if (SHGetSpecialFolderLocation(0, CSIDL_DESKTOPDIRECTORY, &pidl) != 0 || pidl == 0) {
        return;
    }
    SHGetPathFromIDListA(pidl, desktop_folder);
    SHFree(pidl);
    if (desktop_folder[0] == '\0' || !join(pattern, desktop_folder, "*.*")) {
        return;
    }

    HANDLE search = FindFirstFileA(pattern, &found);

    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if (found.cFileName[0] != '.' && (found.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) == 0) {
            add_file(found.cFileName);
        }
    } while (FindNextFileA(search, &found));
    FindClose(search);
}

/*
 * My Computer and a folder of the desktop open their windows; the bin opens
 * nothing yet; a file of the desktop opens as ShellExecuteA opens it.
 */
static void open_item(int item)
{
    DesktopFile *file = file_of(item);
    char path[MAX_PATH];

    if (listview_data(list, item) == DESKTOP_COMPUTER) {
        shell_folders_open(FOLDER_DRIVES, SW_SHOWNORMAL, FALSE);
    } else if (file != 0 && file->folder && file_path(file, path)) {
        shell_folders_open(path, SW_SHOWNORMAL, FALSE);
    } else if (file != 0 && file_path(file, path)) {
        ShellExecuteA(desktop, "open", path, 0, desktop_folder, SW_SHOWNORMAL);
    }
}

/* Delete: the item into the Recycle Bin, asked first as SHFileOperationA asks. */
static void delete_item(int item)
{
    DesktopFile *file = file_of(item);
    char from[MAX_PATH + 1];
    SHFILEOPSTRUCTA operation;

    if (file == 0 || !file_path(file, from)) {
        return;
    }
    from[text_length(from) + 1] = '\0';
    operation.hwnd = desktop;
    operation.wFunc = FO_DELETE;
    operation.pFrom = from;
    operation.pTo = 0;
    operation.fFlags = FOF_ALLOWUNDO;
    operation.fAnyOperationsAborted = FALSE;
    operation.hNameMappings = 0;
    operation.lpszProgressTitle = 0;
    if (SHFileOperationA(&operation) == 0 && GetFileAttributesA(from) == 0xFFFFFFFFUL) {
        file->used = FALSE;
        SendMessageA(list, LVM_DELETEITEM, (WPARAM) item, 0);
    }
}

/* A name the desktop folder does not have yet: @p base, then "@p base (2)" and on. */
static BOOL fresh_name(const char *base, const char *extension, char *name)
{
    char path[MAX_PATH];

    for (int number = 1; number < 100; number++) {
        if (number == 1) {
            wsprintfA(name, "%s%s", base, extension);
        } else {
            wsprintfA(name, "%s (%d)%s", base, number, extension);
        }
        if (join(path, desktop_folder, name) && GetFileAttributesA(path) == 0xFFFFFFFFUL) {
            return TRUE;
        }
    }

    return FALSE;
}

/*
 * New > Folder makes "New Folder", then "New Folder (2)"; New > Text Document
 * "New Text Document.txt", empty; each takes the next free cell and opens in
 * its rename (SW16:11, 66, 106-124).
 */
static void make_new(BOOL folder)
{
    char name[MAX_PATH];
    char path[MAX_PATH];
    BOOL made = FALSE;

    if (desktop_folder[0] == '\0' ||
        !fresh_name(folder ? "New Folder" : "New Text Document", folder ? "" : ".txt", name) ||
        !join(path, desktop_folder, name)) {
        return;
    }
    if (folder) {
        made = CreateDirectoryA(path, 0);
    } else {
        HANDLE made_file =
            CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, 0);

        made = made_file != INVALID_HANDLE_VALUE;
        if (made) {
            CloseHandle(made_file);
        }
    }

    int item = made ? add_file(name) : -1;

    if (item >= 0) {
        listview_choose(list, item);
        SendMessageA(list, LVM_EDITLABELA, (WPARAM) item, 0);
    }
}

static int refuse(const char *text, const char *caption, const char *typed, int item)
{
    MessageBoxA(desktop, text, caption, MB_OK | MB_ICONSTOP);
    lstrcpynA(typed_again, typed, MAX_PATH);
    typed_item = item;
    PostMessageA(view, WM_EDIT_AGAIN, 0, 0);

    return FALSE;
}

/*
 * A label's new name: refused with Windows 95's boxes when empty, holding a
 * character no name may, or taken (SW7:16-101; SW15:78-99), and the edit
 * then opened again with the typed text; else the entry renamed, its hidden
 * extension put back (SW15:69-71).
 */
static BOOL rename_item(int item, const char *typed)
{
    static const char forbidden[] = "\\/:*?\"<>|";
    DesktopFile *file = file_of(item);
    char name[MAX_PATH];
    char from[MAX_PATH];
    char to[MAX_PATH];
    char text[MAX_PATH + 160];

    if (file == 0 || typed == 0) {
        return FALSE;
    }
    if (typed[0] == '\0') {
        return refuse("You must type a filename.", "Rename", typed, item);
    }
    for (int index = 0; typed[index] != '\0'; index++) {
        for (int bad = 0; forbidden[bad] != '\0'; bad++) {
            if (typed[index] == forbidden[bad]) {
                return refuse("A filename cannot contain any of the following characters:\n"
                              "\t\\ / : * ? \" < > |",
                              "Rename", typed, item);
            }
        }
    }
    wsprintfA(name, "%s%s", typed, file->hidden);
    if (!file_path(file, from) || !join(to, desktop_folder, name)) {
        return FALSE;
    }
    if (lstrcmpiA(from, to) != 0 && GetFileAttributesA(to) != 0xFFFFFFFFUL) {
        char shown[MAX_PATH];

        lstrcpynA(shown, file->name, MAX_PATH);
        if (file->hidden[0] != '\0') {
            shown[text_length(shown) - text_length(file->hidden)] = '\0';
        }
        wsprintfA(text,
                  "Cannot rename %s: A file with the name you specified already exists. Specify "
                  "a different filename.",
                  shown);
        return refuse(text, "Error Renaming File", typed, item);
    }
    if (!MoveFileA(from, to)) {
        return FALSE;
    }
    lstrcpynA(file->name, name, MAX_PATH);

    return TRUE;
}

static int compare_names(const DesktopFile *a, const DesktopFile *b)
{
    return lstrcmpiA(a->name, b->name);
}

static const char *extension_of(const DesktopFile *file)
{
    const char *dot = "";

    for (const char *at = file->name; *at != '\0'; at++) {
        if (*at == '.') {
            dot = at;
        }
    }

    return dot;
}

/*
 * Arrange Icons: My Computer and the bin first, then folders before files,
 * by name, type, size, or date newest first, ties by name (SW9:12-23,
 * 78-82, 137-148).
 */
static int WINAPI compare_items(LPARAM first, LPARAM second, LPARAM how)
{
    int a_index = (int) first - DESKTOP_FILE_BASE;
    int b_index = (int) second - DESKTOP_FILE_BASE;

    if (a_index < 0 || b_index < 0) {
        return (int) first - (int) second;
    }

    const DesktopFile *a = &files[a_index];
    const DesktopFile *b = &files[b_index];
    int order = 0;

    if (a->folder != b->folder) {
        return a->folder ? -1 : 1;
    }
    if (how == MENU_ARRANGE_BY_TYPE) {
        order = lstrcmpiA(extension_of(a), extension_of(b));
    } else if (how == MENU_ARRANGE_BY_SIZE) {
        order = a->size < b->size ? -1 : a->size > b->size ? 1 : 0;
    } else if (how == MENU_ARRANGE_BY_DATE) {
        order = a->written.dwHighDateTime > b->written.dwHighDateTime   ? -1
                : a->written.dwHighDateTime < b->written.dwHighDateTime ? 1
                : a->written.dwLowDateTime > b->written.dwLowDateTime   ? -1
                : a->written.dwLowDateTime < b->written.dwLowDateTime   ? 1
                                                                        : 0;
    }

    return order != 0 ? order : compare_names(a, b);
}

static void command(UINT chosen, int item)
{
    LONG style = GetWindowLongA(list, -16);

    switch (chosen) {
    case MENU_OPEN:
        if (item >= 0) {
            open_item(item);
        }
        break;
    case MENU_RENAME:
        if (file_of(item) != 0) {
            SendMessageA(list, LVM_EDITLABELA, (WPARAM) item, 0);
        }
        break;
    case MENU_DELETE:
        delete_item(item);
        break;
    case MENU_NEW_FOLDER:
    case MENU_NEW_TEXT:
        make_new(chosen == MENU_NEW_FOLDER);
        break;
    case MENU_ARRANGE_BY_NAME:
    case MENU_ARRANGE_BY_TYPE:
    case MENU_ARRANGE_BY_SIZE:
    case MENU_ARRANGE_BY_DATE:
        SendMessageA(list, LVM_SORTITEMS, (WPARAM) chosen, (LPARAM) compare_items);
        SendMessageA(list, LVM_ARRANGE, LVA_DEFAULT, 0);
        break;
    case MENU_LINE_UP:
        SendMessageA(list, LVM_ARRANGE, LVA_SNAPTOGRID, 0);
        break;
    case MENU_AUTO_ARRANGE:
        SetWindowLongA(list, -16, style ^ (LONG) LVS_AUTOARRANGE);
        break;
    default:
        break;
    }
}

/*
 * An item's menu (SD:152-162, 194-201), Open the default: My Computer's
 * opens the file browser; everything else, the Recycle Bin's Open among it,
 * waits for the folder windows and is grayed.
 */
static HMENU item_menu(int item)
{
    HMENU menu = CreatePopupMenu();

    if (file_of(item) != 0) {
        /* A file's or folder's (SW11:9-23; SW18:9-22), the rows nothing here does yet grayed. */
        AppendMenuA(menu, MF_STRING, MENU_OPEN, "&Open");
        AppendMenuA(menu, MF_SEPARATOR, 0, 0);
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Se&nd To");
        AppendMenuA(menu, MF_SEPARATOR, 0, 0);
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Cu&t");
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "&Copy");
        AppendMenuA(menu, MF_SEPARATOR, 0, 0);
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Create &Shortcut");
        AppendMenuA(menu, MF_STRING, MENU_DELETE, "&Delete");
        AppendMenuA(menu, MF_STRING, MENU_RENAME, "Rena&me");
    } else if (listview_data(list, item) == DESKTOP_COMPUTER) {
        AppendMenuA(menu, MF_STRING, MENU_OPEN, "&Open");
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "&Explore");
        AppendMenuA(menu, MF_SEPARATOR, 0, 0);
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Map &Network Drive...");
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "&Disconnect Network Drive...");
        AppendMenuA(menu, MF_SEPARATOR, 0, 0);
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Create &Shortcut");
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Rena&me");
    } else {
        AppendMenuA(menu, ROW_UNBUILT, MENU_OPEN, "&Open");
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "&Explore");
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Empty Recycle &Bin");
        AppendMenuA(menu, MF_SEPARATOR, 0, 0);
        AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Create &Shortcut");
    }
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "P&roperties");
    SetMenuDefaultItem(menu, MENU_OPEN, FALSE);

    return menu;
}

/*
 * The background's menu (SD2:35-44): the arrangements, which with the two
 * items in their places have nothing to move, and the rest grayed.
 */
static HMENU background_menu(void)
{
    HMENU menu = CreatePopupMenu();
    HMENU arrange = CreatePopupMenu();
    HMENU make = CreatePopupMenu();

    AppendMenuA(arrange, MF_STRING, MENU_ARRANGE_BY_NAME, "by &Name");
    AppendMenuA(arrange, MF_STRING, MENU_ARRANGE_BY_TYPE, "by &Type");
    AppendMenuA(arrange, MF_STRING, MENU_ARRANGE_BY_SIZE, "by Si&ze");
    AppendMenuA(arrange, MF_STRING, MENU_ARRANGE_BY_DATE, "by &Date");
    AppendMenuA(arrange, MF_SEPARATOR, 0, 0);
    AppendMenuA(arrange,
                MF_STRING | ((GetWindowLongA(list, -16) & LVS_AUTOARRANGE) != 0 ? MF_CHECKED : 0U),
                MENU_AUTO_ARRANGE, "&Auto Arrange");
    AppendMenuA(menu, MF_POPUP, (UINT) arrange, "Arrange &Icons");
    AppendMenuA(menu, MF_STRING, MENU_LINE_UP, "Lin&e up Icons");
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "&Paste");
    AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "Paste &Shortcut");
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(make, MF_STRING, MENU_NEW_FOLDER, "&Folder");
    AppendMenuA(make, ROW_UNBUILT, MENU_UNBUILT, "&Shortcut");
    AppendMenuA(make, MF_SEPARATOR, 0, 0);
    AppendMenuA(make, MF_STRING, MENU_NEW_TEXT, "Text Document");
    AppendMenuA(menu, desktop_folder[0] != '\0' ? MF_POPUP : (MF_POPUP | MF_GRAYED), (UINT) make,
                "Ne&w");
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, ROW_UNBUILT, MENU_UNBUILT, "P&roperties");

    return menu;
}

/*
 * At the pointer, kept on the screen by the menu itself (SD:124). The list
 * has already chosen the item under the press, or cleared the choice on the
 * background (SD:188-192; SD2:29-33).
 */
static void context_menu(void)
{
    POINT pointer;
    POINT inside;
    HMENU menu;
    int item;
    UINT chosen;

    GetCursorPos(&pointer);
    inside = pointer;
    ScreenToClient(list, &inside);
    item = listview_hit(list, inside.x, inside.y);
    menu = item >= 0 ? item_menu(item) : background_menu();
    chosen = (UINT) TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD, pointer.x,
                                   pointer.y, 0, view, 0);
    DestroyMenu(menu);
    command(chosen, item);
}

static LRESULT WINAPI view_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    /* The class is the folder windows' views' too. */
    if (hwnd != view && view != 0) {
        return folder_view_message(hwnd, message, wparam, lparam);
    }
    if (message == WM_NOTIFY) {
        const NMHDR *header = (const NMHDR *) lparam;

        if (header->hwndFrom == list && (header->code == NM_DBLCLK || header->code == NM_RETURN)) {
            open_item(listview_focused(list));
        } else if (header->hwndFrom == list && header->code == NM_RCLICK) {
            context_menu();
        } else if (header->hwndFrom == list && header->code == LVN_KEYDOWN) {
            WORD key = ((const LV_KEYDOWN *) lparam)->wVKey;

            if (key == VK_F2) {
                command(MENU_RENAME, listview_focused(list));
            } else if (key == VK_DELETE) {
                command(MENU_DELETE, listview_focused(list));
            }
        } else if (header->hwndFrom == list && header->code == LVN_ENDLABELEDITA) {
            const LV_DISPINFO *told = (const LV_DISPINFO *) lparam;

            return rename_item(told->item.iItem, told->item.pszText);
        }
        return 0;
    }
    /* The commands, as the menus give them, for whoever sends them. */
    if (message == WM_COMMAND) {
        command(LOWORD(wparam), listview_focused(list));
        return 0;
    }
    if (message == WM_EDIT_AGAIN && typed_item >= 0) {
        HWND edit = (HWND) SendMessageA(list, LVM_EDITLABELA, (WPARAM) typed_item, 0);

        if (edit != 0) {
            SetWindowTextA(edit, typed_again);
            SendMessageA(edit, EM_SETSEL, 0, -1);
        }
        typed_item = -1;
        return 0;
    }
    if (message == WM_SETFOCUS) {
        SetFocus(list);
        return 0;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static LRESULT WINAPI desktop_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    /* Explorer's desktop keeps itself over the whole screen, and leaves its place alone. */
    if (message == WM_WINDOWPOSCHANGING) {
        DESKTOP_WINDOWPOS *position = (DESKTOP_WINDOWPOS *) lparam;

        position->x = 0;
        position->y = 0;
        position->cx = SHELL_SCREEN_WIDTH;
        position->cy = SHELL_SCREEN_HEIGHT;
        return 0;
    }
    if (message == WM_SETFOCUS) {
        SetFocus(list);
        return 0;
    }
    if (message == WM_ACTIVATE && LOWORD(wparam) != WA_INACTIVE) {
        shell_tray_none_active();
    }
    if (activate_shell != 0 && message == activate_shell) {
        SetForegroundWindow(hwnd);
        return 0;
    }
    /* A folder ShellExecuteA opens, which the kernel's SHELL32 hands over (ADR-228). */
    if (message == WM_COPYDATA) {
        return shell_folders_copydata((const COPYDATASTRUCT *) lparam);
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static BOOL register_class(HINSTANCE instance, const char *name, WNDPROC procedure)
{
    WNDCLASSA window_class;
    char *fill = (char *) &window_class;

    for (unsigned index = 0; index < sizeof(window_class); index++) {
        fill[index] = 0;
    }
    window_class.lpfnWndProc = procedure;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorA(0, IDC_ARROW);
    window_class.lpszClassName = name;

    return RegisterClassA(&window_class) != 0;
}

/* The list's view lies over the work area, under the taskbar (SD:20-22). */
void shell_desktop_fit(const RECT *work)
{
    if (view != 0) {
        MoveWindow(view, work->left, work->top, work->right - work->left, work->bottom - work->top,
                   TRUE);
        MoveWindow(list, 0, 0, work->right - work->left, work->bottom - work->top, TRUE);
    }
}

BOOL shell_desktop_make(HINSTANCE instance, const RECT *work)
{
    /* LV_ITEM: mask, iItem, iSubItem, state, stateMask. */
    DWORD focus[5] = {0, 0, 0, LVIS_FOCUSED, LVIS_FOCUSED};

    if (!views_register(instance) || !register_class(instance, "Progman", desktop_procedure) ||
        !register_class(instance, "SHELLDLL_DefView", view_procedure)) {
        return FALSE;
    }

    activate_shell = RegisterWindowMessageA("ACTIVATESHELLWINDOW");
    /* Made hidden and shown without the activation, which ends as the measured 0x96000000. */
    desktop = CreateWindowExA(DESKTOP_EX_STYLE, "Progman", "Program Manager",
                              DESKTOP_STYLE & ~0x10000000UL, 0, 0, SHELL_SCREEN_WIDTH,
                              SHELL_SCREEN_HEIGHT, 0, 0, instance, 0);
    if (desktop == 0) {
        return FALSE;
    }
    view = CreateWindowExA(0, "SHELLDLL_DefView", "", VIEW_STYLE, work->left, work->top,
                           work->right - work->left, work->bottom - work->top, desktop, 0, instance,
                           0);
    list = CreateWindowExA(0, "SysListView32", "", LIST_STYLE, 0, 0, work->right - work->left,
                           work->bottom - work->top, view, (HMENU) LIST_ID, instance, 0);
    if (view == 0 || list == 0) {
        return FALSE;
    }

    listview_add(list, "My Computer", LoadIconA(instance, MAKEINTRESOURCEA(SHELL_ICON_COMPUTER)),
                 DESKTOP_COMPUTER);
    listview_add(list, "Recycle Bin", LoadIconA(instance, MAKEINTRESOURCEA(SHELL_ICON_BIN)),
                 DESKTOP_BIN);
    add_folder_files();
    /* At rest My Computer has the focus, not the selection (SD:27). */
    SendMessageA(list, LVM_SETITEMSTATE, 0, (LPARAM) focus);

    RegisterShellHook(desktop, 2);
    SetWindowPos(desktop, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
    ShowWindow(desktop, SW_SHOWNOACTIVATE);
    UpdateWindow(desktop);

    return TRUE;
}

HWND shell_desktop(void)
{
    return desktop;
}
