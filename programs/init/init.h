/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#ifndef _INIT_H_
#define _INIT_H_

#include "win32.h"

/* The longest line init says, its terminator included. */
#define INIT_LINE_SIZE 128

/*
 * The calls only init may make (ADR-174), which no Windows export gives:
 * the kernel log, read and written, and the end of every other process.
 */

/**
 * @brief Wait for what the kernel logged since the last read, and copy it
 *
 * @return Bytes copied into @p buffer, at most @p size
 */
DWORD init_log_read(char *buffer, DWORD size);

/**
 * @brief Add a line to the kernel log, which sends it out as "INIT: " and the text
 */
void init_log_write(const char *text, DWORD length);

void init_log_write_text(const char *text);

/**
 * @brief End every process but init
 */
void init_end_others(void);

/* How the shell's session ended, as the kernel answers (ADR-203). */
#define INIT_SESSION_NOT_ENDED 0UL
#define INIT_SESSION_LOG_OFF 1UL
#define INIT_SESSION_SHUT_DOWN 2UL
#define INIT_SESSION_RESTART 3UL
/* Restart into the DOS that F95 started the kernel from (ADR-450). */
#define INIT_SESSION_RESTART_DOS 4UL

/**
 * @brief How ExitWindowsEx ended the session since init last asked, or
 *        INIT_SESSION_NOT_ENDED when the shell ended by itself
 */
DWORD init_session_end(void);

/**
 * @brief Mount the drive a server offers as @p letter, and wait for the answer (ADR-183)
 *
 * @return 0 once it is mounted, ERROR_INVALID_DRIVE when no server offers
 * it, or the error the mount met
 */
DWORD init_mount(char letter);

/**
 * @brief Unmount a drive, everything open on it closed and written first (ADR-183)
 *
 * @return As init_mount's
 */
DWORD init_unmount(char letter);

/**
 * @brief Wait until a component of the boot's list ends after it was ready (ADR-184)
 *
 * @return Its name's length, copied into @p name, or 0 once the machine shuts down
 */
DWORD init_wait_end(char *name, DWORD size);

/**
 * @brief Start a component of the boot's list again, with every one that calls it (ADR-184)
 *
 * @return 0 once each is ready; 1 for a name the list lacks, 2 for one that
 * could not start or ended first, 3 for one not ready in time
 */
DWORD init_restart(const char *name);

/**
 * @brief Copy the registry into @p buffer as records when they fit (ADR-192)
 *
 * @return The bytes they take, or 0 when the buffer could not be written;
 *         the registry's generation then at @p generation_out
 */
DWORD init_registry_snapshot(void *buffer, DWORD size, DWORD *generation_out);

/* The bit an answer of init_registry_wait sets when RegFlushKey asked for a write. */
#define INIT_REGISTRY_FLUSH_ASKED 0x80000000UL

/**
 * @brief Wait until the registry's generation is not @p saved, or a flush is
 *        asked (ADR-192)
 *
 * @return The generation, INIT_REGISTRY_FLUSH_ASKED set for a flush; 0 once
 *         the machine shuts down
 */
DWORD init_registry_wait(DWORD saved);

/* What init's questions read keys under: the console's modes before. */
typedef struct
{
    BOOL console;
    DWORD mode;
} InitKeys;

/**
 * @brief Read keys one at a time from now on, with the console's line editing and echo off
 */
void keys_begin(HANDLE input, InitKeys *keys);

/**
 * @brief The next key, upper case; FALSE when there is nothing more to read
 */
BOOL keys_next(HANDLE input, char *key);

/**
 * @brief The console's modes as they were before keys_begin
 */
void keys_end(HANDLE input, const InitKeys *keys);

/**
 * @brief Mount every drive a server offers, asking what to do about one that
 *        fails, or going on without it when nobody @p may_ask
 *
 * @return FALSE when the answer was to shut down
 */
BOOL mount_drives(HANDLE input, BOOL may_ask);

/**
 * @brief Whether init has a drive mounted, or has noticed that it is
 */
BOOL drive_mounted(char letter);

/**
 * @brief Count in the drives mount_drives went on without that are mounted since
 */
void notice_drives(void);

/**
 * @brief Unmount every drive mount_drives mounted or notice_drives counted in
 */
