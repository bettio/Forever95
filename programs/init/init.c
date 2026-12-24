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
 * INIT.EXE, the first program the runtime kernel starts when the boot holds
 * it (ADR-174). It mounts the drives the boot's servers offer (ADR-183),
 * starts again any of the boot's components that ends (ADR-184), has a network
 * ready for a program that wants one where there is no card (ADR-706), starts the
 * shell SYSTEM.INI names, as Windows 95 started the one in its [boot]
 * section, says when the shell ends and how, and asks whether to start it
 * again or shut down, unless the shell's session was ended by ExitWindowsEx,
 * which has said which (ADR-203).
 *
 * Everything it says goes into the kernel log, which is also what its console
 * shows: one record, in one order, on the screen and on the serial line. The
 * console is there when the boot asks for the messages, or Esc does; what a
 * boot shows otherwise is a window with the step init is at (ADR-800).
 */

#include "init.h"

/* What SYSTEM.INI's shell= may hold, a command line. */
#define SHELL_SIZE 128

/*
 * MS-DOS mode's mark, beside F95's files: F95 deletes it after the restart
 * and gives DOS's prompt before it starts Forever95 again (ADR-450).
 */
#define DOS_MARK "C:\\WINDOWS\\SYSTEM\\F95\\MSDOS.TAG"
#define DOS_MARK_TEXT "Forever95 restarted this computer in MS-DOS mode.\r\n"

/* Room for a number of the Mouse key's, as text. */
#define MOUSE_TEXT_SIZE 16

/* The boot window's steps: the drives, the settings, the screen and the shell. */
#define BOOT_STEPS 4U
/*
 * How long each of them stays before the next one at least, in milliseconds: a
 * PC that starts in a fraction of a second would only flash the window. The
 * shell starts at most three times as much later for it.
 */
#define BOOT_STEP_LEAST 250U
/* A shut down's: the settings, the drives and the end; a session's end comes before. */
#define SHUT_DOWN_STEPS 3U

/* An answer to the question, from the keyboard or from STDIN.TXT. */
#define ANSWER_RESTART 'R'
#define ANSWER_SHUT_DOWN 'S'
/* To see the log first, in a box alone. */
#define ANSWER_MESSAGES 'M'

void mainCRTStartup(void);

/* The program's name, the command line's first word, for what init says of it. */
static void program_name(const char *command_line, char *name, DWORD size)
{
    DWORD length = 0;

    while (command_line[length] != '\0' && command_line[length] != ' ' && length + 1 < size) {
        name[length] = command_line[length];
        length++;
    }
    name[length] = '\0';
}

/* What became of the shell, as the log has it and as the question's box says it. */
static char shell_end[INIT_LINE_SIZE];

static void say_shell_end(const char *name, const char *middle, DWORD number)
{
    DWORD length = 0;

    length = text_append(shell_end, length, name);
    length = text_append(shell_end, length, middle);
    length = text_append_decimal(shell_end, length, number);
    init_log_write(shell_end, length);
    text_append(shell_end, length, ".");
}

static void say(const char *before, const char *name, const char *after)
{
    char line[INIT_LINE_SIZE];
    DWORD length = 0;

    length = text_append(line, length, before);
    length = text_append(line, length, name);
    length = text_append(line, length, after);
    init_log_write(line, length);
}

/*
 * The longest a shell is waited for to wait for input before MMTASK.EXE
 * starts anyway, and the longest the exit sound is waited for.
 */
#define SHELL_IDLE_MILLISECONDS 30000U
#define EXIT_SOUND_MILLISECONDS 10000U

typedef DWORD(WINAPI *WaitForInputIdleProcedure)(HANDLE hProcess, DWORD dwMilliseconds);

/*
 * Starts MMTASK.EXE with @p command_line, saying so once it has; its
 * process, or 0 where none starts.
 */
static HANDLE start_mmtask(char *command_line)
{
    /* Static, so it starts zeroed without a C runtime to zero it. */
    static STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    char shown[SHELL_SIZE];

    /* CreateProcessA may write into the command line it is given. */
    text_copy(shown, command_line, sizeof(shown));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command_line, 0, 0, FALSE, 0, 0, 0, &startup, &started)) {
        return 0;
    }
    CloseHandle(started.hThread);
    say("started ", shown, "");

    return started.hProcess;
}

