/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's window classes (ADR-283). A class is its module's: a program and
 * each of its libraries may register one of the same name, and a window is
 * made from the class of the module it names, or from one registered for
 * everybody (run.w16_classmod). USER32 keeps classes the same way, so it is
 * told a number for each 16-bit module; a class's procedure is given to it as
 * a thunk.
 *
 * What USER32 cannot keep is kept here: a class's menu name, since USER32
 * finds menus in PE resources only, and whose class it is, for a library's
 * classes go when the library does.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define WNDCLASS16_BYTES 26U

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

static HINSTANCE instance32(uint32_t module)
{
    return (HINSTANCE) (uintptr_t) module;
}

W16Class *w16_class_named(W16Host *host, uint32_t class_far, uint32_t module)
{
    const char *name = w16_name_at(host, class_far);
    W16Class *shared = NULL;

    for (W16Class *at = host->classes; name != NULL && at != NULL; at = at->next) {
        if ((class_far >> 16) == 0 ? at->atom != class_far : lstrcmpiA(at->name, name) != 0) {
            continue;
        }
        if (at->module == module && !at->global) {
            return at;
        }
        shared = at->global ? at : shared;
    }

    return shared;
}

/* The class of a window, when 16-bit code registered it or gave it a menu. */
static W16Class *class_of(W16Host *host, HWND hwnd)
{
    return w16_class_named(host, (uint16_t) GetClassLongA(hwnd, GCW_ATOM),
                           GetClassLongA(hwnd, GCL_HMODULE));
}

static void keep(W16Host *host, const W16Class *what, const char *name)
{
    uint32_t length = 0;
    W16Class *kept;

    while (name[length] != '\0') {
        length++;
    }
    kept = HeapAlloc(GetProcessHeap(), 0, sizeof(*kept) + length + 1U);
    if (kept == NULL) {
        return;
    }
    *kept = *what;
    for (uint32_t at = 0; at <= length; at++) {
        kept->name[at] = name[at];
    }
    kept->next = host->classes;
    host->classes = kept;
}

static void forget(W16Host *host, W16Class *gone)
{
    for (W16Class **link = &host->classes; *link != NULL; link = &(*link)->next) {
        if (*link == gone) {
            *link = gone->next;
            (void) HeapFree(GetProcessHeap(), 0, gone);
            return;
        }
    }
}

void w16_classes_forget(W16Host *host, uint32_t module)
{
    W16Class *next;

    for (W16Class *at = host->classes; at != NULL; at = next) {
        next = at->next;
        if (at->module == module) {
            (void) UnregisterClassA(at->name, instance32(module));
            forget(host, at);
        }
    }
}

/* RegisterClass(lpWndClass): WNDCLASS16, its procedure made a thunk; the class's atom. */
cpu_next_t u16_RegisterClass(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint8_t wc16[WNDCLASS16_BYTES];
    uint32_t module = 0;
    WNDCLASSA wc;

    w16_set_ax(regs, 0);
    if (!cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, wc16, sizeof(wc16)) ||
        !w16_module32(host, (uint16_t) get16(wc16 + 10), &module)) {
        return CpuGoOn;
    }
    wc.style = get16(wc16 + 0);
    wc.lpfnWndProc = (WNDPROC) (uintptr_t) w16_proc32(host, get32(wc16 + 2), W16ProcWindow);
    wc.cbClsExtra = (int16_t) get16(wc16 + 6);
    wc.cbWndExtra = (int16_t) get16(wc16 + 8);
    wc.hInstance = instance32(module);
    wc.hIcon = (HICON) (uintptr_t) w16_object32(host, W16HandleIcon, (uint16_t) get16(wc16 + 12));
    wc.hCursor =
        (HCURSOR) (uintptr_t) w16_object32(host, W16HandleIcon, (uint16_t) get16(wc16 + 14));
    wc.hbrBackground = (HBRUSH) (uintptr_t) get16(wc16 + 16);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = w16_name_at(host, get32(wc16 + 22));
    if (wc.lpszClassName != NULL && wc.lpfnWndProc != NULL) {
        uint16_t atom = (uint16_t) RegisterClassA(&wc);

        if (atom != 0) {
            const W16Class made = {.module = module,
                                   .global = (wc.style & CS_GLOBALCLASS) != 0,
                                   .atom = atom,
                                   .instance = (uint16_t) get16(wc16 + 10),
                                   .menu = get32(wc16 + 18)};

            keep(host, &made, wc.lpszClassName);
        }
        w16_set_ax(regs, atom);
    }

    return CpuGoOn;
}

