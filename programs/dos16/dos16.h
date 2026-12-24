/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The runtime our own 16-bit DOS programs share, F95 and Setup's DOS stage:
 * their entry, DOS's EXEC, copies to and from other segments, the DOS calls
 * each of them makes, and their lines on the screen and on COM1.
 *
 * Built with -m16: a pointer is an offset in the program's one segment,
 * which CS, DS, ES and SS all hold, as a .COM program's do, so a buffer
 * passed in DX, SI or DI is where DOS and the BIOS look for it.
 */

#ifndef _DOS16_H_
#define _DOS16_H_

#include <stdbool.h>
#include <stdint.h>

/*
 * A program's whole segment, in paragraphs, and its PSP's words: the end of
 * its memory, its environment, the two FCBs a child it starts is given, and
 * its command line, a byte of length and then at most 127 characters.
 */
#define DOS16_SEGMENT_PARAGRAPHS 0x1000U
#define DOS16_PSP_TOP_OF_MEMORY 0x0002U
#define DOS16_PSP_ENVIRONMENT 0x002CU
#define DOS16_PSP_FIRST_FCB 0x005CU
#define DOS16_PSP_SECOND_FCB 0x006CU
#define DOS16_PSP_TAIL 0x0080U
#define DOS16_PSP_TAIL_MAX 127U

#define DOS16_STDOUT 1U
#define DOS16_SEEK_FROM_START 0U
#define DOS16_SEEK_FROM_END 2U

/* A line of text being put together, cut at its end rather than overrun. */
#define DOS16_TEXT_SIZE 160

/* A file's attributes, as DOS keeps them. */
#define DOS16_READ_ONLY 0x01U
#define DOS16_HIDDEN 0x02U
#define DOS16_SYSTEM 0x04U
#define DOS16_FOLDER 0x10U

/* A key, as the BIOS gives it: the scan code above the character. */
#define DOS16_KEY_ENTER 0x1C0DU
#define DOS16_KEY_ESCAPE 0x011BU
#define DOS16_KEY_F3 0x3D00U

/* A search DOS goes on with: its own record of where it is, which DOS reads back at each step. */
typedef struct Dos16Find
{
    uint8_t dta[43];
} Dos16Find;

typedef struct Dos16Text
{
    char text[DOS16_TEXT_SIZE];
    uint32_t length;
} Dos16Text;

/* The program's own, which the entry calls: what it answers is its exit code. */
int dos16_main(void);

/* start.S */
uint32_t dos16_exec(const char *program, void *parameters);
void dos16_far_read(uint32_t linear, void *out, uint32_t length);
void dos16_far_write(uint32_t linear, const void *in, uint32_t length);

/* dos16.c: DOS and the processor */
uint32_t dos16_segment(void);
uint32_t dos16_psp_word(uint32_t offset);
uint32_t dos16_version(void);
uint32_t dos16_oem(void);
bool dos16_open(const char *path, uint32_t *handle);
bool dos16_read(uint32_t handle, void *buffer, uint32_t size, uint32_t *done);
bool dos16_seek(uint32_t handle, uint32_t offset, uint32_t whence, uint32_t *position);
void dos16_close(uint32_t handle);
bool dos16_delete(const char *path);
void dos16_write(uint32_t handle, const char *text, uint32_t length);
bool dos16_create(const char *path, uint32_t *handle);
bool dos16_write_file(uint32_t handle, const void *data, uint32_t length);
bool dos16_rename(const char *from, const char *to);
bool dos16_mkdir(const char *path);
bool dos16_attributes(const char *path, uint32_t *attributes);
bool dos16_set_attributes(const char *path, uint32_t attributes);
bool dos16_set_time(uint32_t handle, uint32_t time, uint32_t date);
bool dos16_free_space(uint32_t drive, uint32_t *bytes);
bool dos16_find_first(const char *pattern, uint32_t attributes, Dos16Find *find);
bool dos16_find_next(Dos16Find *find);
const char *dos16_find_name(const Dos16Find *find);
uint32_t dos16_find_size(const Dos16Find *find);
uint32_t dos16_find_attributes(const Dos16Find *find);
uint32_t dos16_find_time(const Dos16Find *find);
uint32_t dos16_find_date(const Dos16Find *find);
bool dos16_resize(uint32_t paragraphs);
void dos16_flush(void);
void dos16_commit_caches(void);
uint32_t dos16_exit_code(void);
bool dos16_virtual_8086(void);
bool dos16_windows_runs(void);
bool dos16_vcpi(void);
void dos16_serial_put(char c);

/* dos16.c: the BIOS, and the CD extender's interface (MSCDEX's, which SHSUCDX answers too) */
uint32_t dos16_key(void);
void dos16_keys_drop(void);
uint32_t dos16_hard_disks(void);
bool dos16_cd_drives(uint32_t *count, uint32_t *first);
void dos16_video_text_mode(void);
void dos16_cursor_at(uint32_t row, uint32_t column);
void dos16_cursor_shown(bool shown);

/* text.c */
uint32_t dos16_length(const char *text);
bool dos16_starts_with(const char *text, const char *prefix);
bool dos16_path_join(char *out, uint32_t size, const char *folder, const char *name);
void dos16_text_start(Dos16Text *text);
void dos16_text_add(Dos16Text *text, const char *more);
void dos16_text_decimal(Dos16Text *text, uint32_t value);
void dos16_text_hex(Dos16Text *text, uint32_t value);
void dos16_serial_line(const char *text);
void dos16_screen_line(const char *text);
void dos16_say(const char *text);

#endif
