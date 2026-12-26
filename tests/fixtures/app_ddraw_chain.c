/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.chain: a flip chain in our DDRAW.DLL (ADR-485): what CreateSurface
 * refuses of one, the buffers' caps, descriptions and memory,
 * GetAttachedSurface along the chain, the counts, and the chain ending with
 * its front or its DirectDraw object.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);

#define GARBAGE ((void *) 0x5A5A5A5AUL)
#define WIDTH 640
#define HEIGHT 480
#define PITCH (WIDTH * 4)
#define SCREEN_BYTES (PITCH * HEIGHT)
#define EXCLUSIVE (DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN)
#define CHAIN (DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX)
#define THE_GAMES (CHAIN | DDSCAPS_3DDEVICE)
#define FRONT_CAPS (THE_GAMES | DDSCAPS_FRONTBUFFER | DDSCAPS_VISIBLE | DDSCAPS_VIDEOMEMORY)
#define BACK_CAPS (DDSCAPS_FLIP | DDSCAPS_COMPLEX | DDSCAPS_3DDEVICE | DDSCAPS_VIDEOMEMORY)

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

static void zero(void *at, unsigned long count)
{
    unsigned char *byte = (unsigned char *) at;

    while (count-- > 0) {
        *byte++ = 0;
    }
}

static HWND window_of_its_own(void)
{
    return CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 16, 16, NULL, NULL, NULL, NULL);
}

static IDirectDraw *exclusive_object(HWND window)
{
    IDirectDraw *dd = NULL;
    HRESULT answer = DDERR_GENERIC;

    DirectDrawCreate(NULL, &dd, NULL);
    if (dd != NULL) {
        BALANCED(answer = dd->lpVtbl->SetCooperativeLevel(dd, window, EXCLUSIVE));
    }
    if (answer != DD_OK && dd != NULL) {
        BALANCED(dd->lpVtbl->Release(dd));
        dd = NULL;
    }
    return dd;
}

static DWORD video_free(IDirectDraw *dd)
{
    DDCAPS caps;
    HRESULT answer;

    zero(&caps, sizeof(caps));
    caps.dwSize = 0x13C;
    BALANCED(answer = dd->lpVtbl->GetCaps(dd, &caps, NULL));
    return answer == DD_OK ? caps.dwVidMemFree : 0xFFFFFFFFUL;
}

/* A chain's description: @p backs back buffers, or no count when @p flags leaves it out. */
static void describe(DDSURFACEDESC *desc, DWORD flags, DWORD caps, DWORD backs)
{
    zero(desc, sizeof(*desc));
    desc->dwSize = sizeof(*desc);
    desc->dwFlags = flags;
    desc->ddsCaps.dwCaps = caps;
    desc->dwBackBufferCount = backs;
}

static HRESULT make(IDirectDraw *dd, DDSURFACEDESC *desc, IDirectDrawSurface **out)
{
    HRESULT answer;

    *out = (IDirectDrawSurface *) GARBAGE;
    BALANCED(answer = dd->lpVtbl->CreateSurface(dd, desc, out, NULL));
    return answer;
}

static HRESULT make_chain(IDirectDraw *dd, DWORD backs, IDirectDrawSurface **front)
{
    DDSURFACEDESC desc;

    describe(&desc, DDSD_CAPS | DDSD_BACKBUFFERCOUNT, THE_GAMES, backs);
    return make(dd, &desc, front);
}

/* A refusal, and the out-pointer NULL after it, as CreateSurface leaves it once it has read it. */
static int refused(IDirectDraw *dd, DWORD flags, DWORD caps, DWORD backs, HRESULT expected)
{
    IDirectDrawSurface *surface;
    DDSURFACEDESC desc;

    describe(&desc, flags, caps, backs);
    desc.dwWidth = WIDTH;
    desc.dwHeight = HEIGHT;
    return make(dd, &desc, &surface) == expected && surface == NULL;
}

static ULONG add_ref(IDirectDrawSurface *surface)
{
    ULONG count;

    BALANCED(count = surface->lpVtbl->AddRef(surface));
    return count;
}

static ULONG release(IDirectDrawSurface *surface)
{
    ULONG count;

    BALANCED(count = surface->lpVtbl->Release(surface));
    return count;
}

