/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PROCESS_ENV_H_
#define _PROCESS_ENV_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "abi.h"
#include "address_space.h"
#include "handle_table.h"
#include "vm.h"

/*
 * The reservation holding the command line and environment block, just below
 * the thread blocks at the top of the private arena (ADR-057).
 */
#define PROCESS_PARAMETERS_BASE 0x7FFD0000U
#define PROCESS_PARAMETERS_SIZE 0x00010000U

/*
 * Its first page: the command line at the start, and the environment block in
 * the rest of the page. A program may start another with a command line of
 * up to 1,023 bytes (Q63PROC cmd1000; Q79SHEX's 179-byte line; PROVISIONAL:
 * Windows 95's own longest); one the boot gives keeps ADR-071's 127.
 */
#define PROCESS_COMMAND_LINE_SIZE 1024U
#define PROCESS_MODULE_LINE_SIZE 128U
#define PROCESS_ENVIRONMENT_SIZE (VM_PAGE_SIZE - PROCESS_COMMAND_LINE_SIZE)

/* MAX_PATH: a program started from a drive is named by its full path (ADR-200). */
#define PROCESS_IMAGE_PATH_SIZE 260U

/*
 * Its third page, after the startup block: the command line again in UTF-16,
 * which GetCommandLineW answers on Windows 95 as well.
 */
#define PROCESS_COMMAND_LINE_W (PROCESS_PARAMETERS_BASE + 2U * VM_PAGE_SIZE)

/*
 * The same page, past the UTF-16 command line: the title a parent gave its
 * child in STARTUPINFOA, which GetStartupInfoA's lpTitle points at.
 */
#define PROCESS_TITLE (PROCESS_COMMAND_LINE_W + 2U * PROCESS_COMMAND_LINE_SIZE)
#define PROCESS_TITLE_SIZE 256U

_Static_assert(2U * PROCESS_COMMAND_LINE_SIZE + PROCESS_TITLE_SIZE <= VM_PAGE_SIZE,
               "the UTF-16 command line and the title share their page");

/*
 * What a program is told about where it came from and what it runs with. The
 * command line starts with the module path but is a copy, not the same text:
 * a program is entitled to parse the command line in place, and the
 * executable's own path must not change when it does.
 */
typedef struct ProcessEnv
{
    char image_path[PROCESS_IMAGE_PATH_SIZE];
    char command_line[PROCESS_COMMAND_LINE_SIZE];
    /*
     * What a parent asked its child to start with, which GetStartupInfoA
     * answers; a process the boot started was given none.
     */
    bool startup_given;
    STARTUPINFOA startup;
    /* The boot asked for a program of its own to start with no window shown. */
    bool start_hidden;
} ProcessEnv;

/**
 * @brief Name the executable, "C:\" and its file name, and its command line
 *
 * The command line is the path, then a space and the arguments when there are
 * any, as Windows 95 builds it for a program started by name (ADR-071).
 *
 * @param arguments The program's arguments, possibly empty
 * @return false for an empty name, or a path or command line too long for its
 * buffer, or a command line of PROCESS_MODULE_LINE_SIZE bytes or more
 */
bool process_env_set_image(ProcessEnv *env, const char *image_name, const char *arguments);

/**
 * @brief Replace the command line with one a program gave, as it gave it
 *
 * A program that starts another passes the whole command line, its own
 * quoting of the path included, and the child reads it back unchanged.
 *
 * @return false when it does not fit the bytes the page keeps for it
 */
bool process_env_set_command_line(ProcessEnv *env, const char *command_line);

/**
 * @brief Name the executable by the full path it was loaded from, the command line left alone
 *
 * @return false for an empty path or one longer than MAX_PATH
 */
bool process_env_set_image_path(ProcessEnv *env, const char *full);

/**
 * @brief Reserve the parameters and startup block pages, and fill the first
 *
 * The command line and environment are written through their own addresses,
 * so the space has to be the loaded one. Each process gets fresh copies,
 * which it may change in place.
 *
 * @param space The process's private arena, loaded
 * @return false if the pages could not be had
 */
bool process_env_place(const ProcessEnv *env, AddressSpace *space);

/**
 * @brief Where the command line is, in the program's own memory
 */
char *process_env_command_line(void);

/**
 * @brief The running program's command line in UTF-16, converted from code
 * page 1252 when the process was placed
 */
uint16_t *process_env_command_line_w(void);

/**
 * @brief Where the environment block is, in the program's own memory
 */
char *process_env_block(void);

/**
 * @brief The executable's path, as GetModuleFileNameA reports it
 */
const char *process_env_module_path(const ProcessEnv *env);

/**
 * @brief Give a child what its parent asked it to start with
 *
 * The environment block replaces the one placed, and the title is written in
 * the child's own memory, where its STARTUPINFOA points; so the child's space
 * has to be the loaded one.
 *
 * @param startup The parent's STARTUPINFOA, as it gave it
 * @param title Its title, or NULL for none
 * @param environment The child's block, its entries and the empty one after
 * @param environment_size How many bytes of it, at most PROCESS_ENVIRONMENT_SIZE
 */
void process_env_give_start(ProcessEnv *env, const STARTUPINFOA *startup, const char *title,
                            const char *environment, uint32_t environment_size);

/**
 * @brief Have a program the boot starts read SW_HIDE as the way to show itself
 *
 * It is what a parent's STARTUPINFOA would say; whatever console the program
 * has stays hidden until it shows one itself.
 */
void process_env_start_hidden(ProcessEnv *env);

/**
 * @brief Fill a STARTUPINFOA as GetStartupInfoA answers it
 *
 * A child reads what its parent gave it (Q54PROC c_start). A process the boot
 * started reads zero but what the contract names: the size, and its standard
 * handles, the ones its slots hold now.
 */
void process_env_startup_info(const ProcessEnv *env, const ProcessHandles *handles,
                              STARTUPINFOA *info);

#ifdef __cplusplus
}
#endif

#endif /* _PROCESS_ENV_H_ */
