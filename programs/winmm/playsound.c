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
 * PlaySoundA and sndPlaySoundA (ADR-388), over waveOut.
 *
 * A sound is found by its kind:
 *   - a WAV in memory;
 *   - a WAVE resource;
 *   - a file;
 *   - an alias: an event of the sound scheme, whose .Current value under
 *     HKEY_CURRENT_USER\AppEvents\Schemes\Apps\.Default names its file;
 *   - with neither kind given, an alias first and a file after.
 * A sound not found is the default sound, ".Default", unless SND_NODEFAULT.
 *
 * One sound plays at a time in a process: a new one, NULL or SND_PURGE stops
 * the one playing, and SND_NOSTOP refuses rather than stop it. An async sound
 * plays on a thread of its own, from a copy of what it was given, as often as
 * SND_LOOP repeats it. PCM WAVs play; other formats would need ACM, which is
 * not built.
 *
 * Every rule here is PROVISIONAL until A1 measures Windows 95's: the search
 * for a file, the answers when the device is busy, an event with no file, and
 * SND_LOOP without SND_ASYNC.
 */

#include "winmm.h"

#define SND_ASYNC 0x0001UL
#define SND_NODEFAULT 0x0002UL
#define SND_MEMORY 0x0004UL
#define SND_LOOP 0x0008UL
#define SND_NOSTOP 0x0010UL
#define SND_PURGE 0x0040UL
#define SND_ALIAS 0x00010000UL
#define SND_ALIAS_ID 0x00110000UL
#define SND_FILENAME 0x00020000UL
#define SND_RESOURCE 0x00040004UL

#define SOUND_FILE_MAX (16UL * 1024 * 1024)
#define SCHEME_KEY "AppEvents\\Schemes\\Apps\\.Default\\"
#define KEY_PATH_MAX 192

typedef struct
{
    const BYTE *image;
    DWORD size;
    /* The heap's, freed once played. */
    BYTE *owned;
} Sound;

typedef struct
{
    PCMWAVEFORMAT format;
    const BYTE *data;
    DWORD length;
} Wave;

typedef struct
{
    Sound sound;
    Wave wave;
    DWORD flags;
} Playing;

/*
 * The async sound: its thread, its device while it plays, and whether it is to
 * stop. The last two are read and changed with winmm_lock held, so that a stop
 * and the player agree on how far the player is.
 */
static HANDLE player;
static HANDLE player_device;
static BOOL player_stopping;

static DWORD length_of(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static BOOL same_tag(const BYTE *at, const char *tag)
{
    return at[0] == (BYTE) tag[0] && at[1] == (BYTE) tag[1] && at[2] == (BYTE) tag[2] &&
           at[3] == (BYTE) tag[3];
}

static DWORD read32(const BYTE *at)
{
    return (DWORD) at[0] | (DWORD) at[1] << 8 | (DWORD) at[2] << 16 | (DWORD) at[3] << 24;
}

static WORD read16(const BYTE *at)
{
    return (WORD) (at[0] | at[1] << 8);
}

static void forget(Sound *sound)
{
    if (sound->owned != 0) {
        HeapFree(GetProcessHeap(), 0, sound->owned);
    }
    sound->owned = 0;
    sound->image = 0;
    sound->size = 0;
}

static BOOL read_file(const char *path, Sound *sound)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    DWORD size;
    DWORD got = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    size = GetFileSize(file, 0);
    if (size == 0xFFFFFFFFUL || size == 0 || size > SOUND_FILE_MAX) {
        CloseHandle(file);
        return FALSE;
    }
    sound->owned = (BYTE *) HeapAlloc(GetProcessHeap(), 0, size);
    if (sound->owned == 0) {
        CloseHandle(file);
        return FALSE;
    }
    if (!ReadFile(file, sound->owned, size, &got, 0) || got != size) {
        CloseHandle(file);
        forget(sound);
        return FALSE;
    }
    CloseHandle(file);
    sound->image = sound->owned;
    sound->size = size;

    return TRUE;
}

/*
 * The file an event of the scheme names: TRUE when the event is there, with
 * @p path empty for an event that has no sound.
 */
static BOOL scheme_file(const char *event, char *path, DWORD size)
{
    static const char current[] = "\\.Current";
    char key_path[KEY_PATH_MAX];
    DWORD at = 0;
    HKEY key;
    DWORD type = 0;
    LONG result;

    for (DWORD i = 0; SCHEME_KEY[i] != '\0'; i++) {
        key_path[at++] = SCHEME_KEY[i];
    }
    if (length_of(event) + at + sizeof(current) > KEY_PATH_MAX) {
        return FALSE;
    }
    for (DWORD i = 0; event[i] != '\0'; i++) {
        key_path[at++] = event[i];
    }
    for (DWORD i = 0; i < sizeof(current); i++) {
        key_path[at++] = current[i];
    }
    if (RegOpenKeyA(HKEY_CURRENT_USER, key_path, &key) != ERROR_SUCCESS) {
        return FALSE;
    }
    path[0] = '\0';
    result = RegQueryValueExA(key, 0, 0, &type, (BYTE *) path, &size);
    RegCloseKey(key);

    return result == ERROR_SUCCESS || path[0] == '\0';
}

