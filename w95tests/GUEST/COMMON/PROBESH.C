/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

#include "PROBESH.H"
#include "PROBEPX.H"

#define SH_HEAD_BYTES 54

static HWND sh_windows[PROBE_SHOT_WINDOWS];
static DWORD sh_count;
static DWORD sh_pid;
/* The file and info headers; the info header's last four fields stay 0. */
static BYTE sh_head[SH_HEAD_BYTES];

static BOOL CALLBACK sh_collect(HWND window, LPARAM lparam)
{
    DWORD pid = 0;

    (void) lparam;
    GetWindowThreadProcessId(window, &pid);
    if (pid == sh_pid && IsWindowVisible(window) && sh_count < PROBE_SHOT_WINDOWS) {
        sh_windows[sh_count] = window;
        sh_count++;
    }
    return TRUE;
}

static void sh_put(BYTE *at, DWORD value, DWORD bytes)
{
    DWORD index;

    for (index = 0; index < bytes; index++) {
        at[index] = (BYTE) (value >> (8 * index));
    }
}

/* The rows of a rectangle of the bottom-up picture, top row first. */
static DWORD sh_crc(const BYTE *bits, DWORD stride, long height, const RECT *rect)
{
    DWORD crc = 0;
    long y;

    for (y = rect->top; y < rect->bottom; y++) {
        const BYTE *row = bits + (DWORD) (height - 1 - y) * stride + (DWORD) rect->left * 3;

        crc = probe_crc32(crc, row, (DWORD) (rect->right - rect->left) * 3);
    }
    return crc;
}

static int sh_write(const char *name, const BYTE *bits, DWORD size)
{
    char path[40];
    const char *prefix = "C:\\W95T\\SHOTS\\";
    DWORD length = 0;
    DWORD index;
    DWORD written = 0;
    HANDLE file;
    int whole;

    for (index = 0; prefix[index] != '\0'; index++) {
        path[length++] = prefix[index];
    }
    for (index = 0; index < 8 && name[index] != '\0'; index++) {
        path[length++] = name[index];
    }
    path[length++] = '.';
    path[length++] = 'B';
    path[length++] = 'M';
    path[length++] = 'P';
    path[length] = '\0';
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    whole = WriteFile(file, sh_head, SH_HEAD_BYTES, &written, NULL) && written == SH_HEAD_BYTES;
    if (whole) {
        whole = WriteFile(file, bits, size, &written, NULL) && written == size;
    }
    CloseHandle(file);
    return whole;
}

/* The screen, copied once, and what is needed to give it back. */
typedef struct ShTaken
{
    long width;
    long height;
    DWORD stride;
    HDC screen;
    HDC memory;
    HBITMAP section;
    HGDIOBJ old;
    const BYTE *bits;
    int written;
} ShTaken;

/* The screen in a 24-bit DIB section, written as C:\W95T\SHOTS\<name>.BMP, and its "shot"
 * line; sh_release() gives the objects back. */
