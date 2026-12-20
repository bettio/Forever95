/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * dsound.device: our DSOUND.DLL with the Sound Blaster's wave device
 * (ADR-494), answering as DirectX 6 did on the reference's card (Q106DSND):
 * the device listed and opened, the object's interfaces, caps and levels,
 * buffers by flags, sizes and formats, the primary, the controls, Lock's
 * pieces, the cursors and the status, a 3D buffer's other face, a duplicate,
 * and a buffer outliving its object. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "dsound.h"

__declspec(dllimport) HRESULT WINAPI DirectSoundCreate(GUID *lpGuid, IDirectSound **ppDS,
                                                       IUnknown *pUnkOuter);
__declspec(dllimport) HRESULT WINAPI DirectSoundEnumerateA(LPDSENUMCALLBACKA lpDSEnumCallback,
                                                           void *lpContext);
__declspec(dllimport) void WINAPI Sleep(DWORD dwMilliseconds);
__declspec(dllimport) void WINAPI ExitProcess(UINT uExitCode);

#define GARBAGE ((void *) 0x5A5A5A5AUL)
#define PATTERN 0xEEEE0000UL
#define WINDOW ((HWND) 0x1234)
#define CAPS_WORDS 24
#define SMALL 4096UL
#define STREAM 45056UL

static const GUID device_guid = {0x3D0B92C0UL,
                                 0xABFC,
                                 0x11CE,
                                 {0xA3, 0xB3, 0x00, 0xAA, 0x00, 0x4A, 0x9F, 0x0C}};
static const GUID made_up = {0x51060000UL, 0x0106, 0x0106, {1, 2, 3, 4, 5, 6, 7, 8}};
static const GUID iid_unknown = DSOUND_IID_IUNKNOWN;
static const GUID iid_directsound = DSOUND_IID_IDIRECTSOUND;
static const GUID iid_buffer = DSOUND_IID_IDIRECTSOUNDBUFFER;
static const GUID iid_3d_buffer = DSOUND_IID_IDIRECTSOUND3DBUFFER;
static const GUID iid_ks_property_set = DSOUND_IID_IKSPROPERTYSET;

static unsigned long before_call;
static int stack_balanced = 1;
static int listed;
static int listed_right = 1;
static int stop_after;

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

static int same_guid(const GUID *a, const GUID *b)
{
    const unsigned char *left = (const unsigned char *) a;
    const unsigned char *right = (const unsigned char *) b;

    for (unsigned int index = 0; index < sizeof(GUID); index++) {
        if (left[index] != right[index]) {
            return 0;
        }
    }
    return 1;
}

static BOOL WINAPI each_device(GUID *guid, char *description, char *module, void *context)
{
    static const char primary[] = "Primary Sound Driver";

    (void) context;
    if (listed == 0) {
        for (int index = 0; index < (int) sizeof(primary); index++) {
            listed_right = listed_right && description[index] == primary[index];
        }
        listed_right = listed_right && guid == NULL && module[0] == '\0';
    } else {
        listed_right = listed_right && guid != NULL && same_guid(guid, &device_guid) &&
                       description[0] != '\0';
    }
    listed++;
    return listed != stop_after;
}

static int enumerated(void)
{
    HRESULT all;
    HRESULT first;
    int counted;

    listed = 0;
    stop_after = 0;
    BALANCED(all = DirectSoundEnumerateA(each_device, NULL));
    counted = listed;
    listed = 0;
    stop_after = 1;
    BALANCED(first = DirectSoundEnumerateA(each_device, NULL));
    return all == DS_OK && counted == 2 && first == DS_OK && listed == 1 && listed_right;
}