/*
 * The boot window goes once the shell waits for input. A shell that has not in
 * time may still be starting, so the window stays until something else is in
 * front of it. A boot without USER32 has no window and does not wait.
 */
static void wait_for_shell(HANDLE shell)
{
    HINSTANCE user32 = LoadLibraryA("USER32.DLL");
    WaitForInputIdleProcedure wait =
        user32 != 0 ? (WaitForInputIdleProcedure) GetProcAddress(user32, "WaitForInputIdle") : 0;

    progress_leave(wait == 0 || wait(shell, SHELL_IDLE_MILLISECONDS) != WAIT_TIMEOUT);
}

/*
 * MMTASK.EXE, the system sounds' helper (ADR-390), started in each session
 * once its shell waits for input, as the session's end ends it with every
 * other program; the first session's plays the start-up sound (ADR-391). A
 * boot without it, as every serial one, has no system sounds.
 */
static void session_sounds(void)
{
    static char first[] = "MMTASK.EXE /start";
    static char later[] = "MMTASK.EXE";
    static BOOL started_once;
    HANDLE helper;

    helper = start_mmtask(started_once ? later : first);
    started_once = TRUE;
    if (helper != 0) {
        CloseHandle(helper);
    }
}

/*
 * The exit sound, played to its end by an MMTASK.EXE of its own before the
 * machine goes down, the session's having ended with it (ADR-391). One that
 * has not ended in time is said, since every session's end waits for it.
 */
static void exit_sound(void)
{
    static char command_line[] = "MMTASK.EXE /exit";
    HANDLE helper;

    progress_open(SHUT_DOWN_STEPS + 1U, 0);
    progress_step("Ending your session");
    helper = start_mmtask(command_line);

    if (helper != 0) {
        if (WaitForSingleObject(helper, EXIT_SOUND_MILLISECONDS) == WAIT_TIMEOUT) {
            init_log_write_text("MMTASK.EXE /exit had not ended in time");
        }
        CloseHandle(helper);
    }
}

/* What the boot window says of the shell: by what it brings, where that is known. */
static void show_shell_step(const char *name, BOOL setup)
{
    char line[INIT_LINE_SIZE];

    if (setup) {
        progress_step("Starting Setup");
    } else if (lstrcmpiA(name, "SHELL.EXE") == 0) {
        progress_step("Starting the desktop");
    } else {
        text_append(line, text_append(line, 0, "Starting "), name);
        progress_step(line);
    }
}

/* Starts the shell and waits for it to end. */
static void run_shell(char *command_line)
{
    /* Static, so it starts zeroed without a C runtime to zero it. */
    static STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    char name[SHELL_SIZE];
    DWORD code = 0;

    program_name(command_line, name, sizeof(name));
    startup.cb = sizeof(startup);
    say("starting ", name, "");
    /* A console program has a window of its own: init's shows the log. */
    if (!CreateProcessA(0, command_line, 0, 0, FALSE, CREATE_NEW_CONSOLE, 0, 0, &startup,
                        &started)) {
        say_shell_end(name, " could not start, error ", GetLastError());
        return;
    }
    CloseHandle(started.hThread);
    wait_for_shell(started.hProcess);
    session_sounds();
    WaitForSingleObject(started.hProcess, INFINITE);
    GetExitCodeProcess(started.hProcess, &code);
    CloseHandle(started.hProcess);
    say_shell_end(name, " ended, exit code ", code);
}

typedef BOOL(WINAPI *SystemParametersInfoAProcedure)(UINT uiAction, UINT uiParam, void *pvParam,
                                                     UINT fWinIni);
typedef LONG(WINAPI *ChangeDisplaySettingsAProcedure)(void *lpDevMode, DWORD dwFlags);

