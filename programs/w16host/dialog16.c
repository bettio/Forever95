/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's dialogs (ADR-283), in W16HOST's own Win32 calls. A dialog from a
 * module's resources is its 16-bit template rewritten as Win32's and made
 * by USER32's indirect calls, its procedure a thunk answering in AX alone.
 * Until its WM_INITDIALOG, a procedure of the host's own stands in front of
 * that thunk, passing every message on: at the first it gives the dialog the
 * menu its template names, at WM_INITDIALOG the icons of the template's
 * SS_ICON statics, both from the module, since USER32 finds them in PE
 * resources only, and then it hands the dialog to the thunk. A dialog of a
 * class of the program's may have no procedure (run.w16_dlgclass): then none
 * stands in front either, unless there is a menu or an icon to give. A dialog
 * has the 4.0 look every program's has (PROVISIONAL: Windows 95 gives a 3.10
 * program's its bold font and old frame; queued).
 */

#include "w16_template.h"
#include "w16_win32.h"

#include "dos_calls.h"

#define RT_DIALOG16 5U
/* The largest Win32 template made from a 16-bit one (PROVISIONAL). */
#define DIALOG_TEMPLATE_MAX 16384U
/* A menu bar of one row, with the line under it. */
#define SM_CYMENU 15

/* A dialog being made, until its WM_INITDIALOG; dialogs made inside one's nest. */
typedef struct DialogStart
{
    W16Host *host;
    uint16_t instance;
    W16DialogFound found;
    /* The menu the dialog is still to be given. */
    HMENU menu;
    DLGPROC proc;
    struct DialogStart *outer;
} DialogStart;

static DialogStart *starting;

/*
 * The dialog has its menu before it hears anything, the window as much taller
 * as the bar is high and its client area as the template has it
 * (run.w16_dlgmenu). What is sent as the bar comes is not for the procedure.
 */
