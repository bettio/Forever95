/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links a normal C runtime.
 */

#include "TEST.H"

#include <stdlib.h>

int main(void)
{
    char *comspec = getenv("COMSPEC");
    char *missing = getenv("W95T_NO_SUCH_VAR_12345");

    test_begin("C05ENV");
    test_check(comspec != NULL, "comspec_present");
    test_check(missing == NULL, "missing_is_null");
    if (comspec != NULL) {
        test_note("comspec", comspec);
    }
    return test_finish();
}