static HRESULT attached(IDirectDrawSurface *surface, DWORD caps, IDirectDrawSurface **out)
{
    DDSCAPS wanted;
    HRESULT answer;

    wanted.dwCaps = caps;
    *out = (IDirectDrawSurface *) GARBAGE;
    BALANCED(answer = surface->lpVtbl->GetAttachedSurface(surface, &wanted, out));
    return answer;
}

/* GetAttachedSurface finds @p expected, which it holds once more. */
static int attached_is(IDirectDrawSurface *surface, DWORD caps, IDirectDrawSurface *expected)
{
    IDirectDrawSurface *found;
    int fine = attached(surface, caps, &found) == DD_OK && found == expected;

    if (fine) {
        release(found);
    }
    return fine;
}

/* Asked through IDirectDrawSurface2, the back buffer comes as one too. */
static int attached_later(IDirectDrawSurface *front, IDirectDrawSurface *back)
{
    static const GUID iid_surface2 = DDRAW_IID_IDIRECTDRAWSURFACE2;
    void *front2 = NULL;
    void *back2 = NULL;
    HRESULT answers[2];
    int fine;

    BALANCED(answers[0] = front->lpVtbl->QueryInterface(front, &iid_surface2, &front2));
    BALANCED(answers[1] = back->lpVtbl->QueryInterface(back, &iid_surface2, &back2));
    fine = answers[0] == DD_OK && answers[1] == DD_OK && back2 != back &&
           attached_is((IDirectDrawSurface *) front2, DDSCAPS_BACKBUFFER,
                       (IDirectDrawSurface *) back2);
    if (answers[0] == DD_OK) {
        release((IDirectDrawSurface *) front2);
    }
    if (answers[1] == DD_OK) {
        release((IDirectDrawSurface *) back2);
    }
    return fine;
}

static int not_attached(IDirectDrawSurface *surface, DWORD caps)
{
    IDirectDrawSurface *found;

    return attached(surface, caps, &found) == DDERR_NOTFOUND && found == NULL;
}

static DWORD caps_of(IDirectDrawSurface *surface)
{
    DDSCAPS caps;
    HRESULT answer;

    caps.dwCaps = 0;
    BALANCED(answer = surface->lpVtbl->GetCaps(surface, &caps));
    return answer == DD_OK ? caps.dwCaps : 0;
}

static int described(IDirectDrawSurface *surface, DDSURFACEDESC *desc)
{
    HRESULT answer;

    zero(desc, sizeof(*desc));
    desc->dwSize = sizeof(*desc);
    BALANCED(answer = surface->lpVtbl->GetSurfaceDesc(surface, desc));
    return answer == DD_OK;
}

static int refusals(HWND window)
{
    IDirectDraw *normal = NULL;
    IDirectDraw *dd = exclusive_object(window);
    IDirectDrawSurface *plain = NULL;
    IDirectDrawSurface *front = NULL;
    DDSURFACEDESC desc;
    HRESULT level = DDERR_GENERIC;
    DWORD free;
    int fine;

    DirectDrawCreate(NULL, &normal, NULL);
    if (normal != NULL) {
        BALANCED(level = normal->lpVtbl->SetCooperativeLevel(normal, NULL, DDSCL_NORMAL));
    }
    fine = level == DD_OK &&
           refused(normal, DDSD_CAPS | DDSD_BACKBUFFERCOUNT, THE_GAMES, 1, DDERR_NOEXCLUSIVEMODE);
    if (normal != NULL) {
        BALANCED(normal->lpVtbl->Release(normal));
    }
    free = dd != NULL ? video_free(dd) : 0;
    fine = fine && dd != NULL &&
           refused(dd, DDSD_CAPS, THE_GAMES, 1, DDERR_INVALIDCAPS) &&
           refused(dd, DDSD_CAPS | DDSD_BACKBUFFERCOUNT, THE_GAMES, 0, DDERR_INVALIDCAPS) &&
           refused(dd, DDSD_CAPS | DDSD_BACKBUFFERCOUNT, DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP, 1,
                   DDERR_INVALIDCAPS) &&
           refused(dd, DDSD_CAPS | DDSD_BACKBUFFERCOUNT, THE_GAMES | DDSCAPS_SYSTEMMEMORY, 1,
                   DDERR_INVALIDCAPS) &&
           refused(dd, DDSD_CAPS | DDSD_BACKBUFFERCOUNT | DDSD_WIDTH | DDSD_HEIGHT, THE_GAMES, 1,
                   DDERR_INVALIDPARAMS) &&
           refused(dd, DDSD_CAPS | DDSD_BACKBUFFERCOUNT, THE_GAMES, 3, DDERR_OUTOFVIDEOMEMORY) &&
           refused(dd, DDSD_CAPS | DDSD_BACKBUFFERCOUNT, THE_GAMES, 0x80000001UL,
                   DDERR_OUTOFVIDEOMEMORY) &&
           video_free(dd) == free;

    /* A surface in video memory leaves room for one back buffer, not two. */
    describe(&desc, DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT,
             DDSCAPS_OFFSCREENPLAIN | DDSCAPS_VIDEOMEMORY, 0);
    desc.dwWidth = WIDTH;
    desc.dwHeight = HEIGHT;
    fine = fine && make(dd, &desc, &plain) == DD_OK &&
           refused(dd, DDSD_CAPS | DDSD_BACKBUFFERCOUNT, THE_GAMES, 2, DDERR_OUTOFVIDEOMEMORY) &&
           make_chain(dd, 1, &front) == DD_OK && release(front) == 0 && release(plain) == 0 &&
           video_free(dd) == free;
    if (dd != NULL) {
        BALANCED(dd->lpVtbl->Release(dd));
    }
    return fine;
}

