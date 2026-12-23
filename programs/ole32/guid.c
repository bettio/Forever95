/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * GUIDs as text: "{XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX}", upper case when
 * written, either case when read (ADR-251). A string that is not one is
 * taken as a ProgID by CLSIDFromString, as Windows NT's does (PROVISIONAL).
 * And new ones.
 */

#include "ole32.h"

const GUID ole32_guid_null = {0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};

/* From 15 October 1582, where a GUID's time starts, to 1601, where a FILETIME's does. */
#define GUID_EPOCH 0x00146BF33E42C000ULL
#define GUID_VERSION_TIME 0x1000U
#define GUID_VARIANT 0x80U
#define NODE_NOT_A_CARD 0x01U

static const char hex_digits[] = "0123456789ABCDEF";

/* The places of the 32 digits in the text, two to a byte, in the GUID's order. */
static const unsigned char digit_places[32] = {
    1,  2,  3,  4,  5,  6,  7,  8,  10, 11, 12, 13, 15, 16, 17, 18,
    20, 21, 22, 23, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36,
};

static int digit_value(unsigned int character)
{
    if (character >= '0' && character <= '9') {
        return (int) (character - '0');
    }
    if (character >= 'A' && character <= 'F') {
        return (int) (character - 'A' + 10);
    }
    if (character >= 'a' && character <= 'f') {
        return (int) (character - 'a' + 10);
    }

    return -1;
}

/*
 * A field's @p count hex digits, as values, the last its lowest. They are
 * taken a nibble at a time from the low end: a field split into bytes from
 * its high end compiles to bswap, which a 386 does not have.
 */
static void put_digits(BYTE *out, DWORD value, int count)
{
    for (int index = count - 1; index >= 0; index--) {
        out[index] = (BYTE) (value & 0x0F);
        value >>= 4;
    }
}

/* A field from its @p count digits, the first its highest. */
static DWORD field_of(const BYTE *digits, int count)
{
    DWORD value = 0;

    for (int index = 0; index < count; index++) {
        value = (value << 4) | digits[index];
    }

    return value;
}

/* The GUID's 32 hex digits, as values, in the order its text shows them. */
static void digits_of(const GUID *guid, BYTE out[32])
{
    put_digits(out, guid->Data1, 8);
    put_digits(out + 8, guid->Data2, 4);
    put_digits(out + 12, guid->Data3, 4);
    for (int index = 0; index < 8; index++) {
        put_digits(out + 16 + 2 * index, guid->Data4[index], 2);
    }
}

static void guid_of(const BYTE digits[32], GUID *out)
{
    out->Data1 = field_of(digits, 8);
    out->Data2 = (WORD) field_of(digits + 8, 4);
    out->Data3 = (WORD) field_of(digits + 12, 4);
    for (int index = 0; index < 8; index++) {
        out->Data4[index] = (BYTE) field_of(digits + 16 + 2 * index, 2);
    }
}

/* Reads 38 characters of either width through @p at. */
static BOOL parse(unsigned int (*at)(const void *text, int index), const void *text, GUID *out)
{
    BYTE digits[32];

    if (at(text, 0) != '{' || at(text, 9) != '-' || at(text, 14) != '-' || at(text, 19) != '-' ||
        at(text, 24) != '-' || at(text, 37) != '}' || at(text, 38) != 0) {
        return FALSE;
    }
    for (int index = 0; index < 32; index++) {
        int value = digit_value(at(text, digit_places[index]));

        if (value < 0) {
            return FALSE;
        }
        digits[index] = (BYTE) value;
    }
    guid_of(digits, out);

    return TRUE;
}

/* A character of narrow text, or 0 at and past its end, so reading never runs past it. */
static unsigned int narrow_at(const void *text, int index)
{
    const char *characters = text;

    for (int at = 0; at < index; at++) {
        if (characters[at] == 0) {
            return 0;
        }
    }

    return (unsigned char) characters[index];
}

static unsigned int wide_at(const void *text, int index)
{
    const OLECHAR *characters = text;

    for (int at = 0; at < index; at++) {
        if (characters[at] == 0) {
            return 0;
        }
    }

    return characters[index];
}

BOOL ole32_guid_from_text(const char *text, GUID *out)
{
    return text != 0 && parse(narrow_at, text, out);
}

BOOL ole32_guid_from_wide(const OLECHAR *text, GUID *out)
{
    return text != 0 && parse(wide_at, text, out);
}

void ole32_guid_to_text(const GUID *guid, char out[OLE32_GUID_CHARS])
{
    BYTE digits[32];
    static const char shape[] = "{00000000-0000-0000-0000-000000000000}";

    digits_of(guid, digits);
    for (int index = 0; index < OLE32_GUID_CHARS; index++) {
        out[index] = shape[index];
    }
    for (int index = 0; index < 32; index++) {
        out[digit_places[index]] = hex_digits[digits[index]];
    }
}

void ole32_guid_to_wide(const GUID *guid, OLECHAR out[OLE32_GUID_CHARS])
{
    char text[OLE32_GUID_CHARS];

    ole32_guid_to_text(guid, text);
    for (int index = 0; index < OLE32_GUID_CHARS; index++) {
        out[index] = (OLECHAR) (unsigned char) text[index];
    }
}

