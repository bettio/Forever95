/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a folder window writes, as Windows 95's Explorer writes it (run 11's
 * SHOTSW6, SHOTSW4, SHOTSW13, SHOTSV4; R11 C1 §1, §3, §5), and how big a
 * folder's window first opens: pure rules, held on the host.
 */

#ifndef FOLDER_TEXT_H
#define FOLDER_TEXT_H

#include <stdbool.h>
#include <stdint.h>

/* Room for any of the texts below, its NUL included. */
#define FOLDER_TEXT_SIZE 48

/**
 * @brief A size as the status bar writes it: "N bytes" under 1000, then KB, MB, GB with three
 *        significant digits, truncated ("0.97KB" for 1000, "10.0KB" for 10,240, "1.21MB")
 */
void folder_text_size(uint32_t low, uint32_t high, char out[FOLDER_TEXT_SIZE]);

/**
 * @brief A size as Details' Size column writes it: whole KB rounded up, with a thousands
 *        separator ("0KB", "1KB" for 1024, "2KB" for 1025, "1,024KB" for 1 MiB)
 */
void folder_text_kilobytes(uint32_t low, uint32_t high, char out[FOLDER_TEXT_SIZE]);

/** @brief A date and time as Details' Modified column writes them: "M/D/YY h:mm AM" */
void folder_text_date(uint32_t year, uint32_t month, uint32_t day, uint32_t hour, uint32_t minute,
                      char out[FOLDER_TEXT_SIZE]);

/**
 * @brief The status bar's first part: "N object(s)", with " (plus N hidden)" when some are,
 *        or "N object(s) selected"
 */
void folder_text_objects(uint32_t count, uint32_t hidden, bool selected,
                         char out[FOLDER_TEXT_SIZE]);

/**
 * @brief How big a folder's window first opens for @p items shown: 75c + 40 by 75r + 69, c the
 *        square root rounded up and r the rows they fill, within 210..424 by 201..340
 */
void folder_text_first_size(uint32_t items, int32_t *width, int32_t *height);

/**
 * @brief Whether a folder window leaves a file out and counts it as hidden: one
 *        with FILE_ATTRIBUTE_HIDDEN, or a file of the types Explorer hides while
 *        Show All Files is off, dll, sys, vxd, 386 and drv (run 11's SHOTSW20
 *        lists C:\ without CONFIG.SYS); a folder only by its attribute
 */
bool folder_text_hidden(const char *name, uint32_t attributes);

/**
 * @brief The status bar's line for a menu row while the pointer is on it, by the row's command
 *        id; "" for a row with none, and for an item's verbs, whose ids depend on the item. Our
 *        own words (Windows 95's are in the assets build only).
 */
const char *folder_text_help(uint32_t id);

#endif /* FOLDER_TEXT_H */