/* A game's chain: the front's description, and no second primary beside it. */
static int made(IDirectDraw *dd, IDirectDrawSurface *front, DWORD free_before)
{
    IDirectDrawSurface *second;
    DDSURFACEDESC desc;
    DDSURFACEDESC mode;
    HRESULT answer;
    int fine;

    zero(&mode, sizeof(mode));
    mode.dwSize = sizeof(mode);
    BALANCED(answer = dd->lpVtbl->GetDisplayMode(dd, &mode));
    fine = answer == DD_OK && described(front, &desc) &&
           desc.dwFlags == (DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PITCH | DDSD_PIXELFORMAT |
                            DDSD_BACKBUFFERCOUNT) &&
           desc.dwBackBufferCount == 1 && desc.dwWidth == mode.dwWidth &&
           desc.dwHeight == mode.dwHeight && desc.lPitch == PITCH &&
           desc.ddpfPixelFormat.dwFlags == mode.ddpfPixelFormat.dwFlags &&
           desc.ddpfPixelFormat.dwRGBBitCount == mode.ddpfPixelFormat.dwRGBBitCount &&
           desc.ddpfPixelFormat.dwRBitMask == mode.ddpfPixelFormat.dwRBitMask &&
           desc.ddsCaps.dwCaps == FRONT_CAPS && caps_of(front) == FRONT_CAPS &&
           video_free(dd) == free_before - SCREEN_BYTES;
    describe(&desc, DDSD_CAPS, DDSCAPS_PRIMARYSURFACE, 0);
    fine = fine && make(dd, &desc, &second) == DDERR_PRIMARYSURFACEALREADYEXISTS &&
           second == NULL &&
           make_chain(dd, 1, &second) == DDERR_PRIMARYSURFACEALREADYEXISTS && second == NULL &&
           video_free(dd) == free_before - SCREEN_BYTES;
    return fine;
}

/* Along a chain of one back buffer, both ways round, and nothing found where nothing is. */
static int attachments(IDirectDraw *dd, IDirectDrawSurface *front, IDirectDrawSurface *back)
{
    IDirectDrawSurface *plain;
    IDirectDrawSurface *found = (IDirectDrawSurface *) GARBAGE;
    DDSURFACEDESC desc;
    HRESULT answer;
    int fine;

    fine = caps_of(back) == (BACK_CAPS | DDSCAPS_BACKBUFFER) && described(back, &desc) &&
           (desc.dwFlags & DDSD_BACKBUFFERCOUNT) == 0 && desc.dwBackBufferCount == 0 &&
           desc.dwWidth == WIDTH && desc.lPitch == PITCH &&
           attached_is(front, DDSCAPS_FLIP, back) && attached_is(front, 0, back) &&
           attached_is(back, DDSCAPS_FLIP, front) && attached_is(back, DDSCAPS_FRONTBUFFER, front) &&
           attached_is(back, DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP, front) &&
           not_attached(back, DDSCAPS_BACKBUFFER) && not_attached(front, DDSCAPS_FRONTBUFFER) &&
           not_attached(front, DDSCAPS_BACKBUFFER | DDSCAPS_FRONTBUFFER) &&
           attached_later(front, back);
    describe(&desc, DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT, DDSCAPS_OFFSCREENPLAIN, 0);
    desc.dwWidth = 16;
    desc.dwHeight = 16;
    fine = fine && make(dd, &desc, &plain) == DD_OK && not_attached(plain, 0);
    if (fine) {
        release(plain);
    }
    BALANCED(answer = front->lpVtbl->GetAttachedSurface(front, NULL, &found));
    fine = fine && answer == DDERR_INVALIDPARAMS && found == (IDirectDrawSurface *) GARBAGE;
    BALANCED(answer = front->lpVtbl->GetAttachedSurface(front, (DDSCAPS *) &desc, NULL));
    fine = fine && answer == DDERR_INVALIDPARAMS;
    BALANCED(answer = front->lpVtbl->GetAttachedSurface(NULL, (DDSCAPS *) &desc, &found));
    fine = fine && answer == DDERR_INVALIDOBJECT;
    return fine;
}

