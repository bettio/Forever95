/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's icons and cursors (ADR-283), in W16HOST's own Win32 calls. One
 * from a module's resources is made once, from its group's chosen picture,
 * by CreateIconIndirect: a one-bit picture as a monochrome icon, its AND
 * plane over its XOR image; any other as a colour image beside its mask.
 * Loading it again answers the same handle, as Win16 shares a resource's
 * icon, and DestroyIcon leaves such an icon alone (PROVISIONAL). With no
 * instance, an IDI_ or IDC_ number is the system's own.
 */

#include "w16_icon.h"
#include "w16_win32.h"

#include "dos_calls.h"

#define RT_CURSOR16 1U
#define RT_ICON16 3U
#define RT_GROUP_CURSOR16 12U
#define RT_GROUP_ICON16 14U
#define CBM_INIT16 0x04UL
#define IDC_ARROW32 32512U
#define IDC_SIZE16 32640U
#define IDC_ICON16 32641U
#define IDC_SIZEALL32 32646U

static HICON make(const W16IconPicture *picture, bool cursor)
{
    uint8_t planes[W16_ICON_PLANES_MAX];
    uint8_t info[W16_ICON_INFO_MAX];
    bool mono = picture->bits == 1U;
    ICONINFO parts;
    HICON icon = NULL;

    if (w16_icon_planes(picture, mono, planes, sizeof(planes)) == 0 ||
        (!mono && w16_icon_info(picture, info, sizeof(info)) == 0)) {
        return NULL;
    }
    parts.fIcon = cursor ? FALSE : TRUE;
    parts.xHotspot = picture->hot_x;
    parts.yHotspot = picture->hot_y;
    parts.hbmMask = CreateBitmap(
        (int) picture->width, (int) (mono ? picture->height * 2U : picture->height), 1, 1, planes);
    parts.hbmColor = NULL;
    if (!mono) {
        HDC screen = GetDC(NULL);

        parts.hbmColor = CreateDIBitmap(screen, (const BITMAPINFOHEADER *) info, CBM_INIT16,
                                        picture->dib + picture->info_size,
                                        (const BITMAPINFO *) info, DIB_RGB_COLORS);
        (void) ReleaseDC(NULL, screen);
    }
    if (parts.hbmMask != NULL && (mono || parts.hbmColor != NULL)) {
        icon = CreateIconIndirect(&parts);
    }
    if (parts.hbmMask != NULL) {
        (void) DeleteObject(parts.hbmMask);
    }
    if (parts.hbmColor != NULL) {
        (void) DeleteObject(parts.hbmColor);
    }

    return icon;
}

/* The icon the group @p name_far names in the module @p instance names, made once. */
static HICON from_module(W16Host *host, uint16_t instance, uint32_t name_far, bool cursor)
{
    W16ResourcePlace place;
    W16IconPicture picture;
    uint32_t length = 0;
    uint16_t id = 0;
    const uint8_t *group = w16_resource_bytes(
        host, instance, cursor ? RT_GROUP_CURSOR16 : RT_GROUP_ICON16, name_far, &length, &place);
    W16LoadedIcon *free_slot = NULL;

    if (group == NULL) {
        return NULL;
    }
    for (uint32_t index = 0; index < W16_ICONS; index++) {
        W16LoadedIcon *loaded = &host->icons[index];

        if (loaded->handle != 0 && loaded->module == place.module && loaded->entry == place.entry) {
            return (HICON) (uintptr_t) loaded->handle;
        }
        if (loaded->handle == 0 && free_slot == NULL) {
            free_slot = loaded;
        }
    }
    if (!w16_icon_choose(group, length, cursor, &id)) {
        return NULL;
    }

    const uint8_t *resource =
        w16_resource_bytes(host, instance, cursor ? RT_CURSOR16 : RT_ICON16, id, &length, NULL);
    HICON icon = resource != NULL && w16_icon_picture(resource, length, cursor, &picture)
                     ? make(&picture, cursor)
                     : NULL;

    if (icon != NULL && free_slot != NULL) {
        free_slot->module = place.module;
        free_slot->entry = place.entry;
        free_slot->handle = (uint32_t) (uintptr_t) icon;
    }

    return icon;
}

