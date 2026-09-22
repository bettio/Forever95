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
 * the rest of the page.
 */
#define PROCESS_COMMAND_LINE_SIZE 128U
#define PROCESS_ENVIRONMENT_SIZE (VM_PAGE_SIZE - PROCESS_COMMAND_LINE_SIZE)

/*
 * What a program is told about where it came from and what it runs with. The
 * command line and the module path start out as the same text but are two
 * copies, not one: a program is entitled to parse the command line in place,
 * and the executable's own path must not change when it does.
 */
typedef struct ProcessEnv
{
    char image_path[PROCESS_COMMAND_LINE_SIZE];
} ProcessEnv;

/**
 * @brief Name the executable: "C:\" and its file name
 *
 * @return false for an empty name or one too long for the command line
 */
bool process_env_set_image(ProcessEnv *env, const char *image_name);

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
 * @brief Where the environment block is, in the program's own memory
 */
char *process_env_block(void);

/**
 * @brief The executable's path, as GetModuleFileNameA reports it
 */
const char *process_env_module_path(const ProcessEnv *env);

/**
 * @brief Fill a STARTUPINFOA the way the contract describes it
 *
 * Everything the contract does not name is zero; the standard handles are the
 * ones the process's slots hold now.
 */
void process_env_startup_info(const ProcessHandles *handles, STARTUPINFOA *info);

#ifdef __cplusplus
}
#endif

#endif /* _PROCESS_ENV_H_ */
