/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The CD-ROM drive in the shell (ADR-467), with a disc labelled F95FILES in
 * D:: SHGetFileInfoA names it "F95files (D:)", a File Folder with a drive's
 * attributes, its picture SHELL32's 11th where C:'s is its 8th, the last
 * error left alone, and its icons, large and small, drawn otherwise than
 * C:'s; the folder box shows it under My Computer after C:, by that name and
 * picture, its row's picture drawn otherwise than C:'s once the box is on
 * the screen; and My Computer, opened from the desktop, lists it
 * after C: as a CD-ROM Disc, with its room when selected. The windows of
 * SHELL.EXE are asked with pointers into a shared mapping. It reports what
 * it found in its exit status (ADR-029).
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

typedef struct
{
    void *hIcon;
    int iIcon;
    unsigned long dwAttributes;
    char szDisplayName[260];
    char szTypeName[80];
} SHFILEINFOA;

typedef struct
{
    void *hwndOwner;
    const void *pidlRoot;
    char *pszDisplayName;
    const char *lpszTitle;
    unsigned int ulFlags;
    void *lpfn;
    long lParam;
    int iImage;
} BROWSEINFOA;

typedef struct
{
    unsigned int mask;
    void *hItem;
    unsigned int state;
    unsigned int stateMask;
    char *pszText;
    int cchTextMax;
    int iImage;
    int iSelectedImage;
    int cChildren;
    long lParam;
} TVITEMA;

typedef struct
{
    int fIcon;
    unsigned long xHotspot;
    unsigned long yHotspot;
    void *hbmMask;
    void *hbmColor;
} ICONINFO;

typedef struct
{
    long bmType;
    long bmWidth;
    long bmHeight;
    long bmWidthBytes;
    unsigned short bmPlanes;
    unsigned short bmBitsPixel;
    void *bmBits;
} BITMAP;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) unsigned long __stdcall WaitForInputIdle(void *hProcess,
                                                              unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) void *__stdcall FindWindowExA(void *hwndParent, void *hwndChildAfter,
                                                   const char *lpszClass,
                                                   const char *lpszWindow);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);
__declspec(dllimport) int __stdcall GetIconInfo(void *hIcon, ICONINFO *piconinfo);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) unsigned int __stdcall SetTimer(void *hWnd, unsigned int nIDEvent,
                                                      unsigned int uElapse, void *lpTimerFunc);
__declspec(dllimport) int __stdcall KillTimer(void *hWnd, unsigned int uIDEvent);
__declspec(dllimport) int __stdcall GetObjectA(void *h, int c, void *pv);
__declspec(dllimport) long __stdcall GetBitmapBits(void *hbmp, long cbBuffer, void *lpvBits);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) unsigned long __stdcall SHGetFileInfoA(const char *pszPath,
                                                            unsigned long dwFileAttributes,
                                                            SHFILEINFOA *psfi,
                                                            unsigned int cbFileInfo,
                                                            unsigned int uFlags);
__declspec(dllimport) void *__stdcall SHBrowseForFolderA(BROWSEINFOA *lpbi);

#define WM_KEYDOWN 0x0100U
#define WM_COMMAND 0x0111U
#define VK_RETURN 0x0D
#define IDCANCEL 2
#define PAGE_READWRITE 0x04UL
#define FILE_MAP_WRITE 0x0002UL
#define SHGFI_SMALLICON 0x00000001U
#define SHGFI_ICON 0x00000100U
#define SHGFI_DISPLAYNAME 0x00000200U
#define SHGFI_TYPENAME 0x00000400U
#define SHGFI_ATTRIBUTES 0x00000800U
#define SHGFI_ICONLOCATION 0x00001000U
#define BIF_RETURNONLYFSDIRS 0x0001U
#define BFFM_INITIALIZED 1U
#define TVM_GETITEMRECT 0x1104U
#define TVM_GETNEXTITEM 0x110AU
#define TVM_GETITEMA 0x110CU
#define TVGN_NEXT 0x0001U
#define TVGN_CHILD 0x0004U
#define TVGN_CARET 0x0009U
#define TVIF_TEXT 0x0001U
#define TVIF_IMAGE 0x0002U
#define LVM_GETITEMCOUNT 0x1004U
#define LVM_SETITEMSTATE 0x102BU
#define LVM_GETITEMTEXTA 0x102DU
#define LVIS_FOCUSED 0x0001UL
#define LVIS_SELECTED 0x0002UL
#define SB_GETTEXTA 0x0402U
/* The View menu's Details (SW12). */
#define COMMAND_DETAILS 28716U
#define WAIT_MS 5000UL
#define POLL_MS 20UL
#define CABINET "CabinetWClass"
#define SENTINEL 0x0BADF00DUL
/* SHELL32's pictures of a drive and of a CD-ROM drive (85:245-296, 100BRWS:19-20). */
#define INDEX_DRIVE 8
#define INDEX_CD 11
#define DRIVE_ATTRIBUTES 0xF0000144UL
/* A 32 by 32 icon's colour bits at 32 bits a pixel, the most read here. */
#define ICON_BITS_MAX 4096L
/* The tree's pictures are 16 by 16 and end 3 pixels before a row's label (tree.c). */
#define TREE_PICTURE 16
#define TREE_PICTURE_GAP 3
/* The tree is read once the box is on the screen, a while after it starts. */
#define TREE_TIMER 1U
#define TREE_TIMER_MS 100U

