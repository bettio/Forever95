/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The OLE32 calls RICHED32 and Windows 95's OLEDLG import that Paint's MFC did
 * not: CoIsOle1Class, which reads the registry, and IsValidInterface; and
 * OleConvertIStorageToOLESTREAMEx, reached only with embedded objects, a stub
 * that says so. It reports what it found in its exit status (ADR-029).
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

__declspec(dllimport) long __stdcall RegSetValueA(void *hKey, const char *lpSubKey,
                                                  unsigned long dwType, const char *lpData,
                                                  unsigned long cbData);
__declspec(dllimport) int __stdcall CoIsOle1Class(const GUID *rclsid);
__declspec(dllimport) int __stdcall IsValidInterface(void *punk);
__declspec(dllimport) long __stdcall OleConvertIStorageToOLESTREAMEx(
    void *pstg, unsigned long cfFormat, long lWidth, long lHeight, unsigned long dwSize,
    void *pmedium, void *lpolestm);

#define HKEY_CLASSES_ROOT ((void *) 0x80000000UL)
#define REG_SZ 1UL
#define E_NOTIMPL ((long) 0x80004001UL)

/* An OLE 1 class as OLE 2 names one, {0003000C-0000-0000-C000-000000000046}, and one beside it. */
static const GUID ole1_class = {0x0003000C, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID ole1_range4 = {0x0004000C, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID unmarked = {0x0003000D, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID ole2_class = {0x0005000C, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

static long __stdcall query_interface(void *self, const GUID *riid, void **ppv)
{
    (void) self;
    (void) riid;
    *ppv = 0;

    return E_NOTIMPL;
}

static void *good_table[3] = {(void *) query_interface, 0, 0};
static void *empty_table[3] = {0, 0, 0};
static void **good_object = good_table;
static void **empty_object = empty_table;
static void *wild_object = (void *) 16;

/* The class's key marks it OLE 1, and its CLSID lies in one of the two ranges. */
static int ole1_right(void)
{
    RegSetValueA(HKEY_CLASSES_ROOT, "CLSID\\{0003000C-0000-0000-C000-000000000046}\\Ole1Class",
                 REG_SZ, "Ole1", 4);
    RegSetValueA(HKEY_CLASSES_ROOT, "CLSID\\{0004000C-0000-0000-C000-000000000046}\\Ole1Class",
                 REG_SZ, "Ole1", 4);
    RegSetValueA(HKEY_CLASSES_ROOT, "CLSID\\{0005000C-0000-0000-C000-000000000046}\\Ole1Class",
                 REG_SZ, "Ole1", 4);
    RegSetValueA(HKEY_CLASSES_ROOT, "CLSID\\{0003000D-0000-0000-C000-000000000046}", REG_SZ,
                 "Unmarked", 8);

    return CoIsOle1Class(&ole1_class) && CoIsOle1Class(&ole1_range4) && !CoIsOle1Class(&unmarked) &&
           !CoIsOle1Class(&ole2_class);
}

static int interface_right(void)
{
    return IsValidInterface(&good_object) && !IsValidInterface(&empty_object) &&
           !IsValidInterface(&wild_object) && !IsValidInterface(0);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (ole1_right()) {
        checks |= APP_OLE_WORDPAD_OLE1;
    }
    if (interface_right()) {
        checks |= APP_OLE_WORDPAD_INTERFACE;
    }
    if (OleConvertIStorageToOLESTREAMEx(0, 0, 0, 0, 0, 0, 0) == E_NOTIMPL) {
        checks |= APP_OLE_WORDPAD_STUB;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
