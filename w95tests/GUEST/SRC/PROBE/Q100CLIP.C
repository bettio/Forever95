/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * The clipboard as Windows 95 keeps formats other than text: the order it
 * offers them in, what it makes of one from another, whose a block or bitmap
 * is once it was put there, what a second reader is handed, a format put
 * twice, delayed rendering, how many formats and how many bytes it holds,
 * and GetClipboardFormatNameA. Every phase announces itself on a "phase"
 * line:
 *   - names: GetClipboardFormatNameA for a registered name with room to
 *     spare, exact room, one short, one byte and none; for CF_TEXT and CF_DIB,
 *     a number nobody registered, 0 and a registered window message's
 *     number; the answer and the last error each time;
 *   - order1, order2, oem, both, locale, bmtext: formats put in several
 *     orders (text first or last, a registered one, a DIB, a bitmap, CF_OEMTEXT
 *     alone and beside CF_TEXT, CF_LOCALE put by hand) and the order
 *     EnumClipboardFormats then gives, with what CF_TEXT, CF_OEMTEXT and
 *     CF_LOCALE read as;
 *   - dib, dib8, dib24: CF_BITMAP put and CF_DIB read, and an 8-bit and a
 *     24-bit CF_DIB put and CF_BITMAP and CF_PALETTE read: the header, the
 *     pixels' CRC, the bitmap's size and depth, the palette's entries;
 *   - ownblk: the program's block and bitmap after SetClipboardData (its size,
 *     flags, whether the clipboard reads a byte changed in it afterwards)
 *     and after the next EmptyClipboard;
 *   - twice: CF_TEXT and a registered format each put twice in one opening:
 *     the answers, the first blocks after, the order and what is read;
 *   - reader: the handles GetClipboardData gives this process twice in one
 *     opening and in the next, and those a child process is given for the
 *     same data (text, a registered format, a bitmap), then after the data
 *     changed;
 *   - delay: CF_TEXT and a registered format put with no data, read
 *     (WM_RENDERFORMAT to their owner), then again and their owner destroyed
 *     (WM_RENDERALLFORMATS); CF_OEMTEXT from a delayed CF_TEXT;
 *   - delay3: the same put by a child's window, the child then ending with
 *     its window never destroyed by it: what is offered and read after;
 *   - mfpict: CF_METAFILEPICT put: the picture read back, its metafile's
 *     handle and size, and whether CF_ENHMETAFILE is offered;
 *   - many, big, bigtext: forty registered formats at once; 2 MB, a 640 by
 *     480 24-bit DIB and 1 MB at once, CF_BITMAP from that DIB; 100 KB of text
 *     and its CF_OEMTEXT.
 *
 * The clipboard is the machine's: the probe first keeps every format it finds
 * held in a block (a bitmap or palette through CF_DIB, which brings them back;
 * a metafile, an owner-display or private format cannot be kept), empties
 * it, and at its end puts back what it kept, saying restored=1 or naming what
 * it lost. The second reader and the delayed owner are this program started
 * again ("/q100ckid 1" and "/q100ckid 2"), which answer through the mapping
 * W95T_Q100CLIP, write no line and end themselves at 4 s. The windows are
 * never shown; only the clipboard messages they get are traced. Handles are
 * printed as how they relate (same, new, null), never as numbers.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBEMS.H"

#define Q100C_ID "Q100CLIP"
#define Q100C_KID_WORD "/q100ckid"
#define Q100C_MAP_NAME "W95T_Q100CLIP"
#define Q100C_CLASS "W95T_Q100CLIP"
#define Q100C_SENTINEL 0x0000A5A5UL
#define Q100C_LATE_MS 30000UL
#define Q100C_KID_LIFE_MS 4000UL
#define Q100C_KID_WAIT_MS 6000UL
#define Q100C_KID_CODE 0x10000000UL
#define Q100C_GUARD_CODE 0x100DEAD0UL
#define Q100C_DONE 0x100D0E00UL
#define Q100C_STOPPED 0xDEADDEADUL
#define Q100C_FLAGS (GMEM_MOVEABLE | GMEM_DDESHARE)

#define Q100C_KEEP_MAX 24
#define Q100C_KEEP_BYTES (4UL * 1024 * 1024)
#define Q100C_LIST_MAX 64
#define Q100C_SHOWN 12
#define Q100C_MANY 40
#define Q100C_BIG (2UL * 1024 * 1024)
#define Q100C_MEDIUM (1024UL * 1024)
#define Q100C_EDGE 4096UL
#define Q100C_TEXT_BIG (100UL * 1024)
#define Q100C_SCREEN_W 640
#define Q100C_SCREEN_H 480

#ifndef CF_LOCALE
#define CF_LOCALE 16
#endif
#ifndef WM_RENDERFORMAT
#define WM_RENDERFORMAT 0x0305
#endif

/* The child's answers, one slot each. */
#define Q100C_SLOT_OPEN 2
#define Q100C_SLOT_TEXT 3
#define Q100C_SLOT_TEXT2 4
#define Q100C_SLOT_SIZE 5
#define Q100C_SLOT_SAME 6
#define Q100C_SLOT_ONE 7
#define Q100C_SLOT_ONE_SIZE 8
#define Q100C_SLOT_BITMAP 9
#define Q100C_SLOT_BITMAP_TYPE 10
#define Q100C_SLOT_CLOSE 11
#define Q100C_SLOT_TEXT3 12

/* What the child is: a second reader, or a delayed formats' owner that ends without rendering. */
#define Q100C_KID_READER 1
#define Q100C_KID_DELAYED 2

/* The delayed owner's answers. */
#define Q100C_SLOT_D_WINDOW 2
#define Q100C_SLOT_D_OPEN 3
#define Q100C_SLOT_D_TEXT 4
#define Q100C_SLOT_D_ERROR 5
#define Q100C_SLOT_D_ONE 6
#define Q100C_SLOT_D_CLOSE 7
#define Q100C_SLOT_D_ASKED 8

typedef struct Q100CKept
{
    UINT format;
    HGLOBAL copy;
} Q100CKept;

static DWORD q100c_started;
static const char *q100c_phase_name = "-";
static HWND q100c_own;
static HWND q100c_late;
static UINT q100c_one;
static UINT q100c_two;
static DWORD *q100c_slots;
static HDC q100c_screen;
static Q100CKept q100c_kept[Q100C_KEEP_MAX];
static DWORD q100c_kept_count;
static char q100c_lost[25];
static DWORD q100c_lost_length;
static UINT q100c_list[Q100C_LIST_MAX];
static UINT q100c_many[Q100C_MANY];

/* ---- lines ------------------------------------------------------------------------------ */

static void q100c_arm(void)
{
    SetLastError(Q100C_SENTINEL);
}

static int q100c_too_late(const char *name)
{
    if (GetTickCount() - q100c_started < Q100C_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", name);
    probe_end();
    return 1;
}

static void q100c_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    q100c_phase_name = name;
}

static void q100c_put_decimal(char *text, DWORD *length, DWORD value)
{
    char digits[10];
    DWORD count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (count > 0) {
        text[(*length)++] = digits[--count];
    }
}

/* A format as its number, p1 or p2 for the probe's own, r for another registered one. */
static void q100c_format_token(UINT format, char *text, DWORD *length)
{
    if (format == q100c_one && format != 0) {
        text[(*length)++] = 'p';
        text[(*length)++] = '1';
    } else if (format == q100c_two && format != 0) {
        text[(*length)++] = 'p';
        text[(*length)++] = '2';
    } else if (format >= 0xC000) {
        text[(*length)++] = 'r';
    } else {
        q100c_put_decimal(text, length, format);
    }
}

/* A handle as it relates to the one the probe expected: null, same or new. */
static const char *q100c_relation(HANDLE handle, HANDLE expected)
{
    if (handle == NULL) {
        return "null";
    }
    return handle == expected ? "same" : "new";
}

static void q100c_put_line(const char *call, HANDLE answer, HANDLE given, DWORD error)
{
    probe_start("put");
    probe_str("f", q100c_phase_name);
    probe_str("c", call);
    probe_str("r", q100c_relation(answer, given));
    probe_hex("e", error);
    probe_end();
}

static void q100c_ret(const char *call, DWORD answer, DWORD error)
{
    probe_start("ret");
    probe_str("f", q100c_phase_name);
    probe_str("c", call);
    probe_hex("r", answer);
    probe_hex("e", error);
    probe_end();
}