static void sh_take(const char *name, ShTaken *taken)
{
    DWORD size;
    BITMAPINFO info;
    void *bits = NULL;
    RECT whole;

    taken->width = GetSystemMetrics(SM_CXSCREEN);
    taken->height = GetSystemMetrics(SM_CYSCREEN);
    taken->stride = ((DWORD) taken->width * 3 + 3) & ~3UL;
    size = taken->stride * (DWORD) taken->height;
    taken->screen = GetDC(NULL);
    taken->memory = CreateCompatibleDC(taken->screen);
    taken->old = NULL;
    taken->bits = NULL;
    taken->written = 0;
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = taken->width;
    info.bmiHeader.biHeight = taken->height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    info.bmiHeader.biSizeImage = size;
    taken->section = CreateDIBSection(taken->screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    if (taken->section != NULL && taken->memory != NULL && bits != NULL) {
        taken->old = SelectObject(taken->memory, taken->section);
        BitBlt(taken->memory, 0, 0, (int) taken->width, (int) taken->height, taken->screen, 0, 0,
               SRCCOPY);
        GdiFlush();
        sh_put(sh_head, 0x4D42, 2);
        sh_put(sh_head + 2, SH_HEAD_BYTES + size, 4);
        sh_put(sh_head + 6, 0, 4);
        sh_put(sh_head + 10, SH_HEAD_BYTES, 4);
        sh_put(sh_head + 14, sizeof(BITMAPINFOHEADER), 4);
        sh_put(sh_head + 18, (DWORD) taken->width, 4);
        sh_put(sh_head + 22, (DWORD) taken->height, 4);
        sh_put(sh_head + 26, 1, 2);
        sh_put(sh_head + 28, 24, 2);
        sh_put(sh_head + 30, BI_RGB, 4);
        sh_put(sh_head + 34, size, 4);
        taken->bits = (const BYTE *) bits;
        taken->written = sh_write(name, taken->bits, size);
    }
    probe_start("shot");
    probe_str("f", name);
    probe_u32("file", (DWORD) taken->written);
    if (taken->bits != NULL) {
        whole.left = 0;
        whole.top = 0;
        whole.right = taken->width;
        whole.bottom = taken->height;
        probe_hex("crc", sh_crc(taken->bits, taken->stride, taken->height, &whole));
    } else {
        probe_str("crc", "none");
    }
    probe_end();
}

static void sh_release(ShTaken *taken)
{
    if (taken->old != NULL) {
        SelectObject(taken->memory, taken->old);
    }
    if (taken->section != NULL) {
        DeleteObject(taken->section);
    }
    if (taken->memory != NULL) {
        DeleteDC(taken->memory);
    }
    ReleaseDC(NULL, taken->screen);
}

/* "|crc=" of a window's rectangle clipped to the screen, or "off" when none of it shows. */
static void sh_window_crc(const ShTaken *taken, const RECT *where)
{
    RECT rect;

    rect.left = where->left < 0 ? 0 : where->left;
    rect.top = where->top < 0 ? 0 : where->top;
    rect.right = where->right > taken->width ? taken->width : where->right;
    rect.bottom = where->bottom > taken->height ? taken->height : where->bottom;
    if (rect.right > rect.left && rect.bottom > rect.top) {
        probe_hex("crc", sh_crc(taken->bits, taken->stride, taken->height, &rect));
    } else {
        probe_str("crc", "off");
    }
}

int probe_shot(const char *name, DWORD pid)
{
    ShTaken taken;
    DWORD index;

    sh_take(name, &taken);
    sh_pid = pid != 0 ? pid : GetCurrentProcessId();
    sh_count = 0;
    EnumWindows(sh_collect, 0);
    for (index = 0; index < sh_count && taken.bits != NULL; index++) {
        char class_name[32];
        RECT rect;

        class_name[0] = '\0';
        GetClassNameA(sh_windows[index], class_name, sizeof(class_name));
        GetWindowRect(sh_windows[index], &rect);
        probe_start("shotw");
        probe_str("f", name);
        probe_str("c", class_name);
        probe_rect("r", &rect);
        sh_window_crc(&taken, &rect);
        probe_end();
    }
    sh_release(&taken);
    return taken.written;
}

/* ---- probe_shot2: what the shell shows, window by window -------------------------------- */

#define SH2_TOPS 40
#define SH2_KIDS 64
#define SH2_ITEMS 20
#define SH2_LISTS 4
#define SH2_MENUS 8
#define SH2_SEND_MS 1000

/* COMCTL32's and USER's messages; VC2's headers predate them. */
#define SH2_LVM_GETITEMCOUNT 0x1004
#define SH2_LVM_GETNEXTITEM 0x100C
#define SH2_LVM_GETITEMRECT 0x100E
#define SH2_LVM_GETITEMSTATE 0x102C
#define SH2_LVM_GETITEMTEXTA 0x102D
#define SH2_LVNI_FOCUSED 0x0001
#define SH2_LVIR_ICON 1
#define SH2_TCM_GETITEMCOUNT 0x1304
#define SH2_TCM_GETITEMA 0x1305
#define SH2_TCM_GETITEMRECT 0x130A
#define SH2_TCM_GETCURSEL 0x130B
#define SH2_TCIF_TEXT 0x0001
#define SH2_MN_GETHMENU 0x01E1

/* Where each structure lives in probe_shared()'s page. */
#define SH2_AT_RECT 0
#define SH2_AT_ITEM 64
#define SH2_AT_TEXT 256
#define SH2_TEXT_MAX 128

typedef BOOL(WINAPI *Sh2MenuItemRect)(HWND window, HMENU menu, UINT item, LPRECT rect);

static HWND sh2_tops[SH2_TOPS];
static DWORD sh2_top_count;
static HWND sh2_kids[SH2_KIDS];
static DWORD sh2_kid_top[SH2_KIDS];
static DWORD sh2_kid_count;
static HWND sh2_menus[SH2_MENUS];
static DWORD sh2_menu_count;
static HWND sh2_found;
static const char *sh2_find_class;
static BYTE *sh2_page;

BYTE *probe_shared(void)
{
    HANDLE map;

    if (sh2_page == NULL) {
        map = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096, NULL);
        if (map != NULL) {
            sh2_page = (BYTE *) MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0);
        }
    }
    return sh2_page;
}

static void sh2_put_dword(DWORD offset, DWORD value)
{
    sh_put(sh2_page + offset, value, 4);
}

/* A message to a window that may be another process's, given up after a second. */
static DWORD sh2_send(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *answered)
{
    DWORD result = 0;

    *answered = SendMessageTimeoutA(window, message, wparam, lparam, SMTO_ABORTIFHUNG,
                                    SH2_SEND_MS, &result) != 0;
    return result;
}

void probe_short_text(const char *key, const char *text)
{
    char value[25];
    DWORD index;

    for (index = 0; index < 24 && text[index] != '\0'; index++) {
        char c = text[index];

        value[index] = (c == '|' || c == ';' || (BYTE) c < 0x20) ? '_' : c;
    }
    value[index] = '\0';
    probe_str(key, value);
}

static void sh2_class(HWND window, char *name, int size)
{
    name[0] = '\0';
    GetClassNameA(window, name, size);
}

