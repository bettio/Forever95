/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gdi32.h"
#include "gdi32_internal.h"
#include "gui_font.h"
#include "gui_frame.h"
#include "gui_gdi.h"
#include "gui_metrics.h"
#include "gui_paint.h"
#include "input_system.h"
#include "libk.h"
#include "process.h"
#include "registry.h"
#include "system_dlls.h"
#include "user32_code.h"
#include "user32_internal.h"

/* Windows 95's metrics, as its desktop with no taskbar answers them (Q06METR). */
#define SM_ARRANGE 56
#define SM_CXFULLSCREEN 16
#define SM_CYFULLSCREEN 17
#define SM_CXMAXIMIZED 61
#define SM_CYMAXIMIZED 62
/* Whether the mouse has a wheel. Introduced in Windows NT 4.0; not in Windows 95. */
#define SM_MOUSEWHEELPRESENT 75

LONG WINAPI u32_GetSystemMetrics(LONG nIndex)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    LONG metric = nIndex >= 0 ? gui_metric((uint32_t) nIndex) : 0;

    /* SM_ARRANGE is what SPI_SETMINIMIZEDMETRICS last set (ADR-188). */
    if (nIndex == SM_ARRANGE) {
        metric = (LONG) user32_desktop()->minimized_arrange;
    } else if (nIndex == SM_MOUSEWHEELPRESENT) {
        metric = input_system_has_wheel() ? 1 : 0;
    }

    /*
     * A full-screen window's room and a maximized window's size follow the
     * work area: under a taskbar, SM_CYFULLSCREEN 433 at 640x480 and 553 at
     * 800x600, a maximized window 808x580 there (V1, Q105SWCH).
     */
    RECT work = user32_desktop()->work_area;
    LONG work_width = work.right - work.left;
    LONG work_height = work.bottom - work.top;

    if (nIndex == SM_CXFULLSCREEN) {
        metric = work_width;
    } else if (nIndex == SM_CYFULLSCREEN) {
        metric = work_height - GUI_FRAME_CAPTION;
    } else if (nIndex == SM_CXMAXIMIZED) {
        metric = work_width + 2 * GUI_FRAME_THICK;
    } else if (nIndex == SM_CYMAXIMIZED) {
        metric = work_height + 2 * GUI_FRAME_THICK;
    }

    gui_gateway_leave(&call);

    return metric;
}

/* The colours the frame and controls are drawn in; 0 past COLOR_INFOBK (PROVISIONAL). */
DWORD WINAPI u32_GetSysColor(LONG nIndex)
{
    GuiCall call;
    DWORD colour = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    if (nIndex >= 0 && (uint32_t) nIndex < GUI_SYSTEM_COLORS) {
        colour = gdi32_colorref(gui_system_color((uint32_t) nIndex));
    }

    gui_gateway_leave(&call);

    return colour;
}

/* A brush of the colour that is nobody's to delete; NULL past the table. */
DWORD WINAPI u32_GetSysColorBrush(LONG nIndex)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    DWORD brush = nIndex >= 0 ? gui_gdi_system_brush((uint32_t) nIndex) : 0;

    gui_gateway_leave(&call);

    return brush;
}

/*
 * The colours are the machine's: they stay when the program ends. One past
 * the table is ignored, and a call that changes nothing, or names no colour
 * at all, tells the windows and has them drawn again like any other
 * (Q124USR). PROVISIONAL: a list that cannot be read changes nothing.
 */
BOOL WINAPI u32_SetSysColors(LONG cElements, const LONG *lpaElements, const DWORD *lpaRgbValues)
{
    GfxColor wanted[GUI_SYSTEM_COLORS];
    bool named[GUI_SYSTEM_COLORS] = {false};
    GuiCall call;

    for (LONG at = 0; at < cElements; at++) {
        LONG index;
        DWORD value;

        if (!process_copy_in(&index, lpaElements + at, sizeof(index)) ||
            !process_copy_in(&value, lpaRgbValues + at, sizeof(value))) {
            thread_set_last_error(ERROR_NOACCESS);
            return FALSE;
        }
        if (index >= 0 && (uint32_t) index < GUI_SYSTEM_COLORS) {
            wanted[index] = gdi32_color(value);
            named[index] = true;
        }
    }

    gui_gateway_enter(&call, GuiOpSystemColors);
    for (uint32_t index = 0; index < GUI_SYSTEM_COLORS; index++) {
        if (named[index]) {
            gui_system_color_set(index, wanted[index]);
        }
    }
    user32_colors_changed(&call);
    gui_gateway_leave(&call);

    return TRUE;
}

