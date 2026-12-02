/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our OLE32.DLL's class objects within one process (ADR-251): a class
 * factory of the program's own registered, found and used to make an object,
 * then revoked; external locks and a disconnection; the thread's message
 * filter; CoLoadLibrary; IsAccelerator over a table from the program's
 * resources. Every reference OLE32 takes is counted. It reports through its
 * exit status (ADR-029).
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

typedef struct Object Object;

typedef struct
{
    long(__stdcall *QueryInterface)(Object *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(Object *This);
    unsigned long(__stdcall *Release)(Object *This);
    long(__stdcall *CreateInstance)(Object *This, void *pUnkOuter, const GUID *riid,
                                    void **ppvObject);
    long(__stdcall *LockServer)(Object *This, int fLock);
} ObjectVtbl;

/* One shape serves as the factory, the objects it makes and the message filter. */
struct Object
{
    const ObjectVtbl *lpVtbl;
    long references;
};

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall LoadAcceleratorsA(void *hInstance, const char *lpTableName);
__declspec(dllimport) long __stdcall OleInitialize(void *pvReserved);
__declspec(dllimport) void __stdcall OleUninitialize(void);
__declspec(dllimport) long __stdcall CoRegisterClassObject(const GUID *rclsid, Object *pUnk,
                                                           unsigned long dwClsContext,
                                                           unsigned long flags,
                                                           unsigned long *lpdwRegister);
__declspec(dllimport) long __stdcall CoRevokeClassObject(unsigned long dwRegister);
__declspec(dllimport) long __stdcall CoGetClassObject(const GUID *rclsid, unsigned long dwClsContext,
                                                      void *pServerInfo, const GUID *riid,
                                                      void **ppv);
__declspec(dllimport) long __stdcall CoCreateInstance(const GUID *rclsid, void *pUnkOuter,
                                                      unsigned long dwClsContext, const GUID *riid,
                                                      void **ppv);
__declspec(dllimport) long __stdcall CoLockObjectExternal(Object *pUnk, int fLock,
                                                          int fLastUnlockReleases);
__declspec(dllimport) long __stdcall CoDisconnectObject(Object *pUnk, unsigned long dwReserved);
__declspec(dllimport) long __stdcall CoRegisterMessageFilter(Object *lpMessageFilter,
                                                             Object **lplpMessageFilter);
__declspec(dllimport) void *__stdcall CoLoadLibrary(unsigned short *lpszLibName, int bAutoFree);
__declspec(dllimport) int __stdcall IsAccelerator(void *hAccel, int cAccelEntries, MSG *lpMsg,
                                                  unsigned short *lpwCmd);

#define S_OK 0L
#define E_NOINTERFACE ((long) 0x80004002UL)
#define REGDB_E_CLASSNOTREG ((long) 0x80040154UL)
#define CO_E_NOTINITIALIZED ((long) 0x800401F0UL)
#define CO_E_OBJNOTREG ((long) 0x800401FBUL)
#define CLSCTX_INPROC_SERVER 0x1UL
#define CLSCTX_LOCAL_SERVER 0x4UL
#define CLSCTX_ALL 0x7UL
#define REGCLS_SINGLEUSE 0UL
#define REGCLS_MULTIPLEUSE 1UL
#define WM_KEYDOWN 0x0100U
#define WM_KEYUP 0x0101U
#define WM_CHAR 0x0102U

static const GUID iid_unknown = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID iid_class_factory = {1, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID test_class = {0x0E1F2A3B, 0x4C5D, 0x6E7F,
                                {0x80, 0x91, 0xA2, 0xB3, 0xC4, 0xD5, 0xE6, 0xF7}};
static const GUID single_class = {0x0E1F2A3C, 0x4C5D, 0x6E7F,
                                  {0x80, 0x91, 0xA2, 0xB3, 0xC4, 0xD5, 0xE6, 0xF7}};
static const GUID unknown_class = {0x12345678, 0x9ABC, 0xDEF0,
                                   {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0}};

static unsigned long checks;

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

static long __stdcall object_query(Object *This, const GUID *riid, void **ppvObject)
{
    if (same_guid(riid, &iid_unknown) || same_guid(riid, &iid_class_factory)) {
        *ppvObject = This;
        This->references++;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static unsigned long __stdcall object_add_ref(Object *This)
{
    return (unsigned long) ++This->references;
}

static unsigned long __stdcall object_release(Object *This)
{
    return (unsigned long) --This->references;
}

static const ObjectVtbl object_methods;
static Object made;

static long __stdcall factory_create(Object *This, void *pUnkOuter, const GUID *riid,
                                     void **ppvObject)
{
    (void) This;
    (void) pUnkOuter;

    return object_query(&made, riid, ppvObject);
}

static long __stdcall factory_lock(Object *This, int fLock)
{
    (void) This;
    (void) fLock;

    return S_OK;
}

static const ObjectVtbl object_methods = {
    object_query, object_add_ref, object_release, factory_create, factory_lock,
};

static Object made = {&object_methods, 0};
static Object factory = {&object_methods, 1};
static Object single_factory = {&object_methods, 1};
static Object filter = {&object_methods, 1};

static void class_checks(void)
{
    unsigned long cookie = 7;
    unsigned long single_cookie = 0;
    void *found = (void *) 1;
    void *object = 0;
    long early;

    early = CoRegisterClassObject(&test_class, &factory, CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE,
                                  &cookie);
    if (early != CO_E_NOTINITIALIZED || cookie != 0 || factory.references != 1 ||
        CoGetClassObject(&test_class, CLSCTX_ALL, 0, &iid_unknown, &found) != CO_E_NOTINITIALIZED ||
        found != 0) {
        return;
    }
    (void) OleInitialize(0);
    if (CoRegisterClassObject(&test_class, &factory, CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE,
                              &cookie) != S_OK ||
        cookie == 0 || factory.references != 2) {
        return;
    }
    checks |= APP_OLE_CLASSES_REGISTERED;

    if (CoGetClassObject(&test_class, CLSCTX_INPROC_SERVER, 0, &iid_class_factory, &found) ==
            S_OK &&
        found == &factory && factory.references == 3 &&
        CoGetClassObject(&unknown_class, CLSCTX_ALL, 0, &iid_class_factory, &found) ==
            REGDB_E_CLASSNOTREG &&
        found == 0) {
        checks |= APP_OLE_CLASSES_FOUND;
    }
    factory.references--;

    if (CoCreateInstance(&test_class, 0, CLSCTX_ALL, &iid_unknown, &object) == S_OK &&
        object == &made && made.references == 1 && factory.references == 2 &&
        CoCreateInstance(&unknown_class, 0, CLSCTX_ALL, &iid_unknown, &object) ==
            REGDB_E_CLASSNOTREG &&
        object == 0) {
        checks |= APP_OLE_CLASSES_CREATED;
    }

    if (CoRegisterClassObject(&single_class, &single_factory, CLSCTX_LOCAL_SERVER,
                              REGCLS_SINGLEUSE, &single_cookie) == S_OK &&
        CoGetClassObject(&single_class, CLSCTX_INPROC_SERVER, 0, &iid_unknown, &found) ==
            REGDB_E_CLASSNOTREG &&
        CoGetClassObject(&single_class, CLSCTX_LOCAL_SERVER, 0, &iid_unknown, &found) == S_OK &&
        CoGetClassObject(&single_class, CLSCTX_LOCAL_SERVER, 0, &iid_unknown, &found) ==
            REGDB_E_CLASSNOTREG &&
        CoRevokeClassObject(single_cookie) == S_OK && single_factory.references == 2) {
        checks |= APP_OLE_CLASSES_SINGLE_USE;
    }

    if (CoRevokeClassObject(cookie) == S_OK && factory.references == 1 &&
        CoRevokeClassObject(cookie) == CO_E_OBJNOTREG &&
        CoGetClassObject(&test_class, CLSCTX_ALL, 0, &iid_unknown, &found) == REGDB_E_CLASSNOTREG) {
        checks |= APP_OLE_CLASSES_REVOKED;
    }
}

static void lock_checks(void)
{
    Object *old = (Object *) 1;
    long base = made.references;

    if (CoLockObjectExternal(&made, 1, 0) == S_OK && CoLockObjectExternal(&made, 1, 0) == S_OK &&
        made.references == base + 2 && CoLockObjectExternal(&made, 0, 1) == S_OK &&
        made.references == base + 1 && CoDisconnectObject(&made, 0) == S_OK &&
        made.references == base && CoLockObjectExternal(&made, 0, 1) == S_OK &&
        made.references == base && CoDisconnectObject(&made, 0) == S_OK && made.references == base) {
        checks |= APP_OLE_CLASSES_LOCKS;
    }

    if (CoRegisterMessageFilter(&filter, &old) == S_OK && old == 0 && filter.references == 2 &&
        CoRegisterMessageFilter(0, &old) == S_OK && old == &filter && filter.references == 2 &&
        CoRegisterMessageFilter(&filter, 0) == S_OK && filter.references == 3 &&
        CoRegisterMessageFilter(0, 0) == S_OK && filter.references == 2) {
        checks |= APP_OLE_CLASSES_FILTER;
    }
}

static void library_checks(void)
{
    static unsigned short ole32[] = L"OLE32.DLL";
    static unsigned short missing[] = L"NOSUCH.DLL";
    void *table = LoadAcceleratorsA(GetModuleHandleA(0), "KEYS");
    MSG f5 = {0, WM_KEYDOWN, 0x74, 0x003F0001L, 0, 0, 0};
    MSG f5_up = {0, WM_KEYUP, 0x74, (long) 0xC03F0001UL, 0, 0, 0};
    MSG x_char = {0, WM_CHAR, 'x', 0x002D0001L, 0, 0, 0};
    MSG c_plain = {0, WM_KEYDOWN, 'C', 0x002E0001L, 0, 0, 0};
    unsigned short command = 0;
    unsigned short char_command = 0;

    if (CoLoadLibrary(ole32, 0) == GetModuleHandleA("OLE32.DLL") && CoLoadLibrary(missing, 0) == 0) {
        checks |= APP_OLE_CLASSES_LIBRARY;
    }
    if (table != 0 && IsAccelerator(table, 3, &f5, &command) && command == 100 &&
        IsAccelerator(table, 3, &x_char, &char_command) && char_command == 101 &&
        !IsAccelerator(table, 3, &f5_up, &command) && !IsAccelerator(table, 3, &c_plain, &command) &&
        !IsAccelerator(table, 0, &f5, &command) && !IsAccelerator(0, 3, &f5, &command)) {
        checks |= APP_OLE_CLASSES_ACCELERATOR;
    }
}

void mainCRTStartup(void)
{
    class_checks();
    lock_checks();
    library_checks();
    OleUninitialize();

    ExitProcess(APP_CHECKS_STATUS(checks));
}