static const char *sh2_whose(HWND window, DWORD shell_pid, DWORD program_pid)
{
    DWORD pid = 0;

    GetWindowThreadProcessId(window, &pid);
    if (pid == GetCurrentProcessId()) {
        return "s";
    }
    if (shell_pid != 0 && pid == shell_pid) {
        return "e";
    }
    if (program_pid != 0 && pid == program_pid) {
        return "p";
    }
    return "o";
}

static BOOL CALLBACK sh2_collect_top(HWND window, LPARAM lparam)
{
    (void) lparam;
    if (IsWindowVisible(window) && sh2_top_count < SH2_TOPS) {
        sh2_tops[sh2_top_count] = window;
        sh2_top_count++;
    }
    return TRUE;
}

static long sh2_top_index(HWND window)
{
    DWORD index;

    for (index = 0; index < sh2_top_count; index++) {
        if (sh2_tops[index] == window) {
            return (long) index;
        }
    }
    return -1;
}

static BOOL CALLBACK sh2_collect_kid(HWND window, LPARAM lparam)
{
    if (sh2_kid_count < SH2_KIDS) {
        sh2_kids[sh2_kid_count] = window;
        sh2_kid_top[sh2_kid_count] = (DWORD) lparam;
        sh2_kid_count++;
    }
    return TRUE;
}

/* The shell's own windows and boxes, whose children are listed. */
static int sh2_walked(const char *class_name)
{
    static const char *const walked[] = {"Shell_TrayWnd", "Progman", "CabinetWClass",
                                         "ExploreWClass", "#32770", "#32771", NULL};
    DWORD index;

    for (index = 0; walked[index] != NULL; index++) {
        if (lstrcmpA(class_name, walked[index]) == 0) {
            return 1;
        }
    }
    return 0;
}

static void sh2_tops_lines(const char *name, const ShTaken *taken, DWORD shell_pid,
                           DWORD program_pid)
{
    DWORD index;

    for (index = 0; index < sh2_top_count; index++) {
        HWND window = sh2_tops[index];
        HWND owner = GetWindow(window, GW_OWNER);
        char class_name[32];
        RECT rect;

        sh2_class(window, class_name, sizeof(class_name));
        GetWindowRect(window, &rect);
        probe_start("shotz");
        probe_str("f", name);
        probe_u32("i", index);
        probe_str("c", class_name);
        probe_str("p", sh2_whose(window, shell_pid, program_pid));
        probe_rect("r", &rect);
        sh_window_crc(taken, &rect);
        probe_end();
        probe_start("shotzs");
        probe_str("f", name);
        probe_u32("i", index);
        probe_hex("st", (DWORD) GetWindowLongA(window, GWL_STYLE));
        probe_hex("ex", (DWORD) GetWindowLongA(window, GWL_EXSTYLE));
        if (owner == NULL) {
            probe_str("own", "none");
        } else if (sh2_top_index(owner) < 0) {
            probe_str("own", "other");
        } else {
            probe_u32("own", (DWORD) sh2_top_index(owner));
        }
        probe_end();
    }
}

static void sh2_kids_walk(void)
{
    DWORD index;
    char class_name[32];

    sh2_kid_count = 0;
    for (index = 0; index < sh2_top_count; index++) {
        sh2_class(sh2_tops[index], class_name, sizeof(class_name));
        if (sh2_walked(class_name)) {
            EnumChildWindows(sh2_tops[index], sh2_collect_kid, (LPARAM) index);
        }
    }
}

static void sh2_kids_lines(const char *name, DWORD flags)
{
    DWORD index;
    char class_name[32];
    char text[40];
    DWORD length;
    RECT rect;

    for (index = 0; index < sh2_kid_count; index++) {
        HWND kid = sh2_kids[index];

        sh2_class(kid, class_name, sizeof(class_name));
        GetWindowRect(kid, &rect);
        probe_start("shotc");
        probe_str("f", name);
        probe_u32("t", sh2_kid_top[index]);
        probe_u32("i", index);
        probe_str("c", class_name);
        probe_u32("id", (DWORD) GetDlgCtrlID(kid));
        probe_rect("r", &rect);
        probe_u32("v", (DWORD) (IsWindowVisible(kid) != 0));
        probe_end();
        text[0] = '\0';
        if ((flags & PROBE_SHOT_KIDTEXT) != 0) {
            length = 0;
            SendMessageTimeoutA(kid, WM_GETTEXT, sizeof(text), (LPARAM) text, SMTO_ABORTIFHUNG,
                                SH2_SEND_MS, &length);
            text[sizeof(text) - 1] = '\0';
        } else {
            GetWindowTextA(kid, text, sizeof(text));
        }
        probe_start("shotcs");
        probe_str("f", name);
        probe_u32("i", index);
        probe_hex("st", (DWORD) GetWindowLongA(kid, GWL_STYLE));
        probe_hex("ex", (DWORD) GetWindowLongA(kid, GWL_EXSTYLE));
        probe_short_text("tx", text);
        probe_end();
    }
}