/*
 * The formats offered now, the clipboard open: CountClipboardFormats, how
 * many EnumClipboardFormats walks, the first twelve as tokens, and which of
 * ten formats IsClipboardFormatAvailable says yes to, as ten digits.
 */
static void q100c_list_line(const char *at)
{
    static const UINT asked[10] = {CF_TEXT,         CF_BITMAP,  CF_METAFILEPICT, CF_OEMTEXT,
                                   CF_DIB,          CF_PALETTE, CF_ENHMETAFILE,  CF_LOCALE,
                                   CF_UNICODETEXT,  0};
    char first[25];
    char second[25];
    char available[12];
    DWORD count = (DWORD) CountClipboardFormats();
    DWORD walked = 0;
    DWORD length = 0;
    DWORD index;
    UINT format = 0;

    while (walked < Q100C_LIST_MAX) {
        format = EnumClipboardFormats(format);
        if (format == 0) {
            break;
        }
        q100c_list[walked++] = format;
    }
    for (index = 0; index < walked && index < Q100C_SHOWN / 2; index++) {
        if (index != 0) {
            first[length++] = ',';
        }
        q100c_format_token(q100c_list[index], first, &length);
    }
    first[length] = '\0';
    length = 0;
    for (index = Q100C_SHOWN / 2; index < walked && index < Q100C_SHOWN; index++) {
        if (index != Q100C_SHOWN / 2) {
            second[length++] = ',';
        }
        q100c_format_token(q100c_list[index], second, &length);
    }
    second[length] = '\0';
    for (index = 0; index < 10; index++) {
        UINT asked_format = index < 9 ? asked[index] : q100c_one;

        available[index] = (char) (IsClipboardFormatAvailable(asked_format) ? '1' : '0');
    }
    available[10] = '\0';
    probe_start("ord");
    probe_str("f", q100c_phase_name);
    probe_str("at", at);
    probe_u32("n", count);
    probe_u32("k", walked);
    probe_str("e", walked != 0 ? first : "-");
    if (walked > Q100C_SHOWN / 2) {
        probe_str("e2", second);
    }
    probe_end();
    probe_start("ordv");
    probe_str("f", q100c_phase_name);
    probe_str("at", at);
    probe_str("av", available);
    probe_end();
}

/* A block of the clipboard's flags holding @p size bytes of @p bytes, NULL when there is none. */
static HGLOBAL q100c_block(const void *bytes, DWORD size)
{
    HGLOBAL block = GlobalAlloc(Q100C_FLAGS, size);
    BYTE *target;
    DWORD index;

    if (block == NULL) {
        return NULL;
    }
    target = (BYTE *) GlobalLock(block);
    if (target == NULL) {
        GlobalFree(block);
        return NULL;
    }
    for (index = 0; index < size; index++) {
        target[index] = ((const BYTE *) bytes)[index];
    }
    GlobalUnlock(block);
    return block;
}

static HGLOBAL q100c_text_block(const char *text)
{
    return q100c_block(text, (DWORD) lstrlenA(text) + 1);
}

static HANDLE q100c_put(UINT format, HANDLE data, const char *call)
{
    HANDLE answer;

    q100c_arm();
    answer = SetClipboardData(format, data);
    q100c_put_line(call, answer, data, GetLastError());
    return answer;
}

/*
 * What a format reads as: its handle against the one put, its size, and the
 * CRC and first bytes of its @p length bytes (0: up to and with its first
 * NUL), as text or in hex. GlobalSize may count bytes past the data, which no
 * CRC here reads.
 */
static void q100c_data_line(UINT format, HANDLE expected, const char *call, int as_text,
                            DWORD length)
{
    static const char digits[] = "0123456789ABCDEF";
    HANDLE data;
    DWORD error;
    DWORD size = 0;
    DWORD crc = 0;
    const BYTE *bytes = NULL;
    char shown[25];
    DWORD index;

    q100c_arm();
    data = GetClipboardData(format);
    error = GetLastError();
    shown[0] = '\0';
    if (data != NULL) {
        size = (DWORD) GlobalSize(data);
        bytes = (const BYTE *) GlobalLock(data);
    }
    if (bytes != NULL) {
        if (length == 0) {
            while (length < size && bytes[length] != 0) {
                length++;
            }
            length += length < size;
        } else if (length > size) {
            length = size;
        }
        crc = probe_crc32(0, bytes, length);
        if (as_text) {
            for (index = 0; index < 24 && index < length && bytes[index] != 0; index++) {
                BYTE value = bytes[index];

                shown[index] = (char) (value < ' ' || value > '~' ? '?' : value);
            }
            shown[index] = '\0';
        } else {
            for (index = 0; index < 12 && index < length; index++) {
                shown[2 * index] = digits[bytes[index] >> 4];
                shown[2 * index + 1] = digits[bytes[index] & 15];
            }
            shown[2 * index] = '\0';
        }
        GlobalUnlock(data);
    }
    probe_start("data");
    probe_str("f", q100c_phase_name);
    probe_str("c", call);
    probe_str("h", q100c_relation(data, expected));
    probe_hex("e", error);
    probe_u32("sz", size);
    probe_hex("crc", crc);
    probe_str("t", shown);
    probe_end();
}

static int q100c_open(const char *call)
{
    DWORD answer;

    q100c_arm();
    answer = (DWORD) OpenClipboard(q100c_own);
    if (!answer) {
        q100c_ret(call, answer, GetLastError());
    }
    return answer != 0;
}

/* Opened, emptied, and open: the start of every case that puts something. */
static int q100c_fresh(void)
{
    if (!q100c_open("open")) {
        return 0;
    }
    EmptyClipboard();
    return 1;
}

/* ---- the windows ------------------------------------------------------------------------ */

/* The delayed formats' text, rendered when asked for one or, at the owner's end, for all. */
static void q100c_render(HWND window, UINT format, int all)
{
    HANDLE answer;
    HGLOBAL block;
    DWORD error;

    if (format == CF_TEXT) {
        block = q100c_text_block(all ? "Late text" : "Delayed text");
    } else {
        block = q100c_text_block(all ? "Late one" : "Delayed one");
    }
    q100c_arm();
    answer = SetClipboardData(format, block);
    error = GetLastError();
    probe_start("render");
    probe_str("f", q100c_phase_name);
    probe_window("w", window);
    probe_u32("fmt", format == q100c_one ? 1 : format == CF_TEXT ? 0 : 2);
    probe_str("r", q100c_relation(answer, block));
    probe_hex("e", error);
    probe_end();
}

/* WM_RENDERALLFORMATS: open, still the owner, both formats, closed. */
static void q100c_render_all(HWND window)
{
    DWORD opened;
    DWORD owner;
    DWORD closed;

    q100c_arm();
    opened = (DWORD) OpenClipboard(window);
    owner = (DWORD) (GetClipboardOwner() == window);
    probe_start("renderall");
    probe_str("f", q100c_phase_name);
    probe_u32("open", opened);
    probe_hex("e", GetLastError());
    probe_u32("owner", owner);
    probe_end();
    if (opened) {
        q100c_render(window, CF_TEXT, 1);
        q100c_render(window, q100c_one, 1);
        q100c_arm();
        closed = (DWORD) CloseClipboard();
        q100c_ret("rclose", closed, GetLastError());
    }
}

static LRESULT CALLBACK q100c_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    LRESULT result = 0;

    if (!probe_quiet && (message == WM_DESTROY || (message >= 0x0305 && message <= 0x030E))) {
        probe_trace(kind, window, message, wparam, lparam);
    }
    if (message == WM_RENDERFORMAT) {
        q100c_render(window, (UINT) wparam, 0);
    } else if (message == WM_RENDERALLFORMATS) {
        q100c_render_all(window);
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    probe_ms_leave();
    return result;
}

static HWND q100c_window(const char *name)
{
    HWND window = CreateWindowExA(0, Q100C_CLASS, name, WS_OVERLAPPED, 0, 0, 64, 48, NULL, NULL,
                                  GetModuleHandleA(NULL), NULL);

    if (window != NULL) {
        probe_name_window(window, name);
    }
    return window;
}

/* ---- what the clipboard held, kept and put back ----------------------------------------- */

