/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * Notepad 2: a small MDI text editor built on Windows 95's common controls, a
 * real program for people to use, and the test that COMCTL32 runs unchanged.
 *
 * An MDI frame with a toolbar (COMCTL32's standard pictures and two of its
 * own, with tooltips), a status bar (menu help, line and column, the mode,
 * how many documents), and documents that are each a multi-line edit. View >
 * Tabbed turns it into a tabbed editor: a tab control under the toolbar, the
 * documents maximized, the tabs and the MDI activation kept in step both ways.
 * Find and Replace use COMDLG32's modeless boxes, Open and Save its file
 * boxes and the file calls.
 *
 * It imports InitCommonControls and CreateStatusWindowA by ordinal through
 * VC++ 2.0's library, as Windows 95's own programs import COMCTL32, and takes
 * the newer functions by name (CC470).
 *
 * With /auto it drives itself and writes a trace: three documents typed into,
 * tiled and cascaded, toolbar clicks and a tooltip, menu help, tabbed mode
 * with tab clicks and Ctrl+F6, find and replace-all, a modified document
 * closed (its question answered No), word wrap, and exit; a shot (PROBESH,
 * P01.BMP ...) at each checkpoint. "/hold N" (hex) stops at checkpoint N.
 */

#include "PROBEPX.H"
#include "PROBESH.H"
#include "CC470.H"

#define NP2_ID "NPAD2"
#define NP2_TIMER 1
#define NP2_STATUS_TIMER 2
#define NP2_TICK_MS 500
#define NP2_TEXT 32768

/* Commands, menu ids, string ids and toolbar ids alike. */
#define IDM_NEW 100
#define IDM_OPEN 101
#define IDM_SAVE 102
#define IDM_SAVEAS 103
#define IDM_CLOSE 104
#define IDM_EXIT 105
#define IDM_UNDO 110
#define IDM_CUT 111
#define IDM_COPY 112
#define IDM_PASTE 113
#define IDM_DELETE 114
#define IDM_SELECTALL 115
#define IDM_FIND 116
#define IDM_FINDNEXT 117
#define IDM_REPLACE 118
#define IDM_TOOLBAR 120
#define IDM_STATUSBAR 121
#define IDM_TABBED 122
#define IDM_WORDWRAP 123
#define IDM_CASCADE 130
#define IDM_TILEH 131
#define IDM_TILEV 132
#define IDM_ARRANGE 133
#define IDM_ABOUT 140
#define IDM_FIRSTCHILD 500

#define NP2_ID_TOOLBAR 10
#define NP2_ID_STATUS 11
#define NP2_ID_TABS 12
#define NP2_ID_CLIENT 13
#define NP2_ID_EDIT 1

/* TB_ADDBITMAP takes a bitmap by number. */
#define NP2_TOOLBAR_BITMAP 300

#define NP2_FR_DOWN 0x00000001
#define NP2_FR_MATCHCASE 0x00000004
#define NP2_FR_FINDNEXT 0x00000008
#define NP2_FR_REPLACE 0x00000010
#define NP2_FR_REPLACEALL 0x00000020
#define NP2_FR_DIALOGTERM 0x00000040
#define NP2_FR_HIDEWHOLEWORD 0x00010000
#define NP2_OFN_OVERWRITEPROMPT 0x00000002
#define NP2_OFN_HIDEREADONLY 0x00000004
#define NP2_OFN_PATHMUSTEXIST 0x00000800
#define NP2_OFN_FILEMUSTEXIST 0x00001000

/* COMMDLG.H declares the common dialogs without dllimport, so they are spelled here. */
typedef struct Np2FindReplace
{
    DWORD lStructSize;
    HWND hwndOwner;
    HINSTANCE hInstance;
    DWORD Flags;
    LPSTR lpstrFindWhat;
    LPSTR lpstrReplaceWith;
    WORD wFindWhatLen;
    WORD wReplaceWithLen;
    LPARAM lCustData;
    FARPROC lpfnHook;
    LPCSTR lpTemplateName;
} Np2FindReplace;

typedef struct Np2OpenFile
{
    DWORD lStructSize;
    HWND hwndOwner;
    HINSTANCE hInstance;
    LPCSTR lpstrFilter;
    LPSTR lpstrCustomFilter;
    DWORD nMaxCustFilter;
    DWORD nFilterIndex;
    LPSTR lpstrFile;
    DWORD nMaxFile;
    LPSTR lpstrFileTitle;
    DWORD nMaxFileTitle;
    LPCSTR lpstrInitialDir;
    LPCSTR lpstrTitle;
    DWORD Flags;
    WORD nFileOffset;
    WORD nFileExtension;
    LPCSTR lpstrDefExt;
    LPARAM lCustData;
    FARPROC lpfnHook;
    LPCSTR lpTemplateName;
} Np2OpenFile;

__declspec(dllimport) HWND WINAPI FindTextA(Np2FindReplace *find);
__declspec(dllimport) HWND WINAPI ReplaceTextA(Np2FindReplace *find);
__declspec(dllimport) BOOL WINAPI GetOpenFileNameA(Np2OpenFile *open);
__declspec(dllimport) BOOL WINAPI GetSaveFileNameA(Np2OpenFile *open);

