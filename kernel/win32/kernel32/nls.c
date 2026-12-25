/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 *
 * The code page profile is a compatibility choice, not a claim about what
 * Windows 95 would have reported on any particular machine: 1252 and 437 are
 * what the historical C runtime expects to find, and both are single byte, which
 * is the property the rest of its startup depends on.
 */

#include "kernel32.h"

#include "codepage.h"
#include "libk.h"
#include "locale.h"
#include "process.h"
#include "registry.h"
#include "sort.h"
#include "thread.h"

#include "ctype_1252.inc"

UINT WINAPI k32_GetACP(void)
{
    return CODEPAGE_ANSI;
}

UINT WINAPI k32_GetOEMCP(void)
{
    return CODEPAGE_OEM;
}

/* CP_ACP and CP_OEMCP name whichever pages the two getters report. */
static UINT resolve_code_page(UINT code_page)
{
    switch (code_page) {
    case CP_ACP:
        return CODEPAGE_ANSI;

    case CP_OEMCP:
        return CODEPAGE_OEM;

    default:
        return code_page;
    }
}

BOOL WINAPI k32_GetCPInfo(UINT CodePage, CPINFO *lpCPInfo)
{
    UINT resolved = resolve_code_page(CodePage);

    /*
     * Validated before anything is written. A caller that asked about a code
     * page this profile does not have must find its own structure exactly as it
     * left it, because a half filled CPINFO describing nothing is worse than an
     * untouched one.
     */
    if (lpCPInfo == NULL || !codepage_is_supported(resolved)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }

    CPINFO info;

    info.MaxCharSize = 1;
    info.DefaultChar[0] = '?';
    info.DefaultChar[1] = 0;

    /* No lead bytes: a single byte code page has no multi-byte sequences, and
     * the runtime reads the whole array. */
    for (size_t index = 0; index < sizeof(info.LeadByte); index++) {
        info.LeadByte[index] = 0;
    }

    if (!process_copy_out(lpCPInfo, &info, sizeof(info))) {
        thread_set_last_error(ERROR_NOACCESS);

        return FALSE;
    }

    return TRUE;
}

/* Program memory is copied through the kernel stack this many units at a time (ADR-065). */
#define NLS_CHUNK_UNITS 64U

#define WC_ACCEPTED_FLAGS (WC_COMPOSITECHECK | WC_DISCARDNS | WC_SEPCHARS | WC_DEFAULTCHAR)