/* UnregisterClass(lpClassName, hInstance). */
cpu_next_t u16_UnregisterClass(W16Host *host, GuestRegs *regs)
{
    uint32_t class_far = w16_arg32(host, regs, 2);
    const char *name = w16_name_at(host, class_far);
    uint32_t module = 0;
    bool gone = name != NULL && w16_module32(host, w16_arg16(host, regs, 0), &module) &&
                UnregisterClassA(name, instance32(module));

    if (gone) {
        forget(host, w16_class_named(host, class_far, module));
    }
    w16_set_ax(regs, gone ? 1U : 0U);

    return CpuGoOn;
}

/*
 * GetClassInfo(hInstance, lpClassName, lpWndClass): the class as WNDCLASS16,
 * its procedure as 16-bit code calls it, its menu name as it was given. With
 * no instance it tells of the system's classes and of those for everybody,
 * and says that they are USER's.
 */
cpu_next_t u16_GetClassInfo(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    uint32_t class_far = w16_arg32(host, regs, 4);
    uint16_t instance = w16_arg16(host, regs, 8);
    const char *name = w16_name_at(host, class_far);
    uint32_t module = 0;
    uint8_t wc16[WNDCLASS16_BYTES];
    WNDCLASSA wc;

    w16_set_ax(regs, 0);
    if (name == NULL || (instance != 0 && !w16_module32(host, instance, &module)) ||
        !GetClassInfoA(instance32(module), name, &wc)) {
        return CpuGoOn;
    }

    const W16Class *kept = w16_class_named(host, class_far, module);

    put16(wc16 + 0, wc.style);
    put32(wc16 + 2, w16_proc16(host, (uint32_t) (uintptr_t) wc.lpfnWndProc));
    put16(wc16 + 6, (uint32_t) wc.cbClsExtra);
    put16(wc16 + 8, (uint32_t) wc.cbWndExtra);
    put16(wc16 + 10, instance != 0 ? instance : w16_system_handle(host, W16ModuleUser, true));
    put16(wc16 + 12, w16_object16(host, W16HandleIcon, (uint32_t) (uintptr_t) wc.hIcon));
    put16(wc16 + 14, w16_object16(host, W16HandleIcon, (uint32_t) (uintptr_t) wc.hCursor));
    put16(wc16 + 16, (uint32_t) (uintptr_t) wc.hbrBackground);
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

    w16_set_ax(regs,
               out != NULL ? (uint16_t) GetClassNameA(w16_hwnd_arg(host, regs, 6), out, size) : 0U);

    return CpuGoOn;
}

/* The handle of the module that a class is registered for: USER's for USER32's, and for those of
 * any other 32-bit library. */
static uint16_t class_module(W16Host *host, uint32_t module)
{
    int32_t library = w16_library_of(host, (uint16_t) module);

    if (module == host->module32) {
        return host->module;
    }
    if (module > DOS_OFFSET_MASK) {
        return w16_system_handle(host, W16ModuleUser, false);
    }

    return library >= 0 ? host->libraries[library]->loaded.module : (uint16_t) module;
}

/* A class's module, menu name and handles as 16-bit code knows them; a word or more of its extra
 * bytes as it is. */
