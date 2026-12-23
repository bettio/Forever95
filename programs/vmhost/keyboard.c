/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The keys are the AT BIOS's, as D1KEY read them through INT 16h inside
 * Windows 95's DOS box (whose INT 9 and INT 16h are the machine's BIOS's):
 * a key's code is its scan code over its character, picked by Alt, then
 * Ctrl, then Shift, with Num Lock turning the keypad's digits on and Caps
 * Lock the letters' case; the grey keys, which come after E0h, carry E0h as
 * their character, Ctrl's code among them (73E0 for Ctrl+Left), and the grey
 * Enter and slash E00D and E02F. Ctrl+Break empties the buffer, puts 0000 in
 * it and marks 40:71. The buffer holds fifteen keys; one more is dropped.
 *
 * INT 16h's 00h-02h answer as the old BIOS did, with the grey keys' E0h made
 * 00h and the grey Enter and slash given their main keys' codes (D1KEY's
 * K3B); 10h-12h answer with them as they are. Alt with the keypad's digits
 * makes no key at all, as D1KEY's Alt, 6, 5 made none; Alt with a grey key
 * is its scan code plus 50h (PROVISIONAL: D1 typed none).
 */
#include "keyboard.h"

#define DATA 0x0040U
#define FLAGS 0x17U
#define HELD 0x18U
#define HEAD 0x1AU
#define TAIL 0x1CU
#define BREAK_MARK 0x71U
#define BUFFER_START 0x80U
#define BUFFER_END 0x82U
#define STATUS 0x96U
#define LIGHTS 0x97U

/* 40:17 */
#define RIGHT_SHIFT 0x01U
#define LEFT_SHIFT 0x02U
#define CTRL 0x04U
#define ALT 0x08U
#define SCROLL_ON 0x10U
#define NUM_ON 0x20U
#define CAPS_ON 0x40U
#define INSERT_ON 0x80U
/* 40:18 */
#define LEFT_CTRL 0x01U
#define LEFT_ALT 0x02U
#define SYSREQ_HELD 0x04U
#define SCROLL_HELD 0x10U
#define NUM_HELD 0x20U
#define CAPS_HELD 0x40U
#define INSERT_HELD 0x80U
/* 40:96 */
#define AFTER_E1 0x01U
#define AFTER_E0 0x02U
#define RIGHT_CTRL 0x04U
#define RIGHT_ALT 0x08U
/* 40:97's lights, and 40:71's mark */
#define LIGHT_SCROLL 0x01U
#define LIGHT_NUM 0x02U
#define LIGHT_CAPS 0x04U
#define BREAK_SEEN 0x80U

#define PREFIX_E0 0xE0U
#define PREFIX_E1 0xE1U
#define RELEASE 0x80U
#define SCAN_MASK 0x7FU

#define SCAN_ENTER 0x1CU
#define SCAN_CTRL 0x1DU
#define SCAN_LEFT_SHIFT 0x2AU
#define SCAN_SLASH 0x35U
#define SCAN_RIGHT_SHIFT 0x36U
#define SCAN_ALT 0x38U
#define SCAN_CAPS 0x3AU
#define SCAN_NUM 0x45U
#define SCAN_SCROLL 0x46U
#define SCAN_PAD_FIRST 0x47U
#define SCAN_PAD_LAST 0x53U
#define SCAN_INSERT 0x52U
#define GREY_ALT_SHIFT 0x50U
#define GREY 0xE0U

#define NONE 0x0000U

typedef struct
{
    uint16_t normal;
    uint16_t shift;
    uint16_t ctrl;
    uint16_t alt;
} KeyCodes;

