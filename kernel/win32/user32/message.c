/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_gateway.h"
#include "panic.h"
#include "process.h"

/*
 * Nothing is translated until there is a keyboard: TranslateMessage makes a
 * WM_CHAR only from a WM_KEYDOWN, and none is ever retrieved yet.
 */
BOOL WINAPI u32_TranslateMessage(const MSG *lpMsg)
{
    GuiCall call;
    MSG message;
    BOOL translated = FALSE;

    gui_gateway_enter(&call, GuiOpTranslateMessage);
    (void) process_copy_in(&message, lpMsg, sizeof(message));
    gui_gateway_leave(&call);

    return translated;
}

void user32_class_probe(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpClassProbe);
    gui_gateway_block(&call);
    panic("a GUI query blocked and the gateway let it");
}