/* A list-view item's rectangle of one kind, in the view's client coordinates. */
static int sh2_item_rect(HWND view, DWORD item, long code, RECT *out)
{
    int answered;
    DWORD ok;

    out->left = 0;
    out->top = 0;
    out->right = 0;
    out->bottom = 0;
    if (probe_shared() == NULL) {
        return 0;
    }
    sh2_put_dword(SH2_AT_RECT, (DWORD) code);
    sh2_put_dword(SH2_AT_RECT + 4, 0);
    sh2_put_dword(SH2_AT_RECT + 8, 0);
    sh2_put_dword(SH2_AT_RECT + 12, 0);
    ok = sh2_send(view, SH2_LVM_GETITEMRECT, item, (LPARAM) (sh2_page + SH2_AT_RECT),
                  &answered);
    if (!answered || ok == 0) {
        return 0;
    }
    out->left = ((const RECT *) (sh2_page + SH2_AT_RECT))->left;
    out->top = ((const RECT *) (sh2_page + SH2_AT_RECT))->top;
    out->right = ((const RECT *) (sh2_page + SH2_AT_RECT))->right;
    out->bottom = ((const RECT *) (sh2_page + SH2_AT_RECT))->bottom;
    return 1;
}

static void sh2_list(const char *name, DWORD list, HWND view)
{
    int answered;
    int focus_answered;
    DWORD count = sh2_send(view, SH2_LVM_GETITEMCOUNT, 0, 0, &answered);
    DWORD focus = sh2_send(view, SH2_LVM_GETNEXTITEM, (WPARAM) -1, SH2_LVNI_FOCUSED,
                           &focus_answered);
    DWORD item;

    probe_start("shotl");
    probe_str("f", name);
    probe_u32("l", list);
    if (answered) {
        probe_u32("n", count);
    } else {
        probe_str("n", "none");
        count = 0;
    }
    probe_u32("v", (DWORD) GetWindowLongA(view, GWL_STYLE) & 3UL);
    probe_s32("fo", focus_answered ? (long) focus : -2L);
    probe_end();
    for (item = 0; item < count && item < SH2_ITEMS && probe_shared() != NULL; item++) {
        RECT bounds;
        RECT icon;
        RECT label;
        DWORD state;
        DWORD length;

        sh2_item_rect(view, item, 0, &bounds);
        sh2_item_rect(view, item, SH2_LVIR_ICON, &icon);
        sh2_item_rect(view, item, 2, &label);
        state = sh2_send(view, SH2_LVM_GETITEMSTATE, item, 0x000F, &answered);
        probe_start("shotli");
        probe_str("f", name);
        probe_u32("l", list);
        probe_u32("i", item);
        probe_rect("b", &bounds);
        probe_rect("ic", &icon);
        probe_hex("s", state);
        probe_end();
        /* LV_ITEM: mask, iItem, iSubItem, state, stateMask, pszText, cchTextMax. */
        sh2_put_dword(SH2_AT_ITEM, 0);
        sh2_put_dword(SH2_AT_ITEM + 4, item);
        sh2_put_dword(SH2_AT_ITEM + 8, 0);
        sh2_put_dword(SH2_AT_ITEM + 20, (DWORD) (sh2_page + SH2_AT_TEXT));
        sh2_put_dword(SH2_AT_ITEM + 24, SH2_TEXT_MAX);
        sh2_page[SH2_AT_TEXT] = '\0';
        length = sh2_send(view, SH2_LVM_GETITEMTEXTA, item, (LPARAM) (sh2_page + SH2_AT_ITEM),
                          &answered);
        sh2_page[SH2_AT_TEXT + SH2_TEXT_MAX - 1] = '\0';
        probe_start("shotlt");
        probe_str("f", name);
        probe_u32("l", list);
        probe_u32("i", item);
        probe_rect("lb", &label);
        probe_u32("len", answered ? length : 0);
        probe_short_text("tx", (const char *) (sh2_page + SH2_AT_TEXT));
        probe_end();
    }
}

static void sh2_lists_lines(const char *name)
{
    DWORD index;
    DWORD lists = 0;
    char class_name[32];

    for (index = 0; index < sh2_kid_count && lists < SH2_LISTS; index++) {
        sh2_class(sh2_kids[index], class_name, sizeof(class_name));
        if (lstrcmpA(class_name, "SysListView32") == 0) {
            sh2_list(name, lists, sh2_kids[index]);
            lists++;
        }
    }
}

static BOOL CALLBACK sh2_find_kid(HWND window, LPARAM lparam)
{
    char class_name[32];

    (void) lparam;
    sh2_class(window, class_name, sizeof(class_name));
    if (lstrcmpA(class_name, sh2_find_class) == 0) {
        sh2_found = window;
        return FALSE;
    }
    return TRUE;
}

/* The first descendant of @p parent of class @p class_name. */
static HWND sh2_kid_of(HWND parent, const char *class_name)
{
    sh2_found = NULL;
    sh2_find_class = class_name;
    if (parent != NULL) {
        EnumChildWindows(parent, sh2_find_kid, 0);
    }
    return sh2_found;
}

/* The taskbar's buttons: a tab control of buttons inside Shell_TrayWnd. */
static HWND sh2_task_tabs(void)
{
    return sh2_kid_of(FindWindowA("Shell_TrayWnd", NULL), "SysTabControl32");
}