OLECHAR *ole32_wide_copy(const char *text)
{
    int length = MultiByteToWideChar(CP_ACP, 0, text, -1, 0, 0);
    OLECHAR *copy = length > 0 ? CoTaskMemAlloc((ULONG) length * sizeof(OLECHAR)) : 0;

    if (copy != 0 && MultiByteToWideChar(CP_ACP, 0, text, -1, copy, length) != length) {
        CoTaskMemFree(copy);
        return 0;
    }

    return copy;
}

BOOL ole32_text_of_wide(const OLECHAR *wide, char *out, int size)
{
    return WideCharToMultiByte(CP_ACP, 0, wide, -1, out, size, 0, 0) > 0;
}

void ole32_class_key(const GUID *clsid, const char *below, char *out, int size)
{
    char guid[OLE32_GUID_CHARS];
    int at = 0;

    ole32_guid_to_text(clsid, guid);
    for (const char *part = "CLSID\\"; *part != 0 && at < size - 1; part++) {
        out[at++] = *part;
    }
    for (int index = 0; guid[index] != 0 && at < size - 1; index++) {
        out[at++] = guid[index];
    }
    if (below != 0 && at < size - 1) {
        out[at++] = '\\';
        for (; *below != 0 && at < size - 1; below++) {
            out[at++] = *below;
        }
    }
    out[at] = 0;
}

/* 39, the characters written with their NUL, or 0 when they do not fit. */
int WINAPI StringFromGUID2(REFGUID rguid, OLECHAR *lpsz, int cchMax)
{
    if (cchMax < OLE32_GUID_CHARS) {
        return 0;
    }
    ole32_guid_to_wide(rguid, lpsz);

    return OLE32_GUID_CHARS;
}

static HRESULT string_from_guid(const GUID *guid, OLECHAR **lplpsz)
{
    OLECHAR *text = CoTaskMemAlloc(OLE32_GUID_CHARS * sizeof(OLECHAR));

    *lplpsz = text;
    if (text == 0) {
        return E_OUTOFMEMORY;
    }
    ole32_guid_to_wide(guid, text);

    return S_OK;
}

HRESULT WINAPI StringFromCLSID(REFCLSID rclsid, OLECHAR **lplpsz)
{
    return string_from_guid(rclsid, lplpsz);
}

HRESULT WINAPI StringFromIID(REFIID rclsid, OLECHAR **lplpsz)
{
    return string_from_guid(rclsid, lplpsz);
}

/* No string is the null class (PROVISIONAL). */
/* The time of the last GUID made, which the next one's is always past. */
static CRITICAL_SECTION made_lock;
static unsigned long long made_last;

void ole32_guids_begin(void)
{
    InitializeCriticalSection(&made_lock);
}

void ole32_guids_end(void)
{
    DeleteCriticalSection(&made_lock);
}

/* The time since 1582 in units of 100 ns, one that no other call of the process gets. */
static unsigned long long new_time(void)
{
    unsigned long long time;
    FILETIME now;

    EnterCriticalSection(&made_lock);
    GetSystemTimeAsFileTime(&now);
    time = ((unsigned long long) now.dwHighDateTime << 32 | now.dwLowDateTime) + GUID_EPOCH;
    if (time <= made_last) {
        time = made_last + 1;
    }
    made_last = time;
    LeaveCriticalSection(&made_lock);

    return time;
}

/*
 * One of the kind Windows 95's makes, version 1, on a PC with no network card
 * too, where UuidCreate has no address to put in it (PROVISIONAL): the time,
 * the timer's low bits, and in the card's place the process, behind the bit
 * that no card's address has.
 */
HRESULT WINAPI CoCreateGuid(GUID *pguid)
{
    unsigned long long time = new_time();
    DWORD process = GetCurrentProcessId();
    DWORD counter[2] = {0, 0};

    QueryPerformanceCounter(counter);
    pguid->Data1 = (DWORD) time;
    pguid->Data2 = (WORD) (time >> 32);
    pguid->Data3 = (WORD) (GUID_VERSION_TIME | (time >> 48 & 0x0FFF));
    pguid->Data4[0] = (BYTE) (GUID_VARIANT | (counter[0] >> 8 & 0x3F));
    pguid->Data4[1] = (BYTE) counter[0];
    pguid->Data4[2] = NODE_NOT_A_CARD;
    pguid->Data4[3] = (BYTE) (counter[0] >> 16);
    for (int index = 0; index < 4; index++) {
        pguid->Data4[4 + index] = (BYTE) (process >> (8 * index));
    }

    return S_OK;
}

HRESULT WINAPI CLSIDFromString(OLECHAR *lpsz, CLSID *pclsid)
{
    if (lpsz == 0) {
        *pclsid = ole32_guid_null;
        return S_OK;
    }
    if (ole32_guid_from_wide(lpsz, pclsid)) {
        return S_OK;
    }
    if (lpsz[0] != '{' && CLSIDFromProgID(lpsz, pclsid) == S_OK) {
        return S_OK;
    }
    *pclsid = ole32_guid_null;

    return CO_E_CLASSSTRING;
}

HRESULT WINAPI IIDFromString(OLECHAR *lpsz, IID *lpiid)
{
    if (lpsz == 0) {
        *lpiid = ole32_guid_null;
        return S_OK;
    }
    if (ole32_guid_from_wide(lpsz, lpiid)) {
        return S_OK;
    }
    *lpiid = ole32_guid_null;

    return CO_E_IIDSTRING;
}