/* A page every process sees at one address, for the pointers the windows are asked with. */
static unsigned long *page;
/* What the folder box's tree showed, as its callback and its timer read it. */
static unsigned long tree_checks;
/* The tree, and its rows of C: and D:, for the timer. */
static void *tree_view;
static void *tree_rows[2];
static unsigned char disk_bits[ICON_BITS_MAX];
static unsigned char cd_bits[ICON_BITS_MAX];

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

static int holds(const char *text, const char *part)
{
    for (; *text != '\0'; text++) {
        if (starts(text, part)) {
            return 1;
        }
    }

    return 0;
}

/* An icon's colour bits into @p bits, the icon and its bitmaps let go; 0 when unread. */
static long icon_bits(void *icon, unsigned char *bits)
{
    ICONINFO info;
    BITMAP picture;
    long size = 0;

    if (icon == 0) {
        return 0;
    }
    if (GetIconInfo(icon, &info)) {
        if (GetObjectA(info.hbmColor, sizeof(picture), &picture) &&
            picture.bmWidthBytes * picture.bmHeight <= ICON_BITS_MAX) {
            size = GetBitmapBits(info.hbmColor, picture.bmWidthBytes * picture.bmHeight, bits);
        }
        DeleteObject(info.hbmColor);
        DeleteObject(info.hbmMask);
    }
    DestroyIcon(icon);

    return size;
}

/*
 * D:'s icon, of the size @p flags ask for, drawn otherwise than C:'s: the
 * picture's number alone cannot tell the CD-ROM drive's picture from the
 * hard disk's.
 */
static int drawn_otherwise(unsigned int flags)
{
    SHFILEINFOA disk;
    SHFILEINFOA cd;
    long disk_size;
    long cd_size;

    disk.hIcon = 0;
    cd.hIcon = 0;
    (void) SHGetFileInfoA("C:\\", 0, &disk, sizeof(disk), SHGFI_ICON | flags);
    (void) SHGetFileInfoA("D:\\", 0, &cd, sizeof(cd), SHGFI_ICON | flags);
    disk_size = icon_bits(disk.hIcon, disk_bits);
    cd_size = icon_bits(cd.hIcon, cd_bits);

    return disk_size > 0 && cd_size == disk_size &&
           !app_bytes_equal(disk_bits, cd_bits, (unsigned long) disk_size);
}

/* SHGetFileInfoA's name, type, attributes and pictures of D: and of C:. */
static unsigned long check_info(void)
{
    SHFILEINFOA info;
    SHFILEINFOA place;
    SHFILEINFOA small;
    SHFILEINFOA disk;
    unsigned long named;
    unsigned long error;

    SetLastError(SENTINEL);
    named = SHGetFileInfoA("D:\\", 0, &info, sizeof(info),
                           SHGFI_DISPLAYNAME | SHGFI_TYPENAME | SHGFI_ATTRIBUTES);
    error = GetLastError();
    if (named != 1 || error != SENTINEL || !same(info.szDisplayName, "F95files (D:)") ||
        !same(info.szTypeName, "File Folder") || info.dwAttributes != DRIVE_ATTRIBUTES) {
        return 0;
    }
    if (SHGetFileInfoA("D:\\", 0, &place, sizeof(place), SHGFI_ICONLOCATION) != 1 ||
        !same(place.szDisplayName, "C:\\WINDOWS\\SYSTEM\\SHELL32.DLL") ||
        place.iIcon != INDEX_CD) {
        return 0;
    }
    small.hIcon = 0;
    if (SHGetFileInfoA("D:\\", 0, &small, sizeof(small), SHGFI_ICON | SHGFI_SMALLICON) != 1 ||
        small.hIcon == 0 || small.iIcon != INDEX_CD) {
        return 0;
    }
    DestroyIcon(small.hIcon);
    if (SHGetFileInfoA("C:\\", 0, &disk, sizeof(disk), SHGFI_ICONLOCATION) != 1 ||
        disk.iIcon != INDEX_DRIVE) {
        return 0;
    }
    if (!drawn_otherwise(0) || !drawn_otherwise(SHGFI_SMALLICON)) {
        return 0;
    }

    return APP_GUI_CD_DRIVE_INFO;
}

