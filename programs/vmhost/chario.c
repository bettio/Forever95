/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * As Windows 95's DOS answered D1CHR: 01h reads a key and echoes it, 07h and
 * 08h read one without echo, 06h with DL=FFh takes one if one is there (ZF
 * clear) or answers AL=00 with ZF set, 0Bh says whether one is there, 0Ch
 * empties the buffer and then does AL's function. A key that is only a scan
 * code (F1, an arrow) gives 00h, then its scan code at the next read. 01h,
 * 08h, 0Ah, 0Bh and 3Fh check for ^C and Ctrl+Break; 06h and 07h do not.
 * 0Bh takes the ^C it meets (D3DOS, from protected mode; PROVISIONAL that
 * real mode's is no other, and that ^C in a file is only its next byte).
 *
 * 0Ah reads a line into the caller's buffer, editing it as it comes: BS takes
 * the last character back off the screen; Esc writes a backslash and starts
 * the line again on the next row, at the column it started at; a key past
 * the buffer's length less one is refused with a bell; Enter ends it with
 * CR, echoed alone. 3Fh on CON reads such a line once, with CR LF after it,
 * and hands it out as the program asks; a line that is ^Z gives nothing, and
 * CON gives nothing at once from then on, until a write to it (ADR-349).
 *
 * A line's template is the line before (ADR-332): F1 and the right arrow
 * copy its next character, F3 the rest of it (Windows 95's COMMAND.COM, D2's
 * CT); F2 and F4 copy or pass over it up to the character typed next, Del
 * passes over one, Ins makes typing insert, F5 makes the line typed so far
 * the template, F6 types a ^Z, BS and the left arrow go back in both, and
 * Esc keeps it, as DOS documents them (PROVISIONAL). Other keys only a scan
 * code makes are passed over in a line, and so is the second half of a key's
 * two bytes.
 * DOS reads the BIOS's buffer here itself, not through INT 16h, so a
 * program's INT 16h hook does not see DOS's reads (PROVISIONAL).
 */
#include "chario.h"

#include "keyboard.h"

#define DATA 0x0040U
#define CURSOR_COLUMN 0x50U
#define OFFSET_MASK 0xFFFFU
#define CARRY 0x0001U
#define ZERO 0x0040U
#define STDIN 0U
#define STDOUT 1U

#define BEL 0x07U
#define BS 0x08U
#define TAB 0x09U
#define LF 0x0AU
#define CR 0x0DU
#define CTRL_C 0x03U
#define CTRL_Z 0x1AU
#define ESC 0x1BU
#define READ_ALL 0xFFU

void chars_start(DosChars *chars)
{
    chars->scan_pending = false;
    chars->line_active = false;
    chars->line_length = 0;
    chars->cooked_length = 0;
    chars->cooked_taken = 0;
    chars->binary_done = 0;
    chars->flushed = false;
    chars->redirected = false;
    chars->file_cr = false;
    chars->break_on = false;
    chars->break_pending = false;
}

void chars_ctrl_break(DosChars *chars)
{
    chars->break_pending = true;
}

static void set_al(GuestRegs *regs, uint8_t value)
{
    regs->eax = (regs->eax & 0xFFFFFF00U) | value;
}

static void set_flag(GuestRegs *regs, uint32_t flag, bool on)
{
    regs->eflags = on ? regs->eflags | flag : regs->eflags & ~flag;
}

/* What a call shows goes where handle 1 goes (D2's C1.6: a typed line in a file). */
static void echo(Vm *vm, Dos *dos, const uint8_t *bytes, uint32_t count)
{
    uint32_t written = 0;
    uint16_t error = 0;

    (void) dos_handle_write(vm, dos, STDOUT, bytes, count, &written, &error);
}

static void echo_byte(Vm *vm, Dos *dos, uint8_t byte)
{
    echo(vm, dos, &byte, 1);
}

/* A control character in a line, as DOS shows it: ^ and its letter. */
static void echo_control(Vm *vm, Dos *dos, uint8_t byte)
{
    uint8_t shown[2] = {'^', (uint8_t) (byte + '@')};

    echo(vm, dos, shown, sizeof(shown));
}

/*
 * A byte from handle 0's file, as MS-DOS gives a regular file's: one that only
 * looks puts it back and finds none at the file's end; one that takes it gets
 * ^Z there (PROVISIONAL: no D2 case read past a file's end).
 */
static bool file_byte(DosChars *chars, Vm *vm, Dos *dos, bool take, uint8_t *byte_out)
{
    uint32_t got = 0;
    uint16_t error = 0;

    if (!dos_handle_read(vm, dos, STDIN, byte_out, 1, &got, &error) || got == 0) {
        *byte_out = CTRL_Z;
        return false;
    }
    if (take) {
        chars->file_cr = *byte_out == CR;
    } else {
        dos_handle_unread(vm, dos, STDIN, 1);
    }

    return true;
}

/* The next byte keys give, if one is there: a key's character, or 00h then its scan code. */
static bool next_byte(DosChars *chars, Vm *vm, Dos *dos, bool take, uint8_t *byte_out)
{
    uint16_t code;

    if (chars->redirected) {
        return file_byte(chars, vm, dos, take, byte_out) || take;
    }
    if (chars->scan_pending) {
        *byte_out = chars->scan;
        chars->scan_pending = chars->scan_pending && !take;
        return true;
    }
    if (!(take ? keyboard_take(vm, &code) : keyboard_peek(vm, &code))) {
        return false;
    }
    *byte_out = (uint8_t) (code & 0xFFU);
    if (take && *byte_out == 0) {
        chars->scan_pending = true;
        chars->scan = (uint8_t) (code >> 8);
    }

    return true;
}

/* ^C as DOS meets it: echoed with its line ended, whatever was under way given up. */
static chars_call_t broke(DosChars *chars, Vm *vm, Dos *dos)
{
    static const uint8_t shown[] = {'^', 'C', CR, LF};

    echo(vm, dos, shown, sizeof(shown));
    chars->line_active = false;
    chars->scan_pending = false;
    chars->flushed = false;

    return CharsBreak;
}

/* A Ctrl+Break INT 1Bh marked, for a call that checks: the keys typed ahead go with it. */
static bool break_marked(DosChars *chars, Vm *vm)
{
    if (!chars->break_pending) {
        return false;
    }
    chars->break_pending = false;
    keyboard_flush(vm);

    return true;
}

/* 01h, 07h, 08h: a byte, waited for; 01h echoes it. */
static chars_call_t read_byte(DosChars *chars, Vm *vm, Dos *dos, GuestRegs *regs, uint8_t function)
{
    bool checks = function != 0x07;
    bool second = chars->scan_pending;
    uint8_t byte;

    if (checks && break_marked(chars, vm)) {
        return broke(chars, vm, dos);
    }
    if (!next_byte(chars, vm, dos, true, &byte)) {
        return CharsWait;
    }
    if (checks && byte == CTRL_C && !second) {
        return broke(chars, vm, dos);
    }
    if (function == 0x01 && byte != 0 && !second) {
        echo_byte(vm, dos, byte);
    }
    set_al(regs, byte);

    return CharsAnswered;
}

/* 06h: DL=FFh takes a key if one is there, anything else is written. */
static chars_call_t direct(DosChars *chars, Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint8_t dl = (uint8_t) (regs->edx & 0xFFU);
    uint8_t byte = 0;

    if (dl != READ_ALL) {
        echo_byte(vm, dos, dl);
        set_al(regs, dl);
        return CharsAnswered;
    }
    if (next_byte(chars, vm, dos, false, &byte) && next_byte(chars, vm, dos, true, &byte)) {
        set_al(regs, byte);
        set_flag(regs, ZERO, false);
    } else {
        set_al(regs, 0);
        set_flag(regs, ZERO, true);
    }

    return CharsAnswered;
}

/*
 * The line editor's next key: the keyboard's, or the next byte of handle 0's
 * file, an LF right after a CR passed over (S01's lines came so). The file's
 * end ends the line as Enter would (PROVISIONAL: MS-DOS's editor takes ^Z
 * after ^Z there, and never ends).
 */
static bool take_key(DosChars *chars, Vm *vm, Dos *dos, uint16_t *code_out)
{
    bool after_cr = chars->file_cr;
    uint8_t byte = 0;
    bool more;

    if (!chars->redirected) {
        return keyboard_take(vm, code_out);
    }
    more = file_byte(chars, vm, dos, true, &byte);
    if (more && byte == LF && after_cr) {
        more = file_byte(chars, vm, dos, true, &byte);
    }
    *code_out = more ? byte : CR;

    return true;
}

/* The scan codes of the keys that edit with the template. */
#define KEY_F1 0x3BU
#define KEY_F2 0x3CU
#define KEY_F3 0x3DU
#define KEY_F4 0x3EU
#define KEY_F5 0x3FU
#define KEY_F6 0x40U
#define KEY_LEFT 0x4BU
#define KEY_RIGHT 0x4DU
#define KEY_INS 0x52U
#define KEY_DEL 0x53U

/* A character the line takes, echoed as DOS shows it: a control character as ^X but TAB. */
static void echo_typed(Vm *vm, Dos *dos, uint8_t byte)
{
    if (byte < ' ' && byte != TAB) {
        echo_control(vm, dos, byte);
    } else {
        echo_byte(vm, dos, byte);
    }
}

/* The template a line about to start edits with: @p length bytes of @p text. */
static void template_set(DosChars *chars, const uint8_t *text, uint8_t length)
{
    for (uint8_t i = 0; i < length && i < CHARS_LINE; i++) {
        chars->template_text[i] = text[i];
    }
    chars->template_length = length < CHARS_LINE ? length : (uint8_t) CHARS_LINE;
}

/* The template's next character into the line; false when it has none left or the line is full. */
static bool template_copy(DosChars *chars, Vm *vm, Dos *dos, uint8_t limit)
{
    if (chars->template_at >= chars->template_length || chars->line_length >= limit) {
        return false;
    }

    uint8_t byte = chars->template_text[chars->template_at++];

    chars->line[chars->line_length++] = byte;
    echo_typed(vm, dos, byte);

    return true;
}

/* Where @p byte is next in the template, past its place; the template's length where it is not. */
static uint8_t template_find(const DosChars *chars, uint8_t byte)
{
    for (uint8_t at = (uint8_t) (chars->template_at + 1U); at < chars->template_length; at++) {
        if (chars->template_text[at] == byte) {
            return at;
        }
    }

    return chars->template_length;
}

/* BS: the last character off the line and the screen, and the template's place back with it. */
static void back_one(DosChars *chars, Vm *vm, Dos *dos)
{
    static const uint8_t back[] = {BS, ' ', BS};

    if (chars->line_length != 0) {
        chars->line_length--;
        echo(vm, dos, back, sizeof(back));
        if (chars->template_at != 0) {
            chars->template_at--;
        }
    }
}

/* Esc's and F5's mark, then the line again on the next row, at the column it started at. */
static void restart_line(DosChars *chars, Vm *vm, Dos *dos, uint8_t mark)
{
    const uint8_t restart[] = {mark, CR, LF};

    echo(vm, dos, restart, sizeof(restart));
    for (uint8_t column = 0; column < chars->line_column; column++) {
        echo_byte(vm, dos, ' ');
    }
    chars->line_length = 0;
    chars->template_at = 0;
}

/* A key that is only a scan code, as the template keys use it. */
static void template_key(DosChars *chars, Vm *vm, Dos *dos, uint8_t scan, uint8_t limit)
{
    switch (scan) {
    case KEY_F1:
    case KEY_RIGHT:
        (void) template_copy(chars, vm, dos, limit);
        break;
    case KEY_F3:
        while (template_copy(chars, vm, dos, limit)) {
        }
        break;
    case KEY_F2:
    case KEY_F4:
        chars->template_wait = scan;
        break;
    case KEY_DEL:
        if (chars->template_at < chars->template_length) {
            chars->template_at++;
        }
        break;
    case KEY_INS:
        chars->inserting = !chars->inserting;
        break;
    case KEY_LEFT:
        back_one(chars, vm, dos);
        break;
    case KEY_F5:
        template_set(chars, chars->line, chars->line_length);
        restart_line(chars, vm, dos, '@');
        break;
    default:
        break;
    }
}

/* F2's or F4's character: the template copied, or passed over, up to where it is next. */
static void template_to(DosChars *chars, Vm *vm, Dos *dos, uint8_t byte, uint8_t limit)
{
    uint8_t wait = chars->template_wait;
    uint8_t to = template_find(chars, byte);

    chars->template_wait = 0;
    if (to >= chars->template_length) {
        return;
    }
    if (wait == KEY_F4) {
        chars->template_at = to;
        return;
    }
    while (chars->template_at < to && template_copy(chars, vm, dos, limit)) {
    }
}

/*
 * The line under way, given the keys there are: true once Enter has ended it.
 * @p limit is the most characters it holds; keys past it are refused. Its
 * caller has set the template before the line starts.
 */
static bool edit_line(DosChars *chars, Vm *vm, Dos *dos, uint8_t limit, bool *broke_out)
{
    uint16_t code;

    *broke_out = false;
    if (!chars->line_active) {
        uint8_t column = 0;

        (void) cpu_low_read(vm, DATA, CURSOR_COLUMN, &column, 1);
        chars->line_active = true;
        chars->line_length = 0;
        chars->line_column = column;
        chars->scan_pending = false;
        chars->template_at = 0;
        chars->inserting = false;
        chars->template_wait = 0;
    }
    while (!(*broke_out = break_marked(chars, vm)) && take_key(chars, vm, dos, &code)) {
        uint8_t byte = code == KEY_F6 << 8 ? CTRL_Z : (uint8_t) (code & 0xFFU);

        if (byte == 0) {
            template_key(chars, vm, dos, (uint8_t) (code >> 8), limit);
            continue;
        }
        if (chars->template_wait != 0 && byte != CTRL_C && byte != CR) {
            template_to(chars, vm, dos, byte, limit);
            continue;
        }
        switch (byte) {
        case CTRL_C:
            *broke_out = true;
            return false;
        case CR:
            echo_byte(vm, dos, CR);
            chars->line_active = false;
            return true;
        case BS:
            back_one(chars, vm, dos);
            break;
        case ESC:
            restart_line(chars, vm, dos, '\\');
            break;
        default:
            if (chars->line_length >= limit) {
                echo_byte(vm, dos, BEL);
            } else {
                chars->line[chars->line_length++] = byte;
                echo_typed(vm, dos, byte);
                if (!chars->inserting && chars->template_at < chars->template_length) {
                    chars->template_at++;
                }
            }
            break;
        }
    }

    return false;
}

/* 0Ah: a line into DS:DX, its length at +1 and its characters from +2, CR after them. */
static chars_call_t buffered(DosChars *chars, Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint32_t at = cpu_offset(vm, regs->edx);
    uint8_t size = 0;
    bool interrupted;

    if (!cpu_read(vm, regs->ds, at, &size, 1) || size == 0) {
        return CharsAnswered;
    }
    /*
     * The template is what the buffer holds from the line before, when a CR
     * ends it within the buffer, as COMMAND.COM's keeps its last command
     * (D2's CT: F3 gave it back); anything else is none (PROVISIONAL).
     */
    if (!chars->line_active) {
        uint8_t kept = 0;
        uint8_t text[CHARS_LINE];
        uint8_t end = 0;

        (void) cpu_read(vm, regs->ds, cpu_offset(vm, at + 1U), &kept, 1);
        if (kept >= size || kept >= CHARS_LINE ||
            !cpu_read(vm, regs->ds, cpu_offset(vm, at + 2U), text, kept) ||
            !cpu_read(vm, regs->ds, cpu_offset(vm, at + 2U + kept), &end, 1) || end != CR) {
            kept = 0;
        }
        template_set(chars, text, kept);
    }
    if (!edit_line(chars, vm, dos, (uint8_t) (size - 1U), &interrupted)) {
        return interrupted ? broke(chars, vm, dos) : CharsWait;
    }

    uint8_t length = chars->line_length;
    uint8_t cr = CR;

    (void) cpu_write(vm, regs->ds, cpu_offset(vm, at + 1U), &length, 1);
    (void) cpu_write(vm, regs->ds, cpu_offset(vm, at + 2U), chars->line, length);
    (void) cpu_write(vm, regs->ds, cpu_offset(vm, at + 2U + length), &cr, 1);

    return CharsAnswered;
}

static chars_call_t read_answered(Vm *vm, GuestRegs *regs, uint32_t count)
{
    cpu_answer(vm, &regs->eax, count);
    set_flag(regs, CARRY, false);

    return CharsAnswered;
}

/*
 * 3Fh on CON in binary: CX bytes as the keys give them, both of an extended
 * key's, nothing shown and no ^C looked for; Ctrl+Break gives a ^C of its own.
 * It answers once it has them all, as on MS-DOS 4 (PROVISIONAL).
 */
static chars_call_t read_binary(DosChars *chars, Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint32_t want = cpu_offset(vm, regs->ecx);
    uint32_t at = cpu_offset(vm, regs->edx);

    while (chars->binary_done < want) {
        uint8_t byte = CTRL_C;

        if (!break_marked(chars, vm) && !next_byte(chars, vm, dos, true, &byte)) {
            return CharsWait;
        }
        (void) cpu_write(vm, regs->ds, cpu_offset(vm, at + chars->binary_done), &byte, 1);
        chars->binary_done++;
    }
    chars->binary_done = 0;

    return read_answered(vm, regs, want);
}

/* 3Fh on CON: CX bytes of the line, read whole first; nothing at all once CON has ended. */
static chars_call_t read_con(DosChars *chars, Vm *vm, Dos *dos, GuestRegs *regs)
{
    uint8_t *state = dos_device_state(vm, dos, (uint16_t) (regs->ebx & OFFSET_MASK));
    uint32_t want = cpu_offset(vm, regs->ecx);
    uint32_t at = cpu_offset(vm, regs->edx);
    bool interrupted;

    if (state == NULL || (*state & DOS_DEVICE_MORE) == 0) {
        return read_answered(vm, regs, 0);
    }
    if ((*state & DOS_DEVICE_BINARY) != 0) {
        return read_binary(chars, vm, dos, regs);
    }
    if (chars->cooked_taken >= chars->cooked_length) {
        static const uint8_t line_end[] = {CR, LF};

        /* DOS's own buffer keeps 3Fh's line before as its template (PROVISIONAL). */
        if (!chars->line_active) {
            template_set(chars, chars->line, chars->line_length);
        }
        if (!edit_line(chars, vm, dos, CHARS_LINE - 1U, &interrupted)) {
            return interrupted ? broke(chars, vm, dos) : CharsWait;
        }
        echo_byte(vm, dos, LF);
        chars->cooked_taken = 0;
        chars->cooked_length = chars->line_length;
        for (uint8_t i = 0; i < chars->line_length; i++) {
            chars->cooked[i] = chars->line[i];
        }
        /* A line that starts with ^Z is the end: its ^Z goes to the caller, counted as nothing. */
        if (chars->line_length != 0 && chars->line[0] == CTRL_Z) {
            uint8_t ctrl_z = CTRL_Z;

            if (want != 0) {
                (void) cpu_write(vm, regs->ds, at, &ctrl_z, 1);
            }
            *state &= (uint8_t) ~DOS_DEVICE_MORE;
            chars->cooked_length = 0;
            return read_answered(vm, regs, 0);
        }
        chars->cooked[chars->cooked_length++] = line_end[0];
        chars->cooked[chars->cooked_length++] = line_end[1];
    }

    uint16_t left = (uint16_t) (chars->cooked_length - chars->cooked_taken);
    uint16_t given = (uint16_t) (want < left ? want : left);

    (void) cpu_write(vm, regs->ds, at, &chars->cooked[chars->cooked_taken], given);
    chars->cooked_taken = (uint16_t) (chars->cooked_taken + given);

    return read_answered(vm, regs, given);
}

static chars_call_t function_of(DosChars *chars, Vm *vm, Dos *dos, GuestRegs *regs,
                                uint8_t function)
{
    switch (function) {
    case 0x01:
    case 0x07:
    case 0x08:
        return read_byte(chars, vm, dos, regs, function);
    case 0x06:
        return direct(chars, vm, dos, regs);
    case 0x0A:
        return buffered(chars, vm, dos, regs);
    default:
        return CharsAnswered;
    }
}

chars_call_t chars_call(DosChars *chars, Vm *vm, Dos *dos, GuestRegs *regs, bool con)
{
    uint8_t ah = (uint8_t) ((regs->eax >> 8) & 0xFFU);
    uint8_t al = (uint8_t) (regs->eax & 0xFFU);
    uint8_t byte;
    chars_call_t answer;

    /* The keyboard functions read handle 0, a file when a parent made it one; 3Fh on CON, keys. */
    chars->redirected = ah != 0x3F && !dos_handle_is_con(vm, dos, STDIN);

    switch (ah) {
    case 0x01:
    case 0x06:
    case 0x07:
    case 0x08:
    case 0x0A:
        return function_of(chars, vm, dos, regs, ah);
    case 0x0B:
        if (break_marked(chars, vm)) {
            return broke(chars, vm, dos);
        }
        if (!next_byte(chars, vm, dos, false, &byte)) {
            set_al(regs, 0x00);
            return CharsAnswered;
        }
        if (byte == CTRL_C && !chars->redirected && !chars->scan_pending) {
            (void) next_byte(chars, vm, dos, true, &byte);
            return broke(chars, vm, dos);
        }
        set_al(regs, 0xFF);
        return CharsAnswered;
    case 0x0C:
        if (!chars->flushed) {
            keyboard_flush(vm);
            chars->scan_pending = false;
            chars->flushed = true;
        }
        answer = function_of(chars, vm, dos, regs, al);
        chars->flushed = answer == CharsWait;
        return answer;
    case 0x33:
        if (al == 0x00) {
            regs->edx = (regs->edx & 0xFFFFFF00U) | (chars->break_on ? 1U : 0U);
            return CharsAnswered;
        }
        if (al == 0x01) {
            chars->break_on = (regs->edx & 0xFFU) != 0;
            return CharsAnswered;
        }
        return CharsNotOurs;
    case 0x3F:
        return con ? read_con(chars, vm, dos, regs) : CharsNotOurs;
    default:
        return CharsNotOurs;
    }
}
