/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The drives the boot's servers offer, mounted by init before the shell
 * starts (ADR-183): each letter in turn, and a drive that cannot be mounted
 * asked about, in a dialog box or in the console, to try again, to go on
 * without it, or to shut down. Setup's own CD starts with a disk that may be
 * empty, so its boot asks nothing (ADR-603). Whatever was mounted, by init or
 * since, is unmounted again at shut down, so nothing a server holds is lost
 * with the machine.
 */

#include "init.h"

#define ANSWER_RETRY 'R'
#define ANSWER_CONTINUE 'C'
#define ANSWER_SHUT_DOWN 'S'

/* A letter no server offers. */
#define ERROR_INVALID_DRIVE 15UL

#define DRIVE_LETTERS 26

static BOOL mounted[DRIVE_LETTERS];
/* Drives a server offers that init went on without. */
static BOOL left_out[DRIVE_LETTERS];

/* "C:" and the text after it. */
static void say_drive(char letter, const char *before, const char *after)
{
    char line[INIT_LINE_SIZE];
    char drive[3];
    DWORD length = 0;

    drive[0] = letter;
    drive[1] = ':';
    drive[2] = '\0';
    length = text_append(line, length, before);
    length = text_append(line, length, drive);
    length = text_append(line, length, after);
    init_log_write(line, length);
}

static void say_drive_error(char letter, const char *after, DWORD error)
{
    char line[INIT_LINE_SIZE];
    char drive[3];
    DWORD length = 0;

    drive[0] = letter;
    drive[1] = ':';
    drive[2] = '\0';
    length = text_append(line, length, drive);
    length = text_append(line, length, after);
    length = text_append_decimal(line, length, error);
    init_log_write(line, length);
}

/*
 * In a dialog box where there is a window system; otherwise one key, R, C or
 * S, any other not an answer. With nothing more to read there is nobody to
 * ask, and the boot goes on without the drive.
 */
static char ask(HANDLE input, char letter, DWORD error)
{
    InitKeys keys;
    char key;
    char answer = dialog_ask_mount(letter, error);

    if (answer != 0) {
        return answer;
    }
    answer = ANSWER_CONTINUE;
    say_drive(letter, "press R to try ", " again, C to go on without it, S to shut down");
    keys_begin(input, &keys);
    while (keys_next(input, &key)) {
        if (key == ANSWER_RETRY || key == ANSWER_CONTINUE || key == ANSWER_SHUT_DOWN) {
            answer = key;
            break;
        }
    }
    keys_end(input, &keys);

    return answer;
}

/* A drive as the boot window has it: being read, or not to be read. */
static void show_drive(char letter, const char *before, const char *after,
                       void (*show)(const char *line))
{
    char line[INIT_LINE_SIZE];
    char drive[3];

    drive[0] = letter;
    drive[1] = ':';
    drive[2] = '\0';
    text_append(line, text_append(line, text_append(line, 0, before), drive), after);
    show(line);
}

BOOL mount_drives(HANDLE input, BOOL may_ask)
{
    for (char letter = 'A'; letter <= 'Z'; letter++) {
        for (;;) {
            show_drive(letter, "Reading drive ", "", progress_line);

            DWORD error = init_mount(letter);

            if (error == ERROR_INVALID_DRIVE) {
                break;
            }
            if (error == 0) {
                mounted[letter - 'A'] = TRUE;
                say_drive(letter, "", " mounted");
                break;
            }
            say_drive_error(letter, " could not be mounted, error ", error);
            show_drive(letter, "Drive ", " could not be read", progress_failed);

            char answer = may_ask ? ask(input, letter, error) : ANSWER_CONTINUE;

            if (answer == ANSWER_SHUT_DOWN) {
                return FALSE;
            }
            if (answer == ANSWER_CONTINUE) {
                left_out[letter - 'A'] = TRUE;
                say_drive(letter, "going on without ", "");
                break;
            }
            say_drive(letter, "trying ", " again");
        }
    }

    return TRUE;
}

/*
 * A drive init went on without may have a volume since: Setup formats its
 * disk, and the kernel mounts it as the last lock goes (ADR-602). Its server,
 * asked to mount it, answers the same for a drive that is mounted already.
 */
void notice_drives(void)
{
    for (char letter = 'A'; letter <= 'Z'; letter++) {
        if (left_out[letter - 'A'] && init_mount(letter) == 0) {
            left_out[letter - 'A'] = FALSE;
            mounted[letter - 'A'] = TRUE;
            say_drive(letter, "", " mounted since");
        }
    }
}

/* No question now: the shell may be running, and its user is not init's. */
void remount_drives(void)
{
    notice_drives();
    for (char letter = 'A'; letter <= 'Z'; letter++) {
        if (!mounted[letter - 'A']) {
            continue;
        }

        DWORD error = init_mount(letter);

        if (error == 0) {
            say_drive(letter, "", " mounted again");
        } else {
            say_drive_error(letter, " could not be mounted again, error ", error);
        }
    }
}

void unmount_drives(void)
{
    for (char letter = 'A'; letter <= 'Z'; letter++) {
        if (!mounted[letter - 'A']) {
            continue;
        }
        mounted[letter - 'A'] = FALSE;
        show_drive(letter, "Writing drive ", "", progress_line);

        DWORD error = init_unmount(letter);

        /* A drive whose server ended and was not started again has gone already. */
        if (error == 0) {
            say_drive(letter, "", " unmounted");
        } else if (error != ERROR_INVALID_DRIVE) {
            say_drive_error(letter, " could not be unmounted, error ", error);
        }
    }
}

BOOL drive_mounted(char letter)
{
    return letter >= 'A' && letter <= 'Z' && mounted[letter - 'A'];
}