static const TBBUTTON np2_buttons[] = {
    {STD_FILENEW, IDM_NEW, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {STD_FILEOPEN, IDM_OPEN, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {STD_FILESAVE, IDM_SAVE, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
    {STD_CUT, IDM_CUT, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {STD_COPY, IDM_COPY, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {STD_PASTE, IDM_PASTE, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
    {STD_UNDO, IDM_UNDO, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
    {STD_FIND, IDM_FIND, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {STD_REPLACE, IDM_REPLACE, TBSTATE_ENABLED, TBSTYLE_BUTTON, {0, 0}, 0, 0},
    {0, 0, TBSTATE_ENABLED, TBSTYLE_SEP, {0, 0}, 0, 0},
};

/* Help strings for MenuHelp's popups: none, so only items show help. */
static UINT np2_help_ids[2];

static HINSTANCE np2_instance;
static HWND np2_frame;
static HWND np2_client;
static HWND np2_toolbar;
static HWND np2_status;
static HWND np2_tabs;
static HWND np2_find;
static HACCEL np2_accel;
static UINT np2_find_message;
static int np2_auto;
static int np2_tabbed;
static int np2_wrap;
static int np2_show_toolbar = 1;
static int np2_show_status = 1;
static DWORD np2_untitled;
static DWORD np2_step;
static DWORD np2_wait;
static DWORD np2_hold;
static DWORD np2_checkpoint;
static int np2_holding;
static int np2_in_box;
static DWORD np2_box_ticks;
static char np2_find_what[80];
static char np2_replace_with[80];
static Np2FindReplace np2_fr;
static char np2_text[NP2_TEXT];
static char np2_file[260];
static char np2_status_text[32];

/* ---- documents ----------------------------------------------------------------- */

static HWND np2_active(void)
{
    return np2_client != NULL ? (HWND) SendMessageA(np2_client, WM_MDIGETACTIVE, 0, 0) : NULL;
}

static HWND np2_edit_of(HWND child)
{
    return child != NULL ? GetDlgItem(child, NP2_ID_EDIT) : NULL;
}

static void np2_count(char *text, DWORD value)
{
    char digits[12];
    DWORD length = 0;

    do {
        digits[length++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (length > 0) {
        *text++ = digits[--length];
    }
    *text = '\0';
}

static int np2_tab_of(HWND child)
{
    int count = np2_tabs != NULL ? (int) SendMessageA(np2_tabs, TCM_GETITEMCOUNT, 0, 0) : 0;
    int index;

    for (index = 0; index < count; index++) {
        TCITEMA item;

        probe_zero(&item, sizeof(item));
        item.mask = TCIF_PARAM;
        SendMessageA(np2_tabs, TCM_GETITEMA, (WPARAM) index, (LPARAM) &item);
        if ((HWND) item.lParam == child) {
            return index;
        }
    }
    return -1;
}

static void np2_title(HWND child)
{
    char title[80];
    int tab;

    title[0] = '\0';
    GetWindowTextA(child, title, sizeof(title));
    tab = np2_tab_of(child);
    if (tab >= 0) {
        TCITEMA item;

        probe_zero(&item, sizeof(item));
        item.mask = TCIF_TEXT;
        item.pszText = title;
        SendMessageA(np2_tabs, TCM_SETITEMA, (WPARAM) tab, (LPARAM) &item);
    }
}

static void np2_documents_part(void)
{
    char text[24];
    int count = np2_tabs != NULL ? (int) SendMessageA(np2_tabs, TCM_GETITEMCOUNT, 0, 0) : 0;

    np2_count(text, (DWORD) count);
    lstrcatA(text, count == 1 ? " document" : " documents");
    if (np2_status != NULL) {
        SendMessageA(np2_status, SB_SETTEXTA, 3, (LPARAM) text);
        SendMessageA(np2_status, SB_SETTEXTA, 2, (LPARAM) (np2_tabbed ? "Tabs" : "Windows"));
    }
}

static HWND np2_new_document(const char *title)
{
    MDICREATESTRUCTA create;
    char name[32];
    HWND child;

    if (title == NULL) {
        np2_untitled++;
        lstrcpyA(name, "Untitled ");
        np2_count(name + 9, np2_untitled);
        title = name;
    }
    probe_zero(&create, sizeof(create));
    create.szClass = "W95T_NP2DOC";
    create.szTitle = title;
    create.hOwner = np2_instance;
    create.x = CW_USEDEFAULT;
    create.y = CW_USEDEFAULT;
    create.cx = CW_USEDEFAULT;
    create.cy = CW_USEDEFAULT;
    create.style = np2_tabbed ? WS_MAXIMIZE : 0;
    child = (HWND) SendMessageA(np2_client, WM_MDICREATE, 0, (LPARAM) &create);
    if (child != NULL && np2_tabs != NULL) {
        TCITEMA item;
        int count = (int) SendMessageA(np2_tabs, TCM_GETITEMCOUNT, 0, 0);

        probe_zero(&item, sizeof(item));
        item.mask = TCIF_TEXT | TCIF_PARAM;
        item.pszText = (LPSTR) title;
        item.lParam = (LPARAM) child;
        SendMessageA(np2_tabs, TCM_INSERTITEMA, (WPARAM) count, (LPARAM) &item);
        SendMessageA(np2_tabs, TCM_SETCURSEL, (WPARAM) count, 0);
    }
    np2_documents_part();
    return child;
}

static HWND np2_make_edit(HWND child, int wrap)
{
    DWORD style = WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_NOHIDESEL;
    HWND edit;
    RECT rect;

    if (!wrap) {
        style |= WS_HSCROLL | ES_AUTOHSCROLL;
    }
    GetClientRect(child, &rect);
    edit = CreateWindowExA(0, "EDIT", "", style, 0, 0, rect.right, rect.bottom, child,
                           (HMENU) NP2_ID_EDIT, np2_instance, NULL);
    SendMessageA(edit, EM_LIMITTEXT, NP2_TEXT - 1, 0);
    return edit;
}

static void np2_set_wrap(HWND child, int wrap)
{
    HWND old = np2_edit_of(child);
    HWND edit;
    BOOL modified;

    if (old == NULL) {
        return;
    }
    np2_text[0] = '\0';
    GetWindowTextA(old, np2_text, NP2_TEXT);
    modified = (BOOL) SendMessageA(old, EM_GETMODIFY, 0, 0);
    DestroyWindow(old);
    edit = np2_make_edit(child, wrap);
    SetWindowTextA(edit, np2_text);
    SendMessageA(edit, EM_SETMODIFY, modified, 0);
    SetFocus(edit);
}

/* Asks to save a modified document; answers FALSE when the user cancelled. */
static BOOL np2_save(HWND child, int ask_name);

static BOOL np2_query_close(HWND child)
{
    HWND edit = np2_edit_of(child);
    char title[80];
    char question[128];
    int answer;

    if (edit == NULL || !SendMessageA(edit, EM_GETMODIFY, 0, 0)) {
        return TRUE;
    }
    title[0] = '\0';
    GetWindowTextA(child, title, sizeof(title));
    lstrcpyA(question, "Save the changes to ");
    lstrcatA(question, title);
    lstrcatA(question, "?");
    np2_in_box = 1;
    np2_box_ticks = 0;
    answer = MessageBoxA(np2_frame, question, "Notepad 2", MB_YESNOCANCEL | MB_ICONEXCLAMATION);
    np2_in_box = 0;
    if (np2_auto) {
        probe_start("ask");
        probe_s32("r", answer);
        probe_end();
    }
    if (answer == IDCANCEL) {
        return FALSE;
    }
    if (answer == IDYES) {
        return np2_save(child, 0);
    }
    return TRUE;
}

/* ---- files ---------------------------------------------------------------- */

static BOOL np2_ask_file(BOOL save)
{
    Np2OpenFile open;

    probe_zero(&open, sizeof(open));
    open.lStructSize = sizeof(open);
    open.hwndOwner = np2_frame;
    open.lpstrFilter = "Text files (*.txt)\0*.txt\0All files (*.*)\0*.*\0";
    open.nFilterIndex = 1;
    open.lpstrFile = np2_file;
    open.nMaxFile = sizeof(np2_file);
    open.lpstrDefExt = "txt";
    if (save) {
        open.Flags = NP2_OFN_OVERWRITEPROMPT | NP2_OFN_HIDEREADONLY | NP2_OFN_PATHMUSTEXIST;
        return GetSaveFileNameA(&open);
    }
    open.Flags = NP2_OFN_FILEMUSTEXIST | NP2_OFN_HIDEREADONLY | NP2_OFN_PATHMUSTEXIST;
    return GetOpenFileNameA(&open);
}

static void np2_open(void)
{
    HANDLE file;
    DWORD length = 0;
    DWORD got = 0;
    HWND child;

    np2_file[0] = '\0';
    if (!np2_ask_file(FALSE)) {
        return;
    }
    file = CreateFileA(np2_file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        MessageBoxA(np2_frame, "The file cannot be opened.", "Notepad 2", MB_OK | MB_ICONHAND);
        return;
    }
    while (length + 1 < NP2_TEXT && ReadFile(file, np2_text + length, NP2_TEXT - 1 - length,
                                             &got, NULL) && got != 0) {
        length += got;
    }
    np2_text[length] = '\0';
    CloseHandle(file);
    child = np2_new_document(np2_file);
    if (child != NULL) {
        SetWindowTextA(np2_edit_of(child), np2_text);
        SendMessageA(np2_edit_of(child), EM_SETMODIFY, FALSE, 0);
    }
}

static BOOL np2_save(HWND child, int ask_name)
{
    HWND edit = np2_edit_of(child);
    HANDLE file;
    DWORD length;
    DWORD written = 0;
    char title[260];

    if (edit == NULL) {
        return FALSE;
    }
    title[0] = '\0';
    GetWindowTextA(child, title, sizeof(title));
    if (title[0] != '\0' && title[lstrlenA(title) - 1] == '*') {
        /* The mark of a modified document is not part of its name. */
        title[lstrlenA(title) - 1] = '\0';
    }
    if (ask_name || title[0] == '\0' || title[1] != ':') {
        lstrcpyA(np2_file, "");
        if (!np2_ask_file(TRUE)) {
            return FALSE;
        }
        lstrcpyA(title, np2_file);
    }
    length = (DWORD) GetWindowTextA(edit, np2_text, NP2_TEXT);
    file = CreateFileA(title, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE || !WriteFile(file, np2_text, length, &written, NULL) ||
        written != length) {
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
        }
        MessageBoxA(np2_frame, "The file cannot be saved.", "Notepad 2", MB_OK | MB_ICONHAND);
        return FALSE;
    }
    CloseHandle(file);
    SendMessageA(edit, EM_SETMODIFY, FALSE, 0);
    SetWindowTextA(child, title);
    np2_title(child);
    return TRUE;
}

/* ---- find and replace -------------------------------------------------------------- */

static char np2_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char) (c + 32) : c;
}

/* The match of np2_find_what in np2_text at or after @p from (or before, upwards), or -1. */
static long np2_search(long from, int down, int match_case)
{
    long text_length = lstrlenA(np2_text);
    long find_length = lstrlenA(np2_find_what);
    long at;

    if (find_length == 0) {
        return -1;
    }
    for (at = down ? from : from - find_length; at >= 0 && at + find_length <= text_length;
         at += down ? 1 : -1) {
        long index;

        for (index = 0; index < find_length; index++) {
            char a = np2_text[at + index];
            char b = np2_find_what[index];

            if (match_case ? a != b : np2_lower(a) != np2_lower(b)) {
                break;
            }
        }
        if (index == find_length) {
            return at;
        }
    }
    return -1;
}

static long np2_find_next(DWORD flags)
{
    HWND edit = np2_edit_of(np2_active());
    DWORD start = 0;
    DWORD end = 0;
    long at;

    if (edit == NULL) {
        return -1;
    }
    GetWindowTextA(edit, np2_text, NP2_TEXT);
    SendMessageA(edit, EM_GETSEL, (WPARAM) &start, (LPARAM) &end);
    at = np2_search((flags & NP2_FR_DOWN) != 0 ? (long) end : (long) start,
                    (flags & NP2_FR_DOWN) != 0, (flags & NP2_FR_MATCHCASE) != 0);
    if (at < 0) {
        if (!np2_auto) {
            MessageBoxA(np2_find != NULL ? np2_find : np2_frame, "Cannot find the text.",
                        "Notepad 2", MB_OK | MB_ICONASTERISK);
        }
        return -1;
    }
    SendMessageA(edit, EM_SETSEL, (WPARAM) at, (LPARAM) (at + lstrlenA(np2_find_what)));
    SendMessageA(edit, EM_SCROLLCARET, 0, 0);
    return at;
}

static DWORD np2_replace_all(DWORD flags)
{
    HWND edit = np2_edit_of(np2_active());
    DWORD count = 0;
    long at = 0;

    if (edit == NULL) {
        return 0;
    }
    SendMessageA(edit, EM_SETSEL, 0, 0);
    for (;;) {
        GetWindowTextA(edit, np2_text, NP2_TEXT);
        at = np2_search(at, 1, (flags & NP2_FR_MATCHCASE) != 0);
        if (at < 0) {
            break;
        }
        SendMessageA(edit, EM_SETSEL, (WPARAM) at, (LPARAM) (at + lstrlenA(np2_find_what)));
        SendMessageA(edit, EM_REPLACESEL, TRUE, (LPARAM) np2_replace_with);
        at += lstrlenA(np2_replace_with);
        count++;
    }
    return count;
}

static void np2_find_box(int replace)
{
    if (np2_find != NULL) {
        SetFocus(np2_find);
        return;
    }
    probe_zero(&np2_fr, sizeof(np2_fr));
    np2_fr.lStructSize = sizeof(np2_fr);
    np2_fr.hwndOwner = np2_frame;
    np2_fr.Flags = NP2_FR_DOWN | NP2_FR_HIDEWHOLEWORD;
    np2_fr.lpstrFindWhat = np2_find_what;
    np2_fr.wFindWhatLen = sizeof(np2_find_what);
    np2_fr.lpstrReplaceWith = np2_replace_with;
    np2_fr.wReplaceWithLen = sizeof(np2_replace_with);
    np2_find = replace ? ReplaceTextA(&np2_fr) : FindTextA(&np2_fr);
}

static void np2_find_message_arrived(const Np2FindReplace *find)
{
    if ((find->Flags & NP2_FR_DIALOGTERM) != 0) {
        np2_find = NULL;
    } else if ((find->Flags & NP2_FR_REPLACEALL) != 0) {
        DWORD count = np2_replace_all(find->Flags);

        if (np2_auto) {
            probe_start("replall");
            probe_u32("n", count);
            probe_end();
        }
    } else if ((find->Flags & NP2_FR_REPLACE) != 0) {
        HWND edit = np2_edit_of(np2_active());
        DWORD start = 0;
        DWORD end = 0;

        if (edit != NULL) {
            SendMessageA(edit, EM_GETSEL, (WPARAM) &start, (LPARAM) &end);
            if (end > start) {
                SendMessageA(edit, EM_REPLACESEL, TRUE, (LPARAM) np2_replace_with);
            }
        }
        np2_find_next(find->Flags | NP2_FR_DOWN);
    } else if ((find->Flags & NP2_FR_FINDNEXT) != 0) {
        long at = np2_find_next(find->Flags);

        if (np2_auto) {
            probe_start("found");
            probe_s32("at", at);
            probe_end();
        }
    }
}

/* ---- layout, status ------------------------------------------------------------------ */

static void np2_layout(void)
{
    RECT client;
    RECT part;
    long top = 0;
    long bottom;

    GetClientRect(np2_frame, &client);
    bottom = client.bottom;
    if (np2_toolbar != NULL) {
        ShowWindow(np2_toolbar, np2_show_toolbar ? SW_SHOW : SW_HIDE);
        if (np2_show_toolbar) {
            SendMessageA(np2_toolbar, TB_AUTOSIZE, 0, 0);
            GetWindowRect(np2_toolbar, &part);
            top = part.bottom - part.top;
        }
    }
    if (np2_status != NULL) {
        ShowWindow(np2_status, np2_show_status ? SW_SHOW : SW_HIDE);
        if (np2_show_status) {
            int parts[4];

            SendMessageA(np2_status, WM_SIZE, 0, 0);
            GetWindowRect(np2_status, &part);
            bottom -= part.bottom - part.top;
            parts[0] = client.right - 300 > 80 ? client.right - 300 : 80;
            parts[1] = parts[0] + 110;
            parts[2] = parts[1] + 70;
            parts[3] = -1;
            SendMessageA(np2_status, SB_SETPARTS, 4, (LPARAM) parts);
        }
    }
    if (np2_tabs != NULL) {
        ShowWindow(np2_tabs, np2_tabbed ? SW_SHOW : SW_HIDE);
        if (np2_tabbed) {
            RECT tab;

            tab.left = 0;
            tab.top = 0;
            tab.right = client.right;
            tab.bottom = 0;
            SendMessageA(np2_tabs, TCM_ADJUSTRECT, TRUE, (LPARAM) &tab);
            MoveWindow(np2_tabs, 0, top, client.right, tab.bottom - tab.top, TRUE);
            top += tab.bottom - tab.top;
        }
    }
    if (np2_client != NULL) {
        MoveWindow(np2_client, 0, top, client.right, bottom - top, TRUE);
    }
}

static void np2_caret_part(void)
{
    HWND edit = np2_edit_of(np2_active());
    char text[32];
    DWORD start = 0;
    DWORD end = 0;
    LRESULT line = 0;
    LRESULT index = 0;

    if (edit != NULL) {
        SendMessageA(edit, EM_GETSEL, (WPARAM) &start, (LPARAM) &end);
        line = SendMessageA(edit, EM_LINEFROMCHAR, (WPARAM) end, 0);
        index = SendMessageA(edit, EM_LINEINDEX, (WPARAM) line, 0);
    }
    lstrcpyA(text, "Ln ");
    np2_count(text + 3, (DWORD) line + 1);
    lstrcatA(text, ", Col ");
    np2_count(text + lstrlenA(text), (DWORD) (end - (DWORD) index) + 1);
    if (lstrcmpA(text, np2_status_text) != 0 && np2_status != NULL) {
        lstrcpyA(np2_status_text, text);
        SendMessageA(np2_status, SB_SETTEXTA, 1, (LPARAM) text);
    }
}

static void np2_check(UINT id, int on)
{
    CheckMenuItem(GetMenu(np2_frame), id, MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED));
}

static void np2_set_tabbed(int tabbed)
{
    HWND child = np2_active();

    np2_tabbed = tabbed;
    np2_check(IDM_TABBED, tabbed);
    if (np2_toolbar != NULL) {
        SendMessageA(np2_toolbar, TB_CHECKBUTTON, IDM_TABBED, MAKELONG(tabbed, 0));
    }
    if (child != NULL) {
        SendMessageA(np2_client, tabbed ? WM_MDIMAXIMIZE : WM_MDIRESTORE, (WPARAM) child, 0);
    }
    np2_layout();
    np2_documents_part();
}

/* ---- commands --------------------------------------------------------------------- */

static void np2_command(UINT id)
{
    HWND child = np2_active();
    HWND edit = np2_edit_of(child);

    switch (id) {
        case IDM_NEW:
            np2_new_document(NULL);
            break;
        case IDM_OPEN:
            np2_open();
            break;
        case IDM_SAVE:
        case IDM_SAVEAS:
            if (child != NULL) {
                np2_save(child, id == IDM_SAVEAS);
            }
            break;
        case IDM_CLOSE:
            if (child != NULL) {
                SendMessageA(child, WM_CLOSE, 0, 0);
            }
            break;
        case IDM_EXIT:
            PostMessageA(np2_frame, WM_CLOSE, 0, 0);
            break;
        case IDM_UNDO:
            SendMessageA(edit, EM_UNDO, 0, 0);
            break;
        case IDM_CUT:
            SendMessageA(edit, WM_CUT, 0, 0);
            break;
        case IDM_COPY:
            SendMessageA(edit, WM_COPY, 0, 0);
            break;
        case IDM_PASTE:
            SendMessageA(edit, WM_PASTE, 0, 0);
            break;
        case IDM_DELETE:
            SendMessageA(edit, WM_CLEAR, 0, 0);
            break;
        case IDM_SELECTALL:
            SendMessageA(edit, EM_SETSEL, 0, (LPARAM) -1);
            break;
        case IDM_FIND:
            np2_find_box(0);
            break;
        case IDM_REPLACE:
            np2_find_box(1);
            break;
        case IDM_FINDNEXT:
            if (np2_find_what[0] != '\0') {
                np2_find_next(np2_fr.Flags | NP2_FR_DOWN);
            } else {
                np2_find_box(0);
            }
            break;
        case IDM_TOOLBAR:
            np2_show_toolbar = !np2_show_toolbar;
            np2_check(IDM_TOOLBAR, np2_show_toolbar);
            np2_layout();
            break;
        case IDM_STATUSBAR:
            np2_show_status = !np2_show_status;
            np2_check(IDM_STATUSBAR, np2_show_status);
            np2_layout();
            break;
        case IDM_TABBED:
            np2_set_tabbed(!np2_tabbed);
            break;
        case IDM_WORDWRAP:
            np2_wrap = !np2_wrap;
            np2_check(IDM_WORDWRAP, np2_wrap);
            if (child != NULL) {
                np2_set_wrap(child, np2_wrap);
            }
            break;
        case IDM_CASCADE:
            SendMessageA(np2_client, WM_MDICASCADE, 0, 0);
            break;
        case IDM_TILEH:
            SendMessageA(np2_client, WM_MDITILE, MDITILE_HORIZONTAL, 0);
            break;
        case IDM_TILEV:
            SendMessageA(np2_client, WM_MDITILE, MDITILE_VERTICAL, 0);
            break;
        case IDM_ARRANGE:
            SendMessageA(np2_client, WM_MDIICONARRANGE, 0, 0);
            break;
        case IDM_ABOUT:
            MessageBoxA(np2_frame,
                        "Notepad 2\r\n\r\nA multiple-document editor on Windows 95's common "
                        "controls.",
                        "About Notepad 2", MB_OK | MB_ICONASTERISK);
            break;
        default:
            break;
    }
}

/* ---- the /auto script ------------------------------------------------------------- */

static void np2_trace_message(char kind, HWND window, UINT message, WPARAM wparam,
                              LPARAM lparam)
{
    if (!np2_auto || probe_quiet != 0) {
        return;
    }
    if (message == WM_NOTIFY && lparam != 0) {
        if (((const NMHDR *) lparam)->code == NM_CUSTOMDRAW) {
            return;
        }
        probe_trace_x(kind, window, message, wparam, lparam);
        probe_cc_notify(lparam);
    } else if (message == WM_COMMAND || message == WM_MENUSELECT || message == WM_MDIACTIVATE) {
        probe_trace(kind, window, message, wparam, lparam);
    }
}

static void np2_rect_line(const char *what, HWND window)
{
    RECT rect;

    rect.left = rect.top = rect.right = rect.bottom = 0;
    if (window != NULL) {
        GetWindowRect(window, &rect);
        MapWindowPoints(NULL, np2_frame, (POINT *) &rect, 2);
    }
    probe_start("rc");
    probe_str("of", what);
    probe_set("w", window);
    probe_rect("r", &rect);
    probe_end();
}

static void np2_state_line(const char *when)
{
    HWND child;
    char title[32];
    char part[32];
    LRESULT tab = np2_tabs != NULL ? SendMessageA(np2_tabs, TCM_GETCURSEL, 0, 0) : -1;
    LRESULT tabs = np2_tabs != NULL ? SendMessageA(np2_tabs, TCM_GETITEMCOUNT, 0, 0) : 0;

    /* The status timer may not have run since the last change. */
    np2_caret_part();
    child = np2_active();
    title[0] = '\0';
    if (child != NULL) {
        GetWindowTextA(child, title, sizeof(title));
    }
    probe_start("act");
    probe_str("when", when);
    probe_str("doc", title[0] != '\0' ? title : "-");
    probe_s32("tab", (long) tab);
    probe_s32("tabs", (long) tabs);
    probe_u32("zoom", child != NULL ? (DWORD) IsZoomed(child) : 0);
    probe_end();
    part[0] = '\0';
    if (np2_status != NULL) {
        SendMessageA(np2_status, SB_GETTEXTA, 1, (LPARAM) part);
    }
    probe_start("stat");
    probe_str("when", when);
    probe_str("caret", part[0] != '\0' ? part : "-");
    part[0] = '\0';
    if (np2_status != NULL) {
        SendMessageA(np2_status, SB_GETTEXTA, 2, (LPARAM) part);
    }
    probe_str("mode", part[0] != '\0' ? part : "-");
    probe_end();
}

static int np2_shot(const char *what)
{
    static const char digits[] = "0123456789ABCDEF";
    char name[4];
    MSG message;

    np2_checkpoint++;
    name[0] = 'P';
    name[1] = digits[(np2_checkpoint >> 4) & 15];
    name[2] = digits[np2_checkpoint & 15];
    name[3] = '\0';
    UpdateWindow(np2_frame);
    while (PeekMessageA(&message, NULL, WM_PAINT, WM_PAINT, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
    probe_in_park();
    probe_start("check");
    probe_str("f", name);
    probe_str("what", what);
    probe_end();
    probe_shot(name, 0);
    if (np2_hold != 0 && np2_checkpoint == np2_hold) {
        np2_holding = 1;
        probe_start("hold");
        probe_u32("n", np2_checkpoint);
        probe_end();
        return 0;
    }
    return 1;
}

static void np2_type_into_active(const char *text)
{
    HWND edit = np2_edit_of(np2_active());

    if (edit != NULL) {
        SendMessageA(edit, EM_SETSEL, (WPARAM) -1, (LPARAM) -1);
        SendMessageA(edit, EM_REPLACESEL, TRUE, (LPARAM) text);
    }
}

static void np2_click_button(UINT id)
{
    RECT rect;
    POINT point;
    LRESULT index = SendMessageA(np2_toolbar, TB_COMMANDTOINDEX, id, 0);

    rect.left = rect.top = rect.right = rect.bottom = 0;
    SendMessageA(np2_toolbar, TB_GETITEMRECT, (WPARAM) index, (LPARAM) &rect);
    point.x = (rect.left + rect.right) / 2;
    point.y = (rect.top + rect.bottom) / 2;
    ClientToScreen(np2_toolbar, &point);
    probe_in_click(point.x, point.y);
}

static void np2_click_tab(int index)
{
    RECT rect;
    POINT point;

    rect.left = rect.top = rect.right = rect.bottom = 0;
    SendMessageA(np2_tabs, TCM_GETITEMRECT, (WPARAM) index, (LPARAM) &rect);
    point.x = (rect.left + rect.right) / 2;
    point.y = (rect.top + rect.bottom) / 2;
    ClientToScreen(np2_tabs, &point);
    probe_in_click(point.x, point.y);
}

static void np2_children_lines(const char *when)
{
    HWND child = GetWindow(np2_client, GW_CHILD);
    DWORD index = 0;

    while (child != NULL && index < 8) {
        RECT rect;
        char title[24];

        GetWindowRect(child, &rect);
        MapWindowPoints(NULL, np2_client, (POINT *) &rect, 2);
        title[0] = '\0';
        GetWindowTextA(child, title, sizeof(title));
        probe_start("child");
        probe_str("when", when);
        probe_str("t", title[0] != '\0' ? title : "-");
        probe_rect("r", &rect);
        probe_end();
        child = GetWindow(child, GW_HWNDNEXT);
        index++;
    }
}

static int np2_auto_step(void)
{
    HWND child;

    switch (np2_step) {
        case 0:
            probe_phase("layout");
            np2_rect_line("toolbar", np2_toolbar);
            np2_rect_line("status", np2_status);
            np2_rect_line("client", np2_client);
            probe_phase("documents");
            np2_command(IDM_NEW);
            np2_type_into_active("The quick brown fox jumps over the lazy dog.\r\n");
            return 1;
        case 1:
            np2_command(IDM_NEW);
            np2_type_into_active("Second document\r\nwith a fox in it\r\n");
            np2_command(IDM_NEW);
            np2_type_into_active("Third document\r\n");
            SetFocus(np2_edit_of(np2_active()));
            probe_in_type("typed here");
            return 1;
        case 2:
            np2_caret_part();
            np2_state_line("three");
            np2_command(IDM_CASCADE);
            return np2_shot("cascade");
        case 3:
            np2_command(IDM_TILEH);
            np2_children_lines("tileh");
            return np2_shot("tile");
        case 4:
            probe_phase("toolbar");
            np2_command(IDM_CASCADE);
            np2_click_button(IDM_NEW);
            return 1;
        case 5:
            np2_state_line("new_button");
            probe_phase("tooltip");
            {
                RECT rect;
                POINT point;
                LRESULT index = SendMessageA(np2_toolbar, TB_COMMANDTOINDEX, IDM_FIND, 0);

                rect.left = rect.top = rect.right = rect.bottom = 0;
                SendMessageA(np2_toolbar, TB_GETITEMRECT, (WPARAM) index, (LPARAM) &rect);
                point.x = (rect.left + rect.right) / 2;
                point.y = (rect.top + rect.bottom) / 2;
                ClientToScreen(np2_toolbar, &point);
                probe_in_move(point.x, point.y);
            }
            np2_wait = 3;
            return 1;
        case 6:
            if (np2_wait > 0) {
                np2_wait--;
                return 0;
            }
            return np2_shot("tooltip");
        case 7:
            probe_phase("menuhelp");
            probe_in_watch(4000);
            probe_in_chord(VK_MENU, 'E');
            return 1;
        case 8:
            np2_state_line("menu_open");
            probe_in_key(VK_DOWN);
            return 1;
        case 9:
            {
                char text[40];

                text[0] = '\0';
                SendMessageA(np2_status, SB_GETTEXTA, SB_SIMPLEID, (LPARAM) text);
                probe_start("help");
                probe_str("t", text[0] != '\0' ? text : "-");
                probe_hex("simple", (DWORD) SendMessageA(np2_status, SB_ISSIMPLE, 0, 0));
                probe_end();
            }
            if (!np2_shot("menu_help")) {
                return 0;
            }
            probe_in_key(VK_ESCAPE);
            probe_in_key(VK_ESCAPE);
            return 1;
        case 10:
            probe_in_watch_off();
            probe_phase("tabbed");
            np2_command(IDM_TABBED);
            return 1;
        case 11:
            np2_state_line("tabbed");
            np2_rect_line("tabs", np2_tabs);
            np2_rect_line("client_tabbed", np2_client);
            if (!np2_shot("tabbed")) {
                return 0;
            }
            np2_click_tab(0);
            return 1;
        case 12:
            np2_state_line("tab0");
            probe_in_chord(VK_CONTROL, VK_F6);
            return 1;
        case 13:
            np2_state_line("ctrl_f6");
            np2_command(IDM_NEW);
            return 1;
        case 14:
            np2_state_line("new_tabbed");
            np2_command(IDM_TABBED);
            return 1;
        case 15:
            np2_state_line("windows");
            probe_phase("find");
            child = np2_new_document(NULL);
            np2_type_into_active("one fox, two fox, red fox, blue fox\r\n");
            SendMessageA(np2_edit_of(child), EM_SETSEL, 0, 0);
            lstrcpyA(np2_find_what, "fox");
            np2_command(IDM_FIND);
            return 1;
        case 16:
            if (np2_find != NULL) {
                PostMessageA(np2_find, WM_COMMAND, IDOK, 0);
            }
            return 1;
        case 17:
            if (!np2_shot("found")) {
                return 0;
            }
            if (np2_find != NULL) {
                PostMessageA(np2_find, WM_COMMAND, IDCANCEL, 0);
            }
            return 1;
        case 18:
            probe_phase("replace");
            lstrcpyA(np2_find_what, "fox");
            lstrcpyA(np2_replace_with, "cat");
            np2_command(IDM_REPLACE);
            return 1;
        case 19:
            if (np2_find != NULL) {
                /* psh2: Replace All in COMDLG32's box. */
                PostMessageA(np2_find, WM_COMMAND, 0x0401, 0);
            }
            return 1;
        case 20:
            {
                HWND edit = np2_edit_of(np2_active());
                char text[40];

                text[0] = '\0';
                if (edit != NULL) {
                    GetWindowTextA(edit, text, sizeof(text));
                }
                probe_start("replaced");
                probe_str("t", text[0] != '\0' ? text : "-");
                probe_end();
            }
            if (np2_find != NULL) {
                PostMessageA(np2_find, WM_COMMAND, IDCANCEL, 0);
            }
            return 1;
        case 21:
            probe_phase("wrap");
            np2_command(IDM_WORDWRAP);
            {
                HWND edit = np2_edit_of(np2_active());

                probe_start("wrap");
                probe_hex("style", edit != NULL ? (DWORD) GetWindowLongA(edit, GWL_STYLE) : 0);
                probe_end();
            }
            return np2_shot("wrapped");
        case 22:
            np2_command(IDM_WORDWRAP);
            probe_phase("close");
            child = np2_active();
            if (child != NULL) {
                PostMessageA(child, WM_CLOSE, 0, 0);
            }
            return 1;
        case 23:
            np2_state_line("closed_one");
            probe_phase("exit");
            PostMessageA(np2_frame, WM_CLOSE, 0, 0);
            return 1;
        default:
            return 0;
    }
}

/* Inside a message box's loop: the second tick photographs it, the third answers No. */
static void np2_box_tick(void)
{
    np2_box_ticks++;
    if (np2_box_ticks == 2) {
        np2_shot("question");
    } else if (np2_box_ticks == 3 && !np2_holding) {
        probe_in_key('N');
    }
}

static void np2_tick(void)
{
    if (np2_in_box) {
        np2_box_tick();
        return;
    }
    if (np2_holding) {
        return;
    }
    if (np2_auto_step()) {
        np2_step++;
    }
}

/* ---- procedures ---------------------------------------------------------------------- */

static LRESULT CALLBACK np2_document_proc(HWND window, UINT message, WPARAM wparam,
                                          LPARAM lparam)
{
    switch (message) {
        case WM_CREATE:
            np2_make_edit(window, np2_wrap);
            break;
        case WM_SIZE: {
            HWND edit = np2_edit_of(window);

            if (edit != NULL) {
                MoveWindow(edit, 0, 0, LOWORD(lparam), HIWORD(lparam), TRUE);
            }
            break;
        }
        case WM_SETFOCUS:
            SetFocus(np2_edit_of(window));
            return 0;
        case WM_COMMAND:
            if (LOWORD(wparam) == NP2_ID_EDIT && HIWORD(wparam) == EN_CHANGE) {
                char title[80];
                int length;

                title[0] = '\0';
                length = GetWindowTextA(window, title, sizeof(title) - 2);
                if (length > 0 && title[length - 1] != '*') {
                    title[length] = '*';
                    title[length + 1] = '\0';
                    SetWindowTextA(window, title);
                    np2_title(window);
                }
            }
            break;
        case WM_MDIACTIVATE:
            np2_trace_message(probe_ms_enter(), window, message, wparam, lparam);
            probe_ms_leave();
            if ((HWND) lparam == window && np2_tabs != NULL) {
                int tab = np2_tab_of(window);

                if (tab >= 0) {
                    SendMessageA(np2_tabs, TCM_SETCURSEL, (WPARAM) tab, 0);
                }
            }
            break;
        case WM_CLOSE:
            if (!np2_query_close(window)) {
                return 0;
            }
            break;
        case WM_DESTROY: {
            int tab = np2_tab_of(window);

            if (tab >= 0) {
                SendMessageA(np2_tabs, TCM_DELETEITEM, (WPARAM) tab, 0);
            }
            break;
        }
        default:
            break;
    }
    return DefMDIChildProcA(window, message, wparam, lparam);
}

static void np2_create_children(HWND frame)
{
    CLIENTCREATESTRUCT client;
    TBADDBITMAP own;
    TBBUTTON extra[2];

    if (probe_cc.CreateToolbarEx != NULL) {
        np2_toolbar = probe_cc.CreateToolbarEx(frame, WS_CHILD | WS_VISIBLE | TBSTYLE_TOOLTIPS |
                                                          CCS_TOP,
                                               NP2_ID_TOOLBAR, 15, HINST_COMMCTRL,
                                               IDB_STD_SMALL_COLOR, np2_buttons,
                                               sizeof(np2_buttons) / sizeof(np2_buttons[0]), 0, 0,
                                               16, 15, sizeof(TBBUTTON));
    }
    if (np2_toolbar != NULL) {
        LRESULT first;

        own.hInst = np2_instance;
        own.nID = NP2_TOOLBAR_BITMAP;
        first = SendMessageA(np2_toolbar, TB_ADDBITMAP, 2, (LPARAM) &own);
        probe_zero(extra, sizeof(extra));
        extra[0].iBitmap = (int) first;
        extra[0].idCommand = IDM_TABBED;
        extra[0].fsState = TBSTATE_ENABLED;
        extra[0].fsStyle = TBSTYLE_CHECK;
        extra[1].iBitmap = (int) first + 1;
        extra[1].idCommand = IDM_CASCADE;
        extra[1].fsState = TBSTATE_ENABLED;
        extra[1].fsStyle = TBSTYLE_BUTTON;
        SendMessageA(np2_toolbar, TB_ADDBUTTONSA, 2, (LPARAM) extra);
    }
    np2_status = CreateStatusWindowA(WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP, "Ready", frame,
                                     NP2_ID_STATUS);
    np2_tabs = CreateWindowExA(0, WC_TABCONTROLA, "", WS_CHILD | WS_CLIPSIBLINGS | TCS_FOCUSNEVER,
                               0, 0, 0, 0, frame, (HMENU) NP2_ID_TABS, np2_instance, NULL);
    if (np2_tabs != NULL) {
        SendMessageA(np2_tabs, WM_SETFONT, (WPARAM) GetStockObject(ANSI_VAR_FONT), FALSE);
    }
    client.hWindowMenu = GetSubMenu(GetMenu(frame), 3);
    client.idFirstChild = IDM_FIRSTCHILD;
    np2_client = CreateWindowExA(WS_EX_CLIENTEDGE, "MDICLIENT", NULL,
                                 WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_VSCROLL | WS_HSCROLL,
                                 0, 0, 0, 0, frame, (HMENU) NP2_ID_CLIENT, np2_instance, &client);
}

static LRESULT CALLBACK np2_frame_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result = 0;
    int handled = 1;

    np2_trace_message(kind, window, message, wparam, lparam);
    if (message == np2_find_message && np2_find_message != 0) {
        np2_find_message_arrived((const Np2FindReplace *) lparam);
    } else {
        switch (message) {
            case WM_CREATE:
                np2_frame = window;
                np2_create_children(window);
                break;
            case WM_SIZE:
                np2_layout();
                break;
            case WM_TIMER:
                if (wparam == NP2_TIMER) {
                    np2_tick();
                } else if (wparam == NP2_STATUS_TIMER) {
                    np2_caret_part();
                }
                break;
            case WM_MENUSELECT:
                if (probe_cc.MenuHelp != NULL && np2_status != NULL) {
                    probe_cc.MenuHelp(WM_MENUSELECT, wparam, lparam, GetMenu(window), np2_instance,
                                      np2_status, np2_help_ids);
                }
                handled = 0;
                break;
            case WM_NOTIFY: {
                const NMHDR *header = (const NMHDR *) lparam;

                if (header->code == TTN_NEEDTEXTA) {
                    TOOLTIPTEXTA *tip = (TOOLTIPTEXTA *) lparam;

                    tip->szText[0] = '\0';
                    LoadStringA(np2_instance, header->idFrom, tip->szText, sizeof(tip->szText));
                } else if (header->hwndFrom == np2_tabs && header->code == TCN_SELCHANGE) {
                    TCITEMA item;
                    int tab = (int) SendMessageA(np2_tabs, TCM_GETCURSEL, 0, 0);

                    probe_zero(&item, sizeof(item));
                    item.mask = TCIF_PARAM;
                    SendMessageA(np2_tabs, TCM_GETITEMA, (WPARAM) tab, (LPARAM) &item);
                    if (item.lParam != 0) {
                        SendMessageA(np2_client, WM_MDIACTIVATE, (WPARAM) item.lParam, 0);
                    }
                } else {
                    handled = 0;
                }
                break;
            }
            case WM_COMMAND:
                if (LOWORD(wparam) >= IDM_NEW && LOWORD(wparam) <= IDM_ABOUT) {
                    np2_command(LOWORD(wparam));
                } else {
                    handled = 0;
                }
                break;
            case WM_QUERYENDSESSION:
            case WM_CLOSE: {
                HWND child = GetWindow(np2_client, GW_CHILD);

                while (child != NULL) {
                    HWND next = GetWindow(child, GW_HWNDNEXT);

                    if (GetWindow(child, GW_OWNER) == NULL && !np2_query_close(child)) {
                        probe_ms_leave();
                        return 0;
                    }
                    child = next;
                }
                if (message == WM_QUERYENDSESSION) {
                    result = TRUE;
                } else {
                    DestroyWindow(window);
                }
                break;
            }
            case WM_DESTROY:
                PostQuitMessage(0);
                break;
            default:
                handled = 0;
                break;
        }
    }
    if (!handled) {
        result = DefFrameProcA(window, np2_client, message, wparam, lparam);
    }
    probe_ms_leave();
    return result;
}

/* ---- program -------------------------------------------------------------------------- */

static void np2_register(const char *name, WNDPROC proc, const char *icon, const char *menu,
                         int background)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = proc;
    wc.hInstance = np2_instance;
    wc.hIcon = LoadIconA(np2_instance, icon);
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (background + 1);
    wc.lpszMenuName = menu;
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

void w95t_entry(void)
{
    MSG message;

    probe_no_fault_box();
    np2_instance = GetModuleHandleA(NULL);
    np2_auto = probe_has_argument("/auto");
    np2_hold = probe_argument_hex("/hold");
    probe_begin(NP2_ID);
    if (np2_auto) {
        probe_in_init(NP2_ID);
        probe_env("start");
        probe_in_park();
    }
    InitCommonControls();
    probe_cc_bind(NULL);
    np2_find_message = RegisterWindowMessageA("commdlg_FindReplace");
    np2_accel = LoadAcceleratorsA(np2_instance, "NP2ACCEL");
    np2_register("W95T_NP2", np2_frame_proc, "NP2ICON", "NP2MENU", COLOR_APPWORKSPACE);
    np2_register("W95T_NP2DOC", np2_document_proc, "NP2DOC", NULL, COLOR_WINDOW);

    CreateWindowExA(0, "W95T_NP2", "Notepad 2", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 10, 10,
                    600, 440, NULL, NULL, np2_instance, NULL);
    if (np2_frame == NULL) {
        probe_check(0, "frame");
        probe_finish();
        return;
    }
    np2_check(IDM_TOOLBAR, 1);
    np2_check(IDM_STATUSBAR, 1);
    ShowWindow(np2_frame, SW_SHOW);
    UpdateWindow(np2_frame);
    np2_layout();
    if (!np2_auto) {
        np2_new_document(NULL);
    }
    SetTimer(np2_frame, NP2_STATUS_TIMER, 300, NULL);
    if (np2_auto) {
        SetForegroundWindow(np2_frame);
        SetTimer(np2_frame, NP2_TIMER, NP2_TICK_MS, NULL);
    }
    while (GetMessageA(&message, NULL, 0, 0)) {
        if (np2_find != NULL && IsDialogMessageA(np2_find, &message)) {
            continue;
        }
        if (np2_client != NULL && TranslateMDISysAccel(np2_client, &message)) {
            continue;
        }
        if (np2_accel != NULL && TranslateAcceleratorA(np2_frame, np2_accel, &message)) {
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    if (np2_auto) {
        probe_env("end");
        probe_check(!IsWindow(np2_frame), "closed");
    }
    probe_finish();
}
