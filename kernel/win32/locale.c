/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "locale.h"

#include <stddef.h>

#include "calendar.h"
#include "libk.h"

#define LOCALE_NEUTRAL 0x0000U
#define LOCALE_USER_DEFAULT 0x0400U
#define LOCALE_EN_US 0x0409U
#define LOCALE_SYSTEM_DEFAULT 0x0800U

#define LOCALE_SCOUNTRY 0x0006U
#define LOCALE_S1159 0x0028U
#define LOCALE_S2359 0x0029U
#define LOCALE_SDAYNAME1 0x002AU
#define LOCALE_SABBREVDAYNAME1 0x0031U
#define LOCALE_SMONTHNAME1 0x0038U
#define LOCALE_SABBREVMONTHNAME1 0x0044U
#define LOCALE_SSHORTDATE 0x001FU
#define LOCALE_SLONGDATE 0x0020U
#define LOCALE_STIMEFORMAT 0x1003U

#define DATE_USE_ALT_CALENDAR 0x00000004U
#define DATE_FLAGS (DATE_SHORTDATE | DATE_LONGDATE | DATE_USE_ALT_CALENDAR | LOCALE_NOUSEROVERRIDE)
#define TIME_FLAGS                                                                                 \
    (TIME_NOMINUTESORSECONDS | TIME_NOSECONDS | TIME_NOTIMEMARKER | TIME_FORCE24HOURFORMAT |       \
     LOCALE_NOUSEROVERRIDE)

/* Literal text between two time fields, held back until the next field is known to be shown. */
#define PENDING_CAPACITY 64U

typedef struct LocaleEntry
{
    uint32_t lctype;
    const char *value;
} LocaleEntry;

/*
 * Sorted by type. The types Q25NLS asked about carry Windows 95's own
 * answers; the rest are U.S. English as Windows answers it elsewhere
 * (PROVISIONAL). Types Windows 95 refused, LOCALE_SYEARMONTH among them, are
 * absent. SCOUNTRY's answer was 15 for its 13 characters, so it takes a
 * second NUL.
 */
static const LocaleEntry entries[] = {
    {0x0001, "0409"},
    {0x0002, "English (United States)"},
    {0x0003, "enu"},
    {0x0004, "English"},
    {0x0005, "1"},
    {0x0006, "United States"},
    {0x0007, "USA"},
    {0x0008, "United States"},
    {0x0009, "0409"},
    {0x000A, "1"},
    {0x000B, "437"},
    {0x000C, ","},
    {0x000D, "1"},
    {0x000E, "."},
    {0x000F, ","},
    {0x0010, "3;0"},
    {0x0011, "2"},
    {0x0012, "1"},
    {0x0013, "0123456789"},
    {0x0014, "$"},
    {0x0015, "USD"},
    {0x0016, "."},
    {0x0017, ","},
    {0x0018, "3;0"},
    {0x0019, "2"},
    {0x001A, "2"},
    {0x001B, "0"},
    {0x001C, "0"},
    {0x001D, "/"},
    {0x001E, ":"},
    {0x001F, "M/d/yy"},
    {0x0020, "dddd, MMMM dd, yyyy"},
    {0x0021, "0"},
    {0x0022, "0"},
    {0x0023, "0"},
    {0x0024, "0"},
    {0x0025, "0"},
    {0x0026, "0"},
    {0x0027, "0"},
    {0x0028, "AM"},
    {0x0029, "PM"},
    {0x002A, "Monday"},
    {0x002B, "Tuesday"},
    {0x002C, "Wednesday"},
    {0x002D, "Thursday"},
    {0x002E, "Friday"},
    {0x002F, "Saturday"},
    {0x0030, "Sunday"},
    {0x0031, "Mon"},
    {0x0032, "Tue"},
    {0x0033, "Wed"},
    {0x0034, "Thu"},
    {0x0035, "Fri"},
    {0x0036, "Sat"},
    {0x0037, "Sun"},
    {0x0038, "January"},
    {0x0039, "February"},
    {0x003A, "March"},
    {0x003B, "April"},
    {0x003C, "May"},
    {0x003D, "June"},
    {0x003E, "July"},
    {0x003F, "August"},
    {0x0040, "September"},
    {0x0041, "October"},
    {0x0042, "November"},
    {0x0043, "December"},
    {0x0044, "Jan"},
    {0x0045, "Feb"},
    {0x0046, "Mar"},
    {0x0047, "Apr"},
    {0x0048, "May"},
    {0x0049, "Jun"},
    {0x004A, "Jul"},
    {0x004B, "Aug"},
    {0x004C, "Sep"},
    {0x004D, "Oct"},
    {0x004E, "Nov"},
    {0x004F, "Dec"},
    {0x0050, ""},
    {0x0051, "-"},
    {0x0052, "3"},
    {0x0053, "0"},
    {0x0054, "1"},
    {0x0055, "0"},
    {0x0056, "1"},
    {0x0057, "0"},
    {0x1001, "English"},
    {0x1002, "United States"},
    {0x1003, "h:mm:ss tt"},
    {0x1004, "1252"},
    {0x1005, "0"},
    {0x1009, "1"},
    {0x100B, "0"},
    {0x100C, "6"},
    {0x100D, "0"},
};

