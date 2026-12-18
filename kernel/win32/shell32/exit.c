/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

/*
 * SHELL32 #60 ExitWindowsDialog, which Windows 95 exports by ordinal only: the
 * Shut Down box TASKMAN's File > Shutdown Windows opens (ADR-203). The screen
 * is dimmed behind it by a window of the caller's, its "fake desktop", and the
 * box is over it; both are as Q80RISK measured them ("80R:" below). What the
 * box says is this system's own.
 */

#include "shell32.h"

#include "gdi32_internal.h"
#include "gui_class.h"
#include "gui_frame.h"
#include "gui_gateway.h"
#include "gui_window.h"
#include "init_services.h"
#include "libk.h"
#include "system_dlls.h"
#include "thread.h"
#include "user32.h"
#include "user32_internal.h"
#include "user_startup.h"

#define FAKE_DESKTOP_CLASS "FakeDesktopWClass"
#define FAKE_DESKTOP_EX_STYLE 0x00000088U

#define EXIT_CAPTION "Shut Down"
#define EXIT_QUESTION "Choose what happens next:"
#define EXIT_SHUT_DOWN "&Shut down this computer"
#define EXIT_RESTART "&Restart this computer"
#define EXIT_DOS "Restart this computer in &MS-DOS mode"
#define EXIT_LOG_OFF "&Close all programs and start a fresh session again"

#define ID_LABEL 0xFFFFU
#define ID_SHUT_DOWN 14336U
#define ID_RESTART 14337U
#define ID_LOG_OFF 14338U
#define ID_DOS 14339U
#define ID_HELP 9U

/* The template's style, and the box's own extended style: topmost (80R:89). */
#define EXIT_STYLE 0x80C800C4U
#define EXIT_EX_STYLE 0x00010109U
#define SS_ICON 0x0003U
#define WS_GROUP 0x00020000U
#define WS_TABSTOP 0x00010000U
#define BS_AUTORADIOBUTTON 0x0009U
/* The picture's control, whose text is 0xFF and the number 136 as on Windows 95 (80R:100). */
#define EXIT_ICON_TITLE "\xFF\x88"
#define EXIT_ICON_ITEM 5U
/* IDI_WINLOGO: the box's own picture is Windows 95's. */
#define EXIT_ICON "#32517"

#define BM_GETCHECK 0x00F0U
#define BM_SETCHECK 0x00F1U

/* The halftone the screen is dimmed with, and its raster operation, DPna. */
static const uint8_t dimming[GFX_PATTERN_SIZE] = {0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA};
#define DIMMING_ROP 0x000A0329U

#define EWX_LOGOFF 0x0000U
#define EWX_SHUTDOWN 0x0001U
#define EWX_REBOOT 0x0002U

/* What the session is to end in, chosen as Yes was pressed. */
typedef struct ExitChoice
{
    uint32_t flags;
    bool dos;
} ExitChoice;

/* A fake desktop of any process's: while one is up, no other box opens (80R:109). */
static bool fake_desktop_up(void)
{
    GuiWindows *windows = &user32_desktop()->windows;

    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *window = gui_window_at_depth(windows, depth);

        if (window == NULL) {
            return false;
        }

        const GuiClass *window_class =
            gui_class_find_atom(&user32_desktop()->classes, window->owner_pid, window->class_atom,
                                window->class_instance);

        if (window_class != NULL && libk_strcasecmp(window_class->name, FAKE_DESKTOP_CLASS) == 0) {
            return true;
        }
    }
}

/*
 * The fake desktop's class, as SHELL32 registers it for the caller: no
 * background, the arrow, and a procedure that draws nothing, which is
 * DefWindowProcA's (PROVISIONAL: Windows 95's own also closes it when the
 * activation leaves for a window it does not own). A second registration
 * finds it there.
 */