/*
 * The screen's mode the last session kept, the Resolution of
 * HKEY_CURRENT_CONFIG\Display\Settings, made again before the wallpaper and
 * the shell, as Windows 95 starts in it (ADR-405): ChangeDisplaySettingsA
 * with no mode asks for the kept one. One the display cannot show leaves the
 * boot's, and the log says so. A boot without USER32 has no screen to set.
 */
static void restore_mode(void)
{
    static char resolution[MAX_PATH];
    DWORD size = sizeof(resolution);
    DWORD type = 0;
    HKEY key;
    HINSTANCE user32;
    ChangeDisplaySettingsAProcedure change;

    if (RegOpenKeyA(HKEY_CURRENT_CONFIG, "Display\\Settings", &key) != ERROR_SUCCESS) {
        return;
    }

    LONG found = RegQueryValueExA(key, "Resolution", 0, &type, (BYTE *) resolution, &size);

    RegCloseKey(key);
    if (found != ERROR_SUCCESS || type != REG_SZ || resolution[0] == '\0') {
        return;
    }
    user32 = LoadLibraryA("USER32.DLL");
    change =
        user32 != 0
            ? (ChangeDisplaySettingsAProcedure) GetProcAddress(user32, "ChangeDisplaySettingsA")
            : 0;
    if (change == 0) {
        return;
    }
    if (change(0, 0) == 0) {
        say("the screen is ", resolution, ", as kept");
    } else {
        say("the kept screen of ", resolution, " cannot be shown");
    }
}

/*
 * A setting as the last session left it, given back with no flags, so that
 * nothing is written and no window told. A boot without USER32 has none to set.
 */
static void restore_setting(UINT action, UINT number, void *value)
{
    HINSTANCE user32 = LoadLibraryA("USER32.DLL");
    SystemParametersInfoAProcedure set =
        user32 != 0
            ? (SystemParametersInfoAProcedure) GetProcAddress(user32, "SystemParametersInfoA")
            : 0;

    if (set != 0) {
        set(action, number, value, 0);
    }
}

/*
 * The wallpaper the last session left in the Desktop key, set again before
 * the shell starts, as Windows 95 shows it from its start (ADR-254).
 */
static void restore_wallpaper(void)
{
    static char path[MAX_PATH];
    DWORD size = sizeof(path);
    DWORD type = 0;
    HKEY key;

    if (RegCreateKeyA(HKEY_CURRENT_USER, "Control Panel\\Desktop", &key) != ERROR_SUCCESS) {
        return;
    }

    LONG found = RegQueryValueExA(key, "Wallpaper", 0, &type, (BYTE *) path, &size);

    RegCloseKey(key);
    if (found != ERROR_SUCCESS || type != REG_SZ || path[0] == '\0') {
        return;
    }
    restore_setting(SPI_SETDESKWALLPAPER, 0, path);
}

/*
 * A number a key holds as text, or @p missing when it holds none by
 * @p name: digits up to anything else, after spaces and a sign (PROVISIONAL:
 * no run has given Windows 95 anything but digits).
 */
static int kept_number(HKEY key, const char *name, int missing)
{
    char text[MOUSE_TEXT_SIZE];
    DWORD size = sizeof(text);
    DWORD type = 0;
    DWORD at = 0;
    BOOL below = FALSE;
    int number = 0;

    if (RegQueryValueExA(key, name, 0, &type, (BYTE *) text, &size) != ERROR_SUCCESS ||
        type != REG_SZ) {
        return missing;
    }
    while (at < size && text[at] == ' ') {
        at++;
    }
    if (at < size && (text[at] == '-' || text[at] == '+')) {
        below = text[at] == '-';
        at++;
    }
    for (; at < size && text[at] >= '0' && text[at] <= '9'; at++) {
        number = number * 10 + (text[at] - '0');
    }

    return below ? -number : number;
}

/*
 * How far a quick move takes the pointer, as the last session left it in the
 * Mouse key, in force from this one's start: each value alone has Windows
 * 95's own in place of a missing one, and only speed 2 has a use for the
 * second threshold, which is 0 for any other (Q112RD1, Q112RD2). With no key,
 * USER32 starts at that setting by itself.
 */