static int opened(IDirectSound **kept)
{
    IDirectSound *listed_one = GARBAGE;
    IDirectSound *unknown = GARBAGE;
    IDirectSound *second = GARBAGE;
    HRESULT by_guid;
    HRESULT refused;
    HRESULT made;
    HRESULT again;
    ULONG count;
    int ok;

    BALANCED(made = DirectSoundCreate(NULL, kept, NULL));
    BALANCED(by_guid = DirectSoundCreate((GUID *) &device_guid, &listed_one, NULL));
    BALANCED(refused = DirectSoundCreate((GUID *) &made_up, &unknown, NULL));
    BALANCED(again = DirectSoundCreate(NULL, &second, NULL));
    ok = made == DS_OK && *kept != NULL && by_guid == DS_OK && listed_one != NULL &&
         refused == DSERR_NODRIVER && unknown == NULL && again == DS_OK && second != *kept;
    if (listed_one != NULL && listed_one != GARBAGE) {
        BALANCED(count = listed_one->lpVtbl->Release(listed_one));
        ok = ok && count == 0;
    }
    if (second != NULL && second != GARBAGE) {
        BALANCED(count = second->lpVtbl->Release(second));
        ok = ok && count == 0;
    }
    return ok;
}

static int queried(IDirectSound *ds)
{
    void *self = GARBAGE;
    void *unknown = GARBAGE;
    void *refused = GARBAGE;
    HRESULT as_ds;
    HRESULT as_unknown;
    HRESULT as_buffer;
    ULONG added;
    ULONG released;

    BALANCED(as_ds = ds->lpVtbl->QueryInterface(ds, &iid_directsound, &self));
    BALANCED(as_unknown = ds->lpVtbl->QueryInterface(ds, &iid_unknown, &unknown));
    BALANCED(as_buffer = ds->lpVtbl->QueryInterface(ds, &iid_buffer, &refused));
    BALANCED(added = ds->lpVtbl->AddRef(ds));
    BALANCED(released = ds->lpVtbl->Release(ds));
    ds->lpVtbl->Release(ds);
    ds->lpVtbl->Release(ds);
    return as_ds == DS_OK && self == ds && as_unknown == DS_OK && unknown == ds &&
           as_buffer == E_NOINTERFACE && refused == GARBAGE && added == 4 && released == 3;
}

static int caps_filled(IDirectSound *ds)
{
    unsigned long words[CAPS_WORDS + 1];
    DWORD speakers = 0;
    HRESULT answers[3];
    static const DWORD wrong_sizes[3] = {0, 0x5C, 0x64};
    HRESULT filled;
    HRESULT speaker;
    HRESULT initialize;
    HRESULT compact;
    int ok = 1;

    for (int size = 0; size < 3; size++) {
        for (int index = 0; index <= CAPS_WORDS; index++) {
            words[index] = PATTERN;
        }
        words[0] = wrong_sizes[size];
        BALANCED(answers[size] = ds->lpVtbl->GetCaps(ds, (DSCAPS *) words));
        ok = ok && answers[size] == DSERR_INVALIDPARAM && words[1] == PATTERN;
    }
    for (int index = 0; index <= CAPS_WORDS; index++) {
        words[index] = PATTERN;
    }
    words[0] = sizeof(DSCAPS);
    BALANCED(filled = ds->lpVtbl->GetCaps(ds, (DSCAPS *) words));
    ok = ok && filled == DS_OK && words[0] == 0x60 && words[1] == 0x4F && words[4] == 1 &&
         words[23] == 0x0004001EUL && words[CAPS_WORDS] == PATTERN;
    for (int index = 2; index < 23; index++) {
        ok = ok && (index == 4 || words[index] == 0);
    }
    BALANCED(speaker = ds->lpVtbl->GetSpeakerConfig(ds, &speakers));
    BALANCED(initialize = ds->lpVtbl->Initialize(ds, NULL));
    BALANCED(compact = ds->lpVtbl->Compact(ds));
    return ok && speaker == DS_OK && speakers == DSSPEAKER_STEREO &&
           initialize == DSERR_ALREADYINITIALIZED && compact == DSERR_PRIOLEVELNEEDED;
}