void unmount_drives(void);

/**
 * @brief Mount the same drives again, once their server has started again
 */
void remount_drives(void);

/**
 * @brief Start the thread that hears of the boot's components ending and starts them again
 */
void supervise_start(void);

/**
 * @brief init_restart, for one of init's threads at a time; after supervise_start()
 */
DWORD restart_component(const char *name);

/** The network's process, as the boot's start list names it. */
#define NETWORK_COMPONENT "tcpip"

/**
 * @brief Tell the network what was typed in for it (ADR-714); where the boot
 *        left none, start one for this PC alone once a program wants it (ADR-706)
 */
void network_start(void);

/**
 * @brief Tell a network that has just started what was typed in for it
 */
void network_configure(void);

/**
 * @brief Load the registry kept on C:, when C: is mounted and has a
 *        C:\WINDOWS, and keep it there from now on (ADR-192)
 */
void keep_start(void);

/**
 * @brief Write the registry kept on C: a last time before the shut down;
 *        nothing is written after it
 */
void keep_shut_down(void);

/**
 * @brief Show the kernel log in init's console, when its output is one, and
 *        wait for the console's window to be shown
 *
 * Without a console, as in a kernel with no window system, the log already
 * goes out on the serial line and there is nothing to show it on.
 */
void log_view_start(void);

/**
 * @brief Open a console in place of the hidden one the boot gave init, and
 *        show the kernel log in it from the boot's first line; its window
 *        comes up later (ADR-800)
 *
 * @return FALSE where no console can be opened; TRUE for one shown already
 */
BOOL log_view_open(void);

/**
 * @brief Whether the kernel log's console has its window on the screen
 */
BOOL log_view_shown(void);

/**
 * @brief Wait, some seconds at most, until it has
 */
void log_view_wait(void);

/**
 * @brief The console's window once it is shown, or 0 when there is none
 */
HWND log_view_window(void);

/**
 * @brief Show the boot window with a bar of @p steps steps, where the boot
 *        hides init's console (ADR-800)
 *
 * Where it does not, and while the messages are on the screen, no window is
 * shown, and the calls below do nothing. Where the window cannot be made, the
 * messages are opened.
 *
 * @param least How many milliseconds a step stays before the next one at
 *        least: progress_step waits for what is left of them
 */
void progress_open(DWORD steps, DWORD least);

/**
 * @brief Whether the boot hides init's console, so that init asks in boxes
 */
BOOL progress_wanted(void);

/**
 * @brief The next step begins, called @p line; the bar has those before it as done
 */
void progress_step(const char *line);

/**
 * @brief The step that has begun goes on as @p line
 */
void progress_line(const char *line);

/**
 * @brief The step's trouble, for as long as a box asks what to do about it
 */
void progress_failed(const char *line);

/**
 * @brief The boot window, to own a box of init's, or 0
 */
HWND progress_window(void);

/**
 * @brief Close the window, now or, for a shell that is not up yet, once
 *        another window has the foreground
 */
void progress_leave(BOOL shell_is_up);

/**
 * @brief Wait, a second at most, until the window shows the line it has
 */
void progress_settle(void);

/**
 * @brief Ask, in a dialog box over the console's window, about a drive init could not mount
 *
 * @return 'R' to try it again, 'C' to go on without it, 'S' to shut down, or 0
 * where no dialog can be shown, as without a window system
 */
char dialog_ask_mount(char letter, DWORD error);

/**
 * @brief Ask, in a dialog box, what comes after a shell that ended by itself,
 *        or without one, as @p text says
 *
 * @param restart Whether there is a shell to start again
 * @return 'R' to start it again, 'M' to see the messages, which is no answer
 * where they are on the screen, 'S' to shut down, or 0 where no dialog can be shown
 */
char dialog_ask_shell(const char *text, BOOL restart);

/**
 * @brief Cover the screen with one line saying that the computer can be turned
 *        off, where there is a window system
 */
void farewell_show(void);

/* Text without a C runtime. */
DWORD text_append(char *line, DWORD length, const char *text);
DWORD text_append_decimal(char *line, DWORD length, DWORD value);
void text_copy(char *out, const char *text, DWORD size);

#endif