/* Formats whose data is a handle, not a block: kept through CF_DIB or not at all. */
static int q100c_handle_format(UINT format)
{
    return format == CF_BITMAP || format == CF_METAFILEPICT || format == CF_PALETTE ||
           format == CF_ENHMETAFILE || format == CF_OWNERDISPLAY || format == CF_DSPBITMAP ||
           format == CF_DSPMETAFILEPICT || format == CF_DSPENHMETAFILE ||
           (format >= CF_PRIVATEFIRST && format <= CF_PRIVATELAST) ||
           (format >= CF_GDIOBJFIRST && format <= CF_GDIOBJLAST);
}

static void q100c_lose(UINT format)
{
    if (q100c_lost_length + 6 < sizeof(q100c_lost)) {
        if (q100c_lost_length != 0) {
            q100c_lost[q100c_lost_length++] = ',';
        }
        q100c_format_token(format, q100c_lost, &q100c_lost_length);
    }
    q100c_lost[q100c_lost_length] = '\0';
}

/* A copy of one format's block, kept for the end. */
static void q100c_keep_one(UINT format)
{
    HANDLE data = GetClipboardData(format);
    DWORD size = data != NULL ? (DWORD) GlobalSize(data) : 0;
    const BYTE *bytes;
    HGLOBAL copy;

    if (size == 0 || size > Q100C_KEEP_BYTES || q100c_kept_count == Q100C_KEEP_MAX) {
        q100c_lose(format);
        return;
    }
    bytes = (const BYTE *) GlobalLock(data);
    copy = bytes != NULL ? q100c_block(bytes, size) : NULL;
    if (bytes != NULL) {
        GlobalUnlock(data);
    }
    if (copy == NULL) {
        q100c_lose(format);
        return;
    }
    q100c_kept[q100c_kept_count].format = format;
    q100c_kept[q100c_kept_count].copy = copy;
    q100c_kept_count++;
}

/*
 * Every format the clipboard holds now: a block's bytes copied; a bitmap or
 * a palette kept when CF_DIB is offered beside it, since putting the DIB back
 * brings them back; anything else lost. Then the clipboard emptied.
 */
static void q100c_keep(void)
{
    DWORD walked = 0;
    DWORD dib = 0;
    DWORD text = 0xFFFFFFFFUL;
    DWORD index;
    HANDLE data;
    UINT format = 0;

    q100c_lost[0] = '\0';
    q100c_lost_length = 0;
    if (!q100c_open("keepopen")) {
        return;
    }
    q100c_list_line("found");
    while (walked < Q100C_LIST_MAX) {
        format = EnumClipboardFormats(format);
        if (format == 0) {
            break;
        }
        q100c_list[walked++] = format;
        dib |= format == CF_DIB;
    }
    for (index = 0; index < walked; index++) {
        if (q100c_handle_format(q100c_list[index])) {
            if (!dib || (q100c_list[index] != CF_BITMAP && q100c_list[index] != CF_PALETTE)) {
                q100c_lose(q100c_list[index]);
            }
        } else {
            q100c_keep_one(q100c_list[index]);
        }
    }
    data = GetClipboardData(CF_TEXT);
    if (data != NULL) {
        const char *bytes = (const char *) GlobalLock(data);

        if (bytes != NULL) {
            text = (DWORD) lstrlenA(bytes);
            GlobalUnlock(data);
        }
    }
    EmptyClipboard();
    CloseClipboard();
    probe_start("keep");
    probe_u32("n", walked);
    probe_u32("kept", q100c_kept_count);
    probe_s32("text", (long) text);
    probe_str("lost", q100c_lost_length != 0 ? q100c_lost : "-");
    probe_end();
}

static void q100c_restore(void)
{
    DWORD put = 0;
    DWORD index;
    DWORD count;

    if (!q100c_open("restopen")) {
        probe_start("restore");
        probe_u32("restored", 0);
        probe_end();
        return;
    }
    EmptyClipboard();
    for (index = 0; index < q100c_kept_count; index++) {
        if (SetClipboardData(q100c_kept[index].format, q100c_kept[index].copy) != NULL) {
            put++;
        } else {
            GlobalFree(q100c_kept[index].copy);
        }
    }
    CloseClipboard();
    count = 0;
    if (q100c_open("restopen2")) {
        q100c_list_line("restored");
        count = (DWORD) CountClipboardFormats();
        CloseClipboard();
    }
    probe_start("restore");
    probe_u32("kept", q100c_kept_count);
    probe_u32("put", put);
    probe_u32("n", count);
    probe_u32("restored", (DWORD) (put == q100c_kept_count && q100c_lost_length == 0));
    probe_str("lost", q100c_lost_length != 0 ? q100c_lost : "-");
    probe_end();
}

/* ---- names ------------------------------------------------------------------------------ */

static void q100c_name_line(const char *call, UINT format, int room)
{
    char name[40];
    char shown[25];
    DWORD index;
    int answer;
    DWORD error;

    for (index = 0; index < sizeof(name); index++) {
        name[index] = 'Z';
    }
    q100c_arm();
    answer = GetClipboardFormatNameA(format, name, room);
    error = GetLastError();
    for (index = 0; index < 24 && name[index] != '\0' && name[index] != 'Z'; index++) {
        shown[index] = name[index];
    }
    shown[index] = '\0';
    probe_start("name");
    probe_str("c", call);
    probe_s32("r", answer);
    probe_hex("e", error);
    probe_s32("room", room);
    probe_str("t", index != 0 ? shown : "-");
    probe_u32("nul", (DWORD) (index < sizeof(name) && name[index] == '\0'));
    probe_end();
}

static void q100c_names(void)
{
    UINT format;
    UINT message;
    int length;

    q100c_phase("names");
    format = RegisterClipboardFormatA("W95T Q100 Name");
    message = RegisterWindowMessageA("W95T Q100 Message");
    length = lstrlenA("W95T Q100 Name");
    q100c_name_line("spare", format, 32);
    q100c_name_line("exact", format, length + 1);
    q100c_name_line("short", format, length);
    q100c_name_line("one", format, 1);
    q100c_name_line("zero", format, 0);
    q100c_name_line("text", CF_TEXT, 32);
    q100c_name_line("dib", CF_DIB, 32);
    q100c_name_line("none", 0xFFFE, 32);
    q100c_name_line("format0", 0, 32);
    q100c_name_line("message", message, 32);
}

/* ---- the order of formats --------------------------------------------------------------- */

/* A packed 2 by 2 24-bit DIB, its rows padded to 8 bytes. */
static HGLOBAL q100c_small_dib(void)
{
    static BYTE packed[40 + 2 * 8];
    DWORD index;

    probe_zero(packed, sizeof(packed));
    packed[0] = 40;
    packed[4] = 2;
    packed[8] = 2;
    packed[12] = 1;
    packed[14] = 24;
    for (index = 0; index < 6; index++) {
        packed[40 + index] = (BYTE) (0x10 + index);
        packed[48 + index] = (BYTE) (0x20 + index);
    }
    return q100c_block(packed, sizeof(packed));
}

static void q100c_order(const char *name, int text_first)
{
    HGLOBAL text;
    HGLOBAL one;
    HGLOBAL dib;

    q100c_phase(name);
    if (!q100c_fresh()) {
        return;
    }
    text = q100c_text_block("Alpha");
    one = q100c_text_block("One data");
    dib = q100c_small_dib();
    if (text_first) {
        q100c_put(CF_TEXT, text, "text");
    }
    q100c_put(q100c_one, one, "one");
    q100c_put(CF_DIB, dib, "dib");
    if (!text_first) {
        q100c_put(CF_TEXT, text, "text");
    }
    q100c_list_line("open");
    CloseClipboard();
    if (q100c_open("reopen")) {
        q100c_list_line("closed");
        CloseClipboard();
    }
}

/* CF_OEMTEXT alone: what CF_TEXT and CF_LOCALE are made of it. */
static void q100c_oem(void)
{
    static const char oem[] = {'A', 'b', (char) 0x82, (char) 0x84, 'z', '\0'};
    HGLOBAL block;

    q100c_phase("oem");
    if (!q100c_fresh()) {
        return;
    }
    block = q100c_block(oem, sizeof(oem));
    q100c_put(CF_OEMTEXT, block, "oem");
    CloseClipboard();
    if (q100c_open("reopen")) {
        q100c_list_line("closed");
        q100c_data_line(CF_OEMTEXT, block, "oem", 0, 0);
        q100c_data_line(CF_TEXT, NULL, "text", 0, 0);
        q100c_data_line(CF_LOCALE, NULL, "locale", 0, 4);
        CloseClipboard();
    }
}

