/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A CATCHBUF's nine words, each held to the register it is said to keep, and
 * a buffer that the program fills by itself and throws to.
 */
#include "kit.h"

const char w16_name[] = "W16CBUF";

void catch_known(WORD *buffer, WORD *known);
WORD throw_made(WORD *buffer);

int w16_main(void)
{
    static WORD buffer[10];
    static WORD known[6];
    int index;

    for (index = 0; index < 10; index++) {
        buffer[index] = (WORD) (0xEE00 + index);
    }
    catch_known(buffer, known);
    w16_line("buffer");
    w16_dec("ip", buffer[0] == known[0]);
    w16_dec("cs", buffer[1] == known[1]);
    w16_dec("sp_below", known[2] - buffer[2]);
    w16_dec("bp", buffer[3] == known[3]);
    w16_hex("si", buffer[4], 4);
    w16_hex("di", buffer[5], 4);
    w16_dec("ds", buffer[6] == known[4]);
    w16_hex("kept", buffer[7], 4);
    w16_dec("ss", buffer[8] == known[5]);
    w16_hex("past", buffer[9], 4);
    w16_flush();
    w16_line("made");
    w16_dec("answer", throw_made(buffer));
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
