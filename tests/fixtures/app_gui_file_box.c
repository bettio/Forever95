/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The Explorer-style file boxes over files the program makes itself, each
 * looked at and ended by its hook:
 *   - a pattern given in the file name's place is what the list shows, until
 *     another type is chosen: the first type here has a blank after its own
 *     pattern, which no name matches;
 *   - a starting folder written with a backslash at its end is that folder;
 *   - a name with no extension gets the type's, three characters at most of
 *     what follows its pattern's first dot, or the program's own where that is
 *     no extension, and the box tells when it is not the program's;
 *   - a new name is a Save box's to take without a question, though its flags
 *     ask for files that exist;
 *   - the files of one type, what follows the last dot of a name, share one
 *     icon, but programs and shortcuts, which each have their own: seen by
 *     how many icons the system still has room for;
 *   - the old-style Save As, which a hook without OFN_EXPLORER asks for: its
 *     title and its label, a new name taken, and one that is there asked about.
 * It reports what held in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long lStructSize;
    void *hwndOwner;
    void *hInstance;
    const char *lpstrFilter;
    char *lpstrCustomFilter;
    unsigned long nMaxCustFilter;
    unsigned long nFilterIndex;
    char *lpstrFile;
    unsigned long nMaxFile;
    char *lpstrFileTitle;
    unsigned long nMaxFileTitle;
    const char *lpstrInitialDir;
    const char *lpstrTitle;
    unsigned long Flags;
    unsigned short nFileOffset;
    unsigned short nFileExtension;
    const char *lpstrDefExt;
    long lCustData;
    void *lpfnHook;
    const char *lpTemplateName;
} OPENFILENAMEA;

typedef struct
{
    void *hwndFrom;
    unsigned int idFrom;
    unsigned int code;
} NMHDR;

__declspec(dllimport) int __stdcall GetOpenFileNameA(OPENFILENAMEA *lpofn);
__declspec(dllimport) int __stdcall GetSaveFileNameA(OPENFILENAMEA *lpofn);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall GetParent(void *hWnd);
__declspec(dllimport) void *__stdcall GetDlgItem(void *hDlg, int nIDDlgItem);
__declspec(dllimport) void *__stdcall GetLastActivePopup(void *hWnd);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) void *__stdcall CreateIcon(void *hInstance, int nWidth, int nHeight,
                                                 unsigned char cPlanes, unsigned char cBitsPixel,
                                                 const unsigned char *lpbANDbits,
                                                 const unsigned char *lpbXORbits);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);

typedef struct
{
    unsigned int mask;
    int iItem;
    int iSubItem;
    unsigned int state;
    unsigned int stateMask;
    char *pszText;
    int cchTextMax;
    int iImage;
    long lParam;
} LV_ITEMA;

#define WM_GETTEXT 0x000DU
#define WM_NOTIFY 0x004EU
#define WM_KEYDOWN 0x0100U
#define WM_INITDIALOG 0x0110U
#define WM_COMMAND 0x0111U
#define VK_END 0x23U
#define IDOK 1U
#define IDCANCEL 2U
#define IDNO 7U
#define STC2 0x0441
#define CMB1 0x0470
#define LST2 0x0461
#define LVM_GETITEMCOUNT 0x1004U
#define LVM_GETITEMTEXTA 0x102DU
#define CDN_FOLDERCHANGE (0U - 603U)
#define CDM_GETFOLDERPATH (0x0400U + 102U)
#define OFN_OVERWRITEPROMPT 0x00000002UL
#define OFN_ENABLEHOOK 0x00000020UL
#define OFN_EXTENSIONDIFFERENT 0x00000400UL
#define OFN_FILEMUSTEXIST 0x00001000UL
#define OFN_CREATEPROMPT 0x00002000UL
#define OFN_EXPLORER 0x00080000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_NEW 1UL
#define INVALID_HANDLE_VALUE ((void *) -1)

#define NAME_SIZE 260
/* As many icons as the whole system has at once. */
#define ICONS_MAX 512
#define TYPE_COLUMN 2

static char name[NAME_SIZE];
static char folder[NAME_SIZE];
static long listed;
static long listed_after;
static long icons_free;
static char last_type[80];
static void *accepted;
static int refused;
static char title[80];
static char label[80];

static void *list_of(void *box)
{
    return GetDlgItem(GetDlgItem(box, LST2), 1);
}

static long items_of(void *box)
{
    return SendMessageA(list_of(box), LVM_GETITEMCOUNT, 0, 0);
}

/* How many icons can still be made. */
static long count_free_icons(void)
{
    static const unsigned char plane[32];
    static void *made[ICONS_MAX];
    long count = 0;

    while (count < ICONS_MAX && (made[count] = CreateIcon(0, 16, 16, 1, 1, plane, plane)) != 0) {
        count++;
    }
    for (long index = 0; index < count; index++) {
        DestroyIcon(made[index]);
    }

    return count;
}

