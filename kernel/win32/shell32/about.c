/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

#include "shell32.h"

#include "address_space.h"
#include "gui_gateway.h"
#include "icon.h"
#include "libk.h"
#include "phys.h"
#include "process.h"
#include "user32_internal.h"

/*
 * ShellAboutA's box (ADR-155), laid out as Windows 95's, with the program's
 * icon and name, the system and its copyright, what the program adds, whom the
 * system is licensed to, a line, and the memory and resources the system has
 * (run 3's shots N13 and C09, About Notepad and About Calculator). Given no
 * icon, its icon's control is hidden and empty, where Windows 95 paints its
 * own logo (run 11's SHOTSW12 W62, Explorer's About Windows 95), and the box
 * paints the system's logo icon there itself. What it says is this system's; a
 * build made with Windows 95's assets says what Windows 95's SHELL32 and its
 * registry say instead (FOREVER95_WIN95_ABOUT, tools/shell32_about.py).
 */
#ifdef FOREVER95_WIN95_ABOUT
#include "shell32_about.inc"
#else
#define ABOUT_CAPTION "About %s"
#define ABOUT_PRODUCT "%s"
#define ABOUT_SYSTEM "Forever95"
#define ABOUT_COPYRIGHT "Copyright \xA9 2026 Davide Bettio"
#define ABOUT_LICENSED "This product is licensed under:"
#define ABOUT_USER "LGPL-2.1-or-later"
#define ABOUT_ORGANIZATION ""
#define ABOUT_MEMORY "Physical Memory Available to Forever95:"
#define ABOUT_RESOURCES "System Resources:"
#define ABOUT_KB "%s KB"
#define ABOUT_FREE "%d%% Free"
#endif

#define WS_POPUP 0x80000000U
#define WS_CAPTION 0x00C00000U
#define WS_SYSMENU 0x00080000U
#define WS_TABSTOP 0x00010000U
#define DS_3DLOOK 0x0004U
#define DS_SETFONT 0x0040U
#define DS_MODALFRAME 0x0080U
#define SS_ICON 0x0003U
#define SS_LEFTNOWORDWRAP 0x000CU
#define SS_ETCHEDHORZ 0x0010U
#define SS_NOPREFIX 0x0080U

#define ABOUT_STYLE (WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_SETFONT | DS_3DLOOK)
#define ABOUT_LINE (SS_NOPREFIX | SS_LEFTNOWORDWRAP)

/* The controls' numbers in Windows 95's box, by which a program finds them. */
#define ID_ICON 12297U
#define ID_PRODUCT 13568U
#define ID_SYSTEM 13579U
#define ID_OTHER 13581U
#define ID_USER 13575U
#define ID_ORGANIZATION 13576U
#define ID_LINE 13095U
#define ID_MEMORY_LABEL 13570U
#define ID_MEMORY 13571U
#define ID_RESOURCES_LABEL 13580U
#define ID_RESOURCES 13572U
/* The two labels that are never changed. */
#define ID_LABEL 0xFFFFU

#define ABOUT_NAME_SIZE 64U
#define ABOUT_TEXT_SIZE 128U
/* Ten digits and three commas. */
#define ABOUT_GROUPED_SIZE 16U

/* @p pattern with its %s as @p text, its %d as @p number and %% as %, cut to @p size. */
static void fill(char *out, uint32_t size, const char *pattern, const char *text, uint32_t number)
{
    char digits[LIBK_DEC32_SIZE];
    uint32_t length = 0;

    libk_u32_to_dec(number, digits);
    while (*pattern != '\0' && length + 1 < size) {
        const char *insert = NULL;

        if (pattern[0] == '%' && pattern[1] == 's') {
            insert = text;
        } else if (pattern[0] == '%' && pattern[1] == 'd') {
            insert = digits;
        } else if (pattern[0] == '%' && pattern[1] == '%') {
            insert = "%";
        }
        if (insert == NULL) {
            out[length++] = *pattern++;
            continue;
        }
        while (*insert != '\0' && length + 1 < size) {
            out[length++] = *insert++;
        }
        pattern += 2;
    }
    out[length] = '\0';
}

/* A number with a comma between each three digits, as the box writes its kilobytes. */
static void grouped(char *out, uint32_t size, uint32_t number)
{
    char digits[LIBK_DEC32_SIZE];
    uint32_t length = 0;

    libk_u32_to_dec(number, digits);

    uint32_t count = (uint32_t) strlen(digits);

    for (uint32_t index = 0; index < count && length + 1 < size; index++) {
        if (index != 0 && (count - index) % 3U == 0 && length + 2 < size) {
            out[length++] = ',';
        }
        out[length++] = digits[index];
    }
    out[length] = '\0';
}

static uint32_t free_share(uint32_t live, uint32_t capacity)
{
    return live >= capacity ? 0 : (capacity - live) * 100U / capacity;
}

/*
 * The share of the window system's tables still free: the lowest of the
 * windows', the menus' and the GDI objects', as Windows 95 reports the lower
 * of its USER and GDI heaps. It counts the box's own windows, which Windows
 * 95's were when it asked, from WM_INITDIALOG.
 */