/* Two back buffers: the second is no back buffer, and it is attached to the front. */
static int two(IDirectDraw *dd, DWORD free_before)
{
    IDirectDrawSurface *front = NULL;
    IDirectDrawSurface *first = NULL;
    IDirectDrawSurface *second = NULL;
    DDSURFACEDESC desc;
    int fine;

    fine = make_chain(dd, 2, &front) == DD_OK && described(front, &desc) &&
           desc.dwBackBufferCount == 2 && video_free(dd) == free_before - 2 * SCREEN_BYTES &&
           attached(front, DDSCAPS_BACKBUFFER, &first) == DD_OK &&
           attached(first, DDSCAPS_FLIP, &second) == DD_OK && second != front &&
           second != first && caps_of(first) == (BACK_CAPS | DDSCAPS_BACKBUFFER) &&
           caps_of(second) == BACK_CAPS && attached_is(second, DDSCAPS_FLIP, front) &&
           attached_is(second, DDSCAPS_FRONTBUFFER, front) &&
           not_attached(first, DDSCAPS_BACKBUFFER) && not_attached(second, DDSCAPS_BACKBUFFER) &&
           not_attached(first, DDSCAPS_FRONTBUFFER);
    if (fine) {
        fine = release(first) == 1 && release(second) == 1 && release(front) == 0 &&
               video_free(dd) == free_before;
    }
    return fine;
}

