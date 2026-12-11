/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our OLE32.DLL's start (ADR-251): OleInitialize counted per thread, the task
 * allocator over the process heap, CoTaskMemAlloc and CoTaskMemFree, and a
 * stub that answers E_NOTIMPL and says so on the serial line, once. It
 * reports through its exit status (ADR-029).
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

typedef struct IMalloc IMalloc;

typedef struct
{
    long(__stdcall *QueryInterface)(IMalloc *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(IMalloc *This);
    unsigned long(__stdcall *Release)(IMalloc *This);
    void *(__stdcall *Alloc)(IMalloc *This, unsigned long cb);
    void *(__stdcall *Realloc)(IMalloc *This, void *pv, unsigned long cb);
    void(__stdcall *Free)(IMalloc *This, void *pv);
    unsigned long(__stdcall *GetSize)(IMalloc *This, void *pv);
    int(__stdcall *DidAlloc)(IMalloc *This, void *pv);
    void(__stdcall *HeapMinimize)(IMalloc *This);
} IMallocVtbl;

struct IMalloc
{
    const IMallocVtbl *lpVtbl;
};

__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *start)(void *),
                                                   void *lpParameter,
                                                   unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) long __stdcall OleInitialize(void *pvReserved);
__declspec(dllimport) void __stdcall OleUninitialize(void);
__declspec(dllimport) long __stdcall CoGetMalloc(unsigned long dwMemContext, IMalloc **ppMalloc);
__declspec(dllimport) void *__stdcall CoTaskMemAlloc(unsigned long cb);
__declspec(dllimport) void __stdcall CoTaskMemFree(void *pv);
__declspec(dllimport) long __stdcall StgIsStorageFile(const unsigned short *pwcsName);
__declspec(dllimport) long __stdcall CoInitialize(void *pvReserved);
__declspec(dllimport) void __stdcall CoUninitialize(void);
__declspec(dllimport) long __stdcall CoGetClassObject(const GUID *rclsid, unsigned long dwClsContext,
                                                      void *pServerInfo, const GUID *riid,
                                                      void **ppv);
__declspec(dllimport) long __stdcall OleSetClipboard(void *pDataObj);

#define S_OK 0L
#define S_FALSE 1L
#define E_NOTIMPL ((long) 0x80004001UL)
#define E_NOINTERFACE ((long) 0x80004002UL)
#define E_INVALIDARG ((long) 0x80070057UL)
#define CO_E_NOTINITIALIZED ((long) 0x800401F0UL)
#define REGDB_E_CLASSNOTREG ((long) 0x80040154UL)
#define CLSCTX_INPROC_SERVER 1UL