static int sh2_tab_rect(HWND tabs, DWORD item, RECT *out)
{
    int answered;
    DWORD ok;

    if (probe_shared() == NULL) {
        return 0;
    }
    ok = sh2_send(tabs, SH2_TCM_GETITEMRECT, item, (LPARAM) (sh2_page + SH2_AT_RECT), &answered);
    if (!answered || ok == 0) {
        return 0;
    }
    out->left = ((const RECT *) (sh2_page + SH2_AT_RECT))->left;
    out->top = ((const RECT *) (sh2_page + SH2_AT_RECT))->top;
    out->right = ((const RECT *) (sh2_page + SH2_AT_RECT))->right;
    out->bottom = ((const RECT *) (sh2_page + SH2_AT_RECT))->bottom;
    return 1;
}

static void sh2_tabs_lines(const char *name)
{
    HWND tabs = sh2_task_tabs();
    int answered;
    DWORD count;
    DWORD current;
    DWORD item;

    if (tabs == NULL) {
        probe_start("shott");
        probe_str("f", name);
        probe_str("n", "none");
        probe_end();
        return;
    }
    count = sh2_send(tabs, SH2_TCM_GETITEMCOUNT, 0, 0, &answered);
    if (!answered) {
        count = 0;
    }
    current = sh2_send(tabs, SH2_TCM_GETCURSEL, 0, 0, &answered);
    probe_start("shott");
    probe_str("f", name);
    probe_u32("n", count);
    probe_s32("cur", (long) current);
    probe_end();
    for (item = 0; item < count && item < SH2_ITEMS && probe_shared() != NULL; item++) {
        RECT rect;

        rect.left = 0;
        rect.top = 0;
        rect.right = 0;
        rect.bottom = 0;
        sh2_tab_rect(tabs, item, &rect);
        /* TC_ITEM: mask, lpReserved1, lpReserved2, pszText, cchTextMax. */
        sh2_put_dword(SH2_AT_ITEM, SH2_TCIF_TEXT);
        sh2_put_dword(SH2_AT_ITEM + 12, (DWORD) (sh2_page + SH2_AT_TEXT));
        sh2_put_dword(SH2_AT_ITEM + 16, SH2_TEXT_MAX);
        sh2_page[SH2_AT_TEXT] = '\0';
        sh2_send(tabs, SH2_TCM_GETITEMA, item, (LPARAM) (sh2_page + SH2_AT_ITEM), &answered);
        sh2_page[SH2_AT_TEXT + SH2_TEXT_MAX - 1] = '\0';
        probe_start("shotti");
        probe_str("f", name);
        probe_u32("i", item);
        probe_rect("r", &rect);
        probe_short_text("tx", (const char *) (sh2_page + SH2_AT_TEXT));
        probe_end();
    }
}

static BOOL CALLBACK sh2_collect_menu(HWND window, LPARAM lparam)
{
    char class_name[16];

    (void) lparam;
    sh2_class(window, class_name, sizeof(class_name));
    if (IsWindowVisible(window) && lstrcmpA(class_name, "#32768") == 0 &&
        sh2_menu_count < SH2_MENUS) {
        sh2_menus[sh2_menu_count] = window;
        sh2_menu_count++;
    }
    return TRUE;
}

/* The open menus' windows, the first opened (the backmost) first. */
static void sh2_menus_walk(void)
{
    DWORD low;
    DWORD high;

    sh2_menu_count = 0;
    EnumWindows(sh2_collect_menu, 0);
    for (low = 0, high = sh2_menu_count; high > low + 1; low++, high--) {
        HWND swap = sh2_menus[low];

        sh2_menus[low] = sh2_menus[high - 1];
        sh2_menus[high - 1] = swap;
    }
}

/* An item's screen rectangle; asked with no window first, then with the menu's. */
static int sh2_menu_rect(HWND menu_window, HMENU menu, DWORD item, RECT *rect)
{
    Sh2MenuItemRect item_rect =
        (Sh2MenuItemRect) GetProcAddress(GetModuleHandleA("USER32.DLL"), "GetMenuItemRect");

    rect->left = 0;
    rect->top = 0;
    rect->right = 0;
    rect->bottom = 0;
    if (item_rect == NULL || menu == NULL) {
        return 0;
    }
    if (item_rect(NULL, menu, item, rect)) {
        return 1;
    }
    return item_rect(menu_window, menu, item, rect) ? 2 : 0;
}