/* An event's sound: FALSE for no such event; an event with no file is found, and plays nothing. */
static BOOL find_alias(const char *event, Sound *sound)
{
    char path[MAX_PATH];

    if (!scheme_file(event, path, sizeof(path))) {
        return FALSE;
    }
    if (path[0] == '\0') {
        return TRUE;
    }

    return read_file(path, sound);
}

/* SND_ALIAS_ID's numbers, sndAlias('S', c), for the scheme's system events. */
static const char *alias_of_id(DWORD id)
{
    static const struct
    {
        char second;
        const char *event;
    } ids[] = {
        {'*', "SystemAsterisk"}, {'?', "SystemQuestion"}, {'H', "SystemHand"},
        {'E', "SystemExit"},     {'S', "SystemStart"},    {'W', "SystemWelcome"},
        {'!', "SystemExclamation"}, {'D', "SystemDefault"},
    };

    for (DWORD i = 0; i < sizeof(ids) / sizeof(ids[0]); i++) {
        if (id == ((DWORD) 'S' | (DWORD) (BYTE) ids[i].second << 8)) {
            return ids[i].event;
        }
    }

    return 0;
}

/* The WAV's own size from its RIFF header: how much of memory a sound there takes. */
static DWORD riff_size(const BYTE *image)
{
    if (!same_tag(image, "RIFF")) {
        return 0;
    }

    return read32(image + 4) + 8;
}

static BOOL find_sound(const char *name, HINSTANCE module, DWORD flags, Sound *sound)
{
    sound->image = 0;
    sound->size = 0;
    sound->owned = 0;
    if ((flags & SND_MEMORY) != 0 && (flags & SND_RESOURCE) != SND_RESOURCE) {
        sound->image = (const BYTE *) name;
        sound->size = riff_size(sound->image);
        return sound->size != 0;
    }
    if ((flags & SND_RESOURCE) == SND_RESOURCE) {
        HANDLE found = FindResourceA(module, name, "WAVE");
        HANDLE loaded = found == 0 ? 0 : LoadResource(module, found);

        if (loaded == 0) {
            return FALSE;
        }
        sound->image = (const BYTE *) LockResource(loaded);
        sound->size = SizeofResource(module, found);
        return sound->image != 0 && sound->size != 0;
    }
    if ((flags & SND_ALIAS_ID) == SND_ALIAS_ID) {
        const char *event = alias_of_id((DWORD) name);

        return event != 0 && find_alias(event, sound);
    }
    if ((flags & SND_ALIAS) != 0) {
        return find_alias(name, sound);
    }
    if ((flags & SND_FILENAME) != 0) {
        return read_file(name, sound);
    }

    return find_alias(name, sound) || read_file(name, sound);
}

/* A PCM WAV's format and samples: FALSE for anything else. */
static BOOL parse(const Sound *sound, Wave *wave)
{
    const BYTE *at = sound->image + 12;
    const BYTE *end = sound->image + sound->size;
    BOOL has_format = FALSE;

    if (sound->size < 12 || !same_tag(sound->image, "RIFF") || !same_tag(sound->image + 8, "WAVE")) {
        return FALSE;
    }
    wave->data = 0;
    while (at + 8 <= end) {
        DWORD size = read32(at + 4);
        const BYTE *body = at + 8;

        if (size > (DWORD) (end - body)) {
            size = (DWORD) (end - body);
        }
        if (same_tag(at, "fmt ") && size >= 16) {
            wave->format.wFormatTag = read16(body);
            wave->format.nChannels = read16(body + 2);
            wave->format.nSamplesPerSec = read32(body + 4);
            wave->format.nAvgBytesPerSec = read32(body + 8);
            wave->format.nBlockAlign = read16(body + 12);
            wave->format.wBitsPerSample = read16(body + 14);
            has_format = TRUE;
        } else if (same_tag(at, "data")) {
            wave->data = body;
            wave->length = size;
        }
        at = body + size + (size & 1);
    }

    return has_format && wave->data != 0 && wave->format.wFormatTag == WAVE_FORMAT_PCM;
}

/*
 * Gives @p device the samples, unless the async sound is to stop. A stop from
 * then on finds the device, and has it give them back.
 */
static BOOL write_samples(HANDLE device, WAVEHDR *header, DWORD flags)
{
    BOOL async = (flags & SND_ASYNC) != 0;
    BOOL written = FALSE;

    EnterCriticalSection(&winmm_lock);
    if (!async || !player_stopping) {
        written = waveOutWrite(device, header, sizeof(*header)) == MMSYSERR_NOERROR;
    }
    if (async && written) {
        player_device = device;
    }
    LeaveCriticalSection(&winmm_lock);

    return written;
}

/*
 * Plays @p wave to its end, or until it is to stop, as often as SND_LOOP
 * repeats it; FALSE when the device could not be opened.
 */