static void give_menu(DialogStart *start, HWND dialog)
{
    HMENU menu = start->menu;
    RECT window;

    (void) GetWindowRect(dialog, &window);
    start->menu = NULL;
    starting = NULL;
    (void) SetMenu(dialog, menu);
    (void) SetWindowPos(dialog, NULL, 0, 0, window.right - window.left,
                        window.bottom - window.top + GetSystemMetrics(SM_CYMENU),
                        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    starting = start;
}

static BOOL WINAPI start_dialog(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    DialogStart *start = starting;

    if (start == NULL) {
        return FALSE;
    }
    if (start->menu != NULL) {
        give_menu(start, dialog);
    }
    if (message == WM_INITDIALOG) {
        starting = start->outer;
        for (uint32_t index = 0; index < start->found.icon_count; index++) {
            HICON icon =
                w16_load_icon(start->host, start->instance, start->found.icons[index].icon, false);

            if (icon != NULL) {
                (void) SendDlgItemMessageA(dialog, start->found.icons[index].item, STM_SETICON,
                                           (WPARAM) icon, 0);
            }
        }
        (void) SetWindowLongA(dialog, DWL_DLGPROC, (LONG) (uintptr_t) start->proc);
    }

    return start->proc != NULL ? start->proc(dialog, message, wparam, lparam) : FALSE;
}

/*
 * The dialog of the 16-bit template @p template16, @p length bytes at most,
 * with the 16-bit procedure @p proc16: made, or run to its end with @p modal.
 */
static int32_t make_dialog(W16Host *host, uint16_t instance, const uint8_t *template16,
                           uint32_t length, HWND parent, uint32_t proc16, LPARAM param, bool modal)
{
    static uint8_t rewritten[DIALOG_TEMPLATE_MAX];
    DialogStart start = {host, instance, {{{0, 0}}, 0, NULL, 0}, NULL, NULL, starting};
    uint16_t outer_instance = host->creating_instance;
    uint32_t module = 0;
    DLGPROC first;
    int32_t answer;

    if (template16 == NULL || !w16_module32(host, instance, &module) ||
        w16_dialog_template(template16, length, rewritten, sizeof(rewritten), &start.found) == 0) {
        return modal ? -1 : 0;
    }
    start.proc = (DLGPROC) (uintptr_t) w16_proc32(host, proc16, W16ProcDialog);
    if (start.proc == NULL && proc16 != 0) {
        return modal ? -1 : 0;
    }
    /* Without the menu that its template names there is no dialog (run.w16_dlgmenu). */
    if (start.found.menu_name != NULL || start.found.menu_number != 0) {
        start.menu =
            w16_load_menu_called(host, instance, start.found.menu_name, start.found.menu_number);
        if (start.menu == NULL) {
            return modal ? -1 : 0;
        }
    }
    first = start.proc != NULL || start.found.icon_count != 0 || start.menu != NULL ? start_dialog
                                                                                    : NULL;
    starting = &start;
    host->creating_instance = instance;
    answer = modal ? DialogBoxIndirectParamA((HINSTANCE) (uintptr_t) module, rewritten, parent,
                                             first, param)
                   : (int32_t) (uintptr_t) CreateDialogIndirectParamA(
                         (HINSTANCE) (uintptr_t) module, rewritten, parent, first, param);
    host->creating_instance = outer_instance;
    starting = start.outer;
    if (start.menu != NULL) {
        (void) DestroyMenu(start.menu);
    }

    return answer;
}

/*
 * CreateDialog and CreateDialogParam (hInstance, lpTemplateName, hWndParent,
 * lpDialogFunc[, dwInitParam]); DialogBox and DialogBoxParam likewise.
 * @p at is where hInstance lies among the arguments.
 */
static cpu_next_t dialog(W16Host *host, GuestRegs *regs, uint32_t at, bool param, bool modal)
{
    uint32_t base = param ? 4U : 0U;
    uint16_t instance = w16_arg16(host, regs, at);
    uint32_t length = 0;
    const uint8_t *template16 = w16_resource_bytes(host, instance, RT_DIALOG16,
                                                   w16_arg32(host, regs, base + 6U), &length, NULL);
    int32_t answer = make_dialog(host, instance, template16, length,
                                 w16_hwnd_arg(host, regs, base + 4U), w16_arg32(host, regs, base),
                                 param ? (LPARAM) w16_arg32(host, regs, 0) : 0, modal);

    w16_set_ax(regs, modal ? (uint16_t) answer : w16_window16(host, (uint32_t) answer));

    return CpuGoOn;
}

cpu_next_t u16_CreateDialog(W16Host *host, GuestRegs *regs)
{
    return dialog(host, regs, 10, false, false);
}

cpu_next_t u16_CreateDialogParam(W16Host *host, GuestRegs *regs)
{
    return dialog(host, regs, 14, true, false);
}

cpu_next_t u16_DialogBox(W16Host *host, GuestRegs *regs)
{
    return dialog(host, regs, 10, false, true);
}

cpu_next_t u16_DialogBoxParam(W16Host *host, GuestRegs *regs)
{
    return dialog(host, regs, 14, true, true);
}

/*
 * DialogBoxIndirect and DialogBoxIndirectParam (hInstance, hDialogTemplate,
 * hWndOwner, lpDialogFunc[, dwInitParam]): the template in a block of global
 * memory.
 */
static cpu_next_t box_indirect(W16Host *host, GuestRegs *regs, bool param)
{
    uint32_t base = param ? 4U : 0U;
    uint16_t block = w16_arg16(host, regs, base + 6U);
    uint32_t length = w16_global_size(host->global, block);
    const uint8_t *template16 =
        length != 0 ? cpu_host_at(host->vm, w16_global_selector(block), 0, length, false) : NULL;

    w16_set_ax(regs, (uint16_t) make_dialog(host, w16_arg16(host, regs, base + 8U), template16,
                                            length, w16_hwnd_arg(host, regs, base + 4U),
                                            w16_arg32(host, regs, base),
                                            param ? (LPARAM) w16_arg32(host, regs, 0) : 0, true));

    return CpuGoOn;
}

cpu_next_t u16_DialogBoxIndirect(W16Host *host, GuestRegs *regs)
{
    return box_indirect(host, regs, false);
}

cpu_next_t u16_DialogBoxIndirectParam(W16Host *host, GuestRegs *regs)
{
    return box_indirect(host, regs, true);
}

/*
 * CreateDialogIndirect and CreateDialogIndirectParam (hInstance, lpDialogTemplate,
 * hWndParent, lpDialogFunc[, dwInitParam]): the template where the program
 * has it, which is taken to reach to its segment's end.
 */
static cpu_next_t create_indirect(W16Host *host, GuestRegs *regs, bool param)
{
    uint32_t base = param ? 4U : 0U;
    uint32_t far = w16_arg32(host, regs, base + 6U);
    uint32_t offset = far & DOS_OFFSET_MASK;
    uint32_t end = w16_segment_size(host, (uint16_t) (far >> 16));
    const uint8_t *template16 =
        offset < end ? cpu_host_at(host->vm, (uint16_t) (far >> 16), offset, end - offset, false)
                     : NULL;
    int32_t answer = make_dialog(host, w16_arg16(host, regs, base + 10U), template16, end - offset,
                                 w16_hwnd_arg(host, regs, base + 4U), w16_arg32(host, regs, base),
                                 param ? (LPARAM) w16_arg32(host, regs, 0) : 0, false);

    w16_set_ax(regs, w16_window16(host, (uint32_t) answer));

    return CpuGoOn;
}

cpu_next_t u16_CreateDialogIndirect(W16Host *host, GuestRegs *regs)
{
    return create_indirect(host, regs, false);
}

cpu_next_t u16_CreateDialogIndirectParam(W16Host *host, GuestRegs *regs)
{
    return create_indirect(host, regs, true);
}

/* EndDialog(hDlg, nResult). */
cpu_next_t u16_EndDialog(W16Host *host, GuestRegs *regs)
{
    (void) EndDialog(w16_hwnd_arg(host, regs, 2), (int16_t) w16_arg16(host, regs, 0));

    return CpuGoOn;
}

/* IsDialogMessage(hDlg, lpMsg): MSG16 given to USER32 as MSG. */
cpu_next_t u16_IsDialogMessage(W16Host *host, GuestRegs *regs)
{
    MSG msg;

    w16_set_ax(regs, w16_read_msg(host, w16_arg32(host, regs, 0), &msg) &&
                             IsDialogMessageA(w16_hwnd_arg(host, regs, 4), &msg)
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

/* A control's number is a word without a sign, as CreateWindow and the templates keep it, from
 * 8000h up too (run.w16_highid). */
static HWND item_of(W16Host *host, GuestRegs *regs, uint32_t at)
{
    return GetDlgItem(w16_hwnd_arg(host, regs, at + 2U), w16_arg16(host, regs, at));
}

/* GetDlgItem(hDlg, nIDDlgItem). */
cpu_next_t u16_GetDlgItem(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_window16(host, (uint32_t) (uintptr_t) item_of(host, regs, 0)));

    return CpuGoOn;
}

/* SendDlgItemMessage(hDlg, nIDDlgItem, uMsg, wParam, lParam): SendMessage's to the item. */
cpu_next_t u16_SendDlgItemMessage(W16Host *host, GuestRegs *regs)
{
    const W16Message message16 = {w16_window16(host, (uint32_t) (uintptr_t) item_of(host, regs, 8)),
                                  w16_arg16(host, regs, 6), w16_arg16(host, regs, 4),
                                  w16_arg32(host, regs, 0)};

    return w16_send(host, regs, &message16, false);
}

/* SetDlgItemText(hDlg, nIDDlgItem, lpString). */
cpu_next_t u16_SetDlgItemText(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t length = 0;
    const char *text =
        far != 0 ? cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length)
                 : NULL;

    W16Given given;

    w16_give(host, &given, (uint32_t) (uintptr_t) text, far);
    (void) SetDlgItemTextA(w16_hwnd_arg(host, regs, 6), w16_arg16(host, regs, 4), text);
    w16_take_back(host, &given);

    return CpuGoOn;
}

/* GetDlgItemText(hDlg, nIDDlgItem, lpString, nMaxCount): the text and its length. */
cpu_next_t u16_GetDlgItemText(W16Host *host, GuestRegs *regs)
{
    int size = (int16_t) w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    char *out = size > 0 ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                       (uint32_t) size, true)
                         : NULL;

    W16Given given;

    w16_give(host, &given, (uint32_t) (uintptr_t) out, far);
    w16_set_ax(regs, out != NULL ? (uint16_t) GetDlgItemTextA(w16_hwnd_arg(host, regs, 8),
                                                              w16_arg16(host, regs, 6), out, size)
                                 : 0U);
    w16_take_back(host, &given);

    return CpuGoOn;
}

