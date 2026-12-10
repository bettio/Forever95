/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#ifndef _VMHOST_DOS_OS_H_
#define _VMHOST_DOS_OS_H_

/*
 * The system behind the DOS host's DOS (ADR-273): its handles 1 and 2 as
 * Win32 handles, and its unbuilt calls said as our DLLs' are (ADR-251).
 */

#include "win32.h"

#include "dos.h"

/* Where DOS's standard output and error go. */
typedef struct
{
    HANDLE output;
    HANDLE error;
} DosHandles;

/* Its context is a DosHandles. */
extern const DosOs dos_os;

/* Its two calls, for a host whose system answers more (W16HOST.EXE). */
bool dos_os_write(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                  uint32_t *written_out);
void dos_os_stub(void *context, const char *name);
uint32_t dos_os_file_open(void *context, const char *path, uint8_t how, uint8_t mode,
                          uint16_t attributes, uint16_t *error_out);
bool dos_os_file_read(void *context, uint32_t file, uint8_t *bytes, uint32_t count,
                      uint32_t *done_out, uint16_t *error_out);
bool dos_os_file_write(void *context, uint32_t file, const uint8_t *bytes, uint32_t count,
                       uint32_t *done_out, uint16_t *error_out);
bool dos_os_file_seek(void *context, uint32_t file, int32_t distance, uint8_t origin,
                      uint32_t *position_out, uint16_t *error_out);
void dos_os_file_close(void *context, uint32_t file);
bool dos_os_file_time(void *context, uint32_t file, bool set, uint16_t *date, uint16_t *time,
                      uint16_t *error_out);
bool dos_os_path_delete(void *context, const char *path, uint16_t *error_out);
bool dos_os_path_rename(void *context, const char *from, const char *to, uint16_t *error_out);
bool dos_os_path_attributes(void *context, const char *path, bool set, uint16_t *attributes,
                            uint16_t *error_out);

#endif /* _VMHOST_DOS_OS_H_ */