/* CF_TEXT and CF_OEMTEXT both put, unlike each other. */
static void q100c_both(void)
{
    HGLOBAL text;
    HGLOBAL oem;

    q100c_phase("both");
    if (!q100c_fresh()) {
        return;
    }
    text = q100c_text_block("Text");
    oem = q100c_text_block("Oem!");
    q100c_put(CF_TEXT, text, "text");
    q100c_put(CF_OEMTEXT, oem, "oem");
    CloseClipboard();
    if (q100c_open("reopen")) {
        q100c_list_line("closed");
        q100c_data_line(CF_TEXT, NULL, "text", 1, 0);
        q100c_data_line(CF_OEMTEXT, NULL, "oem", 1, 0);
        CloseClipboard();
    }
}

/* CF_LOCALE put by hand beside CF_TEXT: German, not the system's. */
static void q100c_locale(void)
{
    static const DWORD german = 0x0407;
    HGLOBAL locale;

    q100c_phase("locale");
    if (!q100c_fresh()) {
        return;
    }
    q100c_put(CF_TEXT, q100c_text_block("Text"), "text");
    locale = q100c_block(&german, sizeof(german));
    q100c_put(CF_LOCALE, locale, "locale");
    CloseClipboard();
    if (q100c_open("reopen")) {
        q100c_list_line("closed");
        q100c_data_line(CF_LOCALE, NULL, "locale", 0, 4);
        CloseClipboard();
    }
}

/* A compatible bitmap of @p width by @p height, each pixel's colour from its place. */
static HBITMAP q100c_bitmap(long width, long height)
{
    HBITMAP bitmap = CreateCompatibleBitmap(q100c_screen, (int) width, (int) height);
    HDC memory = CreateCompatibleDC(q100c_screen);
    HGDIOBJ old;
    long x;
    long y;

    if (bitmap == NULL || memory == NULL) {
        if (memory != NULL) {
            DeleteDC(memory);
        }
        return bitmap;
    }
    old = SelectObject(memory, bitmap);
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            SetPixel(memory, (int) x, (int) y, RGB(x * 40 + 5, y * 60 + 6, (x + y) * 20 + 7));
        }
    }
    SelectObject(memory, old);
    DeleteDC(memory);
    return bitmap;
}

static void q100c_bmtext(void)
{
    q100c_phase("bmtext");
    if (!q100c_fresh()) {
        return;
    }
    q100c_put(CF_BITMAP, q100c_bitmap(3, 2), "bitmap");
    q100c_put(CF_TEXT, q100c_text_block("After"), "text");
    CloseClipboard();
    if (q100c_open("reopen")) {
        q100c_list_line("closed");
        CloseClipboard();
    }
}

/* ---- DIBs and bitmaps ------------------------------------------------------------------- */

/* A packed DIB read off the clipboard: its header, its colour table's and bits' CRCs. */
static void q100c_dib_lines(HANDLE expected, const char *call)
{
    static const char digits[] = "0123456789ABCDEF";
    HANDLE data;
    const BYTE *bytes = NULL;
    DWORD size = 0;
    DWORD error;
    DWORD table = 0;
    DWORD start;
    DWORD image;
    char hex[25];
    DWORD index;

    q100c_arm();
    data = GetClipboardData(CF_DIB);
    error = GetLastError();
    if (data != NULL) {
        size = (DWORD) GlobalSize(data);
        bytes = (const BYTE *) GlobalLock(data);
    }
    probe_start("dib");
    probe_str("f", q100c_phase_name);
    probe_str("c", call);
    probe_str("h", q100c_relation(data, expected));
    probe_hex("e", error);
    probe_u32("sz", size);
    if (bytes == NULL || size < 40) {
        probe_end();
        if (bytes != NULL) {
            GlobalUnlock(data);
        }
        return;
    }
    probe_u32("bs", *(const DWORD *) bytes);
    probe_s32("bw", *(const LONG *) (bytes + 4));
    probe_s32("bh", *(const LONG *) (bytes + 8));
    probe_u32("bc", *(const WORD *) (bytes + 14));
    probe_end();
    probe_start("dib2");
    probe_str("f", q100c_phase_name);
    probe_u32("cm", *(const DWORD *) (bytes + 16));
    probe_u32("si", *(const DWORD *) (bytes + 20));
    probe_s32("xp", *(const LONG *) (bytes + 24));
    probe_s32("yp", *(const LONG *) (bytes + 28));
    probe_u32("cu", *(const DWORD *) (bytes + 32));
    probe_u32("ci", *(const DWORD *) (bytes + 36));
    probe_end();
    if (*(const WORD *) (bytes + 14) <= 8) {
        table = *(const DWORD *) (bytes + 32) != 0 ? *(const DWORD *) (bytes + 32)
                                                   : (DWORD) 1 << *(const WORD *) (bytes + 14);
        table *= 4;
    } else if (*(const DWORD *) (bytes + 16) == BI_BITFIELDS) {
        table = 12;
    }
    start = 40 + table;
    if (start > size) {
        start = size;
    }
    image = ((DWORD) *(const LONG *) (bytes + 4) * *(const WORD *) (bytes + 14) + 31) / 32 * 4;
    image *= (DWORD) (*(const LONG *) (bytes + 8) < 0 ? -*(const LONG *) (bytes + 8)
                                                         : *(const LONG *) (bytes + 8));
    if (image > size - start) {
        image = size - start;
    }
    for (index = 0; index < 12 && index < image; index++) {
        hex[2 * index] = digits[bytes[start + index] >> 4];
        hex[2 * index + 1] = digits[bytes[start + index] & 15];
    }
    hex[2 * index] = '\0';
    probe_start("dibb");
    probe_str("f", q100c_phase_name);
    probe_u32("tn", start - 40);
    probe_hex("tcrc", probe_crc32(0, bytes + 40, start - 40));
    probe_u32("bn", image);
    probe_hex("bcrc", probe_crc32(0, bytes + start, image));
    probe_str("b", hex);
    probe_end();
    GlobalUnlock(data);
}

/* CF_BITMAP read: its handle against the one put, its size and depth, its pixels at 24 bits. */
static void q100c_bitmap_lines(HANDLE expected, const char *call)
{
    static BYTE pixels[Q100C_SCREEN_W * 3 * 4];
    static BITMAPINFO info;
    HANDLE data;
    BITMAP shape;
    DWORD error;
    DWORD rows = 0;
    DWORD stride;

    q100c_arm();
    data = GetClipboardData(CF_BITMAP);
    error = GetLastError();
    probe_zero(&shape, sizeof(shape));
    if (data != NULL) {
        GetObjectA(data, sizeof(shape), &shape);
    }
    probe_start("bm");
    probe_str("f", q100c_phase_name);
    probe_str("c", call);
    probe_str("h", q100c_relation(data, expected));
    probe_hex("e", error);
    probe_u32("t", data != NULL ? GetObjectType(data) : 0);
    probe_s32("w", shape.bmWidth);
    probe_s32("ht", shape.bmHeight);
    probe_u32("bp", shape.bmBitsPixel);
    probe_u32("pl", shape.bmPlanes);
    probe_end();
    if (data == NULL || shape.bmWidth <= 0 || shape.bmWidth > Q100C_SCREEN_W ||
        shape.bmHeight <= 0) {
        return;
    }
    stride = ((DWORD) shape.bmWidth * 3 + 3) & ~3UL;
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = 40;
    info.bmiHeader.biWidth = shape.bmWidth;
    info.bmiHeader.biHeight = shape.bmHeight < 4 ? shape.bmHeight : 4;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    rows = (DWORD) GetDIBits(q100c_screen, data, 0, (UINT) info.bmiHeader.biHeight, pixels, &info,
                             DIB_RGB_COLORS);
    probe_start("bmp");
    probe_str("f", q100c_phase_name);
    probe_str("c", call);
    probe_u32("rows", rows);
    probe_hex("crc", probe_crc32(0, pixels, stride * (rows < 4 ? rows : 4)));
    probe_end();
}

