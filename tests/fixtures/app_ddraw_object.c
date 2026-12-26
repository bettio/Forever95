/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.object: our DDRAW.DLL's exports and its DirectDraw object (ADR-480,
 * ADR-481). The exports answer as DirectX 3's DDRAW.DLL does; each interface
 * of an object is counted apart, and the object lives while one is held.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                       IUnknown *pUnkOuter);
__declspec(dllimport) HRESULT WINAPI DirectDrawEnumerateA(LPDDENUMCALLBACKA lpCallback,
                                                           void *lpContext);
__declspec(dllimport) HRESULT WINAPI DirectDrawEnumerateW(void *lpCallback, void *lpContext);
__declspec(dllimport) HRESULT WINAPI DllCanUnloadNow(void);

#define GARBAGE ((void *) 0x5A5A5A5AUL)
#define IMAGE_BASE 0x7FD40000UL
#define IMAGE_SLOT 0x00040000UL

static const GUID iid_unknown = DDRAW_IID_IUNKNOWN;
static const GUID iid_first = DDRAW_IID_IDIRECTDRAW;
static const GUID iid_second = DDRAW_IID_IDIRECTDRAW2;
static const GUID iid_surface = DDRAW_IID_IDIRECTDRAWSURFACE;
static const GUID iid_direct3d = DDRAW_IID_IDIRECT3D;
static const GUID made_up = {0x51060000UL, 0x0106, 0x0106, {1, 2, 3, 4, 5, 6, 7, 8}};

static unsigned long before_call;
static int stack_balanced = 1;

static unsigned long stack_pointer(void)
{
    unsigned long value;

    __asm__ __volatile__("movl %%esp, %0" : "=r"(value));
    return value;
}

/* The stack is where it was after a call: every stdcall popped what it took. */
#define BALANCED(expression)                                                                       \
    (before_call = stack_pointer(), (expression),                                                  \
     stack_balanced = stack_balanced && before_call == stack_pointer())

static int text_is(const char *text, const char *expected)
{
    while (*expected != '\0') {
        if (*text++ != *expected++) {
            return 0;
        }
    }
    return *text == '\0';
}

typedef struct EnumerationSeen
{
    int calls;
    int primary;
    int context;
} EnumerationSeen;

static BOOL WINAPI seen_driver(GUID *guid, char *description, char *name, void *context)
{
    EnumerationSeen *seen = (EnumerationSeen *) context;

    seen->calls++;
    seen->primary = guid == NULL && text_is(description, "Primary Display Driver") &&
                    text_is(name, "display");
    seen->context = seen->calls;
    return DDENUMRET_OK;
}

static BOOL WINAPI stop_at_first(GUID *guid, char *description, char *name, void *context)
{
    (void) guid;
    (void) description;
    (void) name;
    ((EnumerationSeen *) context)->calls++;
    return DDENUMRET_CANCEL;
}

/* One call, the primary display's, its context passed on; no wide enumeration. */
static int enumerate(void)
{
    EnumerationSeen seen = {0, 0, 0};
    EnumerationSeen stopped = {0, 0, 0};
    HRESULT all;
    HRESULT cancelled;
    HRESULT none;
    HRESULT wide;

    BALANCED(all = DirectDrawEnumerateA(seen_driver, &seen));
    BALANCED(cancelled = DirectDrawEnumerateA(stop_at_first, &stopped));
    BALANCED(none = DirectDrawEnumerateA(NULL, &seen));
    BALANCED(wide = DirectDrawEnumerateW(GARBAGE, &seen));
    return all == DD_OK && seen.calls == 1 && seen.primary && seen.context == 1 &&
           cancelled == DD_OK && stopped.calls == 1 && none == DDERR_INVALIDPARAMS &&
           wide == DDERR_UNSUPPORTED;
}