/* The window rectangle a client rectangle needs; a menu bar adds its height. */
static BOOL adjust(RECT *lpRect, DWORD dwStyle, BOOL bMenu, DWORD dwExStyle)
{
    GuiCall call;
    BOOL adjusted = FALSE;
    RECT rect;

    gui_gateway_enter(&call, GuiOpQuery);

    if (process_copy_in(&rect, lpRect, sizeof(rect))) {
        rect = gui_metrics_adjust(dwStyle, dwExStyle, rect);
        if (bMenu) {
            rect.top -= GUI_MENU_BAR_HEIGHT;
        }
        adjusted = process_copy_out(lpRect, &rect, sizeof(rect)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return adjusted;
}

BOOL WINAPI u32_AdjustWindowRect(RECT *lpRect, DWORD dwStyle, BOOL bMenu)
{
    return adjust(lpRect, dwStyle, bMenu, 0);
}

/*
 * With the extended style's edges, and a tool window's small caption
 * (Q43USER adjust: nine styles, each answered TRUE).
 */
BOOL WINAPI u32_AdjustWindowRectEx(RECT *lpRect, DWORD dwStyle, BOOL bMenu, DWORD dwExStyle)
{
    return adjust(lpRect, dwStyle, bMenu, dwExStyle);
}

/* SystemParametersInfoA's actions that are answered. */
#define SPI_GETBEEP 1U
#define SPI_GETMOUSE 3U
#define SPI_SETMOUSE 4U
#define SPI_GETBORDER 5U
#define SPI_GETKEYBOARDSPEED 10U
#define SPI_ICONHORIZONTALSPACING 13U
#define SPI_GETSCREENSAVEACTIVE 16U
#define SPI_GETGRIDGRANULARITY 18U
#define SPI_GETKEYBOARDDELAY 22U
#define SPI_ICONVERTICALSPACING 24U
#define SPI_GETMENUDROPALIGNMENT 27U
#define SPI_GETICONTITLELOGFONT 31U
#define SPI_GETFASTTASKSWITCH 35U
#define SPI_GETDRAGFULLWINDOWS 38U
#define SPI_GETNONCLIENTMETRICS 41U
#define SPI_GETMINIMIZEDMETRICS 43U
#define SPI_SETMINIMIZEDMETRICS 44U
#define SPI_GETICONMETRICS 45U
#define SPI_SETWORKAREA 47U
#define SPI_SETDOUBLECLICKTIME 32U
#define SPIF_UPDATEINIFILE 0x0001U
#define SPIF_SENDCHANGE 0x0002U
#define WM_SETTINGCHANGE 0x001AU
#define SPI_GETWORKAREA 48U
#define SPI_SETDESKWALLPAPER 20U
#define SPI_SETDESKPATTERN 21U
/* The lines a notch of the wheel scrolls. Introduced in Windows NT 4.0; not in Windows 95. */
#define SPI_GETWHEELSCROLLLINES 104U
#define SPI_SETWHEELSCROLLLINES 105U

/* HKEY_CURRENT_USER's keys for the mouse, and for the desktop, where the wheel's lines are. */
#define MOUSE_KEY "Control Panel\\Mouse"
#define DESKTOP_KEY "Control Panel\\Desktop"

#define LOGFONT_SIZE 60U
#define NONCLIENTMETRICS_SIZE 340U
#define MINIMIZEDMETRICS_SIZE 20U
#define ICONMETRICS_SIZE 76U
#define LOGFONT_FACE 28U
/*
 * What SPI_GETICONTITLELOGFONT answered on Windows 95 (Q35FONT iconfont,
 * Q31DLGX spi): not TRUE, unexplained (PROVISIONAL).
 */
#define ICON_TITLE_ANSWER 400

/* A LOGFONTA at @p at describing one of the window system's fonts (Q31DLGX, Q35FONT ncf). */
static void put_font(uint8_t *at, gui_font_interface_t which)
{
    GuiFontRequest request;

    gui_font_interface(which, &request);

    int32_t fields[5] = {request.height, 0, 0, 0, request.weight};

    memset(at, 0, LOGFONT_SIZE);
    memcpy(at, fields, sizeof(fields));
    memcpy(at + LOGFONT_FACE, request.face, strlen(request.face) + 1U);
}

static void put_int(uint8_t *at, int32_t value)
{
    memcpy(at, &value, sizeof(value));
}

/*
 * The answer to an action, built in @p out: how many bytes, or 0 for an
 * action that is not answered. Windows 95's settings as Q31DLGX read them,
 * with no taskbar; the work area is the screen until a shell sets one.
 */
static uint32_t parameter(uint32_t action, uint32_t size_asked, uint8_t *out)
{
    switch (action) {
    case SPI_GETBEEP:
    case SPI_GETFASTTASKSWITCH:
    case SPI_GETBORDER:
    case SPI_GETGRIDGRANULARITY:
        put_int(out, 1);
        return 4;
    case SPI_GETSCREENSAVEACTIVE:
    case SPI_GETKEYBOARDDELAY:
    case SPI_GETMENUDROPALIGNMENT:
        put_int(out, 0);
        return 4;
    case SPI_GETKEYBOARDSPEED:
        put_int(out, 15);
        return 4;
    case SPI_ICONHORIZONTALSPACING:
    case SPI_ICONVERTICALSPACING:
        put_int(out, 75);
        return 4;
    case SPI_GETMOUSE: {
        const GuiPointerSpeed *speed = &user32_desktop()->pointer.speed;

        /* Each word with its sign, whatever INT set it (Q112SETM value). */
        put_int(out, (int16_t) speed->thresholds[0]);
        put_int(out + 4, (int16_t) speed->thresholds[1]);
        put_int(out + 8, (int16_t) speed->speed);
        return 12;
    }
    case SPI_GETWHEELSCROLLLINES:
        put_int(out, (int32_t) user32_desktop()->wheel_lines);
        return 4;
    case SPI_GETWORKAREA: {
        RECT work = user32_desktop()->work_area;

        put_int(out, work.left);
        put_int(out + 4, work.top);
        put_int(out + 8, work.right);
        put_int(out + 12, work.bottom);
        return 16;
    }
    case SPI_GETICONTITLELOGFONT:
        put_font(out, GuiFontIconTitle);
        return LOGFONT_SIZE;
    case SPI_GETNONCLIENTMETRICS: {
        if (size_asked != NONCLIENTMETRICS_SIZE) {
            return 0;
        }
        int32_t sizes[6] = {NONCLIENTMETRICS_SIZE, 1, 16, 16, 18, 18};

        memcpy(out, sizes, sizeof(sizes));
        put_font(out + 24, GuiFontCaption);
        put_int(out + 84, 13);
        put_int(out + 88, 15);
        put_font(out + 92, GuiFontSmallCaption);
        put_int(out + 152, 18);
        put_int(out + 156, 18);
        put_font(out + 160, GuiFontMenu);
        put_font(out + 220, GuiFontStatus);
        put_font(out + 280, GuiFontMessage);
        return NONCLIENTMETRICS_SIZE;
    }
    case SPI_GETMINIMIZEDMETRICS:
        if (size_asked != MINIMIZEDMETRICS_SIZE) {
            return 0;
        }
        put_int(out, MINIMIZEDMETRICS_SIZE);
        put_int(out + 4, 154);
        put_int(out + 8, 0);
        put_int(out + 12, 0);
        /*
         * Minimized windows stay on the desktop as icons, arranged from the
         * bottom left, as under Program Manager (Q31DLGX), until a shell asks
         * for them hidden, as Explorer's taskbar does (ARW_HIDE, ADR-188).
         */
        put_int(out + 16, (int32_t) user32_desktop()->minimized_arrange);
        return MINIMIZEDMETRICS_SIZE;
    case SPI_GETICONMETRICS:
        if (size_asked != ICONMETRICS_SIZE) {
            return 0;
        }
        put_int(out, ICONMETRICS_SIZE);
        put_int(out + 4, 75);
        put_int(out + 8, 75);
        put_int(out + 12, 1);
        put_font(out + 16, GuiFontIconTitle);
        return ICONMETRICS_SIZE;
    default:
        return 0;
    }
}

/*
 * SPI_SETWORKAREA keeps the rectangle a shell leaves to the other windows,
 * the whole screen for NULL (ADR-185). One that reaches past the screen is
 * cut to it, and one with nothing left is answered TRUE and changes nothing
 * (Q95SPI wout, wempty). The windows already maximized stay where they are,
 * and the area outlives the process that set it (PROVISIONAL).
 */
static BOOL set_work_area(const void *asked)
{
    RECT screen = gui_screen_rect();
    RECT work = screen;
    GuiCall call;

    if (asked != NULL) {
        if (!process_copy_in(&work, asked, sizeof(work))) {
            return FALSE;
        }
        work.left = work.left > 0 ? work.left : 0;
        work.top = work.top > 0 ? work.top : 0;
        work.right = work.right < screen.right ? work.right : screen.right;
        work.bottom = work.bottom < screen.bottom ? work.bottom : screen.bottom;
        if (work.right <= work.left || work.bottom <= work.top) {
            return TRUE;
        }
    }

    gui_gateway_enter(&call, GuiOpSettings);
    user32_desktop()->work_area = work;
    gui_gateway_leave(&call);

    return TRUE;
}

/*
 * SPI_SETMINIMIZEDMETRICS keeps only where minimized windows go, iArrange;
 * their width and gaps stay Windows 95's (PROVISIONAL: what it makes of
 * other widths is unmeasured). A structure of another size is refused.
 */
static BOOL set_minimized_metrics(DWORD size, const void *asked)
{
    uint32_t metrics[MINIMIZEDMETRICS_SIZE / 4];
    GuiCall call;

    if (size != MINIMIZEDMETRICS_SIZE || asked == NULL ||
        !process_copy_in(metrics, asked, sizeof(metrics)) || metrics[0] != MINIMIZEDMETRICS_SIZE) {
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpSettings);
    user32_desktop()->minimized_arrange = metrics[4];
    gui_gateway_leave(&call);

    return TRUE;
}

/*
 * SPIF_UPDATEINIFILE's: settings as text, with their signs, in a key of
 * Control Panel's, which the next session starts from.
 */
static void keep_numbers(const char *path, const char *const *names, const int32_t *values,
                         uint32_t count)
{
    Registry *registry = registry_machine();
    uint32_t key;

    if (registry_open(registry, REGISTRY_CURRENT_USER, path, true, &key, NULL) != RegistryOk) {
        return;
    }
    for (uint32_t index = 0; index < count; index++) {
        int32_t value = values[index];
        char text[1 + LIBK_DEC32_SIZE] = "-";
        char *digits = value < 0 ? text + 1 : text;

        libk_u32_to_dec(value < 0 ? 0U - (uint32_t) value : (uint32_t) value, digits);
        (void) registry_set(registry, key, names[index], REGISTRY_TYPE_SZ, (const uint8_t *) text,
                            (uint32_t) strlen(text) + 1U);
    }
    (void) registry_close(registry, key);
    registry_keep_changed();
}

/* The mouse's go into the Mouse key, and nothing into WIN.INI (Q112SETM f1, f3). */
static void keep_mouse(const GuiPointerSpeed *speed)
{
    static const char *const names[3] = {"MouseThreshold1", "MouseThreshold2", "MouseSpeed"};
    const int32_t values[3] = {(int16_t) speed->thresholds[0], (int16_t) speed->thresholds[1],
                               (int16_t) speed->speed};

    keep_numbers(MOUSE_KEY, names, values, 3);
}

/*
 * SPI_SETMOUSE: how much further than its counts a quick move takes the
 * pointer, two thresholds and a speed, of which Windows 95 keeps the low 16
 * bits; uiParam plays no part (Q112SETM value, param). Three INTs that cannot
 * be read are refused (PROVISIONAL).
 */
static BOOL set_mouse(const void *asked, DWORD flags)
{
    int32_t values[3];
    GuiPointerSpeed speed;
    GuiCall call;

    if (asked == NULL || !process_copy_in(values, asked, sizeof(values))) {
        return FALSE;
    }
    speed.thresholds[0] = (uint16_t) values[0];
    speed.thresholds[1] = (uint16_t) values[1];
    speed.speed = (uint16_t) values[2];

    gui_gateway_enter(&call, GuiOpSettings);
    user32_desktop()->pointer.speed = speed;
    gui_gateway_leave(&call);

    if ((flags & SPIF_UPDATEINIFILE) != 0) {
        keep_mouse(&speed);
    }

    return TRUE;
}

/*
 * SPI_SETWHEELSCROLLLINES: how many lines a notch of the wheel scrolls, in
 * uiParam, 0 for none and 0xFFFFFFFF for a page; pvParam plays no part. Kept
 * as Windows NT 4.0 keeps it (PROVISIONAL), a page as -1.
 */
static BOOL set_wheel_lines(DWORD lines, DWORD flags)
{
    static const char *const names[1] = {"WheelScrollLines"};
    const int32_t values[1] = {(int32_t) lines};
    GuiCall call;

    gui_gateway_enter(&call, GuiOpSettings);
    user32_desktop()->wheel_lines = lines;
    gui_gateway_leave(&call);

    if ((flags & SPIF_UPDATEINIFILE) != 0) {
        keep_numbers(DESKTOP_KEY, names, values, 1);
    }

    return TRUE;
}

/*
 * Only actions that read are answered, and those that set the mouse, the wheel, the work area, the
 * minimized metrics, the double-click time and the desktop's pictures; any other that would change
 * a setting
 * is refused (PROVISIONAL). SPI_GETDRAGFULLWINDOWS, which Windows 95
 * without its Plus! pack lacks, writes 0 and is refused all the same (Q31DLGX, spi).
 */
/*
 * WM_SETTINGCHANGE, sent during the call to every top-level window of every
 * thread and process, hidden, disabled, minimized and owned ones too, and to
 * no child, one at a time, each answered before the next: a busy thread's
 * holds the call up (Q95SPI busy: 2.4 s). wParam is the action, lParam the
 * text at @p text_offset in USER32's code: "Windows" (Q95SPI rx), or
 * "Desktop" for the wallpaper (Q100WINI paint1).
 */
static void tell_settings(uint32_t action, uint32_t text_offset)
{
    GuiWindows *windows = &user32_desktop()->windows;
    const SysDllImage *user32 = system_dll_named("USER32.dll");
    uint32_t text = user32 != NULL ? sysdll_image_user_code_address(user32, text_offset) : 0;
    const GuiWindow *window;
    GuiWindowList list;
    GuiCall call;

    gui_gateway_enter(&call, GuiOpSendMessage);

    gui_window_list_start(windows, &list);
    for (uint32_t depth = 0; (window = gui_window_at_depth(windows, depth)) != NULL; depth++) {
        if (window->parent == 0 && window->owner_tid != 0) {
            gui_window_list_add(windows, &list, window);
        }
    }
    for (uint32_t index = 0; index < list.count; index++) {
        uint32_t answer = 0;

        window = gui_window_list_at(windows, &list, index);
        if (window == NULL) {
            continue;
        }
        if (window->owner_tid == call.context.tid) {
            (void) user32_send(&call, window->hwnd, WM_SETTINGCHANGE, action, text, &answer);
        } else {
            (void) user32_send_between(&call, window, WM_SETTINGCHANGE, action, text, 0, false, 0,
                                       &answer);
        }
    }

    gui_gateway_leave(&call);
}

/*
 * SPI_SETDOUBLECLICKTIME: the time GetDoubleClickTime answers and double
 * clicks are told by (Q95SPI dc). SPIF_UPDATEINIFILE writes nothing
 * (PROVISIONAL: Q95SPI's speed lines read no change either way).
 */
static BOOL set_double_click_time(DWORD milliseconds)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpSettings);
    gui_set_double_click_time(milliseconds);
    gui_gateway_leave(&call);

    return TRUE;
}

