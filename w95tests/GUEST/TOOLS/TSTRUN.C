/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links a normal C runtime.
 */

/* TSTRUN: the automatic runner. It reads a list, launches each fixture with
 * its output captured to a file and its input fed from a file, waits with a
 * timeout, and writes one deterministic summary line per test.
 * TSTRUNW is the same source built as a Windows program (TSTRUN_GUI): no
 * console window and no taskbar button, for runs whose pictures must show
 * only Windows 95's own desktop. WIN.INI's run= line starts it with no
 * arguments, so it then takes them from TSTRUNW.TXT in the suite's root
 * (HOST/PRUNE.SH runlist writes it). */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <stdio.h>
#include <string.h>

#define TIMEOUT_MS 60000

static char root[MAX_PATH];

/* Derive the W95T root from this executable's path: strip OUT\BIN\TSTRUN.EXE. */
static void find_root(void)
{
    DWORD length = GetModuleFileNameA(NULL, root, sizeof(root));
    int slashes = 0;

    while (length > 0) {
        length--;
        if (root[length] == '\\') {
            slashes++;
            if (slashes == 3) {
                root[length] = '\0';
                return;
            }
        }
    }
    root[0] = '.';
    root[1] = '\0';
}

static HANDLE open_output(const char *path)
{
    SECURITY_ATTRIBUTES security;

    security.nLength = sizeof(security);
    security.lpSecurityDescriptor = NULL;
    security.bInheritHandle = TRUE;
    return CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, &security, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
}

static HANDLE open_input(const char *path)
{
    SECURITY_ATTRIBUTES security;

    security.nLength = sizeof(security);
    security.lpSecurityDescriptor = NULL;
    security.bInheritHandle = TRUE;
    return CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, &security, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
}

/* Does the captured output contain "W95T|<id>|PASS"? */
static int output_has_pass(const char *path, const char *id)
{
    FILE *file = fopen(path, "rb");
    char needle[80];
    char line[1024];
    int found = 0;

    if (file == NULL) {
        return 0;
    }
    sprintf(needle, "W95T|%.40s|PASS", id);
    while (fgets(line, sizeof(line), file) != NULL) {
        if (strstr(line, needle) != NULL) {
            found = 1;
        }
    }
    fclose(file);
    return found;
}

/* Each line goes into the summary as its test ends, the file closed again, so
 * a test that hangs the machine loses only its own line: the sixth run lost
 * them all when a probe hung Windows 95 before the summary was written. */
static void summary_add(const char *path, const char *text)
{
    FILE *summary = fopen(path, "a");

    if (summary != NULL) {
        fputs(text, summary);
        fclose(summary);
    }
    fputs(text, stdout);
}

#ifdef TSTRUN_GUI
static char tstrunw_words[3][MAX_PATH];
static char *tstrunw_argv[4];

/* The list, the output directory and the summary, from TSTRUNW.TXT's first line; 0 if absent. */
static int tstrunw_arguments(char ***argv)
{
    char path[MAX_PATH];
    char line[3 * MAX_PATH];
    FILE *file;
    int words;

    sprintf(path, "%s\\TSTRUNW.TXT", root);
    file = fopen(path, "r");
    if (file == NULL) {
        return 0;
    }
    words = 0;
    if (fgets(line, sizeof(line), file) != NULL) {
        words = sscanf(line, "%259s %259s %259s", tstrunw_words[0], tstrunw_words[1],
                       tstrunw_words[2]);
    }
    fclose(file);
    if (words != 3) {
        return 0;
    }
    tstrunw_argv[0] = "TSTRUNW";
    tstrunw_argv[1] = tstrunw_words[0];
    tstrunw_argv[2] = tstrunw_words[1];
    tstrunw_argv[3] = tstrunw_words[2];
    *argv = tstrunw_argv;
    return 4;
}
#endif