static int levels(IDirectSound *ds)
{
    HRESULT none;
    HRESULT not_window;
    HRESULT answers[6];

    BALANCED(none = ds->lpVtbl->SetCooperativeLevel(ds, NULL, DSSCL_NORMAL));
    BALANCED(not_window = ds->lpVtbl->SetCooperativeLevel(ds, WINDOW, DSSCL_NORMAL));
    for (DWORD level = 0; level <= 5; level++) {
        BALANCED(answers[level] = ds->lpVtbl->SetCooperativeLevel(ds, WINDOW, level));
    }
    return none == DSERR_INVALIDPARAM && not_window == DS_OK && answers[0] == DSERR_INVALIDPARAM &&
           answers[1] == DS_OK && answers[2] == DS_OK && answers[3] == DS_OK &&
           answers[4] == DS_OK && answers[5] == DSERR_INVALIDPARAM &&
           ds->lpVtbl->SetCooperativeLevel(ds, WINDOW, DSSCL_NORMAL) == DS_OK;
}

static WAVEFORMATEX format_of(WORD tag, WORD channels, DWORD rate, WORD bits)
{
    WAVEFORMATEX format;

    format.wFormatTag = tag;
    format.nChannels = channels;
    format.nSamplesPerSec = rate;
    format.wBitsPerSample = bits;
    format.nBlockAlign = (WORD) (channels * bits / 8);
    format.nAvgBytesPerSec = rate * format.nBlockAlign;
    format.cbSize = 0xCCCC;
    return format;
}

static HRESULT buffer_made(IDirectSound *ds, DWORD size, DWORD flags, DWORD bytes,
                           WAVEFORMATEX *format, IDirectSoundBuffer **made)
{
    DSBUFFERDESC description;
    HRESULT answer;

    description.dwSize = size;
    description.dwFlags = flags;
    description.dwBufferBytes = bytes;
    description.dwReserved = 0;
    description.lpwfxFormat = format;
    *made = GARBAGE;
    BALANCED(answer = ds->lpVtbl->CreateSoundBuffer(ds, &description, made, NULL));
    return answer;
}

/* A buffer's caps flags and size, then it is released: 0 when it was not made. */
static DWORD made_flags(IDirectSound *ds, DWORD flags, DWORD bytes, WORD channels, DWORD *size)
{
    WAVEFORMATEX format = format_of(WAVE_FORMAT_PCM, channels, 22050, 16);
    IDirectSoundBuffer *buffer;
    DSBCAPS caps;

    if (buffer_made(ds, sizeof(DSBUFFERDESC), flags, bytes, &format, &buffer) != DS_OK) {
        return 0;
    }
    caps.dwSize = sizeof(caps);
    if (buffer->lpVtbl->GetCaps(buffer, &caps) != DS_OK) {
        caps.dwFlags = 0;
    }
    *size = caps.dwBufferBytes;
    if (buffer->lpVtbl->Release(buffer) != 0) {
        return 0;
    }
    return caps.dwFlags;
}

static int buffers_made(IDirectSound *ds)
{
    WAVEFORMATEX format = format_of(WAVE_FORMAT_PCM, 1, 22050, 16);
    unsigned char got[20];
    IDirectSoundBuffer *buffer;
    DWORD size = 0;
    DWORD needed = 0;
    DWORD written = 0;
    HRESULT asked;
    HRESULT read;
    int ok;

    ok = made_flags(ds, 0, SMALL, 1, &size) == 0x08 && size == SMALL &&
         made_flags(ds, 0x12, 1024, 1, &size) == 0x1A &&
         made_flags(ds, 0x100E8, SMALL, 1, &size) == 0x100E8 &&
         made_flags(ds, 0x100E0, SMALL, 1, &size) == 0x100E8 &&
         made_flags(ds, 0x18000, STREAM, 2, &size) == 0x18008 && size == STREAM &&
         made_flags(ds, 0xE0, 1023, 1, &size) == 0xE8 && size == 1024;
    if (buffer_made(ds, sizeof(DSBUFFERDESC), 0, SMALL, &format, &buffer) != DS_OK) {
        return 0;
    }
    for (int index = 0; index < 20; index++) {
        got[index] = 0;
    }
    BALANCED(asked = buffer->lpVtbl->GetFormat(buffer, NULL, 0, &needed));
    BALANCED(read = buffer->lpVtbl->GetFormat(buffer, (WAVEFORMATEX *) got, 20, &written));
    ok = ok && asked == DS_OK && needed == 16 && read == DS_OK && written == 16 &&
         got[0] == 1 && got[2] == 1 && got[4] == 0x22 && got[5] == 0x56 && got[12] == 2 &&
         got[14] == 16 && got[16] == 0 && got[17] == 0;
    return buffer->lpVtbl->Release(buffer) == 0 && ok;
}

