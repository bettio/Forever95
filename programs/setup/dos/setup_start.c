/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "setup_start.h"

#include "setup_text.h"

#define DEFAULT_BATCH "C:\\AUTOEXEC.BAT"
/* What COPY CON leaves at a text's end, and where COMMAND.COM stops reading a batch file. */
#define END_OF_FILE '\x1A'

setup_start_kind_t setup_start_kind(const SetupStartFacts *facts)
{
    if (facts->oem != SETUP_START_OEM_FREEDOS && facts->major >= 7 && facts->msdos_sys_text) {
        return SetupStartWinCom;
    }

    return SetupStartBatch;
}

bool setup_start_settings_text(const char *text, uint32_t length)
{
    uint32_t cursor = 0;
    char line[2];

    for (uint32_t i = 0; i < length; i++) {
        unsigned char c = (unsigned char) text[i];

        if (c < 0x20U && c != '\r' && c != '\n' && c != '\t' && c != 0x1AU) {
            return false;
        }
    }
    if (setup_ini_line(text, length, "Paths", &cursor, line, sizeof(line)) != SetupIniEnd) {
        return true;
    }
    cursor = 0;

    return setup_ini_line(text, length, "Options", &cursor, line, sizeof(line)) != SetupIniEnd;
}

/*
 * FreeDOS's FDCONFIG.SYS may put a menu's choices before a line ("12?") or
 * mark it as never asked about ("!"): the line's directive comes after.
 */
static SetupSpan past_menu(const char *text, SetupSpan span)
{
    uint32_t at = span.start;

    while (at < span.end && text[at] >= '0' && text[at] <= '9') {
        at++;
    }
    if (at < span.end && text[at] == '?') {
        span.start = at + 1;
    } else if (span.start < span.end && text[span.start] == '!') {
        span.start++;
    }

    return setup_text_trimmed(text, span);
}

/* A shell line's /P=FILE, as FreeCOM takes the batch file it runs. */
static bool batch_named(const char *text, SetupSpan command, SetupSpan *batch)
{
    for (uint32_t at = command.start; at + 3 <= command.end; at++) {
        bool word_start = at == command.start || setup_text_blank(text[at - 1]);

        if (word_start && text[at] == '/' && setup_text_small(text[at + 1]) == 'p' &&
            text[at + 2] == '=') {
            batch->start = at + 3;
            batch->end = batch->start;
            while (batch->end < command.end && !setup_text_blank(text[batch->end])) {
                batch->end++;
            }
            return batch->end > batch->start;
        }
    }

    return false;
}

bool setup_start_batch(const char *config, uint32_t length, char *out, uint32_t size)
{
    SetupSpan found = {0, 0};
    bool named = false;
    uint32_t at = 0;

    /* DOS takes the last SHELL line it reads. */
    while (at < length) {
        SetupLine line = setup_text_line(config, length, at);
        SetupSpan directive = past_menu(config, setup_text_trimmed(config, line.content));
        SetupSpan name = {directive.start, directive.start};
        SetupSpan batch;

        at = line.next;
        while (name.end < directive.end && config[name.end] != '=') {
            name.end++;
        }
        if (name.end == directive.end) {
            continue;
        }
        name = setup_text_trimmed(config, name);
        if (!setup_text_is(config, name, "shell") && !setup_text_is(config, name, "shellhigh")) {
            continue;
        }
        SetupSpan command = {name.end, directive.end};

        while (command.start < command.end && config[command.start] != '=') {
            command.start++;
        }
        command.start++;
        named = batch_named(config, setup_text_trimmed(config, command), &batch);
        if (named) {
            found = batch;
        }
    }

    SetupOutput output = {out, size, 0, false};

    if (!named) {
        setup_text_put_string(&output, DEFAULT_BATCH);
    } else {
        /* A name without its drive is the boot drive's, and one without a folder is in its root. */
        bool drive = found.end - found.start >= 2 && config[found.start + 1] == ':';

        if (!drive) {
            setup_text_put_string(&output, config[found.start] == '\\' ? "C:" : "C:\\");
        }
        setup_text_put(&output, config + found.start, found.end - found.start);
    }
    setup_text_put(&output, "", 1);

    return !output.overrun;
}