/* A row a scan code, as the AT BIOS lists them. */
/* clang-format off */
static const KeyCodes codes[] = {
    {NONE, NONE, NONE, NONE},             /* 00 */
    {0x011B, 0x011B, 0x011B, 0x0100},     /* Esc */
    {0x0231, 0x0221, NONE, 0x7800},       /* 1 */
    {0x0332, 0x0340, 0x0300, 0x7900},     /* 2 */
    {0x0433, 0x0423, NONE, 0x7A00},       /* 3 */
    {0x0534, 0x0524, NONE, 0x7B00},       /* 4 */
    {0x0635, 0x0625, NONE, 0x7C00},       /* 5 */
    {0x0736, 0x075E, 0x071E, 0x7D00},     /* 6 */
    {0x0837, 0x0826, NONE, 0x7E00},       /* 7 */
    {0x0938, 0x092A, NONE, 0x7F00},       /* 8 */
    {0x0A39, 0x0A28, NONE, 0x8000},       /* 9 */
    {0x0B30, 0x0B29, NONE, 0x8100},       /* 0 */
    {0x0C2D, 0x0C5F, 0x0C1F, 0x8200},     /* - */
    {0x0D3D, 0x0D2B, NONE, 0x8300},       /* = */
    {0x0E08, 0x0E08, 0x0E7F, 0x0E00},     /* Backspace */
    {0x0F09, 0x0F00, 0x9400, 0xA500},     /* Tab */
    {0x1071, 0x1051, 0x1011, 0x1000},     /* Q */
    {0x1177, 0x1157, 0x1117, 0x1100},     /* W */
    {0x1265, 0x1245, 0x1205, 0x1200},     /* E */
    {0x1372, 0x1352, 0x1312, 0x1300},     /* R */
    {0x1474, 0x1454, 0x1414, 0x1400},     /* T */
    {0x1579, 0x1559, 0x1519, 0x1500},     /* Y */
    {0x1675, 0x1655, 0x1615, 0x1600},     /* U */
    {0x1769, 0x1749, 0x1709, 0x1700},     /* I */
    {0x186F, 0x184F, 0x180F, 0x1800},     /* O */
    {0x1970, 0x1950, 0x1910, 0x1900},     /* P */
    {0x1A5B, 0x1A7B, 0x1A1B, 0x1A00},     /* [ */
    {0x1B5D, 0x1B7D, 0x1B1D, 0x1B00},     /* ] */
    {0x1C0D, 0x1C0D, 0x1C0A, 0x1C00},     /* Enter */
    {NONE, NONE, NONE, NONE},             /* Ctrl */
    {0x1E61, 0x1E41, 0x1E01, 0x1E00},     /* A */
    {0x1F73, 0x1F53, 0x1F13, 0x1F00},     /* S */
    {0x2064, 0x2044, 0x2004, 0x2000},     /* D */
    {0x2166, 0x2146, 0x2106, 0x2100},     /* F */
    {0x2267, 0x2247, 0x2207, 0x2200},     /* G */
    {0x2368, 0x2348, 0x2308, 0x2300},     /* H */
    {0x246A, 0x244A, 0x240A, 0x2400},     /* J */
    {0x256B, 0x254B, 0x250B, 0x2500},     /* K */
    {0x266C, 0x264C, 0x260C, 0x2600},     /* L */
    {0x273B, 0x273A, NONE, 0x2700},       /* ; */
    {0x2827, 0x2822, NONE, 0x2800},       /* ' */
    {0x2960, 0x297E, NONE, 0x2900},       /* ` */
    {NONE, NONE, NONE, NONE},             /* left Shift */
    {0x2B5C, 0x2B7C, 0x2B1C, 0x2B00},     /* \ */
    {0x2C7A, 0x2C5A, 0x2C1A, 0x2C00},     /* Z */
    {0x2D78, 0x2D58, 0x2D18, 0x2D00},     /* X */
    {0x2E63, 0x2E43, 0x2E03, 0x2E00},     /* C */
    {0x2F76, 0x2F56, 0x2F16, 0x2F00},     /* V */
    {0x3062, 0x3042, 0x3002, 0x3000},     /* B */
    {0x316E, 0x314E, 0x310E, 0x3100},     /* N */
    {0x326D, 0x324D, 0x320D, 0x3200},     /* M */
    {0x332C, 0x333C, NONE, 0x3300},       /* , */
    {0x342E, 0x343E, NONE, 0x3400},       /* . */
    {0x352F, 0x353F, NONE, 0x3500},       /* / */
    {NONE, NONE, NONE, NONE},             /* right Shift */
    {0x372A, 0x372A, 0x9600, 0x3700},     /* keypad * */
    {NONE, NONE, NONE, NONE},             /* Alt */
    {0x3920, 0x3920, 0x3920, 0x3920},     /* Space */
    {NONE, NONE, NONE, NONE},             /* Caps Lock */
    {0x3B00, 0x5400, 0x5E00, 0x6800},     /* F1 */
    {0x3C00, 0x5500, 0x5F00, 0x6900},     /* F2 */
    {0x3D00, 0x5600, 0x6000, 0x6A00},     /* F3 */
    {0x3E00, 0x5700, 0x6100, 0x6B00},     /* F4 */
    {0x3F00, 0x5800, 0x6200, 0x6C00},     /* F5 */
    {0x4000, 0x5900, 0x6300, 0x6D00},     /* F6 */
    {0x4100, 0x5A00, 0x6400, 0x6E00},     /* F7 */
    {0x4200, 0x5B00, 0x6500, 0x6F00},     /* F8 */
    {0x4300, 0x5C00, 0x6600, 0x7000},     /* F9 */
    {0x4400, 0x5D00, 0x6700, 0x7100},     /* F10 */
    {NONE, NONE, NONE, NONE},             /* Num Lock */
    {NONE, NONE, NONE, NONE},             /* Scroll Lock */
    {0x4700, 0x4737, 0x7700, NONE},       /* keypad 7, Home */
    {0x4800, 0x4838, 0x8D00, NONE},       /* keypad 8, Up */
    {0x4900, 0x4939, 0x8400, NONE},       /* keypad 9, PgUp */
    {0x4A2D, 0x4A2D, 0x8E00, 0x4A00},     /* keypad - */
    {0x4B00, 0x4B34, 0x7300, NONE},       /* keypad 4, Left */
    {0x4C00, 0x4C35, 0x8F00, NONE},       /* keypad 5 */
    {0x4D00, 0x4D36, 0x7400, NONE},       /* keypad 6, Right */
    {0x4E2B, 0x4E2B, 0x9000, 0x4E00},     /* keypad + */
    {0x4F00, 0x4F31, 0x7500, NONE},       /* keypad 1, End */
    {0x5000, 0x5032, 0x9100, NONE},       /* keypad 2, Down */
    {0x5100, 0x5133, 0x7600, NONE},       /* keypad 3, PgDn */
    {0x5200, 0x5230, 0x9200, NONE},       /* keypad 0, Ins */
    {0x5300, 0x532E, 0x9300, NONE},       /* keypad ., Del */
    {NONE, NONE, NONE, NONE},             /* SysRq */
    {NONE, NONE, NONE, NONE},             /* 55 */
    {0x565C, 0x567C, NONE, NONE},         /* the 102nd key */
    {0x8500, 0x8700, 0x8900, 0x8B00},     /* F11 */
    {0x8600, 0x8800, 0x8A00, 0x8C00},     /* F12 */
};
/* clang-format on */

