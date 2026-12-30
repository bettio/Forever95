/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The country's settings, which a 16-bit program reads in WIN.INI's [intl]:
 * Windows always has them there. Forever95 starts with an empty WIN.INI, so
 * what that lacks comes from KERNEL32's locale, whose names are these in
 * another form (run.w16_intl). A program's own default is for names that are
 * none of Windows'.
 */

#include "w16_win32.h"

#define LOCALE_USER_DEFAULT 0x0400U

typedef struct
{
    const char *name;
    DWORD type;
} Setting;

static const Setting settings[] = {
    {"iCountry", 0x0005},  {"sCountry", 0x0006},  {"sLanguage", 0x0003},   {"sList", 0x000C},
    {"iMeasure", 0x000D},  {"sDecimal", 0x000E},  {"sThousand", 0x000F},   {"iDigits", 0x0011},
    {"iLZero", 0x0012},    {"sCurrency", 0x0014}, {"iCurrDigits", 0x0019}, {"iCurrency", 0x001B},
    {"iNegCurr", 0x001C},  {"sDate", 0x001D},     {"sTime", 0x001E},       {"sShortDate", 0x001F},
    {"sLongDate", 0x0020}, {"iDate", 0x0021},     {"iTime", 0x0023},       {"iTLZero", 0x0025},
    {"s1159", 0x0028},     {"s2359", 0x0029},
};

/* Whether @p file, NULL for the one GetProfileString reads, is WIN.INI. */
static bool is_win_ini(const char *file)
{
    const char *base = file;

    for (; file != NULL && *file != '\0'; file++) {
        if (*file == '\\' || *file == ':' || *file == '/') {
            base = file + 1;
        }
    }

    return base == NULL || lstrcmpiA(base, "WIN.INI") == 0;
}

bool w16_country_setting(const char *file, const char *section, const char *key, char *out,
                         uint32_t size)
{
    if (section == NULL || key == NULL || !is_win_ini(file) || lstrcmpiA(section, "intl") != 0) {
        return false;
    }
    for (uint32_t at = 0; at < sizeof(settings) / sizeof(settings[0]); at++) {
        if (lstrcmpiA(key, settings[at].name) != 0) {
            continue;
        }
        return GetLocaleInfoA(LOCALE_USER_DEFAULT, settings[at].type, out, (int) size) != 0;
    }

    return false;
}