/* A command's program: its first word, past an '@', and in it the name after its folder. */
static SetupSpan program_of(const char *text, SetupSpan line)
{
    SetupSpan word = setup_text_trimmed(text, line);
    uint32_t name = word.start;

    if (word.start < word.end && text[word.start] == '@') {
        word.start++;
    }
    word.end = word.start;
    while (word.end < line.end && !setup_text_blank(text[word.end])) {
        word.end++;
    }
    name = word.start;
    for (uint32_t at = word.start; at < word.end; at++) {
        if (text[at] == '\\' || text[at] == ':') {
            name = at + 1;
        }
    }
    word.start = name;

    return word;
}

bool setup_start_runs_f95(const char *batch, uint32_t length)
{
    uint32_t at = 0;

    while (at < length) {
        SetupLine line = setup_text_line(batch, length, at);
        SetupSpan content = setup_text_trimmed(batch, line.content);
        SetupSpan program = program_of(batch, line.content);
        /* A label, or the "::" comment made of one, runs nothing. */
        bool label = content.start < content.end && batch[content.start] == ':';

        if (!label &&
            (setup_text_is(batch, program, "f95") || setup_text_is(batch, program, "f95.com"))) {
            return true;
        }
        at = line.next;
    }

    return false;
}

setup_ini_result_t setup_start_add(const char *batch, uint32_t length, const char *command,
                                   char *out, uint32_t out_size, uint32_t *out_length)
{
    SetupOutput output = {out, out_size, 0, false};
    const char *eol = setup_text_line_end(batch, length);
    uint32_t kept = length;

    while (kept > 0 && batch[kept - 1] == END_OF_FILE) {
        kept--;
    }
    setup_text_put(&output, batch, kept);
    if (kept > 0 && batch[kept - 1] != '\n') {
        setup_text_put_string(&output, eol);
    }
    setup_text_put_string(&output, command);
    setup_text_put_string(&output, eol);
    *out_length = output.length;

    return output.overrun ? SetupIniTooLong : SetupIniOk;
}

/* A Windows folder's path, as long as MSDOS.SYS's [Paths] gives one. */
#define FOLDER_ROOM 128

setup_ini_result_t setup_start_win_com_settings(char *text, uint32_t length, char *out,
                                                uint32_t size, uint32_t *out_length, bool *changed)
{
    static const struct
    {
        const char *section;
        const char *key;
        const char *value;
        bool kept_when_there;
    } settings[] = {
        {"Options", "BootGUI", "1", false},
        {"Paths", "WinDir", "C:\\WINDOWS", true},
        {"Paths", "WinBootDir", "C:\\WINDOWS", true},
    };
    char value[FOLDER_ROOM];
    const char *from = text;
    char *to = out;

    *changed = false;
    *out_length = length;
    for (uint32_t i = 0; i < sizeof(settings) / sizeof(settings[0]); i++) {
        bool there = setup_ini_get(from, *out_length, settings[i].section, settings[i].key, value,
                                   sizeof(value));

        if (there && (settings[i].kept_when_there || setup_text_same(value, settings[i].value))) {
            continue;
        }
        setup_ini_result_t result = setup_ini_set(from, *out_length, settings[i].section,
                                                  settings[i].key, settings[i].value, to, size,
                                                  out_length);
        if (result != SetupIniOk) {
            return result;
        }
        *changed = true;
        from = to;
        to = to == out ? text : out;
    }
    if (*changed && from != out) {
        for (uint32_t i = 0; i < *out_length; i++) {
            out[i] = from[i];
        }
    }

    return SetupIniOk;
}
