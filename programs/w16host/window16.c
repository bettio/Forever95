/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's classes and windows (ADR-283), in W16HOST's own Win32 calls. A
 * class is registered under W16HOST's instance, its 16-bit procedure given
 * to USER32 as a thunk; a window is made with the instance and procedure's
 * thunks, its handles cut for 16-bit code and widened from it; a class's
 * menu name is kept here, since USER32 finds menus in PE resources only, and
 * its menu is loaded for each top-level window made with none. CW_USEDEFAULT
 * is Win16's 8000h. A window's 16-bit instance is the task's (PROVISIONAL:
 * a library's windows answer it too). Win16's GetWindowWord indexes are
 * Win32's: GWW_HINSTANCE -6, GWW_HWNDPARENT -8, GWW_ID -12.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define CW_USEDEFAULT16 0x8000U
#define GWW_HINSTANCE (-6)

static uint32_t get16(const uint8_t *at)
{
    return (uint32_t) at[0] | (uint32_t) at[1] << 8;
}

static uint32_t get32(const uint8_t *at)
{
    return get16(at) | get16(at + 2) << 16;
}

static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static void put32(uint8_t *at, uint32_t value)
{
    put16(at, value);
    put16(at + 2, value >> 16);
}

static HWND window_of(W16Host *host, uint16_t low)
{
    return (HWND) (uintptr_t) w16_window32(host, low);
}

/* A name or an atom (MAKEINTATOM: no selector); NULL for a far NULL or a bad pointer. */
static const char *name_at(W16Host *host, uint32_t far)
{
    uint32_t length = 0;

    if (far == 0) {
        return NULL;
    }
    if ((far >> 16) == 0) {
        return (const char *) (uintptr_t) (far & DOS_OFFSET_MASK);
    }

    return cpu_string_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &length);
}

static int coordinate(uint16_t value)
{
    return value == CW_USEDEFAULT16 ? CW_USEDEFAULT : (int16_t) value;
}

static bool own_window(HWND hwnd)
{
    DWORD process = 0;

    (void) GetWindowThreadProcessId(hwnd, &process);

    return process == GetCurrentProcessId();
}

/* Keeps a class's menu name, and its own name to find it by. */
static void remember_menu(W16Host *host, uint16_t atom, uint16_t instance, uint32_t menu,
                          uint32_t class_far, const char *name)
{
    for (uint32_t index = 0; menu != 0 && index < W16_CLASS_MENUS; index++) {
        W16ClassMenu *kept = &host->class_menus[index];

        if (kept->atom == 0) {
            uint32_t at = 0;

            kept->atom = atom;
            kept->instance = instance;
            kept->menu = menu;
            for (; (class_far >> 16) != 0 && name[at] != '\0' && at + 1U < W16_CLASS_NAME_SIZE;
                 at++) {
                kept->name[at] = name[at];
            }
            kept->name[at] = '\0';
            return;
        }
    }
}

/* The class a class name or atom names, if it has a menu. */
static W16ClassMenu *class_menu(W16Host *host, uint32_t class_far)
{
    const char *name = name_at(host, class_far);

    for (uint32_t index = 0; name != NULL && index < W16_CLASS_MENUS; index++) {
        W16ClassMenu *kept = &host->class_menus[index];

        if (kept->atom != 0 &&
            ((class_far >> 16) == 0 ? kept->atom == (class_far & DOS_OFFSET_MASK)
                                    : kept->name[0] != '\0' && lstrcmpiA(kept->name, name) == 0)) {
            return kept;
        }
    }

    return NULL;
}

/* RegisterClass(lpWndClass): WNDCLASS16, its procedure made a thunk; the class's atom. */
cpu_next_t u16_RegisterClass(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t wc16[26];
    WNDCLASSA wc;

    w16_set_ax(regs, 0);
    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, wc16, sizeof(wc16))) {
        return CpuGoOn;
    }
    wc.style = get16(wc16 + 0);
    wc.lpfnWndProc = (WNDPROC) (uintptr_t) w16_proc32(host, get32(wc16 + 2), W16ProcWindow);
    wc.cbClsExtra = (int16_t) get16(wc16 + 6);
    wc.cbWndExtra = (int16_t) get16(wc16 + 8);
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hIcon = (HICON) (uintptr_t) w16_object32(host, W16HandleIcon, (uint16_t) get16(wc16 + 12));
    wc.hCursor =
        (HCURSOR) (uintptr_t) w16_object32(host, W16HandleIcon, (uint16_t) get16(wc16 + 14));
    wc.hbrBackground = (HBRUSH) (uintptr_t) get16(wc16 + 16);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = name_at(host, get32(wc16 + 22));
    if (wc.lpszClassName != NULL && wc.lpfnWndProc != NULL) {
        uint16_t atom = (uint16_t) RegisterClassA(&wc);

        if (atom != 0) {
            remember_menu(host, atom, (uint16_t) get16(wc16 + 10), get32(wc16 + 18),
                          get32(wc16 + 22), wc.lpszClassName);
        }
        w16_set_ax(regs, atom);
    }

    return CpuGoOn;
}

