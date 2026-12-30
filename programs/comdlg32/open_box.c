/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The old-style Open and Save As boxes, which Windows 95 shows for a call
 * without OFN_EXPLORER that names a hook or a template (run 10's Q93OPEN, run
 * 9's 86R). Save As is the same box, its title and its types' label its own,
 * its files there to be seen in gray (Q100OL03). Its own template is laid out as 86R measured. A
 * caller's is used as it is, its controls found by their standard ids and those it moved off the
 * box left where it put them, as WinRAR 2.00's Extract options box does with the files, their types
 * and the name.
 *
 * The hook sees what Windows 95's sees, in its order: every message before
 * the box handles it, the registered LBSELCHSTRING and FILEOKSTRING, and
 * WM_INITDIALOG last of the box's setup, with a copy of the structure, not
 * the caller's own.
 */

#include "comdlg32.h"

#define BOX_PATH 260
/* As much of lpstrDefExt as is put after a name. */
#define DEFAULT_EXTENSION 3
#define BOX_BOXES 8
#define BOX_PICTURE 16
#define BOX_PICTURES 3
#define BOX_DRIVE_TEXT 48
#define BOX_LABEL 32

/* COMMDLG's own notice to itself that the type chosen changed (Q93OPEN: cmb1's 0x8000). */
#define CMB1_CHOSEN 0x8000

/* Where a control the caller's flags leave out goes: disabled, hidden, 20x20 (86R, Q93OPEN). */
#define PUT_AWAY (-8000)
#define PUT_AWAY_SIZE 20

/* lst2: each open folder is drawn 4 pixels further in, its subfolders 4 past the last. */
#define FOLDER_STEP 4
#define PICTURE_GAP 4

/*
 * cmb2's item data, the picture COMMDLG draws: a fixed disk 4 and a CD-ROM 5
 * (86R). PROVISIONAL: the other kinds were not measured.
 */
#define DRIVE_PICTURE_REMOVABLE 2
#define DRIVE_PICTURE_REMOTE 3
#define DRIVE_PICTURE_FIXED 4
#define DRIVE_PICTURE_CDROM 5
#define DRIVE_PICTURE_RAMDISK 6

typedef struct
{
    OPENFILENAMEA *caller;
    /* What the hook is given at WM_INITDIALOG and FILEOKSTRING (Q93OPEN `l=other`). */
    OPENFILENAMEA copy;
    LPOFNHOOKPROC hook;
    HWND hwnd;
    DWORD thread;
    HGDIOBJ font;
    int text_height;
    /* lst2's open folders, c:\ and each below it, above their subfolders. */
    int depth;
    BOOL ready;
    BOOL save;
    UINT lbselch;
    UINT fileok;
    /* The last error the caller is left with: a typed name's check (Q93OPEN std, 0x10B). */
    DWORD left;
    DWORD error;
    HICON pictures[BOX_PICTURES];
    char pattern[BOX_PATH];
    char start[BOX_PATH];
} OpenBox;

static CRITICAL_SECTION boxes_lock;
static OpenBox *boxes[BOX_BOXES];

static void zero_bytes(void *to, DWORD size)
{
    BYTE *at = (BYTE *) to;

    while (size-- != 0) {
        *at++ = 0;
    }
}

static void copy_bytes(void *to, const void *from, DWORD size)
{
    BYTE *at = (BYTE *) to;
    const BYTE *source = (const BYTE *) from;

    while (size-- != 0) {
        *at++ = *source++;
    }
}

static BOOL has_wildcards(const char *text)
{
    for (; *text != '\0'; text++) {
        if (*text == '*' || *text == '?') {
            return TRUE;
        }
    }

    return FALSE;
}

static BOOL is_dot_name(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

/*
 * A name stored all in capitals is drawn in lower case, one with a small
 * letter as it is (Q93OPEN std: A.TXT drawn a.txt, mixed.Txt as it is), and
 * one with a letter past ASCII as it is too (99O2:54, 58: \311T\311.TXT and
 * CAF\351.TXT drawn as stored).
 */
static void lower_if_capitals(char *text)
{
    const char *at;

    for (at = text; *at != '\0'; at++) {
        if ((*at >= 'a' && *at <= 'z') || (unsigned char) *at >= 0x80) {
            return;
        }
    }
    CharLowerA(text);
}

/*
 * The order in which Windows 95's old-style lists have their names: capitals
 * and small letters alike, a character past ASCII before every ASCII one
 * (99O2:30-33: \311T\311.TXT before A.TXT, CAF\351.TXT after B.DAT).
 * PROVISIONAL: whether every sorted list of Windows 95's does so was not
 * measured, only the old box's.
 */
static int listed_order(const char *left, const char *right)
{
    for (;; left++, right++) {
        int a = (unsigned char) *left;
        int b = (unsigned char) *right;

        a = a >= 'a' && a <= 'z' ? a - 'a' + 'A' : a;
        b = b >= 'a' && b <= 'z' ? b - 'a' + 'A' : b;
        a = (signed char) a;
        b = (signed char) b;
        if (a != b || a == 0) {
            return a - b;
        }
    }
}

/* A name put in its place in a list kept in that order. */
static void list_in_order(HWND list, const char *name)
{
    LRESULT count = SendMessageA(list, LB_GETCOUNT, 0, 0);
    LRESULT at;
    char item[BOX_PATH];

    for (at = 0; at < count; at++) {
        item[0] = '\0';
        if (SendMessageA(list, LB_GETTEXTLEN, (WPARAM) at, 0) < BOX_PATH) {
            SendMessageA(list, LB_GETTEXT, (WPARAM) at, (LPARAM) item);
        }
        if (listed_order(name, item) < 0) {
            break;
        }
    }
    SendMessageA(list, LB_INSERTSTRING, (WPARAM) at, (LPARAM) name);
}

/* A file's or a folder's name as the box lists it: with OFN_NOLONGNAMES the short one it has. */
static const char *listed_name(const OpenBox *box, const WIN32_FIND_DATAA *found)
{
    return (box->copy.Flags & OFN_NOLONGNAMES) != 0 && found->cAlternateFileName[0] != '\0'
               ? found->cAlternateFileName
               : found->cFileName;
}

static void shown_name(const char *name, char *shown, int size)
{
    lstrcpynA(shown, name, size);
    lower_if_capitals(shown);
}

void open_box_start(void)
{
    InitializeCriticalSection(&boxes_lock);
}

static BOOL box_add(OpenBox *box)
{
    BOOL added = FALSE;
    int at;

    EnterCriticalSection(&boxes_lock);
    for (at = 0; at < BOX_BOXES && !added; at++) {
        if (boxes[at] == NULL) {
            boxes[at] = box;
            added = TRUE;
        }
    }
    LeaveCriticalSection(&boxes_lock);

    return added;
}

static void box_remove(const OpenBox *box)
{
    int at;

    EnterCriticalSection(&boxes_lock);
    for (at = 0; at < BOX_BOXES; at++) {
        if (boxes[at] == box) {
            boxes[at] = NULL;
        }
    }
    LeaveCriticalSection(&boxes_lock);
}

/*
 * The box a window is, or the one this thread is opening, which takes the
 * window at its first message: the hook sees WM_SETFONT and the lists'
 * WM_MEASUREITEM before WM_INITDIALOG (Q93OPEN), so the box must be known
 * from the window's first message on.
 */
static OpenBox *box_of(HWND hwnd)
{
    OpenBox *found = NULL;
    DWORD thread = GetCurrentThreadId();
    int at;

    EnterCriticalSection(&boxes_lock);
    for (at = 0; at < BOX_BOXES && found == NULL; at++) {
        if (boxes[at] != NULL && boxes[at]->hwnd == hwnd) {
            found = boxes[at];
        }
    }
    for (at = 0; at < BOX_BOXES && found == NULL; at++) {
        if (boxes[at] != NULL && boxes[at]->hwnd == NULL && boxes[at]->thread == thread) {
            found = boxes[at];
            found->hwnd = hwnd;
        }
    }
    LeaveCriticalSection(&boxes_lock);

    return found;
}

static UINT box_hook(const OpenBox *box, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (box->hook == NULL) {
        return 0;
    }

    return box->hook(box->hwnd, message, wparam, lparam);
}

/* LBSELCHSTRING: the control's id, and the index chosen with CD_LBSELCHANGE (Q93OPEN). */
static void box_notify(const OpenBox *box, int id, int index)
{
    (void) box_hook(box, box->lbselch, (WPARAM) id, MAKELPARAM(index, CD_LBSELCHANGE));
}

static void put_away(HWND hwnd, int id)
{
    HWND control = GetDlgItem(hwnd, id);

    if (control != NULL) {
        EnableWindow(control, FALSE);
        ShowWindow(control, SW_HIDE);
        MoveWindow(control, PUT_AWAY, PUT_AWAY, PUT_AWAY_SIZE, PUT_AWAY_SIZE, FALSE);
    }
}

static int box_text_height(OpenBox *box)
{
    if (box->text_height == 0) {
        TEXTMETRICA metrics;
        HDC dc = GetDC(box->hwnd);
        HGDIOBJ old = box->font != NULL ? SelectObject(dc, box->font) : NULL;

        zero_bytes(&metrics, sizeof(metrics));
        if (GetTextMetricsA(dc, &metrics)) {
            box->text_height = (int) metrics.tmHeight;
        }
        if (old != NULL) {
            SelectObject(dc, old);
        }
        ReleaseDC(box->hwnd, dc);
        if (box->text_height <= 0) {
            box->text_height = BOX_PICTURE;
        }
    }

    return box->text_height;
}

/* The text's height, and 16 for the folders and drives beside their pictures (86R: 13, 16, 16). */
static void box_measure(OpenBox *box, MEASUREITEMSTRUCT *item)
{
    int height = box_text_height(box);

    if ((item->CtlID == LST2 || item->CtlID == CMB2) && height < BOX_PICTURE) {
        height = BOX_PICTURE;
    }
    item->itemHeight = (UINT) height;
}

static void box_draw(OpenBox *box, const DRAWITEMSTRUCT *item)
{
    char text[BOX_PATH];
    char shown[BOX_PATH];
    RECT mark;
    SIZE extent;
    HICON picture = NULL;
    HDC dc = item->hDC;
    int x = (int) item->rcItem.left + 2;
    int height = (int) (item->rcItem.bottom - item->rcItem.top);
    int index = (int) item->itemID;
    HGDIOBJ old;
    BOOL lit;

    FillRect(dc, &item->rcItem, GetSysColorBrush(COLOR_WINDOW));
    if (index < 0) {
        if ((item->itemState & ODS_FOCUS) != 0) {
            DrawFocusRect(dc, &item->rcItem);
        }
        return;
    }
    text[0] = '\0';
    if (item->CtlType == ODT_COMBOBOX) {
        if (SendMessageA(item->hwndItem, CB_GETLBTEXTLEN, (WPARAM) index, 0) < BOX_PATH) {
            SendMessageA(item->hwndItem, CB_GETLBTEXT, (WPARAM) index, (LPARAM) text);
        }
    } else if (SendMessageA(item->hwndItem, LB_GETTEXTLEN, (WPARAM) index, 0) < BOX_PATH) {
        SendMessageA(item->hwndItem, LB_GETTEXT, (WPARAM) index, (LPARAM) text);
    }
    shown_name(text, shown, sizeof(shown));
    if (item->CtlID == LST2) {
        int level = index < box->depth ? index : box->depth;

        x = (int) item->rcItem.left + PICTURE_GAP + FOLDER_STEP * level;
        picture = box->pictures[index < box->depth ? 0 : 1];
    } else if (item->CtlID == CMB2) {
        x = (int) item->rcItem.left + PICTURE_GAP;
        picture = box->pictures[2];
    }
    if (picture != NULL) {
        DrawIconEx(dc, x, (int) item->rcItem.top + (height - BOX_PICTURE) / 2, picture, BOX_PICTURE,
                   BOX_PICTURE, 0, NULL, DI_NORMAL);
    }
    if (item->CtlID == LST2 || item->CtlID == CMB2) {
        x += BOX_PICTURE + PICTURE_GAP;
    }
    old = box->font != NULL ? SelectObject(dc, box->font) : NULL;
    extent.cx = 0;
    extent.cy = 0;
    GetTextExtentPoint32A(dc, shown, lstrlenA(shown), &extent);
    mark.left = x - 1;
    mark.top = item->rcItem.top;
    mark.right = x + extent.cx + 1;
    mark.bottom = item->rcItem.bottom;
    /* A folder chosen in a list without the focus is not lit (Q93OPEN std's picture). */
    lit = (item->itemState & ODS_SELECTED) != 0 &&
          (item->CtlType == ODT_COMBOBOX || GetFocus() == item->hwndItem);
    if (lit) {
        FillRect(dc, &mark, GetSysColorBrush(COLOR_HIGHLIGHT));
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(lit                                ? COLOR_HIGHLIGHTTEXT
                                 : box->save && item->CtlID == LST1 ? COLOR_GRAYTEXT
                                                                    : COLOR_WINDOWTEXT));
    TextOutA(dc, x, (int) item->rcItem.top + (height - box_text_height(box)) / 2, shown,
             lstrlenA(shown));
    if ((item->itemState & ODS_FOCUS) != 0) {
        DrawFocusRect(dc, &mark);
    }
    if (old != NULL) {
        SelectObject(dc, old);
    }
}

/*
 * lst1: the files the type's patterns name, but hidden ones (Q93OPEN std:
 * read-only and system files listed, HID.TXT not), in the list's own order.
 */
static void box_files(OpenBox *box)
{
    HWND list = GetDlgItem(box->hwnd, LST1);
    char patterns[BOX_PATH];
    char *at = patterns;
    WIN32_FIND_DATAA found;

    if (list == NULL) {
        return;
    }
    SendMessageA(list, WM_SETREDRAW, FALSE, 0);
    SendMessageA(list, LB_RESETCONTENT, 0, 0);
    lstrcpynA(patterns, box->pattern, sizeof(patterns));
    for (;;) {
        char *end = at;
        BOOL last;
        HANDLE search;

        while (*end != '\0' && *end != ';') {
            end++;
        }
        last = *end == '\0';
        *end = '\0';
        while (*at == ' ') {
            at++;
        }
        search = *at != '\0' ? FindFirstFileA(at, &found) : INVALID_HANDLE_VALUE;
        if (search != INVALID_HANDLE_VALUE) {
            do {
                const char *name = listed_name(box, &found);

                if ((found.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN)) ==
                        0 &&
                    SendMessageA(list, LB_FINDSTRINGEXACT, (WPARAM) -1, (LPARAM) name) == LB_ERR) {
                    list_in_order(list, name);
                }
            } while (FindNextFileA(search, &found));
            FindClose(search);
        }
        if (last) {
            break;
        }
        at = end + 1;
    }
    SendMessageA(list, WM_SETREDRAW, TRUE, 0);
}

/*
 * The current folder spelled as it was set, a short name kept short, and in
 * lower case when that leaves no small letter: lpstrInitialDir given as
 * c:\...\mixedcase, MIXEDC~1 or Upper shows so (99O2:214-283), C:\WinRAR
 * as the installer named it (Q94XTRC), C:\W95T\TMP\Q93 as c:\w95t\tmp\q93
 * (Q93OPEN).
 */
static void shown_folder(const OpenBox *box, char *path, int size)
{
    path[0] = '\0';
    GetCurrentDirectoryA((DWORD) size, path);
    if ((box->copy.Flags & OFN_NOLONGNAMES) != 0) {
        GetShortPathNameA(path, path, (DWORD) size);
    }
    lower_if_capitals(path);
}

/*
 * stc1 shows the folder whole when it fits, or with the folders just above
 * the last left out for "...", as few as make it fit (99O2:122:
 * C:\W95T\TMP\Q99O\MixedCase is C:\W95T\TMP\...\MixedCase).
 */
static void show_folder_line(const OpenBox *box, const char *path)
{
    HWND line = GetDlgItem(box->hwnd, STC1);
    char shown[BOX_PATH];
    const char *last = path;
    const char *at;
    RECT room;
    HDC dc;
    HGDIOBJ old;
    int cut;

    if (line == NULL) {
        return;
    }
    for (at = path; *at != '\0'; at++) {
        if (*at == '\\' && at[1] != '\0') {
            last = at;
        }
    }
    GetClientRect(line, &room);
    dc = GetDC(line);
    old = SelectObject(dc, (HGDIOBJ) SendMessageA(line, WM_GETFONT, 0, 0));
    lstrcpynA(shown, path, sizeof(shown));
    /* Cut at each \ before the last folder's, from the right, until it fits. */
    for (cut = (int) (last - path); cut > 2; cut--) {
        SIZE extent;

        if (!GetTextExtentPoint32A(dc, shown, lstrlenA(shown), &extent) ||
            extent.cx <= room.right - room.left) {
            break;
        }
        while (cut > 2 && path[cut - 1] != '\\') {
            cut--;
        }
        if (cut < 3 || lstrlenA(last) + cut + 4 >= BOX_PATH) {
            break;
        }
        lstrcpynA(shown, path, cut + 1);
        lstrcatA(shown, "...");
        lstrcatA(shown, last);
    }
    SelectObject(dc, old);
    ReleaseDC(line, dc);
    SetWindowTextA(line, shown);
}

/*
 * stc1 and lst2: the current folder as shown_folder spells it, its path one
 * folder an item from c:\ down, then its subfolders by their names as stored,
 * sorted (Q93OPEN init and nav), with drawing off meanwhile: Windows 95's draws
 * no row before its LBSELCHSTRING, every row at the next paint (Q93OPEN nav).
 * PROVISIONAL: hidden folders are left out, as hidden files are.
 */
static void box_folders(OpenBox *box)
{
    HWND list = GetDlgItem(box->hwnd, LST2);
    char path[BOX_PATH];
    char part[BOX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE search;
    int length;
    int at;

    shown_folder(box, path, sizeof(path));
    show_folder_line(box, path);
    box->depth = 0;
    if (list != NULL) {
        SendMessageA(list, WM_SETREDRAW, FALSE, 0);
        SendMessageA(list, LB_RESETCONTENT, 0, 0);
        search = FindFirstFileA("*.*", &found);
        if (search != INVALID_HANDLE_VALUE) {
            do {
                if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 &&
                    (found.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) == 0 &&
                    !is_dot_name(found.cFileName)) {
                    list_in_order(list, listed_name(box, &found));
                }
            } while (FindNextFileA(search, &found));
            FindClose(search);
        }
        /* The open path goes above the subfolders, in its own order. */
        length = lstrlenA(path);
        if (length >= 2 && path[1] == ':') {
            part[0] = path[0];
            part[1] = ':';
            part[2] = '\\';
            part[3] = '\0';
            SendMessageA(list, LB_INSERTSTRING, (WPARAM) box->depth++, (LPARAM) part);
            for (at = 3; at < length; at++) {
                int used = 0;

                while (at < length && path[at] != '\\') {
                    part[used++] = path[at++];
                }
                part[used] = '\0';
                if (used > 0) {
                    SendMessageA(list, LB_INSERTSTRING, (WPARAM) box->depth++, (LPARAM) part);
                }
            }
        }
        SendMessageA(list, LB_SETCURSEL, (WPARAM) (box->depth - 1), 0);
        SendMessageA(list, WM_SETREDRAW, TRUE, 0);
    }
    box_files(box);
}

static DWORD drive_picture(UINT type)
{
    switch (type) {
    case DRIVE_REMOVABLE:
        return DRIVE_PICTURE_REMOVABLE;
    case DRIVE_REMOTE:
        return DRIVE_PICTURE_REMOTE;
    case DRIVE_CDROM:
        return DRIVE_PICTURE_CDROM;
    case DRIVE_RAMDISK:
        return DRIVE_PICTURE_RAMDISK;
    default:
        return DRIVE_PICTURE_FIXED;
    }
}

/*
 * cmb2: "c: " and the volume's label in lower case for a drive whose label
 * reads, so "c: " for one with none; "e:" alone for one that does not read,
 * as a CD-ROM with no disc (86R, Q93OPEN). A floppy drive is not read.
 */
static int box_drives(OpenBox *box)
{
    HWND combo = GetDlgItem(box->hwnd, CMB2);
    DWORD drives = GetLogicalDrives();
    char root[4];
    char text[BOX_DRIVE_TEXT];
    char label[BOX_LABEL];
    char path[BOX_PATH];
    LRESULT chosen;
    int letter;

    if (combo == NULL) {
        return 0;
    }
    path[0] = '\0';
    GetCurrentDirectoryA(sizeof(path), path);
    CharLowerA(path);
    SendMessageA(combo, CB_RESETCONTENT, 0, 0);
    root[1] = ':';
    root[2] = '\\';
    root[3] = '\0';
    for (letter = 0; letter < 26; letter++) {
        UINT type;
        LRESULT index;

        if ((drives & (1UL << letter)) == 0) {
            continue;
        }
        root[0] = (char) ('a' + letter);
        type = GetDriveTypeA(root);
        text[0] = root[0];
        text[1] = ':';
        text[2] = '\0';
        label[0] = '\0';
        if (type != DRIVE_REMOVABLE &&
            GetVolumeInformationA(root, label, sizeof(label), NULL, NULL, NULL, NULL, 0)) {
            CharLowerA(label);
            text[2] = ' ';
            text[3] = '\0';
            lstrcatA(text, label);
        }
        index = SendMessageA(combo, CB_ADDSTRING, 0, (LPARAM) text);
        SendMessageA(combo, CB_SETITEMDATA, (WPARAM) index, (LPARAM) drive_picture(type));
    }
    text[0] = path[0];
    text[1] = ':';
    text[2] = '\0';
    chosen = SendMessageA(combo, CB_FINDSTRING, (WPARAM) -1, (LPARAM) text);
    if (chosen == CB_ERR) {
        chosen = 0;
    }
    SendMessageA(combo, CB_SETCURSEL, (WPARAM) chosen, 0);

    return (int) chosen;
}

/*
 * cmb1's choice: its pattern is the one lst1 shows, and edt1 takes it while
 * it holds no name (empty, or a pattern itself). PROVISIONAL: no filter at
 * all lists every file; lpstrCustomFilter is not offered.
 */
static void box_type_chosen(OpenBox *box)
{
    HWND types = GetDlgItem(box->hwnd, CMB1);
    LRESULT index = types != NULL ? SendMessageA(types, CB_GETCURSEL, 0, 0) : CB_ERR;
    char text[BOX_PATH];

    lstrcpyA(box->pattern, "*.*");
    if (index != CB_ERR && box->copy.lpstrFilter != NULL) {
        LRESULT offset = SendMessageA(types, CB_GETITEMDATA, (WPARAM) index, 0);

        if (offset != CB_ERR) {
            lstrcpynA(box->pattern, box->copy.lpstrFilter + offset, sizeof(box->pattern));
        }
    }
    text[0] = '\0';
    GetDlgItemTextA(box->hwnd, EDT1, text, sizeof(text));
    if (text[0] == '\0' || has_wildcards(text)) {
        SetDlgItemTextA(box->hwnd, EDT1, box->pattern);
    }
    if (box->ready) {
        box_files(box);
    }
    box_notify(box, CMB1, (int) index);
}

static void box_folder_opened(OpenBox *box)
{
    HWND list = GetDlgItem(box->hwnd, LST2);
    LRESULT index = list != NULL ? SendMessageA(list, LB_GETCURSEL, 0, 0) : LB_ERR;
    char target[BOX_PATH];
    char name[BOX_PATH];
    int length;
    int at;

    if (index == LB_ERR) {
        return;
    }
    target[0] = '\0';
    if (index < box->depth) {
        /* An open folder: the path down to it. */
        for (at = 0; at <= index; at++) {
            name[0] = '\0';
            if (SendMessageA(list, LB_GETTEXTLEN, (WPARAM) at, 0) < BOX_PATH) {
                SendMessageA(list, LB_GETTEXT, (WPARAM) at, (LPARAM) name);
            }
            if (lstrlenA(target) + lstrlenA(name) + 2 > BOX_PATH) {
                return;
            }
            if (at > 1) {
                lstrcatA(target, "\\");
            }
            lstrcatA(target, name);
        }
    } else {
        GetCurrentDirectoryA(sizeof(target), target);
        name[0] = '\0';
        if (SendMessageA(list, LB_GETTEXTLEN, (WPARAM) index, 0) < BOX_PATH) {
            SendMessageA(list, LB_GETTEXT, (WPARAM) index, (LPARAM) name);
        }
        length = lstrlenA(target);
        if (length + lstrlenA(name) + 2 > BOX_PATH) {
            return;
        }
        if (length > 0 && target[length - 1] != '\\') {
            lstrcatA(target, "\\");
        }
        lstrcatA(target, name);
    }
    if (!SetCurrentDirectoryA(target)) {
        return;
    }
    box_folders(box);
    box_notify(box, LST2, box->depth - 1);
}

/* PROVISIONAL: a drive goes to its current folder, or its root; not measured. */
static void box_drive_chosen(OpenBox *box)
{
    HWND combo = GetDlgItem(box->hwnd, CMB2);
    LRESULT index = combo != NULL ? SendMessageA(combo, CB_GETCURSEL, 0, 0) : CB_ERR;
    char text[BOX_DRIVE_TEXT];
    char root[4];

    if (index == CB_ERR ||
        SendMessageA(combo, CB_GETLBTEXTLEN, (WPARAM) index, 0) >= BOX_DRIVE_TEXT) {
        return;
    }
    SendMessageA(combo, CB_GETLBTEXT, (WPARAM) index, (LPARAM) text);
    root[0] = text[0];
    root[1] = ':';
    root[2] = '\0';
    if (!SetCurrentDirectoryA(root)) {
        root[2] = '\\';
        root[3] = '\0';
        if (!SetCurrentDirectoryA(root)) {
            box_drives(box);
            return;
        }
    }
    box_folders(box);
    box_notify(box, CMB2, (int) index);
}

/* A file chosen in lst1 goes to edt1 as it is drawn, chosen whole (99O2:69-70: sel=0,5). */
static void box_file_chosen(OpenBox *box)
{
    HWND list = GetDlgItem(box->hwnd, LST1);
    LRESULT index = list != NULL ? SendMessageA(list, LB_GETCURSEL, 0, 0) : LB_ERR;
    char name[BOX_PATH];
    char shown[BOX_PATH];

    if (index == LB_ERR || SendMessageA(list, LB_GETTEXTLEN, (WPARAM) index, 0) >= BOX_PATH) {
        return;
    }
    SendMessageA(list, LB_GETTEXT, (WPARAM) index, (LPARAM) name);
    shown_name(name, shown, sizeof(shown));
    SetDlgItemTextA(box->hwnd, EDT1, shown);
    SendDlgItemMessageA(box->hwnd, EDT1, EM_SETSEL, 0, -1);
    box_notify(box, LST1, (int) index);
}

/* The offset of the name, after the last \ or :. */
static int name_offset(const char *path)
{
    int offset = 0;
    int at;

    for (at = 0; path[at] != '\0'; at++) {
        if (path[at] == '\\' || path[at] == ':') {
            offset = at + 1;
        }
    }

    return offset;
}

/* After the name's last dot, or the end when it has none (Q93OPEN: `_` gives 1). */
static int extension_offset(const char *path, int offset)
{
    int extension = lstrlenA(path);
    int at;

    for (at = offset; path[at] != '\0'; at++) {
        if (path[at] == '.') {
            extension = at + 1;
        }
    }

    return extension;
}

/* PROVISIONAL: our own words, since Windows 95's refusals were not measured. */
static void box_refuse(const OpenBox *box, const char *name, const char *why)
{
    char text[BOX_PATH + 96];
    char title[96];

    lstrcpynA(text, name, BOX_PATH);
    lstrcatA(text, "\n");
    lstrcatA(text, why);
    title[0] = '\0';
    GetWindowTextA(box->hwnd, title, sizeof(title));
    MessageBoxA(box->hwnd, text, title, MB_OK | MB_ICONEXCLAMATION);
}

/* PROVISIONAL: our own words here too, and No keeps the box. */
static BOOL box_replaces(const OpenBox *box, const char *name)
{
    char text[BOX_PATH + 96];
    char title[96];

    lstrcpynA(text, name, BOX_PATH);
    lstrcatA(text, "\nThis file is already there. Do you want to replace it?");
    title[0] = '\0';
    GetWindowTextA(box->hwnd, title, sizeof(title));

    return MessageBoxA(box->hwnd, text, title, MB_YESNO | MB_ICONEXCLAMATION | MB_DEFBUTTON2) ==
           IDYES;
}

static BOOL folder_of_exists(const char *path)
{
    char folder[BOX_PATH];
    int offset = name_offset(path);
    DWORD attributes;

    if (offset <= 0 || offset >= BOX_PATH) {
        return TRUE;
    }
    lstrcpynA(folder, path, offset + 1);
    if (offset > 3 && folder[offset - 1] == '\\') {
        folder[offset - 1] = '\0';
    }
    attributes = GetFileAttributesA(folder);

    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

/* The program is told which of its filters was chosen last, however the box ends. */
static void box_filter_told(const OpenBox *box)
{
    HWND types = GetDlgItem(box->hwnd, CMB1);
    LRESULT index = types != NULL && box->copy.lpstrFilter != NULL
                        ? SendMessageA(types, CB_GETCURSEL, 0, 0)
                        : CB_ERR;

    if (index != CB_ERR) {
        box->caller->nFilterIndex = (DWORD) index + 1;
    }
}

/*
 * What the program is given beside the name typed: the short names of what is
 * there with OFN_NOLONGNAMES, and lpstrDefExt's first three characters after a
 * name with no extension that no file has (PROVISIONAL here: only Windows
 * 95's box for 16-bit programs was asked, gui.w16_cdlg).
 */
static void complete_name(const OpenBox *box, char *path, int size)
{
    const char *extension = box->copy.lpstrDefExt;
    char folder[BOX_PATH];
    char name[BOX_PATH];
    int offset = name_offset(path);
    int length = lstrlenA(path);

    if (extension != NULL && extension[0] != '\0' && extension_offset(path, offset) == length &&
        length + 1 + DEFAULT_EXTENSION < size && length > offset && path[length - 1] != '.' &&
        GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        path[length] = '.';
        lstrcpynA(path + length + 1, extension, DEFAULT_EXTENSION + 1);
    }
    if ((box->copy.Flags & OFN_NOLONGNAMES) == 0 ||
        GetShortPathNameA(path, path, (DWORD) size) != 0) {
        return;
    }
    /* A new file has no short name yet, but its folder may. */
    lstrcpynA(name, path + offset, sizeof(name));
    lstrcpynA(folder, path, offset + 1);
    if (GetShortPathNameA(folder, folder, sizeof(folder)) != 0 &&
        lstrlenA(folder) + lstrlenA(name) + 2 < size) {
        lstrcpyA(path, folder);
        offset = lstrlenA(path);
        if (offset > 0 && path[offset - 1] != '\\') {
            lstrcatA(path, "\\");
        }
        lstrcatA(path, name);
    }
}

/*
 * OK: a pattern becomes lst1's, a folder's name opens it; anything else is
 * the file chosen, qualified with the current folder unless OFN_NOVALIDATE
 * asks for the name as typed (Q93OPEN tmpl: `_`, offsets 0 and 1; std: the
 * folder and A.TXT, the check's 0x10B left behind). The hook may refuse it
 * at FILEOKSTRING, which comes with the copy's lpstrFile already written.
 */
static void box_ok(OpenBox *box)
{
    HWND hwnd = box->hwnd;
    HWND folders = GetDlgItem(hwnd, LST2);
    OPENFILENAMEA *caller = box->caller;
    char text[BOX_PATH];
    char chosen[BOX_PATH];
    int length;
    int offset;
    int extension;

    if (folders != NULL && GetFocus() == folders) {
        box_folder_opened(box);
        return;
    }
    text[0] = '\0';
    GetDlgItemTextA(hwnd, EDT1, text, sizeof(text));
    if (text[0] == '\0') {
        return;
    }
    if (has_wildcards(text)) {
        lstrcpynA(box->pattern, text, sizeof(box->pattern));
        box_files(box);
        return;
    }
    if ((box->copy.Flags & OFN_NOVALIDATE) != 0) {
        lstrcpynA(chosen, text, sizeof(chosen));
    } else {
        if (SetCurrentDirectoryA(text)) {
            box_folders(box);
            SetDlgItemTextA(hwnd, EDT1, box->pattern);
            box_notify(box, LST2, box->depth - 1);
            return;
        }
        box->left = GetLastError();
        chosen[0] = '\0';
        if (GetFullPathNameA(text, sizeof(chosen), chosen, NULL) == 0 ||
            lstrlenA(chosen) >= BOX_PATH) {
            return;
        }
        complete_name(box, chosen, sizeof(chosen));
        /* A new name is Save As's to take, as the Explorer-style box takes it (PROVISIONAL). */
        if (!box->save && (box->copy.Flags & OFN_FILEMUSTEXIST) != 0 &&
            GetFileAttributesA(chosen) == INVALID_FILE_ATTRIBUTES) {
            box_refuse(box, chosen, "This file was not found. Check its name and try again.");
            return;
        }
        if ((box->copy.Flags & OFN_PATHMUSTEXIST) != 0 && !folder_of_exists(chosen)) {
            box_refuse(box, chosen, "This folder was not found. Check its name and try again.");
            return;
        }
        if (box->save && (box->copy.Flags & OFN_OVERWRITEPROMPT) != 0 &&
            GetFileAttributesA(chosen) != INVALID_FILE_ATTRIBUTES && !box_replaces(box, chosen)) {
            return;
        }
    }
    length = lstrlenA(chosen);
    offset = name_offset(chosen);
    extension = extension_offset(chosen, offset);
    /*
     * A buffer too small gets the name's length without its NUL (PROVISIONAL
     * here: what Windows 95's box for 16-bit programs gives, gui.w16_cdlg).
     */
    if (box->copy.lpstrFile == NULL || (DWORD) length + 1 > box->copy.nMaxFile) {
        if (box->copy.lpstrFile != NULL && box->copy.nMaxFile >= 2) {
            *(WORD *) box->copy.lpstrFile = (WORD) length;
        }
        box->error = FNERR_BUFFERTOOSMALL;
        EndDialog(hwnd, FALSE);
        return;
    }
    lstrcpyA(box->copy.lpstrFile, chosen);
    box->copy.nFileOffset = (WORD) offset;
    box->copy.nFileExtension = (WORD) extension;
    if (box_hook(box, box->fileok, 0, (LPARAM) &box->copy) != 0) {
        return;
    }
    caller->nFileOffset = (WORD) offset;
    caller->nFileExtension = (WORD) extension;
    if (caller->lpstrFileTitle != NULL && caller->nMaxFileTitle > 0) {
        lstrcpynA(caller->lpstrFileTitle, chosen + offset, (int) caller->nMaxFileTitle);
    }
    box_filter_told(box);
    if ((box->copy.Flags & OFN_HIDEREADONLY) == 0) {
        if (IsDlgButtonChecked(hwnd, CHX1) == BST_CHECKED) {
            caller->Flags |= OFN_READONLY;
        } else {
            caller->Flags &= ~OFN_READONLY;
        }
    }
    EndDialog(hwnd, TRUE);
}

static BOOL box_command(OpenBox *box, int id, int code)
{
    switch (id) {
    case IDOK:
        box_ok(box);
        return TRUE;
    case IDCANCEL:
        box_filter_told(box);
        EndDialog(box->hwnd, FALSE);
        return TRUE;
    case CMB1:
        if (code == CBN_SELCHANGE || code == CMB1_CHOSEN) {
            box_type_chosen(box);
        }
        return TRUE;
    case CMB2:
        if (code == CBN_SELCHANGE) {
            box_drive_chosen(box);
        }
        return TRUE;
    case LST2:
        if (code == LBN_DBLCLK) {
            box_folder_opened(box);
        }
        return TRUE;
    case LST1:
        if (code == LBN_SELCHANGE) {
            box_file_chosen(box);
        } else if (code == LBN_DBLCLK) {
            box_file_chosen(box);
            box_ok(box);
        }
        return TRUE;
    default:
        return FALSE;
    }
}

/*
 * The setup, in Windows 95's order as its hook sees it (Q93OPEN, 86R): the
 * types and cmb1's own notice, which sets edt1 and lst1 and tells the hook;
 * the drives, folders and files; edt1 again with the caller's name or the
 * pattern; cmb2's notice; the title; the controls the flags leave out; then
 * the hook's WM_INITDIALOG, whose answer is the box's.
 */
static BOOL box_init(OpenBox *box, WPARAM focus)
{
    HWND hwnd = box->hwnd;
    HWND types = GetDlgItem(hwnd, CMB1);
    const char *filter = box->copy.lpstrFilter;
    const char *file = box->copy.lpstrFile;
    BOOL own_template = (box->copy.Flags & (OFN_ENABLETEMPLATE | OFN_ENABLETEMPLATEHANDLE)) == 0;
    int drive;

    if (types != NULL && filter != NULL) {
        const char *at = filter;

        while (*at != '\0') {
            const char *pattern = at + lstrlenA(at) + 1;
            LRESULT index = SendMessageA(types, CB_ADDSTRING, 0, (LPARAM) at);

            SendMessageA(types, CB_SETITEMDATA, (WPARAM) index, (LPARAM) (pattern - filter));
            if (*pattern == '\0') {
                break;
            }
            at = pattern + lstrlenA(pattern) + 1;
        }
        SendMessageA(types, CB_SETCURSEL,
                     (WPARAM) (box->copy.nFilterIndex != 0 ? box->copy.nFilterIndex - 1 : 0), 0);
    }
    SendMessageA(hwnd, WM_COMMAND, MAKEWPARAM(CMB1, CMB1_CHOSEN), (LPARAM) types);
    if (box->copy.lpstrInitialDir != NULL && box->copy.lpstrInitialDir[0] != '\0') {
        SetCurrentDirectoryA(box->copy.lpstrInitialDir);
    }
    drive = box_drives(box);
    box->ready = TRUE;
    box_folders(box);
    SetDlgItemTextA(hwnd, EDT1, file != NULL && file[0] != '\0' ? file : box->pattern);
    box_notify(box, CMB2, drive);
    if (box->copy.lpstrTitle != NULL) {
        SetWindowTextA(hwnd, box->copy.lpstrTitle);
    } else if (box->save && own_template) {
        SetWindowTextA(hwnd, "Save As");
    }
    if (box->save && own_template) {
        SetDlgItemTextA(hwnd, STC2, "Save file as &type:");
    }
    if ((box->copy.Flags & OFN_SHOWHELP) == 0) {
        put_away(hwnd, PSH15);
    }
    if ((box->copy.Flags & OFN_HIDEREADONLY) != 0) {
        put_away(hwnd, CHX1);
    } else {
        CheckDlgButton(hwnd, CHX1, (box->copy.Flags & OFN_READONLY) != 0 ? BST_CHECKED : 0);
    }
    if (box->hook != NULL) {
        return (BOOL) box_hook(box, WM_INITDIALOG, focus, (LPARAM) &box->copy);
    }

    return TRUE;
}

static BOOL WINAPI open_procedure(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    OpenBox *box = box_of(hwnd);
    UINT answer;

    if (box == NULL) {
        return FALSE;
    }
    if (message == WM_INITDIALOG) {
        return box_init(box, wparam);
    }
    if (message == WM_SETFONT) {
        box->font = (HGDIOBJ) wparam;
    }
    answer = box_hook(box, message, wparam, lparam);
    if (answer != 0) {
        return (BOOL) answer;
    }
    switch (message) {
    case WM_MEASUREITEM:
        box_measure(box, (MEASUREITEMSTRUCT *) lparam);
        return TRUE;
    case WM_DRAWITEM:
        box_draw(box, (const DRAWITEMSTRUCT *) lparam);
        return TRUE;
    case WM_COMMAND:
        /* What a hook posts to end the box itself, with the answer the program is to have. */
        if (LOWORD(wparam) == IDABORT) {
            box_filter_told(box);
            EndDialog(hwnd, LOWORD(lparam));
            return TRUE;
        }
        return box_command(box, (int) LOWORD(wparam), (int) HIWORD(wparam));
    default:
        return FALSE;
    }
}

/*
 * Windows 95 shows the old-style box for a hook, a template or a multiple
 * selection without OFN_EXPLORER (86R, Q93OPEN; 99O3:438-450).
 */
BOOL open_box_wanted(const OPENFILENAMEA *ofn)
{
    return ofn != NULL && (ofn->Flags & OFN_EXPLORER) == 0 &&
           (ofn->Flags & (OFN_ENABLEHOOK | OFN_ENABLETEMPLATE | OFN_ENABLETEMPLATEHANDLE |
                          OFN_ALLOWMULTISELECT)) != 0;
}

/*
 * The last error is 0 afterwards but for a typed name's check (Q93OPEN:
 * tmpl, nav and cancel 0, std 0x10B), and OFN_LONGNAMES is added to the
 * caller's flags whatever the answer (Q93OPEN, 86R).
 */
BOOL open_box_run(OPENFILENAMEA *ofn, BOOL save)
{
    static const int pictures[BOX_PICTURES] = {COMDLG32_ICON_FOLDER_OPEN, COMDLG32_ICON_FOLDER,
                                               COMDLG32_ICON_DRIVE};
    OpenBox box;
    const void *layout = NULL;
    int answer;
    int at;

    SetLastError(0);
    comdlg32_error = 0;
    if (ofn->lStructSize != sizeof(OPENFILENAMEA)) {
        comdlg32_error = CDERR_STRUCTSIZE;
        return FALSE;
    }
    /* The flags a flag implies are the caller's, as the Explorer box makes them (86R:123). */
    if ((ofn->Flags & OFN_CREATEPROMPT) != 0) {
        ofn->Flags |= OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    }
    if ((ofn->Flags & OFN_FILEMUSTEXIST) != 0) {
        ofn->Flags |= OFN_PATHMUSTEXIST;
    }
    if ((ofn->Flags & OFN_ENABLEHOOK) != 0 && ofn->lpfnHook == NULL) {
        comdlg32_error = CDERR_NOHOOK;
        return FALSE;
    }
    if ((ofn->Flags & (OFN_ENABLETEMPLATE | OFN_ENABLETEMPLATEHANDLE)) != 0 &&
        ofn->hInstance == NULL) {
        comdlg32_error = CDERR_NOHINSTANCE;
        return FALSE;
    }
    zero_bytes(&box, sizeof(box));
    box.caller = ofn;
    box.save = save;
    copy_bytes(&box.copy, ofn, sizeof(box.copy));
    box.hook = (ofn->Flags & OFN_ENABLEHOOK) != 0 ? ofn->lpfnHook : NULL;
    box.thread = GetCurrentThreadId();
    box.lbselch = RegisterWindowMessageA("commdlg_LBSelChangedNotify");
    box.fileok = RegisterWindowMessageA("commdlg_FileNameOK");
    GetCurrentDirectoryA(sizeof(box.start), box.start);
    for (at = 0; at < BOX_PICTURES; at++) {
        box.pictures[at] = (HICON) LoadImageA(comdlg32_instance, MAKEINTRESOURCEA(pictures[at]),
                                              IMAGE_ICON, BOX_PICTURE, BOX_PICTURE, 0);
    }
    if (!box_add(&box)) {
        answer = -1;
    } else if ((ofn->Flags & OFN_ENABLETEMPLATEHANDLE) != 0) {
        /*
         * PROVISIONAL: a handle that does not lock is taken as the template's
         * address. One that does is left locked, as Windows 95's box leaves a
         * moveable one (99O4:68: GlobalFlags 2 after the caller's own lock).
         */
        layout = GlobalLock(ofn->hInstance);
        if (layout == NULL) {
            layout = ofn->hInstance;
        }
        answer =
            DialogBoxIndirectParamA(comdlg32_instance, layout, ofn->hwndOwner, open_procedure, 0);
    } else if ((ofn->Flags & OFN_ENABLETEMPLATE) != 0) {
        answer =
            DialogBoxParamA(ofn->hInstance, ofn->lpTemplateName, ofn->hwndOwner, open_procedure, 0);
    } else {
        answer = DialogBoxParamA(comdlg32_instance, MAKEINTRESOURCEA(FILEOPENORD), ofn->hwndOwner,
                                 open_procedure, 0);
    }
    box_remove(&box);
    for (at = 0; at < BOX_PICTURES; at++) {
        if (box.pictures[at] != NULL) {
            DestroyIcon(box.pictures[at]);
        }
    }
    if ((ofn->Flags & OFN_NOCHANGEDIR) != 0) {
        SetCurrentDirectoryA(box.start);
    }
    ofn->Flags |= OFN_LONGNAMES;
    if (answer == -1) {
        comdlg32_error = (ofn->Flags & (OFN_ENABLETEMPLATE | OFN_ENABLETEMPLATEHANDLE)) != 0
                             ? CDERR_FINDRESFAILURE
                             : CDERR_DIALOGFAILURE;
    } else {
        comdlg32_error = box.error;
    }
    SetLastError(box.left);

    return answer == TRUE;
}
