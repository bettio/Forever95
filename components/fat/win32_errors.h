/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _WIN32_ERRORS_H_
#define _WIN32_ERRORS_H_

/*
 * STYLE EXCEPTION: Win32's names for the errors the FAT server answers with
 * (fs_protocol.h): the server produces them, so they keep the names
 * KERNEL32 and the programs know them by.
 */

#define ERROR_INVALID_FUNCTION 1U
#define ERROR_FILE_NOT_FOUND 2U
#define ERROR_PATH_NOT_FOUND 3U
#define ERROR_TOO_MANY_OPEN_FILES 4U
#define ERROR_ACCESS_DENIED 5U
#define ERROR_INVALID_HANDLE 6U
#define ERROR_INVALID_DRIVE 15U
#define ERROR_NOT_READY 21U
#define ERROR_NOT_DOS_DISK 26U
#define ERROR_SECTOR_NOT_FOUND 27U
#define ERROR_WRITE_FAULT 29U
#define ERROR_READ_FAULT 30U
#define ERROR_GEN_FAILURE 31U
#define ERROR_SHARING_VIOLATION 32U
#define ERROR_LOCK_VIOLATION 33U
#define ERROR_FILE_EXISTS 80U
#define ERROR_CANNOT_MAKE 82U
#define ERROR_INVALID_PARAMETER 87U
#define ERROR_DISK_FULL 112U
#define ERROR_INVALID_NAME 123U

#endif /* _WIN32_ERRORS_H_ */