/* What is refused, and the two values that stand in place of a GUID. */
static int create(void)
{
    static const GUID unknown_driver = {0x12345678UL, 0x1234, 0x1234, {1, 1, 1, 1, 1, 1, 1, 1}};
    IDirectDraw *outer = (IDirectDraw *) GARBAGE;
    IDirectDraw *bogus = (IDirectDraw *) GARBAGE;
    IDirectDraw *hardware = NULL;
    IDirectDraw *emulation = NULL;
    HRESULT aggregated;
    HRESULT nowhere;
    HRESULT unknown;
    HRESULT by_hardware;
    HRESULT by_emulation;
    int released;

    BALANCED(aggregated = DirectDrawCreate(NULL, &outer, (IUnknown *) GARBAGE));
    BALANCED(nowhere = DirectDrawCreate(NULL, NULL, NULL));
    BALANCED(unknown = DirectDrawCreate((GUID *) &unknown_driver, &bogus, NULL));
    BALANCED(by_hardware = DirectDrawCreate((GUID *) DDCREATE_HARDWAREONLY, &hardware, NULL));
    BALANCED(by_emulation = DirectDrawCreate((GUID *) DDCREATE_EMULATIONONLY, &emulation, NULL));
    released = hardware != NULL && emulation != NULL && hardware != emulation &&
               hardware->lpVtbl->Release(hardware) == 0 &&
               emulation->lpVtbl->Release(emulation) == 0;
    return aggregated == CLASS_E_NOAGGREGATION && outer == NULL && nowhere == DDERR_INVALIDPARAMS &&
           unknown == DDERR_INVALIDDIRECTDRAWGUID && bogus == NULL && by_hardware == DD_OK &&
           by_emulation == DD_OK && released;
}

/* IUnknown is IDirectDraw; IDirectDraw2 is another interface, the same one each time. */
static int interfaces(IDirectDraw *first)
{
    void *unknown = NULL;
    void *itself = NULL;
    void *second = NULL;
    void *again = NULL;
    void *nothing = GARBAGE;
    void *surface = GARBAGE;
    HRESULT answers[6];
    HRESULT no_out;
    IDirectDraw2 *held;
    int counted;

    BALANCED(answers[0] = first->lpVtbl->QueryInterface(first, &iid_unknown, &unknown));
    BALANCED(answers[1] = first->lpVtbl->QueryInterface(first, &iid_first, &itself));
    BALANCED(answers[2] = first->lpVtbl->QueryInterface(first, &iid_second, &second));
    BALANCED(answers[3] = first->lpVtbl->QueryInterface(first, &iid_second, &again));
    BALANCED(answers[4] = first->lpVtbl->QueryInterface(first, &made_up, &nothing));
    BALANCED(answers[5] = first->lpVtbl->QueryInterface(first, &iid_surface, &surface));
    BALANCED(no_out = first->lpVtbl->QueryInterface(first, &iid_second, NULL));

    held = (IDirectDraw2 *) second;
    /* Two holds of the second interface, two of the first besides the creator's. */
    counted = held != NULL && held->lpVtbl->Release(held) == 1 &&
              held->lpVtbl->Release(held) == 0 && first->lpVtbl->Release(first) == 2 &&
              first->lpVtbl->Release(first) == 1;
    return answers[0] == DD_OK && answers[1] == DD_OK && answers[2] == DD_OK &&
           answers[3] == DD_OK && answers[4] == E_NOINTERFACE && answers[5] == E_NOINTERFACE &&
           no_out == DDERR_INVALIDPARAMS && unknown == first && itself == first &&
           second != NULL && second != first && again == second && nothing == NULL &&
           surface == NULL && counted;
}

/*
 * The Direct3D part: another table, whose holds are the first interface's
 * (Q106DDRW qi), which gives the object's others too, and has no device.
 */
static int direct3d(IDirectDraw *first)
{
    IDirect3D *part = NULL;
    IDirect3D *again = NULL;
    IDirectDraw2 *second = NULL;
    HRESULT answers[7];
    ULONG holds[3];

    BALANCED(answers[0] = first->lpVtbl->QueryInterface(first, &iid_direct3d, (void **) &part));
    if (answers[0] != DD_OK || part == NULL || (void *) part == (void *) first) {
        return 0;
    }
    BALANCED(holds[0] = part->lpVtbl->AddRef(part));
    BALANCED(holds[1] = part->lpVtbl->Release(part));
    BALANCED(answers[1] = part->lpVtbl->QueryInterface(part, &iid_second, (void **) &second));
    BALANCED(answers[2] = part->lpVtbl->QueryInterface(part, &iid_direct3d, (void **) &again));
    BALANCED(answers[3] = part->lpVtbl->Initialize(part, &iid_direct3d));
    BALANCED(answers[4] = part->lpVtbl->EnumDevices(part, GARBAGE, NULL));
    BALANCED(answers[5] = part->lpVtbl->FindDevice(part, GARBAGE, GARBAGE));
    BALANCED(answers[6] = part->lpVtbl->EnumDevices(part, NULL, NULL));
    if (second == NULL || again != part || second->lpVtbl->Release(second) != 0 ||
        again->lpVtbl->Release(again) != 2) {
        return 0;
    }
    BALANCED(holds[2] = part->lpVtbl->Release(part));
    return holds[0] == 3 && holds[1] == 2 && holds[2] == 1 && answers[1] == DD_OK &&
           answers[2] == DD_OK && answers[3] == DDERR_ALREADYINITIALIZED && answers[4] == DD_OK &&
           answers[5] == DDERR_NOTFOUND && answers[6] == DDERR_INVALIDPARAMS;
}