static int buffers_refused(IDirectSound *ds)
{
    WAVEFORMATEX format = format_of(WAVE_FORMAT_PCM, 1, 22050, 16);
    WAVEFORMATEX adpcm = format_of(2, 1, 22050, 16);
    WAVEFORMATEX none = format_of(0, 1, 22050, 16);
    static const DWORD sizes[3] = {24, 0, 18};
    static const DWORD tiny[3] = {0, 3, 4};
    IDirectSoundBuffer *buffer;
    int ok = 1;

    for (int index = 0; index < 3; index++) {
        ok = ok && buffer_made(ds, sizes[index], 0xE0, SMALL, &format, &buffer) ==
                       DSERR_INVALIDPARAM &&
             buffer == NULL;
        ok = ok && buffer_made(ds, sizeof(DSBUFFERDESC), 0xE0, tiny[index], &format, &buffer) ==
                       DSERR_INVALIDPARAM &&
             buffer == NULL;
    }
    ok = ok &&
         buffer_made(ds, sizeof(DSBUFFERDESC), DSBCAPS_LOCHARDWARE, SMALL, &format, &buffer) ==
             DSERR_BUFFERLOST &&
         buffer == NULL;
    ok = ok && buffer_made(ds, sizeof(DSBUFFERDESC), 0x40000, SMALL, &format, &buffer) ==
                   DSERR_INVALIDPARAM;
    ok = ok && buffer_made(ds, sizeof(DSBUFFERDESC), 0x80000000UL, SMALL, &format, &buffer) ==
                   DSERR_INVALIDPARAM;
    ok = ok && buffer_made(ds, sizeof(DSBUFFERDESC), 0xE0, SMALL, &adpcm, &buffer) ==
                   DSERR_BADFORMAT &&
         buffer == NULL;
    ok = ok && buffer_made(ds, sizeof(DSBUFFERDESC), 0xE0, SMALL, &none, &buffer) ==
                   DSERR_BADFORMAT;
    return ok;
}

static int primary_kept(IDirectSound *ds)
{
    WAVEFORMATEX format = format_of(WAVE_FORMAT_PCM, 2, 22050, 16);
    WAVEFORMATEX got;
    IDirectSoundBuffer *primary;
    IDirectSoundBuffer *again;
    DSBCAPS caps;
    void *piece = NULL;
    DWORD bytes = 0;
    DWORD status = 0;
    DWORD played_status = 0;
    HRESULT normal;
    HRESULT priority;
    HRESULT once;
    HRESULT looping;
    HRESULT locked;
    HRESULT moved;
    int ok;

    if (buffer_made(ds, sizeof(DSBUFFERDESC), DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D, 0, NULL,
                    &primary) != DS_OK ||
        buffer_made(ds, sizeof(DSBUFFERDESC), DSBCAPS_PRIMARYBUFFER, 0, NULL, &again) != DS_OK) {
        return 0;
    }
    caps.dwSize = sizeof(caps);
    ok = again == primary && primary->lpVtbl->GetCaps(primary, &caps) == DS_OK &&
         (caps.dwFlags & DSBCAPS_PRIMARYBUFFER) != 0;
    BALANCED(normal = primary->lpVtbl->SetFormat(primary, &format));
    ds->lpVtbl->SetCooperativeLevel(ds, WINDOW, DSSCL_PRIORITY);
    BALANCED(priority = primary->lpVtbl->SetFormat(primary, &format));
    got.nChannels = 0;
    ok = ok && normal == DSERR_PRIOLEVELNEEDED && priority == DS_OK &&
         primary->lpVtbl->GetFormat(primary, &got, sizeof(got), NULL) == DS_OK &&
         got.nChannels == 2 && got.nSamplesPerSec == 22050 && got.wBitsPerSample == 16 &&
         got.nBlockAlign == 4;
    BALANCED(once = primary->lpVtbl->Play(primary, 0, 0, 0));
    BALANCED(looping = primary->lpVtbl->Play(primary, 0, 0, DSBPLAY_LOOPING));
    primary->lpVtbl->GetStatus(primary, &played_status);
    BALANCED(locked = primary->lpVtbl->Lock(primary, 0, 4, &piece, &bytes, NULL, NULL, 0));
    BALANCED(moved = primary->lpVtbl->SetCurrentPosition(primary, 0));
    primary->lpVtbl->Stop(primary);
    primary->lpVtbl->GetStatus(primary, &status);
    ok = ok && once == DSERR_INVALIDPARAM && looping == DS_OK &&
         played_status == (DSBSTATUS_PLAYING | DSBSTATUS_LOOPING) &&
         locked == DSERR_PRIOLEVELNEEDED && moved == DSERR_INVALIDCALL && status == 0;
    ok = ok && again->lpVtbl->Release(again) == 1 && primary->lpVtbl->Release(primary) == 0;
    ds->lpVtbl->SetCooperativeLevel(ds, WINDOW, DSSCL_NORMAL);
    return ok;
}