#define CODES (sizeof(codes) / sizeof(codes[0]))

static uint8_t get8(Vm *vm, uint16_t at)
{
    uint8_t value = 0;

    (void) cpu_low_read(vm, DATA, at, &value, 1);

    return value;
}

static void put8(Vm *vm, uint16_t at, uint8_t value)
{
    (void) cpu_low_write(vm, DATA, at, &value, 1);
}

static uint16_t get16(Vm *vm, uint16_t at)
{
    uint16_t value = 0;

    (void) cpu_low_read16(vm, DATA, at, &value);

    return value;
}

static void put16(Vm *vm, uint16_t at, uint16_t value)
{
    (void) cpu_low_write16(vm, DATA, at, value);
}

/* The offset after @p at in the buffer, from its end back to its start. */
static uint16_t after(Vm *vm, uint16_t at)
{
    uint16_t next = (uint16_t) (at + 2U);

    return next >= get16(vm, BUFFER_END) ? get16(vm, BUFFER_START) : next;
}

bool keyboard_room(Vm *vm)
{
    return after(vm, get16(vm, TAIL)) != get16(vm, HEAD);
}

static bool enqueue(Vm *vm, uint16_t code)
{
    uint16_t tail = get16(vm, TAIL);

    if (!keyboard_room(vm)) {
        return false;
    }
    put16(vm, tail, code);
    put16(vm, TAIL, after(vm, tail));

    return true;
}

