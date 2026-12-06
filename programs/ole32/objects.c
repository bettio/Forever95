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
 * What an OLE object's server is lent by OLE32 (ADR-251): the two advise
 * holders that keep its watchers and tell them; drop targets registered on
 * windows, kept as a property of the window as Windows keeps them; and the
 * running-state calls, answered through IRunnableObject when the object has
 * it and as an object that is always running when it does not. Advise
 * holders do not enumerate their connections (PROVISIONAL).
 */

#include "ole32.h"

#define CONNECTIONS_MAX 16
#define DROP_TARGET_PROPERTY "OleDropTargetInterface"

#define ADVF_NODATA 1UL
#define ADVF_PRIMEFIRST 2UL
#define ADVF_ONLYONCE 4UL
#define OLE_E_NOCONNECTION ((HRESULT) 0x80040004UL)

static const IID iid_ole_advise_holder = {0x00000111, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const IID iid_data_advise_holder = {0x00000110, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const IID iid_runnable_object = {0x00000126, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

/* The watcher's side, IAdviseSink, as far as the holders call it. */
typedef struct Sink Sink;

typedef struct SinkVtbl
{
    HRESULT(WINAPI *QueryInterface)(Sink *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(Sink *This);
    ULONG(WINAPI *Release)(Sink *This);
    void(WINAPI *OnDataChange)(Sink *This, FORMATETC *pFormatetc, STGMEDIUM *pStgmed);
    void(WINAPI *OnViewChange)(Sink *This, DWORD dwAspect, LONG lindex);
    void(WINAPI *OnRename)(Sink *This, IMoniker *pmk);
    void(WINAPI *OnSave)(Sink *This);
    void(WINAPI *OnClose)(Sink *This);
} SinkVtbl;

struct Sink
{
    const SinkVtbl *lpVtbl;
};

typedef struct Connection
{
    Sink *sink;
    FORMATETC format;
    DWORD advf;
} Connection;

typedef struct Holder
{
    const void *lpVtbl;
    LONG references;
    Connection connections[CONNECTIONS_MAX];
} Holder;

static HRESULT holder_new(const void *methods, void **out)
{
    Holder *holder = HeapAlloc(GetProcessHeap(), 0, sizeof(Holder));

    if (holder == 0) {
        *out = 0;
        return E_OUTOFMEMORY;
    }
    holder->lpVtbl = methods;
    holder->references = 1;
    for (int index = 0; index < CONNECTIONS_MAX; index++) {
        holder->connections[index].sink = 0;
    }
    *out = holder;

    return S_OK;
}

static ULONG holder_add_ref(void *This)
{
    return (ULONG)++((Holder *) This)->references;
}

static ULONG holder_release(void *This)
{
    Holder *holder = This;
    LONG left = --holder->references;

    if (left == 0) {
        for (int index = 0; index < CONNECTIONS_MAX; index++) {
            if (holder->connections[index].sink != 0) {
                Sink *sink = holder->connections[index].sink;

                (void) sink->lpVtbl->Release(sink);
            }
        }
        (void) HeapFree(GetProcessHeap(), 0, holder);
    }

    return (ULONG) left;
}

/* A connection's number is its place plus one. */
static HRESULT holder_advise(Holder *holder, Sink *sink, const FORMATETC *format, DWORD advf,
                             DWORD *pdwConnection)
{
    if (sink == 0 || pdwConnection == 0) {
        return E_INVALIDARG;
    }
    *pdwConnection = 0;
    for (int index = 0; index < CONNECTIONS_MAX; index++) {
        Connection *connection = &holder->connections[index];

        if (connection->sink == 0) {
            connection->sink = sink;
            connection->advf = advf;
            if (format != 0) {
                connection->format = *format;
            }
            (void) sink->lpVtbl->AddRef(sink);
            *pdwConnection = (DWORD) index + 1;
            return S_OK;
        }
    }

    return E_OUTOFMEMORY;
}

static HRESULT holder_unadvise(Holder *holder, DWORD dwConnection)
{
    Connection *connection;
    Sink *sink;

    if (dwConnection == 0 || dwConnection > CONNECTIONS_MAX ||
        holder->connections[dwConnection - 1].sink == 0) {
        return OLE_E_NOCONNECTION;
    }
    connection = &holder->connections[dwConnection - 1];
    sink = connection->sink;
    connection->sink = 0;
    (void) sink->lpVtbl->Release(sink);

    return S_OK;
}

typedef struct IOleAdviseHolder IOleAdviseHolder;

static HRESULT WINAPI ole_holder_query(IOleAdviseHolder *This, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &ole32_iid_unknown) || ole_guid_equal(riid, &iid_ole_advise_holder)) {
        *ppvObject = This;
        (void) holder_add_ref(This);
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static ULONG WINAPI ole_holder_add_ref(IOleAdviseHolder *This)
{
    return holder_add_ref(This);
}

static ULONG WINAPI ole_holder_release(IOleAdviseHolder *This)
{
    return holder_release(This);
}

static HRESULT WINAPI ole_holder_advise(IOleAdviseHolder *This, Sink *pAdvise, DWORD *pdwConnection)
{
    return holder_advise((Holder *) This, pAdvise, 0, 0, pdwConnection);
}

static HRESULT WINAPI ole_holder_unadvise(IOleAdviseHolder *This, DWORD dwConnection)
{
    return holder_unadvise((Holder *) This, dwConnection);
}

static HRESULT WINAPI ole_holder_enum(IOleAdviseHolder *This, IUnknown **ppenumAdvise)
{
    (void) This;
    if (ppenumAdvise != 0) {
        *ppenumAdvise = 0;
    }

    return E_NOTIMPL;
}

typedef enum
{
    TellRename,
    TellSave,
    TellClose,
} tell_t;

static void tell_all(Holder *holder, tell_t what, IMoniker *name)
{
    for (int index = 0; index < CONNECTIONS_MAX; index++) {
        Sink *sink = holder->connections[index].sink;

        if (sink == 0) {
            continue;
        }
        if (what == TellRename) {
            sink->lpVtbl->OnRename(sink, name);
        } else if (what == TellSave) {
            sink->lpVtbl->OnSave(sink);
        } else {
            sink->lpVtbl->OnClose(sink);
        }
    }
}

static HRESULT WINAPI ole_holder_send_rename(IOleAdviseHolder *This, IMoniker *pmk)
{
    tell_all((Holder *) This, TellRename, pmk);

    return S_OK;
}

static HRESULT WINAPI ole_holder_send_save(IOleAdviseHolder *This)
{
    tell_all((Holder *) This, TellSave, 0);

    return S_OK;
}

static HRESULT WINAPI ole_holder_send_close(IOleAdviseHolder *This)
{
    tell_all((Holder *) This, TellClose, 0);

    return S_OK;
}

static const struct
{
    HRESULT(WINAPI *QueryInterface)(IOleAdviseHolder *, REFIID, void **);
    ULONG(WINAPI *AddRef)(IOleAdviseHolder *);
    ULONG(WINAPI *Release)(IOleAdviseHolder *);
    HRESULT(WINAPI *Advise)(IOleAdviseHolder *, Sink *, DWORD *);
    HRESULT(WINAPI *Unadvise)(IOleAdviseHolder *, DWORD);
    HRESULT(WINAPI *EnumAdvise)(IOleAdviseHolder *, IUnknown **);
    HRESULT(WINAPI *SendOnRename)(IOleAdviseHolder *, IMoniker *);
    HRESULT(WINAPI *SendOnSave)(IOleAdviseHolder *);
    HRESULT(WINAPI *SendOnClose)(IOleAdviseHolder *);
} ole_holder_methods = {
    ole_holder_query,       ole_holder_add_ref,   ole_holder_release,
    ole_holder_advise,      ole_holder_unadvise,  ole_holder_enum,
    ole_holder_send_rename, ole_holder_send_save, ole_holder_send_close,
};

HRESULT WINAPI CreateOleAdviseHolder(void **ppOAHolder)
{
    if (ppOAHolder == 0) {
        return E_INVALIDARG;
    }

    return holder_new(&ole_holder_methods, ppOAHolder);
}

typedef struct IDataAdviseHolder IDataAdviseHolder;

static HRESULT WINAPI data_holder_query(IDataAdviseHolder *This, REFIID riid, void **ppvObject)
{
    if (ole_guid_equal(riid, &ole32_iid_unknown) || ole_guid_equal(riid, &iid_data_advise_holder)) {
        *ppvObject = This;
        (void) holder_add_ref(This);
        return S_OK;
    }
    *ppvObject = 0;

    return E_NOINTERFACE;
}

static ULONG WINAPI data_holder_add_ref(IDataAdviseHolder *This)
{
    return holder_add_ref(This);
}

static ULONG WINAPI data_holder_release(IDataAdviseHolder *This)
{
    return holder_release(This);
}

/* The data the watcher asked for, or only the news of it with ADVF_NODATA. */
static void send_data(Connection *connection, IDataObject *data)
{
    STGMEDIUM medium;

    medium.tymed = TYMED_NULL;
    medium.u.hGlobal = 0;
    medium.pUnkForRelease = 0;
    if ((connection->advf & ADVF_NODATA) == 0 && data != 0 &&
        data->lpVtbl->GetData(data, &connection->format, &medium) != S_OK) {
        return;
    }
    connection->sink->lpVtbl->OnDataChange(connection->sink, &connection->format, &medium);
    ReleaseStgMedium(&medium);
}

static HRESULT WINAPI data_holder_advise(IDataAdviseHolder *This, IDataObject *pDataObject,
                                         FORMATETC *pFetc, DWORD advf, Sink *pAdvise,
                                         DWORD *pdwConnection)
{
    Holder *holder = (Holder *) This;
    HRESULT answer;

    if (pFetc == 0) {
        return E_INVALIDARG;
    }
    answer = holder_advise(holder, pAdvise, pFetc, advf, pdwConnection);
    if (answer == S_OK && (advf & ADVF_PRIMEFIRST) != 0) {
        send_data(&holder->connections[*pdwConnection - 1], pDataObject);
        if ((advf & ADVF_ONLYONCE) != 0) {
            (void) holder_unadvise(holder, *pdwConnection);
            *pdwConnection = 0;
        }
    }

    return answer;
}

static HRESULT WINAPI data_holder_unadvise(IDataAdviseHolder *This, DWORD dwConnection)
{
    return holder_unadvise((Holder *) This, dwConnection);
}

static HRESULT WINAPI data_holder_enum(IDataAdviseHolder *This, IUnknown **ppenumAdvise)
{
    (void) This;
    if (ppenumAdvise != 0) {
        *ppenumAdvise = 0;
    }

    return E_NOTIMPL;
}

static HRESULT WINAPI data_holder_send(IDataAdviseHolder *This, IDataObject *pDataObject,
                                       DWORD dwReserved, DWORD advf)
{
    Holder *holder = (Holder *) This;

    (void) dwReserved;
    (void) advf;
    for (int index = 0; index < CONNECTIONS_MAX; index++) {
        Connection *connection = &holder->connections[index];

        if (connection->sink == 0) {
            continue;
        }
        send_data(connection, pDataObject);
        if ((connection->advf & ADVF_ONLYONCE) != 0) {
            (void) holder_unadvise(holder, (DWORD) index + 1);
        }
    }

    return S_OK;
}

static const struct
{
    HRESULT(WINAPI *QueryInterface)(IDataAdviseHolder *, REFIID, void **);
    ULONG(WINAPI *AddRef)(IDataAdviseHolder *);
    ULONG(WINAPI *Release)(IDataAdviseHolder *);
    HRESULT(WINAPI *Advise)(IDataAdviseHolder *, IDataObject *, FORMATETC *, DWORD, Sink *,
                            DWORD *);
    HRESULT(WINAPI *Unadvise)(IDataAdviseHolder *, DWORD);
    HRESULT(WINAPI *EnumAdvise)(IDataAdviseHolder *, IUnknown **);
    HRESULT(WINAPI *SendOnDataChange)(IDataAdviseHolder *, IDataObject *, DWORD, DWORD);
} data_holder_methods = {
    data_holder_query,    data_holder_add_ref, data_holder_release, data_holder_advise,
    data_holder_unadvise, data_holder_enum,    data_holder_send,
};

HRESULT WINAPI CreateDataAdviseHolder(void **ppDAHolder)
{
    if (ppDAHolder == 0) {
        return E_INVALIDARG;
    }

    return holder_new(&data_holder_methods, ppDAHolder);
}

/* An object and a method table each begin with one address. */
#define ADDRESS_BYTES 4U

/* What has to be readable at the object, at its table, and where its first method's code begins. */
static const UINT chain_bytes[] = {ADDRESS_BYTES, ADDRESS_BYTES, 1U};

/*
 * What can be told of an interface without calling it (PROVISIONAL): each
 * place on the way to the code of its QueryInterface can be read. The table's
 * other methods are not looked at.
 */
BOOL WINAPI IsValidInterface(IUnknown *punk)
{
    const void *object = punk;
    const void *const *place = &object;

    /*
     * From one link before the object, every place is reached and tested in
     * one way, and a link is followed only once it is known to be readable.
     */
    for (UINT i = 0U; i < sizeof(chain_bytes) / sizeof(chain_bytes[0]); i++) {
        place = (const void *const *) *place;
        if (IsBadReadPtr(place, chain_bytes[i])) {
            return FALSE;
        }
    }

    return TRUE;
}

/*
 * A window's drop target, held until revoked: DoDragDrop asks it while a
 * drag of the same process passes over the window.
 */
HRESULT WINAPI RegisterDragDrop(HWND hwnd, IUnknown *pDropTarget)
{
    if (!ole32_initialized()) {
        return E_OUTOFMEMORY;
    }
    if (pDropTarget == 0) {
        return E_INVALIDARG;
    }
    if (!IsWindow(hwnd)) {
        return DRAGDROP_E_INVALIDHWND;
    }
    if (GetPropA(hwnd, DROP_TARGET_PROPERTY) != 0) {
        return DRAGDROP_E_ALREADYREGISTERED;
    }
    if (!SetPropA(hwnd, DROP_TARGET_PROPERTY, pDropTarget)) {
        return E_OUTOFMEMORY;
    }
    (void) pDropTarget->lpVtbl->AddRef(pDropTarget);

    return S_OK;
}

HRESULT WINAPI RevokeDragDrop(HWND hwnd)
{
    IUnknown *target;

    if (!IsWindow(hwnd)) {
        return DRAGDROP_E_INVALIDHWND;
    }
    target = RemovePropA(hwnd, DROP_TARGET_PROPERTY);
    if (target == 0) {
        return DRAGDROP_E_NOTREGISTERED;
    }
    (void) target->lpVtbl->Release(target);

    return S_OK;
}

#define TRACKER_CLASS "OleDragTracker"
#define WM_MOUSE_FIRST 0x0200U
#define WM_MOUSE_LAST 0x0209U
#define WM_KEY_DOWN 0x0100U
#define WM_KEY_UP 0x0101U
#define WM_SYS_KEY_DOWN 0x0104U
#define WM_SYS_KEY_UP 0x0105U
#define KEY_ESCAPE 0x1BU
#define KEY_SHIFT 0x10U
#define KEY_CONTROL 0x11U
#define KEY_MENU 0x12U
#define KEY_LBUTTON 0x01U
#define KEY_RBUTTON 0x02U
#define KEY_MBUTTON 0x04U
#define MOUSE_FLAGS (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON)
#define CURSOR_ARROW ((const char *) 32512)
#define CURSOR_NO ((const char *) 32648)
#define POLL_TIMER 1U
#define POLL_MS 50U

static BOOL tracker_registered;

static LRESULT WINAPI tracker_procedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

/* The hidden window a drag holds the capture with, of OLE32's own class. */
static HWND tracker_window(void)
{
    if (!tracker_registered) {
        WNDCLASSA kind;

        kind.style = 0;
        kind.lpfnWndProc = tracker_procedure;
        kind.cbClsExtra = 0;
        kind.cbWndExtra = 0;
        kind.hInstance = ole32_instance;
        kind.hIcon = 0;
        kind.hCursor = 0;
        kind.hbrBackground = 0;
        kind.lpszMenuName = 0;
        kind.lpszClassName = TRACKER_CLASS;
        tracker_registered = RegisterClassA(&kind) != 0;
    }

    return CreateWindowExA(0, TRACKER_CLASS, "", 0, 0, 0, 0, 0, 0, 0, ole32_instance, 0);
}

static BOOL down(int key)
{
    return GetKeyState(key) < 0;
}

/* The mouse's buttons as the last mouse message gave them, with the keys as they are now. */
static DWORD keys_with(DWORD buttons)
{
    return (buttons & MOUSE_FLAGS) | (down(KEY_SHIFT) ? MK_SHIFT : 0) |
           (down(KEY_CONTROL) ? MK_CONTROL : 0) | (down(KEY_MENU) ? MK_ALT : 0);
}

/*
 * The window holding a drop target the caller's own process registered:
 * @p window itself or the nearest parent with one.
 */
static HWND holder_from(HWND window)
{
    for (; window != 0; window = GetParent(window)) {
        DWORD process = 0;

        (void) GetWindowThreadProcessId(window, &process);
        if (GetPropA(window, DROP_TARGET_PROPERTY) != 0 && process == GetCurrentProcessId()) {
            return window;
        }
    }

    return 0;
}

typedef struct
{
    IDataObject *data;
    IDropSource *source;
    DWORD allowed;
    /* The keys and buttons, and the point, the last message gave. */
    DWORD keys;
    POINTL at;
    /* The window the pointer was over at the last round, once there was one. */
    BOOL placed;
    HWND over;
    /*
     * The target entered and the window holding it; a target revoked while
     * entered is called no more, not even to leave (Q100DRAG revoke).
     */
    IDropTarget *target;
    HWND holder;
    BOOL revoked;
} Drag;

static void check_revoked(Drag *drag)
{
    if (drag->target != 0 && GetPropA(drag->holder, DROP_TARGET_PROPERTY) != drag->target) {
        drag->revoked = TRUE;
    }
}

/* The source told the effect, which a cursor of the system's shows by default. */
static void feedback(const Drag *drag, DWORD effect)
{
    if (drag->source->lpVtbl->GiveFeedback(drag->source, effect) ==
        DRAGDROP_S_USEDEFAULTCURSORS) {
        (void) SetCursor(LoadCursorA(
            0, (effect & ~DROPEFFECT_SCROLL) != DROPEFFECT_NONE ? CURSOR_ARROW : CURSOR_NO));
    }
}

/* A target's answer as the source is told it: masked by what is allowed, the scroll bit kept. */
static DWORD told(const Drag *drag, DWORD effect)
{
    return effect & (drag->allowed | DROPEFFECT_SCROLL);
}

static void drag_over(Drag *drag)
{
    DWORD effect = drag->allowed;

    (void) drag->target->lpVtbl->DragOver(drag->target, drag->keys, drag->at, &effect);
    check_revoked(drag);
    feedback(drag, told(drag, effect));
}

/*
 * The targets from @p holder up told the drag entered, until one takes it:
 * one answering S_FALSE passes it on to the next window up that holds one
 * (Q100DRAG r=9). The one that takes it is told at once where the drag is.
 */
static void enter(Drag *drag, HWND holder)
{
    for (; holder != 0; holder = holder_from(GetParent(holder))) {
        IDropTarget *target = GetPropA(holder, DROP_TARGET_PROPERTY);
        DWORD effect = drag->allowed;

        if (target->lpVtbl->DragEnter(target, drag->data, drag->keys, drag->at, &effect) != S_OK) {
            continue;
        }
        drag->target = target;
        drag->holder = holder;
        drag->revoked = FALSE;
        check_revoked(drag);
        feedback(drag, told(drag, effect));
        if (!drag->revoked) {
            drag_over(drag);
        }
        return;
    }
}

/*
 * A round past QueryContinueDrag (Q100DRAG): on a new target, the old one
 * left and the new one entered; on the same one, DragOver, a window's
 * child with no target of its own being its parent's; over a window with
 * no target, GiveFeedback once on coming to it, then nothing; over a
 * revoked target's window, GiveFeedback every round.
 */
static void drag_round(Drag *drag)
{
    POINT point = {drag->at.x, drag->at.y};
    HWND over = WindowFromPoint(point);
    HWND holder;

    if (drag->placed && over == drag->over) {
        if (drag->revoked) {
            feedback(drag, DROPEFFECT_NONE);
        } else if (drag->target != 0) {
            drag_over(drag);
        }
        return;
    }
    drag->placed = TRUE;
    drag->over = over;
    holder = holder_from(over);
    if (holder != 0 && !drag->revoked && drag->target != 0 &&
        GetPropA(holder, DROP_TARGET_PROPERTY) == drag->target) {
        drag_over(drag);
        return;
    }
    if (drag->target != 0 && !drag->revoked) {
        (void) drag->target->lpVtbl->DragLeave(drag->target);
    }
    drag->target = 0;
    drag->holder = 0;
    drag->revoked = FALSE;
    enter(drag, holder);
    if (drag->target == 0) {
        feedback(drag, DROPEFFECT_NONE);
    }
}

static void take_point(Drag *drag, POINT point)
{
    drag->at.x = point.x;
    drag->at.y = point.y;
}

/*
 * A drag within one process (ADR-258): a hidden window of OLE32's holds the
 * capture while the source is asked whether the drag goes on at every
 * message that moves the pointer, presses or lets go a button or a key, and
 * every 50 ms while nothing comes (Q100DRAG poll), each a round of the
 * target under the message's point, found as RegisterDragDrop kept it, only
 * in the caller's own process. A drop calls the target entered, whatever
 * effect it last answered, and DoDragDrop answers the effect its Drop wrote,
 * unmasked, and its failure if it failed; a drop no target took answers
 * DRAGDROP_S_DROP with DROPEFFECT_NONE; WM_QUIT ends the drag with E_FAIL
 * and is posted again. Paints and the rest are dispatched meanwhile, so the
 * target can draw where the drop would go, and the cursor the drag began
 * with is put back at its end. The default cursors are the system's arrow
 * and no-entry sign: STAND-IN until OLE32 carries its own drag cursors.
 */
HRESULT WINAPI DoDragDrop(IDataObject *pDataObj, IDropSource *pDropSource, DWORD dwOKEffects,
                          DWORD *pdwEffect)
{
    Drag drag = {0};
    DWORD effect = DROPEFFECT_NONE;
    DWORD buttons;
    BOOL escape = FALSE;
    HCURSOR entry;
    HRESULT answer;
    POINT point;
    HWND tracker;
    MSG message;

    if (pDataObj == 0 || pDropSource == 0 || pdwEffect == 0) {
        return E_INVALIDARG;
    }
    tracker = tracker_window();
    if (tracker == 0) {
        return E_OUTOFMEMORY;
    }
    drag.data = pDataObj;
    drag.source = pDropSource;
    drag.allowed = dwOKEffects;
    entry = GetCursor();
    (void) SetCapture(tracker);
    (void) SetTimer(tracker, POLL_TIMER, POLL_MS, 0);
    (void) GetCursorPos(&point);
    take_point(&drag, point);
    buttons = (down(KEY_LBUTTON) ? MK_LBUTTON : 0) | (down(KEY_RBUTTON) ? MK_RBUTTON : 0) |
              (down(KEY_MBUTTON) ? MK_MBUTTON : 0);
    for (;;) {
        drag.keys = keys_with(buttons);
        answer = pDropSource->lpVtbl->QueryContinueDrag(pDropSource, escape, drag.keys);
        if (answer != S_OK) {
            break;
        }
        drag_round(&drag);
        for (;;) {
            if (!GetMessageA(&message, 0, 0, 0)) {
                PostQuitMessage((int) message.wParam);
                answer = E_FAIL;
                break;
            }
            if (message.message >= WM_MOUSE_FIRST && message.message <= WM_MOUSE_LAST) {
                buttons = message.wParam;
                take_point(&drag, message.pt);
                break;
            }
            if (message.message == WM_KEY_DOWN || message.message == WM_SYS_KEY_DOWN) {
                escape = escape || message.wParam == KEY_ESCAPE;
                break;
            }
            if (message.message == WM_KEY_UP || message.message == WM_SYS_KEY_UP ||
                (message.message == WM_TIMER && message.hwnd == tracker)) {
                break;
            }
            (void) DispatchMessageA(&message);
        }
        if (answer == E_FAIL) {
            break;
        }
    }
    if (answer == DRAGDROP_S_DROP && drag.target != 0 && !drag.revoked) {
        HRESULT dropped;

        effect = dwOKEffects;
        dropped = drag.target->lpVtbl->Drop(drag.target, pDataObj, drag.keys, drag.at, &effect);
        if (FAILED(dropped)) {
            answer = dropped;
        }
    } else if (drag.target != 0 && !drag.revoked) {
        (void) drag.target->lpVtbl->DragLeave(drag.target);
    }
    (void) KillTimer(tracker, POLL_TIMER);
    (void) ReleaseCapture();
    (void) DestroyWindow(tracker);
    (void) SetCursor(entry);
    *pdwEffect = effect;

    return answer;
}

/* IRunnableObject, as far as these calls use it. */
typedef struct Runnable Runnable;

typedef struct RunnableVtbl
{
    HRESULT(WINAPI *QueryInterface)(Runnable *This, REFIID riid, void **ppvObject);
    ULONG(WINAPI *AddRef)(Runnable *This);
    ULONG(WINAPI *Release)(Runnable *This);
    HRESULT(WINAPI *GetRunningClass)(Runnable *This, CLSID *lpClsid);
    HRESULT(WINAPI *Run)(Runnable *This, IBindCtx *pbc);
    BOOL(WINAPI *IsRunning)(Runnable *This);
    HRESULT(WINAPI *LockRunning)(Runnable *This, BOOL fLock, BOOL fLastUnlockCloses);
    HRESULT(WINAPI *SetContainedObject)(Runnable *This, BOOL fContained);
} RunnableVtbl;

struct Runnable
{
    const RunnableVtbl *lpVtbl;
};

static Runnable *runnable_of(IUnknown *object)
{
    Runnable *runnable = 0;

    if (object == 0 ||
        object->lpVtbl->QueryInterface(object, &iid_runnable_object, (void **) &runnable) != S_OK) {
        return 0;
    }

    return runnable;
}

BOOL WINAPI OleIsRunning(IUnknown *pObject)
{
    Runnable *runnable = runnable_of(pObject);
    BOOL running;

    if (runnable == 0) {
        return pObject != 0;
    }
    running = runnable->lpVtbl->IsRunning(runnable);
    (void) runnable->lpVtbl->Release(runnable);

    return running;
}

HRESULT WINAPI OleRun(IUnknown *pUnknown)
{
    Runnable *runnable = runnable_of(pUnknown);
    HRESULT answer;

    if (runnable == 0) {
        return pUnknown != 0 ? S_OK : E_INVALIDARG;
    }
    answer = runnable->lpVtbl->Run(runnable, 0);
    (void) runnable->lpVtbl->Release(runnable);

    return answer;
}

HRESULT WINAPI OleLockRunning(IUnknown *pUnknown, BOOL fLock, BOOL fLastUnlockCloses)
{
    Runnable *runnable = runnable_of(pUnknown);
    HRESULT answer;

    if (runnable == 0) {
        return pUnknown != 0 ? S_OK : E_INVALIDARG;
    }
    answer = runnable->lpVtbl->LockRunning(runnable, fLock, fLastUnlockCloses);
    (void) runnable->lpVtbl->Release(runnable);

    return answer;
}

HRESULT WINAPI OleSetContainedObject(IUnknown *pUnknown, BOOL fContained)
{
    Runnable *runnable = runnable_of(pUnknown);
    HRESULT answer;

    if (runnable == 0) {
        return pUnknown != 0 ? S_OK : E_INVALIDARG;
    }
    answer = runnable->lpVtbl->SetContainedObject(runnable, fContained);
    (void) runnable->lpVtbl->Release(runnable);

    return answer;
}

/* A visible object is locked as CoLockObjectExternal locks it, and let go when hidden. */
HRESULT WINAPI OleNoteObjectVisible(IUnknown *pUnknown, BOOL fVisible)
{
    return CoLockObjectExternal(pUnknown, fVisible, FALSE);
}
