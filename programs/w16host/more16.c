/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's calls the corpus of 16-bit programs makes most that map onto
 * USER32's own (ADR-283): global atoms, which Win16 keeps in USER; the
 * cursor's place, properties, scroll bars, carets, the system menu and
 * menus made item by item, and the places and update regions of windows.
 * A property's value is a 16-bit handle and is kept as one.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define ENGLISH 0x0409U
#define CT_CTYPE1 0x00000001U
#define C1_UPPER 0x0001U
#define C1_LOWER 0x0002U
#define FLORIN '\x83'

#define POINT16_BYTES 4U
#define MF_BITMAP16 0x0004U
#define MF_POPUP16 0x0010U
#define MF_OWNERDRAW16 0x0100U

static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static cpu_next_t answer_word(GuestRegs *regs, uint32_t value)
{
    w16_set_ax(regs, (uint16_t) value);

    return CpuGoOn;
}

static cpu_next_t answer_window(W16Host *host, GuestRegs *regs, HWND hwnd)
{
    return answer_word(regs, w16_window16(host, (uint32_t) (uintptr_t) hwnd));
}

static cpu_next_t answer_menu(W16Host *host, GuestRegs *regs, HMENU menu)
{
    return answer_word(regs, w16_object16(host, W16HandleMenu, (uint32_t) (uintptr_t) menu));
}

static HMENU menu_arg(W16Host *host, GuestRegs *regs, uint32_t at)
{
    return (HMENU) (uintptr_t) w16_object32(host, W16HandleMenu, w16_arg16(host, regs, at));
}

/* ExitWindows' codes that are no exit to DOS. */
#define EW_RESTARTWINDOWS 0x42U
#define EW_REBOOTSYSTEM 0x43U

/*
 * ExitWindows(dwReturnCode, wReserved): 0 when a program refuses, which every
 * one is asked but this one (run.w16_exitwin). Windows started anew is the
 * session ended and a new one begun, the PC left on; an exit to DOS is a shut
 * down, for there is none under Windows here.
 */
cpu_next_t u16_ExitWindows(W16Host *host, GuestRegs *regs)
{
    uint16_t code = w16_arg16(host, regs, 2);
    BOOL done;

    host->leaving = true;
    done = ExitWindowsEx(code == EW_RESTARTWINDOWS ? EWX_LOGOFF
                         : code == EW_REBOOTSYSTEM ? EWX_REBOOT
                                                   : EWX_SHUTDOWN,
                         0);
    host->leaving = false;

    return answer_word(regs, done ? 1U : 0U);
}

/* ExitWindowsExec(lpszExe, lpszParams): a DOS program run while Windows is away. It never is here,
 * so the call fails, as it does where a program refuses. */
cpu_next_t u16_ExitWindowsExec(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer_word(regs, 0);
}

/* WinHelp(hWnd, lpHelpFile, wCommand, dwData): our help is a box saying there is none. */
cpu_next_t u16_WinHelp(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, WinHelpA(w16_hwnd_arg(host, regs, 10),
                                      w16_name_at(host, w16_arg32(host, regs, 6)),
                                      w16_arg16(host, regs, 4), w16_arg32(host, regs, 0))
                                 ? 1U
                                 : 0U);
}

cpu_next_t u16_GlobalAddAtom(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, GlobalAddAtomA(w16_name_at(host, w16_arg32(host, regs, 0))));
}

cpu_next_t u16_GlobalFindAtom(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, GlobalFindAtomA(w16_name_at(host, w16_arg32(host, regs, 0))));
}

cpu_next_t u16_GlobalDeleteAtom(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, GlobalDeleteAtom(w16_arg16(host, regs, 0)));
}

/* GlobalGetAtomName(nAtom, lpBuffer, nSize). */
cpu_next_t u16_GlobalGetAtomName(W16Host *host, GuestRegs *regs)
{
    int size = (int16_t) w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    char *out = size > 0 ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                       (uint32_t) size, true)
                         : NULL;

    return answer_word(regs,
                       out != NULL ? GlobalGetAtomNameA(w16_arg16(host, regs, 6), out, size) : 0U);
}

/*
 * KERNEL's atoms, the program's own: KERNEL32's table for its process. The
 * table is as large as it has to be, whatever InitAtomTable is told.
 */
cpu_next_t k16_InitAtomTable(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, InitAtomTable(w16_arg16(host, regs, 0)) ? 1U : 0U);
}

