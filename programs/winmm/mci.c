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
 * MCI's devices (ADR-731): what is looked at before a driver sees a command,
 * over the one driver built here, the sequencer. An open of a type that
 * Windows 95 has a driver for and we have not answers that it is not installed
 * (PROVISIONAL, ADR-395), so that a program goes on without it.
 */

#include "fm_output.h"
#include "sequencer.h"

#define MCI_OPEN_SHAREABLE 0x00000100UL
#define MCI_OPEN_ELEMENT 0x00000200UL
#define MCI_OPEN_ALIAS 0x00000400UL
#define MCI_OPEN_TYPE_ID 0x00001000UL
#define MCI_OPEN_TYPE 0x00002000UL
#define MCI_OPEN_KNOWN                                                                             \
    (MCI_NOTIFY | MCI_WAIT | MCI_OPEN_SHAREABLE | MCI_OPEN_ELEMENT | MCI_OPEN_ALIAS |              \
     MCI_OPEN_TYPE_ID | MCI_OPEN_TYPE)

#define MCI_ALL_DEVICE_ID 0xFFFFU
#define MCI_DEVTYPE_VCR 513U

#define MCIERR_EXTENSION_NOT_FOUND 281U

typedef struct
{
    DWORD dwCallback;
    DWORD wDeviceID;
    char *lpstrDeviceType;
    char *lpstrElementName;
    char *lpstrAlias;
} MCI_OPEN_PARMSA;

typedef struct Device
{
    struct Device *next;
    UINT id;
    /* What no other open device may be called: its alias, else its file, else its type. */
    char *name;
    Sequencer *sequencer;
} Device;

/* What an open asks for; NULL where it does not say. */
typedef struct
{
    const char *type;
    char *file;
    const char *name;
} Wanted;

/* The types that Windows 95's SYSTEM.INI names a driver for, ours first. */
static const char *const types[] = {
    "sequencer", "cdaudio", "waveaudio", "avivideo", "mpegvideo", "videodisc", "vcr", 0,
};

/* Its WIN.INI's files for them, the sequencer's first. */
static const char *const sequencer_files[] = {"mid", "rmi", 0};
static const char *const other_files[] = {
    "wav", "avi", "mpeg", "mpe", "mpg", "mpa", "enc", "dat", "m1v", "mp2", "mov", "qt", 0,
};

/* The types a program gives by number, from MCI_DEVTYPE_VCR on. */
static const char *const numbered[] = {
    "vcr",       "videodisc",    "overlay", "cdaudio",   "dat",       "scanner",
    "animation", "digitalvideo", "other",   "waveaudio", "sequencer",
};

/* The open devices, the lowest number first. */
static Device *devices;

static BOOL in_list(const char *const *list, const char *name)
{
    while (*list != 0) {
        if (lstrcmpiA(*list++, name) == 0) {
            return TRUE;
        }
    }

    return FALSE;
}

/* What follows the last dot of a file's own name. */
static const char *extension(const char *file)
{
    const char *after = "";

    for (; *file != '\0'; file++) {
        if (*file == '.') {
            after = file + 1;
        } else if (*file == '\\' || *file == '/' || *file == ':') {
            after = "";
        }
    }

    return after;
}

/* 0 where the sequencer is meant. A type may be missing, and the file's extension stands for it. */
static DWORD check_type(const Wanted *wanted)
{
    if (wanted->type == 0) {
        const char *after = extension(wanted->file);

        if (in_list(sequencer_files, after)) {
            return 0;
        }

        return in_list(other_files, after) ? MCIERR_DEVICE_NOT_INSTALLED
                                           : MCIERR_EXTENSION_NOT_FOUND;
    }
    if (lstrcmpiA(wanted->type, types[0]) == 0) {
        return 0;
    }

    return in_list(types, wanted->type) ? MCIERR_DEVICE_NOT_INSTALLED : MCIERR_INVALID_DEVICE_NAME;
}

/* "all" is every device's name, so none has it. */
static BOOL name_taken(const char *name)
{
    const Device *device = devices;

    while (device != 0 && lstrcmpiA(device->name, name) != 0) {
        device = device->next;
    }

    return device != 0 || lstrcmpiA(name, "all") == 0;
}

static DWORD make_out(DWORD flags, const MCI_OPEN_PARMSA *parameters, Wanted *wanted)
{
    DWORD type = (DWORD) parameters->lpstrDeviceType;
    DWORD number = (type & 0xFFFFU) - MCI_DEVTYPE_VCR;

    wanted->type = 0;
    wanted->file = (flags & MCI_OPEN_ELEMENT) != 0 ? parameters->lpstrElementName : 0;
    if ((flags & (MCI_OPEN_TYPE | MCI_OPEN_ELEMENT)) == 0) {
        return MCIERR_MISSING_PARAMETER;
    }
    if ((flags & MCI_OPEN_TYPE_ID) != 0) {
        if (number >= sizeof(numbered) / sizeof(numbered[0])) {
            return MCIERR_EXTENSION_NOT_FOUND;
        }
        /* The high half names a second driver of the type, and Windows 95 lists none. */
        wanted->type = type > 0xFFFFU ? "" : numbered[number];
    } else if ((flags & MCI_OPEN_TYPE) != 0) {
        wanted->type = parameters->lpstrDeviceType;
        if (wanted->type == 0) {
            return MCIERR_INVALID_DEVICE_NAME;
        }
    }
    wanted->name = (flags & MCI_OPEN_ELEMENT) != 0 ? wanted->file : wanted->type;
    if (wanted->name != 0 && (flags & MCI_OPEN_ALIAS) != 0) {
        wanted->name = parameters->lpstrAlias;
    }
    if (wanted->name == 0) {
        return MCIERR_INVALID_DEVICE_NAME;
    }
    if (name_taken(wanted->name)) {
        return (flags & MCI_OPEN_ALIAS) != 0 ? MCIERR_DUPLICATE_ALIAS : MCIERR_DEVICE_OPEN;
    }

    return check_type(wanted);
}