/* The last item's type, as Details shows it. */
static void read_last_type(void *box)
{
    LV_ITEMA item;

    app_fill(&item, 0, sizeof(item));
    item.iSubItem = TYPE_COLUMN;
    item.pszText = last_type;
    item.cchTextMax = sizeof(last_type);
    last_type[0] = '\0';
    SendMessageA(list_of(box), LVM_GETITEMTEXTA, (unsigned int) (listed - 1), (long) &item);
}

/* Looks at the list as the box comes up, and once its last type is chosen, then cancels it. */
static unsigned int __stdcall looking_hook(void *child, unsigned int message, unsigned int wparam,
                                           long lparam)
{
    (void) wparam;

    if (message == WM_NOTIFY && ((const NMHDR *) lparam)->code == CDN_FOLDERCHANGE) {
        void *box = GetParent(child);

        SendMessageA(box, CDM_GETFOLDERPATH, sizeof(folder), (long) folder);
        listed = items_of(box);
        icons_free = count_free_icons();
        read_last_type(box);
        SendMessageA(GetDlgItem(box, CMB1), WM_KEYDOWN, VK_END, 0);
        listed_after = items_of(box);
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    }

    return 0;
}

/* Accepts the box as it comes up, with the name it was given. */
static unsigned int __stdcall accepting_hook(void *child, unsigned int message, unsigned int wparam,
                                             long lparam)
{
    (void) wparam;

    if (message == WM_NOTIFY && ((const NMHDR *) lparam)->code == CDN_FOLDERCHANGE) {
        accepted = GetParent(child);
        PostMessageA(accepted, WM_COMMAND, IDOK, 0);
    }

    return 0;
}

/* The old-style box itself, not a child of it: accepted as it comes up. */
static unsigned int __stdcall old_hook(void *old_box, unsigned int message, unsigned int wparam,
                                       long lparam)
{
    (void) wparam;
    (void) lparam;

    if (message == WM_INITDIALOG) {
        accepted = old_box;
        SendMessageA(old_box, WM_GETTEXT, sizeof(title), (long) title);
        SendMessageA(GetDlgItem(old_box, STC2), WM_GETTEXT, sizeof(label), (long) label);
        PostMessageA(old_box, WM_COMMAND, IDOK, 0);
    }

    return 0;
}

static OPENFILENAMEA box;

static void set_up(const char *types, const char *given, const char *start, void *hook)
{
    unsigned long at = 0;

    app_fill(&box, 0, sizeof(box));
    for (; given[at] != '\0'; at++) {
        name[at] = given[at];
    }
    name[at] = '\0';
    box.lStructSize = sizeof(box);
    box.lpstrFilter = types;
    box.nFilterIndex = 1;
    box.lpstrFile = name;
    box.nMaxFile = sizeof(name);
    box.lpstrInitialDir = start;
    box.Flags = OFN_EXPLORER | OFN_ENABLEHOOK;
    box.lpfnHook = hook;
}

static int look(const char *pattern, const char *start)
{
    set_up("Notes\0 *.not \0Others\0*.oth\0", pattern, start, (void *) looking_hook);
    folder[0] = '\0';
    listed = -1;
    listed_after = -1;

    return !GetOpenFileNameA(&box);
}

/* Whether NEW saved as that type is that file, and told to be of another extension or not. */
static int saved_as(const char *types, const char *extension, const char *expected, int different)
{
    set_up(types, "NEW", "C:\\BOX", (void *) accepting_hook);
    box.lpstrDefExt = extension;

    return GetSaveFileNameA(&box) && app_text_equal(name, expected) &&
           ((box.Flags & OFN_EXTENSIONDIFFERENT) != 0) == different;
}

/* A question over the box accepted, which should have none: refused, and the box cancelled. */
static void __stdcall refuse(void *hwnd, unsigned int message, unsigned int id, unsigned long time)
{
    void *question = GetLastActivePopup(accepted);

    (void) hwnd;
    (void) message;
    (void) id;
    (void) time;

    if (question != 0 && question != accepted) {
        refused++;
        PostMessageA(question, WM_COMMAND, IDNO, 0);
        PostMessageA(question, WM_COMMAND, IDOK, 0);
        PostMessageA(accepted, WM_COMMAND, IDCANCEL, 0);
    }
}

/* Whether NEW, which no file is called, is saved as with @p flags. */
static int saved_new(unsigned long flags)
{
    set_up("Notes\0*.not\0", "NEW", "C:\\BOX", (void *) accepting_hook);
    box.Flags |= flags;

    return GetSaveFileNameA(&box) && app_text_equal(name, "C:\\BOX\\NEW");
}

static int make_file(const char *path)
{
    void *file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0);

    return file != INVALID_HANDLE_VALUE && CloseHandle(file);
}