static uint32_t class_value(W16Host *host, HWND hwnd, int16_t index)
{
    uint32_t value = GetClassLongA(hwnd, index);

    switch (index) {
    case GCL_HMODULE:
        return w16_is_own_window(hwnd) ? class_module(host, value) : 0U;
    case GCL_HCURSOR:
    case GCL_HICON:
        return w16_object16(host, W16HandleIcon, value);
    case GCL_WNDPROC:
        return w16_proc16(host, value);
    case GCL_MENUNAME: {
        const W16Class *kept = class_of(host, hwnd);

        return kept != NULL ? kept->menu : 0U;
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
    HWND hwnd = w16_hwnd_arg(host, regs, 2);

    w16_set_ax(regs, (uint16_t) (index >= 2 ? GetClassLongA(hwnd, index - 2) >> 16
                                            : class_value(host, hwnd, index)));

    return CpuGoOn;
}

cpu_next_t u16_GetClassLong(W16Host *host, GuestRegs *regs)
{
    int16_t index = (int16_t) w16_arg16(host, regs, 0);

    w16_set_dx_ax(regs, class_value(host, w16_hwnd_arg(host, regs, 2), index));

    return CpuGoOn;
}

/* A class's menu name changed; what it was. */
static uint32_t change_menu(W16Host *host, HWND hwnd, uint32_t menu)
{
    W16Class *kept = class_of(host, hwnd);
    uint32_t old = kept != NULL ? kept->menu : 0;
    char name[80];

    if (kept != NULL) {
        kept->menu = menu;
    } else if (GetClassNameA(hwnd, name, sizeof(name)) != 0) {
        const W16Class made = {.module = GetClassLongA(hwnd, GCL_HMODULE),
                               .global = true,
                               .atom = (uint16_t) GetClassLongA(hwnd, GCW_ATOM),
                               .instance = host->task.hinstance,
                               .menu = menu};

        keep(host, &made, name);
    }

    return old;
}

/*
 * SetClassWord(hWnd, nIndex, wNewWord): what was there. A word of the class's
 * own is changed inside the long that GetClassWord reads it in. STAND-IN:
 * USER32 changes no class's counts of extra bytes.
 */
cpu_next_t u16_SetClassWord(W16Host *host, GuestRegs *regs)
{
    uint16_t value = w16_arg16(host, regs, 0);
    int16_t index = (int16_t) w16_arg16(host, regs, 2);
    HWND hwnd = w16_hwnd_arg(host, regs, 4);
    int16_t start = index >= 2 ? (int16_t) (index - 2) : index;
    uint32_t shift = index >= 2 ? 16U : 0U;
    uint32_t old = 0;

    if (index >= 0) {
        old = GetClassLongA(hwnd, start);
        (void) SetClassLongA(hwnd, start,
                             (LONG) ((old & ~(0xFFFFU << shift)) | (uint32_t) value << shift));
        old >>= shift;
    } else if (index == GCL_HCURSOR || index == GCL_HICON) {
        old = SetClassLongA(hwnd, index, (LONG) w16_object32(host, W16HandleIcon, value));
        old = w16_object16(host, W16HandleIcon, old);
    } else if (index == GCL_HBRBACKGROUND || index == GCL_STYLE) {
        old = SetClassLongA(hwnd, index, value);
    }
    w16_set_ax(regs, (uint16_t) old);

    return CpuGoOn;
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
    HWND hwnd = w16_hwnd_arg(host, regs, 6);
    uint32_t old = 0;

    if (index == GCL_WNDPROC) {
        uint32_t proc32 = w16_is_own_window(hwnd) ? w16_proc32(host, value, W16ProcWindow) : 0;

        if (proc32 != 0) {
            old = w16_proc16(host, SetClassLongA(hwnd, GCL_WNDPROC, (LONG) proc32));
        }
    } else if (index == GCL_MENUNAME && w16_is_own_window(hwnd)) {
        old = change_menu(host, hwnd, value);
    } else if (index >= 0) {
        old = SetClassLongA(hwnd, index, (LONG) value);
    }
    w16_set_dx_ax(regs, old);

    return CpuGoOn;
}
