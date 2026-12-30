/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "codepage.h"
#include "gdi32_internal.h"
#include "gui_menu.h"
#include "gui_resource.h"
#include "libk.h"
#include "module_resources.h"
#include "modules.h"
#include "process.h"
#include "resource.h"
#include "user32_internal.h"
#include "vm.h"

/*
 * What a program keeps in its resources: strings, icons, menus and
 * accelerator tables (ADR-103). An HINSTANCE is the base of the program's
 * image or of one of its DLLs, and the resources are read from the image
 * through the program's own addresses, copied a piece at a time and never
 * followed (ADR-065). Every answer here is Windows 95's as Q18RES measured
 * it, and none of these calls touches the last error, apart from the one
 * case LoadIconA notes.
 */

#define WM_INITMENU 0x0116U
#define WM_INITMENUPOPUP 0x0117U

/* LoadStringA copies through a buffer this big, a piece at a time. */
#define STRING_CHUNK 64U

#define CODE_PAGE_ANSI 1252U

static bool read_image(void *context, uint32_t rva, void *out, uint32_t size)
{
    uint32_t base = (uint32_t) (uintptr_t) context;

    if ((uint64_t) base + rva + size > 0x100000000ULL) {
        return false;
    }

    return process_copy_in(out, (const void *) (uintptr_t) (base + rva), size);
}

bool user32_resources(uint32_t instance, PeResourceSource *source_out)
{
    return module_resources(instance, source_out);
}

bool user32_resource_name(const char *pointer, PeResourceName *name_out)
{
    return module_resource_name(pointer, name_out);
}

static bool find_named(uint32_t instance, uint16_t type, const PeResourceName *name,
                       PeResourceData *data_out)
{
    PeResourceSource source;
    PeResourceName type_name = pe_resource_id(type);

    return user32_resources(instance, &source) &&
           pe_resource_find(&source, &type_name, name, data_out) == PeResourceFound;
}

bool user32_resource_find(uint32_t instance, uint16_t type, const char *name,
                          PeResourceData *data_out)
{
    PeResourceName resource;

    return user32_resource_name(name, &resource) && find_named(instance, type, &resource, data_out);
}

bool user32_resource_find_named(uint32_t instance, uint16_t type, const PeResourceName *name,
                                PeResourceData *data_out)
{
    return find_named(instance, type, name, data_out);
}

static bool read_program(void *context, uint32_t address, void *out, uint32_t size)
{
    (void) context;

    return process_copy_in(out, (const void *) (uintptr_t) address, size);
}

GuiTemplate user32_template_at(uint32_t address)
{
    return (GuiTemplate) {.read = read_program, .start = address, .end = UINT32_MAX};
}

bool user32_resource_template_named(uint32_t instance, uint16_t type, const PeResourceName *name,
                                    GuiTemplate *source_out)
{
    PeResourceData data;

    if (!find_named(instance, type, name, &data)) {
        return false;
    }

    *source_out = user32_template_at(instance + data.rva);
    source_out->end = source_out->start + data.size;

    return true;
}

bool user32_resource_template(uint32_t instance, uint16_t type, const char *name,
                              GuiTemplate *source_out)
{
    PeResourceName resource;

    return user32_resource_name(name, &resource) &&
           user32_resource_template_named(instance, type, &resource, source_out);
}

uint32_t user32_load_menu(const GuiCall *call, uint32_t instance, const PeResourceName *name)
{
    GuiTemplate source;

    if (!user32_resource_template_named(instance, PE_RESOURCE_MENU, name, &source)) {
        return 0;
    }

    return gui_menu_load(&user32_desktop()->menus, call->context.pid, &source);
}

static bool flush_string(char *buffer, uint32_t written, const char *chunk, uint32_t length)
{
    return length == 0 || process_copy_out(buffer + written, chunk, length);
}

