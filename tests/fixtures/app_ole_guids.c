/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our OLE32.DLL's GUIDs as text, and what the registry says of a class
 * (ADR-251): StringFromGUID2 and its room, StringFromCLSID and StringFromIID
 * in task memory, CLSIDFromString and IIDFromString in either case and their
 * refusals, a ProgID both ways, the user type's forms, the misc status by
 * aspect and TreatAs written and removed, over a class it registers itself;
 * and new GUIDs from CoCreateGuid.
 * It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long Data1;
    unsigned short Data2;
    unsigned short Data3;
    unsigned char Data4[8];
} GUID;

typedef unsigned short OLECHAR;

__declspec(dllimport) long __stdcall RegSetValueA(void *hKey, const char *lpSubKey,
                                                  unsigned long dwType, const char *lpData,
                                                  unsigned long cbData);
__declspec(dllimport) long __stdcall RegQueryValueA(void *hKey, const char *lpSubKey,
                                                    char *lpValue, long *lpcbValue);

__declspec(dllimport) void __stdcall GetSystemTimeAsFileTime(unsigned long lpFileTime[2]);

__declspec(dllimport) long __stdcall CoCreateGuid(GUID *pguid);
__declspec(dllimport) int __stdcall StringFromGUID2(const GUID *rguid, OLECHAR *lpsz, int cchMax);
__declspec(dllimport) long __stdcall StringFromCLSID(const GUID *rclsid, OLECHAR **lplpsz);
__declspec(dllimport) long __stdcall StringFromIID(const GUID *rclsid, OLECHAR **lplpsz);
__declspec(dllimport) long __stdcall CLSIDFromString(OLECHAR *lpsz, GUID *pclsid);
__declspec(dllimport) long __stdcall IIDFromString(OLECHAR *lpsz, GUID *lpiid);
__declspec(dllimport) long __stdcall CLSIDFromProgID(const OLECHAR *lpszProgID, GUID *lpclsid);
__declspec(dllimport) long __stdcall ProgIDFromCLSID(const GUID *clsid, OLECHAR **lplpszProgID);
__declspec(dllimport) long __stdcall OleRegGetUserType(const GUID *clsid, unsigned long dwFormOfType,
                                                       OLECHAR **pszUserType);
__declspec(dllimport) long __stdcall OleRegGetMiscStatus(const GUID *clsid, unsigned long dwAspect,
                                                         unsigned long *pdwStatus);
__declspec(dllimport) long __stdcall CoTreatAsClass(const GUID *clsidOld, const GUID *clsidNew);
__declspec(dllimport) void __stdcall CoTaskMemFree(void *pv);

#define HKEY_CLASSES_ROOT ((void *) 0x80000000UL)
#define REG_SZ 1UL
#define S_OK 0L
/* The high half of the time from 1582, where a GUID's starts, to 1601, a FILETIME's. */
#define GUID_EPOCH_HIGH 0x00146BF3UL
#define CO_E_CLASSSTRING ((long) 0x800401F3UL)
#define CO_E_IIDSTRING ((long) 0x800401F4UL)
#define REGDB_E_CLASSNOTREG ((long) 0x80040154UL)

/* {0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6F7} */
static const GUID test_class = {0x0E1F2A3B, 0x4C5D, 0x6E7F,
                                {0x80, 0x91, 0xA2, 0xB3, 0xC4, 0xD5, 0xE6, 0xF7}};