static void register_fake_desktop(const GuiCall *call)
{
    GuiClass entry;
    uint32_t procedure = 0;
    const SysDllImage *user32 = system_dll_named("USER32.DLL");

    if (user32 == NULL || !system_dll_export(user32, "DefWindowProcA", &procedure)) {
        return;
    }
    memset(&entry, 0, sizeof(entry));
    entry.wndproc = procedure;
    entry.instance = SHELL32_IMAGE_BASE;
    entry.cursor = gui_cursor_system(GUI_IDC_ARROW);
    (void) gui_class_register(&user32_desktop()->classes, call->context.pid, FAKE_DESKTOP_CLASS,
                              &entry);
}

/*
 * The fake desktop covers the screen, topmost, and is shown, brought to the
 * front and dimmed with every other pixel black (80R:88: 0x9C000000 once
 * the box disables it, 0x88).
 */
static uint32_t fake_desktop(GuiCall *call)
{
    register_fake_desktop(call);

    User32Create request = {
        .ex_style = FAKE_DESKTOP_EX_STYLE,
        .window_class = gui_class_find(&user32_desktop()->classes, call->context.pid,
                                       FAKE_DESKTOP_CLASS, SHELL32_IMAGE_BASE),
        .style = WS_POPUP,
        .x = 0,
        .y = 0,
        .width = GUI_SCREEN_WIDTH,
        .height = GUI_SCREEN_HEIGHT,
        .instance = SHELL32_IMAGE_BASE,
        .name = "",
        .class_name = FAKE_DESKTOP_CLASS,
    };
    uint32_t fake = user32_create_window(call, &request);

    if (fake == 0) {
        return 0;
    }
    user32_show(call, fake);
    if (user32_desktop()->active != fake) {
        user32_activate(call, fake, WA_ACTIVE);
    }

    uint32_t hdc = user32_window_dc(call, fake);
    GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);

    if (dc != NULL) {
        RECT screen = {0, 0, GUI_SCREEN_WIDTH, GUI_SCREEN_HEIGHT};

        gdi32_pattern_blit(dc, screen, dimming, DIMMING_ROP);
    }
    if (hdc != 0) {
        user32_end_paint(call, hdc);
    }

    return fake;
}

/* The first radio button checked, so a tab stop too (80R:93-99). */
static void exit_made(const GuiCall *call, uint32_t box, void *context)
{
    (void) context;
    (void) user32_send(call, user32_dialog_item(box, ID_SHUT_DOWN), BM_SETCHECK, 1, 0, NULL);
}

static bool checked(const GuiCall *call, uint32_t box, uint32_t id)
{
    uint32_t state = 0;

    (void) user32_send(call, user32_dialog_item(box, id), BM_GETCHECK, 0, 0, &state);

    return state != 0;
}

/*
 * Yes ends the session as the button checked says: shut down, restart, or log
 * off; Restart with Shift held starts the shell again, which is a log off here
 * (PROVISIONAL: nothing here presses it with Shift held), and MS-DOS mode
 * restarts the machine: into DOS when F95 started the kernel from it
 * (ADR-450), as a plain restart otherwise, there being no MS-DOS to go to
 * (ADR-203). Help does nothing (PROVISIONAL: help files are not read).
 */
static bool exit_command(const GuiCall *call, uint32_t box, uint32_t id, uint32_t code,
                         void *context)
{
    ExitChoice *choice = context;
    bool shift = (user32_desktop()->key_state[VK_SHIFT] & GUI_KEY_DOWN) != 0;

    (void) code;

    if (id == ID_HELP) {
        return true;
    }
    if (id != IDOK) {
        return false;
    }

    choice->flags = EWX_SHUTDOWN;
    if (checked(call, box, ID_RESTART)) {
        choice->flags = shift ? EWX_LOGOFF : EWX_REBOOT;
    } else if (checked(call, box, ID_DOS)) {
        choice->flags = EWX_REBOOT;
        choice->dos = true;
    } else if (checked(call, box, ID_LOG_OFF)) {
        choice->flags = EWX_LOGOFF;
    }
    user32_box_end(box, IDOK);

    return true;
}