/* One of the tree's items: its label and its picture's number; false when it is not there. */
static int tree_item(void *tree, void *item, char *text, int *image)
{
    TVITEMA got;

    got.mask = TVIF_TEXT | TVIF_IMAGE;
    got.hItem = item;
    got.pszText = text;
    got.cchTextMax = 64;
    got.iImage = -1;
    text[0] = '\0';

    return item != 0 && SendMessageA(tree, TVM_GETITEMA, 0, (long) &got) != 0 &&
           (*image = got.iImage, 1);
}

/*
 * C:'s and D:'s pictures as the tree drew them differ somewhere: the rows'
 * picture numbers alone cannot tell the CD-ROM drive's picture from the hard
 * disk's. TVM_GETITEMRECT takes the item in the rectangle's first field.
 */
static int rows_drawn_otherwise(void)
{
    RECT first;
    RECT second;
    void *hdc;
    int differ = 0;

    first.left = (long) tree_rows[0];
    second.left = (long) tree_rows[1];
    if (SendMessageA(tree_view, TVM_GETITEMRECT, 1, (long) &first) == 0 ||
        SendMessageA(tree_view, TVM_GETITEMRECT, 1, (long) &second) == 0) {
        return 0;
    }
    hdc = GetDC(tree_view);
    for (int y = 0; y < TREE_PICTURE && !differ; y++) {
        for (int x = 0; x < TREE_PICTURE && !differ; x++) {
            int from_label = x - TREE_PICTURE - TREE_PICTURE_GAP;

            differ = GetPixel(hdc, (int) first.left + from_label, (int) first.top + y) !=
                     GetPixel(hdc, (int) second.left + from_label, (int) second.top + y);
        }
    }
    ReleaseDC(tree_view, hdc);

    return differ;
}

/* The box is on the screen by now: the tree's rows are read, and the box cancelled. */
static void __stdcall tree_drawn(void *box, unsigned int message, unsigned int id,
                                 unsigned long time)
{
    (void) message;
    (void) time;
    KillTimer(box, id);
    UpdateWindow(tree_view);
    if (rows_drawn_otherwise()) {
        tree_checks |= APP_GUI_CD_DRIVE_TREE;
    }
    PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
}

/*
 * My Computer, selected and open as the box starts: C: under it, then D:.
 * Their pictures are read by a timer, once the box has been drawn.
 */
static int __stdcall browsed(void *box, unsigned int message, long lparam, long data)
{
    void *tree;
    void *computer;
    void *first;
    void *second;
    char text[64];
    int image = -1;
    int first_image = -1;
    int second_image = -1;
    int ok;

    (void) lparam;
    (void) data;
    if (message != BFFM_INITIALIZED) {
        return 0;
    }
    tree = FindWindowExA(box, 0, "SysTreeView32", 0);
    computer = tree != 0 ? (void *) SendMessageA(tree, TVM_GETNEXTITEM, TVGN_CARET, 0) : 0;
    first = computer != 0 ? (void *) SendMessageA(tree, TVM_GETNEXTITEM, TVGN_CHILD,
                                                  (long) computer)
                          : 0;
    second = first != 0 ? (void *) SendMessageA(tree, TVM_GETNEXTITEM, TVGN_NEXT, (long) first)
                        : 0;
    ok = tree_item(tree, computer, text, &image) && same(text, "My Computer");
    ok = ok && tree_item(tree, first, text, &first_image) && same(text, " (C:)") &&
         first_image == INDEX_DRIVE;
    ok = ok && tree_item(tree, second, text, &second_image) && same(text, "F95files (D:)") &&
         second_image == INDEX_CD;
    if (ok) {
        tree_view = tree;
        tree_rows[0] = first;
        tree_rows[1] = second;
        if (SetTimer(box, TREE_TIMER, TREE_TIMER_MS, (void *) tree_drawn) != 0) {
            return 0;
        }
    }
    PostMessageA(box, WM_COMMAND, IDCANCEL, 0);

    return 0;
}