static void set_bits(Vm *vm, uint16_t at, uint8_t bits, bool on)
{
    uint8_t value = get8(vm, at);

    put8(vm, at, (uint8_t) (on ? value | bits : value & ~bits));
}

/* A lock key's press toggles its state and light once, however long it is held. */
static void lock_key(Vm *vm, bool down, uint8_t on, uint8_t held, uint8_t light)
{
    if (down && (get8(vm, HELD) & held) == 0) {
        put8(vm, FLAGS, (uint8_t) (get8(vm, FLAGS) ^ on));
        put8(vm, LIGHTS, (uint8_t) (get8(vm, LIGHTS) ^ light));
    }
    set_bits(vm, HELD, held, down);
}

/* The flags a Ctrl or Alt on either side sets, and the one both sides share. */
static void side_key(Vm *vm, bool down, bool right, uint8_t left_bit, uint8_t right_bit,
                     uint8_t either)
{
    if (right) {
        set_bits(vm, STATUS, right_bit, down);
    } else {
        set_bits(vm, HELD, left_bit, down);
    }
    set_bits(vm, FLAGS, either,
             (get8(vm, HELD) & left_bit) != 0 || (get8(vm, STATUS) & right_bit) != 0);
}

/* A grey key's code: its scan code over E0h, or Alt's, scan code plus 50h. */
static uint16_t grey_code(uint8_t scan, uint8_t flags)
{
    if (scan == SCAN_ENTER) {
        return (flags & ALT) != 0 ? 0xA600U : (flags & CTRL) != 0 ? 0xE00AU : 0xE00DU;
    }
    if (scan == SCAN_SLASH) {
        return (flags & ALT) != 0 ? 0xA400U : (flags & CTRL) != 0 ? 0x9500U : 0xE02FU;
    }
    if ((flags & ALT) != 0) {
        return (uint16_t) ((scan + GREY_ALT_SHIFT) << 8);
    }

    uint16_t code = (flags & CTRL) != 0 ? codes[scan].ctrl : codes[scan].normal;

    return code == NONE ? NONE : (uint16_t) ((code & 0xFF00U) | GREY);
}

static uint16_t main_code(uint8_t scan, uint8_t flags)
{
    const KeyCodes *row = &codes[scan];
    bool shifted = (flags & (LEFT_SHIFT | RIGHT_SHIFT)) != 0;
    uint8_t ascii = (uint8_t) (row->normal & 0xFFU);

    if ((flags & ALT) != 0) {
        return row->alt;
    }
    if ((flags & CTRL) != 0) {
        return row->ctrl;
    }
    if (((flags & NUM_ON) != 0 && scan >= SCAN_PAD_FIRST && scan <= SCAN_PAD_LAST) ||
        ((flags & CAPS_ON) != 0 && ascii >= 'a' && ascii <= 'z')) {
        shifted = !shifted;
    }

    return shifted ? row->shift : row->normal;
}

