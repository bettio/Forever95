/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "process_env.h"

#include "codepage.h"
#include "libk.h"
#include "thread.h"
#include "user_startup.h"

/* "C:\" and the boot object's file name: where the executable was, as far as
 * the program can tell. */
#define IMAGE_DIRECTORY "C:\\"

/*
 * NAME=VALUE entries, ASCII, ending in the empty entry that terminates the
 * block. The trailing NUL the compiler adds is that empty entry, so the block
 * ends in two zero bytes without one being written here twice. They are
 * Windows 95's seven, in its order and case, as its 16-bit tasks and DOS
 * boxes read them: a command interpreter and the programs it starts look for
 * PROMPT, COMSPEC and a PATH that holds C:\WINDOWS\COMMAND (ADR-330).
 */
static const char environment_block[] = "TMP=C:\\WINDOWS\\TEMP\0"
                                        "TEMP=C:\\WINDOWS\\TEMP\0"
                                        "PROMPT=$p$g\0"
                                        "winbootdir=C:\\WINDOWS\0"
                                        "PATH=C:\\WINDOWS;C:\\WINDOWS\\COMMAND\0"
                                        "COMSPEC=C:\\WINDOWS\\COMMAND.COM\0"
                                        "windir=C:\\WINDOWS\0";

/*
 * The program is handed pointers to its command line and environment, so both
 * live in its own memory rather than the kernel's: one page of a reservation
 * just below the thread blocks, where lowest-fit placement never reaches, so
 * no DLL, stack or allocation moves for it (ADR-057).
 */
#define PARAMETERS_COMMAND_LINE PROCESS_PARAMETERS_BASE
#define PARAMETERS_ENVIRONMENT (PROCESS_PARAMETERS_BASE + PROCESS_COMMAND_LINE_SIZE)

_Static_assert(PROCESS_PARAMETERS_BASE + PROCESS_PARAMETERS_SIZE == THREAD_TIB_AREA_BASE,
               "the process parameters sit just below the thread blocks");
_Static_assert(sizeof(environment_block) <= PROCESS_ENVIRONMENT_SIZE,
               "the environment fits its part of the page");

/*
 * The startup block is read-only to the program and holds, for each DLL the
 * startup code will call, where its DllMain is (ADR-058).
 */
_Static_assert(USER_STARTUP_BLOCK == PROCESS_PARAMETERS_BASE + VM_PAGE_SIZE,
               "the startup block is the page after the command line");
_Static_assert(USER_STARTUP_BLOCK_SIZE <= VM_PAGE_SIZE, "the startup block fits its page");

bool process_env_set_image(ProcessEnv *env, const char *image_name, const char *arguments)
{
    size_t directory_len = sizeof(IMAGE_DIRECTORY) - 1;
    size_t name_len = strlen(image_name);
    size_t path_len = directory_len + name_len;
    size_t arguments_len = strlen(arguments);

    if (name_len == 0 || path_len >= sizeof(env->image_path) ||
        path_len >= PROCESS_MODULE_LINE_SIZE) {
        return false;
    }
    if (arguments_len != 0 && path_len + 1 + arguments_len >= PROCESS_MODULE_LINE_SIZE) {
        return false;
    }

    memcpy(env->image_path, IMAGE_DIRECTORY, directory_len);
    memcpy(&env->image_path[directory_len], image_name, name_len + 1);

    memcpy(env->command_line, env->image_path, path_len + 1);
    if (arguments_len != 0) {
        env->command_line[path_len] = ' ';
        memcpy(&env->command_line[path_len + 1], arguments, arguments_len + 1);
    }

    return true;
}

bool process_env_set_image_path(ProcessEnv *env, const char *full)
{
    size_t length = strlen(full);

    if (length == 0 || length >= sizeof(env->image_path)) {
        return false;
    }
    memcpy(env->image_path, full, length + 1);

    return true;
}

bool process_env_set_command_line(ProcessEnv *env, const char *command_line)
{
    size_t length = strlen(command_line);

    if (length >= sizeof(env->command_line)) {
        return false;
    }
    memcpy(env->command_line, command_line, length + 1);

    return true;
}

