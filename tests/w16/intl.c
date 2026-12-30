/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The country's settings as 16-bit programs read them, WIN.INI's [intl]: every
 * name of Windows 3.1's, as a text and as a number, by WIN.INI's own name
 * too; and a name that is none.
 */
#include "kit.h"

const char w16_name[] = "W16INTL";

int w16_main(void)
{
    static const char *const names[] = {
        "iCountry", "iCurrDigits", "iCurrency", "iDate",      "iDigits",   "iLZero",
        "iMeasure", "iNegCurr",    "iTime",     "iTLZero",    "s1159",     "s2359",
        "sCountry", "sCurrency",   "sDate",     "sDecimal",   "sLanguage", "sList",
        "sLongDate", "sShortDate", "sThousand", "sTime",      "sNothing"};
    char text[60];
    int index;

    for (index = 0; index < sizeof(names) / sizeof(names[0]); index++) {
        w16_line("intl");
        w16_text("name", names[index]);
        w16_dec("length", GetProfileString("intl", names[index], "none", text, sizeof(text)));
        w16_text("is", text);
        w16_dec("number", GetProfileInt("INTL", names[index], 77));
        GetPrivateProfileString("intl", names[index], "none", text, sizeof(text), "WIN.INI");
        w16_text("file", text);
        w16_flush();
    }
    w16_line("end");
    w16_dec("short", GetProfileString("intl", "sCountry", "", text, 5));
    w16_text("is", text);
    w16_flush();

    return 0;
}
