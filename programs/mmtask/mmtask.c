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
 * MMTASK.EXE, the system sounds' helper (ADR-390), named after the task
 * Windows 95 has for the same work, mmtask.tsk. The kernel never reads a sound
 * file: MessageBeep, Beep and a message box hand it their requests through
 * private call 0xF043, and it plays each as the event of the sound scheme its
 * kind names, through WINMM's PlaySoundA, each cutting the one before. Only
 * one helper is taken; a second ends at once with exit code 1. Once
 * registered, it sets the named event "Forever95 MMTASK ready", for whoever
 * starts it to wait on.
 *
 * INIT starts it in each session; with /start it plays the start-up sound
 * first, and with /exit it plays only the exit sound, to its end, and ends
 * (ADR-391). Neither plays the default sound in their place.
 */

#include "win32.h"

#define SYSCALL_SYSTEM_SOUNDS 0xF043UL
#define SYSTEM_SOUNDS_REGISTER 0UL
#define SYSTEM_SOUNDS_WAIT 1UL
#define SYSTEM_SOUNDS_OK 0UL
#define READY_EVENT "Forever95 MMTASK ready"
#define SND_ASYNC 0x0001UL
#define SND_NODEFAULT 0x0002UL
#define SND_ALIAS 0x00010000UL

/* MessageBeep's kinds, as MB_ICON* names them. */
#define KIND_HAND 0x10UL
#define KIND_QUESTION 0x20UL
#define KIND_EXCLAMATION 0x30UL
#define KIND_ASTERISK 0x40UL

__declspec(dllimport) BOOL WINAPI PlaySoundA(const char *pszSound, HINSTANCE hmod,
                                             DWORD fdwSound);

/* Whether @p word is one of the words after the program's name on its command line. */
static BOOL has_word(const char *word)
{
    const char *line = GetCommandLineA();

    for (const char *at = line; *at != '\0'; at++) {
        const char *a = at;
        const char *b = word;

        if (at == line || at[-1] != ' ') {
            continue;
        }
        while (*b != '\0' && *a == *b) {
            a++;
            b++;
        }
        if (*b == '\0' && (*a == '\0' || *a == ' ')) {
            return TRUE;
        }
    }

    return FALSE;
}

static DWORD sounds_call(DWORD operation, DWORD *value)
{
    DWORD id = SYSCALL_SYSTEM_SOUNDS;
    DWORD op = operation;
    DWORD out = 0;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(op), "+d"(out) : : "memory");
    if (value != 0) {
        *value = out;
    }

    return id;
}

/*
 * The scheme's event for a kind: an icon's own, the default for the rest,
 * MB_OK, -1 and Beep among them (PROVISIONAL until A1).
 */
static const char *event_of(DWORD kind)
{
    switch (kind) {
    case KIND_HAND:
        return "SystemHand";
    case KIND_QUESTION:
        return "SystemQuestion";
    case KIND_EXCLAMATION:
        return "SystemExclamation";
    case KIND_ASTERISK:
        return "SystemAsterisk";
    default:
        return ".Default";
    }
}

void mainCRTStartup(void)
{
    HANDLE ready;
    DWORD kind;

    if (has_word("/exit")) {
        PlaySoundA("SystemExit", 0, SND_ALIAS | SND_NODEFAULT);
        ExitProcess(0);
    }
    if (sounds_call(SYSTEM_SOUNDS_REGISTER, 0) != SYSTEM_SOUNDS_OK) {
        ExitProcess(1);
    }
    /* Kept open for the helper's life, so the event stays for whoever opens it later. */
    ready = CreateEventA(0, TRUE, FALSE, READY_EVENT);
    if (ready != 0) {
        SetEvent(ready);
    }
    if (has_word("/start")) {
        PlaySoundA("SystemStart", 0, SND_ALIAS | SND_ASYNC | SND_NODEFAULT);
    }
    while (sounds_call(SYSTEM_SOUNDS_WAIT, &kind) == SYSTEM_SOUNDS_OK) {
        PlaySoundA(event_of(kind), 0, SND_ALIAS | SND_ASYNC);
    }
    ExitProcess(0);
}
