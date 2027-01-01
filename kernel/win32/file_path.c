/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "file_path.h"

#include <stddef.h>

#include "libk.h"

static bool is_separator(char c)
{
    return c == '\\' || c == '/';
}

/*
 * Appends one name to a path that ends in '\'. "." is nothing, ".." takes the
 * last name off (never the root), and a name keeps no trailing dots. An empty
 * name, between two separators, is kept as nothing, so the separator after
 * it doubles as Windows 95's does.
 */
static bool append(char *out, uint32_t size, uint32_t *length, uint32_t root, const char *name,
                   uint32_t name_length)
{
    if (name_length == 1 && name[0] == '.') {
        return true;
    }
    if (name_length == 2 && name[0] == '.' && name[1] == '.') {
        if (*length > root) {
            (*length)--;
            while (*length > root && out[*length - 1] != '\\') {
                (*length)--;
            }
        }
        return true;
    }
    while (name_length > 0 && name[name_length - 1] == '.') {
        name_length--;
    }
    /* The path may reach the buffer's size with the '\' it leaves, which the last name drops. */
    if (*length + name_length + 1 > size) {
        return false;
    }
    memcpy(out + *length, name, name_length);
    *length += name_length;
    out[(*length)++] = '\\';

    return true;
}

static bool append_all(char *out, uint32_t size, uint32_t *length, uint32_t root, const char *path)
{
    uint32_t start = 0;
    uint32_t index = 0;

    for (;; index++) {
        if (path[index] == '\0' || is_separator(path[index])) {
            bool last_and_empty = path[index] == '\0' && index == start;

            if (!last_and_empty && !append(out, size, length, root, path + start, index - start)) {
                return false;
            }
            if (path[index] == '\0') {
                return true;
            }
            start = index + 1;
        }
    }
}

file_path_error_t file_path_full(const char *current, const char *name, char *out,
                                 int32_t *part_out)
{
    return file_path_full_sized(current, name, out, FILE_PATH_MAX, part_out);
}

file_path_error_t file_path_full_sized(const char *current, const char *name, char *out,
                                       uint32_t size, int32_t *part_out)
{
    return file_path_full_from(current, NULL, name, out, size, part_out);
}

static bool has_bad_letter(const char *name)
{
    for (; *name != '\0'; name++) {
        if ((unsigned char) *name < ' ' || *name == '<' || *name == '>' || *name == '|') {
            return true;
        }
    }

    return false;
}

/* Whether two names follow the two '\' that a name begins with: a computer's and a share's. */
static bool names_share(const char *name)
{
    uint32_t at = 2;

    while (name[at] != '\0' && !is_separator(name[at])) {
        at++;
    }

    return at != 2 && name[at] != '\0' && name[at + 1] != '\0' && !is_separator(name[at + 1]);
}

static file_path_error_t remote(const char *name, char *out, uint32_t size, int32_t *part_out)
{
    uint32_t length = 0;

    *part_out = -1;
    for (; name[length] != '\0'; length++) {
        if (length + 1 >= size) {
            return FilePathTooLong;
        }
        out[length] = name[length];
        if (is_separator(name[length])) {
            out[length] = '\\';
            *part_out = name[length + 1] != '\0' ? (int32_t) length + 1 : -1;
        }
    }
    out[length] = '\0';

    return FilePathRemote;
}

static bool on_drive(const char *path, char letter)
{
    return path != NULL && (path[0] | 0x20) == (letter | 0x20);
}