/* AddAtom(lpszName): 0 for an empty one. */
cpu_next_t k16_AddAtom(W16Host *host, GuestRegs *regs)
{
    const char *name = w16_name_at(host, w16_arg32(host, regs, 0));

    return answer_word(regs,
                       ((uintptr_t) name >> 16) != 0 && name[0] == '\0' ? 0U : AddAtomA(name));
}

cpu_next_t k16_FindAtom(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, FindAtomA(w16_name_at(host, w16_arg32(host, regs, 0))));
}

cpu_next_t k16_DeleteAtom(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, DeleteAtom(w16_arg16(host, regs, 0)));
}

/* GetAtomName(nAtom, lpBuffer, nSize). */
cpu_next_t k16_GetAtomName(W16Host *host, GuestRegs *regs)
{
    int size = (int16_t) w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    char *out = size > 0 ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                       (uint32_t) size, true)
                         : NULL;

    return answer_word(regs, out != NULL ? GetAtomNameA(w16_arg16(host, regs, 6), out, size) : 0U);
}

/* GetCursorPos(lpPoint): a POINT16. */
cpu_next_t u16_GetCursorPos(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t point16[POINT16_BYTES];
    POINT point = {0, 0};

    if (GetCursorPos(&point)) {
        put16(point16 + 0, (uint32_t) point.x);
        put16(point16 + 2, (uint32_t) point.y);
        (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, point16,
                         sizeof(point16));
    }

    return CpuGoOn;
}

cpu_next_t u16_SetCursorPos(W16Host *host, GuestRegs *regs)
{
    (void) SetCursorPos((int16_t) w16_arg16(host, regs, 2), (int16_t) w16_arg16(host, regs, 0));

    return CpuGoOn;
}

cpu_next_t u16_GetSystemMenu(W16Host *host, GuestRegs *regs)
{
    return answer_menu(host, regs,
                       GetSystemMenu(w16_hwnd_arg(host, regs, 2), w16_arg16(host, regs, 0)));
}

/* SetScrollPos(hWnd, nBar, nPos, bRedraw): the place before. */
cpu_next_t u16_SetScrollPos(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, (uint32_t) SetScrollPos(
                                 w16_hwnd_arg(host, regs, 6), (int16_t) w16_arg16(host, regs, 4),
                                 (int16_t) w16_arg16(host, regs, 2), w16_arg16(host, regs, 0)));
}

cpu_next_t u16_GetScrollPos(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, (uint32_t) GetScrollPos(w16_hwnd_arg(host, regs, 2),
                                                     (int16_t) w16_arg16(host, regs, 0)));
}

/* SetScrollRange(hWnd, nBar, nMinPos, nMaxPos, bRedraw). */
cpu_next_t u16_SetScrollRange(W16Host *host, GuestRegs *regs)
{
    (void) SetScrollRange(w16_hwnd_arg(host, regs, 8), (int16_t) w16_arg16(host, regs, 6),
                          (int16_t) w16_arg16(host, regs, 4), (int16_t) w16_arg16(host, regs, 2),
                          w16_arg16(host, regs, 0));

    return CpuGoOn;
}

/* GetScrollRange(hWnd, nBar, lpMinPos, lpMaxPos): two words. */
cpu_next_t u16_GetScrollRange(W16Host *host, GuestRegs *regs)
{
    uint32_t max_far = w16_arg32(host, regs, 0);
    uint32_t min_far = w16_arg32(host, regs, 4);
    int low = 0;
    int high = 0;
    uint8_t word[2];

    (void) GetScrollRange(w16_hwnd_arg(host, regs, 10), (int16_t) w16_arg16(host, regs, 8), &low,
                          &high);
    put16(word, (uint32_t) low);
    (void) cpu_write(host->vm, (uint16_t) (min_far >> 16), min_far & DOS_OFFSET_MASK, word, 2);
    put16(word, (uint32_t) high);
    (void) cpu_write(host->vm, (uint16_t) (max_far >> 16), max_far & DOS_OFFSET_MASK, word, 2);

    return CpuGoOn;
}

cpu_next_t u16_ShowScrollBar(W16Host *host, GuestRegs *regs)
{
    (void) ShowScrollBar(w16_hwnd_arg(host, regs, 4), (int16_t) w16_arg16(host, regs, 2),
                         w16_arg16(host, regs, 0));

    return CpuGoOn;
}

/* EnableScrollBar(hWnd, fnBar, fuArrows): whether the arrows changed. */
cpu_next_t u16_EnableScrollBar(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, EnableScrollBar(w16_hwnd_arg(host, regs, 4), w16_arg16(host, regs, 2),
                                             w16_arg16(host, regs, 0))
                                 ? 1U
                                 : 0U);
}

