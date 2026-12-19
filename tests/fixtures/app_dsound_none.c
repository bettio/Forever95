/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * dsound.none and dsound.card: our DSOUND.DLL's exports (ADR-484), which
 * answer as DirectX 3's do on a machine with no wave device. With a card the
 * answers are the same; the two tests tell the machines apart by the lines
 * DLL_STUB: writes.
 */

#include "app_checks.h"
#include "dsound.h"

__declspec(dllimport) HRESULT WINAPI DirectSoundCreate(GUID *lpGuid, IDirectSound **ppDS,
                                                       IUnknown *pUnkOuter);
__declspec(dllimport) HRESULT WINAPI DirectSoundEnumerateA(LPDSENUMCALLBACKA lpDSEnumCallback,
                                                           void *lpContext);
__declspec(dllimport) HRESULT WINAPI DirectSoundEnumerateW(LPDSENUMCALLBACKW lpDSEnumCallback,
                                                           void *lpContext);
__declspec(dllimport) HRESULT WINAPI DllCanUnloadNow(void);
__declspec(dllimport) HRESULT WINAPI DllGetClassObject(const GUID *rclsid, const GUID *riid,
                                                       void **ppv);

#define GARBAGE ((void *) 0x5A5A5A5AUL)
#define IMAGE_BASE 0x7FD80000UL
#define IMAGE_SLOT 0x00040000UL

static const GUID made_up = {0x51060000UL, 0x0106, 0x0106, {1, 2, 3, 4, 5, 6, 7, 8}};
static const GUID iid_unknown = {0x00000000UL, 0x0000, 0x0000,
                                 {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

static unsigned long before_call;
static int stack_balanced = 1;
static int called_back;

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

static BOOL WINAPI each_device(GUID *guid, char *description, char *module, void *context)
{
    (void) guid;
    (void) description;
    (void) module;
    (void) context;
    called_back++;
    return TRUE;
}

static BOOL WINAPI each_device_wide(GUID *guid, unsigned short *description,
                                    unsigned short *module, void *context)
{
    (void) guid;
    (void) description;
    (void) module;
    (void) context;
    called_back++;
    return TRUE;
}

/* No device: NULL written out, whatever the GUID, every time. */
static int no_driver(void)
{
    IDirectSound *made = (IDirectSound *) GARBAGE;
    IDirectSound *with_guid = (IDirectSound *) GARBAGE;
    IDirectSound *again = (IDirectSound *) GARBAGE;
    HRESULT first;
    HRESULT guided;
    HRESULT second;

    BALANCED(first = DirectSoundCreate(NULL, &made, NULL));
    BALANCED(guided = DirectSoundCreate((GUID *) &made_up, &with_guid, NULL));
    BALANCED(second = DirectSoundCreate(NULL, &again, NULL));
    return first == DSERR_NODRIVER && made == NULL && guided == DSERR_NODRIVER &&
           with_guid == NULL && second == DSERR_NODRIVER && again == NULL;
}

/* No out-pointer comes first; an outer unknown is refused once NULL is written. */
static int create_refused(void)
{
    IDirectSound *made = (IDirectSound *) GARBAGE;
    HRESULT nowhere;
    HRESULT outer;

    BALANCED(nowhere = DirectSoundCreate(NULL, NULL, NULL));
    BALANCED(outer = DirectSoundCreate(NULL, &made, (IUnknown *) GARBAGE));
    return nowhere == DSERR_INVALIDPARAM && outer == DSERR_NOAGGREGATION && made == NULL;
}

static int enumerated(void)
{
    HRESULT listed;
    HRESULT refused;

    called_back = 0;
    BALANCED(listed = DirectSoundEnumerateA(each_device, GARBAGE));
    BALANCED(refused = DirectSoundEnumerateA(NULL, GARBAGE));
    return listed == DS_OK && refused == DSERR_INVALIDPARAM && called_back == 0;
}

static int enumerated_wide(void)
{
    HRESULT listed;
    HRESULT refused;

    called_back = 0;
    BALANCED(listed = DirectSoundEnumerateW(each_device_wide, GARBAGE));
    BALANCED(refused = DirectSoundEnumerateW(NULL, GARBAGE));
    return listed == E_NOTIMPL && refused == DSERR_INVALIDPARAM && called_back == 0;
}

static int class_object(void)
{
    void *made = GARBAGE;
    HRESULT answer;

    BALANCED(answer = DllGetClassObject(&made_up, &iid_unknown, &made));
    return answer == CLASS_E_CLASSNOTAVAILABLE && made == GARBAGE;
}

/* DSOUND.DLL where it asked to be, and small enough to stay in its slot. */
static int image_in_its_slot(void)
{
    const BYTE *image = (const BYTE *) GetModuleHandleA("DSOUND.DLL");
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
    HRESULT unloads;

    if (no_driver()) {
        checks |= APP_DSOUND_CREATE;
    }
    if (create_refused()) {
        checks |= APP_DSOUND_CREATE_REFUSED;
    }
    if (enumerated()) {
        checks |= APP_DSOUND_ENUMERATE;
    }
    if (enumerated_wide()) {
        checks |= APP_DSOUND_ENUMERATE_WIDE;
    }
    BALANCED(unloads = DllCanUnloadNow());
    if (unloads == S_FALSE) {
        checks |= APP_DSOUND_UNLOAD;
    }
    if (class_object()) {
        checks |= APP_DSOUND_CLASS_OBJECT;
    }
    if (image_in_its_slot()) {
        checks |= APP_DSOUND_IMAGE;
    }
    if (stack_balanced) {
        checks |= APP_DSOUND_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