file_path_error_t file_path_full_from(const char *current, const char *started, const char *name,
                                      char *out, uint32_t size, int32_t *part_out)
{
    uint32_t length = 0;
    const uint32_t root = 3;
    size_t name_length = strlen(name);
    bool ends_in_separator = name_length != 0 && is_separator(name[name_length - 1]);

    if (name_length == 0) {
        return FilePathEmpty;
    }
    if (has_bad_letter(name)) {
        return FilePathBad;
    }
    if (is_separator(name[0]) && is_separator(name[1])) {
        return names_share(name) ? remote(name, out, size, part_out) : FilePathBad;
    }

    if (name[0] != '\0' && name[1] == ':') {
        out[0] = name[0];
        out[1] = ':';
        out[2] = '\\';
        length = root;
        if (is_separator(name[2])) {
            name += 3;
        } else {
            /*
             * Relative to the drive: its directory, the current one's or the
             * start's, spelled as that is, its letter too (99O2:216: "C:" is
             * c:\w95t\tmp\q99o\mixedcase\ in a folder set so).
             */
            const char *directory = on_drive(current, name[0])   ? current
                                    : on_drive(started, name[0]) ? started
                                                                 : NULL;

            if (directory != NULL) {
                out[0] = directory[0];
                if (!append_all(out, size, &length, root, directory + root)) {
                    return FilePathTooLong;
                }
            }
            name += 2;
        }
    } else {
        out[0] = current[0];
        out[1] = ':';
        out[2] = '\\';
        length = root;
        if (is_separator(name[0])) {
            name++;
        } else if (current[root] != '\0' && !append_all(out, size, &length, root, current + root)) {
            return FilePathTooLong;
        }
    }

    if (!append_all(out, size, &length, root, name)) {
        return FilePathTooLong;
    }

    /* Each name leaves a '\' after it; the last one goes unless the name ended in one. */
    if (length > root && !ends_in_separator) {
        length--;
    }
    /* Q55FILE path259 and path260: 259 characters and the NUL fit, 260 do not. */
    if (length >= size) {
        return FilePathTooLong;
    }
    out[length] = '\0';

    if (out[length - 1] == '\\') {
        *part_out = -1;
    } else {
        uint32_t part = length;

        while (out[part - 1] != '\\') {
            part--;
        }
        *part_out = (int32_t) part;
    }

    return FilePathOk;
}

bool file_path_elsewhere(const char *full)
{
    return full[0] != '\0' && full[1] == ':' && full[2] == '\\' && full[3] == '\\' &&
           full[4] != '\0';
}

bool file_path_letter(char letter)
{
    static const char never[] = "\\/:*?\"<>|";

    for (const char *at = never; *at != '\0'; at++) {
        if (*at == letter) {
            return false;
        }
    }

    return (unsigned char) letter >= ' ';
}

bool file_path_plain(const char *full, char *out)
{
    const uint32_t root = 3;
    uint32_t length = root;
    const char *at = full + root;

    memcpy(out, full, root);
    while (*at != '\0') {
        uint32_t given = 0;
        uint32_t kept = 0;

        if (*at == '\\') {
            at++;
            continue;
        }
        for (; at[given] != '\0' && at[given] != '\\'; given++) {
            if (!file_path_letter(at[given])) {
                return false;
            }
            kept = at[given] != '.' && at[given] != ' ' ? given + 1 : kept;
        }
        if (kept == 0) {
            return false;
        }
        if (length != root) {
            out[length++] = '\\';
        }
        memcpy(out + length, at, kept);
        length += kept;
        at += given;
    }
    out[length] = '\0';

    return true;
}

static bool is_blank(char c)
{
    return c == ' ' || c == '\t';
}

file_path_error_t file_path_program(const char *command_line, char *out)
{
    uint32_t length = 0;
    uint32_t last = 0;
    bool quoted = false;

    while (is_blank(*command_line)) {
        command_line++;
    }
    if (*command_line == '"') {
        quoted = true;
        command_line++;
    }
    for (; *command_line != '\0'; command_line++) {
        char c = *command_line;

        if (quoted ? c == '"' : is_blank(c)) {
            break;
        }
        if (length + 1 >= FILE_PATH_MAX) {
            return FilePathTooLong;
        }
        if (is_separator(c)) {
            last = length + 1;
        }
        out[length++] = c;
    }
    out[length] = '\0';

    if (length == 0) {
        return FilePathEmpty;
    }

    bool extension = false;

    for (uint32_t at = last; at < length; at++) {
        extension = extension || out[at] == '.';
    }
    if (!extension) {
        if (length + sizeof(".EXE") > FILE_PATH_MAX) {
            return FilePathTooLong;
        }
        memcpy(&out[length], ".EXE", sizeof(".EXE"));
    }

    return FilePathOk;
}

const char *file_path_root_name(const char *full)
{
    if ((full[0] | 0x20) != 'c' || full[1] != ':' || full[2] != '\\' || full[3] == '\0') {
        return NULL;
    }
    for (const char *at = &full[3]; *at != '\0'; at++) {
        if (*at == '\\') {
            return NULL;
        }
    }

    return &full[3];
}