static void q100c_palette_line(const char *call)
{
    HANDLE data;
    DWORD error;
    WORD entries = 0;
    PALETTEENTRY first;

    q100c_arm();
    data = GetClipboardData(CF_PALETTE);
    error = GetLastError();
    probe_zero(&first, sizeof(first));
    if (data != NULL) {
        GetObjectA(data, sizeof(entries), &entries);
        GetPaletteEntries(data, 0, 1, &first);
    }
    probe_start("pal");
    probe_str("f", q100c_phase_name);
    probe_str("c", call);
    probe_str("h", data != NULL ? "set" : "null");
    probe_hex("e", error);
    probe_u32("n", entries);
    probe_hex("p0", RGB(first.peRed, first.peGreen, first.peBlue));
    probe_end();
}

/* CF_BITMAP put: CF_DIB read, the bitmap read again, and whose the bitmap is. */
static void q100c_dib(void)
{
    HBITMAP bitmap;

    q100c_phase("dib");
    if (!q100c_fresh()) {
        return;
    }
    bitmap = q100c_bitmap(5, 3);
    q100c_put(CF_BITMAP, bitmap, "bitmap");
    q100c_ret("bmtype", GetObjectType(bitmap), 0);
    CloseClipboard();
    if (q100c_open("reopen")) {
        q100c_list_line("closed");
        q100c_dib_lines(NULL, "dib");
        q100c_bitmap_lines(bitmap, "bitmap");
        q100c_palette_line("palette");
        CloseClipboard();
    }
}

/* A packed 5 by 3 DIB of @p bits bits (8 with sixteen colours, or 24), its pixels by place. */
static HGLOBAL q100c_packed(DWORD bits)
{
    static BYTE packed[40 + 16 * 4 + 3 * 16];
    DWORD table = bits == 8 ? 16 * 4 : 0;
    DWORD stride = bits == 8 ? 8 : 16;
    DWORD x;
    DWORD y;
    DWORD index;

    probe_zero(packed, sizeof(packed));
    packed[0] = 40;
    packed[4] = 5;
    packed[8] = 3;
    packed[12] = 1;
    packed[14] = (BYTE) bits;
    if (bits == 8) {
        packed[32] = 16;
        for (index = 0; index < 16; index++) {
            packed[40 + 4 * index] = (BYTE) (index * 8);
            packed[40 + 4 * index + 1] = (BYTE) (255 - index * 16);
            packed[40 + 4 * index + 2] = (BYTE) (index * 16);
        }
    }
    for (y = 0; y < 3; y++) {
        for (x = 0; x < 5; x++) {
            if (bits == 8) {
                packed[40 + table + y * stride + x] = (BYTE) ((x + y * 5) % 16);
            } else {
                packed[40 + y * stride + x * 3] = (BYTE) (x * 50);
                packed[40 + y * stride + x * 3 + 1] = (BYTE) (y * 80);
                packed[40 + y * stride + x * 3 + 2] = (BYTE) (200 - x * 30);
            }
        }
    }
    return q100c_block(packed, 40 + table + 3 * stride);
}

static void q100c_dib_put(const char *name, DWORD bits)
{
    HGLOBAL dib;

    q100c_phase(name);
    if (!q100c_fresh()) {
        return;
    }
    dib = q100c_packed(bits);
    q100c_put(CF_DIB, dib, "dib");
    CloseClipboard();
    if (q100c_open("reopen")) {
        q100c_list_line("closed");
        q100c_dib_lines(dib, "dib");
        q100c_bitmap_lines(NULL, "bitmap");
        q100c_palette_line("palette");
        CloseClipboard();
    }
}

/* ---- the program's own block and bitmap ------------------------------------------------- */

static void q100c_block_line(const char *at, HGLOBAL block)
{
    DWORD size;
    DWORD flags;

    q100c_arm();
    size = (DWORD) GlobalSize(block);
    flags = (DWORD) GlobalFlags(block);
    probe_start("blk");
    probe_str("f", q100c_phase_name);
    probe_str("at", at);
    probe_u32("sz", size);
    probe_hex("fl", flags);
    probe_hex("e", GetLastError());
    probe_end();
}

/*
 * A block and a bitmap put: still theirs to read? A byte changed in the
 * block after the close: does the clipboard read it? And after the next
 * EmptyClipboard: freed, deleted?
 */
static void q100c_ownblk(void)
{
    HGLOBAL block;
    HBITMAP bitmap;
    char *bytes;

    q100c_phase("ownblk");
    if (!q100c_fresh()) {
        return;
    }
    block = q100c_text_block("Own block");
    bitmap = q100c_bitmap(3, 3);
    q100c_put(CF_TEXT, block, "text");
    q100c_put(CF_BITMAP, bitmap, "bitmap");
    q100c_block_line("put", block);
    q100c_ret("bmtype", GetObjectType(bitmap), 0);
    CloseClipboard();
    bytes = (char *) GlobalLock(block);
    q100c_ret("locked", bytes != NULL, 0);
    if (bytes != NULL) {
        bytes[0] = 'Z';
        GlobalUnlock(block);
    }
    if (q100c_open("reopen")) {
        q100c_data_line(CF_TEXT, block, "text", 1, 0);
        EmptyClipboard();
        q100c_block_line("emptied", block);
        q100c_ret("bmtype2", GetObjectType(bitmap), 0);
        CloseClipboard();
    }
}

/* ---- a format put twice ----------------------------------------------------------------- */

static void q100c_twice(void)
{
    HGLOBAL first;
    HGLOBAL second;
    HGLOBAL one;
    HGLOBAL again;

    q100c_phase("twice");
    if (!q100c_fresh()) {
        return;
    }
    first = q100c_text_block("First");
    second = q100c_text_block("Second");
    one = q100c_text_block("x one");
    again = q100c_text_block("y one");
    q100c_put(CF_TEXT, first, "text1");
    q100c_put(q100c_one, one, "one1");
    q100c_put(CF_TEXT, second, "text2");
    q100c_block_line("first", first);
    q100c_list_line("text2");
    q100c_put(q100c_one, again, "one2");
    q100c_block_line("one", one);
    q100c_list_line("one2");
    CloseClipboard();
    if (q100c_open("reopen")) {
        q100c_data_line(CF_TEXT, second, "text", 1, 0);
        q100c_data_line(q100c_one, again, "one", 1, 0);
        CloseClipboard();
    }
}

/* ---- a second reader -------------------------------------------------------------------- */

static void q100c_map_open(void)
{
    HANDLE map = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096,
                                    Q100C_MAP_NAME);

    q100c_slots = map != NULL ? (DWORD *) MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0) : NULL;
}

static DWORD WINAPI q100c_guard(LPVOID parameter)
{
    (void) parameter;
    Sleep(Q100C_KID_LIFE_MS);
    ExitProcess(Q100C_GUARD_CODE);
    return 0;
}

/*
 * The delayed owner's window renders what it is asked for, counting each
 * WM_RENDERFORMAT once and each WM_RENDERALLFORMATS as 0x100, should either
 * reach it before its process is gone.
 */