bool user32_resource_text(uint32_t instance, uint16_t id, char *dest, uint32_t size)
{
    PeResourceSource source;
    uint32_t text_rva = 0;
    uint16_t length = 0;

    if (!user32_resources(instance, &source) ||
        pe_resource_string(&source, id, &text_rva, &length) != PeResourceFound) {
        return false;
    }

    uint32_t wanted = length < size - 1U ? length : size - 1U;

    for (uint32_t index = 0; index < wanted; index++) {
        uint16_t character;
        uint8_t byte;

        if (!read_image((void *) (uintptr_t) instance, text_rva + 2U * index, &character,
                        sizeof(character))) {
            return false;
        }
        dest[index] = codepage_from_unicode(CODE_PAGE_ANSI, character, &byte) ? (char) byte : '?';
    }
    dest[wanted] = '\0';

    return true;
}

/*
 * At most cchBufferMax - 1 characters and a NUL; the answer leaves out the
 * NUL. With no room at all nothing is written, and a string that is not
 * there is an empty one.
 */
LONG WINAPI u32_LoadStringA(DWORD hInstance, DWORD uID, char *lpBuffer, LONG cchBufferMax)
{
    GuiCall call;
    PeResourceSource source;
    uint32_t text_rva = 0;
    uint16_t length = 0;
    LONG copied = 0;

    gui_gateway_enter(&call, GuiOpLoadResource);

    if (cchBufferMax <= 0) {
        gui_gateway_leave(&call);
        return 0;
    }

    if (!user32_resources(hInstance, &source) ||
        pe_resource_string(&source, (uint16_t) uID, &text_rva, &length) != PeResourceFound) {
        length = 0;
    }

    uint32_t wanted = length < (uint32_t) cchBufferMax - 1 ? length : (uint32_t) cchBufferMax - 1;
    char chunk[STRING_CHUNK];
    uint32_t in_chunk = 0;
    bool written = true;

    for (uint32_t index = 0; index < wanted && written; index++) {
        uint16_t character;
        uint8_t byte;

        if (!read_image((void *) (uintptr_t) hInstance, text_rva + 2U * index, &character,
                        sizeof(character))) {
            wanted = index;
            break;
        }
        if (!codepage_from_unicode(CODE_PAGE_ANSI, character, &byte)) {
            byte = '?';
        }

        chunk[in_chunk++] = (char) byte;
        if (in_chunk == sizeof(chunk)) {
            written = flush_string(lpBuffer, index + 1 - in_chunk, chunk, in_chunk);
            in_chunk = 0;
        }
    }

    chunk[in_chunk++] = '\0';
    if (written && flush_string(lpBuffer, wanted + 1 - in_chunk, chunk, in_chunk)) {
        copied = (LONG) wanted;
    }

    gui_gateway_leave(&call);

    return copied;
}

/*
 * A program's bitmap resource, a DIB with no file header, made a bitmap of
 * the screen's depth, or a monochrome one for one bit a pixel; with no
 * instance, one of the system's OBM_ bitmaps, drawn afresh each time
 * (Q34BMP load, gui_obm.h).
 */
DWORD WINAPI u32_LoadBitmapA(DWORD hInstance, const char *lpBitmapName)
{
    GuiCall call;
    PeResourceData data;
    DWORD bitmap = 0;

    gui_gateway_enter(&call, GuiOpLoadResource);

    uint32_t id = (uint32_t) (uintptr_t) lpBitmapName;

    if (hInstance == 0) {
        bitmap = (id & 0xFFFF0000U) == 0 ? user32_system_bitmap(call.context.pid, id) : 0;
    } else if (user32_resource_find(hInstance, PE_RESOURCE_BITMAP, lpBitmapName, &data)) {
        bitmap = gdi32_bitmap_from_packed(call.context.pid,
                                          (const void *) (uintptr_t) (hInstance + data.rva));
    }

    gui_gateway_leave(&call);

    return bitmap;
}

DWORD WINAPI u32_LoadAcceleratorsA(DWORD hInstance, const char *lpTableName)
{
    /* As much of the resource as a table keeps. */
    static uint8_t entries[GUI_ACCEL_ENTRIES * GUI_ACCEL_RESOURCE_ENTRY];
    GuiCall call;
    User32Desktop *state = user32_desktop();
    uint32_t handle = 0;
    PeResourceData data;

    gui_gateway_enter(&call, GuiOpLoadResource);

    if (user32_resource_find(hInstance, PE_RESOURCE_ACCELERATOR, lpTableName, &data)) {
        uint32_t size = data.size < sizeof(entries) ? data.size : (uint32_t) sizeof(entries);

        handle = gui_accel_loaded(&state->resources, call.context.pid, hInstance, data.rva);
        if (handle == 0 && read_image((void *) (uintptr_t) hInstance, data.rva, entries, size)) {
            handle = gui_accel_create(&state->resources, call.context.pid, hInstance, data.rva,
                                      entries, size);
        }
    }

    gui_gateway_leave(&call);

    return handle;
}