/* SetDlgItemInt(hDlg, nIDDlgItem, uValue, bSigned): a word, signed when it says so. */
cpu_next_t u16_SetDlgItemInt(W16Host *host, GuestRegs *regs)
{
    bool is_signed = w16_arg16(host, regs, 0) != 0;
    uint32_t value = w16_arg16(host, regs, 2);

    (void) SetDlgItemInt(w16_hwnd_arg(host, regs, 6), w16_arg16(host, regs, 4),
                         is_signed ? (UINT) (int32_t) (int16_t) value : value, is_signed);

    return CpuGoOn;
}

/*
 * GetDlgItemInt(hDlg, nIDDlgItem, lpTranslated, bSigned): a word; a number
 * past one is not translated and answers 0 (PROVISIONAL: Windows 3.1's
 * rule, unmeasured on Windows 95).
 */
cpu_next_t u16_GetDlgItemInt(W16Host *host, GuestRegs *regs)
{
    bool is_signed = w16_arg16(host, regs, 0) != 0;
    uint32_t far = w16_arg32(host, regs, 2);
    BOOL translated = FALSE;
    UINT value = GetDlgItemInt(w16_hwnd_arg(host, regs, 8), w16_arg16(host, regs, 6), &translated,
                               is_signed);
    int32_t number = (int32_t) value;

    if (translated && (is_signed ? number < -32768 || number > 32767 : value > 0xFFFFU)) {
        translated = FALSE;
        value = 0;
    }
    if (far != 0) {
        uint8_t flag[2] = {translated ? 1U : 0U, 0};

        (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, flag,
                         sizeof(flag));
    }
    w16_set_ax(regs, translated ? (uint16_t) value : 0U);

    return CpuGoOn;
}