static int make_files(void)
{
    return CreateDirectoryA("C:\\BOX", 0) && make_file("C:\\BOX\\ONE.NOT") &&
           make_file("C:\\BOX\\TWO.NOT") && make_file("C:\\BOX\\THREE.NOT") &&
           make_file("C:\\BOX\\FOUR.OTH") && make_file("C:\\BOX\\ONE.WRI") &&
           make_file("C:\\BOX\\TWO.WRI") && make_file("C:\\BOX\\THREE.WRI") &&
           make_file("C:\\BOX\\ONE.EXE") && make_file("C:\\BOX\\TWO.EXE") &&
           make_file("C:\\BOX\\THREE.EXE") && make_file("C:\\BOX\\One.1.dot") &&
           make_file("C:\\BOX\\Two.2.dot") && make_file("C:\\BOX\\Three.3.dot") &&
           make_file("C:\\BOX\\ONE.LNK") && make_file("C:\\BOX\\TWO.LNK") &&
           make_file("C:\\BOX\\THREE.LNK");
}

/* The same box without a pattern shows none of them: its first type matches nothing. */
static int check_pattern(void)
{
    return look("*.not", "C:\\BOX") && listed == 3 && listed_after == 1 && look("", "C:\\BOX") &&
           listed == 0 && listed_after == 1;
}

static int check_folder(void)
{
    return look("", "C:\\BOX\\") && app_text_equal(folder, "C:\\BOX") && look("", "C:\\") &&
           app_text_equal(folder, "C:\\");
}

static int check_extension(void)
{
    return saved_as("Notes\0 *.not \0", "xyz", "C:\\BOX\\NEW.not", 1) &&
           saved_as("All\0*.*\0", "text", "C:\\BOX\\NEW.tex", 0) &&
           saved_as("Packed\0*.tar.gz\0", "xyz", "C:\\BOX\\NEW.tar", 1) &&
           saved_as("Bare\0*.\0", "xyz", "C:\\BOX\\NEW", 1);
}

static int check_new_name(void)
{
    unsigned int timer = SetTimer(0, 0, 500, (void *) refuse);
    int taken = saved_new(OFN_FILEMUSTEXIST) && saved_new(OFN_FILEMUSTEXIST | OFN_CREATEPROMPT);

    KillTimer(0, timer);

    return taken;
}

static int old_save(const char *given)
{
    set_up("Notes\0*.not\0", given, "C:\\BOX", (void *) old_hook);
    box.Flags = OFN_ENABLEHOOK | OFN_OVERWRITEPROMPT | OFN_FILEMUSTEXIST;

    return GetSaveFileNameA(&box);
}

static int check_old_save(void)
{
    unsigned int timer = SetTimer(0, 0, 500, (void *) refuse);
    int taken;

    refused = 0;
    taken = old_save("NEWER.NOT") && app_text_equal(name, "C:\\BOX\\NEWER.NOT") &&
            box.nFileOffset == 7 && box.nFileExtension == 13 && app_text_equal(title, "Save As") &&
            app_text_equal(label, "Save file as &type:") && refused == 0;
    taken = !old_save("ONE.NOT") && refused != 0 && taken;
    KillTimer(0, timer);

    return taken;
}

/* The icons three files of a type take more than one of them, their type told right; or -1. */
static long more_icons(const char *all, const char *one, const char *type)
{
    long free_with_all;

    if (!look(all, "C:\\BOX") || listed != 3 || !app_text_equal(last_type, type)) {
        return -1;
    }
    free_with_all = icons_free;
    if (!look(one, "C:\\BOX") || listed != 1) {
        return -1;
    }

    return icons_free - free_with_all;
}

/* A type no class has, by names with one dot and with two, one whose class names a picture, programs, shortcuts. */
static int check_icons(void)
{
    return more_icons("*.not", "o*.not", "NOT ") == 0 &&
           more_icons("*.dot", "o*.dot", "DOT ") == 0 &&
           more_icons("*.wri", "o*.wri", "Write Document") == 0 &&
           more_icons("*.exe", "o*.exe", "Application") == 2 &&
           more_icons("*.lnk", "o*.lnk", "Shortcut") == 2;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (make_files()) {
        checks |= check_pattern() ? APP_GUI_FILE_BOX_PATTERN : 0;
        checks |= check_folder() ? APP_GUI_FILE_BOX_FOLDER : 0;
        checks |= check_extension() ? APP_GUI_FILE_BOX_EXTENSION : 0;
        checks |= check_icons() ? APP_GUI_FILE_BOX_ICONS : 0;
        checks |= check_new_name() ? APP_GUI_FILE_BOX_NEW : 0;
        checks |= check_old_save() ? APP_GUI_FILE_BOX_OLD_SAVE : 0;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