/*
 * GetClassInfo(hInstance, lpClassName, lpWndClass): the class as WNDCLASS16,
 * a system class's for an instance of 0, its procedure as 16-bit code calls
 * it, its menu name as it was given.
 */
cpu_next_t u16_GetClassInfo(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t class_far = w16_arg32(host, regs, 4);
    uint16_t instance = w16_arg16(host, regs, 8);
    const char *name = name_at(host, class_far);
    uint8_t wc16[26];
    WNDCLASSA wc;

    w16_set_ax(regs, 0);
    if (name == NULL || !GetClassInfoA(instance != 0 ? GetModuleHandleA(NULL) : NULL, name, &wc)) {
        return CpuGoOn;
    }
    put16(wc16 + 0, wc.style);
    put32(wc16 + 2, w16_proc16(host, (uint32_t) (uintptr_t) wc.lpfnWndProc));
    put16(wc16 + 6, (uint32_t) wc.cbClsExtra);
    put16(wc16 + 8, (uint32_t) wc.cbWndExtra);
    put16(wc16 + 10, instance);
    put16(wc16 + 12, w16_object16(host, W16HandleIcon, (uint32_t) (uintptr_t) wc.hIcon));
    put16(wc16 + 14, w16_object16(host, W16HandleIcon, (uint32_t) (uintptr_t) wc.hCursor));
    put16(wc16 + 16, (uint32_t) (uintptr_t) wc.hbrBackground);
    const W16ClassMenu *kept = class_menu(host, class_far);

    put32(wc16 + 18, kept != NULL ? kept->menu : 0U);
    put32(wc16 + 22, class_far);
    if (cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, wc16, sizeof(wc16))) {
        w16_set_ax(regs, 1);
    }

    return CpuGoOn;
}

/* GetClassName(hWnd, lpClassName, nMaxCount): the class's name and its length. */
cpu_next_t u16_GetClassName(W16Host *host, GuestRegs *regs)
{
    int16_t size = (int16_t) w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    char *out = size > 0 ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                       (uint32_t) size, true)
                         : NULL;

    w16_set_ax(regs, out != NULL ? (uint16_t) GetClassNameA(
                                       window_of(host, w16_arg16(host, regs, 6)), out, size)
                                 : 0U);

    return CpuGoOn;
}

/*
 * CreateWindow's arguments, @p at bytes up the stack from lpParam: its
 * window made, 16-bit code's handle for it, or 0. A child's menu is its id.
 */
static cpu_next_t create_window(W16Host *host, GuestRegs *regs, uint32_t ex_style)
{
    uint32_t param = w16_arg32(host, regs, 0);
    uint16_t instance = w16_arg16(host, regs, 4);
    uint16_t menu = w16_arg16(host, regs, 6);
    uint16_t parent = w16_arg16(host, regs, 8);
    uint32_t style = w16_arg32(host, regs, 18);
    const char *window_name = name_at(host, w16_arg32(host, regs, 22));
    const char *class_name = name_at(host, w16_arg32(host, regs, 26));
    uint16_t outer = host->creating_instance;
    HMENU hmenu = (style & WS_CHILD) != 0
                      ? (HMENU) (uintptr_t) menu
                      : (HMENU) (uintptr_t) w16_object32(host, W16HandleMenu, menu);
    const W16ClassMenu *kept =
        (style & WS_CHILD) == 0 && menu == 0 ? class_menu(host, w16_arg32(host, regs, 26)) : NULL;
    uint8_t client[W16_CLIENT_CREATE_BYTES];
    HWND hwnd;

    if (kept != NULL) {
        hmenu = w16_load_menu(host, kept->instance, kept->menu);
    }

    /* An MDI client reads its own structure there; any other class's is for 16-bit code alone. */
    if (((uintptr_t) class_name >> 16) != 0 && lstrcmpiA(class_name, "MDICLIENT") == 0 &&
        w16_client_to32(host, param, client)) {
        param = (uint32_t) (uintptr_t) client;
    }
    host->creating_instance = instance != 0 ? instance : host->task.hinstance;
    hwnd = CreateWindowExA(
        ex_style, class_name, window_name, style, coordinate(w16_arg16(host, regs, 16)),
        coordinate(w16_arg16(host, regs, 14)), coordinate(w16_arg16(host, regs, 12)),
        coordinate(w16_arg16(host, regs, 10)), window_of(host, parent), hmenu,
        GetModuleHandleA(NULL), (void *) (uintptr_t) param);
    host->creating_instance = outer;
    w16_set_ax(regs, w16_window16(host, (uint32_t) (uintptr_t) hwnd));

    return CpuGoOn;
}