/* CheckDlgButton(hDlg, nIDButton, uCheck). */
cpu_next_t u16_CheckDlgButton(W16Host *host, GuestRegs *regs)
{
    (void) CheckDlgButton(w16_hwnd_arg(host, regs, 4), w16_arg16(host, regs, 2),
                          w16_arg16(host, regs, 0));

    return CpuGoOn;
}

/* IsDlgButtonChecked(hDlg, nIDButton). */
cpu_next_t u16_IsDlgButtonChecked(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(
        regs, (uint16_t) IsDlgButtonChecked(w16_hwnd_arg(host, regs, 2), w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* CheckRadioButton(hDlg, nIDFirstButton, nIDLastButton, nIDCheckButton). */
cpu_next_t u16_CheckRadioButton(W16Host *host, GuestRegs *regs)
{
    (void) CheckRadioButton(w16_hwnd_arg(host, regs, 6), w16_arg16(host, regs, 4),
                            w16_arg16(host, regs, 2), w16_arg16(host, regs, 0));

    return CpuGoOn;
}

/* GetDialogBaseUnits(): the system font's, width in AX and height in DX. */
cpu_next_t u16_GetDialogBaseUnits(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_dx_ax(regs, (uint32_t) GetDialogBaseUnits());

    return CpuGoOn;
}

/* MapDialogRect(hDlg, lpRect): a RECT16 of dialog units in pixels. */
cpu_next_t u16_MapDialogRect(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    RECT rect;

    if (w16_read_rect(host, far, &rect) && MapDialogRect(w16_hwnd_arg(host, regs, 4), &rect)) {
        w16_write_rect(host, far, &rect);
    }

    return CpuGoOn;
}

/* GetNextDlgTabItem and GetNextDlgGroupItem (hDlg, hCtl, bPrevious). */
static cpu_next_t next_item(W16Host *host, GuestRegs *regs, bool group)
{
    HWND dialog = w16_hwnd_arg(host, regs, 4);
    HWND control = w16_hwnd_arg(host, regs, 2);
    BOOL previous = w16_arg16(host, regs, 0);
    HWND next = group ? GetNextDlgGroupItem(dialog, control, previous)
                      : GetNextDlgTabItem(dialog, control, previous);

    w16_set_ax(regs, w16_window16(host, (uint32_t) (uintptr_t) next));

    return CpuGoOn;
}

cpu_next_t u16_GetNextDlgTabItem(W16Host *host, GuestRegs *regs)
{
    return next_item(host, regs, false);
}

cpu_next_t u16_GetNextDlgGroupItem(W16Host *host, GuestRegs *regs)
{
    return next_item(host, regs, true);
}

/* DlgDirList(hDlg, lpszPath, nIDListBox, nIDStaticPath, uFileType): the files in the list and the
 * directory in the static; of the path, in place, the name's pattern is left. */
cpu_next_t u16_DlgDirList(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 6);
    uint16_t selector = (uint16_t) (far >> 16);
    uint32_t length = 0;
    char *path = cpu_string_at(host->vm, selector, far & DOS_OFFSET_MASK, &length) != NULL
                     ? cpu_host_at(host->vm, selector, far & DOS_OFFSET_MASK, length + 1U, true)
                     : NULL;

    w16_set_ax(regs, path != NULL && DlgDirListA(w16_hwnd_arg(host, regs, 10), path,
                                                 w16_arg16(host, regs, 4), w16_arg16(host, regs, 2),
                                                 w16_arg16(host, regs, 0)) != 0
                         ? 1U
                         : 0U);

    return CpuGoOn;
}