/*
 * Each interface counts its own holds; the object outlives its first
 * interface while the second is held, and goes with the last.
 */
static int counts(IDirectDraw *first, int *unloads)
{
    IDirectDraw2 *second = NULL;
    ULONG steps[5];
    HRESULT kept;
    HRESULT while_alive;
    HRESULT after;

    first->lpVtbl->QueryInterface(first, &iid_second, (void **) &second);
    if (second == NULL) {
        return 0;
    }
    BALANCED(steps[0] = first->lpVtbl->AddRef(first));
    BALANCED(steps[1] = second->lpVtbl->AddRef(second));
    BALANCED(steps[2] = first->lpVtbl->Release(first));
    BALANCED(steps[3] = first->lpVtbl->Release(first));
    BALANCED(kept = second->lpVtbl->Initialize(second, NULL));
    BALANCED(while_alive = DllCanUnloadNow());
    BALANCED(steps[4] = second->lpVtbl->Release(second));
    second->lpVtbl->Release(second);
    BALANCED(after = DllCanUnloadNow());
    *unloads = while_alive == S_FALSE && after == S_OK;
    return steps[0] == 2 && steps[1] == 2 && steps[2] == 1 && steps[3] == 0 && steps[4] == 1 &&
           kept == DDERR_ALREADYINITIALIZED;
}

/* DDRAW.DLL where it asked to be, and small enough to stay in its slot. */
static int image_in_its_slot(void)
{
    const BYTE *image = (const BYTE *) GetModuleHandleA("DDRAW.DLL");
    DWORD header;
    DWORD size;

    if (image != (const BYTE *) IMAGE_BASE) {
        return 0;
    }
    header = *(const DWORD *) (image + 0x3C);
    size = *(const DWORD *) (image + header + 0x50);
    return size != 0 && size <= IMAGE_SLOT;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *first = NULL;
    IDirectDraw *again = NULL;
    HRESULT made;
    HRESULT initialized = 0;
    int unloads = 0;

    if (enumerate()) {
        checks |= APP_DDRAW_OBJECT_ENUMERATE;
    }
    if (create()) {
        checks |= APP_DDRAW_OBJECT_CREATE;
    }
    BALANCED(made = DirectDrawCreate(NULL, &first, NULL));
    if (made == DD_OK && first != NULL) {
        BALANCED(initialized = first->lpVtbl->Initialize(first, NULL));
        if (interfaces(first)) {
            checks |= APP_DDRAW_OBJECT_INTERFACES;
        }
        if (direct3d(first)) {
            checks |= APP_DDRAW_OBJECT_DIRECT3D;
        }
        if (first->lpVtbl->Release(first) == 0) {
            checks |= APP_DDRAW_OBJECT_RELEASED;
        }
    }
    if (initialized == DDERR_ALREADYINITIALIZED) {
        checks |= APP_DDRAW_OBJECT_INITIALIZED;
    }
    DirectDrawCreate(NULL, &again, NULL);
    if (again != NULL && counts(again, &unloads)) {
        checks |= APP_DDRAW_OBJECT_COUNTS;
    }
    if (unloads) {
        checks |= APP_DDRAW_OBJECT_UNLOAD;
    }
    if (image_in_its_slot()) {
        checks |= APP_DDRAW_OBJECT_IMAGE;
    }
    if (stack_balanced) {
        checks |= APP_DDRAW_OBJECT_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
