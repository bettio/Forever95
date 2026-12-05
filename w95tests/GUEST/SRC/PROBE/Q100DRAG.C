/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * OLE's DoDragDrop as Windows 95 runs it, for the drag our OLE32 runs within
 * one process (ADR-258). The left button is pressed on a window of this
 * program, as RichEdit has it when it starts a drag, and DoDragDrop runs its
 * own loop on this thread; a helper thread moves the pointer, lets the buttons
 * go and presses keys on a fixed schedule of its own, and only records what it
 * did. The drop source, the drop targets and the data object record every call
 * they take with its arguments and answer; this thread prints them once
 * DoDragDrop has returned, one round to a group from each QueryContinueDrag,
 * identical rounds in a row printed once with their count. At each
 * QueryContinueDrag the cursor is read too: Windows 95's OLE32 shows cursors
 * of its own, so this is a cross-check of the effect each round ended with,
 * not a measurement.
 *
 *   Q100DRAG (/drag): a window with a source, two targets (the second with a
 *   child whose own target answers DragEnter with S_FALSE) and two windows
 *   with none, and these drags:
 *     - order: across every window, dropped on the first target, whose Drop
 *       writes an effect the source did not allow;
 *     - poll1, poll2: the pointer held still over a target, then over no
 *       target, 600 ms each, then let go there: how often and how far apart
 *       the source is asked while nothing moves, and the answer and effect of
 *       a drop where no target is;
 *     - escape: Escape over a target, the source cancelling as RichEdit does;
 *     - escign: Escape seen and ignored by a source whose GiveFeedback says
 *       S_OK, then a drop on the target whose effect is only the scroll bit;
 *     - right: the right button pressed and let go, Ctrl and Shift, during a
 *       left drag; the drop answered E_FAIL;
 *     - quit: WM_QUIT posted to this thread during a drag;
 *     - revoke: the first target revoked by its own DragOver.
 *   Q100DRGX (/across): a child of this program registers a target of its own
 *   on its window and serves it; the drag passes over this program's target
 *   and drops on the child's, which reads the text through the data object
 *   it is handed. The child prints what its target was told once the parent
 *   has printed its own lines.
 *
 * RegisterDragDrop's and RevokeDragDrop's refusals come first, and two calls
 * of DoDragDrop with a pointer missing. PROBEIN holds the left button for at
 * most 5 s and its watchdog presses Escape and lets everything go after 6 s,
 * so a drag that never ends still ends. OLE32's calls are taken with
 * GetProcAddress and times come from WINMM's timeGetTime, both by name.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define D100_DRAG_ID "Q100DRAG"
#define D100_ACROSS_ID "Q100DRGX"
#define D100_DRAG "/drag"
#define D100_ACROSS "/across"
#define D100_KID "/q100kid"
#define D100_CLASS "W95T_Q100D"
#define D100_KID_CLASS "W95T_Q100X"
#define D100_READY "W95T_Q100DRGX_UP"
#define D100_CODE 0x10000000UL
#define D100_LATE_MS 30000UL
#define D100_HOLD_MS 5000UL
#define D100_WATCH_MS 6000UL
#define D100_KID_MS 8000UL
#define D100_EVENTS_MAX 320
#define D100_ROUNDS_MAX 160
#define D100_MARKS 4

/* OLE 2's names, which no header of this program declares. */
#define D100_S_OK 0L
#define D100_S_FALSE 1L
#define D100_E_FAIL ((LONG) 0x80004005UL)
#define D100_E_NOTIMPL ((LONG) 0x80004001UL)
#define D100_E_NOINTERFACE ((LONG) 0x80004002UL)
#define D100_E_POINTER ((LONG) 0x80004003UL)
#define D100_DV_E_FORMATETC ((LONG) 0x80040064UL)
#define D100_DRAGDROP_S_DROP ((LONG) 0x00040100UL)
#define D100_DRAGDROP_S_CANCEL ((LONG) 0x00040101UL)
#define D100_DRAGDROP_S_USEDEFAULTCURSORS ((LONG) 0x00040102UL)
#define D100_DROPEFFECT_COPY 1UL
#define D100_DROPEFFECT_MOVE 2UL
#define D100_DROPEFFECT_LINK 4UL
#define D100_DROPEFFECT_SCROLL 0x80000000UL
#define D100_MK_LBUTTON 0x0001UL
#define D100_TYMED_HGLOBAL 1UL
#define D100_DVASPECT_CONTENT 1UL
#define D100_DATADIR_GET 1UL

/* The window's layout, in screen pixels: a 1-pixel border round every window. */
#define D100_MAIN_X 20
#define D100_MAIN_Y 40
#define D100_MAIN_W 400
#define D100_MAIN_H 220
#define D100_KID_X 450
#define D100_KID_Y 40
#define D100_PRESS_X 64
#define D100_PRESS_Y 94

typedef LONG D100Result;
typedef DWORD(WINAPI *D100Clock)(void);

typedef struct D100Guid
{
    DWORD d1;
    WORD d2;
    WORD d3;
    BYTE d4[8];
} D100Guid;

/* POINTL, passed by value as OLE passes it. */
typedef struct D100Point
{
    LONG x;
    LONG y;
} D100Point;

typedef struct D100Format
{
    WORD cf;
    void *device;
    DWORD aspect;
    LONG index;
    DWORD tymed;
} D100Format;

typedef struct D100Medium
{
    DWORD tymed;
    void *handle;
    void *release;
} D100Medium;