static const User32BoxHandler exit_handler = {exit_made, exit_command, NULL, NULL};

/*
 * A call made while a fake desktop is up answers 0 at once (80R:109). The box
 * is centred over the fake desktop that owns it, the first radio button
 * checked and focused, Yes its default (80R:89-108). Cancelled, it hides the
 * fake desktop and answers 0x10, with the last error 0 (80R:110-112); the fake
 * desktop, which Windows 95 closes as the activation leaves it, is gone with
 * the call. Yes ends the session with the fake desktop still up; should a
 * window not let it end, the fake desktop goes and the call answers 1
 * (PROVISIONAL). hwndOwner is not looked at.
 */
DWORD WINAPI sh32_ExitWindowsDialog(DWORD hwndOwner)
{
    ExitChoice choice = {EWX_SHUTDOWN, false};
    GuiCall call;
    uint32_t fake = 0;
    uint32_t answer = 0;

    (void) hwndOwner;

    gui_gateway_enter(&call, GuiOpMessageBox);

    if (!fake_desktop_up()) {
        fake = fake_desktop(&call);
    }
    if (fake != 0) {
        /* The box, in dialog units of MS Sans Serif 8. */
        const User32BoxItem items[] = {
            {"STATIC", ID_LABEL, 38, 11, 151, 10, WS_GROUP, EXIT_QUESTION, 0},
            {"BUTTON", ID_SHUT_DOWN, 38, 27, 155, 10, BS_AUTORADIOBUTTON, EXIT_SHUT_DOWN, 0},
            {"BUTTON", ID_RESTART, 38, 40, 155, 10, BS_AUTORADIOBUTTON, EXIT_RESTART, 0},
            {"BUTTON", ID_DOS, 38, 53, 175, 10, BS_AUTORADIOBUTTON, EXIT_DOS, 0},
            {"BUTTON", ID_LOG_OFF, 38, 66, 175, 10, BS_AUTORADIOBUTTON, EXIT_LOG_OFF, 0},
            {"STATIC", ID_LABEL, 7, 11, 18, 20, SS_ICON, EXIT_ICON_TITLE, 0},
            {"BUTTON", IDOK, 56, 99, 52, 14, WS_TABSTOP | BS_DEFPUSHBUTTON, "&Yes", 0},
            {"BUTTON", IDCANCEL, 112, 99, 52, 14, WS_TABSTOP, "&No", 0},
            {"BUTTON", ID_HELP, 168, 99, 52, 14, WS_TABSTOP, "&Help", 0},
        };
        User32Box layout = {
            .caption = EXIT_CAPTION,
            .cx = 227,
            .cy = 121,
            .centred = true,
            .style = EXIT_STYLE,
            .ex_style = EXIT_EX_STYLE,
            .items = items,
            .count = (uint32_t) (sizeof(items) / sizeof(items[0])),
            .icon_item = EXIT_ICON_ITEM,
            .icon = user32_static_icon(&call, 0, EXIT_ICON),
            .default_id = IDOK,
            .focus_id = ID_SHUT_DOWN,
            .handler = &exit_handler,
            .context = &choice,
        };

        answer = user32_system_box(&call, fake, &layout);
    }

    gui_gateway_leave(&call);

    if (fake == 0) {
        return 0;
    }
    if (answer == IDOK && (choice.dos && init_services_dos_start()
                               ? user32_exit_windows_as(choice.flags, INIT_SESSION_RESTART_DOS)
                               : user32_exit_windows(choice.flags))) {
        return 1;
    }

    /* What hiding it answers is what the call answers when cancelled (PROVISIONAL). */
    answer = answer == IDOK ? 1U : (uint32_t) u32_ShowWindow(fake, SW_HIDE);
    (void) u32_DestroyWindow(fake);
    if (answer != 1U) {
        thread_set_last_error(0);
    }

    return answer;
}
