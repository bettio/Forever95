/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_ops.h"

#include <stddef.h>

#define GUI_OP_NAME(op, classes) #op,
#define GUI_OP_CLASSES(op, classes) (classes),

static const char *const names[] = {GUI_OPS(GUI_OP_NAME)};
static const uint32_t classes[] = {GUI_OPS(GUI_OP_CLASSES)};

const char *gui_op_name(gui_op_t op)
{
    return op < GuiOpCount ? names[op] : "GuiOpUnknown";
}

uint32_t gui_op_classes(gui_op_t op)
{
    return op < GuiOpCount ? classes[op] : 0;
}

bool gui_op_may_block(gui_op_t op)
{
    return (gui_op_classes(op) & GuiClassBlockingWait) != 0;
}

bool gui_op_may_call_back(gui_op_t op)
{
    return (gui_op_classes(op) & GuiClassClientCallback) != 0;
}