/* CreateWindow(lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight, hWndParent, hMenu,
 * hInstance, lpParam). */
cpu_next_t u16_CreateWindow(W16Host *host, GuestRegs *regs)
{
    return create_window(host, regs, 0);
}

/* CreateWindowEx(dwExStyle, ...CreateWindow's). */
cpu_next_t u16_CreateWindowEx(W16Host *host, GuestRegs *regs)
{
    return create_window(host, regs, w16_arg32(host, regs, 30));
}

cpu_next_t u16_DestroyWindow(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, DestroyWindow(window_of(host, w16_arg16(host, regs, 0))) ? 1U : 0U);
    w16_edit_sweep(host);

    return CpuGoOn;
}

cpu_next_t u16_ShowWindow(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, ShowWindow(window_of(host, w16_arg16(host, regs, 2)),
                                (int16_t) w16_arg16(host, regs, 0))
                         ? 1U
                         : 0U);

    return CpuGoOn;
}

cpu_next_t u16_UpdateWindow(W16Host *host, GuestRegs *regs)
{
    (void) UpdateWindow(window_of(host, w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t u16_IsWindow(W16Host *host, GuestRegs *regs)
{
    uint16_t low = w16_arg16(host, regs, 0);

    w16_set_ax(regs, low != 0 && IsWindow(window_of(host, low)) ? 1U : 0U);

    return CpuGoOn;
}

/* DefWindowProc(hWnd, msg, wParam, lParam): DefWindowProcA's answer to the message converted. */
cpu_next_t u16_DefWindowProc(W16Host *host, GuestRegs *regs)
{
    const W16Message message16 = {w16_arg16(host, regs, 8), w16_arg16(host, regs, 6),
                                  w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)};
    W16Converted converted;

    if (w16_message_to32(host, &message16, &converted) != W16MessageConverted) {
        return w16_unconvertible(host, message16.message);
    }

    const W16Message *m = &converted.message;

    w16_set_dx_ax(regs,
                  w16_answer_to16(host, &message16,
                                  (uint32_t) DefWindowProcA((HWND) (uintptr_t) m->hwnd, m->message,
                                                            m->wparam, (LPARAM) m->lparam),
                                  &converted));
    w16_ask_icon((HWND) (uintptr_t) m->hwnd, m->message);

    return CpuGoOn;
}

/*
 * A program paints a standard control into a DC of its choice: the control's
 * own procedure called with WM_PAINT and that DC, as Visual Basic paints its
 * frames. STAND-IN: USER32's controls but the edit box draw on the screen
 * alone, and only what is owed there. So where the DC is the window's, all of
 * the window is owed once more, and the control draws it there itself.
 */
static uint32_t dc_to_paint(uint32_t hwnd, uint32_t message, uint32_t hdc)
{
    HWND window = (HWND) (uintptr_t) hwnd;

    if (message != WM_PAINT || hdc == 0 || WindowFromDC((HDC) (uintptr_t) hdc) != window) {
        return hdc;
    }
    (void) InvalidateRect(window, NULL, FALSE);

    return 0;
}

/*
 * CallWindowProc(lpPrevWndFunc, hWnd, msg, wParam, lParam): a THUNK entry's
 * 32-bit procedure through the conversion; a 16-bit procedure called as it
 * is, on the caller's stack, with its DGROUP in AX and DS.
 */
cpu_next_t u16_CallWindowProc(W16Host *host, GuestRegs *regs)
{
    uint32_t proc = w16_arg32(host, regs, 10);
    uint32_t lparam = w16_arg32(host, regs, 0);
    const uint16_t words[5] = {w16_arg16(host, regs, 8), w16_arg16(host, regs, 6),
                               w16_arg16(host, regs, 4), (uint16_t) (lparam >> 16),
                               (uint16_t) lparam};
    uint32_t proc32 = w16_proc32(host, proc, W16ProcWindow);

    if ((proc >> 16) == host->thunk_entries.selector) {
        const W16Message message16 = {words[0], words[1], words[2], lparam};
        W16Converted converted;

        if (w16_message_for(host, proc32, &message16, &converted) != W16MessageConverted) {
            return w16_unconvertible(host, message16.message);
        }

        const W16Message *m = &converted.message;

        w16_set_dx_ax(
            regs, w16_answer_to16(host, &message16,
                                  host->os->call_proc(host->os_context, proc32, m->hwnd, m->message,
                                                      dc_to_paint(m->hwnd, m->message, m->wparam),
                                                      m->lparam),
                                  &converted));
        return CpuGoOn;
    }

    GuestRegs call = *regs;
    uint16_t dgroup = (uint16_t) (host->task.hinstance + 1U);

    call.eax = dgroup;
    call.ds = dgroup;
    call.es = 0;
    w16_set_dx_ax(regs, 0);
    if (proc != 0 && w16_call_far(host, &call, (uint16_t) (proc >> 16), (uint16_t) proc, words,
                                  5) == CpuRunReturned) {
        w16_set_dx_ax(regs, (call.eax & DOS_OFFSET_MASK) | (call.edx & DOS_OFFSET_MASK) << 16);
    }

    return CpuGoOn;
}

/* GetWindowLong(hWnd, nIndex): GWL_WNDPROC as 16-bit code calls it; any other as it is. */
/* Whether a window is a dialog, whose DWL_DLGPROC is a procedure: elsewhere index 4 is data. */
static bool is_dialog(HWND hwnd)
{
    char name[8];

    return GetClassNameA(hwnd, name, sizeof(name)) != 0 && lstrcmpiA(name, "#32770") == 0;
}

cpu_next_t u16_GetWindowLong(W16Host *host, GuestRegs *regs)
{
    int16_t index = (int16_t) w16_arg16(host, regs, 0);
    HWND hwnd = window_of(host, w16_arg16(host, regs, 2));
    uint32_t value = (uint32_t) GetWindowLongA(hwnd, index);

    w16_set_dx_ax(regs, index == GWL_WNDPROC || (index == DWL_DLGPROC && is_dialog(hwnd))
                            ? w16_proc16(host, value)
                            : value);

    return CpuGoOn;
}

/* SetWindowLong(hWnd, nIndex, dwNewLong): GWL_WNDPROC's, or a dialog's DWL_DLGPROC's, procedure a
 * thunk. */
cpu_next_t u16_SetWindowLong(W16Host *host, GuestRegs *regs)
{
    uint32_t value = w16_arg32(host, regs, 0);
    int16_t index = (int16_t) w16_arg16(host, regs, 4);
    HWND hwnd = window_of(host, w16_arg16(host, regs, 6));

    if (index == GWL_WNDPROC || (index == DWL_DLGPROC && is_dialog(hwnd))) {
        w16_proc_t kind = index == GWL_WNDPROC ? W16ProcWindow : W16ProcDialog;

        w16_set_dx_ax(regs,
                      w16_proc16(host, (uint32_t) SetWindowLongA(
                                           hwnd, index, (LONG) w16_proc32(host, value, kind))));
    } else {
        w16_set_dx_ax(regs, (uint32_t) SetWindowLongA(hwnd, index, (LONG) value));
    }

    return CpuGoOn;
}

/* GetWindowWord(hWnd, nIndex): its instance, parent or id, or a word of its extra bytes. */
cpu_next_t u16_GetWindowWord(W16Host *host, GuestRegs *regs)
{
    int16_t index = (int16_t) w16_arg16(host, regs, 0);
    HWND hwnd = window_of(host, w16_arg16(host, regs, 2));
    uint32_t value;

    switch (index) {
    case GWW_HINSTANCE:
        value = own_window(hwnd) ? host->task.hinstance : 0U;
        break;
    case GWL_HWNDPARENT:
        value = w16_window16(host, (uint32_t) GetWindowLongA(hwnd, GWL_HWNDPARENT));
        break;
    case GWL_ID:
        value = (uint32_t) GetWindowLongA(hwnd, GWL_ID);
        break;
    default:
        value = index >= 0 ? GetWindowWord(hwnd, index) : 0U;
        break;
    }
    w16_set_ax(regs, (uint16_t) value);

    return CpuGoOn;
}

/* SetWindowWord(hWnd, nIndex, wNewWord): its id, or a word of its extra bytes; the old one. */
cpu_next_t u16_SetWindowWord(W16Host *host, GuestRegs *regs)
{
    uint16_t value = w16_arg16(host, regs, 0);
    int16_t index = (int16_t) w16_arg16(host, regs, 2);
    HWND hwnd = window_of(host, w16_arg16(host, regs, 4));
    uint32_t old = 0;

    if (index == GWL_ID) {
        old = (uint32_t) SetWindowLongA(hwnd, GWL_ID, value);
    } else if (index >= 0) {
        old = SetWindowWord(hwnd, index, value);
    }
    w16_set_ax(regs, (uint16_t) old);

    return CpuGoOn;
}

/* A class's module, menu name and handles as 16-bit code knows them; a word or more of its extra
 * bytes as it is. */
static uint32_t class_value(W16Host *host, HWND hwnd, int16_t index)
{
    uint32_t value = GetClassLongA(hwnd, index);

    switch (index) {
    case GCL_HMODULE:
        return own_window(hwnd) ? host->module : 0U;
    case GCL_HCURSOR:
    case GCL_HICON:
        return w16_object16(host, W16HandleIcon, value);
    case GCL_WNDPROC:
        return w16_proc16(host, value);
    case GCL_MENUNAME: {
        const W16ClassMenu *menu = class_menu(host, (uint16_t) GetClassLongA(hwnd, GCW_ATOM));

        return menu != NULL ? menu->menu : 0U;
    }
    default:
        return value;
    }
}

/*
 * GetClassWord(hWnd, nIndex). USER32 reads a class's extra bytes by longs: a
 * word is read as the end of the long that ends with it.
 */
cpu_next_t u16_GetClassWord(W16Host *host, GuestRegs *regs)
{
    int16_t index = (int16_t) w16_arg16(host, regs, 0);
    HWND hwnd = window_of(host, w16_arg16(host, regs, 2));

    w16_set_ax(regs, (uint16_t) (index >= 2 ? GetClassLongA(hwnd, index - 2) >> 16
                                            : class_value(host, hwnd, index)));

    return CpuGoOn;
}

cpu_next_t u16_GetClassLong(W16Host *host, GuestRegs *regs)
{
    int16_t index = (int16_t) w16_arg16(host, regs, 0);

    w16_set_dx_ax(regs, class_value(host, window_of(host, w16_arg16(host, regs, 2)), index));

    return CpuGoOn;
}

/* A class's menu name changed; what it was. */
static uint32_t change_menu(W16Host *host, HWND hwnd, uint32_t menu)
{
    uint16_t atom = (uint16_t) GetClassLongA(hwnd, GCW_ATOM);
    W16ClassMenu *kept = class_menu(host, atom);
    uint32_t old = kept != NULL ? kept->menu : 0;
    char name[W16_CLASS_NAME_SIZE];

    if (kept != NULL) {
        kept->menu = menu;
    } else if (GetClassNameA(hwnd, name, sizeof(name)) != 0) {
        remember_menu(host, atom, host->task.hinstance, menu, atom, name);
    }

    return old;
}

/*
 * SetClassLong(hWnd, nIndex, dwNewLong): the class's procedure or menu name,
 * or four of its own bytes; what was there. The class is the window's own
 * program's: USER32 changes none of the system's.
 */
cpu_next_t u16_SetClassLong(W16Host *host, GuestRegs *regs)
{
    uint32_t value = w16_arg32(host, regs, 0);
    int16_t index = (int16_t) w16_arg16(host, regs, 4);
    HWND hwnd = window_of(host, w16_arg16(host, regs, 6));
    uint32_t old = 0;

    if (index == GCL_WNDPROC) {
        uint32_t proc32 = own_window(hwnd) ? w16_proc32(host, value, W16ProcWindow) : 0;

        if (proc32 != 0) {
            old = w16_proc16(host, SetClassLongA(hwnd, GCL_WNDPROC, (LONG) proc32));
        }
    } else if (index == GCL_MENUNAME && own_window(hwnd)) {
        old = change_menu(host, hwnd, value);
    } else if (index >= 0) {
        old = SetClassLongA(hwnd, index, (LONG) value);
    }
    w16_set_dx_ax(regs, old);

    return CpuGoOn;
}

/*
 * GetWindowTask(hWnd): the task whose window it is. Another process's has no
 * task database here: its process's number stands for it, as TOOLHELP lists
 * it (PROVISIONAL).
 */
cpu_next_t u16_GetWindowTask(W16Host *host, GuestRegs *regs)
{
    HWND hwnd = window_of(host, w16_arg16(host, regs, 0));
    DWORD process = 0;

    (void) GetWindowThreadProcessId(hwnd, &process);
    w16_set_ax(regs, own_window(hwnd) ? host->task.htask : (uint16_t) process);

    return CpuGoOn;
}

static BOOL WINAPI each_child(HWND hwnd, LPARAM data)
{
    const W16Callback *callback = (const W16Callback *) data;
    const uint16_t words[3] = {w16_window16(callback->host, (uint32_t) (uintptr_t) hwnd),
                               (uint16_t) (callback->data >> 16), (uint16_t) callback->data};

    return (w16_call_back(callback, words, 3) & 0xFFFFU) != 0;
}

/* What EnumTaskWindows calls, and whether that ended it. */
typedef struct
{
    W16Callback callback;
    bool ended;
} TaskWindows;

static BOOL WINAPI each_of_task(HWND hwnd, LPARAM data)
{
    TaskWindows *windows = (TaskWindows *) data;

    windows->ended = !each_child(hwnd, (LPARAM) &windows->callback);

    return !windows->ended;
}

/* EnumTaskWindows(hTask, lpEnumFunc, lParam): the task's windows that have no parent, if any; 0
 * when the function ended it, or for a task that is none. */
cpu_next_t u16_EnumTaskWindows(W16Host *host, GuestRegs *regs)
{
    TaskWindows windows = {
        w16_callback(host, regs, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0)), false};
    DWORD thread = w16_thread_of(host, w16_arg16(host, regs, 8));

    if (windows.callback.proc != 0 && thread != 0) {
        (void) EnumThreadWindows(thread, each_of_task, (LPARAM) &windows);
        w16_set_ax(regs, windows.ended ? 0U : 1U);
    } else {
        w16_set_ax(regs, 0);
    }

    return CpuGoOn;
}

/* EnumChildWindows(hWndParent, lpEnumFunc, lParam). */
cpu_next_t u16_EnumChildWindows(W16Host *host, GuestRegs *regs)
{
    W16Callback callback =
        w16_callback(host, regs, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0));

    w16_set_ax(regs,
               callback.proc != 0 && EnumChildWindows(window_of(host, w16_arg16(host, regs, 8)),
                                                      each_child, (LPARAM) &callback)
                   ? 1U
                   : 0U);

    return CpuGoOn;
}