static BYTE *locked(IDirectDrawSurface *surface, LONG *pitch)
{
    DDSURFACEDESC desc;
    HRESULT answer;

    zero(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    BALANCED(answer = surface->lpVtbl->Lock(surface, NULL, &desc, DDLOCK_WAIT, NULL));
    *pitch = desc.lPitch;
    return answer == DD_OK ? (BYTE *) desc.lpSurface : NULL;
}

static void unlocked(IDirectDrawSurface *surface)
{
    BALANCED(surface->lpVtbl->Unlock(surface, NULL));
}

static int first_word(IDirectDrawSurface *surface, DWORD *word)
{
    LONG pitch;
    BYTE *pixels = locked(surface, &pitch);

    if (pixels == NULL) {
        return 0;
    }
    *word = *(DWORD *) pixels;
    unlocked(surface);
    return 1;
}

/* Each buffer its own memory, zeroed, blitted to as any surface. */
static int memory(IDirectDraw *dd, IDirectDrawSurface *front, IDirectDrawSurface *back)
{
    IDirectDrawSurface *plain = NULL;
    DDSURFACEDESC desc;
    DDBLTFX fx;
    LONG front_pitch = 0;
    LONG back_pitch = 0;
    BYTE *front_pixels = locked(front, &front_pitch);
    BYTE *back_pixels;
    DWORD word = 1;
    HRESULT answer;
    int fine = front_pixels != NULL && front_pitch == PITCH &&
               *(DWORD *) (front_pixels + PITCH * (HEIGHT - 1) + 4 * (WIDTH - 1)) == 0;

    if (front_pixels != NULL) {
        *(DWORD *) front_pixels = 0x00F0F0F0UL;
        unlocked(front);
    }
    back_pixels = locked(back, &back_pitch);
    fine = fine && back_pixels != NULL && back_pixels != front_pixels && back_pitch == PITCH &&
           *(DWORD *) back_pixels == 0;
    if (back_pixels != NULL) {
        unlocked(back);
    }
    zero(&fx, sizeof(fx));
    fx.dwSize = sizeof(fx);
    fx.dwFillColor = 0x00B1B1B1UL;
    BALANCED(answer = back->lpVtbl->Blt(back, NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx));
    fine = fine && answer == DD_OK && first_word(back, &word) && word == 0x00B1B1B1UL &&
           first_word(front, &word) && word == 0x00F0F0F0UL;
    describe(&desc, DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT, DDSCAPS_OFFSCREENPLAIN, 0);
    desc.dwWidth = WIDTH;
    desc.dwHeight = HEIGHT;
    fine = fine && make(dd, &desc, &plain) == DD_OK;
    fx.dwFillColor = 0x00C3C3C3UL;
    if (fine) {
        BALANCED(plain->lpVtbl->Blt(plain, NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx));
        BALANCED(answer = back->lpVtbl->Blt(back, NULL, plain, NULL, DDBLT_WAIT, NULL));
        fine = answer == DD_OK && first_word(back, &word) && word == 0x00C3C3C3UL &&
               first_word(front, &word) && word == 0x00F0F0F0UL;
        release(plain);
    }
    return fine;
}

/*
 * The back buffer is held by its attachment besides the program's holds,
 * and stays with its chain when the program lets go of it entirely.
 */
static int counts(IDirectDrawSurface *front, IDirectDrawSurface *back)
{
    IDirectDrawSurface *again = NULL;
    DWORD word = 0;
    int fine;

    fine = add_ref(back) == 3 && release(back) == 2 && add_ref(front) == 2 && release(front) == 1 &&
           release(back) == 1 && release(back) == 0;
    fine = fine && attached(front, DDSCAPS_BACKBUFFER, &again) == DD_OK && again == back &&
           first_word(back, &word) && word == 0x00C3C3C3UL && release(again) == 0;
    return fine;
}

/* A chain ends with its front, or with its DirectDraw object, whatever its buffers' counts. */
static int ends(HWND window, IDirectDraw *dd, IDirectDrawSurface *front, DWORD free_before)
{
    IDirectDrawSurface *back = NULL;
    IDirectDraw *later;
    DWORD free_later = 0;
    int fine;

    fine = release(front) == 0 && video_free(dd) == free_before;
    front = NULL;
    fine = fine && make_chain(dd, 2, &front) == DD_OK &&
           attached(front, DDSCAPS_BACKBUFFER, &back) == DD_OK &&
           video_free(dd) == free_before - 2 * SCREEN_BYTES;
    BALANCED(dd->lpVtbl->Release(dd));
    later = exclusive_object(window);
    if (later != NULL) {
        free_later = video_free(later);
        fine = fine && make_chain(later, 1, &front) == DD_OK && release(front) == 0;
        BALANCED(later->lpVtbl->Release(later));
    }
    return fine && later != NULL && free_later == free_before;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    HWND window = window_of_its_own();
    IDirectDraw *dd;
    IDirectDrawSurface *front = NULL;
    IDirectDrawSurface *back = NULL;
    DWORD free_before = 0;
    int ready;

    if (window != NULL && refusals(window)) {
        checks |= APP_DDRAW_CHAIN_REFUSED;
    }
    dd = window != NULL ? exclusive_object(window) : NULL;
    if (dd != NULL) {
        free_before = video_free(dd);
    }
    ready = dd != NULL && make_chain(dd, 1, &front) == DD_OK;
    if (ready && made(dd, front, free_before)) {
        checks |= APP_DDRAW_CHAIN_MADE;
    }
    ready = ready && attached(front, DDSCAPS_BACKBUFFER, &back) == DD_OK && back != NULL;
    if (ready && attachments(dd, front, back)) {
        checks |= APP_DDRAW_CHAIN_ATTACHED;
    }
    if (ready && memory(dd, front, back)) {
        checks |= APP_DDRAW_CHAIN_MEMORY;
    }
    if (ready && counts(front, back)) {
        checks |= APP_DDRAW_CHAIN_COUNTS;
    }
    if (ready) {
        release(front);
        front = NULL;
    }
    if (dd != NULL && two(dd, free_before)) {
        checks |= APP_DDRAW_CHAIN_TWO;
    }
    ready = dd != NULL && make_chain(dd, 1, &front) == DD_OK;
    if (ready && ends(window, dd, front, free_before)) {
        checks |= APP_DDRAW_CHAIN_ENDS;
    }
    if (!ready && dd != NULL) {
        BALANCED(dd->lpVtbl->Release(dd));
    }
    if (window != NULL) {
        DestroyWindow(window);
    }
    if (stack_balanced) {
        checks |= APP_DDRAW_CHAIN_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