typedef struct D100UnknownTable
{
    D100Result(WINAPI *query)(void *self, const D100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
} D100UnknownTable;

typedef struct D100SourceTable
{
    D100Result(WINAPI *query)(void *self, const D100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    D100Result(WINAPI *query_continue)(void *self, BOOL escape, DWORD keys);
    D100Result(WINAPI *give_feedback)(void *self, DWORD effect);
} D100SourceTable;

typedef struct D100TargetTable
{
    D100Result(WINAPI *query)(void *self, const D100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    D100Result(WINAPI *drag_enter)(void *self, void *data, DWORD keys, D100Point point,
                                   DWORD *effect);
    D100Result(WINAPI *drag_over)(void *self, DWORD keys, D100Point point, DWORD *effect);
    D100Result(WINAPI *drag_leave)(void *self);
    D100Result(WINAPI *drop)(void *self, void *data, DWORD keys, D100Point point, DWORD *effect);
} D100TargetTable;

typedef struct D100DataTable
{
    D100Result(WINAPI *query)(void *self, const D100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    D100Result(WINAPI *get_data)(void *self, D100Format *format, D100Medium *medium);
    D100Result(WINAPI *get_data_here)(void *self, D100Format *format, D100Medium *medium);
    D100Result(WINAPI *query_get_data)(void *self, D100Format *format);
    D100Result(WINAPI *get_canonical)(void *self, D100Format *format, D100Format *out);
    D100Result(WINAPI *set_data)(void *self, D100Format *format, D100Medium *medium,
                                 BOOL release_it);
    D100Result(WINAPI *enum_formats)(void *self, DWORD direction, void **out);
    D100Result(WINAPI *advise)(void *self, D100Format *format, DWORD advf, void *sink,
                               DWORD *connection);
    D100Result(WINAPI *unadvise)(void *self, DWORD connection);
    D100Result(WINAPI *enum_advise)(void *self, void **out);
} D100DataTable;

typedef struct D100EnumTable
{
    D100Result(WINAPI *query)(void *self, const D100Guid *iid, void **out);
    ULONG(WINAPI *add_ref)(void *self);
    ULONG(WINAPI *release)(void *self);
    D100Result(WINAPI *next)(void *self, ULONG count, void *out, ULONG *fetched);
    D100Result(WINAPI *skip)(void *self, ULONG count);
    D100Result(WINAPI *reset)(void *self);
    D100Result(WINAPI *clone)(void *self, void **out);
} D100EnumTable;

#define D100_TABLE(object, type) (*(const type *const *) (object))

/* One call into this program's objects, recorded while DoDragDrop runs. */
typedef struct D100Event
{
    char kind;
    char who;
    BYTE cursor;
    BYTE data;
    DWORD a;
    DWORD b;
    DWORD c;
    D100Result answer;
    LONG x;
    LONG y;
    DWORD at;
} D100Event;

/* Each object counts its references from 0 and answers for one interface beside IUnknown. */
typedef struct D100Head
{
    const void *table;
    LONG refs;
    const D100Guid *own;
} D100Head;

typedef struct D100Target
{
    D100Head head;
    char who;
    HWND window;
    D100Result enter_answer;
    DWORD effect;
    D100Result drop_answer;
    DWORD drop_effect;
    DWORD revoke_at;
    DWORD overs;
} D100Target;

typedef struct D100List
{
    const D100EnumTable *table;
    LONG refs;
    DWORD position;
} D100List;

/* What the helper thread does: wait, then act. */
typedef enum
{
    D100End,
    D100Move,
    D100LeftUp,
    D100RightDown,
    D100RightUp,
    D100KeyDown,
    D100KeyUp,
    D100Escape,
    D100Quit,
    D100Mark
} d100_action_t;

typedef struct D100Step
{
    BYTE action;
    short x;
    short y;
    WORD wait;
} D100Step;

typedef struct D100Case
{
    const char *label;
    const D100Step *script;
    int escape_cancels;
    D100Result feedback;
    D100Result drop_answer;
    DWORD drop_effect;
    DWORD revoke_at;
    int events;
    int poll;
} D100Case;

/* ---- the IIDs -------------------------------------------------------------------------------- */

static const D100Guid d100_iid_unknown = {0x00000000UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const D100Guid d100_iid_enum_format = {0x00000103UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const D100Guid d100_iid_data = {0x0000010EUL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const D100Guid d100_iid_source = {0x00000121UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const D100Guid d100_iid_target = {0x00000122UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

/* ---- OLE32's calls, taken by name ------------------------------------------------------------ */

typedef D100Result(WINAPI *D100Init)(void *reserved);
typedef void(WINAPI *D100Void)(void);
typedef D100Result(WINAPI *D100Register)(HWND window, void *target);
typedef D100Result(WINAPI *D100Revoke)(HWND window);
typedef D100Result(WINAPI *D100DoDrag)(void *data, void *source, DWORD allowed, DWORD *effect);
typedef void(WINAPI *D100ReleaseMedium)(D100Medium *medium);

typedef struct D100Bind
{
    FARPROC *slot;
    const char *dll;
    const char *name;
} D100Bind;

static D100Init d100_ole_initialize;
static D100Void d100_ole_uninitialize;
static D100Register d100_register;
static D100Revoke d100_revoke;
static D100DoDrag d100_do_drag;
static D100ReleaseMedium d100_release_medium;
static D100Clock d100_time_get_time;

static const D100Bind d100_binds[] = {
    {(FARPROC *) &d100_ole_initialize, "OLE32.DLL", "OleInitialize"},
    {(FARPROC *) &d100_ole_uninitialize, "OLE32.DLL", "OleUninitialize"},
    {(FARPROC *) &d100_register, "OLE32.DLL", "RegisterDragDrop"},
    {(FARPROC *) &d100_revoke, "OLE32.DLL", "RevokeDragDrop"},
    {(FARPROC *) &d100_do_drag, "OLE32.DLL", "DoDragDrop"},
    {(FARPROC *) &d100_release_medium, "OLE32.DLL", "ReleaseStgMedium"},
    {(FARPROC *) &d100_time_get_time, "WINMM.DLL", "timeGetTime"},
};

/* ---- the helper's scripts -------------------------------------------------------------------- */

/* Across every window: the source, the first target and its child, the second and its child,
 * the two with no target, back to the first and let go there. */
static const D100Step d100_order[] = {
    {D100Move, 70, 94, 150},   {D100Move, 150, 70, 150},  {D100Move, 155, 75, 150},
    {D100Move, 193, 115, 150}, {D100Move, 290, 70, 150},  {D100Move, 254, 115, 150},
    {D100Move, 368, 94, 150},  {D100Move, 220, 200, 150}, {D100Move, 160, 80, 150},
    {D100LeftUp, 0, 0, 150},   {D100End, 0, 0, 0},
};

/* Still over the first target, then over no target, then let go there. */
static const D100Step d100_poll[] = {
    {D100Move, 70, 94, 150},  {D100Move, 150, 70, 150}, {D100Mark, 0, 0, 100},
    {D100Mark, 1, 0, 600},    {D100Move, 368, 94, 50},  {D100Mark, 2, 0, 100},
    {D100Mark, 3, 0, 600},    {D100LeftUp, 0, 0, 50},   {D100End, 0, 0, 0},
};

static const D100Step d100_escape[] = {
    {D100Move, 70, 94, 150}, {D100Move, 150, 70, 150}, {D100Escape, 0, 0, 150},
    {D100Move, 155, 75, 250}, {D100LeftUp, 0, 0, 100},  {D100End, 0, 0, 0},
};

/* Escape ignored, then a drop on the second target, whose effect is the scroll bit alone. */
static const D100Step d100_escape_ignored[] = {
    {D100Move, 70, 94, 150},  {D100Move, 150, 70, 150}, {D100Escape, 0, 0, 150},
    {D100Move, 155, 75, 150}, {D100Move, 290, 70, 150}, {D100LeftUp, 0, 0, 150},
    {D100End, 0, 0, 0},
};

static const D100Step d100_right[] = {
    {D100Move, 70, 94, 150},           {D100Move, 150, 70, 150},
    {D100RightDown, 0, 0, 150},        {D100Move, 155, 75, 150},
    {D100RightUp, 0, 0, 150},          {D100KeyDown, VK_CONTROL, 0, 150},
    {D100Move, 160, 80, 150},          {D100KeyUp, VK_CONTROL, 0, 150},
    {D100KeyDown, VK_SHIFT, 0, 150},   {D100KeyUp, VK_SHIFT, 0, 150},
    {D100LeftUp, 0, 0, 150},           {D100End, 0, 0, 0},
};

static const D100Step d100_quit[] = {
    {D100Move, 70, 94, 150}, {D100Move, 150, 70, 150}, {D100Quit, 0, 0, 150},
    {D100Move, 155, 75, 250}, {D100LeftUp, 0, 0, 100}, {D100End, 0, 0, 0},
};

static const D100Step d100_revoke_steps[] = {
    {D100Move, 70, 94, 150},  {D100Move, 150, 70, 150}, {D100Move, 155, 75, 150},
    {D100Move, 160, 80, 150}, {D100Move, 165, 85, 150}, {D100LeftUp, 0, 0, 150},
    {D100End, 0, 0, 0},
};

/* Over this program's target, then the child's, and let go there. */
static const D100Step d100_across[] = {
    {D100Move, 70, 94, 150},   {D100Move, 150, 70, 150}, {D100Move, 530, 100, 200},
    {D100Move, 535, 105, 200}, {D100LeftUp, 0, 0, 200},  {D100End, 0, 0, 0},
};

static const D100Case d100_cases[] = {
    {"order", d100_order, 1, D100_DRAGDROP_S_USEDEFAULTCURSORS, D100_S_OK,
     D100_DROPEFFECT_COPY | D100_DROPEFFECT_LINK, 0, 1, 0},
    {"poll1", d100_poll, 1, D100_DRAGDROP_S_USEDEFAULTCURSORS, D100_S_OK, D100_DROPEFFECT_COPY, 0,
     0, 1},
    {"poll2", d100_poll, 1, D100_DRAGDROP_S_USEDEFAULTCURSORS, D100_S_OK, D100_DROPEFFECT_COPY, 0,
     0, 1},
    {"escape", d100_escape, 1, D100_DRAGDROP_S_USEDEFAULTCURSORS, D100_S_OK, D100_DROPEFFECT_COPY,
     0, 1, 0},
    {"escign", d100_escape_ignored, 0, D100_S_OK, D100_S_OK, D100_DROPEFFECT_COPY, 0, 1, 0},
    {"right", d100_right, 1, D100_DRAGDROP_S_USEDEFAULTCURSORS, D100_E_FAIL, D100_DROPEFFECT_MOVE,
     0, 1, 0},
    {"quit", d100_quit, 1, D100_DRAGDROP_S_USEDEFAULTCURSORS, D100_S_OK, D100_DROPEFFECT_COPY, 0, 1,
     0},
    {"revoke", d100_revoke_steps, 1, D100_DRAGDROP_S_USEDEFAULTCURSORS, D100_S_OK,
     D100_DROPEFFECT_COPY, 2, 1, 0},
};

static const D100Case d100_across_case = {
    "across", d100_across, 1, D100_DRAGDROP_S_USEDEFAULTCURSORS, D100_S_OK, D100_DROPEFFECT_COPY,
    0, 1, 0,
};

/* ---- state ----------------------------------------------------------------------------------- */

static HINSTANCE d100_instance;
static DWORD d100_started;
static const char *d100_phase_name;
static DWORD d100_phase_start;
static DWORD d100_main_thread;
static HWND d100_main;
static HWND d100_source_window;
static HWND d100_target1_window;
static HWND d100_inner1_window;
static HWND d100_target2_window;
static HWND d100_inner2_window;
static HWND d100_plain_window;
static HWND d100_kid_window;
static volatile LONG d100_pressed;
static volatile LONG d100_closing;
static const D100Case *d100_case;
static DWORD d100_t0;
static D100Event d100_events[D100_EVENTS_MAX];
static DWORD d100_event_count;
static DWORD d100_events_lost;
static DWORD d100_round_start[D100_ROUNDS_MAX];
static DWORD d100_round_count;

/* What the helper thread did, for this thread to print. */
static const D100Step *volatile d100_script;
static volatile DWORD d100_hand_steps;
static volatile DWORD d100_hand_missed;
static volatile LONG d100_hand_done;
static volatile DWORD d100_marks[D100_MARKS];
static volatile LONG d100_right_held;

/* The cursors a drag can show: OLE32's own, the system's arrow and no-entry sign. */
static HCURSOR d100_cursors[10];
static HCURSOR d100_entry_cursor;

/* ---- helpers --------------------------------------------------------------------------------- */

static DWORD d100_now(void)
{
    return d100_time_get_time != NULL ? d100_time_get_time() : GetTickCount();
}

static DWORD d100_ms(DWORD elapsed)
{
    return (elapsed + 5) / 10 * 10;
}

static void d100_bind(int quiet)
{
    DWORD index;
    DWORD found = 0;
    DWORD missing = 0;
    const char *first = "-";

    for (index = 0; index < sizeof(d100_binds) / sizeof(d100_binds[0]); index++) {
        const D100Bind *bind = &d100_binds[index];
        HMODULE module = GetModuleHandleA(bind->dll);

        if (module == NULL) {
            module = LoadLibraryA(bind->dll);
        }
        *bind->slot = module != NULL ? GetProcAddress(module, bind->name) : NULL;
        if (*bind->slot != NULL) {
            found++;
        } else {
            if (missing == 0) {
                first = bind->name;
            }
            missing++;
        }
    }
    if (quiet) {
        return;
    }
    probe_start("bind");
    probe_u32("found", found);
    probe_u32("miss", missing);
    probe_str("first", first);
    probe_end();
    probe_start("clk");
    probe_str("src", d100_time_get_time != NULL ? "mm" : "tick");
    probe_end();
}

static void d100_phase_end(void)
{
    if (d100_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", d100_phase_name);
    probe_u32("el", (GetTickCount() - d100_phase_start + 250) / 500);
    probe_end();
    d100_phase_name = NULL;
}

static void d100_phase(const char *name)
{
    d100_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    d100_phase_name = name;
    d100_phase_start = GetTickCount();
}

static int d100_too_late(const char *phase)
{
    if (GetTickCount() - d100_started < D100_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static void d100_absent(const char *name)
{
    probe_start("absent");
    probe_str("f", name);
    probe_end();
}

static int d100_same_guid(const D100Guid *left, const D100Guid *right)
{
    const BYTE *a = (const BYTE *) left;
    const BYTE *b = (const BYTE *) right;
    DWORD index;

    for (index = 0; index < sizeof(D100Guid); index++) {
        if (a[index] != b[index]) {
            return 0;
        }
    }
    return 1;
}

/* Every message for this thread dispatched, for @p ms. */
static void d100_drain(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    do {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(10);
    } while (GetTickCount() - start < ms);
}

static BYTE d100_cursor_index(HCURSOR cursor)
{
    BYTE index;

    if (cursor == NULL) {
        return 0;
    }
    for (index = 0; index < 9; index++) {
        if (d100_cursors[index] != NULL && d100_cursors[index] == cursor) {
            return (BYTE) (index + 1);
        }
    }
    return (BYTE) (cursor == d100_entry_cursor ? 10 : 11);
}

static void d100_cursor_field(const char *key, BYTE index)
{
    static const char *const names[12] = {"nul", "c1", "c2", "c3", "c4", "c5",
                                          "c6",  "c7", "arw", "no", "ent", "oth"};

    probe_str(key, names[index < 12 ? index : 11]);
}

/* ---- the record ------------------------------------------------------------------------------ */

static D100Event *d100_record(char kind, char who)
{
    D100Event *event;

    if (d100_event_count >= D100_EVENTS_MAX) {
        d100_events_lost++;
        return NULL;
    }
    event = &d100_events[d100_event_count++];
    probe_zero(event, sizeof(*event));
    event->kind = kind;
    event->who = who;
    event->at = d100_now() - d100_t0;
    return event;
}

static int d100_same_event(const D100Event *left, const D100Event *right)
{
    return left->kind == right->kind && left->who == right->who && left->cursor == right->cursor &&
           left->data == right->data && left->a == right->a && left->b == right->b &&
           left->c == right->c && left->answer == right->answer && left->x == right->x &&
           left->y == right->y;
}

/* The events from @p first up to the next QueryContinueDrag: one round of DoDragDrop's loop. */
static void d100_split_rounds(void)
{
    DWORD index;

    d100_round_count = 0;
    for (index = 0; index < d100_event_count; index++) {
        if ((index == 0 || d100_events[index].kind == 'Q') && d100_round_count < D100_ROUNDS_MAX) {
            d100_round_start[d100_round_count++] = index;
        }
    }
}

static DWORD d100_round_end(DWORD round)
{
    return round + 1 < d100_round_count ? d100_round_start[round + 1] : d100_event_count;
}

static int d100_same_round(DWORD left, DWORD right)
{
    DWORD left_start = d100_round_start[left];
    DWORD right_start = d100_round_start[right];
    DWORD length = d100_round_end(left) - left_start;
    DWORD index;

    if (d100_round_end(right) - right_start != length) {
        return 0;
    }
    for (index = 0; index < length; index++) {
        if (!d100_same_event(&d100_events[left_start + index], &d100_events[right_start + index])) {
            return 0;
        }
    }
    return 1;
}

/* One recorded call on an "ev" line; the case is the "drag" line's above it. */
static void d100_event_line(DWORD round, const D100Event *event, DWORD repeats)
{
    char kind[2];
    char who[2];

    kind[0] = event->kind;
    kind[1] = '\0';
    who[0] = event->who;
    who[1] = '\0';
    probe_start("ev");
    probe_u32("r", round);
    probe_str("k", kind);
    switch (event->kind) {
    case 'Q':
        probe_u32("esc", event->a);
        probe_u32("ks", event->b);
        probe_hex("hr", (DWORD) event->answer);
        d100_cursor_field("cur", event->cursor);
        break;
    case 'F':
        probe_hex("eff", event->a);
        probe_hex("hr", (DWORD) event->answer);
        break;
    case 'E':
    case 'O':
    case 'D':
        probe_str("w", who);
        probe_u32("ks", event->a);
        probe_point("pt", event->x, event->y);
        probe_hex("in", event->b);
        probe_hex("out", event->c);
        probe_hex("hr", (DWORD) event->answer);
        if (event->kind != 'O') {
            probe_u32("d", event->data);
        }
        break;
    case 'L':
        probe_str("w", who);
        break;
    case 'r':
        probe_str("w", who);
        probe_hex("hr", (DWORD) event->answer);
        break;
    case 'i':
        probe_hex("iid", event->a);
        probe_hex("hr", (DWORD) event->answer);
        break;
    default:
        probe_u32("cf", event->a);
        probe_u32("ty", event->b);
        probe_hex("hr", (DWORD) event->answer);
        break;
    }
    if (repeats > 1) {
        probe_u32("rep", repeats);
    }
    probe_end();
}

/* Every round once, a run of identical rounds as its first with the count of the run. */
static void d100_event_lines(void)
{
    DWORD round = 0;
    DWORD printed = 0;

    d100_split_rounds();
    while (round < d100_round_count) {
        DWORD repeats = 1;
        DWORD index;

        while (round + repeats < d100_round_count && d100_same_round(round, round + repeats)) {
            repeats++;
        }
        for (index = d100_round_start[round]; index < d100_round_end(round); index++) {
            d100_event_line(printed, &d100_events[index],
                            index == d100_round_start[round] ? repeats : 1);
        }
        printed++;
        round += repeats;
    }
}

/* How many calls of each kind, so a run whose events are not printed still says what came. */
static void d100_summary_line(const char *label)
{
    DWORD counts[8];
    DWORD index;
    static const char kinds[8] = {'Q', 'F', 'E', 'O', 'L', 'D', 'g', 'i'};

    probe_zero(counts, sizeof(counts));
    for (index = 0; index < d100_event_count; index++) {
        DWORD kind;

        for (kind = 0; kind < 8; kind++) {
            if (d100_events[index].kind == kinds[kind]) {
                counts[kind]++;
            }
        }
    }
    probe_start("sum");
    probe_str("c", label);
    probe_u32("q", counts[0]);
    probe_u32("f", counts[1]);
    probe_u32("e", counts[2]);
    probe_u32("o", counts[3]);
    probe_u32("l", counts[4]);
    probe_u32("d", counts[5]);
    probe_u32("g", counts[6]);
    probe_u32("i", counts[7]);
    probe_u32("ev", d100_event_count);
    probe_u32("lost", d100_events_lost);
    probe_end();
}

/* The QueryContinueDrag calls between two of the helper's marks: how many, how far apart. */
static void d100_poll_line(const char *label, const char *over, DWORD from, DWORD to)
{
    DWORD index;
    DWORD count = 0;
    DWORD last = 0;
    DWORD shortest = 0xFFFFFFFFUL;
    DWORD longest = 0;

    for (index = 0; index < d100_event_count; index++) {
        const D100Event *event = &d100_events[index];

        if (event->kind != 'Q' || event->at < from || event->at > to) {
            continue;
        }
        if (count != 0) {
            DWORD gap = event->at - last;

            shortest = gap < shortest ? gap : shortest;
            longest = gap > longest ? gap : longest;
        }
        last = event->at;
        count++;
    }
    probe_start("poll");
    probe_str("c", label);
    probe_str("over", over);
    probe_u32("span", d100_ms(to - from));
    probe_u32("n", count);
    probe_u32("min", count > 1 ? d100_ms(shortest) : 0);
    probe_u32("max", count > 1 ? d100_ms(longest) : 0);
    probe_end();
}

/* ---- the drop source ------------------------------------------------------------------------- */

static D100Result WINAPI d100_head_query(void *self, const D100Guid *iid, void **out)
{
    D100Head *head = (D100Head *) self;

    if (out == NULL) {
        return D100_E_POINTER;
    }
    if (iid != NULL && (d100_same_guid(iid, &d100_iid_unknown) ||
                        (head->own != NULL && d100_same_guid(iid, head->own)))) {
        *out = self;
        head->refs++;
        return D100_S_OK;
    }
    *out = NULL;
    return D100_E_NOINTERFACE;
}

static ULONG WINAPI d100_head_add_ref(void *self)
{
    return (ULONG) ++((D100Head *) self)->refs;
}

static ULONG WINAPI d100_head_release(void *self)
{
    return (ULONG) --((D100Head *) self)->refs;
}

/*
 * As RichEdit's: Escape cancels, unless this drag is the one that ignores
 * it; a drag without the left button drops; the right button is ignored.
 */
static D100Result WINAPI d100_source_continue(void *self, BOOL escape, DWORD keys)
{
    D100Result answer = D100_S_OK;
    D100Event *event;

    (void) self;
    if (escape && d100_case->escape_cancels) {
        answer = D100_DRAGDROP_S_CANCEL;
    } else if ((keys & D100_MK_LBUTTON) == 0) {
        answer = D100_DRAGDROP_S_DROP;
    }
    event = d100_record('Q', 's');
    if (event != NULL) {
        event->a = (DWORD) escape;
        event->b = keys;
        event->answer = answer;
        event->cursor = d100_cursor_index(GetCursor());
    }
    return answer;
}

static D100Result WINAPI d100_source_feedback(void *self, DWORD effect)
{
    D100Event *event = d100_record('F', 's');

    (void) self;
    if (event != NULL) {
        event->a = effect;
        event->answer = d100_case->feedback;
    }
    return d100_case->feedback;
}

static const D100SourceTable d100_source_table = {d100_head_query, d100_head_add_ref,
                                                  d100_head_release, d100_source_continue,
                                                  d100_source_feedback};

static D100Head d100_source = {&d100_source_table, 0, &d100_iid_source};

/* ---- the drop targets ------------------------------------------------------------------------ */

static BYTE d100_data_identity(void *data);

static D100Event *d100_target_event(char kind, const D100Target *target, DWORD keys,
                                    D100Point point, DWORD in)
{
    D100Event *event = d100_record(kind, target->who);

    if (event != NULL) {
        event->a = keys;
        event->x = point.x;
        event->y = point.y;
        event->b = in;
    }
    return event;
}

static D100Result WINAPI d100_target_enter(void *self, void *data, DWORD keys, D100Point point,
                                           DWORD *effect)
{
    D100Target *target = (D100Target *) self;
    DWORD in = effect != NULL ? *effect : 0xFFFFFFFFUL;
    D100Event *event;

    if (effect != NULL && target->enter_answer == D100_S_OK) {
        *effect = target->effect;
    }
    event = d100_target_event('E', target, keys, point, in);
    if (event != NULL) {
        event->c = effect != NULL ? *effect : 0xFFFFFFFFUL;
        event->answer = target->enter_answer;
        event->data = d100_data_identity(data);
    }
    return target->enter_answer;
}

static D100Result WINAPI d100_target_over(void *self, DWORD keys, D100Point point, DWORD *effect)
{
    D100Target *target = (D100Target *) self;
    DWORD in = effect != NULL ? *effect : 0xFFFFFFFFUL;
    D100Event *event;

    if (effect != NULL) {
        *effect = target->effect;
    }
    event = d100_target_event('O', target, keys, point, in);
    if (event != NULL) {
        event->c = effect != NULL ? *effect : 0xFFFFFFFFUL;
        event->answer = D100_S_OK;
    }
    target->overs++;
    if (target->revoke_at != 0 && target->overs == target->revoke_at && d100_revoke != NULL) {
        D100Result answer = d100_revoke(target->window);

        event = d100_record('r', target->who);
        if (event != NULL) {
            event->answer = answer;
        }
    }
    return D100_S_OK;
}

static D100Result WINAPI d100_target_leave(void *self)
{
    d100_record('L', ((D100Target *) self)->who);
    return D100_S_OK;
}

static D100Result WINAPI d100_target_drop(void *self, void *data, DWORD keys, D100Point point,
                                          DWORD *effect)
{
    D100Target *target = (D100Target *) self;
    DWORD in = effect != NULL ? *effect : 0xFFFFFFFFUL;
    D100Event *event;

    if (effect != NULL) {
        *effect = target->drop_effect;
    }
    event = d100_target_event('D', target, keys, point, in);
    if (event != NULL) {
        event->c = effect != NULL ? *effect : 0xFFFFFFFFUL;
        event->answer = target->drop_answer;
        event->data = d100_data_identity(data);
    }
    return target->drop_answer;
}

static const D100TargetTable d100_target_table = {d100_head_query,   d100_head_add_ref,
                                                  d100_head_release, d100_target_enter,
                                                  d100_target_over,  d100_target_leave,
                                                  d100_target_drop};

/* The first target answers copy; the second link and scroll, which the source does not allow. */
static D100Target d100_target1 = {{&d100_target_table, 0, &d100_iid_target}, '1', NULL, D100_S_OK,
                                  D100_DROPEFFECT_COPY, D100_S_OK, D100_DROPEFFECT_COPY, 0, 0};
static D100Target d100_target2 = {{&d100_target_table, 0, &d100_iid_target}, '2', NULL, D100_S_OK,
                                  D100_DROPEFFECT_LINK | D100_DROPEFFECT_SCROLL, D100_S_OK,
                                  D100_DROPEFFECT_LINK, 0, 0};
static D100Target d100_inner = {{&d100_target_table, 0, &d100_iid_target}, 'c', NULL, D100_S_FALSE,
                                D100_DROPEFFECT_COPY, D100_S_OK, D100_DROPEFFECT_COPY, 0, 0};

/* ---- the data object ------------------------------------------------------------------------- */

static const char d100_text[] = "Q100 drag";

static D100Result WINAPI d100_data_query(void *self, const D100Guid *iid, void **out)
{
    D100Result answer = d100_head_query(self, iid, out);
    D100Event *event = d100_record('i', 'd');

    if (event != NULL) {
        event->a = iid != NULL ? iid->d1 : 0xFFFFFFFFUL;
        event->answer = answer;
    }
    return answer;
}

static D100Event *d100_data_event(char kind, const D100Format *format, D100Result answer)
{
    D100Event *event = d100_record(kind, 'd');

    if (event != NULL) {
        event->a = format != NULL ? format->cf : 0xFFFFFFFFUL;
        event->b = format != NULL ? format->tymed : 0xFFFFFFFFUL;
        event->answer = answer;
    }
    return event;
}

static int d100_text_format(const D100Format *format)
{
    return format != NULL && format->cf == CF_TEXT && (format->tymed & D100_TYMED_HGLOBAL) != 0;
}

static D100Result WINAPI d100_data_get(void *self, D100Format *format, D100Medium *medium)
{
    D100Result answer = D100_DV_E_FORMATETC;
    HGLOBAL block;
    char *text;
    DWORD index;

    (void) self;
    if (medium != NULL) {
        medium->tymed = 0;
        medium->handle = NULL;
        medium->release = NULL;
    }
    if (d100_text_format(format) && medium != NULL) {
        block = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, sizeof(d100_text));
        text = block != NULL ? (char *) GlobalLock(block) : NULL;
        if (text != NULL) {
            for (index = 0; index < sizeof(d100_text); index++) {
                text[index] = d100_text[index];
            }
            GlobalUnlock(block);
            medium->tymed = D100_TYMED_HGLOBAL;
            medium->handle = block;
            answer = D100_S_OK;
        }
    }
    d100_data_event('g', format, answer);
    return answer;
}

static D100Result WINAPI d100_data_get_here(void *self, D100Format *format, D100Medium *medium)
{
    (void) self;
    (void) medium;
    d100_data_event('h', format, D100_E_NOTIMPL);
    return D100_E_NOTIMPL;
}

static D100Result WINAPI d100_data_query_get(void *self, D100Format *format)
{
    D100Result answer = d100_text_format(format) ? D100_S_OK : D100_DV_E_FORMATETC;

    (void) self;
    d100_data_event('q', format, answer);
    return answer;
}

static D100Result WINAPI d100_data_canonical(void *self, D100Format *format, D100Format *out)
{
    (void) self;
    if (out != NULL) {
        out->device = NULL;
    }
    d100_data_event('c', format, D100_E_NOTIMPL);
    return D100_E_NOTIMPL;
}

static D100Result WINAPI d100_data_set(void *self, D100Format *format, D100Medium *medium,
                                       BOOL release_it)
{
    (void) self;
    (void) medium;
    (void) release_it;
    d100_data_event('s', format, D100_E_NOTIMPL);
    return D100_E_NOTIMPL;
}

static D100Result WINAPI d100_data_enum(void *self, DWORD direction, void **out);

static D100Result WINAPI d100_data_advise(void *self, D100Format *format, DWORD advf, void *sink,
                                          DWORD *connection)
{
    (void) self;
    (void) advf;
    (void) sink;
    if (connection != NULL) {
        *connection = 0;
    }
    d100_data_event('a', format, (LONG) 0x80040003UL);
    return (LONG) 0x80040003UL;
}

static D100Result WINAPI d100_data_unadvise(void *self, DWORD connection)
{
    (void) self;
    (void) connection;
    return (LONG) 0x80040003UL;
}

static D100Result WINAPI d100_data_enum_advise(void *self, void **out)
{
    (void) self;
    if (out != NULL) {
        *out = NULL;
    }
    return (LONG) 0x80040003UL;
}

static const D100DataTable d100_data_table = {
    d100_data_query,    d100_head_add_ref,   d100_head_release,   d100_data_get,
    d100_data_get_here, d100_data_query_get, d100_data_canonical, d100_data_set,
    d100_data_enum,     d100_data_advise,    d100_data_unadvise,  d100_data_enum_advise,
};

static D100Head d100_data = {&d100_data_table, 0, &d100_iid_data};

/* 1 for this program's data object, 2 for any other (OLE32's own), 0 for none. */
static BYTE d100_data_identity(void *data)
{
    if (data == NULL) {
        return 0;
    }
    return (BYTE) (data == (void *) &d100_data ? 1 : 2);
}

static const D100Format d100_text_offer = {CF_TEXT, NULL, D100_DVASPECT_CONTENT, -1,
                                           D100_TYMED_HGLOBAL};

static D100Result WINAPI d100_list_query(void *self, const D100Guid *iid, void **out)
{
    if (out == NULL) {
        return D100_E_POINTER;
    }
    if (iid != NULL &&
        (d100_same_guid(iid, &d100_iid_unknown) || d100_same_guid(iid, &d100_iid_enum_format))) {
        *out = self;
        ((D100List *) self)->refs++;
        return D100_S_OK;
    }
    *out = NULL;
    return D100_E_NOINTERFACE;
}

static ULONG WINAPI d100_list_add_ref(void *self)
{
    return (ULONG) ++((D100List *) self)->refs;
}

static ULONG WINAPI d100_list_release(void *self)
{
    D100List *list = (D100List *) self;
    LONG left = --list->refs;

    if (left == 0) {
        HeapFree(GetProcessHeap(), 0, list);
    }
    return (ULONG) left;
}

static D100Result WINAPI d100_list_next(void *self, ULONG count, void *out, ULONG *fetched)
{
    D100List *list = (D100List *) self;
    D100Format *formats = (D100Format *) out;
    ULONG given = 0;

    if (out == NULL) {
        return (LONG) 0x80070057UL;
    }
    if (count > 0 && list->position == 0) {
        formats[0].cf = d100_text_offer.cf;
        formats[0].device = NULL;
        formats[0].aspect = d100_text_offer.aspect;
        formats[0].index = d100_text_offer.index;
        formats[0].tymed = d100_text_offer.tymed;
        list->position = 1;
        given = 1;
    }
    if (fetched != NULL) {
        *fetched = given;
    }
    return given == count ? D100_S_OK : D100_S_FALSE;
}

static D100Result WINAPI d100_list_skip(void *self, ULONG count)
{
    D100List *list = (D100List *) self;

    if (count == 0) {
        return D100_S_OK;
    }
    if (list->position == 0) {
        list->position = 1;
        return count == 1 ? D100_S_OK : D100_S_FALSE;
    }
    return D100_S_FALSE;
}

static D100Result WINAPI d100_list_reset(void *self)
{
    ((D100List *) self)->position = 0;
    return D100_S_OK;
}

static D100Result WINAPI d100_list_clone(void *self, void **out);

static const D100EnumTable d100_list_table = {d100_list_query, d100_list_add_ref, d100_list_release,
                                              d100_list_next,  d100_list_skip,    d100_list_reset,
                                              d100_list_clone};

static D100List *d100_list_new(DWORD position)
{
    D100List *list = (D100List *) HeapAlloc(GetProcessHeap(), 0, sizeof(D100List));

    if (list != NULL) {
        list->table = &d100_list_table;
        list->refs = 1;
        list->position = position;
    }
    return list;
}

static D100Result WINAPI d100_list_clone(void *self, void **out)
{
    if (out == NULL) {
        return (LONG) 0x80070057UL;
    }
    *out = d100_list_new(((D100List *) self)->position);
    return *out != NULL ? D100_S_OK : (LONG) 0x8007000EUL;
}

static D100Result WINAPI d100_data_enum(void *self, DWORD direction, void **out)
{
    D100Result answer;
    D100Format asked;

    (void) self;
    asked.cf = 0;
    asked.tymed = direction;
    if (out == NULL) {
        return (LONG) 0x80070057UL;
    }
    *out = direction == D100_DATADIR_GET ? d100_list_new(0) : NULL;
    answer = *out != NULL ? D100_S_OK : direction == D100_DATADIR_GET ? (LONG) 0x8007000EUL
                                                                       : D100_E_NOTIMPL;
    d100_data_event('e', &asked, answer);
    return answer;
}

/* ---- the windows ----------------------------------------------------------------------------- */

static LRESULT CALLBACK d100_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_LBUTTONDOWN && window == d100_source_window) {
        d100_pressed = 1;
    }
    if (message == WM_CLOSE && window == d100_kid_window) {
        d100_closing = 1;
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void d100_register_class(const char *name)
{
    WNDCLASSA window_class;

    probe_zero(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = d100_window_proc;
    window_class.hInstance = d100_instance;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszClassName = name;
    RegisterClassA(&window_class);
}

static HWND d100_child(HWND parent, int x, int y, int width, int height)
{
    return CreateWindowExA(0, D100_CLASS, "", WS_CHILD | WS_VISIBLE | WS_BORDER, x, y, width,
                           height, parent, NULL, d100_instance, NULL);
}

/* The source, the two targets with their children and the window without a target. */
static int d100_make_windows(void)
{
    d100_register_class(D100_CLASS);
    d100_main = CreateWindowExA(WS_EX_TOPMOST, D100_CLASS, "Q100 drag",
                                WS_POPUP | WS_BORDER | WS_VISIBLE, D100_MAIN_X, D100_MAIN_Y,
                                D100_MAIN_W, D100_MAIN_H, NULL, NULL, d100_instance, NULL);
    if (d100_main == NULL) {
        return 0;
    }
    d100_source_window = d100_child(d100_main, 8, 8, 90, 90);
    d100_target1_window = d100_child(d100_main, 106, 8, 90, 90);
    d100_inner1_window = d100_child(d100_target1_window, 50, 50, 30, 30);
    d100_target2_window = d100_child(d100_main, 204, 8, 90, 90);
    d100_inner2_window = d100_child(d100_target2_window, 8, 50, 40, 30);
    d100_plain_window = d100_child(d100_main, 302, 8, 90, 90);
    probe_name_window(d100_main, "main");
    probe_name_window(d100_source_window, "src");
    probe_name_window(d100_target1_window, "t1");
    probe_name_window(d100_inner1_window, "t1kid");
    probe_name_window(d100_target2_window, "t2");
    probe_name_window(d100_inner2_window, "t2kid");
    probe_name_window(d100_plain_window, "none");
    d100_target1.window = d100_target1_window;
    d100_target2.window = d100_target2_window;
    d100_inner.window = d100_inner2_window;
    SetForegroundWindow(d100_main);
    UpdateWindow(d100_main);
    d100_drain(200);
    return d100_source_window != NULL && d100_plain_window != NULL;
}

/* Which window is under each point the scripts use, so a moved layout shows at once. */
static void d100_layout_lines(void)
{
    static const short points[9][2] = {{64, 94},   {150, 70},  {193, 115},
                                       {290, 70},  {254, 115}, {368, 94},
                                       {220, 200}, {530, 100}, {160, 80}};
    POINT point;
    DWORD index;

    for (index = 0; index < 9; index++) {
        HWND window;

        point.x = points[index][0];
        point.y = points[index][1];
        probe_quiet++;
        window = WindowFromPoint(point);
        probe_quiet--;
        probe_start("at");
        probe_point("pt", point.x, point.y);
        probe_window("w", window);
        probe_end();
    }
}

/* ---- the helper thread ----------------------------------------------------------------------- */

static void d100_key(BYTE vk, BYTE scan, int up)
{
    if (!probe_in_front()) {
        d100_hand_missed++;
        return;
    }
    keybd_event(vk, scan, up ? KEYEVENTF_KEYUP : 0, 0);
}

static BYTE d100_scan(BYTE vk)
{
    if (vk == VK_CONTROL) {
        return 0x1D;
    }
    return (BYTE) (vk == VK_SHIFT ? 0x2A : 0x01);
}

static DWORD WINAPI d100_hand(LPVOID unused)
{
    const D100Step *step;

    (void) unused;
    for (step = d100_script; step->action != D100End; step++) {
        Sleep(step->wait);
        switch (step->action) {
        case D100Move:
            probe_in_move(step->x, step->y);
            break;
        case D100LeftUp:
            probe_in_release();
            break;
        case D100RightDown:
            d100_right_held = 1;
            mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0);
            break;
        case D100RightUp:
            d100_right_held = 0;
            mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
            break;
        case D100KeyDown:
            d100_key((BYTE) step->x, d100_scan((BYTE) step->x), 0);
            break;
        case D100KeyUp:
            d100_key((BYTE) step->x, d100_scan((BYTE) step->x), 1);
            break;
        case D100Escape:
            d100_key(VK_ESCAPE, 0x01, 0);
            d100_key(VK_ESCAPE, 0x01, 1);
            break;
        case D100Quit:
            PostThreadMessageA(d100_main_thread, WM_QUIT, 7, 0);
            break;
        case D100Mark:
            if (step->x >= 0 && step->x < D100_MARKS) {
                d100_marks[step->x] = d100_now() - d100_t0;
            }
            break;
        default:
            break;
        }
        d100_hand_steps++;
    }
    d100_hand_done = 1;
    return 0;
}

/* ---- one drag -------------------------------------------------------------------------------- */

/* The left button pressed on the source and the press taken, as RichEdit has it when it drags. */
static int d100_press(void)
{
    MSG message;
    DWORD start;

    d100_pressed = 0;
    SetForegroundWindow(d100_main);
    d100_drain(100);
    if (!probe_in_press(D100_PRESS_X, D100_PRESS_Y, D100_HOLD_MS)) {
        return 0;
    }
    start = GetTickCount();
    while (!d100_pressed && GetTickCount() - start < 1000) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
    /* A move USER queues after the press would start Windows 95's loop before the helper's. */
    start = GetTickCount();
    while (GetTickCount() - start < 60) {
        while (PeekMessageA(&message, NULL, WM_MOUSEMOVE, WM_MOUSEMOVE, PM_REMOVE)) {
        }
        Sleep(10);
    }
    return d100_pressed && GetAsyncKeyState(VK_LBUTTON) < 0;
}

/* Every button and key the script may have left down let go, and what is queued taken. */
static DWORD d100_tidy(void)
{
    MSG message;
    DWORD quit = 0xFFFFFFFFUL;

    if (PeekMessageA(&message, NULL, WM_QUIT, WM_QUIT, PM_REMOVE)) {
        quit = (DWORD) message.wParam;
    }
    if (GetAsyncKeyState(VK_LBUTTON) < 0) {
        probe_in_release();
    }
    if (d100_right_held || GetAsyncKeyState(VK_RBUTTON) < 0) {
        mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
        d100_right_held = 0;
    }
    if (GetAsyncKeyState(VK_CONTROL) < 0) {
        keybd_event(VK_CONTROL, 0x1D, KEYEVENTF_KEYUP, 0);
    }
    if (GetAsyncKeyState(VK_SHIFT) < 0) {
        keybd_event(VK_SHIFT, 0x2A, KEYEVENTF_KEYUP, 0);
    }
    d100_drain(200);
    if (quit == 0xFFFFFFFFUL && PeekMessageA(&message, NULL, WM_QUIT, WM_QUIT, PM_REMOVE)) {
        quit = (DWORD) message.wParam;
    }
    return quit;
}

static void d100_drag(const D100Case *item)
{
    HANDLE thread;
    DWORD id;
    DWORD effect = 0xEEEEEEEEUL;
    DWORD elapsed;
    DWORD index;
    DWORD quit;
    LONG data_refs = d100_data.refs;
    LONG source_refs = d100_source.refs;
    HCURSOR end_cursor;
    D100Result answer;

    d100_case = item;
    d100_target1.drop_answer = item->drop_answer;
    d100_target1.drop_effect = item->drop_effect;
    d100_target1.revoke_at = item->revoke_at;
    d100_target1.overs = 0;
    d100_event_count = 0;
    d100_events_lost = 0;
    d100_hand_steps = 0;
    d100_hand_missed = 0;
    d100_hand_done = 0;
    for (index = 0; index < D100_MARKS; index++) {
        d100_marks[index] = 0;
    }
    if (!d100_press()) {
        probe_start("nopress");
        probe_str("c", item->label);
        probe_u32("seen", (DWORD) d100_pressed);
        probe_end();
        d100_tidy();
        return;
    }
    d100_entry_cursor = GetCursor();
    d100_script = item->script;
    probe_in_watch(D100_WATCH_MS);
    d100_t0 = d100_now();
    thread = CreateThread(NULL, 0, d100_hand, NULL, 0, &id);
    answer = d100_do_drag(&d100_data, &d100_source, D100_DROPEFFECT_COPY | D100_DROPEFFECT_MOVE,
                          &effect);
    elapsed = d100_now() - d100_t0;
    end_cursor = GetCursor();
    if (thread != NULL) {
        WaitForSingleObject(thread, 4000);
        CloseHandle(thread);
    }
    probe_in_watch_off();
    quit = d100_tidy();
    probe_start("drag");
    probe_str("c", item->label);
    probe_hex("hr", (DWORD) answer);
    probe_hex("eff", effect);
    probe_u32("el", d100_ms(elapsed));
    d100_cursor_field("ent", d100_cursor_index(d100_entry_cursor));
    d100_cursor_field("end", d100_cursor_index(end_cursor));
    probe_s32("data", d100_data.refs - data_refs);
    probe_s32("src", d100_source.refs - source_refs);
    probe_end();
    probe_start("hand");
    probe_str("c", item->label);
    probe_u32("steps", d100_hand_steps);
    probe_u32("miss", d100_hand_missed);
    probe_u32("done", (DWORD) d100_hand_done);
    probe_u32("wd", probe_in_watch_fired());
    probe_u32("held", probe_in_fired());
    if (quit != 0xFFFFFFFFUL) {
        probe_u32("quit", quit);
    }
    probe_end();
    d100_summary_line(item->label);
    if (item->poll) {
        d100_poll_line(item->label, "t1", d100_marks[0], d100_marks[1]);
        d100_poll_line(item->label, "none", d100_marks[2], d100_marks[3]);
    }
    if (item->events) {
        d100_event_lines();
    }
}

/* ---- Q100DRAG -------------------------------------------------------------------------------- */

static void d100_target_refs(const char *when)
{
    probe_start("refs");
    probe_str("w", when);
    probe_s32("t1", d100_target1.head.refs);
    probe_s32("t2", d100_target2.head.refs);
    probe_s32("tc", d100_inner.head.refs);
    probe_s32("data", d100_data.refs);
    probe_s32("src", d100_source.refs);
    probe_end();
}

static void d100_register_line(const char *label, HWND window, void *target)
{
    D100Result answer = d100_register(window, target);

    probe_start("reg");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_end();
}

static void d100_revoke_line(const char *label, HWND window)
{
    D100Result answer = d100_revoke(window);

    probe_start("unreg");
    probe_str("c", label);
    probe_hex("hr", (DWORD) answer);
    probe_end();
}

static void d100_load_cursors(void)
{
    HMODULE ole = GetModuleHandleA("OLE32.DLL");
    DWORD index;

    for (index = 0; index < 7; index++) {
        d100_cursors[index] = ole != NULL ? LoadCursorA(ole, MAKEINTRESOURCE(index + 1)) : NULL;
    }
    d100_cursors[7] = LoadCursorA(NULL, IDC_ARROW);
    d100_cursors[8] = LoadCursorA(NULL, MAKEINTRESOURCE(32648));
    probe_start("curs");
    probe_u32("ole", (DWORD) (d100_cursors[0] != NULL));
    probe_u32("n", (DWORD) (d100_cursors[0] != NULL) + (d100_cursors[1] != NULL) +
                       (d100_cursors[2] != NULL) + (d100_cursors[3] != NULL) +
                       (d100_cursors[4] != NULL) + (d100_cursors[5] != NULL) +
                       (d100_cursors[6] != NULL));
    probe_u32("no", (DWORD) (d100_cursors[8] != NULL));
    probe_end();
}

static void d100_drags(void)
{
    DWORD effect = 0xEEEEEEEEUL;
    D100Result answer;
    DWORD index;

    d100_phase("setup");
    if (!d100_make_windows()) {
        d100_absent("window");
        return;
    }
    d100_layout_lines();
    d100_load_cursors();
    d100_register_line("t1", d100_target1_window, &d100_target1);
    d100_register_line("t2", d100_target2_window, &d100_target2);
    d100_register_line("t2kid", d100_inner2_window, &d100_inner);
    d100_register_line("again", d100_target1_window, &d100_target1);
    d100_register_line("nowin", NULL, &d100_target1);
    d100_revoke_line("none", d100_plain_window);
    d100_target_refs("reg");
    answer = d100_do_drag(&d100_data, &d100_source, D100_DROPEFFECT_COPY, NULL);
    probe_start("bad");
    probe_str("c", "noeffect");
    probe_hex("hr", (DWORD) answer);
    probe_end();
    answer = d100_do_drag(&d100_data, NULL, D100_DROPEFFECT_COPY, &effect);
    probe_start("bad");
    probe_str("c", "nosource");
    probe_hex("hr", (DWORD) answer);
    probe_hex("eff", effect);
    probe_end();
    for (index = 0; index < sizeof(d100_cases) / sizeof(d100_cases[0]); index++) {
        if (d100_too_late(d100_cases[index].label)) {
            break;
        }
        d100_phase(d100_cases[index].label);
        d100_drag(&d100_cases[index]);
        d100_target_refs(d100_cases[index].label);
    }
    d100_phase("after");
    d100_register_line("t1back", d100_target1_window, &d100_target1);
    d100_revoke_line("t1", d100_target1_window);
    d100_revoke_line("t2", d100_target2_window);
    d100_revoke_line("t2kid", d100_inner2_window);
    d100_target_refs("unreg");
    probe_in_park();
    DestroyWindow(d100_main);
    d100_drain(100);
}

/* ---- Q100DRGX: a target in another process --------------------------------------------------- */

static const char d100_kid_text_none[] = "-";
static char d100_kid_text[24];

/* The child's own target, which reads the text it is handed when the drop comes. */
static D100Result WINAPI d100_kid_drop(void *self, void *data, DWORD keys, D100Point point,
                                       DWORD *effect)
{
    D100Medium medium;
    D100Format format;
    D100Result got = D100_E_FAIL;
    D100Event *event;
    DWORD index;

    format.cf = CF_TEXT;
    format.device = NULL;
    format.aspect = D100_DVASPECT_CONTENT;
    format.index = -1;
    format.tymed = D100_TYMED_HGLOBAL;
    probe_zero(&medium, sizeof(medium));
    if (data != NULL) {
        got = D100_TABLE(data, D100DataTable)->get_data(data, &format, &medium);
    }
    if (got == D100_S_OK && medium.handle != NULL) {
        const char *text = (const char *) GlobalLock(medium.handle);

        for (index = 0; text != NULL && text[index] != '\0' && index + 1 < sizeof(d100_kid_text);
             index++) {
            d100_kid_text[index] = text[index];
        }
        d100_kid_text[index] = '\0';
        if (text != NULL) {
            GlobalUnlock(medium.handle);
        }
        if (d100_release_medium != NULL) {
            d100_release_medium(&medium);
        }
    }
    event = d100_record('t', 'x');
    if (event != NULL) {
        event->answer = got;
    }
    return d100_target_drop(self, data, keys, point, effect);
}

static const D100TargetTable d100_kid_table = {d100_head_query,   d100_head_add_ref,
                                               d100_head_release, d100_target_enter,
                                               d100_target_over,  d100_target_leave,
                                               d100_kid_drop};

static D100Target d100_kid_target = {{&d100_kid_table, 0, &d100_iid_target}, 'x', NULL, D100_S_OK,
                                     D100_DROPEFFECT_COPY, D100_S_OK, D100_DROPEFFECT_COPY, 0, 0};

/*
 * The child: a window of its own with a target registered on it, served
 * until the parent closes it; then what the target was told, printed while
 * the parent waits.
 */
static void d100_kid(void)
{
    HANDLE ready;
    MSG message;
    DWORD start;
    D100Result registered = D100_E_FAIL;
    DWORD index;

    probe_begin(D100_ACROSS_ID);
    d100_bind(1);
    d100_kid_text[0] = '\0';
    if (d100_ole_initialize == NULL || d100_register == NULL || d100_revoke == NULL) {
        ExitProcess(D100_CODE | 0xEE);
    }
    d100_ole_initialize(NULL);
    d100_register_class(D100_KID_CLASS);
    d100_kid_window = CreateWindowExA(WS_EX_TOPMOST, D100_KID_CLASS, "Q100 X", WS_POPUP | WS_BORDER,
                                      D100_KID_X, D100_KID_Y, 160, 120, NULL, NULL, d100_instance,
                                      NULL);
    if (d100_kid_window != NULL) {
        ShowWindow(d100_kid_window, SW_SHOWNOACTIVATE);
        UpdateWindow(d100_kid_window);
        d100_kid_target.window = d100_kid_window;
        registered = d100_register(d100_kid_window, &d100_kid_target);
    }
    d100_case = &d100_across_case;
    d100_t0 = d100_now();
    ready = CreateEventA(NULL, TRUE, FALSE, D100_READY);
    if (ready != NULL) {
        SetEvent(ready);
    }
    start = GetTickCount();
    while (!d100_closing && GetTickCount() - start < 20000) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
    probe_start("kidreg");
    probe_hex("hr", (DWORD) registered);
    probe_u32("closed", (DWORD) d100_closing);
    probe_end();
    for (index = 0; index < d100_event_count; index++) {
        d100_event_line(index, &d100_events[index], 1);
    }
    if (d100_kid_window != NULL) {
        d100_revoke(d100_kid_window);
        DestroyWindow(d100_kid_window);
    }
    probe_start("kidend");
    probe_u32("n", d100_event_count);
    probe_str("text", d100_kid_text[0] != '\0' ? d100_kid_text : d100_kid_text_none);
    probe_s32("refs", d100_kid_target.head.refs);
    probe_end();
    if (ready != NULL) {
        CloseHandle(ready);
    }
    d100_ole_uninitialize();
    ExitProcess(D100_CODE | (d100_event_count & 0xFF));
}

static void d100_across_drag(void)
{
    PROCESS_INFORMATION process;
    HANDLE ready;
    HWND kid_window = NULL;
    DWORD waited;
    DWORD code = 0;
    int killed = 0;
    BOOL spawned;

    d100_phase("setup");
    if (!d100_make_windows()) {
        d100_absent("window");
        return;
    }
    d100_load_cursors();
    d100_register_line("t1", d100_target1_window, &d100_target1);
    ready = CreateEventA(NULL, TRUE, FALSE, D100_READY);
    spawned = probe_spawn_self(D100_KID " 1", &process);
    waited = ready != NULL && spawned ? WaitForSingleObject(ready, 8000) : WAIT_TIMEOUT;
    if (waited == WAIT_OBJECT_0) {
        kid_window = FindWindowA(D100_KID_CLASS, NULL);
    }
    probe_start("kid");
    probe_str("c", "up");
    probe_u32("spawned", (DWORD) spawned);
    probe_u32("ready", (DWORD) (waited == WAIT_OBJECT_0));
    probe_u32("win", (DWORD) (kid_window != NULL));
    probe_end();
    if (kid_window != NULL) {
        d100_layout_lines();
        d100_phase("across");
        d100_drag(&d100_across_case);
        d100_target_refs("across");
    }
    d100_phase("kid");
    if (kid_window != NULL) {
        PostMessageA(kid_window, WM_CLOSE, 0, 0);
    }
    if (spawned) {
        if (WaitForSingleObject(process.hProcess, D100_KID_MS) != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 3000);
            killed = 1;
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("kid");
    probe_str("c", "end");
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
    if (ready != NULL) {
        CloseHandle(ready);
    }
    d100_revoke_line("t1", d100_target1_window);
    probe_in_park();
    DestroyWindow(d100_main);
    d100_drain(100);
}

/* ---- the entry ------------------------------------------------------------------------------- */

void w95t_entry(void)
{
    int across;
    const char *id;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    d100_started = GetTickCount();
    d100_instance = GetModuleHandleA(NULL);
    d100_main_thread = GetCurrentThreadId();
    if (probe_has_argument(D100_KID)) {
        d100_kid();
    }
    across = probe_has_argument(D100_ACROSS);
    id = across ? D100_ACROSS_ID : D100_DRAG_ID;
    probe_begin(id);
    probe_in_init(id);
    probe_env("start");
    d100_bind(0);
    if (d100_ole_initialize == NULL || d100_register == NULL || d100_revoke == NULL ||
        d100_do_drag == NULL) {
        d100_absent("DoDragDrop");
    } else {
        D100Result initialized = d100_ole_initialize(NULL);

        probe_start("init");
        probe_hex("hr", (DWORD) initialized);
        probe_end();
        if (across) {
            d100_across_drag();
        } else {
            d100_drags();
        }
        d100_ole_uninitialize();
    }
    d100_phase_end();
    probe_env("end");
    probe_finish();
}