static int controls(IDirectSound *ds)
{
    WAVEFORMATEX format = format_of(WAVE_FORMAT_PCM, 1, 22050, 16);
    IDirectSoundBuffer *plain;
    IDirectSoundBuffer *full;
    LONG volume = 1;
    LONG pan = 1;
    DWORD frequency = 1;
    DWORD original = 1;
    DWORD status = 1;
    int ok;

    if (buffer_made(ds, sizeof(DSBUFFERDESC), 0, SMALL, &format, &plain) != DS_OK ||
        buffer_made(ds, sizeof(DSBUFFERDESC), 0xE0, SMALL, &format, &full) != DS_OK) {
        return 0;
    }
    ok = plain->lpVtbl->SetPan(plain, -7) == DSERR_CONTROLUNAVAIL &&
         plain->lpVtbl->SetVolume(plain, 0) == DSERR_CONTROLUNAVAIL &&
         plain->lpVtbl->SetFrequency(plain, 13800) == DSERR_CONTROLUNAVAIL &&
         plain->lpVtbl->GetVolume(plain, &volume) == DSERR_CONTROLUNAVAIL &&
         plain->lpVtbl->SetFormat(plain, &format) == DSERR_INVALIDCALL;
    ok = ok && full->lpVtbl->SetVolume(full, -1672) == DS_OK &&
         full->lpVtbl->GetVolume(full, &volume) == DS_OK && volume == -1672 &&
         full->lpVtbl->SetVolume(full, 1) == DSERR_INVALIDPARAM &&
         full->lpVtbl->SetVolume(full, -10001) == DSERR_INVALIDPARAM &&
         full->lpVtbl->SetPan(full, -7) == DS_OK && full->lpVtbl->GetPan(full, &pan) == DS_OK &&
         pan == -7 && full->lpVtbl->SetPan(full, 10001) == DSERR_INVALIDPARAM;
    ok = ok && full->lpVtbl->SetFrequency(full, 13800) == DS_OK &&
         full->lpVtbl->GetFrequency(full, &frequency) == DS_OK && frequency == 13800 &&
         full->lpVtbl->SetFrequency(full, 99) == DSERR_INVALIDPARAM &&
         full->lpVtbl->SetFrequency(full, DSBFREQUENCY_ORIGINAL) == DS_OK &&
         full->lpVtbl->GetFrequency(full, &original) == DS_OK && original == 22050;
    /* A control leaves a stopped buffer stopped: it never played. */
    ok = ok && full->lpVtbl->GetStatus(full, &status) == DS_OK && status == 0;
    return plain->lpVtbl->Release(plain) == 0 && full->lpVtbl->Release(full) == 0 && ok;
}