static void sh2_menus_lines(const char *name)
{
    DWORD level;
    char text[64];

    for (level = 0; level < sh2_menu_count; level++) {
        HWND window = sh2_menus[level];
        int answered;
        HMENU menu = (HMENU) sh2_send(window, SH2_MN_GETHMENU, 0, 0, &answered);
        int count = menu != NULL ? GetMenuItemCount(menu) : -1;
        RECT rect;
        int item;

        GetWindowRect(window, &rect);
        probe_start("shotm");
        probe_str("f", name);
        probe_u32("m", level);
        probe_rect("r", &rect);
        probe_u32("h", (DWORD) (menu != NULL));
        probe_s32("n", (long) count);
        probe_end();
        for (item = 0; item < count && item < (int) SH2_ITEMS; item++) {
            int how = sh2_menu_rect(window, menu, (DWORD) item, &rect);

            text[0] = '\0';
            GetMenuStringA(menu, (UINT) item, text, sizeof(text), MF_BYPOSITION);
            probe_start("shotmi");
            probe_str("f", name);
            probe_u32("m", level);
            probe_u32("i", (DWORD) item);
            probe_rect("r", &rect);
            probe_u32("how", (DWORD) how);
            probe_hex("st", GetMenuState(menu, (UINT) item, MF_BYPOSITION));
            probe_short_text("tx", text);
            probe_end();
        }
    }
}

int probe_shot2(const char *name, DWORD shell_pid, DWORD program_pid, DWORD flags)
{
    ShTaken taken;

    sh_take(name, &taken);
    sh2_top_count = 0;
    EnumWindows(sh2_collect_top, 0);
    if ((flags & PROBE_SHOT_TOPS) != 0 && taken.bits != NULL) {
        sh2_tops_lines(name, &taken, shell_pid, program_pid);
    }
    sh2_kids_walk();
    if ((flags & PROBE_SHOT_KIDS) != 0) {
        sh2_kids_lines(name, flags);
    }
    if ((flags & PROBE_SHOT_LISTS) != 0) {
        sh2_lists_lines(name);
    }
    if ((flags & PROBE_SHOT_TABS) != 0) {
        sh2_tabs_lines(name);
    }
    if ((flags & PROBE_SHOT_MENUS) != 0) {
        sh2_menus_walk();
        sh2_menus_lines(name);
    }
    sh_release(&taken);
    return taken.written;
}

/* ---- where to point ------------------------------------------------------------------ */

static void sh2_to_screen(HWND window, RECT *rect)
{
    POINT corner;

    corner.x = rect->left;
    corner.y = rect->top;
    ClientToScreen(window, &corner);
    rect->right += corner.x - rect->left;
    rect->bottom += corner.y - rect->top;
    rect->left = corner.x;
    rect->top = corner.y;
}

HMENU probe_menu_handle(DWORD level)
{
    int answered;

    sh2_menus_walk();
    if (level >= sh2_menu_count) {
        return NULL;
    }
    return (HMENU) sh2_send(sh2_menus[level], SH2_MN_GETHMENU, 0, 0, &answered);
}

int probe_menu_item_rect(DWORD level, DWORD index, RECT *rect)
{
    int answered;
    HMENU menu;

    sh2_menus_walk();
    if (level >= sh2_menu_count) {
        return 0;
    }
    menu = (HMENU) sh2_send(sh2_menus[level], SH2_MN_GETHMENU, 0, 0, &answered);
    return sh2_menu_rect(sh2_menus[level], menu, index, rect) != 0;
}

static BOOL CALLBACK sh2_find_top(HWND window, LPARAM lparam)
{
    char class_name[32];

    (void) lparam;
    sh2_class(window, class_name, sizeof(class_name));
    if (IsWindowVisible(window) && lstrcmpA(class_name, sh2_find_class) == 0) {
        sh2_found = window;
        return FALSE;
    }
    return TRUE;
}

int probe_list_item_rect(const char *top_class, DWORD index, RECT *rect)
{
    HWND view;

    sh2_found = NULL;
    sh2_find_class = top_class;
    EnumWindows(sh2_find_top, 0);
    view = sh2_kid_of(sh2_found, "SysListView32");
    if (view == NULL || !sh2_item_rect(view, index, SH2_LVIR_ICON, rect)) {
        return 0;
    }
    sh2_to_screen(view, rect);
    return 1;
}

int probe_task_rect(DWORD index, RECT *rect)
{
    HWND tabs = sh2_task_tabs();

    if (tabs == NULL || !sh2_tab_rect(tabs, index, rect)) {
        return 0;
    }
    sh2_to_screen(tabs, rect);
    return 1;
}

/* ---- run 11's readouts, asked for by name only ----------------------------------------- */

/* COMCTL32's messages for headers, toolbars, status bars and tree views; VC2's headers predate
 * them. */
#define SH3_HDM_GETITEMCOUNT 0x1200
#define SH3_HDM_GETITEMA 0x1203
#define SH3_HDI_MASK 0x0007
#define SH3_TB_GETBUTTON 0x0417
#define SH3_TB_BUTTONCOUNT 0x0418
#define SH3_TB_GETITEMRECT 0x041D
#define SH3_SB_GETTEXTA 0x0402
#define SH3_SB_GETTEXTLENGTHA 0x0403
#define SH3_SB_GETPARTS 0x0406
#define SH3_TVM_GETITEMRECT 0x1104
#define SH3_TVM_GETCOUNT 0x1105
#define SH3_TVM_GETNEXTITEM 0x110A
#define SH3_TVM_GETITEMA 0x110C
#define SH3_TVGN_FIRSTVISIBLE 0x0005
#define SH3_TVGN_NEXTVISIBLE 0x0006
#define SH3_TVGN_CARET 0x0009
#define SH3_TVIF_MASK 0x0059
#define SH3_ITEMS 24
#define SH3_PARTS 8
#define SH3_TIPS 4