/* DrawFocusRect(hDC, lprc). */
cpu_next_t u16_DrawFocusRect(W16Host *host, GuestRegs *regs)
{
    RECT rect;

    if (w16_read_rect(host, w16_arg32(host, regs, 0), &rect)) {
        (void) DrawFocusRect(w16_hdc_arg(host, regs, 4), &rect);
    }

    return CpuGoOn;
}

cpu_next_t u16_GetLastActivePopup(W16Host *host, GuestRegs *regs)
{
    return answer_window(host, regs, GetLastActivePopup(w16_hwnd_arg(host, regs, 0)));
}

/* GetProp(hWnd, lpString): the 16-bit handle kept. */
cpu_next_t u16_GetProp(W16Host *host, GuestRegs *regs)
{
    return answer_word(
        regs, (uint32_t) (uintptr_t) GetPropA(w16_hwnd_arg(host, regs, 4),
                                              w16_name_at(host, w16_arg32(host, regs, 0))));
}

/* SetProp(hWnd, lpString, hData). */
cpu_next_t u16_SetProp(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, SetPropA(w16_hwnd_arg(host, regs, 6),
                                      w16_name_at(host, w16_arg32(host, regs, 2)),
                                      (HANDLE) (uintptr_t) w16_arg16(host, regs, 0))
                                 ? 1U
                                 : 0U);
}

cpu_next_t u16_RemoveProp(W16Host *host, GuestRegs *regs)
{
    return answer_word(
        regs, (uint32_t) (uintptr_t) RemovePropA(w16_hwnd_arg(host, regs, 4),
                                                 w16_name_at(host, w16_arg32(host, regs, 0))));
}

/* EnumProps' walk: a block for each property's name, and whether there was any. */
typedef struct
{
    W16Callback callback;
    uint16_t block;
    bool any;
} PropWalk;

#define PROP_NAME_BYTES 256U

/* A property whose name is an atom has the atom's text here all the same. */
static BOOL WINAPI each_prop(HWND hwnd, char *name, HANDLE data, DWORD param)
{
    PropWalk *walk = (PropWalk *) (uintptr_t) param;
    W16Host *host = walk->callback.host;
    uint16_t selector = w16_global_selector(walk->block);
    char text[PROP_NAME_BYTES] = "";
    uint32_t length = 0;

    if (((uintptr_t) name >> 16) == 0) {
        length = GlobalGetAtomNameA((WORD) (uintptr_t) name, text, sizeof(text));
    } else {
        while (length + 1U < sizeof(text) && name[length] != '\0') {
            text[length] = name[length];
            length++;
        }
    }
    walk->any = true;
    if (!cpu_write(host->vm, selector, 0, text, length + 1U)) {
        return FALSE;
    }

    const uint16_t words[4] = {w16_window16(host, (uint32_t) (uintptr_t) hwnd), selector, 0,
                               (uint16_t) (uintptr_t) data};

    return (w16_call_back(&walk->callback, words, 4) & DOS_OFFSET_MASK) != 0;
}

/* EnumProps(hWnd, lpEnumFunc): 1 when the function ended the walk, 0 at its end, -1 with no
 * property (run.w16_props). */
cpu_next_t u16_EnumProps(W16Host *host, GuestRegs *regs)
{
    PropWalk walk = {w16_callback(host, regs, w16_arg32(host, regs, 0), 0),
                     w16_global_alloc(host->global, W16_GMEM_MOVEABLE, PROP_NAME_BYTES), false};
    int went_on = 0;

    if (walk.block != 0 && walk.callback.proc != 0) {
        went_on = EnumPropsExA(w16_hwnd_arg(host, regs, 4), each_prop, (LPARAM) &walk);
    }
    if (walk.block != 0) {
        (void) w16_global_free(host->global, walk.block);
    }

    return answer_word(regs, !walk.any ? DOS_OFFSET_MASK : went_on == 0 ? 1U : 0U);
}

cpu_next_t u16_WaitMessage(W16Host *host, GuestRegs *regs)
{
    (void) host;
    (void) regs;
    (void) WaitMessage();

    return CpuGoOn;
}

