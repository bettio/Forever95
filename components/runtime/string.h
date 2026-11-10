/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _STRING_H_
#define _STRING_H_

/*
 * STYLE EXCEPTION: the C library's names, for a component links none. Code
 * taken from upstream includes <string.h> for them (FatFs does), and the
 * runtime's include directory, which only components build with, is where
 * that finds them (string.c).
 */

#include <stddef.h>

void *memcpy(void *destination, const void *source, size_t size);
void *memmove(void *destination, const void *source, size_t size);
void *memset(void *destination, int value, size_t size);
int memcmp(const void *first, const void *second, size_t size);
size_t strlen(const char *text);
char *strchr(const char *text, int character);
int strcmp(const char *first, const char *second);
int strncmp(const char *first, const char *second, size_t size);

#endif /* _STRING_H_ */
