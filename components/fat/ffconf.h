/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FFCONF_H_
#define _FFCONF_H_

/*
 * STYLE EXCEPTION: FatFs's own option names, which its ff.h reads from a file
 * of this name (ADR-181). Upstream's ffconf.h stays in third_party/fatfs,
 * pinned and unused; this is the FAT server's.
 *
 * What differs from upstream's defaults, and why:
 * - long names, kept in a static buffer: the server is one thread;
 * - names as UTF-8, so a long name keeps every character Windows 95 can
 *   store, and short names in code page 437, as Windows 95 writes them;
 * - attributes and labels writable, for SetFileAttributesA and the volume's
 *   label;
 * - no relative paths, no search, no formatting, no locks: the kernel
 *   resolves every name, the server matches wildcards and keeps sharing and
 *   locks itself, and the disk comes formatted;
 * - creation times, which Win32 reads;
 * - the time of every change is the request's (get_fattime).
 */

#define FFCONF_DEF 80386

#define FF_FS_READONLY 0
#define FF_FS_MINIMIZE 0
#define FF_USE_FIND 0
#define FF_USE_MKFS 0
#define FF_USE_FASTSEEK 0
#define FF_USE_EXPAND 0
#define FF_USE_CHMOD 1
#define FF_USE_LABEL 1
#define FF_USE_FORWARD 0
#define FF_USE_STRFUNC 0
#define FF_PRINT_LLI 0
#define FF_PRINT_FLOAT 0
#define FF_STRF_ENCODE 0

#define FF_CODE_PAGE 437
#define FF_USE_LFN 1
#define FF_MAX_LFN 255
#define FF_LFN_UNICODE 2
/* A name of 255 characters, and a short one, in UTF-8: up to three bytes for each. */
#define FF_LFN_BUF 765
#define FF_SFN_BUF 34
#define FF_FS_RPATH 0
#define FF_PATH_DEPTH 10

#define FF_VOLUMES 1
#define FF_STR_VOLUME_ID 0
#define FF_VOLUME_STRS "C"
#define FF_MULTI_PARTITION 0
#define FF_MIN_SS 512
#define FF_MAX_SS 512
#define FF_LBA64 0
#define FF_MIN_GPT 0x10000000
#define FF_USE_TRIM 0

#define FF_FS_TINY 0
#define FF_FS_EXFAT 0
#define FF_FS_NORTC 0
#define FF_NORTC_MON 1
#define FF_NORTC_MDAY 1
#define FF_NORTC_YEAR 1980
#define FF_FS_CRTIME 1
#define FF_FS_NOFSINFO 0
#define FF_FS_LOCK 0
#define FF_FS_REENTRANT 0
#define FF_FS_TIMEOUT 1000

#endif /* _FFCONF_H_ */