/*
 * Windows 3.x has two cursors by numbers that Windows 95 keeps for its
 * programs: the four arrows are IDC_SIZEALL's (run.w16_oldcurs), and for the
 * empty icon the arrow stands in. STAND-IN: USER32 has neither number.
 */
static uint32_t cursor_of_today(uint32_t number)
{
    switch (number) {
    case IDC_SIZE16:
        return IDC_SIZEALL32;

    case IDC_ICON16:
        return IDC_ARROW32;

    default:
        return number;
    }
}

HICON w16_load_icon(W16Host *host, uint16_t instance, uint32_t name_far, bool cursor)
{
    if (instance != 0) {
        return from_module(host, instance, name_far, cursor);
    }
    if ((name_far >> 16) == 0) {
        uint32_t number = cursor ? cursor_of_today(name_far) : name_far;
        const char *name = (const char *) (uintptr_t) number;

        return cursor ? LoadCursorA(NULL, name) : LoadIconA(NULL, name);
    }

    return NULL;
}

/* LoadIcon and LoadCursor (hInstance, lpName). */
static cpu_next_t load(W16Host *host, GuestRegs *regs, bool cursor)
{
    HICON icon = w16_load_icon(host, w16_arg16(host, regs, 4), w16_arg32(host, regs, 0), cursor);

    w16_set_ax(regs, w16_object16(host, W16HandleIcon, (uint32_t) (uintptr_t) icon));

    return CpuGoOn;
}

cpu_next_t u16_LoadIcon(W16Host *host, GuestRegs *regs)
{
    return load(host, regs, false);
}

cpu_next_t u16_LoadCursor(W16Host *host, GuestRegs *regs)
{
    return load(host, regs, true);
}

/* DestroyIcon and DestroyCursor (hIcon): a resource's icon stays, shared. */
static cpu_next_t destroy(W16Host *host, GuestRegs *regs)
{
    uint32_t icon = w16_object32(host, W16HandleIcon, w16_arg16(host, regs, 0));

    for (uint32_t index = 0; index < W16_ICONS; index++) {
        if (icon != 0 && host->icons[index].handle == icon) {
            w16_set_ax(regs, 1);
            return CpuGoOn;
        }
    }
    w16_icon_forget(host, w16_arg16(host, regs, 0));
    w16_set_ax(regs, DestroyIcon((HICON) (uintptr_t) icon) ? 1U : 0U);

    return CpuGoOn;
}

cpu_next_t u16_DestroyIcon(W16Host *host, GuestRegs *regs)
{
    return destroy(host, regs);
}

cpu_next_t u16_DestroyCursor(W16Host *host, GuestRegs *regs)
{
    return destroy(host, regs);
}

/* CopyIcon and CopyCursor (hinst, hIcon): the program's own from then on. */
static cpu_next_t copy(W16Host *host, GuestRegs *regs)
{
    HICON icon = (HICON) (uintptr_t) w16_object32(host, W16HandleIcon, w16_arg16(host, regs, 0));
    HICON made = icon != NULL ? CopyIcon(icon) : NULL;

    w16_set_ax(regs, w16_object16(host, W16HandleIcon, (uint32_t) (uintptr_t) made));

    return CpuGoOn;
}

cpu_next_t u16_CopyIcon(W16Host *host, GuestRegs *regs)
{
    return copy(host, regs);
}

cpu_next_t u16_CopyCursor(W16Host *host, GuestRegs *regs)
{
    return copy(host, regs);
}

static bool is_monochrome(HDC dc)
{
    BITMAP bitmap;

    return GetObjectA(GetCurrentObject(dc, OBJ_BITMAP), sizeof(bitmap), &bitmap) != 0 &&
           bitmap.bmPlanes == 1 && bitmap.bmBitsPixel == 1;
}