static BOOL play(const Wave *wave, DWORD flags)
{
    HANDLE event = CreateEventA(0, FALSE, FALSE, 0);
    HANDLE device = 0;
    WAVEHDR header;

    if (event == 0) {
        return FALSE;
    }
    if (waveOutOpen(&device, WAVE_MAPPER, &wave->format, (DWORD) event, 0, CALLBACK_EVENT) !=
        MMSYSERR_NOERROR) {
        CloseHandle(event);
        return FALSE;
    }
    for (BYTE *at = (BYTE *) &header; at < (BYTE *) (&header + 1); at++) {
        *at = 0;
    }
    header.lpData = (char *) wave->data;
    header.dwBufferLength = wave->length;
    waveOutPrepareHeader(device, &header, sizeof(header));
    while (write_samples(device, &header, flags)) {
        while ((header.dwFlags & WHDR_DONE) == 0) {
            WaitForSingleObject(event, 100);
        }
        if ((flags & SND_LOOP) == 0) {
            break;
        }
    }
    waveOutUnprepareHeader(device, &header, sizeof(header));
    EnterCriticalSection(&winmm_lock);
    if ((flags & SND_ASYNC) != 0) {
        player_device = 0;
    }
    LeaveCriticalSection(&winmm_lock);
    waveOutClose(device);
    CloseHandle(event);

    return TRUE;
}

static DWORD WINAPI play_async(void *parameter)
{
    Playing *playing = (Playing *) parameter;

    play(&playing->wave, playing->flags);
    forget(&playing->sound);
    HeapFree(GetProcessHeap(), 0, playing);

    return 0;
}

static BOOL async_playing(void)
{
    return player != 0 && WaitForSingleObject(player, 0) == WAIT_TIMEOUT;
}

/*
 * Stops the async sound, if one plays, and waits for its thread to end. The
 * reset gives the player its samples back before it is through with the
 * device, which the player then closes: it takes the lock first, so it does so
 * after the reset. The thread the reset waits for, the device's own, never
 * takes it.
 */
static void stop_async(void)
{
    if (player == 0) {
        return;
    }
    EnterCriticalSection(&winmm_lock);
    player_stopping = TRUE;
    if (player_device != 0) {
        waveOutReset(player_device);
    }
    LeaveCriticalSection(&winmm_lock);
    WaitForSingleObject(player, INFINITE);
    CloseHandle(player);
    player = 0;
    player_stopping = FALSE;
}

BOOL WINAPI PlaySoundA(const char *name, HINSTANCE module, DWORD flags)
{
    Sound sound;
    Wave wave;

    if (name == 0 || (flags & SND_PURGE) != 0) {
        stop_async();
        return TRUE;
    }
    if ((flags & SND_NOSTOP) != 0 && async_playing()) {
        return FALSE;
    }
    if ((flags & SND_LOOP) != 0 && (flags & SND_ASYNC) == 0) {
        return FALSE;
    }
    if (!find_sound(name, module, flags, &sound)) {
        if ((flags & SND_NODEFAULT) != 0 || !find_alias(".Default", &sound)) {
            return FALSE;
        }
    }
    stop_async();
    if (sound.image == 0) {
        return TRUE;
    }
    if (!parse(&sound, &wave)) {
        forget(&sound);
        return FALSE;
    }
    if ((flags & SND_ASYNC) == 0) {
        BOOL played = play(&wave, flags);

        forget(&sound);
        return played;
    }

    Playing *playing = (Playing *) HeapAlloc(GetProcessHeap(), 0, sizeof(Playing));
    DWORD thread;

    if (playing == 0) {
        forget(&sound);
        return FALSE;
    }
    /* The caller's memory may go once this returns: the async sound plays from a copy. */
    if (sound.owned == 0) {
        BYTE *copy = (BYTE *) HeapAlloc(GetProcessHeap(), 0, sound.size);

        if (copy == 0) {
            HeapFree(GetProcessHeap(), 0, playing);
            return FALSE;
        }
        for (DWORD i = 0; i < sound.size; i++) {
            copy[i] = sound.image[i];
        }
        wave.data = copy + (wave.data - sound.image);
        sound.owned = copy;
        sound.image = copy;
    }
    playing->sound = sound;
    playing->wave = wave;
    playing->flags = flags;
    player = CreateThread(0, 0, play_async, playing, 0, &thread);

    return player != 0;
}

/* Windows 95's undecorated name for PlaySoundA. */
BOOL WINAPI PlaySound(const char *name, HINSTANCE module, DWORD flags)
{
    return PlaySoundA(name, module, flags);
}

/* sndPlaySound's flags are PlaySound's; a name is an event of the scheme first, then a file. */
BOOL WINAPI sndPlaySoundA(const char *name, UINT flags)
{
    return PlaySoundA(name, 0, flags & (SND_ASYNC | SND_NODEFAULT | SND_MEMORY | SND_LOOP | SND_NOSTOP));
}