/* AdjustWindowRect(lprc, dwStyle, bMenu) and AdjustWindowRectEx(..., dwExStyle). */
static cpu_next_t adjust(W16Host *host, GuestRegs *regs, bool ex)
{
    uint32_t base = ex ? 4U : 0U;
    uint32_t far = w16_arg32(host, regs, base + 6U);
    RECT rect;

    if (w16_read_rect(host, far, &rect) &&
        AdjustWindowRectEx(&rect, w16_arg32(host, regs, base + 2U), w16_arg16(host, regs, base),
                           ex ? w16_arg32(host, regs, 0) : 0)) {
        w16_write_rect(host, far, &rect);
    }

    return CpuGoOn;
}

cpu_next_t u16_AdjustWindowRect(W16Host *host, GuestRegs *regs)
{
    return adjust(host, regs, false);
}

cpu_next_t u16_AdjustWindowRectEx(W16Host *host, GuestRegs *regs)
{
    return adjust(host, regs, true);
}

/* GetNextWindow(hWnd, wFlag): GW_HWNDNEXT or GW_HWNDPREV. */
cpu_next_t u16_GetNextWindow(W16Host *host, GuestRegs *regs)
{
    return answer_window(host, regs,
                         GetWindow(w16_hwnd_arg(host, regs, 2), w16_arg16(host, regs, 0)));
}

/* ScrollWindow(hWnd, XAmount, YAmount, lpRect, lpClipRect): each rectangle may be NULL. */
cpu_next_t u16_ScrollWindow(W16Host *host, GuestRegs *regs)
{
    uint32_t scroll_far = w16_arg32(host, regs, 4);
    uint32_t clip_far = w16_arg32(host, regs, 0);
    RECT scroll;
    RECT clip;

    if ((scroll_far == 0 || w16_read_rect(host, scroll_far, &scroll)) &&
        (clip_far == 0 || w16_read_rect(host, clip_far, &clip))) {
        (void) ScrollWindow(w16_hwnd_arg(host, regs, 12), (int16_t) w16_arg16(host, regs, 10),
                            (int16_t) w16_arg16(host, regs, 8), scroll_far != 0 ? &scroll : NULL,
                            clip_far != 0 ? &clip : NULL);
    }

    return CpuGoOn;
}

/*
 * ScrollWindowEx(hWnd, dx, dy, lprcScroll, lprcClip, hrgnUpdate, lprcUpdate,
 * fuScroll): what was uncovered, as a region and a rectangle where they are
 * asked for, and its kind.
 */
cpu_next_t u16_ScrollWindowEx(W16Host *host, GuestRegs *regs)
{
    uint32_t scroll_far = w16_arg32(host, regs, 12);
    uint32_t clip_far = w16_arg32(host, regs, 8);
    uint32_t update_far = w16_arg32(host, regs, 2);
    RECT scroll;
    RECT clip;
    RECT update = {0, 0, 0, 0};
    int kind = 0;

    if ((scroll_far == 0 || w16_read_rect(host, scroll_far, &scroll)) &&
        (clip_far == 0 || w16_read_rect(host, clip_far, &clip))) {
        kind = ScrollWindowEx(w16_hwnd_arg(host, regs, 20), (int16_t) w16_arg16(host, regs, 18),
                              (int16_t) w16_arg16(host, regs, 16), scroll_far != 0 ? &scroll : NULL,
                              clip_far != 0 ? &clip : NULL,
                              (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 6),
                              update_far != 0 ? &update : NULL, w16_arg16(host, regs, 0));
        if (update_far != 0) {
            w16_write_rect(host, update_far, &update);
        }
    }

    return answer_word(regs, (uint32_t) kind);
}

/* ScrollDC(hdc, dx, dy, lprcScroll, lprcClip, hrgnUpdate, lprcUpdate): what is uncovered, as a
 * region and a rectangle where they are asked for. */
cpu_next_t u16_ScrollDC(W16Host *host, GuestRegs *regs)
{
    uint32_t update_far = w16_arg32(host, regs, 0);
    uint32_t clip_far = w16_arg32(host, regs, 6);
    uint32_t scroll_far = w16_arg32(host, regs, 10);
    RECT scroll;
    RECT clip;
    RECT update = {0, 0, 0, 0};
    BOOL done = FALSE;

    if ((scroll_far == 0 || w16_read_rect(host, scroll_far, &scroll)) &&
        (clip_far == 0 || w16_read_rect(host, clip_far, &clip))) {
        done =
            ScrollDC(w16_hdc_arg(host, regs, 18), (int16_t) w16_arg16(host, regs, 16),
                     (int16_t) w16_arg16(host, regs, 14), scroll_far != 0 ? &scroll : NULL,
                     clip_far != 0 ? &clip : NULL, (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 4),
                     update_far != 0 ? &update : NULL);
        if (update_far != 0) {
            w16_write_rect(host, update_far, &update);
        }
    }

    return answer_word(regs, done ? 1U : 0U);
}