BOOL WINAPI u32_SystemParametersInfoA(DWORD uiAction, DWORD uiParam, void *pvParam, DWORD fWinIni)
{
    GuiCall call;
    static uint8_t answer[NONCLIENTMETRICS_SIZE];
    BOOL answered = FALSE;

    if (uiAction == SPI_SETWORKAREA || uiAction == SPI_SETDOUBLECLICKTIME) {
        BOOL set =
            uiAction == SPI_SETWORKAREA ? set_work_area(pvParam) : set_double_click_time(uiParam);

        /*
         * The work area is told of with SPIF_SENDCHANGE; the double-click
         * time only with SPIF_UPDATEINIFILE as well (Q95SPI was, dcs, dc).
         */
        uint32_t tells =
            uiAction == SPI_SETWORKAREA ? SPIF_SENDCHANGE : SPIF_SENDCHANGE | SPIF_UPDATEINIFILE;

        if (set && (fWinIni & tells) == tells) {
            tell_settings(uiAction, USER32_CODE_SETTINGS_TEXT);
        }
        return set;
    }
    /*
     * Told of only with SPIF_UPDATEINIFILE as well, as the double-click time
     * is (Q112SETM f0 to f3).
     */
    if (uiAction == SPI_SETMOUSE) {
        BOOL set = set_mouse(pvParam, fWinIni);
        uint32_t tells = SPIF_SENDCHANGE | SPIF_UPDATEINIFILE;

        if (set && (fWinIni & tells) == tells) {
            tell_settings(uiAction, USER32_CODE_SETTINGS_TEXT);
        }
        return set;
    }
    /* Told of as the other settings of its key are, the wallpaper's among them (PROVISIONAL). */
    if (uiAction == SPI_SETWHEELSCROLLLINES) {
        BOOL set = set_wheel_lines(uiParam, fWinIni);
        uint32_t tells = SPIF_SENDCHANGE | SPIF_UPDATEINIFILE;

        if (set && (fWinIni & tells) == tells) {
            tell_settings(uiAction, USER32_CODE_DESKTOP_TEXT);
        }
        return set;
    }
    if (uiAction == SPI_SETMINIMIZEDMETRICS) {
        return set_minimized_metrics(uiParam, pvParam);
    }
    /*
     * The wallpaper, told of only with SPIF_UPDATEINIFILE as well
     * (Q100WALL send, Q100WINI upd and paint1). uiParam plays no part:
     * Paint passes whether it tiles there (Q100WINI ui1).
     */
    if (uiAction == SPI_SETDESKPATTERN) {
        BOOL set = user32_set_pattern((const char *) pvParam, fWinIni) ? TRUE : FALSE;
        uint32_t tells = SPIF_SENDCHANGE | SPIF_UPDATEINIFILE;

        if (set && (fWinIni & tells) == tells) {
            tell_settings(uiAction, USER32_CODE_DESKTOP_TEXT);
        }
        return set;
    }
    if (uiAction == SPI_SETDESKWALLPAPER) {
        BOOL set = user32_set_wallpaper((const char *) pvParam, fWinIni) ? TRUE : FALSE;
        uint32_t tells = SPIF_SENDCHANGE | SPIF_UPDATEINIFILE;

        if (set && (fWinIni & tells) == tells) {
            tell_settings(uiAction, USER32_CODE_DESKTOP_TEXT);
        }
        return set;
    }

    gui_gateway_enter(&call, GuiOpQuery);

    if (uiAction == SPI_GETDRAGFULLWINDOWS) {
        uint32_t none = 0;

        (void) process_copy_out(pvParam, &none, sizeof(none));
        gui_gateway_leave(&call);
        return FALSE;
    }

    uint32_t size = parameter(uiAction, uiParam, answer);

    if (size != 0 && process_copy_out(pvParam, answer, size)) {
        answered = uiAction == SPI_GETICONTITLELOGFONT ? ICON_TITLE_ANSWER : TRUE;
    }

    gui_gateway_leave(&call);

    return answered;
}