cpu_next_t u16_GetSysColor(W16Host *host, GuestRegs *regs)
{
    w16_set_dx_ax(regs, GetSysColor((int16_t) w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* A call that answers a window, for 16-bit code: its low word. */
static cpu_next_t answer_window(W16Host *host, GuestRegs *regs, HWND hwnd)
{
    w16_set_ax(regs, w16_window16(host, (uint32_t) (uintptr_t) hwnd));

    return CpuGoOn;
}

static cpu_next_t answer_bool(GuestRegs *regs, BOOL value)
{
    w16_set_ax(regs, value ? 1U : 0U);

    return CpuGoOn;
}

/* FindWindow(lpClassName, lpWindowName): every process's top-level windows looked through. */
cpu_next_t u16_FindWindow(W16Host *host, GuestRegs *regs)
{
    return answer_window(host, regs,
                         FindWindowA(name_at(host, w16_arg32(host, regs, 4)),
                                     name_at(host, w16_arg32(host, regs, 0))));
}

cpu_next_t u16_GetWindow(W16Host *host, GuestRegs *regs)
{
    return answer_window(
        host, regs, GetWindow(window_of(host, w16_arg16(host, regs, 2)), w16_arg16(host, regs, 0)));
}

cpu_next_t u16_GetParent(W16Host *host, GuestRegs *regs)
{
    return answer_window(host, regs, GetParent(window_of(host, w16_arg16(host, regs, 0))));
}

cpu_next_t u16_SetParent(W16Host *host, GuestRegs *regs)
{
    return answer_window(host, regs,
                         SetParent(window_of(host, w16_arg16(host, regs, 2)),
                                   window_of(host, w16_arg16(host, regs, 0))));
}

/* GetWindowText(hWnd, lpString, nMaxCount): its text and length. */
cpu_next_t u16_GetWindowText(W16Host *host, GuestRegs *regs)
{
    int16_t size = (int16_t) w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    char *out = size > 0 ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                       (uint32_t) size, true)
                         : NULL;

    w16_set_ax(regs, out != NULL ? (uint16_t) GetWindowTextA(
                                       window_of(host, w16_arg16(host, regs, 6)), out, size)
                                 : 0U);

    return CpuGoOn;
}

/* SetWindowText(hWnd, lpString). */
cpu_next_t u16_SetWindowText(W16Host *host, GuestRegs *regs)
{
    (void) SetWindowTextA(window_of(host, w16_arg16(host, regs, 4)),
                          name_at(host, w16_arg32(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t u16_GetWindowTextLength(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetWindowTextLengthA(window_of(host, w16_arg16(host, regs, 0))));

    return CpuGoOn;
}

cpu_next_t u16_IsWindowVisible(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, IsWindowVisible(window_of(host, w16_arg16(host, regs, 0))));
}

cpu_next_t u16_IsWindowEnabled(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, IsWindowEnabled(window_of(host, w16_arg16(host, regs, 0))));
}

cpu_next_t u16_EnableWindow(W16Host *host, GuestRegs *regs)
{
    return answer_bool(
        regs, EnableWindow(window_of(host, w16_arg16(host, regs, 2)), w16_arg16(host, regs, 0)));
}

cpu_next_t u16_IsIconic(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, IsIconic(window_of(host, w16_arg16(host, regs, 0))));
}

cpu_next_t u16_IsZoomed(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, IsZoomed(window_of(host, w16_arg16(host, regs, 0))));
}

cpu_next_t u16_IsChild(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, IsChild(window_of(host, w16_arg16(host, regs, 2)),
                                     window_of(host, w16_arg16(host, regs, 0))));
}