typedef struct Writer
{
    char *out;
    uint32_t capacity;
    uint32_t length;
} Writer;

bool locale_known(uint32_t lcid)
{
    return lcid == LOCALE_NEUTRAL || lcid == LOCALE_USER_DEFAULT || lcid == LOCALE_EN_US ||
           lcid == LOCALE_SYSTEM_DEFAULT;
}

const char *locale_value(uint32_t lctype, uint32_t *size_out)
{
    uint32_t low = 0;
    uint32_t high = (uint32_t) (sizeof(entries) / sizeof(entries[0]));

    while (low < high) {
        uint32_t middle = low + (high - low) / 2;

        if (entries[middle].lctype == lctype) {
            if (size_out != NULL) {
                *size_out = (uint32_t) strlen(entries[middle].value) +
                            (lctype == LOCALE_SCOUNTRY ? 2U : 1U);
            }
            return entries[middle].value;
        }
        if (entries[middle].lctype < lctype) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }

    return NULL;
}

static void put(Writer *writer, char value)
{
    if (writer->length + 1 < writer->capacity) {
        writer->out[writer->length] = value;
    }
    writer->length++;
}

static void put_text(Writer *writer, const char *text)
{
    for (; *text != '\0'; text++) {
        put(writer, *text);
    }
}

/* A number with at least @p digits digits. */
static void put_number(Writer *writer, uint32_t value, uint32_t digits)
{
    char reversed[10];
    uint32_t count = 0;

    do {
        reversed[count++] = (char) ('0' + value % 10U);
        value /= 10U;
    } while (value != 0 && count < sizeof(reversed));
    while (count < digits && count < sizeof(reversed)) {
        reversed[count++] = '0';
    }
    while (count != 0) {
        put(writer, reversed[--count]);
    }
}

static void finish(Writer *writer)
{
    if (writer->capacity != 0) {
        writer->out[writer->length < writer->capacity ? writer->length : writer->capacity - 1] =
            '\0';
    }
}

static uint32_t run_length(const char *text)
{
    uint32_t count = 1;

    while (text[count] == text[0]) {
        count++;
    }

    return count;
}

/*
 * Text in single quotes is copied as it is, and two quotes in a row inside
 * them are one quote (Q25NLS pic_word). Two outside are an empty quotation,
 * which Windows 95 wrote as nothing (pic_quote). Gives where the picture goes
 * on.
 */
static const char *put_quoted(Writer *writer, const char *text)
{
    for (text++; *text != '\0'; text++) {
        if (*text == '\'') {
            if (text[1] != '\'') {
                return text + 1;
            }
            text++;
        }
        put(writer, *text);
    }

    return text;
}

static uint32_t weekday_lctype(const LocaleTime *time, uint32_t first)
{
    uint32_t weekday = calendar_weekday(time->year, time->month, time->day);

    /* The names start on Monday; the calendar's weekdays on Sunday. */
    return first + (weekday + 6U) % 7U;
}

/*
 * d, M, y and g runs are fields and anything else is copied. A longer run
 * than a field has takes its longest form: Windows 95 wrote "yyy" as 1995
 * and "MMMMM" as August, and "y" alone as the year's last digit.
 */
static void format_date(Writer *writer, const LocaleTime *time, const char *picture)
{
    while (*picture != '\0') {
        char field = *picture;
        uint32_t count;

        if (field == '\'') {
            picture = put_quoted(writer, picture);
            continue;
        }
        if (field != 'd' && field != 'M' && field != 'y' && field != 'g') {
            put(writer, field);
            picture++;
            continue;
        }

        count = run_length(picture);
        picture += count;
        switch (field) {
        case 'd':
            if (count <= 2) {
                put_number(writer, time->day, count);
            } else {
                put_text(writer,
                         locale_value(weekday_lctype(time, count == 3 ? LOCALE_SABBREVDAYNAME1
                                                                      : LOCALE_SDAYNAME1),
                                      NULL));
            }
            break;

        case 'M':
            if (count <= 2) {
                put_number(writer, time->month, count);
            } else {
                put_text(writer,
                         locale_value((count == 3 ? LOCALE_SABBREVMONTHNAME1 : LOCALE_SMONTHNAME1) +
                                          time->month - 1U,
                                      NULL));
            }
            break;

        case 'y':
            if (count == 1) {
                put_number(writer, time->year % 10U, 1);
            } else if (count == 2) {
                put_number(writer, time->year % 100U, 2);
            } else {
                put_number(writer, time->year, 4);
            }
            break;

        default:
            /* The Gregorian calendar has no era to name (Q25NLS pic_era). */
            break;
        }
    }
}