int WINAPI k32_WideCharToMultiByte(UINT CodePage, DWORD dwFlags, const WCHAR *lpWideCharStr,
                                   int cchWideChar, char *lpMultiByteStr, int cbMultiByte,
                                   const char *lpDefaultChar, BOOL *lpUsedDefaultChar)
{
    UINT code_page = resolve_code_page(CodePage);

    if (!codepage_is_supported(code_page)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    if ((dwFlags & ~WC_ACCEPTED_FLAGS) != 0) {
        thread_set_last_error(ERROR_INVALID_FLAGS);

        return 0;
    }

    if (lpWideCharStr == NULL || cchWideChar == 0 || cchWideChar < -1 || cbMultiByte < 0 ||
        (cbMultiByte > 0 && lpMultiByteStr == NULL)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    /* -1 means through the terminator, which is converted like any other unit. */
    uint32_t length = (uint32_t) cchWideChar;

    if (cchWideChar == -1) {
        length = 0;

        /* One unit at a time: the program has not said how far to go. */
        WCHAR unit;

        do {
            if (!process_copy_in(&unit, &lpWideCharStr[length], sizeof(unit))) {
                thread_set_last_error(ERROR_NOACCESS);

                return 0;
            }

            length++;
        } while (unit != 0);
    }

    /*
     * Every unit becomes one byte, so the length is known before anything is
     * converted, and a result that does not fit is refused before a byte of the
     * caller's buffer is touched (ADR-041).
     */
    if (cbMultiByte != 0 && length > (uint32_t) cbMultiByte) {
        thread_set_last_error(ERROR_INSUFFICIENT_BUFFER);

        return 0;
    }

    /* The same holds for every pointer: all of them are checked before any is used. */
    if (!process_user_readable(lpWideCharStr, length * sizeof(WCHAR)) ||
        (cbMultiByte != 0 && !process_user_writable(lpMultiByteStr, length)) ||
        (lpDefaultChar != NULL && !process_user_readable(lpDefaultChar, 1)) ||
        (lpUsedDefaultChar != NULL &&
         !process_user_writable(lpUsedDefaultChar, sizeof(*lpUsedDefaultChar)))) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    char default_char = '?';

    if (lpDefaultChar != NULL && !process_copy_in(&default_char, lpDefaultChar, 1)) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    bool used_default = false;
    WCHAR units[NLS_CHUNK_UNITS];
    char bytes[NLS_CHUNK_UNITS];

    for (uint32_t done = 0; done < length;) {
        uint32_t count = length - done < NLS_CHUNK_UNITS ? length - done : NLS_CHUNK_UNITS;

        if (!process_copy_in(units, &lpWideCharStr[done], count * sizeof(WCHAR))) {
            thread_set_last_error(ERROR_NOACCESS);

            return 0;
        }

        for (uint32_t index = 0; index < count; index++) {
            uint8_t byte;

            if (!codepage_from_unicode(code_page, units[index], &byte)) {
                byte = (uint8_t) default_char;
                used_default = true;
            }

            bytes[index] = (char) byte;
        }

        if (cbMultiByte != 0 && !process_copy_out(&lpMultiByteStr[done], bytes, count)) {
            thread_set_last_error(ERROR_NOACCESS);

            return 0;
        }

        done += count;
    }

    BOOL used = used_default ? TRUE : FALSE;

    if (lpUsedDefaultChar != NULL && !process_copy_out(lpUsedDefaultChar, &used, sizeof(used))) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    return (int) length;
}

#define MB_ACCEPTED_FLAGS (MB_PRECOMPOSED | MB_COMPOSITE | MB_USEGLYPHCHARS | MB_ERR_INVALID_CHARS)

/*
 * Every byte becomes one unit. Unlike WideCharToMultiByte, a result that
 * does not fit is written as far as it goes and then refused, as Windows 95
 * did (Q17HEAP's mb_small): the caller gets 0 and ERROR_INSUFFICIENT_BUFFER
 * with the start of the text in its buffer.
 */
int WINAPI k32_MultiByteToWideChar(UINT CodePage, DWORD dwFlags, const char *lpMultiByteStr,
                                   int cbMultiByte, WCHAR *lpWideCharStr, int cchWideChar)
{
    UINT code_page = resolve_code_page(CodePage);

    if (!codepage_is_supported(code_page)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    if ((dwFlags & ~MB_ACCEPTED_FLAGS) != 0) {
        thread_set_last_error(ERROR_INVALID_FLAGS);

        return 0;
    }

    if (lpMultiByteStr == NULL || cbMultiByte == 0 || cbMultiByte < -1 || cchWideChar < 0 ||
        (cchWideChar > 0 && lpWideCharStr == NULL)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    /* -1 means through the terminator, which is converted like any other byte. */
    uint32_t length = (uint32_t) cbMultiByte;

    if (cbMultiByte == -1) {
        length = 0;

        char byte;

        do {
            if (!process_copy_in(&byte, &lpMultiByteStr[length], 1)) {
                thread_set_last_error(ERROR_NOACCESS);

                return 0;
            }

            length++;
        } while (byte != '\0');
    }

    if (cchWideChar == 0) {
        if (!process_user_readable(lpMultiByteStr, length)) {
            thread_set_last_error(ERROR_NOACCESS);

            return 0;
        }

        return (int) length;
    }

    uint32_t fits = length < (uint32_t) cchWideChar ? length : (uint32_t) cchWideChar;

    if (!process_user_readable(lpMultiByteStr, fits) ||
        !process_user_writable(lpWideCharStr, fits * sizeof(WCHAR))) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    char bytes[NLS_CHUNK_UNITS];
    WCHAR units[NLS_CHUNK_UNITS];

    for (uint32_t done = 0; done < fits;) {
        uint32_t count = fits - done < NLS_CHUNK_UNITS ? fits - done : NLS_CHUNK_UNITS;

        if (!process_copy_in(bytes, &lpMultiByteStr[done], count)) {
            thread_set_last_error(ERROR_NOACCESS);

            return 0;
        }

        for (uint32_t index = 0; index < count; index++) {
            (void) codepage_to_unicode(code_page, (uint8_t) bytes[index], &units[index]);
        }

        if (!process_copy_out(&lpWideCharStr[done], units, count * sizeof(WCHAR))) {
            thread_set_last_error(ERROR_NOACCESS);

            return 0;
        }

        done += count;
    }

    if (fits < length) {
        thread_set_last_error(ERROR_INSUFFICIENT_BUFFER);

        return 0;
    }

    return (int) length;
}

#define CS_ACCEPTED_FLAGS                                                                          \
    (NORM_IGNORECASE | NORM_IGNORENONSPACE | NORM_IGNORESYMBOLS | SORT_STRINGSORT |                \
     NORM_IGNOREKANATYPE | NORM_IGNOREWIDTH)

/* The string's length: its count, or up to its terminator for -1. */
static bool string_length(const char *text, int count, uint32_t *length_out)
{
    if (count >= 0) {
        *length_out = (uint32_t) count;
        return process_user_readable(text, (uint32_t) count);
    }

    uint32_t length = 0;
    char byte;

    for (;;) {
        if (!process_copy_in(&byte, &text[length], 1)) {
            return false;
        }
        if (byte == '\0') {
            break;
        }
        length++;
    }
    *length_out = length;

    return true;
}

static bool read_program(void *context, uint32_t offset, uint8_t *out, uint32_t count)
{
    return process_copy_in(out, (const char *) context + offset, count);
}

/*
 * Windows' word sort, which Q25NLS held lstrcmpA, lstrcmpiA and this call to
 * on Windows 95 (ADR-109): symbols, digits, then letters, accents
 * after the plain letter, lower case before upper, and hyphens and
 * apostrophes counting only between texts otherwise equal. The locale is not
 * consulted: there is only one.
 */
int WINAPI k32_CompareStringA(DWORD Locale, DWORD dwCmpFlags, const char *lpString1, int cchCount1,
                              const char *lpString2, int cchCount2)
{
    (void) Locale;

    if ((dwCmpFlags & ~CS_ACCEPTED_FLAGS) != 0) {
        thread_set_last_error(ERROR_INVALID_FLAGS);

        return 0;
    }

    uint32_t length1;
    uint32_t length2;

    if (lpString1 == NULL || lpString2 == NULL || cchCount1 < -1 || cchCount2 < -1) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }
    if (!string_length(lpString1, cchCount1, &length1) ||
        !string_length(lpString2, cchCount2, &length2)) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    SortText first = {read_program, (void *) lpString1, length1};
    SortText second = {read_program, (void *) lpString2, length2};

    switch (sort_compare(&first, &second, dwCmpFlags)) {
    case SortLess:
        return CSTR_LESS_THAN;
    case SortEqual:
        return CSTR_EQUAL;
    case SortGreater:
        return CSTR_GREATER_THAN;
    default:
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }
}

/* Program memory to program memory, through the kernel's own chunk. */
static bool copy_within(char *dest, const char *source, uint32_t count)
{
    char chunk[NLS_CHUNK_UNITS];

    for (uint32_t done = 0; done < count;) {
        uint32_t step = count - done < NLS_CHUNK_UNITS ? count - done : NLS_CHUNK_UNITS;

        if (!process_copy_in(chunk, &source[done], step) ||
            !process_copy_out(&dest[done], chunk, step)) {
            return false;
        }
        done += step;
    }

    return true;
}

/*
 * The lstr calls catch a bad pointer on Windows 95 rather than fault, and
 * answer as for no string: 0, or NULL. They leave the last error alone.
 */
int WINAPI k32_lstrlenA(const char *lpString)
{
    uint32_t length;

    if (lpString == NULL || !string_length(lpString, -1, &length)) {
        return 0;
    }

    return (int) length;
}

/*
 * One of the few wide calls that work on Windows 95. A pointer that cannot be
 * read answers 0, as the ANSI one does.
 */
int WINAPI k32_lstrlenW(const WCHAR *lpString)
{
    const uint8_t *at = (const uint8_t *) lpString;
    uint32_t length = 0;
    WCHAR unit;

    if (lpString == NULL) {
        return 0;
    }

    /* By bytes, since nothing says a program's string is aligned. */
    for (;;) {
        if (!process_copy_in(&unit, at + sizeof(unit) * length, sizeof(unit))) {
            return 0;
        }
        if (unit == 0) {
            return (int) length;
        }
        length++;
    }
}

char *WINAPI k32_lstrcpyA(char *lpString1, const char *lpString2)
{
    uint32_t length;

    if (lpString1 == NULL || lpString2 == NULL || !string_length(lpString2, -1, &length) ||
        !copy_within(lpString1, lpString2, length + 1)) {
        return NULL;
    }

    return lpString1;
}

char *WINAPI k32_lstrcatA(char *lpString1, const char *lpString2)
{
    uint32_t start;
    uint32_t length;

    if (lpString1 == NULL || lpString2 == NULL || !string_length(lpString1, -1, &start) ||
        !string_length(lpString2, -1, &length) ||
        !copy_within(&lpString1[start], lpString2, length + 1)) {
        return NULL;
    }

    return lpString1;
}

/*
 * CompareStringA's answer moved to below, at and above zero, so its order is
 * as PROVISIONAL as that one's. A NULL or unreadable string compares as an
 * empty one.
 */
static int compare_strings(const char *lpString1, const char *lpString2, DWORD flags)
{
    bool first_empty = k32_lstrlenA(lpString1) == 0;
    bool second_empty = k32_lstrlenA(lpString2) == 0;

    if (first_empty || second_empty) {
        return first_empty == second_empty ? 0 : (first_empty ? -1 : 1);
    }

    return k32_CompareStringA(LOCALE_USER_DEFAULT, flags, lpString1, -1, lpString2, -1) -
           CSTR_EQUAL;
}

int WINAPI k32_lstrcmpA(const char *lpString1, const char *lpString2)
{
    return compare_strings(lpString1, lpString2, 0);
}

int WINAPI k32_lstrcmpiA(const char *lpString1, const char *lpString2)
{
    return compare_strings(lpString1, lpString2, NORM_IGNORECASE);
}

/*
 * At most iMaxLength - 1 characters and a NUL. A count of 0 writes nothing
 * and still answers the buffer, as Windows 95 did (Q25NLS).
 */
char *WINAPI k32_lstrcpynA(char *lpString1, const char *lpString2, int iMaxLength)
{
    uint32_t length;
    char terminator = '\0';

    if (lpString1 == NULL || lpString2 == NULL) {
        return NULL;
    }
    if (iMaxLength <= 0) {
        return lpString1;
    }
    if (!string_length(lpString2, -1, &length)) {
        return NULL;
    }
    if (length > (uint32_t) iMaxLength - 1) {
        length = (uint32_t) iMaxLength - 1;
    }
    if (!copy_within(lpString1, lpString2, length) ||
        !process_copy_out(&lpString1[length], &terminator, 1)) {
        return NULL;
    }

    return lpString1;
}

/* The longest picture, and the longest text, the format calls build (PROVISIONAL). */
#define NLS_FORMAT_CAPACITY 256U
#define NLS_ANSWER_PAD 4U

/*
 * What the locale calls hand back: the answer's bytes, NULs included, or for
 * a size of 0 how many there are. A buffer too small gets nothing written
 * (PROVISIONAL: Q25NLS saw only the answer). A text's bytes may be more than
 * the text and its NUL, which a short local copies out as NULs.
 */
static int answer_bytes(const char *text, uint32_t needed, char *buffer, int size)
{
    char padded[NLS_ANSWER_PAD];
    uint32_t length = (uint32_t) strlen(text);

    if (size < 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }
    if (size == 0) {
        return (int) needed;
    }
    if ((uint32_t) size < needed) {
        thread_set_last_error(ERROR_INSUFFICIENT_BUFFER);

        return 0;
    }
    if (buffer == NULL || !process_copy_out(buffer, text, length)) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }
    memset(padded, 0, sizeof(padded));
    for (uint32_t done = length; done < needed;) {
        uint32_t step = needed - done < sizeof(padded) ? needed - done : sizeof(padded);

        if (!process_copy_out(&buffer[done], padded, step)) {
            thread_set_last_error(ERROR_NOACCESS);

            return 0;
        }
        done += step;
    }

    return (int) needed;
}

static int answer_text(const char *text, uint32_t length, char *buffer, int size)
{
    return answer_bytes(text, length + 1, buffer, size);
}

/*
 * U.S. English for every name it has; any other locale is refused, where
 * Windows 95 had the data (Q25NLS asked 0x0407, German). A type Windows 95
 * did not know is ERROR_INVALID_FLAGS, as LOCALE_SYEARMONTH was there.
 */
int WINAPI k32_GetLocaleInfoA(DWORD Locale, DWORD LCType, char *lpLCData, int cchData)
{
    if (!locale_known(Locale)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    uint32_t size;
    const char *value = locale_value(LCType & ~LOCALE_NOUSEROVERRIDE, &size);

    if (value == NULL) {
        thread_set_last_error(ERROR_INVALID_FLAGS);

        return 0;
    }

    return answer_bytes(value, size, lpLCData, cchData);
}

/* The time the program gave, or the local time now for NULL. */
static bool read_time(const SYSTEMTIME *given, LocaleTime *time)
{
    SYSTEMTIME copy;

    if (given == NULL) {
        kernel32_local_time(&copy);
    } else if (!process_copy_in(&copy, given, sizeof(copy))) {
        return false;
    }

    time->year = copy.wYear;
    time->month = copy.wMonth;
    time->day = copy.wDay;
    time->hour = copy.wHour;
    time->minute = copy.wMinute;
    time->second = copy.wSecond;

    return true;
}

typedef locale_format_t (*NlsFormatter)(const LocaleTime *time, uint32_t flags, const char *picture,
                                        char *out, uint32_t capacity, uint32_t *length_out);

static int format_answer(NlsFormatter formatter, DWORD Locale, DWORD dwFlags,
                         const SYSTEMTIME *given, const char *lpFormat, char *buffer, int size)
{
    char picture[NLS_FORMAT_CAPACITY];
    char text[NLS_FORMAT_CAPACITY];
    LocaleTime time;
    uint32_t length;

    if (!locale_known(Locale)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }
    if (lpFormat != NULL) {
        user_access_result_t copied = process_user_string(picture, sizeof(picture), lpFormat);

        if (copied != UserAccessOk) {
            thread_set_last_error(copied == UserAccessFault ? ERROR_NOACCESS
                                                            : ERROR_INVALID_PARAMETER);

            return 0;
        }
    }
    if (!read_time(given, &time)) {
        thread_set_last_error(ERROR_NOACCESS);

        return 0;
    }

    switch (
        formatter(&time, dwFlags, lpFormat != NULL ? picture : NULL, text, sizeof(text), &length)) {
    case LocaleFormatBadFlags:
        thread_set_last_error(ERROR_INVALID_FLAGS);

        return 0;

    case LocaleFormatBadTime:
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;

    default:
        break;
    }
    if (length >= sizeof(text)) {
        thread_set_last_error(ERROR_INSUFFICIENT_BUFFER);

        return 0;
    }

    return answer_text(text, length, buffer, size);
}

int WINAPI k32_GetDateFormatA(DWORD Locale, DWORD dwFlags, const SYSTEMTIME *lpDate,
                              const char *lpFormat, char *lpDateStr, int cchDate)
{
    return format_answer(locale_format_date, Locale, dwFlags, lpDate, lpFormat, lpDateStr, cchDate);
}

int WINAPI k32_GetTimeFormatA(DWORD Locale, DWORD dwFlags, const SYSTEMTIME *lpTime,
                              const char *lpFormat, char *lpTimeStr, int cchTime)
{
    return format_answer(locale_format_time, Locale, dwFlags, lpTime, lpFormat, lpTimeStr, cchTime);
}

#define LOCALE_SSHORTDATE 0x001FU
#define LOCALE_SLONGDATE 0x0020U
#define LOCALE_STIMEFORMAT 0x1003U
/* This flag goes with any of the others, and changes nothing (Q100NLS, d_c409). */
#define LOCALE_USE_CP_ACP 0x40000000U

/*
 * One format to the program's callback; it goes on only for an answer of 1
 * (PROVISIONAL).
 */
static bool call_format(DWORD procedure, const char *format)
{
    uint32_t argument = 0;
    uint32_t result = 0;

    if (!process_call_user_with(procedure, &argument, 1, format, (uint32_t) strlen(format) + 1U, 0,
                                NULL, &result)) {
        process_abort("format enumeration depth");
    }

    return result == 1;
}

/*
 * The user's format first, then the list's others, as Windows 95 gives them
 * (Q100NLS, ef; PROVISIONAL where the user's is not the list's first). An
 * alternate calendar's long dates would follow, and U.S. English has none.
 */
static void enumerate_formats(DWORD procedure, uint32_t current_type, locale_list_t list)
{
    const char *current = locale_value(current_type, NULL);

    if (!call_format(procedure, current)) {
        return;
    }
    for (uint32_t index = 0;; index++) {
        const char *format = locale_list_format(list, index);

        if (format == NULL) {
            return;
        }
        if (strcmp(format, current) != 0 && !call_format(procedure, format)) {
            return;
        }
    }
}

/*
 * The locale and the callback are checked before the flags, each refusal
 * FALSE with its error; then TRUE however the callback ended it.
 */
BOOL WINAPI k32_EnumDateFormatsA(DWORD lpDateFmtEnumProc, DWORD Locale, DWORD dwFlags)
{
    DWORD kind = dwFlags & ~LOCALE_USE_CP_ACP;

    if (!locale_known(Locale) || lpDateFmtEnumProc == 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }
    if (kind != DATE_SHORTDATE && kind != DATE_LONGDATE) {
        thread_set_last_error(ERROR_INVALID_FLAGS);

        return FALSE;
    }
    if (kind == DATE_SHORTDATE) {
        enumerate_formats(lpDateFmtEnumProc, LOCALE_SSHORTDATE, LocaleListShortDate);
    } else {
        enumerate_formats(lpDateFmtEnumProc, LOCALE_SLONGDATE, LocaleListLongDate);
    }

    return TRUE;
}

#define LOCALE_LIST_COUNT 2U
#define LOCALE_DIGITS 8U

/* Only TRUE itself asks for more. */
#define CALLBACK_GO_ON 1U

typedef enum
{
    TellingGoesOn,
    TellingStopped,
    TellingTooDeep
} TellingState;

typedef struct
{
    uint32_t handle;
    bool is_open;
} LocaleList;

static const char *const locale_list_paths[LOCALE_LIST_COUNT] = {
    "System\\CurrentControlSet\\control\\Nls\\Locale",
    "System\\CurrentControlSet\\control\\Nls\\AddLocales"};

static bool is_hex_digit(char character)
{
    return (character >= '0' && character <= '9') || (character >= 'A' && character <= 'F') ||
           (character >= 'a' && character <= 'f');
}

static bool copy_locale_name(const RegistryValueView *view, char text[LOCALE_DIGITS + 1U])
{
    if (view->name_length != LOCALE_DIGITS) {
        return false;
    }

    for (uint32_t position = 0U; position < LOCALE_DIGITS; position++) {
        if (!is_hex_digit(view->name[position])) {
            return false;
        }
        text[position] = view->name[position];
    }
    text[LOCALE_DIGITS] = '\0';

    return true;
}

static bool is_locale_installed(const RegistryValueView *view)
{
    return view->data_length > 0U && view->data[0] != 0U;
}

static TellingState tell_locale(uint32_t callback, const char text[LOCALE_DIGITS + 1U])
{
    const uint32_t arguments[1] = {0U};
    uint32_t answer = 0U;

    if (!process_call_user_with(callback, arguments, 1U, text, LOCALE_DIGITS + 1U, 0U, NULL,
                                &answer)) {
        return TellingTooDeep;
    }

    return answer == CALLBACK_GO_ON ? TellingGoesOn : TellingStopped;
}

static TellingState tell_locale_list(const Registry *registry, uint32_t handle, uint32_t callback,
                                     bool installed_only)
{
    TellingState state = TellingGoesOn;
    RegistryValueView view;

    for (uint32_t index = 0U; state == TellingGoesOn &&
                              registry_enum_value(registry, handle, index, &view) == RegistryOk;
         index++) {
        /* The callback may change the registry, so it must not depend on the view's memory. */
        char text[LOCALE_DIGITS + 1U];

        if (copy_locale_name(&view, text) && (!installed_only || is_locale_installed(&view))) {
            state = tell_locale(callback, text);
        }
    }

    return state;
}

static void close_locale_lists(Registry *registry, const LocaleList lists[LOCALE_LIST_COUNT])
{
    for (uint32_t list = 0U; list < LOCALE_LIST_COUNT; list++) {
        if (lists[list].is_open) {
            (void) registry_close(registry, lists[list].handle);
        }
    }
}

/*
 * The registry's two lists name them, and both have to be there. An answer
 * other than TRUE ends the list it is given in, and the other one is told all
 * the same (PROVISIONAL). The reference machine has 50 locales installed and
 * 93 supported (Q107KRN); the registry's defaults here give U.S. English
 * alone, the one locale whose data this KERNEL32 has, where IsValidLocale
 * accepts more.
 */
BOOL WINAPI k32_EnumSystemLocalesA(DWORD lpLocaleEnumProc, DWORD dwFlags)
{
    if (lpLocaleEnumProc == 0U) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (dwFlags != LCID_INSTALLED && dwFlags != LCID_SUPPORTED) {
        thread_set_last_error(ERROR_INVALID_FLAGS);
        return FALSE;
    }

    Registry *registry = registry_machine();
    LocaleList lists[LOCALE_LIST_COUNT];
    bool all_open = true;

    for (uint32_t list = 0U; list < LOCALE_LIST_COUNT; list++) {
        lists[list].handle = 0U;
        lists[list].is_open =
            registry_open(registry, REGISTRY_LOCAL_MACHINE, locale_list_paths[list], false,
                          &lists[list].handle, NULL) == RegistryOk;
        all_open = all_open && lists[list].is_open;
    }
    if (!all_open) {
        close_locale_lists(registry, lists);
        thread_set_last_error(ERROR_BADDB);
        return FALSE;
    }

    TellingState state = TellingGoesOn;

    /* An answer ends its own list alone: a stop leaves the next one its turn. */
    for (uint32_t list = 0U; list < LOCALE_LIST_COUNT && state != TellingTooDeep; list++) {
        state = tell_locale_list(registry, lists[list].handle, lpLocaleEnumProc,
                                 dwFlags == LCID_INSTALLED);
    }

    /* The callback may delete either key, and only an open one can still be read. */
    close_locale_lists(registry, lists);

    /* Ending the program waits until here, so that this call leaves no list open. */
    if (state == TellingTooDeep) {
        process_abort("locale enumeration depth");
    }

    return TRUE;
}

BOOL WINAPI k32_EnumTimeFormatsA(DWORD lpTimeFmtEnumProc, DWORD Locale, DWORD dwFlags)
{
    if (!locale_known(Locale) || lpTimeFmtEnumProc == 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return FALSE;
    }
    if ((dwFlags & ~LOCALE_USE_CP_ACP) != 0) {
        thread_set_last_error(ERROR_INVALID_FLAGS);

        return FALSE;
    }
    enumerate_formats(lpTimeFmtEnumProc, LOCALE_STIMEFORMAT, LocaleListTime);

    return TRUE;
}

/* A NUMBERFMTA: NumDigits, LeadingZero, Grouping, lpDecimalSep, lpThousandSep, NegativeOrder. */
typedef struct
{
    DWORD digits;
    DWORD leading_zero;
    DWORD grouping;
    DWORD decimal;
    DWORD thousand;
    DWORD negative_order;
} NlsNumberFormat;

/* Room for a separator the format can take, and for one too long to (refused after). */
#define NLS_SEPARATOR_ROOM 8U

/*
 * The locale's own format, or the program's NUMBERFMTA, which then takes no
 * flags. A value or a format the formatter refuses is ERROR_INVALID_PARAMETER
 * (PROVISIONAL: Q100NLS); the answer is sized as GetDateFormatA's.
 */
int WINAPI k32_GetNumberFormatA(DWORD Locale, DWORD dwFlags, const char *lpValue,
                                const void *lpFormat, char *lpNumberStr, int cchNumber)
{
    char value[NLS_FORMAT_CAPACITY];
    char text[NLS_FORMAT_CAPACITY];
    char decimal[NLS_SEPARATOR_ROOM];
    char thousand[NLS_SEPARATOR_ROOM];
    LocaleNumberFormat format;
    user_access_result_t copied;
    uint32_t length;

    if (!locale_known(Locale)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }
    if (lpFormat != NULL ? dwFlags != 0 : (dwFlags & ~LOCALE_NOUSEROVERRIDE) != 0) {
        thread_set_last_error(ERROR_INVALID_FLAGS);

        return 0;
    }
    copied = process_user_string(value, sizeof(value), lpValue);
    if (copied != UserAccessOk) {
        thread_set_last_error(copied == UserAccessFault ? ERROR_NOACCESS : ERROR_INVALID_PARAMETER);

        return 0;
    }
    if (lpFormat == NULL) {
        locale_number_format(&format);
    } else {
        NlsNumberFormat given;

        if (!process_copy_in(&given, lpFormat, sizeof(given))) {
            thread_set_last_error(ERROR_NOACCESS);

            return 0;
        }
        if (process_user_string(decimal, sizeof(decimal), (const char *) given.decimal) !=
                UserAccessOk ||
            process_user_string(thousand, sizeof(thousand), (const char *) given.thousand) !=
                UserAccessOk) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);

            return 0;
        }
        format.digits = given.digits;
        format.leading_zero = given.leading_zero;
        format.grouping = given.grouping;
        format.decimal = decimal;
        format.thousand = thousand;
        format.negative_order = given.negative_order;
    }
    if (locale_format_number(value, &format, text, sizeof(text), &length) != LocaleFormatOk) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }
    if (length >= sizeof(text)) {
        thread_set_last_error(ERROR_INSUFFICIENT_BUFFER);

        return 0;
    }

    return answer_text(text, length, lpNumberStr, cchNumber);
}