static void forget(Device *device)
{
    if (device->name != 0) {
        HeapFree(GetProcessHeap(), 0, device->name);
    }
    HeapFree(GetProcessHeap(), 0, device);
}

static DWORD open_device(DWORD flags, MCI_OPEN_PARMSA *parameters)
{
    Device **at = &devices;
    UINT id = 1;
    Wanted wanted;
    Device *device;
    DWORD error;

    if (parameters == 0) {
        return MCIERR_NULL_PARAMETER_BLOCK;
    }
    error = make_out(flags, parameters, &wanted);
    if (error != 0) {
        return error;
    }
    if ((flags & ~MCI_OPEN_KNOWN) != 0 || ((flags & MCI_OPEN_SHAREABLE) != 0 && wanted.file != 0)) {
        return MCIERR_UNSUPPORTED_FUNCTION;
    }
    if (wanted.file != 0 && *wanted.file == '\0') {
        return MCIERR_FILENAME_REQUIRED;
    }
    device = HeapAlloc(GetProcessHeap(), 0, sizeof(Device));
    if (device == 0) {
        return MCIERR_OUT_OF_MEMORY;
    }
    device->name = sequencer_copy(wanted.name);
    error =
        device->name != 0 ? sequencer_open(&device->sequencer, wanted.file) : MCIERR_OUT_OF_MEMORY;
    if (error != 0) {
        forget(device);
        return error;
    }
    while (*at != 0 && (*at)->id == id) {
        at = &(*at)->next;
        id++;
    }
    device->id = id;
    device->next = *at;
    *at = device;
    parameters->wDeviceID = id;
    if ((flags & MCI_NOTIFY) != 0) {
        sequencer_tell((HWND) parameters->dwCallback, id, MCI_NOTIFY_SUCCESSFUL);
    }

    return 0;
}

/* The place in the list of the first device numbered @p id or higher. */
static Device **from_number(UINT id)
{
    Device **at = &devices;

    while (*at != 0 && (*at)->id < id) {
        at = &(*at)->next;
    }

    return at;
}

/* Out of the list first: the close waits for the player's thread with the lock given up. */
static DWORD close_device(Device **at, DWORD flags, DWORD parameter)
{
    Device *device = *at;
    UINT id = device->id;

    *at = device->next;
    sequencer_close(device->sequencer);
    forget(device);
    if ((flags & MCI_NOTIFY) != 0 && parameter != 0) {
        sequencer_tell(*(const HWND *) parameter, id, MCI_NOTIFY_SUCCESSFUL);
    }

    return 0;
}

static DWORD send_to(Device **at, UINT message, DWORD flags, DWORD parameter)
{
    if (message == MCI_CLOSE) {
        return close_device(at, flags, parameter);
    }

    return sequencer_command((*at)->sequencer, (*at)->id, message, flags, parameter);
}

/* By number each time: the lock can be given up during a command, and the list change. */
static DWORD send_to_all(UINT message, DWORD flags, DWORD parameter)
{
    DWORD first = 0;
    UINT id = 0;
    Device **at;

    if (message == MCI_OPEN) {
        return MCIERR_CANNOT_USE_ALL;
    }
    while (*(at = from_number(id + 1U)) != 0) {
        DWORD error;

        id = (*at)->id;
        error = send_to(at, message, flags, parameter);
        if (error != 0) {
            first = first == 0 ? error : MCIERR_MULTIPLE;
        }
    }

    return first;
}

static DWORD send(UINT id, UINT message, DWORD flags, DWORD parameter)
{
    Device **at;

    if (id == MCI_ALL_DEVICE_ID) {
        return send_to_all(message, flags, parameter);
    }
    if (message == MCI_OPEN) {
        return open_device(flags, (MCI_OPEN_PARMSA *) parameter);
    }
    at = from_number(id);
    if (*at == 0 || (*at)->id != id) {
        return MCIERR_INVALID_DEVICE_ID;
    }

    return send_to(at, message, flags, parameter);
}

DWORD WINAPI mciSendCommandA(UINT IDDevice, UINT uMsg, DWORD fdwCommand, DWORD dwParam)
{
    DWORD error;

    EnterCriticalSection(&winmm_midi_lock);
    /* The number's low half alone, so that -1 of either width is every device. */
    error = send(IDDevice & 0xFFFFU, uMsg, fdwCommand, dwParam);
    LeaveCriticalSection(&winmm_midi_lock);

    return error;
}