static LRESULT CALLBACK q100c_kid_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_RENDERFORMAT) {
        q100c_slots[Q100C_SLOT_D_ASKED] += 1;
        SetClipboardData((UINT) wparam, q100c_text_block("Kid text"));
        return 0;
    }
    if (message == WM_RENDERALLFORMATS) {
        q100c_slots[Q100C_SLOT_D_ASKED] += 0x100;
        if (OpenClipboard(window)) {
            SetClipboardData(CF_TEXT, q100c_text_block("Kid late"));
            SetClipboardData(q100c_one, q100c_text_block("Kid late one"));
            CloseClipboard();
        }
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* CF_TEXT and a registered format put with no data by a window of this child, which then ends. */
static void q100c_kid_delayed(void)
{
    WNDCLASSA klass;
    HWND window;

    probe_zero(&klass, sizeof(klass));
    klass.lpfnWndProc = q100c_kid_proc;
    klass.hInstance = GetModuleHandleA(NULL);
    klass.lpszClassName = Q100C_CLASS;
    RegisterClassA(&klass);
    window = CreateWindowExA(0, Q100C_CLASS, "kid", WS_OVERLAPPED, 0, 0, 64, 48, NULL, NULL,
                             GetModuleHandleA(NULL), NULL);
    q100c_slots[Q100C_SLOT_D_WINDOW] = (DWORD) (window != NULL);
    if (window != NULL && OpenClipboard(window)) {
        q100c_slots[Q100C_SLOT_D_OPEN] = 1;
        EmptyClipboard();
        q100c_arm();
        q100c_slots[Q100C_SLOT_D_TEXT] = (DWORD) (SetClipboardData(CF_TEXT, NULL) != NULL);
        q100c_slots[Q100C_SLOT_D_ERROR] = GetLastError();
        q100c_slots[Q100C_SLOT_D_ONE] = (DWORD) (SetClipboardData(q100c_one, NULL) != NULL);
        q100c_slots[Q100C_SLOT_D_CLOSE] = (DWORD) CloseClipboard();
    }
    q100c_slots[1] = Q100C_DONE;
    ExitProcess(Q100C_KID_CODE);
}

/* The child: the second reader, its answers in slots, or the delayed owner; it writes no line. */
static void q100c_kid(DWORD mode)
{
    HANDLE guard;
    HANDLE data;
    const char *text;
    DWORD id;

    guard = CreateThread(NULL, 0, q100c_guard, NULL, 0, &id);
    if (guard != NULL) {
        CloseHandle(guard);
    }
    q100c_map_open();
    if (q100c_slots == NULL) {
        ExitProcess(Q100C_KID_CODE);
    }
    q100c_one = RegisterClipboardFormatA("W95T Q100 One");
    if (mode == Q100C_KID_DELAYED) {
        q100c_kid_delayed();
    }
    q100c_slots[Q100C_SLOT_OPEN] = (DWORD) OpenClipboard(NULL);
    data = GetClipboardData(CF_TEXT);
    q100c_slots[Q100C_SLOT_TEXT] = (DWORD) data;
    q100c_slots[Q100C_SLOT_TEXT2] = (DWORD) GetClipboardData(CF_TEXT);
    if (data != NULL) {
        q100c_slots[Q100C_SLOT_SIZE] = (DWORD) GlobalSize(data);
        text = (const char *) GlobalLock(data);
        q100c_slots[Q100C_SLOT_SAME] = text != NULL && lstrcmpA(text, "Reader text") == 0;
        if (text != NULL) {
            GlobalUnlock(data);
        }
    }
    data = GetClipboardData(q100c_one);
    q100c_slots[Q100C_SLOT_ONE] = (DWORD) data;
    q100c_slots[Q100C_SLOT_ONE_SIZE] = data != NULL ? (DWORD) GlobalSize(data) : 0;
    data = GetClipboardData(CF_BITMAP);
    q100c_slots[Q100C_SLOT_BITMAP] = (DWORD) data;
    q100c_slots[Q100C_SLOT_BITMAP_TYPE] = data != NULL ? GetObjectType(data) : 0;
    q100c_slots[Q100C_SLOT_CLOSE] = (DWORD) CloseClipboard();
    if (OpenClipboard(NULL)) {
        q100c_slots[Q100C_SLOT_TEXT3] = (DWORD) GetClipboardData(CF_TEXT);
        CloseClipboard();
    }
    q100c_slots[1] = Q100C_DONE;
    ExitProcess(Q100C_KID_CODE);
}

static const char *q100c_slot_relation(DWORD slot, HANDLE expected)
{
    return q100c_relation((HANDLE) q100c_slots[slot], expected);
}

/* The child in @p mode, while this process waits: its exit code, and whether it was ended. */
static int q100c_kid_spawn(DWORD mode, DWORD *code, DWORD *stopped)
{
    PROCESS_INFORMATION process;
    char arguments[24];
    DWORD length = 0;
    DWORD index;

    *code = 0;
    *stopped = 0;
    for (index = 0; index < 16; index++) {
        q100c_slots[index] = 0;
    }
    for (index = 0; Q100C_KID_WORD[index] != '\0'; index++) {
        arguments[length++] = Q100C_KID_WORD[index];
    }
    arguments[length++] = ' ';
    probe_format_hex(arguments, length, mode);
    if (!probe_spawn_self(arguments, &process)) {
        q100c_ret("spawn", 0, GetLastError());
        return 0;
    }
    if (WaitForSingleObject(process.hProcess, Q100C_KID_WAIT_MS) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, Q100C_STOPPED);
        WaitForSingleObject(process.hProcess, 3000);
        *stopped = 1;
    }
    GetExitCodeProcess(process.hProcess, code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return 1;
}

/* The second reader; its slots read after. */
static void q100c_kid_run(HANDLE text, HANDLE one, HANDLE bitmap)
{
    DWORD code;
    DWORD stopped;

    if (!q100c_kid_spawn(Q100C_KID_READER, &code, &stopped)) {
        return;
    }
    probe_start("rdr");
    probe_hex("code", code);
    probe_u32("stopped", stopped);
    probe_u32("done", (DWORD) (q100c_slots[1] == Q100C_DONE));
    probe_u32("open", (DWORD) (q100c_slots[Q100C_SLOT_OPEN] != 0));
    probe_str("h1", q100c_slot_relation(Q100C_SLOT_TEXT, text));
    probe_str("h2", q100c_slot_relation(Q100C_SLOT_TEXT2, (HANDLE) q100c_slots[Q100C_SLOT_TEXT]));
    probe_u32("sz", q100c_slots[Q100C_SLOT_SIZE]);
    probe_u32("ok", (DWORD) (q100c_slots[Q100C_SLOT_SAME] != 0));
    probe_end();
    probe_start("rdr2");
    probe_str("p", q100c_slot_relation(Q100C_SLOT_ONE, one));
    probe_u32("psz", q100c_slots[Q100C_SLOT_ONE_SIZE]);
    probe_str("bm", q100c_slot_relation(Q100C_SLOT_BITMAP, bitmap));
    probe_u32("bt", q100c_slots[Q100C_SLOT_BITMAP_TYPE]);
    probe_u32("close", (DWORD) (q100c_slots[Q100C_SLOT_CLOSE] != 0));
    probe_str("h3", q100c_slot_relation(Q100C_SLOT_TEXT3, (HANDLE) q100c_slots[Q100C_SLOT_TEXT]));
    probe_end();
}

static void q100c_handles_line(const char *at, HANDLE first, HANDLE second, HANDLE expected)
{
    probe_start("hnd");
    probe_str("f", q100c_phase_name);
    probe_str("at", at);
    probe_str("h1", q100c_relation(first, expected));
    probe_str("h2", q100c_relation(second, first));
    probe_end();
}

/*
 * Text, a registered format and a bitmap put; the handles this process gets
 * twice in one opening and in the next; the child's; this process's after
 * the data changed.
 */
static void q100c_reader(void)
{
    HGLOBAL put_text;
    HBITMAP put_bitmap;
    HANDLE text = NULL;
    HANDLE again = NULL;
    HANDLE one = NULL;
    HANDLE bitmap = NULL;
    HANDLE later = NULL;

    q100c_phase("reader");
    if (q100c_slots == NULL || !q100c_fresh()) {
        q100c_ret("map", q100c_slots != NULL, 0);
        return;
    }
    put_text = q100c_text_block("Reader text");
    put_bitmap = q100c_bitmap(4, 2);
    q100c_put(CF_TEXT, put_text, "text");
    q100c_put(q100c_one, q100c_text_block("Reader one, 16 b"), "one");
    q100c_put(CF_BITMAP, put_bitmap, "bitmap");
    CloseClipboard();
    if (q100c_open("open1")) {
        text = GetClipboardData(CF_TEXT);
        again = GetClipboardData(CF_TEXT);
        one = GetClipboardData(q100c_one);
        bitmap = GetClipboardData(CF_BITMAP);
        CloseClipboard();
    }
    q100c_handles_line("open1", text, again, put_text);
    probe_start("hbm");
    probe_str("f", q100c_phase_name);
    probe_str("bm", q100c_relation(bitmap, put_bitmap));
    probe_end();
    if (q100c_open("open2")) {
        later = GetClipboardData(CF_TEXT);
        CloseClipboard();
    }
    q100c_handles_line("open2", later, later, text);
    q100c_kid_run(text, one, bitmap);
    if (q100c_open("open3")) {
        later = GetClipboardData(CF_TEXT);
        CloseClipboard();
    }
    q100c_handles_line("afterkid", later, later, text);
    if (q100c_fresh()) {
        q100c_put(CF_TEXT, q100c_text_block("Changed"), "changed");
        CloseClipboard();
    }
    q100c_block_line("oldtext", text);
    if (q100c_open("open4")) {
        later = GetClipboardData(CF_TEXT);
        q100c_handles_line("changed", later, later, text);
        q100c_data_line(CF_TEXT, NULL, "text", 1, 0);
        CloseClipboard();
    }
}

/* ---- delayed rendering ------------------------------------------------------------------ */

static void q100c_delay_put(void)
{
    HANDLE answer;

    q100c_arm();
    answer = SetClipboardData(CF_TEXT, NULL);
    q100c_put_line("text0", answer, NULL, GetLastError());
    q100c_arm();
    answer = SetClipboardData(q100c_one, NULL);
    q100c_put_line("one0", answer, NULL, GetLastError());
}

static void q100c_delay(void)
{
    DWORD answer;

    q100c_phase("delay");
    q100c_late = q100c_window("late");
    if (q100c_late == NULL) {
        q100c_ret("late", 0, GetLastError());
        return;
    }
    q100c_arm();
    answer = (DWORD) OpenClipboard(q100c_late);
    q100c_ret("openlate", answer, GetLastError());
    if (!answer) {
        return;
    }
    EmptyClipboard();
    q100c_delay_put();
    CloseClipboard();
    if (q100c_open("read")) {
        q100c_list_line("delayed");
        q100c_data_line(CF_TEXT, NULL, "text", 1, 0);
        q100c_data_line(CF_OEMTEXT, NULL, "oem", 1, 0);
        q100c_data_line(q100c_one, NULL, "one", 1, 0);
        q100c_list_line("rendered");
        CloseClipboard();
    }
    q100c_phase("delay2");
    q100c_arm();
    answer = (DWORD) OpenClipboard(q100c_late);
    q100c_ret("openlate", answer, GetLastError());
    if (!answer) {
        return;
    }
    EmptyClipboard();
    q100c_delay_put();
    CloseClipboard();
    q100c_arm();
    answer = (DWORD) DestroyWindow(q100c_late);
    q100c_ret("destroy", answer, GetLastError());
    q100c_late = NULL;
    if (q100c_open("read")) {
        q100c_list_line("gone");
        q100c_data_line(CF_TEXT, NULL, "text", 1, 0);
        q100c_data_line(q100c_one, NULL, "one", 1, 0);
        CloseClipboard();
    }
}

/*
 * Delayed formats whose owner's program ends without rendering them, its
 * window never destroyed by it: what is offered after, and what is read.
 */
static void q100c_delay3(void)
{
    DWORD code;
    DWORD stopped;

    q100c_phase("delay3");
    if (q100c_slots == NULL || !q100c_kid_spawn(Q100C_KID_DELAYED, &code, &stopped)) {
        return;
    }
    probe_start("dkid");
    probe_hex("code", code);
    probe_u32("stopped", stopped);
    probe_u32("done", (DWORD) (q100c_slots[1] == Q100C_DONE));
    probe_u32("w", q100c_slots[Q100C_SLOT_D_WINDOW]);
    probe_u32("open", q100c_slots[Q100C_SLOT_D_OPEN]);
    probe_u32("t", q100c_slots[Q100C_SLOT_D_TEXT]);
    probe_hex("e", q100c_slots[Q100C_SLOT_D_ERROR]);
    probe_u32("p", q100c_slots[Q100C_SLOT_D_ONE]);
    probe_u32("close", (DWORD) (q100c_slots[Q100C_SLOT_D_CLOSE] != 0));
    probe_hex("asked", q100c_slots[Q100C_SLOT_D_ASKED]);
    probe_end();
    if (q100c_open("read")) {
        q100c_list_line("kidgone");
        q100c_data_line(CF_TEXT, NULL, "text", 1, 0);
        q100c_data_line(q100c_one, NULL, "one", 1, 0);
        CloseClipboard();
    }
}

/* ---- a metafile picture ----------------------------------------------------------------- */

static void q100c_mfpict(void)
{
    METAFILEPICT picture;
    HDC dc;
    HMETAFILE mf;
    HGLOBAL block;
    HANDLE data;
    HANDLE enhanced;
    const METAFILEPICT *read;
    DWORD error;

    q100c_phase("mfpict");
    dc = CreateMetaFileA(NULL);
    if (dc == NULL) {
        q100c_ret("create", 0, GetLastError());
        return;
    }
    SetBkMode(dc, TRANSPARENT);
    PatBlt(dc, 0, 0, 4, 4, BLACKNESS);
    mf = CloseMetaFile(dc);
    if (mf == NULL || !q100c_fresh()) {
        return;
    }
    picture.mm = MM_ANISOTROPIC;
    picture.xExt = 100;
    picture.yExt = 50;
    picture.hMF = mf;
    block = q100c_block(&picture, sizeof(picture));
    q100c_put(CF_METAFILEPICT, block, "pict");
    CloseClipboard();
    if (!q100c_open("reopen")) {
        return;
    }
    q100c_list_line("closed");
    q100c_arm();
    data = GetClipboardData(CF_METAFILEPICT);
    error = GetLastError();
    read = data != NULL ? (const METAFILEPICT *) GlobalLock(data) : NULL;
    probe_start("pict");
    probe_str("h", q100c_relation(data, block));
    probe_hex("e", error);
    probe_u32("sz", data != NULL ? (DWORD) GlobalSize(data) : 0);
    if (read != NULL) {
        probe_s32("mm", read->mm);
        probe_s32("x", read->xExt);
        probe_s32("y", read->yExt);
        probe_str("mf", q100c_relation(read->hMF, mf));
        probe_u32("bits", GetMetaFileBitsEx(read->hMF, 0, NULL));
        GlobalUnlock(data);
    }
    probe_end();
    q100c_arm();
    enhanced = GetClipboardData(CF_ENHMETAFILE);
    error = GetLastError();
    probe_start("emf");
    probe_str("h", enhanced != NULL ? "set" : "null");
    probe_hex("e", error);
    probe_u32("t", enhanced != NULL ? GetObjectType(enhanced) : 0);
    probe_end();
    CloseClipboard();
}

/* ---- how much it holds ------------------------------------------------------------------ */

static void q100c_many_formats(void)
{
    static char name[] = "W95T Q100 Many 00";
    DWORD taken = 0;
    DWORD count = 0;
    DWORD walked = 0;
    DWORD in_order = 1;
    DWORD index;
    UINT format = 0;

    q100c_phase("many");
    if (!q100c_fresh()) {
        return;
    }
    for (index = 0; index < Q100C_MANY; index++) {
        HGLOBAL block;

        name[15] = (char) ('0' + index / 10);
        name[16] = (char) ('0' + index % 10);
        q100c_many[index] = RegisterClipboardFormatA(name);
        block = q100c_block(name, sizeof(name));
        if (block != NULL && SetClipboardData(q100c_many[index], block) != NULL) {
            taken++;
        }
    }
    CloseClipboard();
    if (!q100c_open("reopen")) {
        return;
    }
    count = (DWORD) CountClipboardFormats();
    while (walked < Q100C_LIST_MAX) {
        format = EnumClipboardFormats(format);
        if (format == 0) {
            break;
        }
        if (walked >= Q100C_MANY || format != q100c_many[walked]) {
            in_order = 0;
        }
        walked++;
    }
    q100c_data_line(q100c_many[Q100C_MANY - 1], NULL, "last", 1, 0);
    CloseClipboard();
    probe_start("many");
    probe_u32("put", Q100C_MANY);
    probe_u32("ok", taken);
    probe_u32("n", count);
    probe_u32("k", walked);
    probe_u32("order", in_order);
    probe_end();
}

/* A block of @p size bytes, byte i being i * 7 + @p seed, and its first and last 4 KB's CRCs. */
static HGLOBAL q100c_big_block(DWORD size, DWORD seed, DWORD *head, DWORD *tail)
{
    HGLOBAL block = GlobalAlloc(Q100C_FLAGS, size);
    BYTE *bytes;
    DWORD index;

    if (block == NULL) {
        return NULL;
    }
    bytes = (BYTE *) GlobalLock(block);
    if (bytes == NULL) {
        GlobalFree(block);
        return NULL;
    }
    for (index = 0; index < size; index++) {
        bytes[index] = (BYTE) (index * 7 + seed);
    }
    *head = probe_crc32(0, bytes, Q100C_EDGE);
    *tail = probe_crc32(0, bytes + size - Q100C_EDGE, Q100C_EDGE);
    GlobalUnlock(block);
    return block;
}

/* A big format read back: its size, and whether its first and last 4 KB are what was put. */
static void q100c_big_line(UINT format, const char *call, DWORD put, DWORD head, DWORD tail)
{
    HANDLE data;
    const BYTE *bytes = NULL;
    DWORD size = 0;
    DWORD error;
    DWORD same = 0;

    q100c_arm();
    data = GetClipboardData(format);
    error = GetLastError();
    if (data != NULL) {
        size = (DWORD) GlobalSize(data);
        bytes = size >= put ? (const BYTE *) GlobalLock(data) : NULL;
    }
    if (bytes != NULL) {
        same = probe_crc32(0, bytes, Q100C_EDGE) == head &&
               probe_crc32(0, bytes + put - Q100C_EDGE, Q100C_EDGE) == tail;
        GlobalUnlock(data);
    }
    probe_start("big");
    probe_str("f", q100c_phase_name);
    probe_str("c", call);
    probe_str("h", data != NULL ? "set" : "null");
    probe_hex("e", error);
    probe_u32("sz", size);
    probe_u32("same", same);
    probe_end();
}

/* 2 MB, a whole screen's 24-bit DIB and 1 MB at once. */
static void q100c_big(void)
{
    HGLOBAL first;
    HGLOBAL dib;
    HGLOBAL third;
    DWORD first_head = 0;
    DWORD first_tail = 0;
    DWORD dib_head = 0;
    DWORD dib_tail = 0;
    DWORD third_head = 0;
    DWORD third_tail = 0;
    DWORD dib_size = 40 + Q100C_SCREEN_W * 3 * Q100C_SCREEN_H;
    BYTE *bytes;

    q100c_phase("big");
    first = q100c_big_block(Q100C_BIG, 1, &first_head, &first_tail);
    dib = q100c_big_block(dib_size, 2, &dib_head, &dib_tail);
    third = q100c_big_block(Q100C_MEDIUM, 3, &third_head, &third_tail);
    if (first == NULL || dib == NULL || third == NULL) {
        q100c_ret("alloc", 0, GetLastError());
        return;
    }
    bytes = (BYTE *) GlobalLock(dib);
    if (bytes != NULL) {
        probe_zero(bytes, 40);
        bytes[0] = 40;
        bytes[4] = (BYTE) (Q100C_SCREEN_W & 0xFF);
        bytes[5] = (BYTE) (Q100C_SCREEN_W >> 8);
        bytes[8] = (BYTE) (Q100C_SCREEN_H & 0xFF);
        bytes[9] = (BYTE) (Q100C_SCREEN_H >> 8);
        bytes[12] = 1;
        bytes[14] = 24;
        dib_head = probe_crc32(0, bytes, Q100C_EDGE);
        GlobalUnlock(dib);
    }
    if (!q100c_fresh()) {
        return;
    }
    q100c_put(q100c_one, first, "two_mb");
    q100c_put(CF_DIB, dib, "screen");
    q100c_put(q100c_two, third, "one_mb");
    CloseClipboard();
    if (q100c_open("reopen")) {
        q100c_list_line("closed");
        q100c_big_line(q100c_one, "two_mb", Q100C_BIG, first_head, first_tail);
        q100c_big_line(CF_DIB, "screen", dib_size, dib_head, dib_tail);
        q100c_big_line(q100c_two, "one_mb", Q100C_MEDIUM, third_head, third_tail);
        q100c_bitmap_lines(NULL, "bitmap");
        CloseClipboard();
    }
}

/* 100 KB of text, lines of 78 letters, and its CF_OEMTEXT. */
static void q100c_bigtext(void)
{
    HGLOBAL block;
    char *bytes;
    HANDLE data;
    const char *read;
    DWORD index;
    DWORD length = 0;
    DWORD error;

    q100c_phase("bigtext");
    block = GlobalAlloc(Q100C_FLAGS, Q100C_TEXT_BIG);
    bytes = block != NULL ? (char *) GlobalLock(block) : NULL;
    if (bytes == NULL) {
        q100c_ret("alloc", 0, GetLastError());
        return;
    }
    for (index = 0; index + 1 < Q100C_TEXT_BIG; index++) {
        DWORD column = index % 80;

        bytes[index] = column == 78 ? '\r' : column == 79 ? '\n' : (char) ('a' + index % 26);
    }
    bytes[Q100C_TEXT_BIG - 1] = '\0';
    GlobalUnlock(block);
    if (!q100c_fresh()) {
        return;
    }
    q100c_put(CF_TEXT, block, "text");
    CloseClipboard();
    if (!q100c_open("reopen")) {
        return;
    }
    q100c_data_line(CF_TEXT, block, "text", 1, 0);
    q100c_arm();
    data = GetClipboardData(CF_OEMTEXT);
    error = GetLastError();
    read = data != NULL ? (const char *) GlobalLock(data) : NULL;
    if (read != NULL) {
        length = (DWORD) lstrlenA(read);
        GlobalUnlock(data);
    }
    probe_start("oem");
    probe_str("h", data != NULL ? "set" : "null");
    probe_hex("e", error);
    probe_u32("sz", data != NULL ? (DWORD) GlobalSize(data) : 0);
    probe_u32("len", length);
    probe_end();
    CloseClipboard();
}

/* ---- the program ------------------------------------------------------------------------ */

static void q100c_run(void)
{
    q100c_names();
    if (!q100c_too_late("order1")) {
        q100c_order("order1", 1);
    }
    if (!q100c_too_late("order2")) {
        q100c_order("order2", 0);
    }
    if (!q100c_too_late("oem")) {
        q100c_oem();
    }
    if (!q100c_too_late("both")) {
        q100c_both();
    }
    if (!q100c_too_late("locale")) {
        q100c_locale();
    }
    if (!q100c_too_late("bmtext")) {
        q100c_bmtext();
    }
    if (!q100c_too_late("dib")) {
        q100c_dib();
    }
    if (!q100c_too_late("dib8")) {
        q100c_dib_put("dib8", 8);
    }
    if (!q100c_too_late("dib24")) {
        q100c_dib_put("dib24", 24);
    }
    if (!q100c_too_late("ownblk")) {
        q100c_ownblk();
    }
    if (!q100c_too_late("twice")) {
        q100c_twice();
    }
    if (!q100c_too_late("reader")) {
        q100c_reader();
    }
    if (!q100c_too_late("delay")) {
        q100c_delay();
    }
    if (!q100c_too_late("delay3")) {
        q100c_delay3();
    }
    if (!q100c_too_late("mfpict")) {
        q100c_mfpict();
    }
    if (!q100c_too_late("many")) {
        q100c_many_formats();
    }
    if (!q100c_too_late("big")) {
        q100c_big();
    }
    if (!q100c_too_late("bigtext")) {
        q100c_bigtext();
    }
}

void w95t_entry(void)
{
    WNDCLASSA klass;

    probe_no_fault_box();
    q100c_started = GetTickCount();
    probe_begin(Q100C_ID);
    if (probe_has_argument(Q100C_KID_WORD)) {
        q100c_kid(probe_argument_hex(Q100C_KID_WORD));
    }
    probe_in_init(Q100C_ID);
    probe_env("start");
    q100c_screen = GetDC(NULL);
    q100c_one = RegisterClipboardFormatA("W95T Q100 One");
    q100c_two = RegisterClipboardFormatA("W95T Q100 Two");
    q100c_map_open();
    probe_zero(&klass, sizeof(klass));
    klass.lpfnWndProc = q100c_proc;
    klass.hInstance = GetModuleHandleA(NULL);
    klass.lpszClassName = Q100C_CLASS;
    RegisterClassA(&klass);
    q100c_own = q100c_window("own");
    probe_check(q100c_own != NULL, "own");
    if (q100c_own != NULL) {
        q100c_phase("keep");
        q100c_keep();
        q100c_run();
        q100c_phase("restore");
        q100c_restore();
        DestroyWindow(q100c_own);
    }
    ReleaseDC(NULL, q100c_screen);
    probe_env("end");
    probe_finish();
}
