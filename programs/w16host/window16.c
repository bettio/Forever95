/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's windows (ADR-283), in W16HOST's own Win32 calls. A window is made
 * from a class of the module it names (class16.c), its handles cut for 16-bit
 * code and widened from it; the class's menu is loaded for each top-level
 * window made with none. CW_USEDEFAULT is Win16's 8000h. Win16's
 * GetWindowWord indexes are Win32's: GWW_HINSTANCE -6, GWW_HWNDPARENT -8,
 * GWW_ID -12.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define CW_USEDEFAULT16 0x8000U
#define GWW_HINSTANCE (-6)

static HWND window_of(W16Host *host, uint16_t low)
{
    return (HWND) (uintptr_t) w16_window32(host, low);
}

const char *w16_name_at(W16Host *host, uint32_t far)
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

bool w16_is_own_window(HWND hwnd)
{
    DWORD process = 0;

    (void) GetWindowThreadProcessId(hwnd, &process);

    return process == GetCurrentProcessId();
}

/* The instance a window was made with: the module's usual one, or the name that was given. */
static uint16_t instance_of(W16Host *host, HWND hwnd)
{
    uint32_t instance = (uint32_t) GetWindowLongA(hwnd, GWL_HINSTANCE);

    if (!w16_is_own_window(hwnd)) {
        return 0;
    }

    return instance == 0 || instance > DOS_OFFSET_MASK ? host->task.hinstance : (uint16_t) instance;
}

void w16_window_made(W16Host *host, HWND hwnd, uint16_t instance)
{
    if (hwnd != NULL && instance_of(host, hwnd) != instance) {
        (void) SetWindowLongA(hwnd, GWL_HINSTANCE, instance);
    }
}

/*
 * CreateWindow's arguments, @p at bytes up the stack from lpParam: its
 * window made, 16-bit code's handle for it, or 0. A child's menu is its id.
 * With an instance that names no module there is no window, whatever the
 * class (run.w16_classmod).
 */