cpu_next_t u16_BringWindowToTop(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, BringWindowToTop(window_of(host, w16_arg16(host, regs, 0))));
}

cpu_next_t u16_SetFocus(W16Host *host, GuestRegs *regs)
{
    return answer_window(host, regs, SetFocus(window_of(host, w16_arg16(host, regs, 0))));
}

cpu_next_t u16_GetFocus(W16Host *host, GuestRegs *regs)
{
    return answer_window(host, regs, GetFocus());
}

cpu_next_t u16_GetActiveWindow(W16Host *host, GuestRegs *regs)
{
    return answer_window(host, regs, GetActiveWindow());
}

cpu_next_t u16_SetActiveWindow(W16Host *host, GuestRegs *regs)
{
    return answer_window(host, regs, SetActiveWindow(window_of(host, w16_arg16(host, regs, 0))));
}

cpu_next_t u16_GetDesktopWindow(W16Host *host, GuestRegs *regs)
{
    return answer_window(host, regs, GetDesktopWindow());
}

cpu_next_t u16_GetCapture(W16Host *host, GuestRegs *regs)
{
    return answer_window(host, regs, GetCapture());
}

cpu_next_t u16_SetCapture(W16Host *host, GuestRegs *regs)
{
    return answer_window(host, regs, SetCapture(window_of(host, w16_arg16(host, regs, 0))));
}