static bool ctrl_break(Vm *vm)
{
    put16(vm, HEAD, get16(vm, BUFFER_START));
    put16(vm, TAIL, get16(vm, BUFFER_START));
    (void) enqueue(vm, 0x0000);
    set_bits(vm, BREAK_MARK, BREAK_SEEN, true);

    return true;
}

bool keyboard_byte(Vm *vm, uint8_t byte)
{
    uint8_t status = get8(vm, STATUS);
    bool grey = (status & AFTER_E0) != 0;
    bool down = (byte & RELEASE) == 0;
    uint8_t scan = (uint8_t) (byte & SCAN_MASK);
    bool broke = false;

    if (byte == PREFIX_E0) {
        set_bits(vm, STATUS, AFTER_E0, true);
        return false;
    }
    if (byte == PREFIX_E1) {
        set_bits(vm, STATUS, AFTER_E1, true);
        return false;
    }
    /* Pause's E1 1D 45 E1 9D C5: the 1D is part of it, and the rest ends it, which waits for
     * nothing here. */
    if ((status & AFTER_E1) != 0) {
        if (scan != SCAN_CTRL) {
            set_bits(vm, STATUS, AFTER_E1, false);
        }
        return false;
    }
    set_bits(vm, STATUS, AFTER_E0, false);

    switch (scan) {
    case SCAN_LEFT_SHIFT:
    case SCAN_RIGHT_SHIFT:
        /* The shifts a keyboard sends around a grey key are not keys. */
        if (!grey) {
            set_bits(vm, FLAGS, scan == SCAN_LEFT_SHIFT ? LEFT_SHIFT : RIGHT_SHIFT, down);
        }
        return false;
    case SCAN_CTRL:
        side_key(vm, down, grey, LEFT_CTRL, RIGHT_CTRL, CTRL);
        return false;
    case SCAN_ALT:
        side_key(vm, down, grey, LEFT_ALT, RIGHT_ALT, ALT);
        return false;
    case SCAN_CAPS:
        lock_key(vm, down, CAPS_ON, CAPS_HELD, LIGHT_CAPS);
        return false;
    case SCAN_NUM:
        lock_key(vm, down, NUM_ON, NUM_HELD, LIGHT_NUM);
        return false;
    case SCAN_SCROLL:
        if (grey) {
            broke = down && ctrl_break(vm);
        } else {
            lock_key(vm, down, SCROLL_ON, SCROLL_HELD, LIGHT_SCROLL);
        }
        return broke;
    default:
        break;
    }
    if (scan == SCAN_INSERT) {
        bool insert = grey || ((get8(vm, FLAGS) & NUM_ON) == 0) ==
                                  ((get8(vm, FLAGS) & (LEFT_SHIFT | RIGHT_SHIFT)) == 0);

        if (insert && (get8(vm, FLAGS) & (CTRL | ALT)) == 0) {
            lock_key(vm, down, INSERT_ON, INSERT_HELD, 0);
        }
    }
    if (!down || scan >= CODES) {
        return false;
    }

    uint8_t flags = get8(vm, FLAGS);

    bool grey_key = (scan >= SCAN_PAD_FIRST && scan <= SCAN_PAD_LAST) || scan == SCAN_ENTER ||
                    scan == SCAN_SLASH;

    /* The other keys after E0h (Print Screen's 37h among them) make no key. */
    if (grey && !grey_key) {
        return false;
    }

    uint16_t code = grey ? grey_code(scan, flags) : main_code(scan, flags);

    if (code != NONE) {
        (void) enqueue(vm, code);
    }

    return false;
}

static void set_flag(GuestRegs *regs, uint32_t flag, bool on)
{
    regs->eflags = on ? regs->eflags | flag : regs->eflags & ~flag;
}

static void set_ax(GuestRegs *regs, uint16_t value)
{
    regs->eax = (regs->eax & 0xFFFF0000U) | value;
}