static void restore_mouse(void)
{
    int setting[3];
    HKEY key;

    if (RegOpenKeyA(HKEY_CURRENT_USER, "Control Panel\\Mouse", &key) != ERROR_SUCCESS) {
        return;
    }
    setting[2] = kept_number(key, "MouseSpeed", 1);
    setting[0] = kept_number(key, "MouseThreshold1", 2);
    setting[1] = setting[2] == 2 ? kept_number(key, "MouseThreshold2", 10) : 0;
    RegCloseKey(key);
    restore_setting(SPI_SETMOUSE, 0, setting);
}

/*
 * How many lines a notch of the wheel scrolls, as the last session left it in
 * the Desktop key, a page as -1. With none there USER32 has its own number.
 * Introduced in Windows NT 4.0; not in Windows 95.
 */
static void restore_wheel(void)
{
    static const char name[] = "WheelScrollLines";
    HKEY key;

    if (RegOpenKeyA(HKEY_CURRENT_USER, "Control Panel\\Desktop", &key) != ERROR_SUCCESS) {
        return;
    }
    if (RegQueryValueExA(key, name, 0, 0, 0, 0) == ERROR_SUCCESS) {
        restore_setting(SPI_SETWHEELSCROLLLINES, (UINT) kept_number(key, name, 0), 0);
    }
    RegCloseKey(key);
}

/*
 * The desktop's pattern the last session kept in WIN.INI's [Desktop]
 * Pattern=, set again before the shell starts, as its wallpaper is (ADR-406):
 * SPI_SETDESKPATTERN with no string reads it there. With none kept, nothing
 * is set, and the desktop is not drawn again for it.
 */
static void restore_pattern(void)
{
    static char pattern[MAX_PATH];

    GetPrivateProfileStringA("Desktop", "Pattern", "", pattern, sizeof(pattern), "WIN.INI");
    if (pattern[0] == '\0' || lstrcmpiA(pattern, "(None)") == 0) {
        return;
    }
    restore_setting(SPI_SETDESKPATTERN, 0, 0);
}

/*
 * One key, S or, when there is a shell to start, R, read with the console's
 * line editing and echo off; any other key is not an answer. With nothing
 * more to read, as when STDIN.TXT runs out, there is nobody left to ask, and
 * that is a shut down.
 */
static char ask(HANDLE input, BOOL restart)
{
    InitKeys keys;
    char key;
    char answer = ANSWER_SHUT_DOWN;

    keys_begin(input, &keys);
    while (keys_next(input, &key)) {
        if (key == ANSWER_RESTART && !restart) {
            init_log_write_text("there is no shell to start again");
            continue;
        }
        if (key == ANSWER_RESTART || key == ANSWER_SHUT_DOWN) {
            answer = key;
            break;
        }
    }
    keys_end(input, &keys);

    return answer;
}

/*
 * The same question in a box, where the console it would be typed into is
 * hidden (ADR-800). The messages can be seen first; the question then stands
 * over their window. Where no box can be shown there is nobody to ask.
 */
static char ask_in_boxes(const char *name, BOOL restart)
{
    char answer;

    /* Whatever the shell came to, it is no step any more. */
    progress_leave(TRUE);
    do {
        answer = dialog_ask_shell(restart ? shell_end : "There is no shell to start.", restart);
        if (answer == ANSWER_MESSAGES && log_view_open()) {
            log_view_wait();
        }
    } while (answer == ANSWER_MESSAGES);
    if (answer == ANSWER_RESTART) {
        say("starting ", name, " again, as asked");
    }

    return answer;
}

/*
 * Without the mark F95 starts Forever95 straight away, so a mark that
 * cannot be written is said, and the machine restarts all the same.
 */
