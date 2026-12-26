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
 * What the registry says of classes (ADR-251), read from HKEY_CLASSES_ROOT as
 * OLE 2 laid it out: "<ProgID>\CLSID", and under "CLSID\{...}" the user type,
 * "ProgID", "AuxUserType\<form>", "MiscStatus[\<aspect>]", "TreatAs" and
 * "AutoConvertTo". Which error a missing key gives is Windows NT's
 * (PROVISIONAL), but for OleGetAutoConvert's.
 */

#include "ole32.h"

#define KEY_SIZE 160
#define VALUE_SIZE 260

#define USERCLASSTYPE_FULL 1UL

/* A key's default value; FALSE when there is no such key. */
static BOOL class_value(const char *key, char *value)
{
    LONG size = VALUE_SIZE;

    return RegQueryValueA(HKEY_CLASSES_ROOT, key, value, &size) == ERROR_SUCCESS;
}

static BOOL class_known(const GUID *clsid)
{
    char key[KEY_SIZE];
    HKEY opened;

    ole32_class_key(clsid, 0, key, sizeof(key));
    if (RegOpenKeyA(HKEY_CLASSES_ROOT, key, &opened) != ERROR_SUCCESS) {
        return FALSE;
    }
    (void) RegCloseKey(opened);

    return TRUE;
}

/* A value of the class's key, or of a key below it, as a wide string in task memory. */
static HRESULT class_string(const GUID *clsid, const char *below, OLECHAR **out)
{
    char key[KEY_SIZE];
    char value[VALUE_SIZE];

    *out = 0;
    ole32_class_key(clsid, below, key, sizeof(key));
    if (!class_value(key, value) || value[0] == 0) {
        return class_known(clsid) ? REGDB_E_READREGDB : REGDB_E_CLASSNOTREG;
    }
    *out = ole32_wide_copy(value);

    return *out != 0 ? S_OK : E_OUTOFMEMORY;
}

HRESULT WINAPI CLSIDFromProgID(const OLECHAR *lpszProgID, CLSID *lpclsid)
{
    char key[KEY_SIZE];
    char value[VALUE_SIZE];
    int length;

    *lpclsid = ole32_guid_null;
    if (lpszProgID == 0 || !ole32_text_of_wide(lpszProgID, key, KEY_SIZE - 7)) {
        return CO_E_CLASSSTRING;
    }
    length = lstrlenA(key);
    lstrcpyA(key + length, "\\CLSID");
    if (!class_value(key, value) || !ole32_guid_from_text(value, lpclsid)) {
        *lpclsid = ole32_guid_null;
        return CO_E_CLASSSTRING;
    }

    return S_OK;
}

/*
 * A class of OLE 1's (PROVISIONAL): its key holds an Ole1Class key, and the
 * CLSID is in one of the two ranges OLE 1 classes are given, {0003xxxx-...}
 * and {0004xxxx-...}.
 */
BOOL WINAPI CoIsOle1Class(REFCLSID rclsid)
{
    char key[KEY_SIZE];
    char value[VALUE_SIZE];
    DWORD range;

    ole32_class_key(rclsid, "Ole1Class", key, sizeof(key));
    if (!class_value(key, value)) {
        return FALSE;
    }
    range = rclsid->Data1 >> 16;

    return range == 3 || range == 4;
}

HRESULT WINAPI ProgIDFromCLSID(REFCLSID clsid, OLECHAR **lplpszProgID)
{
    HRESULT answer = class_string(clsid, "ProgID", lplpszProgID);

    return answer == REGDB_E_READREGDB ? REGDB_E_CLASSNOTREG : answer;
}

/* The full name for USERCLASSTYPE_FULL, and for the other forms when they have none of their own.
 */
HRESULT WINAPI OleRegGetUserType(REFCLSID clsid, DWORD dwFormOfType, OLECHAR **pszUserType)
{
    if (dwFormOfType != USERCLASSTYPE_FULL) {
        char below[24] = "AuxUserType\\0";

        below[12] = (char) ('0' + (dwFormOfType % 10));
        if (class_string(clsid, below, pszUserType) == S_OK) {
            return S_OK;
        }
    }

    return class_string(clsid, 0, pszUserType);
}

static DWORD decimal_of(const char *text)
{
    DWORD value = 0;

    for (; *text >= '0' && *text <= '9'; text++) {
        value = value * 10 + (DWORD) (*text - '0');
    }

    return value;
}

/* The aspect's own status, else MiscStatus's, else 0 for a class with none. */
HRESULT WINAPI OleRegGetMiscStatus(REFCLSID clsid, DWORD dwAspect, DWORD *pdwStatus)
{
    char key[KEY_SIZE];
    char value[VALUE_SIZE];
    char below[24] = "MiscStatus\\0";

    *pdwStatus = 0;
    if (!class_known(clsid)) {
        return REGDB_E_CLASSNOTREG;
    }
    below[11] = (char) ('0' + (dwAspect % 10));
    ole32_class_key(clsid, below, key, sizeof(key));
    if (class_value(key, value)) {
        *pdwStatus = decimal_of(value);
        return S_OK;
    }
    ole32_class_key(clsid, "MiscStatus", key, sizeof(key));
    if (class_value(key, value)) {
        *pdwStatus = decimal_of(value);
    }

    return S_OK;
}

/* "TreatAs" names the new class, or goes for the null class. */
HRESULT WINAPI CoTreatAsClass(REFCLSID clsidOld, REFCLSID clsidNew)
{
    char key[KEY_SIZE];
    char guid[OLE32_GUID_CHARS];
    HKEY opened;
    LONG answer;

    ole32_class_key(clsidOld, 0, key, sizeof(key));
    if (RegOpenKeyA(HKEY_CLASSES_ROOT, key, &opened) != ERROR_SUCCESS) {
        return REGDB_E_CLASSNOTREG;
    }
    if (ole_guid_equal(clsidNew, &ole32_guid_null)) {
        (void) RegDeleteKeyA(opened, "TreatAs");
        (void) RegCloseKey(opened);
        return S_OK;
    }
    ole32_guid_to_text(clsidNew, guid);
    answer = RegSetValueA(opened, "TreatAs", REG_SZ, guid, OLE32_GUID_CHARS - 1);
    (void) RegCloseKey(opened);

    return answer == ERROR_SUCCESS ? S_OK : REGDB_E_WRITEREGDB;
}

/*
 * The class whose objects this one's are to become as a container loads them,
 * and the null class for any failure (Q119OLE convert); a key whose text
 * names no class fails as such a text does (PROVISIONAL).
 */
HRESULT WINAPI OleGetAutoConvert(REFCLSID clsidOld, CLSID *pClsidNew)
{
    char key[KEY_SIZE];
    char value[VALUE_SIZE];

    *pClsidNew = ole32_guid_null;
    if (!class_known(clsidOld)) {
        return REGDB_E_CLASSNOTREG;
    }
    ole32_class_key(clsidOld, "AutoConvertTo", key, sizeof(key));
    if (!class_value(key, value)) {
        return REGDB_E_KEYMISSING;
    }
    if (!ole32_guid_from_text(value, pClsidNew)) {
        *pClsidNew = ole32_guid_null;
        return CO_E_CLASSSTRING;
    }

    return S_OK;
}