/* What the old functions give for a key only the enhanced keyboard has. */
static uint16_t old_code(uint16_t code)
{
    if (code == 0xE00DU || code == 0xE00AU) {
        return (uint16_t) (0x1C00U | (code & 0xFFU));
    }
    if (code == 0xE02FU) {
        return 0x352FU;
    }
    if ((code & 0xFFU) == GREY && (code & 0xFF00U) != 0) {
        return (uint16_t) (code & 0xFF00U);
    }

    return code;
}

/* A key read: taken out, or left for a peek; the old functions' code or the enhanced one. */
static keyboard_call_t read_key(Vm *vm, GuestRegs *regs, bool take, bool enhanced)
{
    uint16_t head = get16(vm, HEAD);

    if (head == get16(vm, TAIL)) {
        if (take) {
            return KeyboardWait;
        }
        set_flag(regs, CPU_FLAG_ZERO, true);
        return KeyboardAnswered;
    }

    uint16_t code = get16(vm, head);

    if (take) {
        put16(vm, HEAD, after(vm, head));
    }
    set_ax(regs, enhanced ? code : old_code(code));
    set_flag(regs, CPU_FLAG_ZERO, false);

    return KeyboardAnswered;
}

static bool dos_read(Vm *vm, uint16_t *code_out, bool take)
{
    uint16_t head = get16(vm, HEAD);

    if (head == get16(vm, TAIL)) {
        return false;
    }
    *code_out = old_code(get16(vm, head));
    if (take) {
        put16(vm, HEAD, after(vm, head));
    }

    return true;
}

bool keyboard_take(Vm *vm, uint16_t *code_out)
{
    return dos_read(vm, code_out, true);
}

bool keyboard_peek(Vm *vm, uint16_t *code_out)
{
    return dos_read(vm, code_out, false);
}

void keyboard_flush(Vm *vm)
{
    put16(vm, HEAD, get16(vm, TAIL));
}

bool keyboard_put_char(Vm *vm, uint8_t c)
{
    for (uint32_t column = 0; c != 0 && column < 3U; column++) {
        for (uint32_t scan = 0; scan < CODES; scan++) {
            const KeyCodes *key = &codes[scan];
            uint16_t code = column == 0 ? key->normal : (column == 1 ? key->shift : key->ctrl);

            if (code != NONE && (code & 0xFFU) == c) {
                return enqueue(vm, code);
            }
        }
    }

    return enqueue(vm, c);
}

keyboard_call_t keyboard_call(Vm *vm, GuestRegs *regs)
{
    uint8_t ah = (uint8_t) ((regs->eax >> 8) & 0xFFU);
    uint8_t held = get8(vm, HELD);
    uint8_t status = get8(vm, STATUS);

    switch (ah) {
    case 0x00:
    case 0x10:
        return read_key(vm, regs, true, ah == 0x10);
    case 0x01:
    case 0x11:
        return read_key(vm, regs, false, ah == 0x11);
    case 0x02:
        regs->eax = (regs->eax & 0xFFFFFF00U) | get8(vm, FLAGS);
        return KeyboardAnswered;
    case 0x12:
        set_ax(regs,
               (uint16_t) ((((held & (LEFT_CTRL | LEFT_ALT | SCROLL_HELD | NUM_HELD | CAPS_HELD)) |
                             (status & (RIGHT_CTRL | RIGHT_ALT)) |
                             ((held & SYSREQ_HELD) != 0 ? 0x80U : 0U))
                            << 8) |
                           get8(vm, FLAGS)));
        return KeyboardAnswered;
    case 0x05:
        regs->eax = (regs->eax & 0xFFFFFF00U) | (enqueue(vm, (uint16_t) regs->ecx) ? 0U : 1U);
        return KeyboardAnswered;
    default:
        return KeyboardNotOurs;
    }
}
