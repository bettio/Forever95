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
#define REGDB_E_KEYMISSING ((HRESULT) 0x80040152UL)
#define REGDB_E_CLASSNOTREG ((HRESULT) 0x80040154UL)

extern const GUID ole32_guid_null;

/* OLE32's own exports that its other files call. */
void *WINAPI CoTaskMemAlloc(ULONG cb);
void WINAPI CoTaskMemFree(void *pv);
HRESULT WINAPI CLSIDFromProgID(const OLECHAR *lpszProgID, CLSID *lpclsid);
HRESULT WINAPI ProgIDFromCLSID(REFCLSID clsid, OLECHAR **lplpszProgID);
HRESULT WINAPI CreateGenericComposite(IMoniker *pmkFirst, IMoniker *pmkRest,
                                      IMoniker **ppmkComposite);
HRESULT WINAPI GetRunningObjectTable(DWORD reserved, IRunningObjectTable **pprot);
HRESULT WINAPI CoLockObjectExternal(IUnknown *pUnk, BOOL fLock, BOOL fLastUnlockReleases);

extern const IID ole32_iid_unknown;
extern const IID ole32_iid_class_factory;

/** @brief Whether the calling thread's OleInitialize calls outnumber its OleUninitialize calls */
BOOL ole32_initialized(void);

/** @brief Whether the calling thread has COM: a CoInitialize or OleInitialize still standing */
BOOL ole32_com_initialized(void);

/* A block of Global memory with its size, which streams over it share (memory.c). */
typedef struct Ole32Block Ole32Block;

/* What a storage's stream asks of the element it is (storage.c). */
typedef struct Ole32StreamOwner
{
    void (*add_ref)(void *element);
    void (*release)(void *element);
    /** @brief Fills in the element's name, mode and times over the block's own STATSTG */
    HRESULT (*stat)(void *element, STATSTG *out, DWORD flags);
} Ole32StreamOwner;

/** @brief A new empty block, freed with its last holder */
Ole32Block *ole32_block_new(void);
void ole32_block_add_ref(Ole32Block *block);
void ole32_block_release(Ole32Block *block);
ULONG ole32_block_size(const Ole32Block *block);
ULONG ole32_block_read(const Ole32Block *block, ULONG offset, void *out, ULONG count);
HRESULT ole32_block_write(Ole32Block *block, ULONG offset, const void *in, ULONG count);

/** @brief A stream over a storage's block, which holds the element while it is open */
IStream *ole32_stream_on_block(Ole32Block *block, const Ole32StreamOwner *owner, void *element);

/** @brief The storage tree lock bytes of ours keep, or NULL */
void *ole32_lock_bytes_tree(ILockBytes *lock_bytes);

/**
 * @brief Gives lock bytes of ours a tree to keep, dropping the one they had;
 *        FALSE for lock bytes that are not ours
 */
BOOL ole32_lock_bytes_keep_tree(ILockBytes *lock_bytes, void *tree, void (*drop_tree)(void *tree));

/* OLE32's own module, for the windows it makes. */
extern HINSTANCE ole32_instance;

/** @brief The thread's last OleUninitialize: OLE's clipboard window goes, if it is the thread's */
void ole32_clipboard_thread_ends(void);

/** @brief An enumerator over a copy of the formats (data.c) */
HRESULT ole32_format_list(const FORMATETC *formats, ULONG count, IEnumFORMATETC **out);

HANDLE WINAPI OleDuplicateData(HANDLE hSrc, CLIPFORMAT cfFormat, UINT uiFlags);
void WINAPI ReleaseStgMedium(STGMEDIUM *pmedium);

/** @brief Readies CoCreateGuid's lock, as the DLL is loaded; ole32_guids_end gives it back */
void ole32_guids_begin(void);

void ole32_guids_end(void);

/** @brief Reads a GUID's braced text; FALSE unless it is exactly that */
BOOL ole32_guid_from_text(const char *text, GUID *out);

BOOL ole32_guid_from_wide(const OLECHAR *text, GUID *out);

void ole32_guid_to_text(const GUID *guid, char out[OLE32_GUID_CHARS]);

void ole32_guid_to_wide(const GUID *guid, OLECHAR out[OLE32_GUID_CHARS]);

/** @brief A copy of the text as a wide string in task memory, or NULL */
OLECHAR *ole32_wide_copy(const char *text);

/** @brief A wide string as ANSI text; FALSE when it does not fit */
BOOL ole32_text_of_wide(const OLECHAR *wide, char *out, int size);

/**
 * @brief The class object of a class OLE32 serves for a DLL it stands in for (shell_link.c):
 *        CLSID_ShellLink while HKEY_CLASSES_ROOT names SHELL32.DLL its server
 *
 * @return REGDB_E_CLASSNOTREG for any other class
 */
HRESULT ole32_served_class(REFCLSID rclsid, REFIID riid, void **ppv);

/** @brief "CLSID\{...}" with @p below after it when not NULL, as a key of HKEY_CLASSES_ROOT */
void ole32_class_key(const GUID *clsid, const char *below, char *out, int size);

#endif /* _OLE32_H_ */