/*
 * A coloured icon on a black-and-white bitmap: the mask by AND, then the
 * colours by XOR, of which GDI makes white the ground's alone and every other
 * black (run.w16_monoicon). STAND-IN: USER32 takes the nearer of the two for
 * each colour. False for an icon of two colours, which it draws right.
 */
static bool draw_on_monochrome(HDC dc, int x, int y, HICON icon)
{
    const DWORD rops[2] = {SRCAND, SRCINVERT};
    ICONINFO info;
    BITMAP bitmap;
    HDC memory;

    if (!GetIconInfo(icon, &info)) {
        return false;
    }

    const HGDIOBJ parts[2] = {info.hbmMask, info.hbmColor};
    bool colored = info.hbmColor != NULL &&
                   GetObjectA(info.hbmColor, sizeof(bitmap), &bitmap) != 0 &&
                   bitmap.bmBitsPixel != 1;

    memory = colored ? CreateCompatibleDC(NULL) : NULL;
    for (uint32_t part = 0; memory != NULL && part < 2U; part++) {
        HGDIOBJ old = SelectObject(memory, parts[part]);

        (void) BitBlt(dc, x, y, bitmap.bmWidth, bitmap.bmHeight, memory, 0, 0, rops[part]);
        (void) SelectObject(memory, old);
    }
    (void) (memory != NULL && DeleteDC(memory));
    (void) DeleteObject(info.hbmMask);
    (void) (info.hbmColor != NULL && DeleteObject(info.hbmColor));

    return memory != NULL;
}

/* DrawIcon(hDC, x, y, hIcon). */
cpu_next_t u16_DrawIcon(W16Host *host, GuestRegs *regs)
{
    HDC dc = w16_hdc_arg(host, regs, 6);
    int x = (int16_t) w16_arg16(host, regs, 4);
    int y = (int16_t) w16_arg16(host, regs, 2);
    HICON icon = (HICON) (uintptr_t) w16_object32(host, W16HandleIcon, w16_arg16(host, regs, 0));

    w16_set_ax(regs,
               (is_monochrome(dc) && draw_on_monochrome(dc, x, y, icon)) || DrawIcon(dc, x, y, icon)
                   ? 1U
                   : 0U);

    return CpuGoOn;
}

/* What a DDB of @p width by @p height holds: rows of whole words. */
static uint32_t bitmap_bytes(uint32_t width, uint32_t height, uint32_t bits)
{
    return (width * bits + 15U) / 16U * 2U * height;
}

/*
 * CreateIcon(hInst, nWidth, nHeight, nPlanes, nBitsPixel, lpANDbits,
 * lpXORbits): the bits as a bitmap of the device has them.
 */
cpu_next_t u16_CreateIcon(W16Host *host, GuestRegs *regs)
{
    uint32_t xor_far = w16_arg32(host, regs, 0);
    uint32_t and_far = w16_arg32(host, regs, 4);
    uint32_t bits = w16_arg16(host, regs, 8) & 0xFFU;
    uint32_t planes = w16_arg16(host, regs, 10) & 0xFFU;
    uint32_t height = w16_arg16(host, regs, 12);
    uint32_t width = w16_arg16(host, regs, 14);
    const BYTE *and_bits =
        cpu_host_at(host->vm, (uint16_t) (and_far >> 16), and_far & DOS_OFFSET_MASK,
                    bitmap_bytes(width, height, 1), false);
    const BYTE *xor_bits =
        cpu_host_at(host->vm, (uint16_t) (xor_far >> 16), xor_far & DOS_OFFSET_MASK,
                    bitmap_bytes(width, height, bits) * planes, false);
    HICON icon = and_bits != NULL && xor_bits != NULL
                     ? CreateIcon(GetModuleHandleA(NULL), (int) width, (int) height, (BYTE) planes,
                                  (BYTE) bits, and_bits, xor_bits)
                     : NULL;

    w16_set_ax(regs, w16_object16(host, W16HandleIcon, (uint32_t) (uintptr_t) icon));

    return CpuGoOn;
}