/* ShowOwnedPopups(hWnd, fShow): the windows that it owns. */
cpu_next_t u16_ShowOwnedPopups(W16Host *host, GuestRegs *regs)
{
    (void) ShowOwnedPopups(w16_hwnd_arg(host, regs, 2), w16_arg16(host, regs, 0) != 0);

    return CpuGoOn;
}

cpu_next_t u16_IsMenu(W16Host *host, GuestRegs *regs)
{
    HMENU menu = (HMENU) (uintptr_t) w16_object32(host, W16HandleMenu, w16_arg16(host, regs, 0));

    return answer_word(regs, menu != NULL && IsMenu(menu) ? 1U : 0U);
}

/* CreateCaret(hWnd, hBitmap, nWidth, nHeight): a bitmap of 0 or 1 says black or grey. */
cpu_next_t u16_CreateCaret(W16Host *host, GuestRegs *regs)
{
    (void) CreateCaret(w16_hwnd_arg(host, regs, 6), (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 4),
                       (int16_t) w16_arg16(host, regs, 2), (int16_t) w16_arg16(host, regs, 0));

    return CpuGoOn;
}

cpu_next_t u16_DestroyCaret(W16Host *host, GuestRegs *regs)
{
    (void) host;
    (void) regs;
    (void) DestroyCaret();

    return CpuGoOn;
}

cpu_next_t u16_SetCaretPos(W16Host *host, GuestRegs *regs)
{
    (void) SetCaretPos((int16_t) w16_arg16(host, regs, 2), (int16_t) w16_arg16(host, regs, 0));

    return CpuGoOn;
}

cpu_next_t u16_HideCaret(W16Host *host, GuestRegs *regs)
{
    (void) HideCaret(w16_hwnd_arg(host, regs, 0));

    return CpuGoOn;
}

cpu_next_t u16_ShowCaret(W16Host *host, GuestRegs *regs)
{
    (void) ShowCaret(w16_hwnd_arg(host, regs, 0));

    return CpuGoOn;
}

/*
 * A menu item's id and its new item, by its flags: a popup's id is its
 * menu, widened; a bitmap's item is a 16-bit handle; an owner-drawn one's
 * data; anything else a string.
 */
static void item_of(W16Host *host, uint32_t flags, uint32_t id16, uint32_t item16, UINT *id_out,
                    const char **item_out)
{
    *id_out = (flags & MF_POPUP16) != 0 ? w16_object32(host, W16HandleMenu, (uint16_t) id16) : id16;
    if ((flags & MF_BITMAP16) != 0) {
        *item_out = (const char *) (uintptr_t) (item16 & DOS_OFFSET_MASK);
    } else if ((flags & MF_OWNERDRAW16) != 0) {
        *item_out = (const char *) (uintptr_t) item16;
    } else {
        *item_out = w16_name_at(host, item16);
    }
}

/* AppendMenu(hMenu, uFlags, uIDNewItem, lpNewItem). */
cpu_next_t u16_AppendMenu(W16Host *host, GuestRegs *regs)
{
    uint32_t flags = w16_arg16(host, regs, 6);
    UINT id;
    const char *item;

    item_of(host, flags, w16_arg16(host, regs, 4), w16_arg32(host, regs, 0), &id, &item);

    return answer_word(regs, AppendMenuA(menu_arg(host, regs, 8), flags, id, item) ? 1U : 0U);
}

/*
 * An entry of a menu changed. Windows 3.1's system menus have a "Switch
 * To..." that those of today have not, and programs put an entry of their own
 * in its place: Windows 95 says that it is done, and does nothing
 * (run.w16_sysmenu).
 */
static BOOL modify_item(HMENU menu, UINT position, uint32_t flags, UINT id, const char *item)
{
    return ModifyMenuA(menu, position, flags, id, item) ||
           (position == SC_TASKLIST && (flags & MF_BYPOSITION) == 0 && IsMenu(menu));
}

/* InsertMenu and ModifyMenu (hMenu, uPosition, uFlags, uIDNewItem, lpNewItem). */
static cpu_next_t change_menu(W16Host *host, GuestRegs *regs, bool modify)
{
    HMENU menu = menu_arg(host, regs, 10);
    UINT position = w16_arg16(host, regs, 8);
    uint32_t flags = w16_arg16(host, regs, 6);
    UINT id;
    const char *item;

    item_of(host, flags, w16_arg16(host, regs, 4), w16_arg32(host, regs, 0), &id, &item);

    return answer_word(regs, (modify ? modify_item(menu, position, flags, id, item)
                                     : InsertMenuA(menu, position, flags, id, item))
                                 ? 1U
                                 : 0U);
}