static DWORD sh3_dword(DWORD offset)
{
    return *(const DWORD *) (sh2_page + offset);
}

/* The shared page's text, ended where its room ends. */
static const char *sh3_text(void)
{
    sh2_page[SH2_AT_TEXT + SH2_TEXT_MAX - 1] = '\0';
    return (const char *) (sh2_page + SH2_AT_TEXT);
}

HWND probe_kid_of(const char *top_class, const char *kid_class)
{
    sh2_found = NULL;
    sh2_find_class = top_class;
    EnumWindows(sh2_find_top, 0);
    return sh2_kid_of(sh2_found, kid_class);
}

/* The first line of each readout: what was asked, and whether the control answered at all. */
static DWORD sh3_head(const char *kind, const char *name, HWND control, UINT message)
{
    int answered = 0;
    DWORD count = 0;

    if (control != NULL) {
        count = sh2_send(control, message, 0, 0, &answered);
    }
    probe_start(kind);
    probe_str("f", name);
    probe_u32("found", (DWORD) (control != NULL));
    if (!answered || probe_shared() == NULL) {
        probe_str("n", "none");
        probe_end();
        return 0;
    }
    probe_u32("n", count);
    probe_u32("v", (DWORD) (IsWindowVisible(control) != 0));
    probe_end();
    return count;
}

void probe_header_lines(const char *name, HWND header)
{
    DWORD count = sh3_head("shoth", name, header, SH3_HDM_GETITEMCOUNT);
    DWORD item;

    for (item = 0; item < count && item < SH3_ITEMS; item++) {
        int answered;
        DWORD ok;

        /* HD_ITEM: mask, cxy, pszText, hbm, cchTextMax, fmt, lParam. */
        sh2_put_dword(SH2_AT_ITEM, SH3_HDI_MASK);
        sh2_put_dword(SH2_AT_ITEM + 4, 0);
        sh2_put_dword(SH2_AT_ITEM + 8, (DWORD) (sh2_page + SH2_AT_TEXT));
        sh2_put_dword(SH2_AT_ITEM + 12, 0);
        sh2_put_dword(SH2_AT_ITEM + 16, SH2_TEXT_MAX);
        sh2_put_dword(SH2_AT_ITEM + 20, 0);
        sh2_page[SH2_AT_TEXT] = '\0';
        ok = sh2_send(header, SH3_HDM_GETITEMA, item, (LPARAM) (sh2_page + SH2_AT_ITEM),
                      &answered);
        probe_start("shothi");
        probe_str("f", name);
        probe_u32("i", item);
        probe_u32("ok", (DWORD) (answered && ok != 0));
        probe_s32("w", (long) sh3_dword(SH2_AT_ITEM + 4));
        probe_hex("fmt", sh3_dword(SH2_AT_ITEM + 20));
        probe_short_text("tx", sh3_text());
        probe_end();
    }
}

void probe_toolbar_lines(const char *name, HWND toolbar)
{
    DWORD count = sh3_head("shotb", name, toolbar, SH3_TB_BUTTONCOUNT);
    DWORD item;

    for (item = 0; item < count && item < SH3_ITEMS; item++) {
        int answered;
        DWORD ok;
        RECT rect;

        /* TBBUTTON: iBitmap, idCommand, fsState, fsStyle, two reserved bytes, dwData,
         * iString. */
        probe_zero(sh2_page + SH2_AT_ITEM, 20);
        ok = sh2_send(toolbar, SH3_TB_GETBUTTON, item, (LPARAM) (sh2_page + SH2_AT_ITEM),
                      &answered);
        probe_zero(sh2_page + SH2_AT_RECT, 16);
        sh2_send(toolbar, SH3_TB_GETITEMRECT, item, (LPARAM) (sh2_page + SH2_AT_RECT),
                 &answered);
        rect = *(const RECT *) (sh2_page + SH2_AT_RECT);
        probe_start("shotbi");
        probe_str("f", name);
        probe_u32("i", item);
        probe_u32("ok", (DWORD) (ok != 0));
        probe_s32("cmd", (long) sh3_dword(SH2_AT_ITEM + 4));
        probe_s32("bm", (long) sh3_dword(SH2_AT_ITEM));
        probe_hex("st", sh2_page[SH2_AT_ITEM + 8]);
        probe_hex("sy", sh2_page[SH2_AT_ITEM + 9]);
        probe_rect("r", &rect);
        probe_end();
    }
}