locale_format_t locale_format_date(const LocaleTime *time, uint32_t flags, const char *picture,
                                   char *out, uint32_t capacity, uint32_t *length_out)
{
    Writer writer = {out, capacity, 0};
    uint32_t kind = flags & (DATE_SHORTDATE | DATE_LONGDATE);

    if ((flags & ~DATE_FLAGS) != 0 || kind == (DATE_SHORTDATE | DATE_LONGDATE) ||
        (picture != NULL && kind != 0)) {
        return LocaleFormatBadFlags;
    }
    if (!calendar_valid(time->year, time->month, time->day)) {
        return LocaleFormatBadTime;
    }

    if (picture == NULL) {
        picture = locale_value(kind == DATE_LONGDATE ? LOCALE_SLONGDATE : LOCALE_SSHORTDATE, NULL);
    }
    format_date(&writer, time, picture);
    finish(&writer);
    *length_out = writer.length;

    return LocaleFormatOk;
}

static bool time_field_dropped(char field, uint32_t flags)
{
    switch (field) {
    case 'm':
        return (flags & TIME_NOMINUTESORSECONDS) != 0;
    case 's':
        return (flags & (TIME_NOMINUTESORSECONDS | TIME_NOSECONDS)) != 0;
    case 't':
        return (flags & TIME_NOTIMEMARKER) != 0;
    default:
        return false;
    }
}

static void put_time_field(Writer *writer, const LocaleTime *time, char field, uint32_t count,
                           uint32_t flags)
{
    uint32_t digits = count >= 2 ? 2U : 1U;
    const char *marker = locale_value(time->hour < 12 ? LOCALE_S1159 : LOCALE_S2359, NULL);

    if (field == 'h' && (flags & TIME_FORCE24HOURFORMAT) != 0) {
        field = 'H';
    }
    switch (field) {
    case 'h':
        put_number(writer, time->hour % 12U == 0 ? 12U : time->hour % 12U, digits);
        break;
    case 'H':
        put_number(writer, time->hour, digits);
        break;
    case 'm':
        put_number(writer, time->minute, digits);
        break;
    case 's':
        put_number(writer, time->second, digits);
        break;
    default:
        if (count >= 2) {
            put_text(writer, marker);
        } else if (marker[0] != '\0') {
            put(writer, marker[0]);
        }
        break;
    }
}

/*
 * h, H, m, s and t runs are fields. A field the flags leave out takes the
 * literal text since the field before it along, so "h:mm:ss tt" without
 * seconds is "h:mm tt" (Q25NLS); that text is held back until the next field
 * says whether it stays. TIME_FORCE24HOURFORMAT turns h into H and keeps the
 * marker, as Windows 95 did.
 */
static void format_time(Writer *writer, const LocaleTime *time, uint32_t flags, const char *picture)
{
    char pending_text[PENDING_CAPACITY];
    Writer pending = {pending_text, sizeof(pending_text), 0};

    while (*picture != '\0') {
        char field = *picture;
        uint32_t count;

        if (field == '\'') {
            picture = put_quoted(&pending, picture);
            continue;
        }
        if (field != 'h' && field != 'H' && field != 'm' && field != 's' && field != 't') {
            put(&pending, field);
            picture++;
            continue;
        }

        count = run_length(picture);
        picture += count;
        if (time_field_dropped(field, flags)) {
            pending.length = 0;
            continue;
        }
        finish(&pending);
        put_text(writer, pending_text);
        pending.length = 0;
        put_time_field(writer, time, field, count, flags);
    }

    finish(&pending);
    put_text(writer, pending_text);
}

locale_format_t locale_format_time(const LocaleTime *time, uint32_t flags, const char *picture,
                                   char *out, uint32_t capacity, uint32_t *length_out)
{
    Writer writer = {out, capacity, 0};

    if ((flags & ~TIME_FLAGS) != 0) {
        return LocaleFormatBadFlags;
    }
    if (time->hour > 23 || time->minute > 59 || time->second > 59) {
        return LocaleFormatBadTime;
    }

    format_time(&writer, time, flags,
                picture != NULL ? picture : locale_value(LOCALE_STIMEFORMAT, NULL));
    finish(&writer);
    *length_out = writer.length;

    return LocaleFormatOk;
}