static int locked(IDirectSound *ds)
{
    WAVEFORMATEX format = format_of(WAVE_FORMAT_PCM, 1, 22050, 16);
    IDirectSoundBuffer *buffer;
    unsigned char *start = NULL;
    void *first = NULL;
    void *second = GARBAGE;
    DWORD first_bytes = 0;
    DWORD second_bytes = 1;
    int ok;

    if (buffer_made(ds, sizeof(DSBUFFERDESC), 0, SMALL, &format, &buffer) != DS_OK) {
        return 0;
    }
    ok = buffer->lpVtbl->Lock(buffer, 0, SMALL, &first, &first_bytes, &second, &second_bytes, 0) ==
             DS_OK &&
         first_bytes == SMALL && second == NULL && second_bytes == 0;
    start = (unsigned char *) first;
    ok = ok && start != NULL && start[0] == 0 && start[SMALL - 1] == 0 &&
         buffer->lpVtbl->Unlock(buffer, first, first_bytes, NULL, 0) == DS_OK;
    ok = ok &&
         buffer->lpVtbl->Lock(buffer, SMALL - 100, 300, &first, &first_bytes, &second,
                              &second_bytes, 0) == DS_OK &&
         first == start + SMALL - 100 && first_bytes == 100 && second == start &&
         second_bytes == 200 &&
         buffer->lpVtbl->Unlock(buffer, first, first_bytes, second, second_bytes) == DS_OK;
    ok = ok &&
         buffer->lpVtbl->Lock(buffer, SMALL - 100, 300, &first, &first_bytes, NULL, NULL, 0) ==
             DS_OK &&
         first_bytes == 100;
    ok = ok &&
         buffer->lpVtbl->Lock(buffer, 0, 0, &first, &first_bytes, NULL, NULL, 0) ==
             DSERR_INVALIDPARAM &&
         buffer->lpVtbl->Lock(buffer, SMALL, 4, &first, &first_bytes, NULL, NULL, 0) ==
             DSERR_INVALIDPARAM &&
         buffer->lpVtbl->Lock(buffer, 0, SMALL + 1, &first, &first_bytes, NULL, NULL, 0) ==
             DSERR_INVALIDPARAM &&
         buffer->lpVtbl->Unlock(buffer, &second_bytes, 4, NULL, 0) == DSERR_INVALIDPARAM;
    return buffer->lpVtbl->Release(buffer) == 0 && ok;
}

static int cursors(IDirectSound *ds)
{
    WAVEFORMATEX format = format_of(WAVE_FORMAT_PCM, 1, 22050, 16);
    IDirectSoundBuffer *buffer;
    DWORD status = 1;
    DWORD playing = 0;
    DWORD stopped = 1;
    DWORD play = 1;
    DWORD write = 1;
    DWORD play_on = 0;
    DWORD write_on = 0;
    DWORD play_off = 1;
    DWORD write_off = 2;
    int ok;

    if (buffer_made(ds, sizeof(DSBUFFERDESC), 0, SMALL, &format, &buffer) != DS_OK) {
        return 0;
    }
    ok = buffer->lpVtbl->GetStatus(buffer, &status) == DS_OK && status == 0 &&
         buffer->lpVtbl->GetCurrentPosition(buffer, &play, &write) == DS_OK && play == 0 &&
         write == 0;
    ok = ok && buffer->lpVtbl->SetCurrentPosition(buffer, SMALL) == DSERR_INVALIDPARAM &&
         buffer->lpVtbl->SetCurrentPosition(buffer, 100) == DS_OK &&
         buffer->lpVtbl->GetCurrentPosition(buffer, &play, NULL) == DS_OK && play == 100;
    ok = ok && buffer->lpVtbl->Play(buffer, 0, 0, DSBPLAY_LOOPING) == DS_OK &&
         buffer->lpVtbl->GetStatus(buffer, &playing) == DS_OK &&
         playing == (DSBSTATUS_PLAYING | DSBSTATUS_LOOPING) &&
         buffer->lpVtbl->GetCurrentPosition(buffer, &play_on, &write_on) == DS_OK &&
         write_on != play_on && buffer->lpVtbl->Play(buffer, 1, 0, 0) == DSERR_INVALIDPARAM;
    Sleep(100);
    ok = ok && buffer->lpVtbl->Stop(buffer) == DS_OK &&
         buffer->lpVtbl->GetStatus(buffer, &stopped) == DS_OK && stopped == 0 &&
         buffer->lpVtbl->GetCurrentPosition(buffer, &play_off, &write_off) == DS_OK &&
         play_off == write_off && play_off < SMALL;
    return buffer->lpVtbl->Release(buffer) == 0 && ok;
}

