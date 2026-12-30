/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GDI's MulDiv: its rounding, and what it answers when an int cannot hold the
 * quotient or there is none.
 */
#include "kit.h"

const char w16_name[] = "W16MULDV";

int w16_main(void)
{
    static const int cases[][3] = {
        {1, 1, 0},           {-1, 1, 0},      {0, 1, 0},       {-1, -1, 0},
        {30000, 30000, 1},   {-30000, 30000, 1}, {30000, 30000, -1}, {-30000, -30000, 1},
        {7, 1, 2},           {-7, 1, 2},      {7, 1, -2},      {7, 3, 4},
        {-7, 3, 4},          {32767, 3, 3},   {-32767, 1, 1},  {32767, 32767, 32767},
        {5, 1, 3},           {-5, 1, 3}};
    int index;

    for (index = 0; index < sizeof(cases) / sizeof(cases[0]); index++) {
        w16_line("muldiv");
        w16_dec("a", cases[index][0]);
        w16_dec("b", cases[index][1]);
        w16_dec("c", cases[index][2]);
        w16_dec("is", MulDiv(cases[index][0], cases[index][1], cases[index][2]));
        w16_flush();
    }
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
