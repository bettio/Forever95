/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A divide error in a 16-bit program's own code. Windows 95 shows its
 * system-modal box here (W2); W16HOST.EXE ends the task with the fault's
 * exception until the fault table is built (PROVISIONAL: G3c).
 */
#include "kit.h"

const char w16_name[] = "W16FAULT";

int fault_divide(int dividend, int divisor);
#pragma aux fault_divide = "cwd" "idiv bx" parm[ax][bx] value[ax] modify[dx];

int w16_main(void)
{
    int quotient;

    w16_line("dividing");
    w16_flush();
    quotient = fault_divide(1, 0);
    w16_line("returned");
    w16_dec("quotient", quotient);
    w16_flush();
    return 18;
}
