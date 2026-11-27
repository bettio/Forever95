/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's code, not kernel code. It is
 * built by a different compiler for a different target and keeps the Windows
 * spelling of the API it calls.
 */

#include "views.h"

BOOL views_register(HINSTANCE instance)
{
    return views_register_lists(instance) && views_register_headers(instance) &&
           views_register_tabs(instance) && views_register_tips(instance) &&
           views_register_status(instance) && views_register_toolbar(instance);
}