/* An ACCEL as a program sees one: fVirt, a byte of padding, key and cmd. */
typedef struct
{
    uint8_t fVirt;
    uint8_t padding;
    uint16_t key;
    uint16_t cmd;
} ACCEL;

/*
 * With no array, how many entries the table has; with one, as many as fit,
 * without the mark of the last (PROVISIONAL: Win32's documentation, Q100USR).
 * A handle that names no table answers 0.
 */
LONG WINAPI u32_CopyAcceleratorTableA(DWORD hAccelSrc, void *lpAccelDst, LONG cAccelEntries)
{
    GuiCall call;
    LONG copied = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiAccelTable *table = gui_accel_find(&user32_desktop()->resources, hAccelSrc);

    if (table != NULL && lpAccelDst == NULL) {
        copied = (LONG) table->count;
    } else if (table != NULL) {
        uint32_t wanted = cAccelEntries < 0 ? 0 : (uint32_t) cAccelEntries;

        for (uint32_t index = 0; index < wanted && index < table->count; index++) {
            ACCEL entry = {(uint8_t) (table->entries[index].flags & ~GUI_ACCEL_LAST), 0,
                           table->entries[index].key, table->entries[index].command};

            if (!process_copy_out((uint8_t *) lpAccelDst + index * sizeof(entry), &entry,
                                  sizeof(entry))) {
                break;
            }
            copied++;
        }
    }

    gui_gateway_leave(&call);

    return copied;
}

/*
 * A table of @p cEntries ACCELs, made as LoadAcceleratorsA makes one from a
 * resource's entries and the process's until it ends: translated with and
 * copied as the others are. No entries, or an array it cannot read, make
 * none, and entries past what a table holds are left out (PROVISIONAL: not
 * measured on Windows 95).
 */
DWORD WINAPI u32_CreateAcceleratorTableA(const void *lpaccl, LONG cEntries)
{
    GuiCall call;
    uint8_t bytes[GUI_ACCEL_ENTRIES * GUI_ACCEL_RESOURCE_ENTRY];
    uint32_t count = cEntries < 0 ? 0 : (uint32_t) cEntries;
    uint32_t handle = 0;

    if (count > GUI_ACCEL_ENTRIES) {
        count = GUI_ACCEL_ENTRIES;
    }
    memset(bytes, 0, sizeof(bytes));
    for (uint32_t index = 0; index < count; index++) {
        uint8_t *entry = &bytes[index * GUI_ACCEL_RESOURCE_ENTRY];
        ACCEL accel;

        if (!process_copy_in(&accel, (const uint8_t *) lpaccl + index * sizeof(accel),
                             sizeof(accel))) {
            count = 0;
            break;
        }
        entry[0] = (uint8_t) (accel.fVirt & ~GUI_ACCEL_LAST);
        if (index + 1 == count) {
            entry[0] |= GUI_ACCEL_LAST;
        }
        memcpy(entry + 2, &accel.key, sizeof(accel.key));
        memcpy(entry + 4, &accel.cmd, sizeof(accel.cmd));
    }

    gui_gateway_enter(&call, GuiOpLoadResource);
    if (count != 0) {
        handle = gui_accel_create(&user32_desktop()->resources, call.context.pid, 0, 0, bytes,
                                  count * GUI_ACCEL_RESOURCE_ENTRY);
    }
    gui_gateway_leave(&call);

    return handle;
}

/*
 * A table made goes at once, and its handle names none afterwards (Q119USR
 * destroy). One loaded several times goes when it was destroyed as often, and
 * only then is the answer TRUE; another process's is refused (PROVISIONAL:
 * Win32's documentation).
 */