/* The longest text LCMapStringA and GetStringTypeA take at once (PROVISIONAL). */
#define NLS_TEXT_MAX 1024U

static uint8_t nls_text[NLS_TEXT_MAX];
static uint8_t nls_out[SORT_KEY_MAX(NLS_TEXT_MAX)];
static WORD nls_types[NLS_TEXT_MAX];

/* A count of -1 is the text up to its NUL, the NUL included, as Windows counts it. */
static bool copy_text(const char *source, int count, uint32_t *length_out)
{
    if (count < 0) {
        int length = k32_lstrlenA(source);

        if (length < 0 || (uint32_t) length + 1U > NLS_TEXT_MAX) {
            return false;
        }
        count = length + 1;
    }
    if ((uint32_t) count > NLS_TEXT_MAX || !process_copy_in(nls_text, source, (uint32_t) count)) {
        return false;
    }
    *length_out = (uint32_t) count;

    return true;
}

uint16_t k32_character_type(uint8_t character)
{
    return ctype1_1252[character];
}

/*
 * Every locale answers with code page 1252's types: one locale is installed
 * here, and Q53GAME asked Windows 95 about 0x409 only. What it refuses, it
 * refuses with 87: a locale it does not know, no characters, a text to be
 * written over by its own types, and a kind there is none of (Q113KRN typ).
 */
