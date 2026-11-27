/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What SHELL32 tells the shell itself (ADR-228): a folder to open and a change
 * SHChangeNotify was told of, each a WM_COPYDATA sent to the window of class
 * Progman, the desktop of Explorer's shell, in whatever process it is, as the
 * tray protocol reaches Shell_TrayWnd (ADR-217). With no such window nothing is
 * sent.
 */

#include "shell32.h"

#include "gui_gateway.h"
#include "user32_internal.h"

#define DESKTOP_CLASS "Progman"

bool shell32_tell_shell(uint32_t kind, const void *bytes, uint32_t size)
{
    GuiCall call;
    uint32_t answer = 0;
    bool sent = false;

    gui_gateway_enter(&call, GuiOpSendMessage);

    uint32_t desktop = user32_find_class_window(DESKTOP_CLASS);

    if (desktop != 0) {
        sent = user32_send_copydata(&call, desktop, 0, kind, bytes, size, &answer);
    }

    gui_gateway_leave(&call);

    return sent && answer != 0;
}
