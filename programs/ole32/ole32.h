/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _OLE32_H_
#define _OLE32_H_

#include "ole.h"

/* What OLE32's files share. */

/* "{XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX}" and its NUL. */
#define OLE32_GUID_CHARS 39

#define CO_E_CLASSSTRING ((HRESULT) 0x800401F3UL)
#define CO_E_IIDSTRING ((HRESULT) 0x800401F4UL)
#define REGDB_E_READREGDB ((HRESULT) 0x80040150UL)
#define REGDB_E_WRITEREGDB ((HRESULT) 0x80040151UL)
#define REGDB_E_CLASSNOTREG ((HRESULT) 0x80040154UL)

extern const GUID ole32_guid_null;

/* OLE32's own exports that its other files call. */
void *WINAPI CoTaskMemAlloc(ULONG cb);
void WINAPI CoTaskMemFree(void *pv);
HRESULT WINAPI CLSIDFromProgID(const OLECHAR *lpszProgID, CLSID *lpclsid);

extern const IID ole32_iid_unknown;
extern const IID ole32_iid_class_factory;

/** @brief Whether the calling thread's OleInitialize calls outnumber its OleUninitialize calls */
BOOL ole32_initialized(void);

/** @brief Reads a GUID's braced text; FALSE unless it is exactly that */
BOOL ole32_guid_from_text(const char *text, GUID *out);

BOOL ole32_guid_from_wide(const OLECHAR *text, GUID *out);

void ole32_guid_to_text(const GUID *guid, char out[OLE32_GUID_CHARS]);

void ole32_guid_to_wide(const GUID *guid, OLECHAR out[OLE32_GUID_CHARS]);

/** @brief A copy of the text as a wide string in task memory, or NULL */
OLECHAR *ole32_wide_copy(const char *text);

/** @brief A wide string as ANSI text; FALSE when it does not fit */
BOOL ole32_text_of_wide(const OLECHAR *wide, char *out, int size);

/** @brief "CLSID\{...}" with @p below after it when not NULL, as a key of HKEY_CLASSES_ROOT */
void ole32_class_key(const GUID *clsid, const char *below, char *out, int size);

#endif /* _OLE32_H_ */