cpu_next_t u16_ReleaseCapture(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer_bool(regs, ReleaseCapture());
}

cpu_next_t u16_GetTopWindow(W16Host *host, GuestRegs *regs)
{
    return answer_window(host, regs, GetTopWindow(window_of(host, w16_arg16(host, regs, 0))));
}

cpu_next_t u16_GetDlgCtrlID(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetDlgCtrlID(window_of(host, w16_arg16(host, regs, 0))));

    return CpuGoOn;
}

/* GetKeyState(nVirtKey): a signed word, its high bit down and its low bit toggled. */
cpu_next_t u16_GetKeyState(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetKeyState((int16_t) w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

#define SYSCALL_SYSTEM_MODAL 0xF040UL
#define SYSTEM_MODAL_ASK 0xFFFFFFFFUL

/* USER32's system-modal window, made or asked (ADR-294): the one before. */
static uint32_t system_modal(uint32_t hwnd)
{
    unsigned long id = SYSCALL_SYSTEM_MODAL;
    unsigned long argument = hwnd;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(argument) : : "edx", "memory");

    return id;
}

/* SetSysModalWindow(hWnd): the system-modal window before, as 16-bit code holds windows. */
cpu_next_t u16_SetSysModalWindow(W16Host *host, GuestRegs *regs)
{
    uint16_t window = w16_arg16(host, regs, 0);

    w16_set_ax(regs, w16_window16(host, system_modal(window != 0 ? w16_window32(host, window) : 0)));

    return CpuGoOn;
}

cpu_next_t u16_GetSysModalWindow(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_window16(host, system_modal(SYSTEM_MODAL_ASK)));

    return CpuGoOn;
}

