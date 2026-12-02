/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What our OLE32.DLL lends a server (ADR-251): file, item and composite
 * monikers named, compared and composed; the running object table, which
 * holds what is registered in it, as MFC registers a document's file; a bind
 * context; the two advise holders telling their watchers; a window's drop
 * target; the running-state calls with and without IRunnableObject; and
 * DoDragDrop's stub. Every reference OLE32 takes is counted. It reports
 * through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

#include "ole_fixture.h"

typedef struct IMoniker IMoniker;

typedef struct
{
    long(__stdcall *QueryInterface)(IMoniker *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(IMoniker *This);
    unsigned long(__stdcall *Release)(IMoniker *This);
    long(__stdcall *GetClassID)(IMoniker *This, GUID *pClassID);
    void *persist[4];
    long(__stdcall *BindToObject)(IMoniker *This, void *pbc, IMoniker *pmkToLeft,
                                  const GUID *riidResult, void **ppvResult);
    void *bind_to_storage;
    void *reduce;
    long(__stdcall *ComposeWith)(IMoniker *This, IMoniker *pmkRight, int fOnlyIfNotGeneric,
                                 IMoniker **ppmkComposite);
    void *enumerate;
    long(__stdcall *IsEqual)(IMoniker *This, IMoniker *pmkOtherMoniker);
    long(__stdcall *Hash)(IMoniker *This, unsigned long *pdwHash);
    long(__stdcall *IsRunning)(IMoniker *This, void *pbc, IMoniker *pmkToLeft,
                               IMoniker *pmkNewlyRunning);
    void *rest[3];
    void *relative_path;
    long(__stdcall *GetDisplayName)(IMoniker *This, void *pbc, IMoniker *pmkToLeft,
                                    OLECHAR **ppszDisplayName);
    void *parse;
    long(__stdcall *IsSystemMoniker)(IMoniker *This, unsigned long *pdwMksys);
} IMonikerVtbl;

struct IMoniker
{
    const IMonikerVtbl *lpVtbl;
};

typedef struct ITable ITable;

typedef struct
{
    long(__stdcall *QueryInterface)(ITable *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(ITable *This);
    unsigned long(__stdcall *Release)(ITable *This);
    long(__stdcall *Register)(ITable *This, unsigned long grfFlags, void *punkObject,
                              IMoniker *pmkObjectName, unsigned long *pdwRegister);
    long(__stdcall *Revoke)(ITable *This, unsigned long dwRegister);
    long(__stdcall *IsRunning)(ITable *This, IMoniker *pmkObjectName);
    long(__stdcall *GetObject)(ITable *This, IMoniker *pmkObjectName, void **ppunkObject);
    long(__stdcall *NoteChangeTime)(ITable *This, unsigned long dwRegister, FILETIME *pfiletime);
    long(__stdcall *GetTimeOfLastChange)(ITable *This, IMoniker *pmkObjectName,
                                         FILETIME *pfiletime);
} ITableVtbl;

struct ITable
{
    const ITableVtbl *lpVtbl;
};

typedef struct IContext IContext;

typedef struct
{
    long(__stdcall *QueryInterface)(IContext *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(IContext *This);
    unsigned long(__stdcall *Release)(IContext *This);
    long(__stdcall *RegisterObjectBound)(IContext *This, void *punk);
    long(__stdcall *RevokeObjectBound)(IContext *This, void *punk);
    long(__stdcall *ReleaseBoundObjects)(IContext *This);
    void *options[2];
    long(__stdcall *GetRunningObjectTable)(IContext *This, ITable **pprot);
    long(__stdcall *RegisterObjectParam)(IContext *This, OLECHAR *pszKey, void *punk);
    long(__stdcall *GetObjectParam)(IContext *This, OLECHAR *pszKey, void **ppunk);
    void *enumerate;
    long(__stdcall *RevokeObjectParam)(IContext *This, OLECHAR *pszKey);
} IContextVtbl;

struct IContext
{
    const IContextVtbl *lpVtbl;
};

typedef struct IHolder IHolder;

typedef struct
{
    long(__stdcall *QueryInterface)(IHolder *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(IHolder *This);
    unsigned long(__stdcall *Release)(IHolder *This);
    long(__stdcall *Advise)(IHolder *This, void *pAdvise, unsigned long *pdwConnection);
    long(__stdcall *Unadvise)(IHolder *This, unsigned long dwConnection);
    void *enumerate;
    long(__stdcall *SendOnRename)(IHolder *This, IMoniker *pmk);
    long(__stdcall *SendOnSave)(IHolder *This);
    long(__stdcall *SendOnClose)(IHolder *This);
} IHolderVtbl;

struct IHolder
{
    const IHolderVtbl *lpVtbl;
};

typedef struct IDataHolder IDataHolder;

typedef struct
{
    long(__stdcall *QueryInterface)(IDataHolder *This, const GUID *riid, void **ppvObject);
    unsigned long(__stdcall *AddRef)(IDataHolder *This);
    unsigned long(__stdcall *Release)(IDataHolder *This);
    long(__stdcall *Advise)(IDataHolder *This, void *pDataObject, FORMATETC *pFetc,
                            unsigned long advf, void *pAdvise, unsigned long *pdwConnection);
    long(__stdcall *Unadvise)(IDataHolder *This, unsigned long dwConnection);
    void *enumerate;
    long(__stdcall *SendOnDataChange)(IDataHolder *This, void *pDataObject,
                                      unsigned long dwReserved, unsigned long advf);
} IDataHolderVtbl;

struct IDataHolder
{
    const IDataHolderVtbl *lpVtbl;
};

typedef struct
{
    unsigned int style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

__declspec(dllimport) void *__stdcall GlobalAlloc(unsigned int uFlags, unsigned long dwBytes);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int x, int y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance,
                                                      void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall OleInitialize(void *pvReserved);
__declspec(dllimport) void __stdcall OleUninitialize(void);
__declspec(dllimport) void __stdcall CoTaskMemFree(void *pv);
__declspec(dllimport) long __stdcall CreateFileMoniker(OLECHAR *lpszPathName, IMoniker **ppmk);
__declspec(dllimport) long __stdcall CreateItemMoniker(OLECHAR *lpszDelim, OLECHAR *lpszItem,
                                                       IMoniker **ppmk);
__declspec(dllimport) long __stdcall CreateGenericComposite(IMoniker *pmkFirst, IMoniker *pmkRest,
                                                            IMoniker **ppmkComposite);
__declspec(dllimport) long __stdcall GetRunningObjectTable(unsigned long reserved, ITable **pprot);
__declspec(dllimport) long __stdcall CreateBindCtx(unsigned long reserved, IContext **ppbc);
__declspec(dllimport) long __stdcall CreateOleAdviseHolder(IHolder **ppOAHolder);
__declspec(dllimport) long __stdcall CreateDataAdviseHolder(IDataHolder **ppDAHolder);
__declspec(dllimport) long __stdcall RegisterDragDrop(void *hwnd, void *pDropTarget);
__declspec(dllimport) long __stdcall RevokeDragDrop(void *hwnd);
__declspec(dllimport) long __stdcall DoDragDrop(void *pDataObj, void *pDropSource,
                                                unsigned long dwOKEffects,
                                                unsigned long *pdwEffect);
__declspec(dllimport) int __stdcall OleIsRunning(void *pObject);
__declspec(dllimport) long __stdcall OleRun(void *pUnknown);
__declspec(dllimport) long __stdcall OleLockRunning(void *pUnknown, int fLock,
                                                    int fLastUnlockCloses);
__declspec(dllimport) long __stdcall OleSetContainedObject(void *pUnknown, int fContained);
__declspec(dllimport) long __stdcall OleNoteObjectVisible(void *pUnknown, int fVisible);

#define MK_S_MONIKERALREADYREGISTERED 0x000401E7L
#define MK_E_NEEDGENERIC ((long) 0x80040002UL)
#define MK_E_UNAVAILABLE ((long) 0x800401E3UL)
#define OLE_E_NOCONNECTION ((long) 0x80040004UL)
#define E_FAIL ((long) 0x80004005UL)
#define E_OUTOFMEMORY ((long) 0x8007000EUL)
#define DRAGDROP_S_CANCEL 0x00040101L
#define DRAGDROP_E_NOTREGISTERED ((long) 0x80040100UL)
#define DRAGDROP_E_ALREADYREGISTERED ((long) 0x80040101UL)
#define DRAGDROP_E_INVALIDHWND ((long) 0x80040102UL)
#define ADVF_NODATA 1UL
#define ADVF_PRIMEFIRST 2UL
#define ADVF_ONLYONCE 4UL
#define GMEM_MOVEABLE 0x0002U
#define CF_TEXT 1U

static const GUID iid_unknown = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID iid_runnable = {0x00000126, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID file_moniker_class = {0x00000303, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

static OLECHAR path[] = L"C:\\PAINT\\TEST.BMP";
static OLECHAR path_lower[] = L"c:\\paint\\test.bmp";
static OLECHAR other_path[] = L"C:\\PAINT\\OTHER.BMP";
static OLECHAR bang[] = L"!";
static OLECHAR item_name[] = L"Item1";
static OLECHAR key[] = L"Key";

static unsigned long checks;

/*
 * One shape for every object the program lends: it counts its references
 * and what it is told; as a runnable object it answers IRunnableObject, as a
 * data object it gives text, as a watcher it counts each notice.
 */
typedef struct Thing
{
    const void *lpVtbl;
    long references;
    int runnable;
    int runs;
    int contained;
    int data_changes;
    int data_with_text;
    int renames;
    int saves;
    int closes;
} Thing;

static long __stdcall thing_query(Thing *This, const GUID *riid, void **ppvObject)
{
    if (ole_same(riid, &iid_unknown, sizeof(GUID)) ||
        (This->runnable && ole_same(riid, &iid_runnable, sizeof(GUID)))) {
        *ppvObject = This;
        This->references++;
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static unsigned long __stdcall thing_add_ref(Thing *This)
{
    return (unsigned long) ++This->references;
}

static unsigned long __stdcall thing_release(Thing *This)
{
    return (unsigned long) --This->references;
}

/* As IRunnableObject: GetRunningClass, Run, IsRunning, LockRunning, SetContainedObject. */
static long __stdcall runnable_class(Thing *This, GUID *pclsid)
{
    (void) This;
    (void) pclsid;

    return E_NOTIMPL;
}

static long __stdcall runnable_run(Thing *This, void *pbc)
{
    (void) pbc;
    This->runs++;

    return S_OK;
}

static int __stdcall runnable_is_running(Thing *This)
{
    return This->runs != 0;
}

static long __stdcall runnable_lock(Thing *This, int fLock, int fLastUnlockCloses)
{
    (void) fLastUnlockCloses;
    This->references += fLock ? 1 : -1;

    return S_OK;
}

static long __stdcall runnable_contained(Thing *This, int fContained)
{
    This->contained = fContained;

    return S_OK;
}

static const struct
{
    void *query;
    void *add_ref;
    void *release;
    void *methods[5];
} runnable_methods = {
    thing_query,
    thing_add_ref,
    thing_release,
    {runnable_class, runnable_run, runnable_is_running, runnable_lock, runnable_contained},
};

/* As IAdviseSink: OnDataChange, OnViewChange, OnRename, OnSave, OnClose. */
static void __stdcall sink_data(Thing *This, FORMATETC *pFormatetc, STGMEDIUM *pStgmed)
{
    (void) pFormatetc;
    This->data_changes++;
    if (pStgmed->tymed == TYMED_HGLOBAL && pStgmed->handle != 0) {
        This->data_with_text++;
    }
}

static void __stdcall sink_view(Thing *This, unsigned long dwAspect, long lindex)
{
    (void) This;
    (void) dwAspect;
    (void) lindex;
}

static void __stdcall sink_rename(Thing *This, IMoniker *pmk)
{
    (void) pmk;
    This->renames++;
}

static void __stdcall sink_save(Thing *This)
{
    This->saves++;
}

static void __stdcall sink_close(Thing *This)
{
    This->closes++;
}

static const struct
{
    void *query;
    void *add_ref;
    void *release;
    void *methods[5];
} sink_methods = {
    thing_query, thing_add_ref, thing_release,
    {sink_data, sink_view, sink_rename, sink_save, sink_close},
};

/* As IDataObject, as far as a data advise holder asks: GetData of text. */
static long __stdcall source_get_data(Thing *This, FORMATETC *pformatetcIn, STGMEDIUM *pmedium)
{
    (void) This;
    if (pformatetcIn->cfFormat != CF_TEXT) {
        return DV_E_FORMATETC;
    }
    pmedium->tymed = TYMED_HGLOBAL;
    pmedium->handle = GlobalAlloc(GMEM_MOVEABLE, 4);
    pmedium->pUnkForRelease = 0;

    return pmedium->handle != 0 ? S_OK : E_OUTOFMEMORY;
}

static const struct
{
    void *query;
    void *add_ref;
    void *release;
    void *get_data;
} source_methods = {thing_query, thing_add_ref, thing_release, source_get_data};

static Thing plain = {&sink_methods, 1, 0, 0, 0, 0, 0, 0, 0, 0};
static Thing runnable = {&runnable_methods, 1, 1, 0, 0, 0, 0, 0, 0, 0};
static Thing watcher = {&sink_methods, 1, 0, 0, 0, 0, 0, 0, 0, 0};
static Thing other_watcher = {&sink_methods, 1, 0, 0, 0, 0, 0, 0, 0, 0};
static Thing source = {&source_methods, 1, 0, 0, 0, 0, 0, 0, 0, 0};

static int named(IMoniker *moniker, const char *text)
{
    OLECHAR *name = 0;
    int same = moniker->lpVtbl->GetDisplayName(moniker, 0, 0, &name) == S_OK &&
               ole_same_text(name, text);

    CoTaskMemFree(name);

    return same;
}

static void moniker_checks(IMoniker *file)
{
    IMoniker *lower = 0;
    IMoniker *other = 0;
    IMoniker *item = 0;
    IMoniker *composite = 0;
    IMoniker *composed = (IMoniker *) 1;
    unsigned long kind = 0;
    unsigned long hash = 0;
    unsigned long lower_hash = 1;
    GUID class_id;

    if (CreateFileMoniker(path_lower, &lower) == S_OK && CreateFileMoniker(other_path, &other) == S_OK &&
        CreateItemMoniker(bang, item_name, &item) == S_OK && named(file, "C:\\PAINT\\TEST.BMP") &&
        named(item, "!Item1") && file->lpVtbl->IsSystemMoniker(file, &kind) == S_OK && kind == 2 &&
        file->lpVtbl->GetClassID(file, &class_id) == S_OK &&
        ole_same(&class_id, &file_moniker_class, sizeof(GUID)) &&
        file->lpVtbl->IsEqual(file, lower) == S_OK && file->lpVtbl->IsEqual(file, other) == S_FALSE &&
        file->lpVtbl->IsEqual(file, item) == S_FALSE && file->lpVtbl->Hash(file, &hash) == S_OK &&
        lower->lpVtbl->Hash(lower, &lower_hash) == S_OK && hash == lower_hash &&
        CreateGenericComposite(file, item, &composite) == S_OK &&
        named(composite, "C:\\PAINT\\TEST.BMP!Item1") &&
        composite->lpVtbl->IsSystemMoniker(composite, &kind) == S_OK && kind == 1 &&
        file->lpVtbl->ComposeWith(file, item, 1, &composed) == MK_E_NEEDGENERIC && composed == 0 &&
        file->lpVtbl->ComposeWith(file, item, 0, &composed) == S_OK &&
        composite->lpVtbl->IsEqual(composite, composed) == S_OK) {
        checks |= APP_OLE_OBJECTS_MONIKERS;
    }
    if (composed != 0 && composed != (IMoniker *) 1) {
        (void) composed->lpVtbl->Release(composed);
    }
    if (composite != 0) {
        (void) composite->lpVtbl->Release(composite);
    }
    if (item != 0) {
        (void) item->lpVtbl->Release(item);
    }
    if (other != 0) {
        (void) other->lpVtbl->Release(other);
    }
    if (lower != 0) {
        (void) lower->lpVtbl->Release(lower);
    }
}

static void table_checks(IMoniker *file)
{
    ITable *table = 0;
    IMoniker *lower = 0;
    void *found = 0;
    unsigned long cookie = 0;
    unsigned long again = 0;
    FILETIME when = {0x12345678, 0x01B00000};
    FILETIME read = {0, 0};

    if (GetRunningObjectTable(1, &table) != E_INVALIDARG || GetRunningObjectTable(0, &table) != S_OK ||
        CreateFileMoniker(path_lower, &lower) != S_OK) {
        return;
    }
    if (table->lpVtbl->IsRunning(table, file) == S_FALSE &&
        table->lpVtbl->Register(table, 0, &plain, file, &cookie) == S_OK && cookie != 0 &&
        plain.references == 2 && table->lpVtbl->IsRunning(table, lower) == S_OK &&
        lower->lpVtbl->IsRunning(lower, 0, 0, 0) == S_OK &&
        table->lpVtbl->GetObject(table, lower, &found) == S_OK && found == &plain &&
        plain.references == 3 &&
        lower->lpVtbl->BindToObject(lower, 0, 0, &iid_unknown, &found) == S_OK &&
        plain.references == 4 && table->lpVtbl->NoteChangeTime(table, cookie, &when) == S_OK &&
        table->lpVtbl->GetTimeOfLastChange(table, lower, &read) == S_OK &&
        ole_same(&read, &when, sizeof(when)) &&
        table->lpVtbl->Register(table, 0, &plain, lower, &again) == MK_S_MONIKERALREADYREGISTERED &&
        table->lpVtbl->Revoke(table, again) == S_OK && table->lpVtbl->Revoke(table, cookie) == S_OK &&
        plain.references == 3 && table->lpVtbl->Revoke(table, cookie) == E_INVALIDARG &&
        table->lpVtbl->IsRunning(table, file) == S_FALSE &&
        table->lpVtbl->GetObject(table, file, &found) == MK_E_UNAVAILABLE && found == 0) {
        checks |= APP_OLE_OBJECTS_RUNNING_TABLE;
    }
    plain.references = 1;
    (void) lower->lpVtbl->Release(lower);
    (void) table->lpVtbl->Release(table);
}

static void context_checks(void)
{
    IContext *context = 0;
    ITable *table = 0;
    ITable *from_context = 0;
    void *found = 0;

    if (CreateBindCtx(0, &context) == S_OK &&
        context->lpVtbl->RegisterObjectBound(context, &plain) == S_OK && plain.references == 2 &&
        context->lpVtbl->ReleaseBoundObjects(context) == S_OK && plain.references == 1 &&
        context->lpVtbl->RegisterObjectParam(context, key, &plain) == S_OK &&
        context->lpVtbl->GetObjectParam(context, key, &found) == S_OK && found == &plain &&
        plain.references == 3 && context->lpVtbl->RevokeObjectParam(context, key) == S_OK &&
        context->lpVtbl->GetObjectParam(context, key, &found) == E_FAIL &&
        GetRunningObjectTable(0, &table) == S_OK &&
        context->lpVtbl->GetRunningObjectTable(context, &from_context) == S_OK &&
        table == from_context && context->lpVtbl->RegisterObjectBound(context, &plain) == S_OK &&
        context->lpVtbl->Release(context) == 0 && plain.references == 2) {
        checks |= APP_OLE_OBJECTS_BIND_CONTEXT;
    }
    plain.references = 1;
}

static void holder_checks(void)
{
    IHolder *holder = 0;
    IDataHolder *data = 0;
    FORMATETC text = {CF_TEXT, 0, 1, -1, TYMED_HGLOBAL};
    unsigned long first = 0;
    unsigned long second = 0;
    unsigned long once = 0;

    if (CreateOleAdviseHolder(&holder) == S_OK &&
        holder->lpVtbl->Advise(holder, &watcher, &first) == S_OK && watcher.references == 2 &&
        holder->lpVtbl->Advise(holder, &other_watcher, &second) == S_OK &&
        holder->lpVtbl->SendOnSave(holder) == S_OK && holder->lpVtbl->SendOnClose(holder) == S_OK &&
        holder->lpVtbl->SendOnRename(holder, 0) == S_OK && watcher.saves == 1 &&
        watcher.closes == 1 && watcher.renames == 1 && other_watcher.saves == 1 &&
        holder->lpVtbl->Unadvise(holder, first) == S_OK && watcher.references == 1 &&
        holder->lpVtbl->Unadvise(holder, first) == OLE_E_NOCONNECTION &&
        holder->lpVtbl->Release(holder) == 0 && other_watcher.references == 1) {
        checks |= APP_OLE_OBJECTS_OLE_HOLDER;
    }

    watcher.data_changes = 0;
    other_watcher.data_changes = 0;
    if (CreateDataAdviseHolder(&data) == S_OK &&
        data->lpVtbl->Advise(data, &source, &text, ADVF_PRIMEFIRST, &watcher, &first) == S_OK &&
        watcher.data_changes == 1 && watcher.data_with_text == 1 &&
        data->lpVtbl->Advise(data, &source, &text, ADVF_NODATA | ADVF_ONLYONCE, &other_watcher,
                             &once) == S_OK &&
        other_watcher.data_changes == 0 &&
        data->lpVtbl->SendOnDataChange(data, &source, 0, 0) == S_OK && watcher.data_changes == 2 &&
        watcher.data_with_text == 2 && other_watcher.data_changes == 1 &&
        other_watcher.data_with_text == 0 && other_watcher.references == 1 &&
        data->lpVtbl->SendOnDataChange(data, &source, 0, 0) == S_OK &&
        other_watcher.data_changes == 1 && data->lpVtbl->Unadvise(data, once) == OLE_E_NOCONNECTION &&
        data->lpVtbl->Release(data) == 0 && watcher.references == 1) {
        checks |= APP_OLE_OBJECTS_DATA_HOLDER;
    }
}

static long __stdcall window_procedure(void *hwnd, unsigned int message, unsigned int wParam,
                                       long lParam)
{
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static void drop_checks(void *window)
{
    unsigned long effect = 7;

    if (RegisterDragDrop(window, &plain) == S_OK && plain.references == 2 &&
        RegisterDragDrop(window, &plain) == DRAGDROP_E_ALREADYREGISTERED &&
        RegisterDragDrop((void *) 0x1234, &plain) == DRAGDROP_E_INVALIDHWND &&
        RevokeDragDrop(window) == S_OK && plain.references == 1 &&
        RevokeDragDrop(window) == DRAGDROP_E_NOTREGISTERED &&
        DoDragDrop(&source, &plain, 1, &effect) == DRAGDROP_S_CANCEL &&
        DoDragDrop(&source, &plain, 1, &effect) == DRAGDROP_S_CANCEL) {
        checks |= APP_OLE_OBJECTS_DROP_TARGET;
    }
}

static void running_checks(void)
{
    if (OleIsRunning(&plain) && OleRun(&plain) == S_OK && OleLockRunning(&plain, 1, 0) == S_OK &&
        OleSetContainedObject(&plain, 1) == S_OK && plain.references == 1 &&
        OleNoteObjectVisible(&plain, 1) == S_OK && plain.references == 2 &&
        OleNoteObjectVisible(&plain, 0) == S_OK && plain.references == 1 &&
        !OleIsRunning(&runnable) && OleRun(&runnable) == S_OK && runnable.runs == 1 &&
        OleIsRunning(&runnable) && OleLockRunning(&runnable, 1, 0) == S_OK &&
        runnable.references == 2 && OleLockRunning(&runnable, 0, 0) == S_OK &&
        OleSetContainedObject(&runnable, 1) == S_OK && runnable.contained == 1 &&
        runnable.references == 1) {
        checks |= APP_OLE_OBJECTS_RUNNING_STATE;
    }
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0, window_procedure, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "OleTest"};
    IMoniker *file = 0;
    void *window;

    (void) RegisterClassA(&kind);
    window = CreateWindowExA(0, "OleTest", "", 0, 0, 0, 10, 10, 0, 0, GetModuleHandleA(0), 0);
    if (RegisterDragDrop(window, &plain) != E_OUTOFMEMORY || OleInitialize(0) != S_OK ||
        CreateFileMoniker(path, &file) != S_OK) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    moniker_checks(file);
    table_checks(file);
    context_checks();
    holder_checks();
    drop_checks(window);
    running_checks();
    (void) file->lpVtbl->Release(file);
    (void) DestroyWindow(window);
    OleUninitialize();

    ExitProcess(APP_CHECKS_STATUS(checks));
}