BOOL WINAPI u32_DestroyAcceleratorTable(DWORD hAccel)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpLoadResource);

    bool gone = gui_accel_destroy(&user32_desktop()->resources, call.context.pid, hAccel);

    gui_gateway_leave(&call);

    return gone ? TRUE : FALSE;
}

static bool key_down(const User32Desktop *state, uint32_t vk)
{
    return (state->key_state[vk] & GUI_KEY_DOWN) != 0;
}

/*
 * The modifiers are the ones the program's key state says are held, not the
 * message's own bits: a made-up WM_SYSKEYDOWN with the Alt bit set did not
 * match an ALT entry (Q18RES). A command that is an item of the window's
 * menu first has the menu readied with WM_INITMENU and its popup with
 * WM_INITMENUPOPUP, and an item grayed or disabled once they are answered
 * then sends nothing more, although the message still counts as translated.
 * Notepad enables Copy there only while text is selected.
 */
BOOL WINAPI u32_TranslateAcceleratorA(DWORD hWnd, DWORD hAccTable, const MSG *lpMsg)
{
    GuiCall call;
    User32Desktop *state = user32_desktop();
    MSG message;
    uint16_t command;
    BOOL translated = FALSE;

    gui_gateway_enter(&call, GuiOpTranslateAccelerator);

    const GuiAccelTable *table = gui_accel_find(&state->resources, hAccTable);
    GuiModifiers modifiers = {key_down(state, VK_SHIFT), key_down(state, VK_CONTROL),
                              key_down(state, VK_MENU)};

    if (table == NULL || user32_window(hWnd) == NULL ||
        !process_copy_in(&message, lpMsg, sizeof(message)) ||
        !gui_accel_match(table, message.message, message.wParam, modifiers, &command)) {
        gui_gateway_leave(&call);
        return FALSE;
    }

    translated = TRUE;

    uint32_t menu = user32_window(hWnd)->menu;
    uint32_t popup;
    uint32_t position;
    uint32_t item_flags = 0;

    if (menu != 0 &&
        gui_menu_command_popup(&state->menus, menu, command, &popup, &position, &item_flags)) {
        user32_send(&call, hWnd, WM_INITMENU, menu, 0, NULL);
        if (popup != 0) {
            user32_send(&call, hWnd, WM_INITMENUPOPUP, popup, position & 0xFFFFU, NULL);
        }
        if (!gui_menu_command_popup(&state->menus, menu, command, &popup, &position, &item_flags)) {
            item_flags = 0;
        }
    }

    if ((item_flags & GUI_MF_ENABLE_MASK) == 0) {
        user32_send(&call, hWnd, WM_COMMAND, (uint32_t) command | (1U << 16), 0, NULL);
    }

    gui_gateway_leave(&call);

    return translated;
}

DWORD WINAPI u32_LoadMenuA(DWORD hInstance, const char *lpMenuName)
{
    GuiCall call;
    uint32_t handle = 0;

    gui_gateway_enter(&call, GuiOpMenu);

    PeResourceName name;

    if (user32_resource_name(lpMenuName, &name)) {
        handle = user32_load_menu(&call, hInstance, &name);
    }

    gui_gateway_leave(&call);

    return handle;
}

/*
 * A template in the program's memory has no length: it is read to its last
 * item. NULL, a version past 1 and a template running off its page answer
 * NULL, with no fault and the last error kept (Q82MEX ver2, Q82RISK loadnull
 * and runoff).
 */
DWORD WINAPI u32_LoadMenuIndirectA(DWORD lpMenuTemplate)
{
    GuiCall call;
    uint32_t handle = 0;

    gui_gateway_enter(&call, GuiOpMenu);

    if (lpMenuTemplate != 0) {
        GuiTemplate source = user32_template_at(lpMenuTemplate);

        handle = gui_menu_load(&user32_desktop()->menus, call.context.pid, &source);
    }

    gui_gateway_leave(&call);

    return handle;
}

DWORD WINAPI u32_GetMenu(DWORD hWnd)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);
    uint32_t menu = window != NULL ? window->menu : 0;

    gui_gateway_leave(&call);

    return menu;
}