/* ShowCursor(bShow): the display count after it, as USER32 keeps it. */
cpu_next_t u16_ShowCursor(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) ShowCursor(w16_arg16(host, regs, 0) != 0));

    return CpuGoOn;
}

/* FlashWindow(hWnd, bInvert): whether the caption was active before. */
cpu_next_t u16_FlashWindow(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               FlashWindow(window_of(host, w16_arg16(host, regs, 2)), w16_arg16(host, regs, 0) != 0)
                   ? 1U
                   : 0U);

    return CpuGoOn;
}

#define SPI16_GETNONCLIENTMETRICS 41U
#define NONCLIENTMETRICS_BYTES 340U
#define RECT16_BYTES 8U
#define SPI16_NAME "USER!SPI_"

/*
 * SystemParametersInfo(uAction, uiParam, lpvParam, fWinIni), for the actions
 * Windows 95's own programs ask: SPI_GETWORKAREA into a 16-bit RECT, and
 * SPI_GETNONCLIENTMETRICS in USER32's own layout (LONGs and LOGFONTAs, 340
 * bytes), which FreeCell reads its menu font from. Any other action ends the
 * task naming itself, USER!SPI_ and its number, as an unbuilt entry does,
 * PROVISIONAL until a program asks it (B8 measures what Windows 95 answers).
 */