static uint32_t resources_free(uint32_t box_windows)
{
    User32Desktop *desktop = user32_desktop();
    uint32_t windows =
        free_share(gui_window_live(&desktop->windows) + box_windows, GUI_WINDOW_CAPACITY);
    uint32_t menus = free_share(gui_menu_live(&desktop->menus), GUI_MENU_CAPACITY);
    uint32_t objects = free_share(gui_gdi_live(&desktop->gdi), GUI_GDI_CAPACITY);
    uint32_t lowest = windows < menus ? windows : menus;

    return objects < lowest ? objects : lowest;
}

/*
 * A name with a '#' gives the title before it and the first line after, as
 * ShellAboutA reads it. The answer is TRUE once the box is closed.
 */
LONG WINAPI sh32_ShellAboutA(DWORD hWnd, const char *szApp, const char *szOtherStuff, DWORD hIcon)
{
    GuiCall call;
    char name[ABOUT_NAME_SIZE];
    char other[ABOUT_TEXT_SIZE];
    char caption[ABOUT_TEXT_SIZE];
    char product[ABOUT_TEXT_SIZE];
    char kilobytes[ABOUT_GROUPED_SIZE];
    char memory[ABOUT_TEXT_SIZE];
    char resources[ABOUT_TEXT_SIZE];
    LONG shown = FALSE;

    gui_gateway_enter(&call, GuiOpMessageBox);

    name[0] = '\0';
    other[0] = '\0';
    if (szApp != NULL && process_user_string(name, sizeof(name), szApp) != UserAccessOk) {
        name[0] = '\0';
    }
    if (szOtherStuff != NULL &&
        process_user_string(other, sizeof(other), szOtherStuff) != UserAccessOk) {
        other[0] = '\0';
    }

    const char *first_line = name;

    for (char *at = name; *at != '\0'; at++) {
        if (*at == '#') {
            *at = '\0';
            first_line = at + 1;
            break;
        }
    }

    uint32_t usable = (uint32_t) (phys_usable_bytes(process_address_space()->allocator) / 1024U);

    fill(caption, sizeof(caption), ABOUT_CAPTION, name, 0);
    fill(product, sizeof(product), ABOUT_PRODUCT, first_line, 0);
    grouped(kilobytes, sizeof(kilobytes), usable);
    fill(memory, sizeof(memory), ABOUT_KB, kilobytes, 0);

    /* The box, in dialog units of MS Sans Serif 8. */
    const User32BoxItem items[] = {
        {"STATIC", ID_ICON, 7, 7, hIcon != 0 ? 18 : 0, hIcon != 0 ? 20 : 0, SS_ICON, "", 0},
        {"STATIC", ID_PRODUCT, 52, 11, 165, 10, ABOUT_LINE, product, 0},
        {"STATIC", ID_SYSTEM, 52, 21, 100, 10, ABOUT_LINE, ABOUT_SYSTEM, 0},
        {"STATIC", ID_LABEL, 52, 31, 145, 10, SS_NOPREFIX, ABOUT_COPYRIGHT, 0},
        {"STATIC", ID_OTHER, 52, 41, 145, 20, SS_NOPREFIX, other, 0},
        {"STATIC", ID_LABEL, 52, 61, 145, 10, SS_NOPREFIX, ABOUT_LICENSED, 0},
        {"STATIC", ID_USER, 52, 71, 145, 10, SS_NOPREFIX, ABOUT_USER, 0},
        {"STATIC", ID_ORGANIZATION, 52, 81, 145, 10, SS_NOPREFIX, ABOUT_ORGANIZATION, 0},
        {"STATIC", ID_LINE, 52, 97, 168, 1, SS_ETCHEDHORZ, "", 0},
        {"STATIC", ID_MEMORY_LABEL, 52, 104, 130, 10, SS_NOPREFIX, ABOUT_MEMORY, 0},
        {"STATIC", ID_MEMORY, 184, 104, 74, 10, SS_NOPREFIX, memory, 0},
        {"STATIC", ID_RESOURCES_LABEL, 52, 117, 70, 10, SS_NOPREFIX, ABOUT_RESOURCES, 0},
        {"STATIC", ID_RESOURCES, 184, 117, 65, 10, SS_NOPREFIX, resources, 0},
        {"BUTTON", IDOK, 170, 138, 50, 14, WS_TABSTOP | BS_DEFPUSHBUTTON, "OK", 0},
    };
    uint32_t count = (uint32_t) (sizeof(items) / sizeof(items[0]));

    fill(resources, sizeof(resources), ABOUT_FREE, "", resources_free(count + 1U));

    User32Box layout = {
        .caption = caption,
        .x = 20,
        .y = 20,
        .cx = 228,
        .cy = 159,
        .style = ABOUT_STYLE,
        .items = items,
        .count = count,
        .hidden = hIcon == 0 ? 1U : 0U,
        .icon_item = 0,
        .icon = hIcon,
        .painted = hIcon != 0 ? NULL : gfx_icon_system(GfxIconWinLogo, 32),
    };

    shown = user32_system_box(&call, hWnd, &layout) != 0 ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return shown;
}