cpu_next_t u16_InsertMenu(W16Host *host, GuestRegs *regs)
{
    return change_menu(host, regs, false);
}

cpu_next_t u16_ModifyMenu(W16Host *host, GuestRegs *regs)
{
    return change_menu(host, regs, true);
}

/* ChangeMenu's flags for what it is to do; with none of them it inserts. */
#define MF_CHANGE 0x0080U
#define MF_APPEND 0x0100U
#define MF_DELETE 0x0200U
#define MF_REMOVE 0x1000U
#define CHANGES (MF_CHANGE | MF_APPEND | MF_DELETE | MF_REMOVE)

/*
 * ChangeMenu(hMenu, cmd, lpNewItem, cmdInsert, flags), Windows 2's one call
 * for all of them: an item is taken out by its place whatever the flags say
 * of @c cmd, and an item to go goes even when it is to change too
 * (run.w16_menumore).
 */
cpu_next_t u16_ChangeMenu(W16Host *host, GuestRegs *regs)
{
    uint32_t change = w16_arg16(host, regs, 0);
    uint32_t flags = change & ~CHANGES;
    UINT position = w16_arg16(host, regs, 8);
    HMENU menu = menu_arg(host, regs, 10);
    UINT id;
    const char *item;
    BOOL done;

    item_of(host, flags, w16_arg16(host, regs, 2), w16_arg32(host, regs, 4), &id, &item);
    if ((change & MF_DELETE) != 0) {
        done = DeleteMenu(menu, position, flags);
    } else if ((change & MF_REMOVE) != 0) {
        done = RemoveMenu(menu, position, flags | MF_BYPOSITION);
    } else if ((change & MF_CHANGE) != 0) {
        done = modify_item(menu, position, flags, id, item);
    } else if ((change & MF_APPEND) != 0) {
        done = AppendMenuA(menu, flags, id, item);
    } else {
        done = InsertMenuA(menu, position, flags, id, item);
    }

    return answer_word(regs, done ? 1U : 0U);
}

/* DeleteMenu and RemoveMenu (hMenu, uPosition, uFlags). */
cpu_next_t u16_DeleteMenu(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, DeleteMenu(menu_arg(host, regs, 4), w16_arg16(host, regs, 2),
                                        w16_arg16(host, regs, 0))
                                 ? 1U
                                 : 0U);
}

cpu_next_t u16_RemoveMenu(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, RemoveMenu(menu_arg(host, regs, 4), w16_arg16(host, regs, 2),
                                        w16_arg16(host, regs, 0))
                                 ? 1U
                                 : 0U);
}

cpu_next_t u16_CreateMenu(W16Host *host, GuestRegs *regs)
{
    return answer_menu(host, regs, CreateMenu());
}

cpu_next_t u16_CreatePopupMenu(W16Host *host, GuestRegs *regs)
{
    return answer_menu(host, regs, CreatePopupMenu());
}

/* SetMessageQueue(cMsg): a thread's queue holds what it holds; always room. */
cpu_next_t u16_SetMessageQueue(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer_word(regs, 1);
}

cpu_next_t u16_GetMenuCheckMarkDimensions(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_dx_ax(regs, (uint32_t) GetMenuCheckMarkDimensions());

    return CpuGoOn;
}

/* InvalidateRgn(hWnd, hRgn, bErase) and ValidateRgn(hWnd, hRgn): a region crosses as its word. */
cpu_next_t u16_InvalidateRgn(W16Host *host, GuestRegs *regs)
{
    (void) InvalidateRgn(w16_hwnd_arg(host, regs, 4),
                         (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 2), w16_arg16(host, regs, 0));

    return CpuGoOn;
}

cpu_next_t u16_ValidateRgn(W16Host *host, GuestRegs *regs)
{
    (void) ValidateRgn(w16_hwnd_arg(host, regs, 2), (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 0));

    return CpuGoOn;
}

/* RedrawWindow(hWnd, lprcUpdate, hrgnUpdate, flags). */
cpu_next_t u16_RedrawWindow(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 4);
    RECT rect;

    if (far != 0 && !w16_read_rect(host, far, &rect)) {
        return answer_word(regs, 0);
    }

    return answer_word(regs, RedrawWindow(w16_hwnd_arg(host, regs, 8), far != 0 ? &rect : NULL,
                                          (HGDIOBJ) (uintptr_t) w16_arg16(host, regs, 2),
                                          w16_arg16(host, regs, 0))
                                 ? 1U
                                 : 0U);
}