static const GUID iid_unknown = {0x00000000, 0x0000, 0x0000,
                                 {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const GUID iid_storage = {0x0000000B, 0x0000, 0x0000,
                                 {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

/* A class nobody registers: CoGetClassObject answers whether the thread has COM. */
static const GUID clsid_nobody = {0x5A5A0001, 0x5A5A, 0x5A5A,
                                  {0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x01}};

static unsigned long checks;
static unsigned long before_call;
static int stack_balanced = 1;
static long thread_first;
static long thread_second;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long class_answer(void)
{
    void *factory = 0;

    return CoGetClassObject(&clsid_nobody, CLSCTX_INPROC_SERVER, 0, &iid_unknown, &factory);
}

/*
 * CoInitialize counts the thread's COM as OleInitialize counts its OLE, and
 * OleInitialize brings COM with it: without COM CoGetClassObject answers
 * CO_E_NOTINITIALIZED, and without OLE OleSetClipboard does, whatever COM
 * is still standing.
 */
static int com_right(void)
{
    long none = class_answer();
    long first = CoInitialize(0);
    long second = CoInitialize(0);
    long with_com = class_answer();
    long clipboard_com = OleSetClipboard(0);
    long after;
    long ole;
    long co_after_ole;
    long com_left;
    long clipboard_left;

    CoUninitialize();
    CoUninitialize();
    CoUninitialize();
    after = class_answer();
    ole = OleInitialize(0);
    co_after_ole = CoInitialize(0);
    OleUninitialize();
    com_left = class_answer();
    clipboard_left = OleSetClipboard(0);
    CoUninitialize();

    return none == CO_E_NOTINITIALIZED && first == S_OK && second == S_FALSE &&
           with_com == REGDB_E_CLASSNOTREG && clipboard_com == CO_E_NOTINITIALIZED &&
           after == CO_E_NOTINITIALIZED && ole == S_OK && co_after_ole == S_FALSE &&
           com_left == REGDB_E_CLASSNOTREG && clipboard_left == CO_E_NOTINITIALIZED &&
           class_answer() == CO_E_NOTINITIALIZED;
}

/* A thread of its own counts from nothing, whatever the first thread did. */
static unsigned long __stdcall other_thread(void *parameter)
{
    (void) parameter;
    thread_first = OleInitialize(0);
    thread_second = OleInitialize(0);
    OleUninitialize();
    OleUninitialize();

    return 0;
}

static void malloc_checks(void)
{
    IMalloc *task = 0;
    IMalloc *shared = (IMalloc *) 1;
    void *same = 0;
    void *other = (void *) 1;
    unsigned char *block;
    long task_answer;
    long shared_answer;

    CALL(task_answer = CoGetMalloc(1, &task));
    CALL(shared_answer = CoGetMalloc(2, &shared));
    if (task_answer != S_OK || task == 0 || shared_answer != E_INVALIDARG || shared != 0) {
        return;
    }
    if (task->lpVtbl->QueryInterface(task, &iid_unknown, &same) != S_OK || same != task ||
        task->lpVtbl->QueryInterface(task, &iid_storage, &other) != E_NOINTERFACE ||
        other != 0) {
        return;
    }

    CALL(block = task->lpVtbl->Alloc(task, 10));
    if (block == 0 || task->lpVtbl->GetSize(task, block) < 10) {
        return;
    }
    for (int index = 0; index < 10; index++) {
        block[index] = (unsigned char) (index + 1);
    }
    CALL(block = task->lpVtbl->Realloc(task, block, 4000));
    if (block == 0 || block[0] != 1 || block[9] != 10 || task->lpVtbl->GetSize(task, block) < 4000 ||
        task->lpVtbl->GetSize(task, 0) != 0xFFFFFFFFUL) {
        return;
    }
    if (task->lpVtbl->Realloc(task, block, 0) != 0) {
        return;
    }
    CALL(block = task->lpVtbl->Realloc(task, 0, 8));
    CALL(task->lpVtbl->Free(task, block));
    CALL(task->lpVtbl->Free(task, 0));
    (void) task->lpVtbl->Release(task);
    checks |= APP_OLE_INIT_MALLOC;
}

void mainCRTStartup(void)
{
    long first;
    long second;
    long third;
    unsigned char *memory;
    void *thread;

    if (com_right()) {
        checks |= APP_OLE_INIT_COM;
    }

    CALL(first = OleInitialize(0));
    CALL(second = OleInitialize(0));
    CALL(OleUninitialize());
    CALL(OleUninitialize());
    CALL(OleUninitialize());
    CALL(third = OleInitialize(0));
    if (first == S_OK && second == S_FALSE && third == S_OK) {
        checks |= APP_OLE_INIT_COUNTS;
    }

    thread = CreateThread(0, 0, other_thread, 0, 0, 0);
    if (thread != 0 && WaitForSingleObject(thread, 5000) == 0 && thread_first == S_OK &&
        thread_second == S_FALSE) {
        checks |= APP_OLE_INIT_THREAD;
    }
    if (thread != 0) {
        (void) CloseHandle(thread);
    }

    malloc_checks();

    CALL(memory = CoTaskMemAlloc(32));
    if (memory != 0) {
        memory[31] = 0x5A;
        CALL(CoTaskMemFree(memory));
        CALL(CoTaskMemFree(0));
        checks |= APP_OLE_INIT_TASK_MEMORY;
    }

    if (StgIsStorageFile(0) == E_NOTIMPL && StgIsStorageFile(0) == E_NOTIMPL) {
        checks |= APP_OLE_INIT_STUB;
    }
    CALL(OleUninitialize());

    if (stack_balanced) {
        checks |= APP_OLE_INIT_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