cpu_next_t u16_SystemParametersInfo(W16Host *host, GuestRegs *regs)
{
    static const char digits[] = "0123456789ABCDEF";
    uint16_t action = w16_arg16(host, regs, 8);
    uint32_t far = w16_arg32(host, regs, 2);
    char name[sizeof(SPI16_NAME) + 4];

    if (action == SPI_GETWORKAREA) {
        RECT area;
        uint8_t *out = cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                   RECT16_BYTES, true);
        bool done = out != NULL && SystemParametersInfoA(SPI_GETWORKAREA, 0, &area, 0);

        if (done) {
            const LONG sides[4] = {area.left, area.top, area.right, area.bottom};

            for (uint32_t side = 0; side < 4; side++) {
                out[side * 2U] = (uint8_t) sides[side];
                out[side * 2U + 1U] = (uint8_t) ((uint32_t) sides[side] >> 8);
            }
        }
        w16_set_ax(regs, done ? 1U : 0U);
        return CpuGoOn;
    }
    if (action == SPI16_GETNONCLIENTMETRICS) {
        void *out = cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                NONCLIENTMETRICS_BYTES, true);

        w16_set_ax(regs, out != NULL && SystemParametersInfoA(SPI16_GETNONCLIENTMETRICS,
                                                              w16_arg16(host, regs, 6), out, 0)
                             ? 1U
                             : 0U);
        return CpuGoOn;
    }
    for (uint32_t i = 0; i < sizeof(SPI16_NAME) - 1U; i++) {
        name[i] = SPI16_NAME[i];
    }
    for (uint32_t i = 0; i < 4; i++) {
        name[sizeof(SPI16_NAME) - 1U + i] = digits[(action >> (12U - 4U * i)) & 0xFU];
    }
    name[sizeof(name) - 1U] = '\0';
    host->os->stub(host->os_context, name);

    return w16_end(host, W16_EXIT_UNBUILT);
}

/* SetCursor(hCursor): the cursor before, as 16-bit code holds cursors. */
cpu_next_t u16_SetCursor(W16Host *host, GuestRegs *regs)
{
    HCURSOR old = SetCursor(
        (HCURSOR) (uintptr_t) w16_object32(host, W16HandleIcon, w16_arg16(host, regs, 0)));

    w16_set_ax(regs, w16_object16(host, W16HandleIcon, (uint32_t) (uintptr_t) old));

    return CpuGoOn;
}

cpu_next_t u16_MessageBeep(W16Host *host, GuestRegs *regs)
{
    (void) MessageBeep(w16_arg16(host, regs, 0));

    return CpuGoOn;
}