static void leave_dos_mark(void)
{
    HANDLE file =
        CreateFileA(DOS_MARK, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    DWORD written = 0;
    BOOL wrote = FALSE;

    if (file != INVALID_HANDLE_VALUE) {
        wrote = WriteFile(file, DOS_MARK_TEXT, sizeof(DOS_MARK_TEXT) - 1, &written, 0) &&
                written == sizeof(DOS_MARK_TEXT) - 1;
        CloseHandle(file);
    }
    if (!wrote) {
        init_log_write_text("MS-DOS mode's mark could not be written; F95 will start Forever95");
    }
}

/*
 * The registry written a last time, whatever is mounted unmounted, every
 * other process ended, and init ends. Where the machine does not start again
 * by itself, the last screen says that it can be turned off: only then, with
 * the drives written, is that so.
 */
static void shut_down(BOOL restart)
{
    init_log_write_text("shutting down");
    if (progress_window() == 0) {
        progress_open(SHUT_DOWN_STEPS, 0);
    }
    progress_step("Saving your settings");
    notice_drives();
    keep_shut_down();
    progress_step("Writing the drives");
    unmount_drives();
    if (restart) {
        progress_step("Restarting your computer");
        progress_settle();
    } else {
        farewell_show();
    }
    init_end_others();
    ExitProcess(0);
}

void mainCRTStartup(void)
{
    static char shell[SHELL_SIZE];
    static char command_line[SHELL_SIZE];
    char name[SHELL_SIZE];
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    BOOL setup;
    BOOL restart = FALSE;

    /* Init is not to be ended from its own console. */
    SetConsoleCtrlHandler(0, TRUE);
    progress_open(BOOT_STEPS, BOOT_STEP_LEAST);
    log_view_start();
    /*
     * With no drive mounted yet, SYSTEM.INI is the boot's own, whatever a
     * disk's says: the one Setup's CD brings names its wizard (ADR-603).
     */
    GetPrivateProfileStringA("boot", "setup", "", shell, sizeof(shell), "SYSTEM.INI");
    setup = shell[0] != '\0';
    progress_step("Reading the drives");
    if (!mount_drives(input, !setup)) {
        shut_down(FALSE);
    }
    /* The letters after the last drive's were asked for too, and no drive has them. */
    progress_line("Reading the drives");
    progress_step("Reading your settings");
    keep_start();
    supervise_start();
    network_start();
    progress_step("Setting up the screen");
    restore_mode();
    restore_mouse();
    restore_wheel();
    restore_pattern();
    restore_wallpaper();

    if (!setup) {
        GetPrivateProfileStringA("boot", "shell", "", shell, sizeof(shell), "SYSTEM.INI");
    }
    program_name(shell, name, sizeof(name));
    if (name[0] != '\0') {
        show_shell_step(name, setup);
    }

    for (;;) {
        DWORD session = INIT_SESSION_NOT_ENDED;

        if (shell[0] == '\0') {
            init_log_write_text("no shell in SYSTEM.INI's [boot] section");
        } else {
            /* CreateProcessA may write into the command line it is given. */
            text_copy(command_line, shell, sizeof(command_line));
            run_shell(command_line);
            session = init_session_end();
        }

        /*
         * A session ExitWindowsEx ended says what comes next: a log off
         * starts the shell again, a shut down or a restart shuts down, the
         * kernel restarting the machine after (ADR-203).
         */
        if (session == INIT_SESSION_LOG_OFF) {
            say("the session ended; starting ", name, " again");
            continue;
        }
        if (session == INIT_SESSION_RESTART_DOS) {
            init_log_write_text("the session ended to restart in MS-DOS mode");
            /* PROVISIONAL: no run has heard whether Windows 95 plays its exit
             * sound on the way to MS-DOS mode; it is played as at a restart. */
            exit_sound();
            leave_dos_mark();
            restart = TRUE;
            break;
        }
        if (session == INIT_SESSION_SHUT_DOWN || session == INIT_SESSION_RESTART) {
            init_log_write_text(session == INIT_SESSION_RESTART ? "the session ended to restart"
                                                                : "the session ended to shut down");
            exit_sound();
            restart = session == INIT_SESSION_RESTART;
            break;
        }
        if (progress_wanted()) {
            if (ask_in_boxes(name, shell[0] != '\0') != ANSWER_RESTART) {
                break;
            }
            continue;
        }
        if (shell[0] != '\0') {
            say("press R to start ", name, " again, S to shut down");
        } else {
            init_log_write_text("press S to shut down");
        }
        if (ask(input, shell[0] != '\0') != ANSWER_RESTART) {
            break;
        }
    }

    shut_down(restart);
}