int main(int argc, char **argv)
{
    char list_path[MAX_PATH];
    char out_dir[MAX_PATH];
    char summary_path[MAX_PATH];
    char capture_path[MAX_PATH];
    char hang_path[MAX_PATH];
    char input_path[MAX_PATH];
    FILE *list;
    FILE *summary;
    char line[1024];
    char verdict[160];
    int total = 0;
    int passed = 0;

    find_root();
#ifdef TSTRUN_GUI
    if (argc < 4) {
        argc = tstrunw_arguments(&argv);
    }
    if (argc < 4) {
        MessageBoxA(NULL, "usage: TSTRUNW <list> <outdir> <summary>, or TSTRUNW.TXT", "TSTRUNW",
                    MB_OK);
        return 3;
    }
#endif
    if (argc < 4) {
        printf("usage: TSTRUN <list> <outdir> <summary>\n");
        return 3;
    }
    SetCurrentDirectory(root);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);

    sprintf(list_path, "%s\\%s", root, argv[1]);
    sprintf(out_dir, "%s\\%s", root, argv[2]);
    sprintf(summary_path, "%s\\%s", root, argv[3]);
    CreateDirectoryA(out_dir, NULL);

    list = fopen(list_path, "r");
    if (list == NULL) {
        printf("TSTRUN: cannot open %s\n", list_path);
        return 3;
    }
    summary = fopen(summary_path, "w");
    if (summary == NULL) {
        fclose(list);
        return 3;
    }
    fclose(summary);

    while (fgets(line, sizeof(line), list) != NULL) {
        char id[64];
        char mode[16];
        char input[MAX_PATH];
        char command[512];
        char full_command[1024];
        char module_path[MAX_PATH];
        int split;
        long expected = 0;
        int consumed = 0;
        STARTUPINFOA startup;
        PROCESS_INFORMATION process;
        HANDLE out_handle;
        HANDLE in_handle;
        DWORD wait_result;
        DWORD exit_code = 0xFFFFFFFF;
        int line_ok = 1;
        int timed_out = 0;
        int launched;

        if (line[0] == ';' || line[0] == '\n' || line[0] == '\r' || line[0] == '\0') {
            continue;
        }
        if (sscanf(line, "%63s %ld %15s %259s %n", id, &expected, mode, input, &consumed) < 4) {
            continue;
        }
        strncpy(command, line + consumed, sizeof(command) - 1);
        command[sizeof(command) - 1] = '\0';
        {
            /* Trim the trailing newline from the command tail. */
            int last = (int) strlen(command);

            while (last > 0 && (command[last - 1] == '\n' || command[last - 1] == '\r')) {
                command[--last] = '\0';
            }
        }

        sprintf(capture_path, "%s\\%s.TXT", out_dir, id);
        sprintf(hang_path, "%s\\%s.HNG", out_dir, id);
        out_handle = open_output(capture_path);
        if (strcmp(input, "-") == 0) {
            in_handle = open_input("NUL");
        } else {
            sprintf(input_path, "%s\\%s", root, input);
            in_handle = open_input(input_path);
        }

        startup.cb = sizeof(startup);
        startup.lpReserved = NULL;
        startup.lpDesktop = NULL;
        startup.lpTitle = NULL;
        startup.dwX = 0;
        startup.dwY = 0;
        startup.dwXSize = 0;
        startup.dwYSize = 0;
        startup.dwXCountChars = 0;
        startup.dwYCountChars = 0;
        startup.dwFillAttribute = 0;
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.wShowWindow = SW_SHOWNORMAL;
        startup.cbReserved2 = 0;
        startup.lpReserved2 = NULL;
        startup.hStdInput = in_handle;
        startup.hStdOutput = out_handle;
        startup.hStdError = out_handle;

        sprintf(full_command, "%s\\%s", root, command);
        strncpy(module_path, full_command, sizeof(module_path) - 1);
        module_path[sizeof(module_path) - 1] = '\0';
        split = 0;
        while (module_path[split] != '\0' && module_path[split] != ' ') {
            split++;
        }
        module_path[split] = '\0';
        launched = CreateProcessA(module_path, full_command, NULL, NULL, TRUE, 0, NULL, root,
                                  &startup, &process);
        total++;
        if (!launched) {
            DWORD error = GetLastError();

            sprintf(verdict, "%s FAIL createprocess=0 error=%lu\n", id, (unsigned long) error);
            summary_add(summary_path, verdict);
            if (out_handle != INVALID_HANDLE_VALUE) {
                CloseHandle(out_handle);
            }
            if (in_handle != INVALID_HANDLE_VALUE) {
                CloseHandle(in_handle);
            }
            continue;
        }

        wait_result = WaitForSingleObject(process.hProcess, TIMEOUT_MS);
        if (wait_result == WAIT_TIMEOUT) {
            FILE *hang = fopen(hang_path, "w");

            timed_out = 1;
            TerminateProcess(process.hProcess, 258);
            WaitForSingleObject(process.hProcess, 5000);
            if (hang != NULL) {
                fprintf(hang, "%s timed out\n", id);
                fclose(hang);
            }
        }
        GetExitCodeProcess(process.hProcess, &exit_code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        if (out_handle != INVALID_HANDLE_VALUE) {
            CloseHandle(out_handle);
        }
        if (in_handle != INVALID_HANDLE_VALUE) {
            CloseHandle(in_handle);
        }

        if (strcmp(mode, "LINE") == 0) {
            line_ok = output_has_pass(capture_path, id);
        }

        if (!timed_out && (long) exit_code == expected && line_ok) {
            sprintf(verdict, "%s PASS exit=%ld\n", id, (long) exit_code);
            passed++;
        } else {
            sprintf(verdict, "%s FAIL exit=%ld expect=%ld line=%d timeout=%d\n", id,
                    (long) exit_code, expected, line_ok, timed_out);
        }
        summary_add(summary_path, verdict);
    }

    sprintf(verdict, "TSTRUN TOTAL passed=%d of=%d\n", passed, total);
    summary_add(summary_path, verdict);
    fclose(list);
#ifdef TSTRUN_GUI
    /* TSTRUNW runs with no console window (Explorer's captures, run 9); the box tells the
     * screen, and whoever drives the guest, that the list has run. */
    MessageBoxA(NULL, verdict, "TSTRUNW", MB_OK);
#endif
    return passed == total ? 0 : 1;
}