DWORD WINAPI u32_GetSubMenu(DWORD hMenu, LONG nPos)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    uint32_t submenu =
        nPos < 0 ? 0 : gui_menu_submenu(&user32_desktop()->menus, hMenu, (uint32_t) nPos);

    gui_gateway_leave(&call);

    return submenu;
}

DWORD WINAPI u32_CheckMenuItem(DWORD hMenu, DWORD uIDCheckItem, DWORD uCheck)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpMenu);

    uint32_t before = gui_menu_check(&user32_desktop()->menus, hMenu, uIDCheckItem, uCheck);

    gui_gateway_leave(&call);

    return before;
}

BOOL WINAPI u32_EnableMenuItem(DWORD hMenu, DWORD uIDEnableItem, DWORD uEnable)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpMenu);

    GuiMenus *menus = &user32_desktop()->menus;
    uint32_t before = gui_menu_enable(menus, hMenu, uIDEnableItem, uEnable);
    /*
     * A window's close box shows its system menu's Close, grayed with it at
     * once (Q27KMENU gray_now). Close named by its place is not followed
     * (PROVISIONAL).
     */
    GuiWindow *window = before != GUI_MENU_NO_ITEM && uIDEnableItem == SC_CLOSE &&
                                (uEnable & GUI_MF_BYPOSITION) == 0
                            ? user32_system_menu_window(hMenu)
                            : NULL;

    if (window != NULL) {
        uint32_t now = gui_menu_state(menus, hMenu, SC_CLOSE, 0);

        user32_gray_close(window, now != GUI_MENU_NO_ITEM && (now & GUI_MF_ENABLE_MASK) != 0);
    }

    gui_gateway_leave(&call);

    return (BOOL) before;
}

LONG WINAPI u32_GetMenuItemCount(DWORD hMenu)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    uint32_t count = gui_menu_item_count(&user32_desktop()->menus, hMenu);

    gui_gateway_leave(&call);

    return (LONG) count;
}

DWORD WINAPI u32_GetMenuItemID(DWORD hMenu, LONG nPos)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    uint32_t id = nPos < 0 ? GUI_MENU_NO_ITEM
                           : gui_menu_item_id(&user32_desktop()->menus, hMenu, (uint32_t) nPos);

    gui_gateway_leave(&call);

    return id;
}

DWORD WINAPI u32_GetMenuState(DWORD hMenu, DWORD uId, DWORD uFlags)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    uint32_t state = gui_menu_state(&user32_desktop()->menus, hMenu, uId, uFlags);

    gui_gateway_leave(&call);

    return state;
}

LONG WINAPI u32_GetMenuStringA(DWORD hMenu, DWORD uIDItem, char *lpString, LONG nMaxCount,
                               DWORD uFlag)
{
    GuiCall call;
    char text[GUI_MENU_TEXT_SIZE];
    LONG copied = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    uint32_t room = nMaxCount <= 0                        ? 0
                    : (uint32_t) nMaxCount < sizeof(text) ? (uint32_t) nMaxCount
                                                          : (uint32_t) sizeof(text);
    uint32_t length;

    if (gui_menu_string(&user32_desktop()->menus, hMenu, uIDItem, uFlag, text, room, &length) &&
        process_copy_out(lpString, text, length + 1)) {
        copied = (LONG) length;
    }

    gui_gateway_leave(&call);

    return copied;
}

BOOL WINAPI u32_DestroyMenu(DWORD hMenu)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpMenu);

    BOOL destroyed = gui_menu_destroy(&user32_desktop()->menus, hMenu) ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return destroyed;
}

/* A window not minimized, a dialog say, or none, is not (Q18RES: d=0, null=0; ADR-188). */
BOOL WINAPI u32_IsIconic(DWORD hWnd)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiWindow *window = user32_window(hWnd);
    BOOL iconic = window != NULL && (window->style & WS_MINIMIZE) != 0 ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return iconic;
}

/* Windows 95 answers -1, not TRUE, and puts the four values in as given (Q18RES). */
BOOL WINAPI u32_SetRect(RECT *lprc, LONG xLeft, LONG yTop, LONG xRight, LONG yBottom)
{
    RECT rect = {xLeft, yTop, xRight, yBottom};

    return process_copy_out(lprc, &rect, sizeof(rect)) ? (BOOL) -1 : FALSE;
}
