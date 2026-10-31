/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _LOCALE_H_
#define _LOCALE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The one locale this kernel has: U.S. English, as Windows 95 answers for it
 * (Q25NLS). Pure, so the host holds it to that trace.
 */

#define LOCALE_NOUSEROVERRIDE 0x80000000U

#define DATE_SHORTDATE 0x00000001U
#define DATE_LONGDATE 0x00000002U

#define TIME_NOMINUTESORSECONDS 0x00000001U
#define TIME_NOSECONDS 0x00000002U
#define TIME_NOTIMEMARKER 0x00000004U
#define TIME_FORCE24HOURFORMAT 0x00000008U

/* The fields of a SYSTEMTIME the formats read; the weekday is worked out. */
typedef struct LocaleTime
{
    uint16_t year;
    uint16_t month;
    uint16_t day;
    uint16_t hour;
    uint16_t minute;
    uint16_t second;
} LocaleTime;

typedef enum
{
    LocaleFormatOk,
    LocaleFormatBadFlags,
    LocaleFormatBadTime
} locale_format_t;

/**
 * @brief Whether a locale ID names U.S. English: the user's and the system's
 * defaults, the neutral locale, and 0x0409 itself
 */
bool locale_known(uint32_t lcid);

/**
 * @brief The value GetLocaleInfoA gives for a type, or NULL for one Windows 95
 * does not have
 *
 * @param lctype The type, with LOCALE_NOUSEROVERRIDE already taken off
 * @param[out] size_out The bytes the answer takes, its NULs included, or NULL
 */
const char *locale_value(uint32_t lctype, uint32_t *size_out);

/**
 * @brief GetDateFormatA's text
 *
 * Writes at most @p capacity bytes, the terminating NUL included, and gives
 * the whole length without the NUL either way, as snprintf does.
 *
 * @param picture The program's picture, or NULL for the flags' format
 */
locale_format_t locale_format_date(const LocaleTime *time, uint32_t flags, const char *picture,
                                   char *out, uint32_t capacity, uint32_t *length_out);

/**
 * @brief GetTimeFormatA's text, written as locale_format_date writes
 */
locale_format_t locale_format_time(const LocaleTime *time, uint32_t flags, const char *picture,
                                   char *out, uint32_t capacity, uint32_t *length_out);

#ifdef __cplusplus
}
#endif

#endif /* _LOCALE_H_ */