static const GUID other_class = {0x00020C01, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID unknown_class = {0x12345678, 0x9ABC, 0xDEF0,
                                   {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0}};
static const GUID null_class;

static OLECHAR upper_text[] = L"{0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6F7}";
static OLECHAR lower_text[] = L"{0e1f2a3b-4c5d-6e7f-8091-a2b3c4d5e6f7}";
static OLECHAR no_brace_text[] = L"0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6F7";
static OLECHAR short_text[] = L"{0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6F}";
static OLECHAR bad_digit_text[] = L"{0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6FG}";
static OLECHAR prog_id[] = L"Forever95.Test.1";
static OLECHAR unknown_prog_id[] = L"Forever95.Nothing";

static const char class_key[] = "CLSID\\{0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6F7}";

static const char treat_as_key[] = "CLSID\\{0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6F7}\\TreatAs";

static unsigned long checks;

static int same_narrow(const char *left, const char *right)
{
    for (; *left != 0 && *left == *right; left++, right++) {
    }

    return *left == *right;
}

static int same_guid(const GUID *left, const GUID *right)
{
    const unsigned char *a = (const unsigned char *) left;
    const unsigned char *b = (const unsigned char *) right;

    for (unsigned int index = 0; index < sizeof(GUID); index++) {
        if (a[index] != b[index]) {
            return 0;
        }
    }

    return 1;
}

static int same_text(const OLECHAR *wide, const char *text)
{
    if (wide == 0) {
        return 0;
    }
    for (; *text != 0; wide++, text++) {
        if (*wide != (unsigned char) *text) {
            return 0;
        }
    }

    return *wide == 0;
}

/* Whether the wide string in task memory reads as the text; it is freed either way. */
static int took(long answer, OLECHAR *wide, const char *text)
{
    int matches = answer == S_OK && same_text(wide, text);

    CoTaskMemFree(wide);

    return matches;
}

static void text_checks(void)
{
    OLECHAR room[40];
    OLECHAR *text = 0;
    GUID read;
    int written = StringFromGUID2(&test_class, room, 39);
    int too_small = StringFromGUID2(&test_class, room, 38);

    if (written == 39 && too_small == 0 && same_text(room, "{0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6F7}") &&
        took(StringFromCLSID(&test_class, &text), text, "{0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6F7}") &&
        took(StringFromIID(&other_class, &text), text, "{00020C01-0000-0000-C000-000000000046}")) {
        checks |= APP_OLE_GUIDS_WRITTEN;
    }

    if (CLSIDFromString(upper_text, &read) == S_OK && same_guid(&read, &test_class) &&
        CLSIDFromString(lower_text, &read) == S_OK && same_guid(&read, &test_class) &&
        IIDFromString(lower_text, &read) == S_OK && same_guid(&read, &test_class) &&
        CLSIDFromString(0, &read) == S_OK && same_guid(&read, &null_class)) {
        checks |= APP_OLE_GUIDS_READ;
    }

    read = test_class;
    if (CLSIDFromString(no_brace_text, &read) == CO_E_CLASSSTRING && same_guid(&read, &null_class) &&
        CLSIDFromString(short_text, &read) == CO_E_CLASSSTRING &&
        CLSIDFromString(bad_digit_text, &read) == CO_E_CLASSSTRING &&
        IIDFromString(bad_digit_text, &read) == CO_E_IIDSTRING &&
        CLSIDFromString(unknown_prog_id, &read) == CO_E_CLASSSTRING) {
        checks |= APP_OLE_GUIDS_REFUSED;
    }
}

static int put(const char *key, const char *value)
{
    unsigned long length = 0;

    while (value[length] != 0) {
        length++;
    }

    return RegSetValueA(HKEY_CLASSES_ROOT, key, REG_SZ, value, length) == 0;
}

static int registered(void)
{
    return put("Forever95.Test.1\\CLSID", "{0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6F7}") &&
           put(class_key, "Forever95 Test Object") &&
           put("CLSID\\{0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6F7}\\ProgID", "Forever95.Test.1") &&
           put("CLSID\\{0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6F7}\\AuxUserType\\2", "Test") &&
           put("CLSID\\{0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6F7}\\MiscStatus", "16") &&
           put("CLSID\\{0E1F2A3B-4C5D-6E7F-8091-A2B3C4D5E6F7}\\MiscStatus\\1", "131473");
}

static void registry_checks(void)
{
    OLECHAR *text = 0;
    GUID read;
    unsigned long status = 1;
    unsigned long icon_status = 0;
    char treat_as[64];
    long size = sizeof(treat_as);

    if (!registered()) {
        return;
    }
    if (CLSIDFromProgID(prog_id, &read) == S_OK && same_guid(&read, &test_class) &&
        CLSIDFromString(prog_id, &read) == S_OK && same_guid(&read, &test_class) &&
        took(ProgIDFromCLSID(&test_class, &text), text, "Forever95.Test.1") &&
        CLSIDFromProgID(unknown_prog_id, &read) == CO_E_CLASSSTRING &&
        ProgIDFromCLSID(&unknown_class, &text) == REGDB_E_CLASSNOTREG && text == 0) {
        checks |= APP_OLE_GUIDS_PROG_ID;
    }

    if (took(OleRegGetUserType(&test_class, 1, &text), text, "Forever95 Test Object") &&
        took(OleRegGetUserType(&test_class, 2, &text), text, "Test") &&
        took(OleRegGetUserType(&test_class, 3, &text), text, "Forever95 Test Object") &&
        OleRegGetUserType(&unknown_class, 1, &text) == REGDB_E_CLASSNOTREG && text == 0) {
        checks |= APP_OLE_GUIDS_USER_TYPE;
    }

    if (OleRegGetMiscStatus(&test_class, 1, &status) == S_OK && status == 131473 &&
        OleRegGetMiscStatus(&test_class, 4, &icon_status) == S_OK && icon_status == 16 &&
        OleRegGetMiscStatus(&unknown_class, 1, &status) == REGDB_E_CLASSNOTREG && status == 0) {
        checks |= APP_OLE_GUIDS_MISC_STATUS;
    }

    if (CoTreatAsClass(&test_class, &other_class) == S_OK &&
        RegQueryValueA(HKEY_CLASSES_ROOT, treat_as_key, treat_as, &size) == 0 &&
        same_narrow(treat_as, "{00020C01-0000-0000-C000-000000000046}") &&
        CoTreatAsClass(&test_class, &null_class) == S_OK &&
        (size = sizeof(treat_as), RegQueryValueA(HKEY_CLASSES_ROOT, treat_as_key, treat_as, &size)) != 0 &&
        CoTreatAsClass(&unknown_class, &other_class) == REGDB_E_CLASSNOTREG) {
        checks |= APP_OLE_GUIDS_TREAT_AS;
    }
}

/*
 * New GUIDs: of version 1 and the usual variant, with the time in them, which
 * moves its middle part once in seven minutes, and none like the one before.
 */
static void made_checks(void)
{
    unsigned long now[2];
    unsigned long middle;
    GUID before;
    GUID made;
    int i;

    GetSystemTimeAsFileTime(now);
    if (CoCreateGuid(&before) != S_OK || (before.Data3 >> 12) != 1 ||
        (before.Data4[0] & 0xC0) != 0x80 || (before.Data4[2] & 1) == 0) {
        return;
    }
    middle = (before.Data3 & 0x0FFFUL) << 16 | before.Data2;
    if (middle - (now[1] + GUID_EPOCH_HIGH) > 2) {
        return;
    }
    for (i = 0; i < 1000; i++) {
        if (CoCreateGuid(&made) != S_OK || same_guid(&made, &before)) {
            return;
        }
        before = made;
    }
    checks |= APP_OLE_GUIDS_MADE;
}

void mainCRTStartup(void)
{
    text_checks();
    made_checks();
    registry_checks();

    ExitProcess(APP_CHECKS_STATUS(checks));
}
