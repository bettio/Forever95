/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "gui_ops.h"

#define ALL_CLASSES                                                                                \
    (GuiClassSyncQuery | GuiClassSyncMutation | GuiClassAsyncPost | GuiClassBlockingWait |         \
     GuiClassClientCallback)

/* Each operation is named once and claims at least one class, and only those. */
static void test_table(void)
{
    for (uint32_t op = 0; op < GuiOpCount; op++) {
        char what[128];
        uint32_t classes = gui_op_classes((gui_op_t) op);

        snprintf(what, sizeof(what), "%s has a class", gui_op_name((gui_op_t) op));
        host_expect(what, classes != 0 && (classes & ~ALL_CLASSES) == 0);

        for (uint32_t other = op + 1; other < GuiOpCount; other++) {
            snprintf(what, sizeof(what), "%s is named once", gui_op_name((gui_op_t) op));
            host_expect(what,
                        strcmp(gui_op_name((gui_op_t) op), gui_op_name((gui_op_t) other)) != 0);
        }
    }

    host_expect_string("past the end has no name", gui_op_name(GuiOpCount), "GuiOpUnknown");
    host_expect_u32("past the end has no class", gui_op_classes(GuiOpCount), 0);
}

/*
 * Only GetMessageA and DefWindowProcA's modal loops, which wait for the
 * mouse while a window is moved, sized or its caption button held (ADR-095),
 * may block; the operations that run program code are the ones Windows 95
 * was seen calling a window procedure from (Q01, Q03, Q15).
 */
static void test_classes(void)
{
    for (uint32_t op = 0; op < GuiOpCount; op++) {
        char what[128];

        snprintf(what, sizeof(what), "%s blocks only if it is GetMessage or a modal loop",
                 gui_op_name((gui_op_t) op));
        host_expect(what, gui_op_may_block((gui_op_t) op) ==
                              (op == GuiOpGetMessage || op == GuiOpTrack || op == GuiOpMessageBox ||
                               op == GuiOpDialogBox));
    }
    host_expect("a modal loop calls back", gui_op_may_call_back(GuiOpTrack));
    host_expect("a message box's loop calls back", gui_op_may_call_back(GuiOpMessageBox));
    host_expect("a modal dialog's loop calls back", gui_op_may_call_back(GuiOpDialogBox));

    host_expect("CreateWindowEx calls back", gui_op_may_call_back(GuiOpCreateWindow));
    host_expect("ShowWindow calls back", gui_op_may_call_back(GuiOpShowWindow));
    host_expect("UpdateWindow calls back", gui_op_may_call_back(GuiOpUpdateWindow));
    host_expect("DestroyWindow calls back", gui_op_may_call_back(GuiOpDestroyWindow));
    host_expect("BeginPaint calls back", gui_op_may_call_back(GuiOpBeginPaint));
    host_expect("GetMessage calls back, to deliver what another thread left",
                gui_op_may_call_back(GuiOpGetMessage));
    host_expect("DefWindowProc calls back", gui_op_may_call_back(GuiOpDefWindowProc));
    host_expect("a query does not", !gui_op_may_call_back(GuiOpGetClientRect));
    host_expect("a post does not", !gui_op_may_call_back(GuiOpPostMessage));
    host_expect("resolving a dispatch does not: USER32 calls the procedure itself",
                !gui_op_may_call_back(GuiOpDispatchTarget));
    host_expect("a post is asynchronous", gui_op_classes(GuiOpPostMessage) == GuiClassAsyncPost);
}

void test_gui_ops(void)
{
    test_table();
    test_classes();
}