/* A float's bits, compared without the FPU. */
static unsigned long bits_of(D3DVALUE value)
{
    union
    {
        D3DVALUE value;
        unsigned long bits;
    } both;

    both.value = value;
    return both.bits;
}

/*
 * The probe buffer's 3D face, as DirectX 6 handed it out: one object with the
 * buffer, their count shared, DirectSound3D's defaults; no property sets on
 * either face; no 3D face on a buffer made without DSBCAPS_CTRL3D.
 */
static int three_d(IDirectSound *ds)
{
    WAVEFORMATEX format = format_of(WAVE_FORMAT_PCM, 1, 11025, 16);
    IDirectSoundBuffer *probe;
    IDirectSoundBuffer *plain;
    IDirectSound3DBuffer *face = NULL;
    void *refused = GARBAGE;
    void *property = GARBAGE;
    void *unknown = NULL;
    void *flat = GARBAGE;
    DS3DBUFFER values;
    DWORD mode = 5;
    unsigned long minimum;
    unsigned long maximum;
    unsigned long toward;
    int ok;

    if (buffer_made(ds, sizeof(DSBUFFERDESC), DSBCAPS_STATIC | DSBCAPS_CTRL3D, 1024, &format,
                    &probe) != DS_OK ||
        buffer_made(ds, sizeof(DSBUFFERDESC), 0, 1024, &format, &plain) != DS_OK) {
        return 0;
    }
    ok = probe->lpVtbl->QueryInterface(probe, &iid_3d_buffer, (void **) &face) == DS_OK &&
         face != NULL && (void *) face != (void *) probe &&
         face->lpVtbl->QueryInterface(face, &iid_ks_property_set, &property) == E_NOINTERFACE &&
         property == GARBAGE &&
         probe->lpVtbl->QueryInterface(probe, &iid_ks_property_set, &refused) == E_NOINTERFACE &&
         refused == GARBAGE &&
         face->lpVtbl->QueryInterface(face, &iid_unknown, &unknown) == DS_OK &&
         unknown == (void *) probe &&
         plain->lpVtbl->QueryInterface(plain, &iid_3d_buffer, &flat) == E_NOINTERFACE &&
         flat == GARBAGE;
    if (!ok) {
        return 0;
    }
    values.dwSize = sizeof(values);
    ok = face->lpVtbl->GetAllParameters(face, &values) == DS_OK &&
         face->lpVtbl->GetMode(face, &mode) == DS_OK && mode == DS3DMODE_NORMAL;
    minimum = bits_of(values.flMinDistance);
    maximum = bits_of(values.flMaxDistance);
    toward = bits_of(values.vConeOrientation.z);
    ok = ok && minimum == 0x3F800000UL && maximum == 0x4E6E6B28UL && toward == 0x3F800000UL &&
         values.dwInsideConeAngle == 360 && values.dwOutsideConeAngle == 360 &&
         values.lConeOutsideVolume == 0;
    values.dwSize = 0;
    ok = ok && face->lpVtbl->GetAllParameters(face, &values) == DSERR_INVALIDPARAM;
    /* Three references through the 3D face's queries and the buffer's own. */
    ok = ok && face->lpVtbl->Release(face) == 2 && face->lpVtbl->Release(face) == 1 &&
         probe->lpVtbl->Release(probe) == 0 && plain->lpVtbl->Release(plain) == 0;
    return ok;
}