void probe_status_lines(const char *name, HWND status)
{
    int answered = 0;
    DWORD parts = 0;
    DWORD part;

    if (status != NULL && probe_shared() != NULL) {
        probe_zero(sh2_page + SH2_AT_ITEM, 4 * SH3_PARTS);
        parts = sh2_send(status, SH3_SB_GETPARTS, SH3_PARTS, (LPARAM) (sh2_page + SH2_AT_ITEM),
                         &answered);
    }
    probe_start("shotsb");
    probe_str("f", name);
    probe_u32("found", (DWORD) (status != NULL));
    probe_u32("n", answered ? parts : 0);
    probe_u32("v", (DWORD) (status != NULL && IsWindowVisible(status) != 0));
    probe_end();
    for (part = 0; answered && part < parts && part < SH3_PARTS; part++) {
        long right = (long) sh3_dword(SH2_AT_ITEM + 4 * part);
        DWORD length = sh2_send(status, SH3_SB_GETTEXTLENGTHA, part, 0, &answered);

        sh2_page[SH2_AT_TEXT] = '\0';
        if ((length & 0xFFFFUL) < SH2_TEXT_MAX) {
            sh2_send(status, SH3_SB_GETTEXTA, part, (LPARAM) (sh2_page + SH2_AT_TEXT), &answered);
        }
        probe_start("shotsbi");
        probe_str("f", name);
        probe_u32("i", part);
        probe_s32("x", right);
        probe_u32("len", length & 0xFFFFUL);
        probe_hex("ty", length >> 16);
        probe_short_text("tx", sh3_text());
        probe_end();
    }
}

void probe_tree_lines(const char *name, HWND tree)
{
    DWORD count = sh3_head("shotv", name, tree, SH3_TVM_GETCOUNT);
    int answered = 0;
    DWORD caret = 0;
    DWORD item = 0;
    DWORD index;

    if (count == 0) {
        return;
    }
    caret = sh2_send(tree, SH3_TVM_GETNEXTITEM, SH3_TVGN_CARET, 0, &answered);
    item = sh2_send(tree, SH3_TVM_GETNEXTITEM, SH3_TVGN_FIRSTVISIBLE, 0, &answered);
    for (index = 0; item != 0 && index < SH3_ITEMS; index++) {
        RECT rect;

        /* TV_ITEM: mask, hItem, state, stateMask, pszText, cchTextMax, iImage,
         * iSelectedImage, cChildren, lParam. */
        probe_zero(sh2_page + SH2_AT_ITEM, 40);
        sh2_put_dword(SH2_AT_ITEM, SH3_TVIF_MASK);
        sh2_put_dword(SH2_AT_ITEM + 4, item);
        sh2_put_dword(SH2_AT_ITEM + 12, 0xFFFF);
        sh2_put_dword(SH2_AT_ITEM + 16, (DWORD) (sh2_page + SH2_AT_TEXT));
        sh2_put_dword(SH2_AT_ITEM + 20, SH2_TEXT_MAX);
        sh2_page[SH2_AT_TEXT] = '\0';
        sh2_send(tree, SH3_TVM_GETITEMA, 0, (LPARAM) (sh2_page + SH2_AT_ITEM), &answered);
        /* TVM_GETITEMRECT reads the item from the rectangle's first field. */
        probe_zero(sh2_page + SH2_AT_RECT, 16);
        sh2_put_dword(SH2_AT_RECT, item);
        sh2_send(tree, SH3_TVM_GETITEMRECT, TRUE, (LPARAM) (sh2_page + SH2_AT_RECT), &answered);
        rect = *(const RECT *) (sh2_page + SH2_AT_RECT);
        probe_start("shotvi");
        probe_str("f", name);
        probe_u32("i", index);
        probe_hex("s", sh3_dword(SH2_AT_ITEM + 8));
        probe_s32("ch", (long) sh3_dword(SH2_AT_ITEM + 32));
        probe_u32("c", (DWORD) (item == caret));
        probe_rect("r", &rect);
        probe_short_text("tx", sh3_text());
        probe_end();
        item = sh2_send(tree, SH3_TVM_GETNEXTITEM, SH3_TVGN_NEXTVISIBLE, item, &answered);
    }
}

static DWORD sh3_tip_count;
static const char *sh3_tip_name;

/* A shown tooltip, any process's: where it is and what WM_GETTEXT, which is carried between
 * processes, answers. */
static BOOL CALLBACK sh3_tip(HWND window, LPARAM lparam)
{
    char class_name[32];
    char text[64];
    RECT rect;
    DWORD length = 0;

    (void) lparam;
    sh2_class(window, class_name, sizeof(class_name));
    if (!IsWindowVisible(window) || lstrcmpA(class_name, "tooltips_class32") != 0) {
        return TRUE;
    }
    text[0] = '\0';
    SendMessageTimeoutA(window, WM_GETTEXT, sizeof(text), (LPARAM) text, SMTO_ABORTIFHUNG,
                        SH2_SEND_MS, &length);
    text[sizeof(text) - 1] = '\0';
    GetWindowRect(window, &rect);
    probe_start("shottp");
    probe_str("f", sh3_tip_name);
    probe_u32("i", sh3_tip_count);
    probe_rect("r", &rect);
    probe_u32("len", length);
    probe_short_text("tx", text);
    probe_end();
    sh3_tip_count++;
    return sh3_tip_count < SH3_TIPS;
}

void probe_tip_lines(const char *name)
{
    sh3_tip_count = 0;
    sh3_tip_name = name;
    EnumWindows(sh3_tip, 0);
    probe_start("shottps");
    probe_str("f", name);
    probe_u32("n", sh3_tip_count);
    probe_end();
}