bool process_env_place(const ProcessEnv *env, AddressSpace *space)
{
    uint32_t base;

    if (address_space_reserve(space, PROCESS_PARAMETERS_BASE, PROCESS_PARAMETERS_SIZE,
                              RegionReservation, PAGE_READWRITE, &base) != RegionsOk ||
        address_space_commit(space, base, VM_PAGE_SIZE, PAGE_READWRITE,
                             VmPageWritable | VmPageUser) != RegionsOk ||
        address_space_commit(space, USER_STARTUP_BLOCK, VM_PAGE_SIZE, PAGE_READONLY, VmPageUser) !=
            RegionsOk ||
        address_space_commit(space, PROCESS_COMMAND_LINE_W, VM_PAGE_SIZE, PAGE_READWRITE,
                             VmPageWritable | VmPageUser) != RegionsOk) {
        return false;
    }

    uint16_t *wide = (uint16_t *) (uintptr_t) PROCESS_COMMAND_LINE_W;

    for (uint32_t i = 0; i < sizeof(env->command_line); i++) {
        uint16_t character = 0;

        (void) codepage_to_unicode(CODEPAGE_ANSI, (uint8_t) env->command_line[i], &character);
        wide[i] = character;
        if (env->command_line[i] == '\0') {
            break;
        }
    }

    memcpy((void *) (uintptr_t) PARAMETERS_COMMAND_LINE, env->command_line,
           sizeof(env->command_line));
    memcpy((void *) (uintptr_t) PARAMETERS_ENVIRONMENT, environment_block,
           sizeof(environment_block));

    return true;
}

char *process_env_command_line(void)
{
    return (char *) (uintptr_t) PARAMETERS_COMMAND_LINE;
}

uint16_t *process_env_command_line_w(void)
{
    return (uint16_t *) (uintptr_t) PROCESS_COMMAND_LINE_W;
}

char *process_env_block(void)
{
    return (char *) (uintptr_t) PARAMETERS_ENVIRONMENT;
}

const char *process_env_module_path(const ProcessEnv *env)
{
    return env->image_path;
}

_Static_assert(PROCESS_TITLE + PROCESS_TITLE_SIZE <= PROCESS_COMMAND_LINE_W + VM_PAGE_SIZE,
               "the title fits the page after the UTF-16 command line");

/*
 * What Windows 95 handed Q54PROC's children: the parent's fields as given,
 * the size 68, the title as a copy of the child's own, and no desktop. The
 * size is 68 whatever the parent said (PROVISIONAL: every parent measured
 * said 68). The reserved fields are not passed on (PROVISIONAL: a C runtime's
 * inherited descriptors travel in them, unmeasured).
 */
void process_env_give_start(ProcessEnv *env, const STARTUPINFOA *startup, const char *title,
                            const char *environment, uint32_t environment_size)
{
    env->startup = *startup;
    env->startup.cb = sizeof(env->startup);
    env->startup.lpReserved = NULL;
    env->startup.lpDesktop = NULL;
    env->startup.cbReserved2 = 0;
    env->startup.lpReserved2 = NULL;
    env->startup.lpTitle = NULL;
    env->startup_given = true;

    if (title != NULL) {
        size_t length = strlen(title);

        if (length >= PROCESS_TITLE_SIZE) {
            length = PROCESS_TITLE_SIZE - 1;
        }
        memcpy((void *) (uintptr_t) PROCESS_TITLE, title, length);
        ((char *) (uintptr_t) PROCESS_TITLE)[length] = '\0';
        env->startup.lpTitle = (char *) (uintptr_t) PROCESS_TITLE;
    }

    if (environment_size > PROCESS_ENVIRONMENT_SIZE) {
        environment_size = PROCESS_ENVIRONMENT_SIZE;
    }
    memset((void *) (uintptr_t) PARAMETERS_ENVIRONMENT, 0, PROCESS_ENVIRONMENT_SIZE);
    memcpy((void *) (uintptr_t) PARAMETERS_ENVIRONMENT, environment, environment_size);
}

void process_env_start_hidden(ProcessEnv *env)
{
    env->start_hidden = true;
}

void process_env_startup_info(const ProcessEnv *env, const ProcessHandles *handles,
                              STARTUPINFOA *info)
{
    if (env->startup_given) {
        *info = env->startup;
        return;
    }

    /*
     * Zeroed here rather than left alone: the caller's block is its own
     * memory and may arrive holding anything at all.
     */
    for (size_t offset = 0; offset < sizeof(*info); offset++) {
        ((uint8_t *) info)[offset] = 0;
    }

    info->cb = sizeof(*info);
    info->dwFlags = STARTF_USESTDHANDLES;
    info->hStdInput = handles->input_handle;
    info->hStdOutput = handles->output_handle;
    info->hStdError = handles->error_handle;
    if (env->start_hidden) {
        /* The way to show it is 0 already, which is SW_HIDE. */
        info->dwFlags |= STARTF_USESHOWWINDOW;
    }
}
