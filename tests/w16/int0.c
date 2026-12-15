/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A divide by zero with INT 0 set to a handler of the program's own through
 * INT 21h's 25h (ADR-297): the handler is entered before the fault table,
 * IP at the DIV and CS the program's, and goes on past it, the quotient as
 * it was. With INT 0 put back, the white box asks again, and its Ignore goes
 * on past the second.
 */
#include "kit.h"

const char w16_name[] = "W16INT0";

/* int0h.asm's. */
void int0_hook(void);
void int0_unhook(void);
WORD int0_divide(WORD dividend, WORD divisor);
WORD int0_at(void);
WORD int0_entries(void);
WORD int0_frame_ip(void);
WORD int0_frame_cs(void);
WORD int0_cs(void);
#pragma aux int0_cs = "mov ax, cs" value[ax];

int w16_main(void)
{
    WORD quotient;

    int0_hook();
    quotient = int0_divide(5, 0);
    w16_line("handled");
    w16_dec("entries", int0_entries());
    w16_dec("at_div", int0_frame_ip() == int0_at());
    w16_dec("same_cs", int0_frame_cs() == int0_cs());
    w16_hex("quotient", quotient, 4);
    w16_flush();
    int0_unhook();
    quotient = int0_divide(7, 0);
    w16_line("put_back");
    w16_dec("entries", int0_entries());
    w16_hex("quotient", quotient, 4);
    w16_flush();

    return 30;
}