BOOL WINAPI k32_GetStringTypeA(DWORD Locale, DWORD dwInfoType, const char *lpSrcStr, int cchSrc,
                               WORD *lpCharType)
{
    const uint16_t *table;
    uint32_t length;

    if (!locale_known(Locale) || cchSrc == 0 || (const void *) lpCharType == lpSrcStr) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    switch (dwInfoType) {
    case CT_CTYPE1:
        table = ctype1_1252;
        break;
    case CT_CTYPE2:
        table = ctype2_1252;
        break;
    case CT_CTYPE3:
        table = ctype3_1252;
        break;
    default:
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!copy_text(lpSrcStr, cchSrc, &length)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    for (uint32_t i = 0; i < length; i++) {
        nls_types[i] = table[nls_text[i]];
    }
    if (!process_copy_out(lpCharType, nls_types, length * sizeof(WORD))) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return TRUE;
}

/* Both names answer alike (Q113KRN typ). */
BOOL WINAPI k32_GetStringTypeExA(DWORD Locale, DWORD dwInfoType, const char *lpSrcStr, int cchSrc,
                                 WORD *lpCharType)
{
    return k32_GetStringTypeA(Locale, dwInfoType, lpSrcStr, cchSrc, lpCharType);
}

/*
 * Q53GAME lcmap: upper and lower case each count the NUL of a -1 text, a
 * destination of 0 asks how much is needed, both cases at once is error
 * 1004 and a destination too small error 122. A sort key is laid out as
 * Windows lays it out (sort_key).
 */
int WINAPI k32_LCMapStringA(DWORD Locale, DWORD dwMapFlags, const char *lpSrcStr, int cchSrc,
                            char *lpDestStr, int cchDest)
{
    uint32_t length;
    uint32_t answer;
    DWORD cases = dwMapFlags & (LCMAP_UPPERCASE | LCMAP_LOWERCASE);

    (void) Locale;

    if (cases == (LCMAP_UPPERCASE | LCMAP_LOWERCASE) ||
        (cases != 0 && (dwMapFlags & LCMAP_SORTKEY) != 0) ||
        (cases == 0 && (dwMapFlags & LCMAP_SORTKEY) == 0)) {
        thread_set_last_error(ERROR_INVALID_FLAGS);
        return 0;
    }
    if (cchDest < 0 || !copy_text(lpSrcStr, cchSrc, &length)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    if ((dwMapFlags & LCMAP_SORTKEY) != 0) {
        uint32_t text_length = length;

        if (cchSrc < 0) {
            text_length--;
        }
        answer = sort_key(nls_text, text_length, nls_out);
    } else {
        for (uint32_t i = 0; i < length; i++) {
            nls_out[i] = cases == LCMAP_UPPERCASE ? codepage_upper_1252(nls_text[i])
                                                  : codepage_lower_1252(nls_text[i]);
        }
        answer = length;
    }

    if (cchDest == 0) {
        return (int) answer;
    }
    if (answer > (uint32_t) cchDest) {
        thread_set_last_error(ERROR_INSUFFICIENT_BUFFER);
        return 0;
    }
    if (!process_copy_out(lpDestStr, nls_out, answer)) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }

    return (int) answer;
}

/* Q53GAME cpvalid: 1252, 437 and 850 are installed; 932, 65001 and 0 are not. */
BOOL WINAPI k32_IsValidCodePage(UINT CodePage)
{
    return CodePage == 1252 || CodePage == 437 || CodePage == 850 ? TRUE : FALSE;
}

/*
 * Q53GAME lcvalid and lcsupp: US English and German are installed, Japanese
 * only supported, 0x1234 neither. Which other locales are is decided by the
 * language alone here (PROVISIONAL): Western European ones installed, any
 * language Windows 95 knows of supported.
 */
#define LANGUAGE_OF(lcid) ((lcid) & 0x3FFU)
#define SUBLANGUAGE_OF(lcid) (((lcid) >> 10) & 0x3FU)

/* A locale's low word is its language identifier; the sort order sits above it. */
#define LANGID_OF(lcid) ((lcid) & 0xFFFFU)

static bool western_language(uint32_t language)
{
    static const uint8_t western[] = {0x03, 0x06, 0x07, 0x09, 0x0A, 0x0B, 0x0C,
                                      0x0F, 0x10, 0x13, 0x14, 0x16, 0x1D, 0x2D};

    for (uint32_t i = 0; i < sizeof(western); i++) {
        if (language == western[i]) {
            return true;
        }
    }

    return false;
}

BOOL WINAPI k32_IsValidLocale(DWORD Locale, DWORD dwFlags)
{
    uint32_t language = LANGUAGE_OF(Locale);

    if ((Locale >> 16) != 0 || SUBLANGUAGE_OF(Locale) == 0 || language == 0 || language > 0x2F) {
        return FALSE;
    }
    if ((dwFlags & LCID_INSTALLED) != 0) {
        return western_language(language) ? TRUE : FALSE;
    }

    return TRUE;
}

DWORD WINAPI k32_GetUserDefaultLCID(void)
{
    return LOCALE_US_ENGLISH;
}

/* The reference machine answers US English for every one of them (Q42SYS locale). */
DWORD WINAPI k32_GetThreadLocale(void)
{
    return LOCALE_US_ENGLISH;
}

DWORD WINAPI k32_GetSystemDefaultLCID(void)
{
    return LOCALE_US_ENGLISH;
}

DWORD WINAPI k32_GetUserDefaultLangID(void)
{
    return LANGID_OF(LOCALE_US_ENGLISH);
}

DWORD WINAPI k32_GetSystemDefaultLangID(void)
{
    return LANGID_OF(LOCALE_US_ENGLISH);
}

/*
 * Neither code page this profile has is a double-byte one, so no byte leads
 * (Q42SYS dbcs). One it does not have is refused with the last error set,
 * one it has leaves the last error alone (lead932, lead1252).
 */
BOOL WINAPI k32_IsDBCSLeadByte(BYTE TestChar)
{
    (void) TestChar;

    return FALSE;
}

BOOL WINAPI k32_IsDBCSLeadByteEx(UINT CodePage, BYTE TestChar)
{
    (void) TestChar;

    if (!codepage_is_supported(resolve_code_page(CodePage))) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
    }

    return FALSE;
}