/* CreateCursor(hInst, xHotSpot, yHotSpot, nWidth, nHeight, lpANDbits, lpXORbits). */
cpu_next_t u16_CreateCursor(W16Host *host, GuestRegs *regs)
{
    uint32_t xor_far = w16_arg32(host, regs, 0);
    uint32_t and_far = w16_arg32(host, regs, 4);
    uint32_t height = w16_arg16(host, regs, 8);
    uint32_t width = w16_arg16(host, regs, 10);
    uint32_t bytes = bitmap_bytes(width, height, 1);
    const BYTE *and_bits =
        cpu_host_at(host->vm, (uint16_t) (and_far >> 16), and_far & DOS_OFFSET_MASK, bytes, false);
    const BYTE *xor_bits =
        cpu_host_at(host->vm, (uint16_t) (xor_far >> 16), xor_far & DOS_OFFSET_MASK, bytes, false);
    HICON cursor = and_bits != NULL && xor_bits != NULL
                       ? CreateCursor(GetModuleHandleA(NULL), (int16_t) w16_arg16(host, regs, 14),
                                      (int16_t) w16_arg16(host, regs, 12), (int) width,
                                      (int) height, and_bits, xor_bits)
                       : NULL;

    w16_set_ax(regs, w16_object16(host, W16HandleIcon, (uint32_t) (uintptr_t) cursor));

    return CpuGoOn;
}

/* An icon's number that asks how many there are. */
#define HOW_MANY 0xFFFFU
/* What SHELL32 answers for a file that is no program, and SHELL does not. */
#define NOT_A_PROGRAM 1U

/*
 * SHELL's ExtractIcon(hInst, lpszExeFileName, nIconIndex): one of the icons in a
 * program, a library or an icon file, for the caller to destroy; their count
 * for the number FFFFh; 0 where there is none (gui.w16_shreg).
 */
cpu_next_t sh16_ExtractIcon(W16Host *host, GuestRegs *regs)
{
    uint16_t number = w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    uint32_t length = 0;
    const char *path =
        cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length);
    uint32_t icon =
        path != NULL
            ? (uint32_t) (uintptr_t) ExtractIconA(NULL, path, number == HOW_MANY ? 0U : number)
            : 0U;

    if (icon <= NOT_A_PROGRAM) {
        icon = 0;
    } else if (number == HOW_MANY) {
        (void) DestroyIcon((HICON) (uintptr_t) icon);
        icon = (uint32_t) (uintptr_t) ExtractIconA(NULL, path, (UINT) -1);
    } else {
        icon = w16_object16(host, W16HandleIcon, icon);
    }
    w16_set_ax(regs, icon);

    return CpuGoOn;
}

#define WM_QUERYDRAGICON 0x0037U
#define WM_GETICON 0x007FU
#define WM_SETICON 0x0080U
#define WM_NCPAINT 0x0085U
#define WM_NCACTIVATE 0x0086U
#define BIG_ICON 1U

/*
 * Programs for Windows 3.1 may have an icon for each window and none for its
 * class: each time its caption is drawn, Windows 95 asks such a window for
 * one, WM_QUERYDRAGICON, until it has an answer (run.w16_window), unless its
 * frame is a dialog's or it has no system menu, for then no icon is drawn
 * (run.w16_dragicon). STAND-IN: USER32 never asks, so what the window answers
 * is given to it here, once the default procedure has drawn the caption.
 */
void w16_ask_icon(HWND hwnd, uint32_t message)
{
    LRESULT icon;

    if ((message != WM_NCACTIVATE && message != WM_NCPAINT) ||
        (GetWindowLongA(hwnd, GWL_STYLE) & WS_SYSMENU) == 0 ||
        (GetWindowLongA(hwnd, GWL_EXSTYLE) & WS_EX_DLGMODALFRAME) != 0 ||
        GetClassLongA(hwnd, GCL_HICON) != 0 || DefWindowProcA(hwnd, WM_GETICON, BIG_ICON, 0) != 0) {
        return;
    }
    icon = SendMessageA(hwnd, WM_QUERYDRAGICON, 0, 0);
    if (icon != 0) {
        (void) DefWindowProcA(hwnd, WM_SETICON, BIG_ICON, icon);
    }
}