/* ChildWindowFromPoint(hWndParent, pt): a POINT by value, x in its low word. */
cpu_next_t u16_ChildWindowFromPoint(W16Host *host, GuestRegs *regs)
{
    uint32_t value = w16_arg32(host, regs, 0);
    POINT point = {(int16_t) (value & DOS_OFFSET_MASK), (int16_t) (value >> 16)};

    return answer_window(host, regs, ChildWindowFromPoint(w16_hwnd_arg(host, regs, 4), point));
}

/* IsCharAlpha(ch): a letter of either case by the character's type, but not the florin sign
 * (run.w16_alpha). */
cpu_next_t u16_IsCharAlpha(W16Host *host, GuestRegs *regs)
{
    const char character = (char) (w16_arg16(host, regs, 0) & 0xFFU);
    WORD type = 0;

    (void) GetStringTypeA(ENGLISH, CT_CTYPE1, &character, 1, &type);
    w16_set_ax(regs, (type & (C1_UPPER | C1_LOWER)) != 0 && character != FLORIN ? 1U : 0U);

    return CpuGoOn;
}

/* IsCharAlphaNumeric(ch): a letter or a digit of the ANSI set. */
cpu_next_t u16_IsCharAlphaNumeric(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs,
                       IsCharAlphaNumericA((char) (w16_arg16(host, regs, 0) & 0xFFU)) ? 1U : 0U);
}

/* SHELL's DragAcceptFiles(hWnd, fAccept). */
cpu_next_t sh16_DragAcceptFiles(W16Host *host, GuestRegs *regs)
{
    DragAcceptFiles(w16_hwnd_arg(host, regs, 2), w16_arg16(host, regs, 0) != 0);

    return CpuGoOn;
}

/* WNetGetConnection's answers, and the longest name of a device, "LPT1:", with its NUL. */
#define WN_NOT_CONNECTED 0x30U
#define WN_BAD_LOCALNAME 0x33U
#define LOCAL_NAME_SIZE 6U
/* More than there are, COLOR_SCROLLBAR to COLOR_INFOBK. */
#define SYSTEM_COLORS 32

/* GetQueueStatus(fuFlags): what came since it was last asked, and what is there, a word each. */
cpu_next_t u16_GetQueueStatus(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, GetQueueStatus(w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* GetInputState(): whether a key or a button of the mouse waits. */
cpu_next_t u16_GetInputState(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer_word(regs, (GetQueueStatus(QS_KEY | QS_MOUSEBUTTON) >> 16) != 0 ? 1U : 0U);
}

/* CloseWindow(hWnd), which makes an icon of it, and OpenIcon(hWnd): whether it was one. */
cpu_next_t u16_CloseWindow(W16Host *host, GuestRegs *regs)
{
    (void) CloseWindow(w16_hwnd_arg(host, regs, 0));

    return CpuGoOn;
}

cpu_next_t u16_OpenIcon(W16Host *host, GuestRegs *regs)
{
    HWND hwnd = w16_hwnd_arg(host, regs, 0);
    bool icon = IsIconic(hwnd);

    if (icon) {
        (void) ShowWindow(hwnd, SW_SHOWNORMAL);
    }

    return answer_word(regs, icon ? 1U : 0U);
}

/* ArrangeIconicWindows(hWnd): how high a row of icons is. */
cpu_next_t u16_ArrangeIconicWindows(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, ArrangeIconicWindows(w16_hwnd_arg(host, regs, 0)));
}

/* HiliteMenuItem(hWnd, hMenu, idHiliteItem, fuHilite). */
cpu_next_t u16_HiliteMenuItem(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, HiliteMenuItem(w16_hwnd_arg(host, regs, 6),
                                            (HMENU) (uintptr_t) w16_arg16(host, regs, 4),
                                            w16_arg16(host, regs, 2), w16_arg16(host, regs, 0))
                                 ? 1U
                                 : 0U);
}

/* LockWindowUpdate(hwndLock): 0 frees the one that is locked. */
cpu_next_t u16_LockWindowUpdate(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, LockWindowUpdate(w16_hwnd_arg(host, regs, 0)) ? 1U : 0U);
}

/* SetDoubleClickTime(uInterval): 0 for the usual. */
cpu_next_t u16_SetDoubleClickTime(W16Host *host, GuestRegs *regs)
{
    (void) SetDoubleClickTime(w16_arg16(host, regs, 0));

    return CpuGoOn;
}

