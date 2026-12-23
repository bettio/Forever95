/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Changing a folder's files in SHELL.EXE's folder windows (ADR-227; run 11's
 * SHOTSW7, SHOTSW15, SHOTSW16, SHOTSW22, SHOTSB3): F2 then Enter renames
 * Readme to Notes, its hidden .TXT put back, and Notes to NoTeS, its own name
 * in another case; a taken name, a forbidden character and an empty name each
 * bring Windows 95's box, and the edit back after it; New makes "New Folder"
 * and "New Text Document.txt", each in its rename, and a second folder "New
 * Folder (2)"; Delete moves a file into the Recycle Bin after its box, Shift+Del
 * deletes one for good, the bin unchanged; Select All asks first in a folder
 * with a hidden file and then selects the items shown; Invert Selection
 * turns them all off. A file given another extension is of that type at once.
 * The windows are asked with pointers into a shared
 * mapping, the boxes answered as a person would. It reports what it found in
 * its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX;
    unsigned long dwY;
    unsigned long dwXSize;
    unsigned long dwYSize;
    unsigned long dwXCountChars;
    unsigned long dwYCountChars;
    unsigned long dwFillAttribute;
    unsigned long dwFlags;
    unsigned short wShowWindow;
    unsigned short cbReserved2;
    unsigned char *lpReserved2;
    void *hStdInput;
    void *hStdOutput;
    void *hStdError;
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) int __stdcall TerminateProcess(void *hProcess, unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateFileMappingA(void *hFile, void *lpAttributes,
                                                        unsigned long flProtect,
                                                        unsigned long dwMaximumSizeHigh,
                                                        unsigned long dwMaximumSizeLow,
                                                        const char *lpName);
__declspec(dllimport) void *__stdcall MapViewOfFile(void *hFileMappingObject,
                                                   unsigned long dwDesiredAccess,
                                                   unsigned long dwFileOffsetHigh,
                                                   unsigned long dwFileOffsetLow,
                                                   unsigned long dwNumberOfBytesToMap);
__declspec(dllimport) int __stdcall UnmapViewOfFile(void *lpBaseAddress);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                 unsigned long dwDesiredAccess,
                                                 unsigned long dwShareMode, void *lpAttributes,
                                                 unsigned long dwCreationDisposition,
                                                 unsigned long dwFlagsAndAttributes,
                                                 void *hTemplateFile);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) int __stdcall SetFileAttributesA(const char *lpFileName,
                                                       unsigned long dwFileAttributes);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                              unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass,
                                                   const char *lpszWindow);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpString, int nMaxCount);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void *__stdcall ShellExecuteA(void *hwnd, const char *lpOperation,
                                                   const char *lpFile, const char *lpParameters,
                                                   const char *lpDirectory, int nShowCmd);

#define GWL_STYLE (-16)
#define DS_SETFOREGROUND 0x0200UL
#define FILE_ATTRIBUTE_READONLY 0x01UL
#define SW_SHOWNORMAL 1
#define WM_SETTEXT 0x000CU
#define WM_KEYDOWN 0x0100U
#define WM_COMMAND 0x0111U
#define VK_RETURN 0x0D
#define VK_ESCAPE 0x1B
#define VK_SHIFT 0x10
#define VK_DELETE 0x2E
#define VK_F2 0x71
#define KEYEVENTF_KEYUP 0x0002UL
#define PAGE_READWRITE 0x04UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define FILE_MAP_WRITE 0x0002UL
#define FILE_ATTRIBUTE_HIDDEN 0x0002UL
#define FILE_ATTRIBUTE_ARCHIVE 0x0020UL
#define NO_FILE 0xFFFFFFFFUL
#define LVM_GETITEMCOUNT 0x1004U
#define LVM_GETEDITCONTROL 0x1018U
#define LVM_SETITEMSTATE 0x102BU
#define LVM_GETITEMTEXTA 0x102DU
#define LVM_GETSELECTEDCOUNT 0x1032U
#define LVIS_FOCUSED 0x0001UL
#define LVIS_SELECTED 0x0002UL
#define COMMAND_SELECT_ALL 28705U
#define COMMAND_INVERT 28706U
#define COMMAND_NEW_FOLDER 30793U
#define COMMAND_NEW_TEXT 30794U
#define WAIT_MS 5000UL
/* Room for a box to come up and take the keys meant for it. */
#define SETTLE_MS 300UL
#define POLL_MS 20UL
#define CABINET "CabinetWClass"