static cpu_next_t create_window(W16Host *host, GuestRegs *regs, uint32_t ex_style)
{
    uint32_t param = w16_arg32(host, regs, 0);
    uint16_t instance = w16_arg16(host, regs, 4);
    uint16_t menu = w16_arg16(host, regs, 6);
    uint16_t parent = w16_arg16(host, regs, 8);
    uint32_t style = w16_arg32(host, regs, 18);
    uint32_t window_far = w16_arg32(host, regs, 22);
    uint32_t class_far = w16_arg32(host, regs, 26);
    const char *window_name = w16_name_at(host, window_far);
    const char *class_name = w16_name_at(host, class_far);
    W16Given window_given;
    W16Given class_given;
    uint16_t outer = host->creating_instance;
    HMENU hmenu = (style & WS_CHILD) != 0
                      ? (HMENU) (uintptr_t) menu
                      : (HMENU) (uintptr_t) w16_object32(host, W16HandleMenu, menu);
    const W16Class *kept;
    uint8_t client[W16_CLIENT_CREATE_BYTES];
    uint32_t module = 0;
    HWND hwnd;

    w16_set_ax(regs, 0);
    if (!w16_module32(host, instance, &module)) {
        return CpuGoOn;
    }
    kept = (style & WS_CHILD) == 0 && menu == 0 ? w16_class_named(host, class_far, module) : NULL;
    if (kept != NULL && kept->menu != 0) {
        hmenu = w16_load_menu(host, kept->instance, kept->menu);
    }

    /* An MDI client reads its own structure there; any other class's is for 16-bit code alone. */
    if (((uintptr_t) class_name >> 16) != 0 && lstrcmpiA(class_name, "MDICLIENT") == 0 &&
        w16_client_to32(host, param, client)) {
        param = (uint32_t) (uintptr_t) client;
    }
    host->creating_instance = instance;
    w16_give(host, &window_given, (uint32_t) (uintptr_t) window_name, window_far);
    w16_give(host, &class_given, (uint32_t) (uintptr_t) class_name, class_far);
    hwnd = CreateWindowExA(
        ex_style, class_name, window_name, style, coordinate(w16_arg16(host, regs, 16)),
        coordinate(w16_arg16(host, regs, 14)), coordinate(w16_arg16(host, regs, 12)),
        coordinate(w16_arg16(host, regs, 10)), window_of(host, parent), hmenu,
        (HINSTANCE) (uintptr_t) module, (void *) (uintptr_t) param);
    w16_take_back(host, &class_given);
    w16_take_back(host, &window_given);
    host->creating_instance = outer;
    w16_window_made(host, hwnd, instance);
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

typedef LRESULT(WINAPI *DefaultCall)(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

/* (hWnd, msg, wParam, lParam): the answer of USER32's default procedure to the message converted.
 */
static cpu_next_t answer_by(W16Host *host, GuestRegs *regs, DefaultCall call)
{
    const W16Message message16 = {w16_arg16(host, regs, 8), w16_arg16(host, regs, 6),
                                  w16_arg16(host, regs, 4), w16_arg32(host, regs, 0)};
    W16Converted converted;

    if (w16_message_to32(host, &message16, &converted) != W16MessageConverted) {
        return w16_unconvertible(host, message16.message);
    }

    const W16Message *m = &converted.message;

    w16_set_dx_ax(regs, w16_answer_to16(host, &message16,
                                        (uint32_t) call((HWND) (uintptr_t) m->hwnd, m->message,
                                                        m->wparam, (LPARAM) m->lparam),
                                        &converted));
    w16_ask_icon((HWND) (uintptr_t) m->hwnd, m->message);

    return CpuGoOn;
}

cpu_next_t u16_DefWindowProc(W16Host *host, GuestRegs *regs)
{
    return answer_by(host, regs, DefWindowProcA);
}

/* What a dialog of a class of the program's own hands on: to its dialog procedure, then USER32's.
 */
cpu_next_t u16_DefDlgProc(W16Host *host, GuestRegs *regs)
{
    return answer_by(host, regs, DefDlgProcA);
}

/* Whether @p proc is that of a control of USER32's which does not look at WM_PAINT's DC. */
static bool paints_screen_alone(uint32_t proc)
{
    static const char *const names[] = {"LISTBOX", "COMBOBOX", "SCROLLBAR"};
    WNDCLASSA class;

    for (uint32_t index = 0; index < sizeof(names) / sizeof(names[0]); index++) {
        if (GetClassInfoA(NULL, names[index], &class) &&
            (uint32_t) (uintptr_t) class.lpfnWndProc == proc) {
            return true;
        }
    }

    return false;
}

/*
 * A program paints a standard control into a DC of its choice: the control's
 * own procedure called with WM_PAINT and that DC, as Visual Basic paints its
 * frames (run.w16_owndc). STAND-IN: USER32's list boxes, combo boxes and
 * scroll bars draw on the screen alone, and only what is owed there. So where
 * the DC is the window's, all of the window is owed once more, such a control
 * draws it there itself, and then the window owes what it owed.
 */
static uint32_t call_control(W16Host *host, uint32_t proc, const W16Message *m)
{
    HWND window = (HWND) (uintptr_t) m->hwnd;
    HGDIOBJ owed;
    bool owes;
    uint32_t answer;

    if (m->message != WM_PAINT || m->wparam == 0 ||
        WindowFromDC((HDC) (uintptr_t) m->wparam) != window || !paints_screen_alone(proc)) {
        return host->os->call_proc(host->os_context, proc, m->hwnd, m->message, m->wparam,
                                   m->lparam);
    }

    owed = CreateRectRgn(0, 0, 0, 0);
    owes = GetUpdateRgn(window, owed, FALSE) > NULLREGION;
    (void) InvalidateRect(window, NULL, FALSE);
    answer = host->os->call_proc(host->os_context, proc, m->hwnd, m->message, 0, m->lparam);
    if (owes) {
        (void) InvalidateRgn(window, owed, FALSE);
    }
    (void) DeleteObject(owed);

    return answer;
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

        w16_set_dx_ax(regs,
                      w16_answer_to16(host, &message16,
                                      call_control(host, proc32, &converted.message), &converted));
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

/* Whether a window is a dialog, whose DWL_DLGPROC is a procedure: one of USER32's class, or of the
 * program's own when a dialog's procedure is there. Elsewhere index 4 is data. */
static bool is_dialog(W16Host *host, HWND hwnd)
{
    char name[8];
    uint32_t slot;

    return (GetClassNameA(hwnd, name, sizeof(name)) != 0 && lstrcmpiA(name, "#32770") == 0) ||
           (host->os->proc32_slot(host->os_context, (uint32_t) GetWindowLongA(hwnd, DWL_DLGPROC),
                                  &slot) &&
            host->procs32[slot].kind == W16ProcDialog);
}

/* GetWindowLong(hWnd, nIndex): GWL_WNDPROC as 16-bit code calls it; any other as it is. */
cpu_next_t u16_GetWindowLong(W16Host *host, GuestRegs *regs)
{
    int16_t index = (int16_t) w16_arg16(host, regs, 0);
    HWND hwnd = window_of(host, w16_arg16(host, regs, 2));
    uint32_t value = (uint32_t) GetWindowLongA(hwnd, index);

    w16_set_dx_ax(regs, index == GWL_WNDPROC || (index == DWL_DLGPROC && is_dialog(host, hwnd))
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

    if (index == GWL_WNDPROC || (index == DWL_DLGPROC && is_dialog(host, hwnd))) {
        w16_proc_t kind = index == GWL_WNDPROC ? W16ProcWindow : W16ProcDialog;

        w16_set_dx_ax(regs,
                      w16_proc16(host, (uint32_t) SetWindowLongA(
                                           hwnd, index, (LONG) w16_proc32(host, value, kind))));
        if (index == GWL_WNDPROC) {
            w16_watch_window(hwnd);
        }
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
        value = instance_of(host, hwnd);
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

/* SetWindowWord(hWnd, nIndex, wNewWord): its instance or id, or a word of its extra bytes; the old
 * one. */
cpu_next_t u16_SetWindowWord(W16Host *host, GuestRegs *regs)
{
    uint16_t value = w16_arg16(host, regs, 0);
    int16_t index = (int16_t) w16_arg16(host, regs, 2);
    HWND hwnd = window_of(host, w16_arg16(host, regs, 4));
    uint32_t old = 0;

    if (index == GWW_HINSTANCE) {
        old = instance_of(host, hwnd);
        (void) SetWindowLongA(hwnd, GWL_HINSTANCE, value);
    } else if (index == GWL_ID) {
        old = (uint32_t) SetWindowLongA(hwnd, GWL_ID, value);
    } else if (index >= 0) {
        old = SetWindowWord(hwnd, index, value);
    }
    w16_set_ax(regs, (uint16_t) old);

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
    w16_set_ax(regs, w16_is_own_window(hwnd) ? host->task.htask : (uint16_t) process);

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

/* EnumWindows(lpEnumFunc, lParam): every program's windows that have no parent. */
cpu_next_t u16_EnumWindows(W16Host *host, GuestRegs *regs)
{
    W16Callback callback =
        w16_callback(host, regs, w16_arg32(host, regs, 4), w16_arg32(host, regs, 0));

    w16_set_ax(regs, callback.proc != 0 && EnumWindows(each_child, (LPARAM) &callback) ? 1U : 0U);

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
                         FindWindowA(w16_name_at(host, w16_arg32(host, regs, 4)),
                                     w16_name_at(host, w16_arg32(host, regs, 0))));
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

    W16Given given;

    w16_give(host, &given, (uint32_t) (uintptr_t) out, far);
    w16_set_ax(regs, out != NULL ? (uint16_t) GetWindowTextA(
                                       window_of(host, w16_arg16(host, regs, 6)), out, size)
                                 : 0U);
    w16_take_back(host, &given);

    return CpuGoOn;
}

/* SetWindowText(hWnd, lpString). */
cpu_next_t u16_SetWindowText(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    const char *text = w16_name_at(host, far);
    W16Given given;

    w16_give(host, &given, (uint32_t) (uintptr_t) text, far);
    (void) SetWindowTextA(window_of(host, w16_arg16(host, regs, 4)), text);
    w16_take_back(host, &given);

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

/* The top-level window that @p hwnd is in; NULL when it or one around it takes no focus, being
 * disabled or an icon. */
static HWND top_for_focus(HWND hwnd)
{
    while (hwnd != NULL && IsWindowEnabled(hwnd) && !IsIconic(hwnd)) {
        if ((GetWindowLongA(hwnd, GWL_STYLE) & (LONG) WS_CHILD) == 0) {
            return hwnd;
        }
        hwnd = GetParent(hwnd);
    }

    return NULL;
}

/*
 * SetFocus(hWnd). STAND-IN for two rules of Windows 95's that USER32 lacks
 * (run.w16_refocus): a window that is disabled or an icon, or lies in one,
 * does not get the focus; and where a window's procedure passes its activation
 * on to another, the focus stays there. So the window is activated before
 * USER32 is asked.
 */
cpu_next_t u16_SetFocus(W16Host *host, GuestRegs *regs)
{
    HWND hwnd = w16_hwnd_arg(host, regs, 0);

    if (hwnd != NULL && w16_is_own_window(hwnd)) {
        HWND top = top_for_focus(hwnd);

        if (top != NULL && top != GetActiveWindow()) {
            (void) SetActiveWindow(top);
        }
        if (top == NULL || top != GetActiveWindow()) {
            return answer_window(host, regs, NULL);
        }
    }

    return answer_window(host, regs, SetFocus(hwnd));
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