static unsigned long check_tree(void)
{
    static char display[260];
    BROWSEINFOA info;

    info.hwndOwner = 0;
    info.pidlRoot = 0;
    info.pszDisplayName = display;
    info.lpszTitle = "The CD-ROM drive";
    info.ulFlags = BIF_RETURNONLYFSDIRS;
    info.lpfn = (void *) browsed;
    info.lParam = 0;
    info.iImage = 0;
    if (SHBrowseForFolderA(&info) != 0) {
        return 0;
    }

    return tree_checks;
}

static void *shown(const char *caption)
{
    for (unsigned long waited = 0; waited < WAIT_MS; waited += POLL_MS) {
        void *window = FindWindowA(CABINET, caption);

        if (window != 0 && IsWindowVisible(window)) {
            return window;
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

static const char *item_text(void *list, unsigned long item, unsigned long sub)
{
    char *text = (char *) (page + 64);

    /* LV_ITEM: mask, iItem, iSubItem, state, stateMask, pszText, cchTextMax. */
    page[0] = 0;
    page[1] = item;
    page[2] = sub;
    page[5] = (unsigned long) text;
    page[6] = 128;
    text[0] = '\0';
    SendMessageA(list, LVM_GETITEMTEXTA, item, (long) page);

    return text;
}

static const char *status_text(void *status, unsigned long part)
{
    char *text = (char *) (page + 64);

    text[0] = '\0';
    SendMessageA(status, SB_GETTEXTA, part, (long) text);

    return text;
}

/* An item focused and selected alone, as a click would leave it. */
static void choose(void *list, long item)
{
    /* LV_ITEM: state at 12, stateMask at 16. */
    page[3] = 0;
    page[4] = LVIS_FOCUSED | LVIS_SELECTED;
    SendMessageA(list, LVM_SETITEMSTATE, (unsigned int) -1, (long) page);
    page[3] = LVIS_FOCUSED | LVIS_SELECTED;
    SendMessageA(list, LVM_SETITEMSTATE, (unsigned int) item, (long) page);
}

/* My Computer from the desktop's first icon: C:, then D: as a CD-ROM Disc, and its room. */
static unsigned long check_row(void)
{
    void *desktop = list_of(FindWindowA("Progman", 0));
    void *window;
    void *list;
    void *status;

    if (desktop == 0) {
        return 0;
    }
    choose(desktop, 0);
    PostMessageA(desktop, WM_KEYDOWN, VK_RETURN, 0);
    if ((window = shown("My Computer")) == 0 || (list = list_of(window)) == 0) {
        return 0;
    }
    status = FindWindowExA(window, 0, "msctls_statusbar32", 0);
    SendMessageA(window, WM_COMMAND, COMMAND_DETAILS, 0);
    choose(list, 1);
    if (status != 0 && SendMessageA(list, LVM_GETITEMCOUNT, 0, 0) == 2 &&
        same(item_text(list, 0, 0), " (C:)") && same(item_text(list, 0, 1), "Local Disk") &&
        same(item_text(list, 1, 0), "F95files (D:)") &&
        same(item_text(list, 1, 1), "CD-ROM Disc") &&
        starts(status_text(status, 1), "Free Space: ") &&
        holds(status_text(status, 1), ",  Capacity: ")) {
        return APP_GUI_CD_DRIVE_ROW;
    }

    return 0;
}

void mainCRTStartup(void)
{
    static char command[] = "SHELL.EXE";
    unsigned long checks = 0;
    STARTUPINFOA startup = {0};
    PROCESS_INFORMATION shell;
    void *mapping = CreateFileMappingA((void *) -1, 0, PAGE_READWRITE, 0, 4096, 0);

    checks |= check_info();
    checks |= check_tree();

    page = mapping != 0 ? MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0) : 0;
    startup.cb = sizeof(startup);
    if (page == 0 || !CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &shell)) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    WaitForInputIdle(shell.hProcess, WAIT_MS);
    for (unsigned long waited = 0; waited < WAIT_MS && FindWindowA("Shell_TrayWnd", 0) == 0;
         waited += POLL_MS) {
        Sleep(POLL_MS);
    }

    checks |= check_row();

    TerminateProcess(shell.hProcess, 0);
    WaitForSingleObject(shell.hProcess, WAIT_MS);
    CloseHandle(shell.hThread);
    CloseHandle(shell.hProcess);
    UnmapViewOfFile(page);
    CloseHandle(mapping);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