/* SetSysColors(cDspElements, lpnDspElements, lpdwRgbValues): the elements are ints. */
cpu_next_t u16_SetSysColors(W16Host *host, GuestRegs *regs)
{
    int count = (int16_t) w16_arg16(host, regs, 8);
    uint32_t which_far = w16_arg32(host, regs, 4);
    uint32_t colors_far = w16_arg32(host, regs, 0);
    int which[SYSTEM_COLORS];

    if (count <= 0 || count > SYSTEM_COLORS) {
        return CpuGoOn;
    }

    const uint8_t *words = cpu_host_at(host->vm, (uint16_t) (which_far >> 16),
                                       which_far & DOS_OFFSET_MASK, (uint32_t) count * 2U, false);
    const COLORREF *colors =
        cpu_host_at(host->vm, (uint16_t) (colors_far >> 16), colors_far & DOS_OFFSET_MASK,
                    (uint32_t) count * (uint32_t) sizeof(*colors), false);

    if (words != NULL && colors != NULL) {
        for (int i = 0; i < count; i++) {
            which[i] = words[2 * i] | words[2 * i + 1] << 8;
        }
        (void) SetSysColors(count, which, colors);
    }

    return CpuGoOn;
}

/*
 * GetPriorityClipboardFormat(lpuPriorityList, cEntries): the first of the
 * list that the clipboard has, 0 for an empty clipboard, -1 for none of them.
 */
cpu_next_t u16_GetPriorityClipboardFormat(W16Host *host, GuestRegs *regs)
{
    int count = (int16_t) w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);

    if (CountClipboardFormats() == 0) {
        return answer_word(regs, 0);
    }
    for (int i = 0; i < count; i++) {
        uint16_t format = 0;

        if (!cpu_read(host->vm, (uint16_t) (far >> 16), (far + 2U * (uint32_t) i) & DOS_OFFSET_MASK,
                      &format, sizeof(format))) {
            break;
        }
        if (IsClipboardFormatAvailable(format)) {
            return answer_word(regs, format);
        }
    }

    return answer_word(regs, 0xFFFFU);
}

/* IsCharUpper(chTest): every letter is a small one or a capital. */
cpu_next_t u16_IsCharUpper(W16Host *host, GuestRegs *regs)
{
    char c = (char) (w16_arg16(host, regs, 0) & 0xFFU);

    return answer_word(regs, IsCharAlphaA(c) && !IsCharLowerA(c) ? 1U : 0U);
}

/*
 * ReplyMessage(lResult): nothing for a message nobody waits for. STAND-IN: a
 * sender that waits in another program hears when the procedure returns, for
 * USER32 has no way to let it go sooner.
 */
cpu_next_t u16_ReplyMessage(W16Host *host, GuestRegs *regs)
{
    (void) host;
    (void) regs;

    return CpuGoOn;
}

/* IsCharLower(chTest). */
cpu_next_t u16_IsCharLower(W16Host *host, GuestRegs *regs)
{
    return answer_word(regs, IsCharLowerA((char) (w16_arg16(host, regs, 0) & 0xFFU)) ? 1U : 0U);
}

/* GetMessageExtraInfo(). */
cpu_next_t u16_GetMessageExtraInfo(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_dx_ax(regs, (uint32_t) GetMessageExtraInfo());

    return CpuGoOn;
}

/*
 * WNetGetConnection(lpszLocalName, lpszRemoteName, lpcbRemoteName): no drive
 * and no printer's port is a network's here; any other name is no device's.
 */
cpu_next_t u16_WNetGetConnection(W16Host *host, GuestRegs *regs)
{
    const char *name = w16_name_at(host, w16_arg32(host, regs, 8));
    char known[LOCAL_NAME_SIZE] = "";
    bool device = false;

    if (((uintptr_t) name >> 16) != 0 && lstrlenA(name) < (int) sizeof(known)) {
        (void) lstrcpyA(known, name);
        (void) CharUpperA(known);
        device = (known[0] >= 'A' && known[0] <= 'Z' && known[1] == ':' && known[2] == '\0') ||
                 (known[0] == 'L' && known[1] == 'P' && known[2] == 'T' && known[3] >= '1' &&
                  known[3] <= '9' && (known[4] == '\0' || (known[4] == ':' && known[5] == '\0')));
    }
    w16_set_ax(regs, device ? WN_NOT_CONNECTED : WN_BAD_LOCALNAME);

    return CpuGoOn;
}