static unsigned long *page;

static int same(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

static int starts(const char *text, const char *start)
{
    while (*start != '\0' && *text == *start) {
        text++;
        start++;
    }

    return *start == '\0';
}

/* Whether @p text holds @p part anywhere: a box's words are SHELL32's in a build with its assets. */
static int holds(const char *text, const char *part)
{
    do {
        if (starts(text, part)) {
            return 1;
        }
    } while (*text++ != '\0');

    return 0;
}

static void *shown(const char *class_name, const char *caption)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *window = FindWindowA(class_name, caption);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static int exists(const char *path)
{
    return GetFileAttributesA(path) != NO_FILE;
}

static int becomes(const char *path, int wanted)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        if (exists(path) == wanted) {
            return 1;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static void *list_of(void *window)
{
    void *view = window != 0 ? FindWindowExA(window, 0, "SHELLDLL_DefView", 0) : 0;

    return view != 0 ? FindWindowExA(view, 0, "SysListView32", 0) : 0;
}

static const char *column_text(void *list, unsigned long item, unsigned long column)
{
    char *text = (char *) (page + 64);

    page[0] = 0;
    page[1] = item;
    page[2] = column;
    page[5] = (unsigned long) text;
    page[6] = 128;
    text[0] = '\0';
    SendMessageA(list, LVM_GETITEMTEXTA, item, (long) page);

    return text;
}

static const char *item_text(void *list, unsigned long item)
{
    return column_text(list, item, 0);
}

static long index_of(void *list, const char *name)
{
    long count = SendMessageA(list, LVM_GETITEMCOUNT, 0, 0);

    for (long index = 0; index < count; index++) {
        if (same(item_text(list, (unsigned long) index), name)) {
            return index;
        }
    }

    return -1;
}

static int listed_as(void *list, const char *name)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        if (index_of(list, name) >= 0) {
            return 1;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

/* An item focused and selected alone, as a click would leave it. */
static void choose(void *list, long item)
{
    page[3] = 0;
    page[4] = LVIS_FOCUSED | LVIS_SELECTED;
    SendMessageA(list, LVM_SETITEMSTATE, (unsigned int) -1, (long) page);
    if (item >= 0) {
        page[3] = LVIS_FOCUSED | LVIS_SELECTED;
        SendMessageA(list, LVM_SETITEMSTATE, (unsigned int) item, (long) page);
    }
}

static void key(unsigned char vk)
{
    keybd_event(vk, 0, 0, 0);
    keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
}

/* The label's edit open now, other than @p gone (a handle names one window only, ever). */
static void *edit_other(void *list, void *gone)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *edit = (void *) SendMessageA(list, LVM_GETEDITCONTROL, 0, 0);

        if (edit != 0 && edit != gone) {
            return edit;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

static void *edit_of(void *list)
{
    return edit_other(list, 0);
}

static int edit_closed(void *list)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        if (SendMessageA(list, LVM_GETEDITCONTROL, 0, 0) == 0) {
            return 1;
        }
        Sleep(POLL_MS);
    }

    return 0;
}

/*
 * The label's edit, other than @p gone, given @p typed, then Enter, as a
 * person types and presses it; the edit used, or 0.
 */
static void *type_name(void *list, void *gone, const char *typed)
{
    void *edit = edit_other(list, gone);
    char *text = (char *) (page + 128);
    int at = 0;

    if (edit == 0) {
        return 0;
    }
    for (; typed[at] != '\0'; at++) {
        text[at] = typed[at];
    }
    text[at] = '\0';
    SendMessageA(edit, WM_SETTEXT, 0, (long) text);
    PostMessageA(edit, WM_KEYDOWN, VK_RETURN, 0);

    return edit;
}

/*
 * A box of this caption, its text starting so, answered with Enter on its
 * default button, as a person answers it, once it is gone; 0 when none came.
 */
/* Every box answered came to the foreground as Explorer's do (DS_SETFOREGROUND). */
static int boxes_answered;
static int boxes_foreground;

static int box_answered(const char *caption, const char *text_part)
{
    void *box = shown("#32770", caption);
    void *child = 0;
    int said = text_part == 0;
    char text[160];

    if (box != 0) {
        boxes_answered++;
        boxes_foreground += (GetWindowLongA(box, GWL_STYLE) & DS_SETFOREGROUND) != 0;
    }

    while (box != 0 && !said && (child = FindWindowExA(box, child, 0, 0)) != 0) {
        text[0] = '\0';
        GetWindowTextA(child, text, sizeof(text));
        said = holds(text, text_part);
    }
    if (box == 0) {
        return 0;
    }
    SetForegroundWindow(box);
    Sleep(SETTLE_MS);
    key(VK_RETURN);
    for (unsigned long waited = 0; waited < WAIT_MS && IsWindowVisible(box); waited += POLL_MS) {
        Sleep(POLL_MS);
    }

    return said && !IsWindowVisible(box);
}

static unsigned long check_renames(void *window, void *list)
{
    unsigned long checks = 0;
    long readme = index_of(list, "Readme");

    /* F2, a new name, Enter: NOTES.TXT, its hidden extension put back (SW15:69-71). */
    choose(list, readme);
    SetForegroundWindow(window);
    PostMessageA(list, WM_KEYDOWN, VK_F2, 0);
    if (readme >= 0 && type_name(list, 0, "Notes") != 0 && becomes("C:\\FOLD\\Notes.TXT", 1) &&
        !exists("C:\\FOLD\\README.TXT") && index_of(list, "Notes") >= 0) {
        checks |= APP_FOLDER_FILES_RENAMED;
    }

    /* The case alone changed: the name is its own, not one taken (a long name, NoTeS.TXT). */
    choose(list, index_of(list, "Notes"));
    SetForegroundWindow(window);
    PostMessageA(list, WM_KEYDOWN, VK_F2, 0);
    if (type_name(list, 0, "NoTeS") != 0 && edit_closed(list) && listed_as(list, "NoTeS")) {
        checks |= APP_FOLDER_FILES_CASE;
    }

    /* A taken name, a forbidden character, an empty one: a box each, the edit back after. */
    long big = index_of(list, "Big");
    void *edit = 0;
    int refused = big >= 0 && edit_closed(list);

    choose(list, big);
    PostMessageA(list, WM_KEYDOWN, VK_F2, 0);
    refused = refused && (edit = type_name(list, 0, "Notes")) != 0 &&
              box_answered("Error Renaming File", "Cannot rename Big: A file with the name");
    refused = refused && (edit = type_name(list, edit, "a*b")) != 0 &&
              box_answered("Rename", "A filename cannot contain");
    refused = refused && (edit = type_name(list, edit, "")) != 0 &&
              box_answered("Rename", "You must type a filename.");
    edit = refused ? edit_other(list, edit) : 0;
    refused = refused && edit != 0;
    PostMessageA(edit, WM_KEYDOWN, VK_ESCAPE, 0);
    edit_closed(list);
    if (refused && exists("C:\\FOLD\\BIG.TXT")) {
        checks |= APP_FOLDER_FILES_REFUSED;
    }

    return checks;
}

static unsigned long check_new_and_delete(void *window, void *list)
{
    unsigned long checks = 0;
    long before = SendMessageA(list, LVM_GETITEMCOUNT, 0, 0);

    /* New > Folder and Text Document, each in its rename (SW16:11, 66). */
    SendMessageA(window, WM_COMMAND, COMMAND_NEW_FOLDER, 0);

    void *folder_edit = edit_of(list);

    PostMessageA(folder_edit, WM_KEYDOWN, VK_ESCAPE, 0);
    edit_closed(list);
    SendMessageA(window, WM_COMMAND, COMMAND_NEW_TEXT, 0);

    void *text_edit = edit_of(list);

    PostMessageA(text_edit, WM_KEYDOWN, VK_ESCAPE, 0);
    edit_closed(list);

    int folder_edited = folder_edit != 0;
    int text_edited = text_edit != 0;
    if (folder_edited && text_edited && exists("C:\\FOLD\\New Folder") &&
        exists("C:\\FOLD\\New Text Document.txt") &&
        SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == before + 2) {
        checks |= APP_FOLDER_FILES_NEW;
    }

    /* A second folder takes the next free name (SW16:40). */
    SendMessageA(window, WM_COMMAND, COMMAND_NEW_FOLDER, 0);

    void *second_edit = edit_of(list);

    PostMessageA(second_edit, WM_KEYDOWN, VK_ESCAPE, 0);
    edit_closed(list);
    if (second_edit != 0 && exists("C:\\FOLD\\New Folder (2)") &&
        SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == before + 3) {
        checks |= APP_FOLDER_FILES_NUMBERED;
    }

    /* Delete: the box, Yes, the file into the bin and out of the list. */
    choose(list, index_of(list, "New Text Document"));
    SetForegroundWindow(window);
    key(VK_DELETE);
    if (box_answered("Confirm File Delete", 0) &&
        becomes("C:\\FOLD\\New Text Document.txt", 0) && exists("C:\\RECYCLED\\INFO") &&
        index_of(list, "New Text Document") < 0) {
        checks |= APP_FOLDER_FILES_DELETED;
    }

    /* Shift+Del: the box, Yes, the file gone and the bin's record as it was (SW22:14-24). */
    unsigned long bin_before = GetFileAttributesA("C:\\RECYCLED\\DC1.Q85");

    choose(list, index_of(list, "Data.q85"));
    SetForegroundWindow(window);
    Sleep(SETTLE_MS);
    keybd_event(VK_SHIFT, 0, 0, 0);
    key(VK_DELETE);
    keybd_event(VK_SHIFT, 0, KEYEVENTF_KEYUP, 0);
    if (box_answered("Confirm File Delete", 0) && becomes("C:\\FOLD\\DATA.Q85", 0) &&
        GetFileAttributesA("C:\\RECYCLED\\DC1.Q85") == bin_before && bin_before == NO_FILE &&
        index_of(list, "Data.q85") < 0) {
        checks |= APP_FOLDER_FILES_FOR_GOOD;
    }

    return checks;
}

/* A file of no registered type, shown with its extension, renamed to one of an icon's. */
static unsigned long check_retyped(void *window, void *list)
{
    void *file = CreateFileA("C:\\FOLD\\KIND.Q85", GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0);
    long kind;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CloseHandle(file);
    if (!listed_as(list, "Kind.q85")) {
        return 0;
    }
    kind = index_of(list, "Kind.q85");

    int unregistered = same(column_text(list, (unsigned long) kind, 2), "Q85 File");

    choose(list, kind);
    SetForegroundWindow(window);
    PostMessageA(list, WM_KEYDOWN, VK_F2, 0);
    if (!unregistered || type_name(list, 0, "Kind.ico") == 0 || !edit_closed(list) ||
        !listed_as(list, "Kind")) {
        return 0;
    }

    return same(column_text(list, (unsigned long) index_of(list, "Kind"), 2), "Icon")
               ? APP_FOLDER_FILES_RETYPED
               : 0;
}

/*
 * Two read-only files deleted, Big chosen and NoTeS then added, focused: the
 * focused one is asked about and goes first, as Explorer does with a selection
 * (SHOTSB5: Tool.exe, clicked last, before ReadOnly.txt).
 */
static unsigned long check_focused_first(void *window, void *list)
{
    long big = index_of(list, "Big");
    long notes = index_of(list, "NoTeS");

    if (big < 0 || notes < 0 ||
        !SetFileAttributesA("C:\\FOLD\\BIG.TXT", FILE_ATTRIBUTE_READONLY) ||
        !SetFileAttributesA("C:\\FOLD\\NoTeS.TXT", FILE_ATTRIBUTE_READONLY)) {
        return 0;
    }
    choose(list, big);
    page[3] = LVIS_FOCUSED | LVIS_SELECTED;
    page[4] = LVIS_FOCUSED | LVIS_SELECTED;
    SendMessageA(list, LVM_SETITEMSTATE, (unsigned int) notes, (long) page);
    SetForegroundWindow(window);
    Sleep(SETTLE_MS);
    key(VK_DELETE);

    int asked = box_answered("Confirm Multiple File Delete", 0);
    int notes_first = asked && box_answered("Confirm File Delete", "'NoTeS' is a read-only");
    int big_next = notes_first && box_answered("Confirm File Delete", "'B");

    return big_next && becomes("C:\\FOLD\\NoTeS.TXT", 0) && becomes("C:\\FOLD\\BIG.TXT", 0)
               ? APP_FOLDER_FILES_FOCUSED_FIRST
               : 0;
}

/* N05 with F01 hidden: Select All asks first, then selects the four; Invert none. */
static unsigned long check_selection(void)
{
    unsigned long checks = 0;
    void *window;
    void *list;

    SetFileAttributesA("C:\\N05\\F01.TXT", FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_ARCHIVE);
    ShellExecuteA(0, "open", "C:\\N05", 0, 0, SW_SHOWNORMAL);
    window = shown(CABINET, "N05");
    list = list_of(window);
    if (list == 0) {
        return 0;
    }
    PostMessageA(window, WM_COMMAND, COMMAND_SELECT_ALL, 0);
    if (box_answered("Select All", "This folder contains 1 h")) {
        for (unsigned long waited = 0;
             waited < WAIT_MS && SendMessageA(list, LVM_GETSELECTEDCOUNT, 0, 0) != 4;
             waited += POLL_MS) {
            Sleep(POLL_MS);
        }
        if (SendMessageA(list, LVM_GETSELECTEDCOUNT, 0, 0) == 4 &&
            SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == 4) {
            checks |= APP_FOLDER_FILES_SELECT_ALL;
        }
    }
    SendMessageA(window, WM_COMMAND, COMMAND_INVERT, 0);
    if (SendMessageA(list, LVM_GETSELECTEDCOUNT, 0, 0) == 0) {
        checks |= APP_FOLDER_FILES_INVERTED;
    }

    return checks;
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    unsigned long checks = 0;
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION shell;
    void *mapping = CreateFileMappingA((void *) -1, 0, PAGE_READWRITE, 0, 4096, 0);
    void *window;
    void *list;

    page = mapping != 0 ? MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : 0;
    startup.cb = sizeof(startup);
    if (page == 0 || !CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }
    WaitForInputIdle(shell.hProcess, WAIT_MS);
    for (unsigned long waited = 0; waited < WAIT_MS && FindWindowA("Shell_TrayWnd", 0) == 0;
         waited += POLL_MS) {
        Sleep(POLL_MS);
    }

    ShellExecuteA(0, "open", "C:\\FOLD", 0, 0, SW_SHOWNORMAL);
    window = shown(CABINET, "Fold");
    list = list_of(window);
    if (list != 0) {
        checks |= check_renames(window, list);
        checks |= check_new_and_delete(window, list);
        checks |= check_focused_first(window, list);
        checks |= check_retyped(window, list);
        if (boxes_answered > 0 && boxes_foreground == boxes_answered) {
            checks |= APP_FOLDER_FILES_FOREGROUND;
        }
    }
    checks |= check_selection();

    TerminateProcess(shell.hProcess, 0);
    WaitForSingleObject(shell.hProcess, WAIT_MS);
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
    UnmapViewOfFile(page);
    CloseHandle(mapping);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
