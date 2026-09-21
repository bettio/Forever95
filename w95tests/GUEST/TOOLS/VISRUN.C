/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links a normal C runtime.
 */

/* VISRUN: the visual runner. For each line ID|COMMAND|INSTRUCTIONS it shows the
 * instructions, launches the GUI fixture, waits for it, then asks whether it
 * looked right, and records the answer. */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <stdio.h>
#include <string.h>

static char root[MAX_PATH];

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

static void split(char *line, char *id, char *command, char *instructions)
{
    char *first = strchr(line, '|');
    char *second;

    id[0] = '\0';
    command[0] = '\0';
    instructions[0] = '\0';
    if (first == NULL) {
        return;
    }
    *first = '\0';
    strcpy(id, line);
    second = strchr(first + 1, '|');
    if (second == NULL) {
        strcpy(command, first + 1);
        return;
    }
    *second = '\0';
    strcpy(command, first + 1);
    strcpy(instructions, second + 1);
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR command_line, int show)
{
    char list_path[MAX_PATH];
    char result_path[MAX_PATH];
    FILE *list;
    FILE *results;
    char line[1024];
    const char *list_name = "LISTS\\VISUAL.LST";

    (void) instance;
    (void) previous;
    (void) show;
    find_root();
    SetCurrentDirectory(root);
    if (command_line != NULL && command_line[0] != '\0') {
        list_name = command_line;
    }

    sprintf(list_path, "%s\\%s", root, list_name);
    sprintf(result_path, "%s\\RESULTS\\VIS.TXT", root);
    list = fopen(list_path, "r");
    if (list == NULL) {
        MessageBoxA(NULL, "VISRUN: cannot open the visual list.", "VISRUN", MB_OK);
        return 3;
    }
    results = fopen(result_path, "w");

    while (fgets(line, sizeof(line), list) != NULL) {
        char id[64];
        char command[512];
        char instructions[512];
        char prompt[700];
        char full_command[1024];
        char module_path[MAX_PATH];
        int cut;
        STARTUPINFOA startup;
        PROCESS_INFORMATION process;
        DWORD exit_code = 0xFFFFFFFF;
        int seen;
        int last;

        if (line[0] == ';' || line[0] == '\n' || line[0] == '\r' || line[0] == '\0') {
            continue;
        }
        last = (int) strlen(line);
        while (last > 0 && (line[last - 1] == '\n' || line[last - 1] == '\r')) {
            line[--last] = '\0';
        }
        split(line, id, command, instructions);
        if (id[0] == '\0' || command[0] == '\0') {
            continue;
        }

        sprintf(prompt, "%s\n\n%s\n\nClick OK to run it, Cancel to skip.", id, instructions);
        if (MessageBoxA(NULL, prompt, id, MB_OKCANCEL) != IDOK) {
            if (results != NULL) {
                fprintf(results, "%s skipped\n", id);
            }
            continue;
        }

        ZeroMemory(&startup, sizeof(startup));
        startup.cb = sizeof(startup);
        startup.dwFlags = STARTF_USESHOWWINDOW;
        startup.wShowWindow = SW_SHOWNORMAL;
        sprintf(full_command, "%s\\%s", root, command);
        strncpy(module_path, full_command, sizeof(module_path) - 1);
        module_path[sizeof(module_path) - 1] = '\0';
        cut = 0;
        while (module_path[cut] != '\0' && module_path[cut] != ' ') {
            cut++;
        }
        module_path[cut] = '\0';
        if (!CreateProcessA(module_path, full_command, NULL, NULL, FALSE, 0, NULL, root, &startup,
                            &process)) {
            if (results != NULL) {
                fprintf(results, "%s launch_failed error=%lu\n", id,
                        (unsigned long) GetLastError());
            }
            continue;
        }
        WaitForSingleObject(process.hProcess, INFINITE);
        GetExitCodeProcess(process.hProcess, &exit_code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);

        seen = MessageBoxA(NULL, "Did the window look as described?", id, MB_YESNO) == IDYES;
        if (results != NULL) {
            fprintf(results, "%s exit=%ld seen=%s\n", id, (long) exit_code, seen ? "YES" : "NO");
        }
    }

    if (results != NULL) {
        fclose(results);
    }
    fclose(list);
    MessageBoxA(NULL, "Visual run complete. Results are in RESULTS\\VIS.TXT.", "VISRUN", MB_OK);
    return 0;
}