static int duplicated(IDirectSound *ds)
{
    WAVEFORMATEX format = format_of(WAVE_FORMAT_PCM, 1, 22050, 16);
    IDirectSoundBuffer *original;
    IDirectSoundBuffer *copy = GARBAGE;
    IDirectSoundBuffer *primary;
    IDirectSoundBuffer *refused = GARBAGE;
    void *mine = NULL;
    void *theirs = NULL;
    DWORD bytes = 0;
    int ok;

    if (buffer_made(ds, sizeof(DSBUFFERDESC), 0xE0, SMALL, &format, &original) != DS_OK ||
        buffer_made(ds, sizeof(DSBUFFERDESC), DSBCAPS_PRIMARYBUFFER, 0, NULL, &primary) !=
            DS_OK) {
        return 0;
    }
    ok = ds->lpVtbl->DuplicateSoundBuffer(ds, original, &copy) == DS_OK && copy != original &&
         copy->lpVtbl->Lock(copy, 0, SMALL, &mine, &bytes, NULL, NULL, 0) == DS_OK &&
         original->lpVtbl->Lock(original, 0, SMALL, &theirs, &bytes, NULL, NULL, 0) == DS_OK &&
         mine == theirs &&
         ds->lpVtbl->DuplicateSoundBuffer(ds, primary, &refused) == DSERR_INVALIDCALL &&
         refused == NULL;
    ok = ok && original->lpVtbl->Release(original) == 0 &&
         copy->lpVtbl->Lock(copy, 0, 4, &mine, &bytes, NULL, NULL, 0) == DS_OK &&
         copy->lpVtbl->Release(copy) == 0 && primary->lpVtbl->Release(primary) == 0;
    return ok;
}

/* A buffer whose object has gone: the kernel has forgotten it, and it answers nothing. */
static int orphaned(void)
{
    WAVEFORMATEX format = format_of(WAVE_FORMAT_PCM, 1, 22050, 16);
    IDirectSound *ds;
    IDirectSoundBuffer *buffer;
    DWORD status = 0;

    if (DirectSoundCreate(NULL, &ds, NULL) != DS_OK ||
        buffer_made(ds, sizeof(DSBUFFERDESC), 0, SMALL, &format, &buffer) != DS_OK ||
        buffer->lpVtbl->Play(buffer, 0, 0, DSBPLAY_LOOPING) != DS_OK) {
        return 0;
    }
    return ds->lpVtbl->Release(ds) == 0 &&
           buffer->lpVtbl->GetStatus(buffer, &status) == DSERR_INVALIDCALL &&
           buffer->lpVtbl->Release(buffer) == 0;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectSound *ds = NULL;

    if (enumerated()) {
        checks |= APP_DSOUND_DEVICE_LISTED;
    }
    if (opened(&ds)) {
        checks |= APP_DSOUND_DEVICE_OPENED;
    }
    if (ds != NULL) {
        if (queried(ds)) {
            checks |= APP_DSOUND_DEVICE_QUERIED;
        }
        if (caps_filled(ds)) {
            checks |= APP_DSOUND_DEVICE_CAPS;
        }
        if (levels(ds)) {
            checks |= APP_DSOUND_DEVICE_LEVELS;
        }
        if (buffers_made(ds)) {
            checks |= APP_DSOUND_DEVICE_MADE;
        }
        if (buffers_refused(ds)) {
            checks |= APP_DSOUND_DEVICE_REFUSED;
        }
        if (primary_kept(ds)) {
            checks |= APP_DSOUND_DEVICE_PRIMARY;
        }
        if (controls(ds)) {
            checks |= APP_DSOUND_DEVICE_CONTROLS;
        }
        if (locked(ds)) {
            checks |= APP_DSOUND_DEVICE_LOCKED;
        }
        if (cursors(ds)) {
            checks |= APP_DSOUND_DEVICE_CURSORS;
        }
        if (three_d(ds)) {
            checks |= APP_DSOUND_DEVICE_3D;
        }
        if (duplicated(ds)) {
            checks |= APP_DSOUND_DEVICE_DUPLICATED;
        }
        ds->lpVtbl->Release(ds);
    }
    if (orphaned()) {
        checks |= APP_DSOUND_DEVICE_ORPHANED;
    }
    if (stack_balanced) {
        checks |= APP_DSOUND_DEVICE_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
