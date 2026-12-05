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
 * Metafiles in memory as Windows 95's GDI records, answers and plays them:
 * what each call on a metafile DC answers and writes back, the bytes of every
 * record it makes, and what the queries, PlayMetaFile and EnumMetaFile do.
 * Three entries share this program, each with its own trace:
 *
 *   Q100META (/mrec): one metafile per case, read back whole with
 *   GetMetaFileBitsEx: SetBkMode, SetTextColor, SetBkColor, SetTextAlign and
 *   SetMapMode twice each (whether the second answer is the first value),
 *   SaveDC and RestoreDC, IntersectClipRect and ExcludeClipRect, the
 *   window's and viewport's origins and extents and ScaleWindowExtEx with
 *   and without their out-pointers, PatBlt with and without a pattern,
 *   SelectObject of fonts, pens (an extended one too), solid, hatched and
 *   stock brushes and objects, pattern brushes from a monochrome bitmap, a
 *   colour bitmap and a DIB, a bitmap and two regions, objects selected
 *   again (which slot, what is answered), forty pens at once (mtNoObjects),
 *   TextOutA and ExtTextOutA with and without a rectangle and advances, odd
 *   and even, empty, and 600 and 2048 characters long; then lines, shapes,
 *   the remaining modes, the offsets, a palette and regions;
 *   Q100MPLY (/mplay): GetDeviceCaps for every index from 0 to 127, the
 *   metric calls before and after a font is selected, GetObjectType on the
 *   DC and on its metafile, GetMetaFileBitsEx with buffers too small, exact
 *   and larger, SetMetaFileBitsEx and CopyMetaFileA, BitBlt and StretchBlt
 *   from memory DCs of three depths (the source rectangle within a larger
 *   bitmap), mirrored, with no source, from a window's DC and from the
 *   screen's, PlayMetaFile's effect on the target's selected objects, modes,
 *   clip and pixels, played twice, its SaveDC and RestoreDC against the
 *   target's own, EnumMetaFile's records, handle table and record addresses
 *   between callbacks, a callback answering 0, one writing into a record and
 *   one playing nothing, PlayMetaFileRecord with the program's own table and
 *   a slot to spare; then GetTextFaceA, the mode, colour and coordinate
 *   queries before and after their Set calls, the clip, GetCurrentObject and
 *   the rest of the queries on a metafile DC, PlayMetaFile onto a metafile
 *   DC, StretchDIBits and SetDIBitsToDevice;
 *   Q100MGON (/mgone, copy T2's list): EnumMetaFile's callback leaving a pen
 *   of its own in the table's last slot before the records fill it, a
 *   metafile handed to DeleteObject, a metafile DC to DeleteObject and to
 *   DeleteDC, the DC used after CloseMetaFile, and EnumMetaFile's callback
 *   deleting the metafile and stopping, then deleting it and going on (the
 *   worst last).
 *
 * Every case runs in this program started again ("/q100mkid N", N in hex).
 * Q100META's and Q100MPLY's cases run one after another in one child, which
 * notes in the mapping W95T_Q100META the case it is in: a case that ends the
 * child (a fault, or on this project's kernel a call it does not record
 * yet) is named on a "kidend" line and the next child starts after it, so
 * one failure never costs the cases behind it. Q100MGON's run each in a
 * child of its own, ended when it does not end by itself. The children
 * write their own lines while this process waits; each ends itself.
 *
 * A record is printed as its size in words, its function, the CRC of its
 * bytes and its parameters in rows of twelve bytes (a long one cut, with its
 * last twelve), a DIB inside it decoded. An object that went into a
 * metafile's table is never deleted here: Q100MRSK measures that, on a copy
 * of the system of its own, and the child's end frees it. Nothing outside
 * the probe's processes is changed and nothing is written to disk; the
 * window and screen cases show a small topmost window of their own for a
 * moment, never activated.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define Q100M_META_ID "Q100META"
#define Q100M_PLAY_ID "Q100MPLY"
#define Q100M_GONE_ID "Q100MGON"
#define Q100M_META_WORD "/mrec"
#define Q100M_PLAY_WORD "/mplay"
#define Q100M_GONE_WORD "/mgone"
#define Q100M_KID_WORD "/q100mkid"
#define Q100M_MAP_NAME "W95T_Q100META"
#define Q100M_CLASS "W95T_Q100META"

/* A child's marks: its exit code, its guard's, and "every case ran" in the mapping. */
#define Q100M_KID_CODE 0x10000000UL
#define Q100M_GUARD_CODE 0x100DEAD0UL
#define Q100M_DONE 0x100D0E00UL
#define Q100M_STOPPED 0xDEADDEADUL
#define Q100M_LIST_LIFE_MS 12000UL
#define Q100M_ONE_LIFE_MS 4000UL
#define Q100M_SLACK_MS 2000UL

/* Past this no child is started: TSTRUN ends an entry at 60 s, PROBEIN at 50 s. */
#define Q100M_LATE_MS 30000UL

#define Q100M_SENTINEL 0x0000A5A5UL
#define Q100M_FILL 0x5A5A5A5AL
#define Q100M_FILL_BYTE 0xEE

/* A METAHEADER is nine words; a record's head its size in words, then its function. */
#define Q100M_HEADER 18
#define Q100M_HEAD 6
#define Q100M_ROW 12
#define Q100M_ROWS 7
#define Q100M_LONG_ROWS 1
#define Q100M_BRIEF 0xFFFFFFFFUL
#define Q100M_RECORDS_MAX 400
#define Q100M_KINDS 16
#define Q100M_SMALL 8192

#define Q100M_STOCKS 18
#define Q100M_MINE 64
#define Q100M_TEXT_MAX 2048
#define Q100M_SEEN_MAX 24
#define Q100M_SLOTS_SHOWN 6
#define Q100M_MADE_MAX 10
#define Q100M_MANY_PENS 40
#define Q100M_DATA 0x5A5A1234L

/* The steady window the window and screen cases copy from, at the screen's top left. */
#define Q100M_WIN_W 32
#define Q100M_WIN_H 24

/* The playing target, a memory DC. */
#define Q100M_TARGET_W 24
#define Q100M_TARGET_H 16

#ifndef DEFAULT_GUI_FONT
#define DEFAULT_GUI_FONT 17
#endif

/* What EnumMetaFile's callback does with each record. */
#define Q100M_ENUM_PLAY 0
#define Q100M_ENUM_OWN 1
#define Q100M_ENUM_STOP 2
#define Q100M_ENUM_NOTHING 3
#define Q100M_ENUM_WRITE 4
#define Q100M_ENUM_DELETE_STOP 5
#define Q100M_ENUM_DELETE_GO 6

typedef HBRUSH(WINAPI *Q100MDibBrush)(HGLOBAL packed, UINT usage);
typedef HWND(WINAPI *Q100MWindowFromDc)(HDC dc);
typedef UINT(WINAPI *Q100MBounds)(HDC dc, LPRECT rect, UINT flags);
typedef DWORD(WINAPI *Q100MKerning)(HDC dc, DWORD count, LPKERNINGPAIR pairs);
typedef int(WINAPI *Q100MDcInt)(HDC dc);
typedef BOOL(WINAPI *Q100MFrameRgn)(HDC dc, HRGN region, HBRUSH brush, int width, int height);
typedef BOOL(WINAPI *Q100MPaintRgn)(HDC dc, HRGN region);

typedef void (*Q100MRun)(void);

typedef struct Q100MCase
{
    const char *name;
    Q100MRun run;
} Q100MCase;

typedef struct Q100MEntry
{
    const char *id;
    const char *word;
    const Q100MCase *cases;
    DWORD count;
    int single;
} Q100MEntry;

/* What EnumMetaFile's callback saw at one record; printed after the call returns. */
typedef struct Q100MSeen
{
    DWORD function;
    DWORD words;
    DWORD same_dc;
    DWORD same_table;
    long objects;
    DWORD data_ok;
    long step;
    DWORD played;
    HGDIOBJ before[Q100M_SLOTS_SHOWN];
    HGDIOBJ after[Q100M_SLOTS_SHOWN];
} Q100MSeen;

static const char *q100m_case = "-";
static DWORD q100m_started;
static DWORD *q100m_slots;
static DWORD q100m_life;
static int q100m_unsteady;
static HDC q100m_screen;
static HGDIOBJ q100m_stock[Q100M_STOCKS];
static HGDIOBJ q100m_mine[Q100M_MINE];
static const char *q100m_mine_names[Q100M_MINE];
static DWORD q100m_mine_count;
static char q100m_token_text[16];
static BYTE q100m_small[Q100M_SMALL];
static BYTE q100m_bits[Q100M_SMALL];
static char q100m_text[Q100M_TEXT_MAX + 1];
static INT q100m_dx[Q100M_TEXT_MAX];

static Q100MSeen q100m_seen[Q100M_SEEN_MAX];
static DWORD q100m_seen_count;
static DWORD q100m_calls;
static DWORD q100m_enum_mode;
static HDC q100m_enum_dc;
static HANDLETABLE *q100m_enum_table;
static const BYTE *q100m_enum_last;
static HGDIOBJ q100m_enum_own;
static HMETAFILE q100m_enum_mf;
static DWORD q100m_enum_written;
static DWORD q100m_enum_deleted;
static HGDIOBJ q100m_made[Q100M_MADE_MAX];
static DWORD q100m_made_count;

static HDC q100m_target;
static HBITMAP q100m_target_bitmap;
static HGDIOBJ q100m_target_old;
static HPEN q100m_p0;
static HBRUSH q100m_b0;
static HFONT q100m_f0;
static HWND q100m_window;

/* ---- lines ------------------------------------------------------------------------------ */

static DWORD q100m_u16(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8);
}

static DWORD q100m_u32(const BYTE *at)
{
    return q100m_u16(at) | (q100m_u16(at + 2) << 16);
}

/* At most twelve bytes as 24 hex digits. */
static void q100m_hex(const BYTE *bytes, DWORD count, char *out)
{
    static const char digits[] = "0123456789ABCDEF";
    DWORD index;

    for (index = 0; index < count && index < Q100M_ROW; index++) {
        out[2 * index] = digits[bytes[index] >> 4];
        out[2 * index + 1] = digits[bytes[index] & 15];
    }
    out[2 * index] = '\0';
}

static void q100m_arm(void)
{
    SetLastError(Q100M_SENTINEL);
}

static int q100m_too_late(const char *name)
{
    if (GetTickCount() - q100m_started < Q100M_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", name);
    probe_end();
    return 1;
}

static void q100m_mine_add(HGDIOBJ object, const char *name)
{
    if (object != NULL && q100m_mine_count < Q100M_MINE) {
        q100m_mine[q100m_mine_count] = object;
        q100m_mine_names[q100m_mine_count] = name;
        q100m_mine_count++;
    }
}

static void q100m_put_decimal(char *text, DWORD at, DWORD value)
{
    char digits[10];
    DWORD count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    while (count > 0) {
        text[at++] = digits[--count];
    }
    text[at] = '\0';
}

/*
 * An object or an answer as a name: a small number as itself (TRUE, a region
 * type), one of the probe's objects by its name (the newest first, since a
 * deleted handle comes back), a stock object as s<index>, else "other".
 */
static const char *q100m_token(HGDIOBJ object)
{
    DWORD value = (DWORD) object;
    DWORD index;

    if (value < 10) {
        q100m_put_decimal(q100m_token_text, 0, value);
        return q100m_token_text;
    }
    for (index = q100m_mine_count; index > 0; index--) {
        if (q100m_mine[index - 1] == object) {
            return q100m_mine_names[index - 1];
        }
    }
    for (index = 0; index < Q100M_STOCKS; index++) {
        if (q100m_stock[index] == object) {
            q100m_token_text[0] = 's';
            q100m_put_decimal(q100m_token_text, 1, index);
            return q100m_token_text;
        }
    }
    return "other";
}

static void q100m_ret(const char *call, DWORD answer, DWORD error)
{
    probe_start("ret");
    probe_str("f", q100m_case);
    probe_str("c", call);
    probe_hex("r", answer);
    probe_hex("e", error);
    probe_end();
}

static void q100m_ret_obj(const char *call, HGDIOBJ answer, DWORD error)
{
    probe_start("ret");
    probe_str("f", q100m_case);
    probe_str("c", call);
    probe_str("r", q100m_token(answer));
    probe_hex("e", error);
    probe_end();
}

/* An answer and the point or size the call was given to fill, filled with 0x5A first. */
static void q100m_ret_xy(const char *call, DWORD answer, DWORD error, LONG x, LONG y)
{
    probe_start("ret");
    probe_str("f", q100m_case);
    probe_str("c", call);
    probe_hex("r", answer);
    probe_hex("e", error);
    probe_u32("w", (DWORD) (x != Q100M_FILL || y != Q100M_FILL));
    probe_point("o", x, y);
    probe_end();
}

static void q100m_ret_rect(const char *call, DWORD answer, DWORD error, const RECT *rect)
{
    probe_start("retr");
    probe_str("f", q100m_case);
    probe_str("c", call);
    probe_hex("r", answer);
    probe_hex("e", error);
    probe_rect("rc", rect);
    probe_end();
}

static void q100m_absent(const char *call)
{
    probe_start("absent");
    probe_str("f", q100m_case);
    probe_str("c", call);
    probe_end();
}

static void q100m_fill_point(POINT *point)
{
    point->x = Q100M_FILL;
    point->y = Q100M_FILL;
}

static void q100m_fill_size(SIZE *size)
{
    size->cx = Q100M_FILL;
    size->cy = Q100M_FILL;
}

static void q100m_fill_rect(RECT *rect)
{
    rect->left = Q100M_FILL;
    rect->top = Q100M_FILL;
    rect->right = Q100M_FILL;
    rect->bottom = Q100M_FILL;
}

static void q100m_set_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

static FARPROC q100m_gdi(const char *name)
{
    return GetProcAddress(GetModuleHandleA("GDI32.DLL"), name);
}

/* ---- a metafile's bytes ----------------------------------------------------------------- */

/* Where the DIB starts in a record that carries one; 0 for the others. */
static DWORD q100m_dib_at(DWORD function)
{
    switch (function) {
        case META_DIBBITBLT:
            return Q100M_HEAD + 16;
        case META_DIBSTRETCHBLT:
            return Q100M_HEAD + 20;
        case META_STRETCHDIB:
            return Q100M_HEAD + 22;
        case META_SETDIBTODEV:
            return Q100M_HEAD + 18;
        case META_DIBCREATEPATTERNBRUSH:
            return Q100M_HEAD + 4;
        default:
            return 0;
    }
}

/*
 * The DIB a record carries: its header's fields, its colour table's and its
 * bits' sizes and CRCs and first bytes. Answers 0 when none is there (a blt
 * without a source keeps none), so the record's rows are printed instead. A
 * window or screen case's bits larger than its window are another program's
 * pixels too, and their CRC is left out.
 */
static int q100m_dib(DWORD index, const BYTE *record, DWORD bytes, DWORD function)
{
    DWORD at = q100m_dib_at(function);
    DWORD size;
    DWORD bits_per;
    DWORD count;
    DWORD table;
    DWORD start;
    long width;
    long height;
    char hex[2 * Q100M_ROW + 1];

    if (at == 0 || at + 12 > bytes) {
        return 0;
    }
    size = q100m_u32(record + at);
    if (!(size == 40 && at + 40 <= bytes) && size != 12) {
        return 0;
    }
    if (size == 40) {
        width = (long) q100m_u32(record + at + 4);
        height = (long) q100m_u32(record + at + 8);
        bits_per = q100m_u16(record + at + 14);
    } else {
        width = (long) q100m_u16(record + at + 4);
        height = (long) q100m_u16(record + at + 6);
        bits_per = q100m_u16(record + at + 10);
    }
    probe_start("dib");
    probe_str("f", q100m_case);
    probe_u32("n", index);
    probe_u32("at", at);
    probe_u32("bs", size);
    probe_s32("bw", width);
    probe_s32("bh", height);
    probe_u32("bp", q100m_u16(record + at + (size == 40 ? 12 : 8)));
    probe_u32("bc", bits_per);
    probe_end();
    count = bits_per <= 8 ? (DWORD) 1 << bits_per : 0;
    table = count * 3;
    if (size == 40) {
        probe_start("dib2");
        probe_str("f", q100m_case);
        probe_u32("n", index);
        probe_u32("cm", q100m_u32(record + at + 16));
        probe_u32("si", q100m_u32(record + at + 20));
        probe_s32("xp", (long) q100m_u32(record + at + 24));
        probe_s32("yp", (long) q100m_u32(record + at + 28));
        probe_u32("cu", q100m_u32(record + at + 32));
        probe_u32("ci", q100m_u32(record + at + 36));
        probe_end();
        if (bits_per <= 8 && q100m_u32(record + at + 32) != 0) {
            count = q100m_u32(record + at + 32);
        }
        table = q100m_u32(record + at + 16) == BI_BITFIELDS ? 12 : count * 4;
    }
    start = at + size;
    if (start > bytes) {
        start = bytes;
    }
    if (table > bytes - start) {
        table = bytes - start;
    }
    if (table != 0) {
        q100m_hex(record + start, table, hex);
        probe_start("dibt");
        probe_str("f", q100m_case);
        probe_u32("n", index);
        probe_u32("tn", table);
        probe_hex("crc", probe_crc32(0, record + start, table));
        probe_str("b", hex);
        probe_end();
    }
    start += table;
    q100m_hex(record + start, bytes - start, hex);
    probe_start("dibb");
    probe_str("f", q100m_case);
    probe_u32("n", index);
    probe_u32("bn", bytes - start);
    if (q100m_unsteady && (width > Q100M_WIN_W || height > Q100M_WIN_H || height < -Q100M_WIN_H)) {
        probe_str("crc", "-");
    } else {
        probe_hex("crc", probe_crc32(0, record + start, bytes - start));
        probe_str("b", hex);
    }
    probe_end();
    return 1;
}

static void q100m_record(DWORD index, const BYTE *record, DWORD bytes, DWORD function, DWORD rows)
{
    char hex[2 * Q100M_ROW + 1];
    DWORD parameters = bytes - Q100M_HEAD;
    DWORD at;
    DWORD row = 0;
    DWORD shown;

    q100m_hex(record + Q100M_HEAD, parameters, hex);
    probe_start("r");
    probe_str("f", q100m_case);
    probe_u32("n", index);
    probe_u32("w", bytes / 2);
    probe_hex("fn", function);
    if (q100m_unsteady && q100m_dib_at(function) != 0) {
        probe_str("crc", "-");
    } else {
        probe_hex("crc", probe_crc32(0, record, bytes));
    }
    probe_str("b", hex);
    probe_end();
    if (q100m_dib(index, record, bytes, function)) {
        return;
    }
    for (at = Q100M_ROW; at < parameters && row < rows; at += Q100M_ROW) {
        shown = parameters - at < Q100M_ROW ? parameters - at : Q100M_ROW;
        q100m_hex(record + Q100M_HEAD + at, shown, hex);
        probe_start("rb");
        probe_str("f", q100m_case);
        probe_u32("n", index);
        probe_u32("at", at);
        probe_str("b", hex);
        probe_end();
        row++;
    }
    if (at < parameters) {
        shown = parameters - at < Q100M_ROW ? parameters - at : Q100M_ROW;
        q100m_hex(record + bytes - shown, shown, hex);
        probe_start("rt");
        probe_str("f", q100m_case);
        probe_u32("n", index);
        probe_u32("at", parameters - shown);
        probe_str("b", hex);
        probe_end();
    }
}

/*
 * Every record from the header's end: each on its own lines, or with
 * Q100M_BRIEF one line per function with how many there were. A "rend" line
 * says where the walk stopped when that was not at EOF and the end.
 */
static void q100m_records(const BYTE *bits, DWORD got, DWORD rows)
{
    static DWORD functions[Q100M_KINDS];
    static DWORD counts[Q100M_KINDS];
    DWORD kinds = 0;
    DWORD offset = q100m_u16(bits + 2) * 2;
    DWORD index = 0;
    DWORD kind;
    int ended = 0;

    if (offset < Q100M_HEADER || offset > got) {
        offset = Q100M_HEADER;
    }
    while (offset + Q100M_HEAD <= got && index < Q100M_RECORDS_MAX) {
        DWORD words = q100m_u32(bits + offset);
        DWORD function = q100m_u16(bits + offset + 4);

        if (words < 3 || words > (got - offset) / 2) {
            probe_start("rbad");
            probe_str("f", q100m_case);
            probe_u32("n", index);
            probe_u32("at", offset);
            probe_u32("w", words);
            probe_end();
            return;
        }
        if (rows == Q100M_BRIEF) {
            for (kind = 0; kind < kinds && functions[kind] != function; kind++) {
            }
            if (kind == kinds && kinds < Q100M_KINDS) {
                functions[kinds] = function;
                counts[kinds] = 0;
                kinds++;
            }
            if (kind < kinds) {
                counts[kind]++;
            }
        } else {
            q100m_record(index, bits + offset, words * 2, function, rows);
        }
        offset += words * 2;
        index++;
        if (function == 0) {
            ended = 1;
            break;
        }
    }
    for (kind = 0; kind < kinds; kind++) {
        probe_start("rfn");
        probe_str("f", q100m_case);
        probe_hex("fn", functions[kind]);
        probe_u32("n", counts[kind]);
        probe_end();
    }
    if (!ended || offset != got) {
        probe_start("rend");
        probe_str("f", q100m_case);
        probe_u32("n", index);
        probe_u32("at", offset);
        probe_u32("eof", (DWORD) ended);
        probe_u32("left", got - offset);
        probe_end();
    }
}

static void q100m_header(const BYTE *bits)
{
    probe_start("mfh");
    probe_str("f", q100m_case);
    probe_u32("t", q100m_u16(bits));
    probe_u32("hs", q100m_u16(bits + 2));
    probe_hex("v", q100m_u16(bits + 4));
    probe_u32("w", q100m_u32(bits + 6));
    probe_u32("no", q100m_u16(bits + 10));
    probe_u32("mx", q100m_u32(bits + 12));
    probe_u32("np", q100m_u16(bits + 16));
    probe_end();
}

/*
 * A metafile's bytes as GetMetaFileBitsEx hands them out, into
 * q100m_bits when they fit, else into a block of their own; @p into, when
 * not NULL, gets their size (0 when they could not be had).
 */
static void q100m_dump_to(HMETAFILE mf, DWORD rows, DWORD *into)
{
    HGLOBAL block = NULL;
    BYTE *bits = q100m_bits;
    DWORD size;
    DWORD got = 0;
    DWORD error;

    q100m_arm();
    size = GetMetaFileBitsEx(mf, 0, NULL);
    error = GetLastError();
    if (size > sizeof(q100m_bits)) {
        block = GlobalAlloc(GMEM_MOVEABLE, size);
        bits = block != NULL ? (BYTE *) GlobalLock(block) : NULL;
    }
    if (bits != NULL && size != 0) {
        got = GetMetaFileBitsEx(mf, size, bits);
    }
    probe_start("mf");
    probe_str("f", q100m_case);
    probe_u32("sz", size);
    probe_u32("got", got);
    probe_hex("e", error);
    if (q100m_unsteady) {
        probe_str("crc", "-");
    } else {
        probe_hex("crc", probe_crc32(0, bits != NULL ? bits : q100m_small, got));
    }
    probe_end();
    if (got >= Q100M_HEADER) {
        q100m_header(bits);
        q100m_records(bits, got, rows);
    }
    if (into != NULL) {
        *into = got <= sizeof(q100m_small) ? got : 0;
        if (*into != 0 && bits != q100m_small) {
            DWORD index;

            for (index = 0; index < got; index++) {
                q100m_small[index] = bits[index];
            }
        }
    }
    if (block != NULL) {
        GlobalUnlock(block);
        GlobalFree(block);
    }
}

static void q100m_dump(HMETAFILE mf, DWORD rows)
{
    q100m_dump_to(mf, rows, NULL);
}

static HDC q100m_new(void)
{
    HDC dc;

    q100m_arm();
    dc = CreateMetaFileA(NULL);
    if (dc == NULL) {
        q100m_ret("create", 0, GetLastError());
    }
    return dc;
}

static HMETAFILE q100m_close(HDC dc)
{
    HMETAFILE mf;

    q100m_arm();
    mf = CloseMetaFile(dc);
    if (mf == NULL) {
        q100m_ret("close", 0, GetLastError());
    }
    return mf;
}

static void q100m_close_dump(HDC dc, DWORD rows)
{
    HMETAFILE mf = q100m_close(dc);

    if (mf != NULL) {
        q100m_dump(mf, rows);
        DeleteMetaFile(mf);
    }
}

/* ---- the objects the cases select ------------------------------------------------------- */

/* SelectObject and its answer; an object that could not be made never reaches it. */
static void q100m_select(HDC dc, HGDIOBJ object, const char *call)
{
    HGDIOBJ answer;

    if (object == NULL) {
        q100m_absent(call);
        return;
    }
    q100m_arm();
    answer = SelectObject(dc, object);
    q100m_ret_obj(call, answer, GetLastError());
}

static HPEN q100m_pen(int style, int width, COLORREF colour, const char *name)
{
    HPEN pen = CreatePen(style, width, colour);

    q100m_mine_add(pen, name);
    return pen;
}

static HBRUSH q100m_brush(COLORREF colour, const char *name)
{
    HBRUSH brush = CreateSolidBrush(colour);

    q100m_mine_add(brush, name);
    return brush;
}

static HFONT q100m_font(int height, int weight, DWORD italic, DWORD underline, DWORD charset,
                        DWORD pitch, const char *face, const char *name)
{
    HFONT font = CreateFontA(height, 0, 0, 0, weight, italic, underline, underline, charset,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, pitch, face);

    q100m_mine_add(font, name);
    return font;
}

/* A compatible bitmap of distinct pixels, each one's colour from its place. */
static HBITMAP q100m_colour_bitmap(long width, long height, const char *name)
{
    HBITMAP bitmap = CreateCompatibleBitmap(q100m_screen, (int) width, (int) height);
    HDC memory = CreateCompatibleDC(q100m_screen);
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
            SetPixel(memory, (int) x, (int) y,
                     RGB(x * 16 + 1, y * 16 + 2, (x + y) * 8 + 3));
        }
    }
    SelectObject(memory, old);
    DeleteDC(memory);
    q100m_mine_add(bitmap, name);
    return bitmap;
}

/* ---- Q100META: the calls a metafile DC records ------------------------------------------ */

static void q100m_rec_empty(void)
{
    HDC dc = q100m_new();

    if (dc != NULL) {
        q100m_close_dump(dc, Q100M_ROWS);
    }
}

static void q100m_rec_bkmode(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) SetBkMode(dc, TRANSPARENT);
    q100m_ret("bkm1", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetBkMode(dc, OPAQUE);
    q100m_ret("bkm2", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_txcolor(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) SetTextColor(dc, RGB(1, 2, 3));
    q100m_ret("txc1", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetTextColor(dc, RGB(4, 5, 6));
    q100m_ret("txc2", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_bkcolor(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) SetBkColor(dc, RGB(7, 8, 9));
    q100m_ret("bkc1", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetBkColor(dc, PALETTEINDEX(1));
    q100m_ret("bkc2", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_txalign(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) SetTextAlign(dc, TA_UPDATECP | TA_RIGHT);
    q100m_ret("tal1", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetTextAlign(dc, TA_BASELINE | TA_CENTER);
    q100m_ret("tal2", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_mapmode(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) SetMapMode(dc, MM_ANISOTROPIC);
    q100m_ret("map1", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetMapMode(dc, MM_TEXT);
    q100m_ret("map2", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

/* Two levels saved, one restored relatively, one absolutely, then one more than were saved. */
static void q100m_rec_savedc(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) SaveDC(dc);
    q100m_ret("save1", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SaveDC(dc);
    q100m_ret("save2", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) RestoreDC(dc, -1);
    q100m_ret("rest-1", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) RestoreDC(dc, 1);
    q100m_ret("rest1", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) RestoreDC(dc, 3);
    q100m_ret("rest3", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_cliprect(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) IntersectClipRect(dc, 1, 2, 30, 40);
    q100m_ret("icr", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) ExcludeClipRect(dc, 3, 4, 10, 12);
    q100m_ret("ecr", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) IntersectClipRect(dc, 5, 5, 5, 5);
    q100m_ret("icr0", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_winorg(void)
{
    HDC dc = q100m_new();
    POINT point;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_fill_point(&point);
    q100m_arm();
    answer = (DWORD) SetWindowOrgEx(dc, 10, 20, &point);
    q100m_ret_xy("wo1", answer, GetLastError(), point.x, point.y);
    q100m_arm();
    answer = (DWORD) SetWindowOrgEx(dc, -3, -4, NULL);
    q100m_ret("wo2", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_winext(void)
{
    HDC dc = q100m_new();
    SIZE size;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_fill_size(&size);
    q100m_arm();
    answer = (DWORD) SetWindowExtEx(dc, 100, 200, &size);
    q100m_ret_xy("we1", answer, GetLastError(), size.cx, size.cy);
    q100m_fill_size(&size);
    q100m_arm();
    answer = (DWORD) SetWindowExtEx(dc, 0, 0, &size);
    q100m_ret_xy("we0", answer, GetLastError(), size.cx, size.cy);
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_vporg(void)
{
    HDC dc = q100m_new();
    POINT point;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_fill_point(&point);
    q100m_arm();
    answer = (DWORD) SetViewportOrgEx(dc, 7, 8, &point);
    q100m_ret_xy("vo1", answer, GetLastError(), point.x, point.y);
    q100m_arm();
    answer = (DWORD) SetViewportOrgEx(dc, 9, 10, NULL);
    q100m_ret("vo2", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_vpext(void)
{
    HDC dc = q100m_new();
    SIZE size;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_fill_size(&size);
    q100m_arm();
    answer = (DWORD) SetViewportExtEx(dc, 300, -400, &size);
    q100m_ret_xy("ve1", answer, GetLastError(), size.cx, size.cy);
    q100m_arm();
    answer = (DWORD) SetViewportExtEx(dc, 50, 60, NULL);
    q100m_ret("ve2", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_scalewin(void)
{
    HDC dc = q100m_new();
    SIZE size;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_fill_size(&size);
    q100m_arm();
    answer = (DWORD) ScaleWindowExtEx(dc, 2, 3, 4, 5, &size);
    q100m_ret_xy("swe1", answer, GetLastError(), size.cx, size.cy);
    q100m_arm();
    answer = (DWORD) ScaleWindowExtEx(dc, 1, 1, 1, 1, NULL);
    q100m_ret("swe2", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_patblt(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) PatBlt(dc, 1, 2, 30, 40, PATCOPY);
    q100m_ret("pat", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) PatBlt(dc, 0, 0, 5, 5, DSTINVERT);
    q100m_ret("dstinv", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) PatBlt(dc, 0, 0, 5, 5, BLACKNESS);
    q100m_ret("black", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) PatBlt(dc, 9, 9, -5, -6, PATINVERT);
    q100m_ret("patinv", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

/* Two fonts, the first again: one record each that makes a font, or more. */
static void q100m_rec_selfont(void)
{
    HDC dc = q100m_new();
    HFONT first;
    HFONT second;

    if (dc == NULL) {
        return;
    }
    first = q100m_font(-13, FW_BOLD, TRUE, FALSE, ANSI_CHARSET, VARIABLE_PITCH | FF_SWISS,
                       "Arial", "font1");
    second = q100m_font(-8, FW_NORMAL, FALSE, TRUE, OEM_CHARSET, FIXED_PITCH | FF_MODERN,
                        "Courier New", "font2");
    q100m_select(dc, first, "sel1");
    q100m_select(dc, second, "sel2");
    q100m_select(dc, first, "sel3");
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_selpen(void)
{
    HDC dc = q100m_new();
    LOGBRUSH brush;
    HPEN wide;

    if (dc == NULL) {
        return;
    }
    brush.lbStyle = BS_SOLID;
    brush.lbColor = RGB(10, 11, 12);
    brush.lbHatch = 0;
    wide = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_FLAT | PS_JOIN_BEVEL, 5, &brush, 0,
                        NULL);
    q100m_mine_add(wide, "pen3");
    q100m_select(dc, q100m_pen(PS_DASH, 3, RGB(1, 2, 3), "pen1"), "sel1");
    q100m_select(dc, q100m_pen(PS_NULL, 0, RGB(4, 5, 6), "pen2"), "sel2");
    q100m_select(dc, wide, "sel3");
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_selbrush(void)
{
    HDC dc = q100m_new();
    HBRUSH hatched;

    if (dc == NULL) {
        return;
    }
    hatched = CreateHatchBrush(HS_CROSS, RGB(7, 8, 9));
    q100m_mine_add(hatched, "brush2");
    q100m_select(dc, q100m_brush(RGB(4, 5, 6), "brush1"), "sel1");
    q100m_select(dc, hatched, "sel2");
    q100m_select(dc, q100m_brush(PALETTEINDEX(2), "brush3"), "sel3");
    q100m_close_dump(dc, Q100M_ROWS);
}

/* Stock objects: whether they take a slot and a record that makes them. */
static void q100m_rec_selstock(void)
{
    static const int stocks[6] = {BLACK_PEN, WHITE_BRUSH, SYSTEM_FONT, NULL_PEN, NULL_BRUSH,
                                  DEFAULT_GUI_FONT};
    static const char *const calls[6] = {"blackpen", "whitebr", "sysfont", "nullpen",
                                         "nullbr", "guifont"};
    HDC dc = q100m_new();
    DWORD index;

    if (dc == NULL) {
        return;
    }
    for (index = 0; index < 6; index++) {
        q100m_select(dc, GetStockObject(stocks[index]), calls[index]);
    }
    q100m_close_dump(dc, Q100M_ROWS);
}

/* A pattern brush from an 8 by 8 monochrome bitmap, rows of words. */
static void q100m_rec_selpat(void)
{
    static const WORD rows[8] = {0x00AA, 0x0055, 0x00AA, 0x0055, 0x00F0, 0x000F, 0x00FF, 0x0000};
    HDC dc = q100m_new();
    HBITMAP bitmap;
    HBRUSH brush;

    if (dc == NULL) {
        return;
    }
    bitmap = CreateBitmap(8, 8, 1, 1, rows);
    q100m_mine_add(bitmap, "patbm");
    brush = bitmap != NULL ? CreatePatternBrush(bitmap) : NULL;
    q100m_mine_add(brush, "patbr");
    q100m_select(dc, brush, "sel1");
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_selpat24(void)
{
    HDC dc = q100m_new();
    HBITMAP bitmap;
    HBRUSH brush;

    if (dc == NULL) {
        return;
    }
    bitmap = q100m_colour_bitmap(8, 8, "patbm24");
    brush = bitmap != NULL ? CreatePatternBrush(bitmap) : NULL;
    q100m_mine_add(brush, "patbr24");
    q100m_select(dc, brush, "sel1");
    q100m_close_dump(dc, Q100M_ROWS);
}

/* A DIB pattern brush from a packed 8 by 8 4-bit DIB of sixteen grays. */
static void q100m_rec_seldib(void)
{
    Q100MDibBrush make = (Q100MDibBrush) q100m_gdi("CreateDIBPatternBrush");
    HDC dc;
    HGLOBAL packed;
    BYTE *bytes;
    HBRUSH brush;
    DWORD index;

    if (make == NULL) {
        q100m_absent("CreateDIBPatternBrush");
        return;
    }
    packed = GlobalAlloc(GMEM_MOVEABLE, 40 + 16 * 4 + 8 * 4);
    bytes = packed != NULL ? (BYTE *) GlobalLock(packed) : NULL;
    if (bytes == NULL) {
        q100m_absent("GlobalAlloc");
        return;
    }
    probe_zero(bytes, 40 + 16 * 4 + 8 * 4);
    bytes[0] = 40;
    bytes[4] = 8;
    bytes[8] = 8;
    bytes[12] = 1;
    bytes[14] = 4;
    for (index = 0; index < 16; index++) {
        bytes[40 + 4 * index] = (BYTE) (index * 17);
        bytes[40 + 4 * index + 1] = (BYTE) (index * 17);
        bytes[40 + 4 * index + 2] = (BYTE) (index * 17);
    }
    for (index = 0; index < 32; index++) {
        bytes[40 + 64 + index] = (BYTE) ((index * 0x13) & 0xFF);
    }
    GlobalUnlock(packed);
    brush = make(packed, DIB_RGB_COLORS);
    q100m_mine_add(brush, "dibbr");
    dc = q100m_new();
    if (dc == NULL) {
        return;
    }
    q100m_select(dc, brush, "sel1");
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_selbmp(void)
{
    HDC dc = q100m_new();
    HBITMAP bitmap;

    if (dc == NULL) {
        return;
    }
    bitmap = CreateCompatibleBitmap(q100m_screen, 4, 4);
    q100m_mine_add(bitmap, "bmp");
    q100m_select(dc, bitmap, "sel1");
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_selrgn(void)
{
    HDC dc = q100m_new();
    HRGN rect;
    HRGN ellipse;

    if (dc == NULL) {
        return;
    }
    rect = CreateRectRgn(1, 2, 30, 40);
    q100m_mine_add(rect, "rgn1");
    ellipse = CreateEllipticRgn(0, 0, 10, 10);
    q100m_mine_add(ellipse, "rgn2");
    q100m_select(dc, rect, "sel1");
    q100m_select(dc, ellipse, "sel2");
    q100m_close_dump(dc, Q100M_ROWS);
}

/* A pen and a brush selected in turn, again and again, then a second pen: slots and answers. */
static void q100m_rec_selagain(void)
{
    HDC dc = q100m_new();
    HPEN pen;
    HPEN other;
    HBRUSH brush;

    if (dc == NULL) {
        return;
    }
    pen = q100m_pen(PS_SOLID, 1, RGB(20, 21, 22), "penA");
    other = q100m_pen(PS_SOLID, 2, RGB(23, 24, 25), "penB");
    brush = q100m_brush(RGB(26, 27, 28), "brushA");
    q100m_select(dc, pen, "pen1");
    q100m_select(dc, brush, "brush1");
    q100m_select(dc, pen, "pen2");
    q100m_select(dc, brush, "brush2");
    q100m_select(dc, other, "other");
    q100m_select(dc, pen, "pen3");
    q100m_close_dump(dc, Q100M_ROWS);
}

/* Forty distinct pens, none deleted: how many are taken, and mtNoObjects. */
static void q100m_rec_selmany(void)
{
    HDC dc = q100m_new();
    HGDIOBJ answer = NULL;
    DWORD zero = 0;
    DWORD first_zero = Q100M_MANY_PENS;
    DWORD error = 0;
    DWORD index;

    if (dc == NULL) {
        return;
    }
    for (index = 0; index < Q100M_MANY_PENS; index++) {
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(index, 2 * index, 3 * index));

        q100m_arm();
        answer = SelectObject(dc, pen);
        error = GetLastError();
        if (answer == NULL) {
            zero++;
            if (first_zero == Q100M_MANY_PENS) {
                first_zero = index;
            }
        }
    }
    probe_start("many");
    probe_str("f", q100m_case);
    probe_u32("n", Q100M_MANY_PENS);
    probe_u32("zero", zero);
    probe_u32("first0", first_zero);
    probe_str("last", q100m_token(answer));
    probe_hex("e", error);
    probe_end();
    q100m_close_dump(dc, Q100M_BRIEF);
}

static void q100m_rec_text(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) TextOutA(dc, 1, 2, "Hi!", 3);
    q100m_ret("odd", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) TextOutA(dc, 3, 4, "Hi", 2);
    q100m_ret("even", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) TextOutA(dc, 5, 6, "", 0);
    q100m_ret("empty", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

/* ExtTextOutA with and without its rectangle, its options and its advances; one record each. */
static void q100m_rec_ext(void)
{
    static const INT advances[5] = {7, 8, 9, 10, 11};
    HDC dc = q100m_new();
    RECT rect;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_set_rect(&rect, 1, 2, 30, 40);
    q100m_arm();
    answer = (DWORD) ExtTextOutA(dc, 5, 6, 0, NULL, "Abc", 3, NULL);
    q100m_ret("plain", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) ExtTextOutA(dc, 5, 6, ETO_OPAQUE, &rect, "Abc", 3, NULL);
    q100m_ret("opaque", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) ExtTextOutA(dc, 5, 6, ETO_CLIPPED, &rect, "Abc", 3, NULL);
    q100m_ret("clipped", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) ExtTextOutA(dc, 5, 6, 0, &rect, "Abc", 3, NULL);
    q100m_ret("rectonly", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) ExtTextOutA(dc, 5, 6, 0, NULL, "Abc", 3, advances);
    q100m_ret("dx", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) ExtTextOutA(dc, 5, 6, ETO_OPAQUE | ETO_CLIPPED, &rect, "Abcd", 4, advances);
    q100m_ret("rectdx", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) ExtTextOutA(dc, 5, 6, 0, NULL, "Abcde", 5, advances);
    q100m_ret("odddx", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) ExtTextOutA(dc, 5, 6, ETO_OPAQUE, &rect, "", 0, NULL);
    q100m_ret("fill", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_ext600(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) ExtTextOutA(dc, 0, 0, 0, NULL, q100m_text, 600, NULL);
    q100m_ret("plain", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) ExtTextOutA(dc, 0, 0, 0, NULL, q100m_text, 600, q100m_dx);
    q100m_ret("dx", answer, GetLastError());
    q100m_close_dump(dc, Q100M_LONG_ROWS);
}

static void q100m_rec_text600(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) TextOutA(dc, 0, 0, q100m_text, 600);
    q100m_ret("text", answer, GetLastError());
    q100m_close_dump(dc, Q100M_LONG_ROWS);
}

static void q100m_rec_text2048(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) ExtTextOutA(dc, 0, 0, 0, NULL, q100m_text, Q100M_TEXT_MAX, NULL);
    q100m_ret("plain", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) TextOutA(dc, 0, 0, q100m_text, Q100M_TEXT_MAX);
    q100m_ret("text", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) ExtTextOutA(dc, 0, 0, 0, NULL, q100m_text, Q100M_TEXT_MAX, q100m_dx);
    q100m_ret("dx", answer, GetLastError());
    q100m_close_dump(dc, Q100M_LONG_ROWS);
}

/* ---- Q100META: calls this project's kernel does not record yet ---------------------------- */

static void q100m_rec_lines(void)
{
    static const POINT points[3] = {{1, 2}, {30, 4}, {15, 40}};
    HDC dc = q100m_new();
    POINT point;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_fill_point(&point);
    q100m_arm();
    answer = (DWORD) MoveToEx(dc, 5, 6, &point);
    q100m_ret_xy("move1", answer, GetLastError(), point.x, point.y);
    q100m_arm();
    answer = (DWORD) MoveToEx(dc, 1, 1, NULL);
    q100m_ret("move2", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) LineTo(dc, 7, 8);
    q100m_ret("lineto", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) Polyline(dc, points, 3);
    q100m_ret("polyline", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) Polygon(dc, points, 3);
    q100m_ret("polygon", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_shapes(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) Rectangle(dc, 1, 2, 30, 40);
    q100m_ret("rect", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) Ellipse(dc, 1, 2, 30, 40);
    q100m_ret("ellipse", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) RoundRect(dc, 1, 2, 30, 40, 5, 6);
    q100m_ret("round", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) Arc(dc, 1, 2, 30, 40, 5, 6, 7, 8);
    q100m_ret("arc", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetPixel(dc, 3, 4, RGB(9, 8, 7));
    q100m_ret("pixel", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_modes(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) SetROP2(dc, R2_XORPEN);
    q100m_ret("rop1", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetROP2(dc, R2_COPYPEN);
    q100m_ret("rop2", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetPolyFillMode(dc, WINDING);
    q100m_ret("fill", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetStretchBltMode(dc, COLORONCOLOR);
    q100m_ret("stretch", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetTextCharacterExtra(dc, 3);
    q100m_ret("extra", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetTextJustification(dc, 10, 3);
    q100m_ret("justify", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetMapperFlags(dc, 1);
    q100m_ret("mapper", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_offsets(void)
{
    HDC dc = q100m_new();
    POINT point;
    SIZE size;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_fill_point(&point);
    q100m_arm();
    answer = (DWORD) OffsetWindowOrgEx(dc, 1, 2, &point);
    q100m_ret_xy("owo", answer, GetLastError(), point.x, point.y);
    q100m_fill_point(&point);
    q100m_arm();
    answer = (DWORD) OffsetViewportOrgEx(dc, 3, 4, &point);
    q100m_ret_xy("ovo", answer, GetLastError(), point.x, point.y);
    q100m_fill_size(&size);
    q100m_arm();
    answer = (DWORD) ScaleViewportExtEx(dc, 2, 3, 4, 5, &size);
    q100m_ret_xy("sve", answer, GetLastError(), size.cx, size.cy);
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_palette(void)
{
    static BYTE block[4 + 4 * 4];
    LOGPALETTE *logical = (LOGPALETTE *) block;
    HDC dc = q100m_new();
    HPALETTE palette;
    HGDIOBJ answer;
    DWORD index;

    if (dc == NULL) {
        return;
    }
    logical->palVersion = 0x300;
    logical->palNumEntries = 4;
    for (index = 0; index < 4; index++) {
        logical->palPalEntry[index].peRed = (BYTE) (index * 60);
        logical->palPalEntry[index].peGreen = (BYTE) (index * 30);
        logical->palPalEntry[index].peBlue = (BYTE) (255 - index * 60);
        logical->palPalEntry[index].peFlags = 0;
    }
    palette = CreatePalette(logical);
    q100m_mine_add(palette, "pal");
    q100m_arm();
    answer = SelectPalette(dc, palette, FALSE);
    q100m_ret_obj("select", answer, GetLastError());
    q100m_arm();
    index = RealizePalette(dc);
    q100m_ret("realize", index, GetLastError());
    q100m_arm();
    answer = SelectPalette(dc, GetStockObject(DEFAULT_PALETTE), TRUE);
    q100m_ret_obj("default", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_rec_regions(void)
{
    Q100MPaintRgn paint = (Q100MPaintRgn) q100m_gdi("PaintRgn");
    Q100MFrameRgn frame = (Q100MFrameRgn) q100m_gdi("FrameRgn");
    HDC dc = q100m_new();
    HRGN region;
    HBRUSH brush;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    region = CreateRectRgn(2, 3, 20, 30);
    q100m_mine_add(region, "rgn");
    brush = q100m_brush(RGB(30, 31, 32), "rbrush");
    q100m_arm();
    answer = (DWORD) FillRgn(dc, region, brush);
    q100m_ret("fill", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) InvertRgn(dc, region);
    q100m_ret("invert", answer, GetLastError());
    if (paint != NULL) {
        q100m_arm();
        answer = (DWORD) paint(dc, region);
        q100m_ret("paint", answer, GetLastError());
    } else {
        q100m_absent("PaintRgn");
    }
    if (frame != NULL) {
        q100m_arm();
        answer = (DWORD) frame(dc, region, brush, 2, 3);
        q100m_ret("frame", answer, GetLastError());
    } else {
        q100m_absent("FrameRgn");
    }
    q100m_arm();
    answer = (DWORD) OffsetClipRgn(dc, 5, 6);
    q100m_ret("offclip", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SelectClipRgn(dc, region);
    q100m_ret("selclip", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

/* ---- Q100MPLY: what a metafile DC answers -------------------------------------------------- */

/* Every index from 0 to 127, seven to a line. */
static void q100m_play_caps(void)
{
    static const char *const keys[7] = {"a", "b", "c", "d", "e", "f", "g"};
    static long values[128];
    HDC dc = q100m_new();
    HMETAFILE mf;
    DWORD index;
    DWORD column;

    if (dc == NULL) {
        return;
    }
    for (index = 0; index < 128; index++) {
        values[index] = (long) GetDeviceCaps(dc, (int) index);
    }
    for (index = 0; index < 128; index += 7) {
        probe_start("caps");
        probe_u32("i", index);
        for (column = 0; column < 7 && index + column < 128; column++) {
            probe_s32(keys[column], values[index + column]);
        }
        probe_end();
    }
    mf = q100m_close(dc);
    if (mf != NULL) {
        DeleteMetaFile(mf);
    }
}

/* GetTextMetricsA, GetCharWidthA and the two extents, with and without a font selected. */
static void q100m_measure(HDC dc, const char *tm_call, const char *width_call,
                          const char *extent32_call, const char *extent_call)
{
    TEXTMETRICA metrics;
    INT widths[3];
    SIZE size;
    DWORD answer;
    DWORD error;
    BYTE *bytes = (BYTE *) &metrics;
    DWORD written = 0;
    DWORD index;

    for (index = 0; index < sizeof(metrics); index++) {
        bytes[index] = 0x5A;
    }
    q100m_arm();
    answer = (DWORD) GetTextMetricsA(dc, &metrics);
    error = GetLastError();
    for (index = 0; index < sizeof(metrics); index++) {
        written += bytes[index] != 0x5A;
    }
    probe_start("ret");
    probe_str("f", q100m_case);
    probe_str("c", tm_call);
    probe_hex("r", answer);
    probe_hex("e", error);
    probe_u32("w", written);
    probe_s32("h", metrics.tmHeight);
    probe_s32("av", metrics.tmAveCharWidth);
    probe_u32("cs", metrics.tmCharSet);
    probe_end();
    widths[0] = Q100M_FILL;
    widths[1] = Q100M_FILL;
    widths[2] = Q100M_FILL;
    q100m_arm();
    answer = (DWORD) GetCharWidthA(dc, 'A', 'C', widths);
    error = GetLastError();
    probe_start("ret");
    probe_str("f", q100m_case);
    probe_str("c", width_call);
    probe_hex("r", answer);
    probe_hex("e", error);
    probe_s32("w0", widths[0]);
    probe_s32("w1", widths[1]);
    probe_s32("w2", widths[2]);
    probe_end();
    q100m_fill_size(&size);
    q100m_arm();
    answer = (DWORD) GetTextExtentPoint32A(dc, "Abc", 3, &size);
    q100m_ret_xy(extent32_call, answer, GetLastError(), size.cx, size.cy);
    q100m_fill_size(&size);
    q100m_arm();
    answer = (DWORD) GetTextExtentPointA(dc, "Abc", 3, &size);
    q100m_ret_xy(extent_call, answer, GetLastError(), size.cx, size.cy);
}

static void q100m_play_measure(void)
{
    HDC dc = q100m_new();
    HMETAFILE mf;

    if (dc == NULL) {
        return;
    }
    q100m_measure(dc, "tm", "cw", "te32", "te");
    SelectObject(dc, q100m_font(-13, FW_NORMAL, FALSE, FALSE, ANSI_CHARSET,
                                VARIABLE_PITCH | FF_SWISS, "Arial", "mfont"));
    q100m_measure(dc, "tm2", "cw2", "te32b", "teb");
    mf = q100m_close(dc);
    if (mf != NULL) {
        DeleteMetaFile(mf);
    }
}

static void q100m_play_types(void)
{
    HDC dc = q100m_new();
    HMETAFILE mf;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = GetObjectType(dc);
    q100m_ret("dctype", answer, GetLastError());
    SetBkMode(dc, TRANSPARENT);
    mf = q100m_close(dc);
    if (mf == NULL) {
        return;
    }
    q100m_arm();
    answer = GetObjectType(mf);
    q100m_ret("mftype", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) DeleteMetaFile(mf);
    q100m_ret("delete", answer, GetLastError());
}

/* A short metafile every bits case starts from. */
static HMETAFILE q100m_short(void)
{
    HDC dc = q100m_new();

    if (dc == NULL) {
        return NULL;
    }
    SetBkMode(dc, TRANSPARENT);
    TextOutA(dc, 1, 2, "Hi", 2);
    return q100m_close(dc);
}

/* How many of the first @p size bytes of q100m_small a call changed from 0xEE. */
static DWORD q100m_changed(DWORD size)
{
    DWORD changed = 0;
    DWORD index;

    for (index = 0; index < size && index < sizeof(q100m_small); index++) {
        changed += q100m_small[index] != Q100M_FILL_BYTE;
    }
    return changed;
}

static void q100m_clear(void)
{
    DWORD index;

    for (index = 0; index < sizeof(q100m_small); index++) {
        q100m_small[index] = Q100M_FILL_BYTE;
    }
}

static void q100m_bits_line(const char *call, DWORD answer, DWORD error, DWORD checked)
{
    probe_start("bits");
    probe_str("f", q100m_case);
    probe_str("c", call);
    probe_u32("r", answer);
    probe_hex("e", error);
    probe_u32("ch", q100m_changed(checked));
    probe_end();
}

/* GetMetaFileBitsEx with no buffer, buffers too small, exact and larger, and a size of 0. */
static void q100m_play_bitsize(void)
{
    HMETAFILE mf = q100m_short();
    DWORD size;
    DWORD answer;

    if (mf == NULL) {
        return;
    }
    q100m_arm();
    size = GetMetaFileBitsEx(mf, 0, NULL);
    q100m_bits_line("size", size, GetLastError(), 0);
    if (size < 8 || size + 100 > sizeof(q100m_small)) {
        DeleteMetaFile(mf);
        return;
    }
    q100m_clear();
    q100m_arm();
    answer = GetMetaFileBitsEx(mf, size - 2, q100m_small);
    q100m_bits_line("short2", answer, GetLastError(), size + 100);
    q100m_clear();
    q100m_arm();
    answer = GetMetaFileBitsEx(mf, 4, q100m_small);
    q100m_bits_line("four", answer, GetLastError(), size + 100);
    q100m_clear();
    q100m_arm();
    answer = GetMetaFileBitsEx(mf, 0, q100m_small);
    q100m_bits_line("zero", answer, GetLastError(), size + 100);
    q100m_clear();
    q100m_arm();
    answer = GetMetaFileBitsEx(mf, size, q100m_small);
    q100m_bits_line("exact", answer, GetLastError(), size + 100);
    q100m_clear();
    q100m_arm();
    answer = GetMetaFileBitsEx(mf, size + 100, q100m_small);
    q100m_bits_line("larger", answer, GetLastError(), size + 100);
    DeleteMetaFile(mf);
}

/* SetMetaFileBitsEx from its own bytes, from more bytes than the header says, and CopyMetaFileA. */
static void q100m_play_setbits(void)
{
    HMETAFILE mf = q100m_short();
    HMETAFILE made;
    DWORD size = 0;
    DWORD crc;
    DWORD index;

    if (mf == NULL) {
        return;
    }
    q100m_dump_to(mf, Q100M_ROWS, &size);
    if (size == 0 || size + 20 > sizeof(q100m_small)) {
        DeleteMetaFile(mf);
        return;
    }
    crc = probe_crc32(0, q100m_small, size);
    q100m_arm();
    made = SetMetaFileBitsEx(size, q100m_small);
    q100m_ret("set", made != NULL, GetLastError());
    if (made != NULL) {
        q100m_case = "set_same";
        q100m_dump(made, Q100M_BRIEF);
        DeleteMetaFile(made);
    }
    for (index = 0; index < 20; index++) {
        q100m_small[size + index] = (BYTE) (0x40 + index);
    }
    q100m_case = "setbits";
    q100m_arm();
    made = SetMetaFileBitsEx(size + 20, q100m_small);
    q100m_ret("set20", made != NULL, GetLastError());
    if (made != NULL) {
        q100m_case = "set_20";
        q100m_dump(made, Q100M_BRIEF);
        DeleteMetaFile(made);
    }
    q100m_case = "setbits";
    q100m_arm();
    made = CopyMetaFileA(mf, NULL);
    q100m_ret("copy", made != NULL, GetLastError());
    if (made != NULL) {
        q100m_case = "copy";
        q100m_dump(made, Q100M_BRIEF);
        q100m_case = "setbits";
        q100m_arm();
        index = (DWORD) DeleteMetaFile(made);
        q100m_ret("delcopy", index, GetLastError());
    }
    probe_start("crc");
    probe_str("f", q100m_case);
    probe_hex("first", crc);
    probe_end();
    q100m_arm();
    index = (DWORD) DeleteMetaFile(mf);
    q100m_ret("delete", index, GetLastError());
}

/* ---- Q100MPLY: blts into a metafile ------------------------------------------------------- */

typedef struct Q100MSource
{
    HDC dc;
    HBITMAP bitmap;
    HGDIOBJ old;
} Q100MSource;

static int q100m_source_bitmap(Q100MSource *source, HBITMAP bitmap)
{
    source->bitmap = bitmap;
    source->dc = CreateCompatibleDC(q100m_screen);
    if (source->dc == NULL || bitmap == NULL) {
        q100m_absent("source");
        if (source->dc != NULL) {
            DeleteDC(source->dc);
        }
        if (bitmap != NULL) {
            DeleteObject(bitmap);
        }
        return 0;
    }
    source->old = SelectObject(source->dc, bitmap);
    return 1;
}

/* The source bitmap is never in a metafile's table: a blt records a copy of its pixels. */
static void q100m_source_end(Q100MSource *source)
{
    SelectObject(source->dc, source->old);
    DeleteDC(source->dc);
    DeleteObject(source->bitmap);
}

/* A 16 by 12 monochrome bitmap: white, black where x + y is a multiple of 3. */
static HBITMAP q100m_mono_bitmap(void)
{
    static WORD rows[12];
    DWORD x;
    DWORD y;

    for (y = 0; y < 12; y++) {
        WORD row = 0;

        for (x = 0; x < 16; x++) {
            if ((x + y) % 3 != 0) {
                row = (WORD) (row | (0x8000U >> x));
            }
        }
        /* Bits run from the high bit of the first byte; a WORD holds the first byte low. */
        rows[y] = (WORD) ((row >> 8) | ((row & 0xFF) << 8));
    }
    return CreateBitmap(16, 12, 1, 1, rows);
}

/* A 16 by 12 8-bit DIB section of a gray ramp, each pixel's index from its place. */
static HBITMAP q100m_dib8_bitmap(void)
{
    static BYTE info[40 + 256 * 4];
    BITMAPINFO *header = (BITMAPINFO *) info;
    void *bits = NULL;
    HBITMAP bitmap;
    DWORD index;

    probe_zero(info, sizeof(info));
    header->bmiHeader.biSize = 40;
    header->bmiHeader.biWidth = 16;
    header->bmiHeader.biHeight = 12;
    header->bmiHeader.biPlanes = 1;
    header->bmiHeader.biBitCount = 8;
    header->bmiHeader.biCompression = BI_RGB;
    for (index = 0; index < 256; index++) {
        info[40 + 4 * index] = (BYTE) index;
        info[40 + 4 * index + 1] = (BYTE) index;
        info[40 + 4 * index + 2] = (BYTE) (255 - index);
    }
    bitmap = CreateDIBSection(q100m_screen, header, DIB_RGB_COLORS, &bits, NULL, 0);
    if (bitmap != NULL && bits != NULL) {
        for (index = 0; index < 16 * 12; index++) {
            ((BYTE *) bits)[index] = (BYTE) ((index * 7) & 0xFF);
        }
    }
    return bitmap;
}

static void q100m_blt_case(HBITMAP bitmap)
{
    Q100MSource source;
    HDC dc;
    DWORD answer;

    if (!q100m_source_bitmap(&source, bitmap)) {
        return;
    }
    dc = q100m_new();
    if (dc != NULL) {
        q100m_arm();
        answer = (DWORD) BitBlt(dc, 1, 2, 5, 4, source.dc, 3, 2, SRCCOPY);
        q100m_ret("rect", answer, GetLastError());
        q100m_arm();
        answer = (DWORD) BitBlt(dc, 0, 0, 5, 4, source.dc, 3, 2, SRCINVERT);
        q100m_ret("srcinv", answer, GetLastError());
        q100m_close_dump(dc, Q100M_ROWS);
    }
    q100m_source_end(&source);
}

static void q100m_play_bbcmp(void)
{
    HBITMAP bitmap = CreateCompatibleBitmap(q100m_screen, 16, 12);
    Q100MSource source;
    HDC dc;
    DWORD answer;
    long x;
    long y;

    if (!q100m_source_bitmap(&source, bitmap)) {
        return;
    }
    for (y = 0; y < 12; y++) {
        for (x = 0; x < 16; x++) {
            SetPixel(source.dc, (int) x, (int) y, RGB(x * 16 + 1, y * 16 + 2, (x + y) * 8 + 3));
        }
    }
    dc = q100m_new();
    if (dc != NULL) {
        q100m_arm();
        answer = (DWORD) BitBlt(dc, 1, 2, 5, 4, source.dc, 3, 2, SRCCOPY);
        q100m_ret("rect", answer, GetLastError());
        q100m_arm();
        answer = (DWORD) BitBlt(dc, 0, 0, 16, 12, source.dc, 0, 0, SRCCOPY);
        q100m_ret("whole", answer, GetLastError());
        q100m_arm();
        answer = (DWORD) BitBlt(dc, 0, 0, 5, 4, source.dc, 3, 2, SRCINVERT);
        q100m_ret("srcinv", answer, GetLastError());
        q100m_close_dump(dc, Q100M_ROWS);
    }
    q100m_source_end(&source);
}

static void q100m_play_bbmono(void)
{
    q100m_blt_case(q100m_mono_bitmap());
}

static void q100m_play_bbdib8(void)
{
    q100m_blt_case(q100m_dib8_bitmap());
}

static void q100m_play_sbcmp(void)
{
    HBITMAP bitmap = CreateCompatibleBitmap(q100m_screen, 16, 12);
    Q100MSource source;
    HDC dc;
    DWORD answer;
    long x;
    long y;

    if (!q100m_source_bitmap(&source, bitmap)) {
        return;
    }
    for (y = 0; y < 12; y++) {
        for (x = 0; x < 16; x++) {
            SetPixel(source.dc, (int) x, (int) y, RGB(x * 16 + 1, y * 16 + 2, (x + y) * 8 + 3));
        }
    }
    dc = q100m_new();
    if (dc != NULL) {
        q100m_arm();
        answer = (DWORD) StretchBlt(dc, 0, 0, 10, 8, source.dc, 3, 2, 5, 4, SRCCOPY);
        q100m_ret("grow", answer, GetLastError());
        q100m_arm();
        answer = (DWORD) StretchBlt(dc, 9, 0, -5, 4, source.dc, 3, 2, 5, 4, SRCCOPY);
        q100m_ret("mirror", answer, GetLastError());
        q100m_close_dump(dc, Q100M_ROWS);
    }
    q100m_source_end(&source);
}

/* Blts whose ROP reads no source, with none given. */
static void q100m_play_bbnosrc(void)
{
    HDC dc = q100m_new();
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) BitBlt(dc, 1, 2, 5, 4, NULL, 0, 0, PATCOPY);
    q100m_ret("bbpat", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) StretchBlt(dc, 1, 2, 5, 4, NULL, 0, 0, 3, 3, PATCOPY);
    q100m_ret("sbpat", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) BitBlt(dc, 0, 0, 5, 4, NULL, 7, 8, DSTINVERT);
    q100m_ret("dstinv", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static LRESULT CALLBACK q100m_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    PAINTSTRUCT paint;

    if (message == WM_ERASEBKGND) {
        return 1;
    }
    if (message == WM_PAINT) {
        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q100m_pump(void)
{
    MSG message;
    DWORD start = GetTickCount();

    while (GetTickCount() - start < 200) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(20);
    }
}

/* A topmost 32 by 24 window at the screen's top left, shown without activation and filled. */
static int q100m_window_make(void)
{
    WNDCLASSA klass;
    HDC dc;
    long x;
    long y;

    probe_zero(&klass, sizeof(klass));
    klass.lpfnWndProc = q100m_window_proc;
    klass.hInstance = GetModuleHandleA(NULL);
    klass.lpszClassName = Q100M_CLASS;
    RegisterClassA(&klass);
    q100m_window = CreateWindowExA(WS_EX_TOPMOST, Q100M_CLASS, "Q100MPLY", WS_POPUP, 0, 0,
                                   Q100M_WIN_W, Q100M_WIN_H, NULL, NULL, GetModuleHandleA(NULL),
                                   NULL);
    if (q100m_window == NULL) {
        q100m_absent("window");
        return 0;
    }
    ShowWindow(q100m_window, SW_SHOWNOACTIVATE);
    UpdateWindow(q100m_window);
    q100m_pump();
    dc = GetDC(q100m_window);
    for (y = 0; y < Q100M_WIN_H; y++) {
        for (x = 0; x < Q100M_WIN_W; x++) {
            SetPixel(dc, (int) x, (int) y, RGB(x * 8 + 1, y * 8 + 2, (x ^ y) * 4 + 3));
        }
    }
    ReleaseDC(q100m_window, dc);
    return 1;
}

/* A window's DC and the screen's as a blt's source, the source rectangle inside the window. */
static void q100m_play_bbwin(void)
{
    HDC dc;
    HDC source;
    DWORD answer;

    if (!q100m_window_make()) {
        return;
    }
    q100m_unsteady = 1;
    dc = q100m_new();
    if (dc != NULL) {
        source = GetDC(q100m_window);
        q100m_arm();
        answer = (DWORD) BitBlt(dc, 1, 2, 5, 4, source, 3, 2, SRCCOPY);
        q100m_ret("window", answer, GetLastError());
        ReleaseDC(q100m_window, source);
        q100m_close_dump(dc, Q100M_ROWS);
    }
    q100m_case = "bb_scr";
    dc = q100m_new();
    if (dc != NULL) {
        source = GetDC(NULL);
        q100m_arm();
        answer = (DWORD) BitBlt(dc, 1, 2, 5, 4, source, 3, 2, SRCCOPY);
        q100m_ret("screen", answer, GetLastError());
        ReleaseDC(NULL, source);
        q100m_close_dump(dc, Q100M_ROWS);
    }
    q100m_unsteady = 0;
    DestroyWindow(q100m_window);
    q100m_window = NULL;
}

/* ---- Q100MPLY: PlayMetaFile's target ------------------------------------------------------ */

static int q100m_target_make(void)
{
    q100m_target = CreateCompatibleDC(q100m_screen);
    q100m_target_bitmap = CreateCompatibleBitmap(q100m_screen, Q100M_TARGET_W, Q100M_TARGET_H);
    if (q100m_target == NULL || q100m_target_bitmap == NULL) {
        q100m_absent("target");
        return 0;
    }
    q100m_target_old = SelectObject(q100m_target, q100m_target_bitmap);
    q100m_p0 = q100m_pen(PS_SOLID, 1, RGB(255, 0, 0), "p0");
    q100m_b0 = q100m_brush(RGB(0, 255, 0), "b0");
    q100m_f0 = q100m_font(-11, FW_NORMAL, FALSE, FALSE, ANSI_CHARSET, FIXED_PITCH | FF_MODERN,
                          "Courier", "f0");
    return 1;
}

/* The target white, the probe's own pen, brush and font in it, and its modes as a DC starts. */
static void q100m_target_dress(void)
{
    SelectClipRgn(q100m_target, NULL);
    SetMapMode(q100m_target, MM_TEXT);
    PatBlt(q100m_target, 0, 0, Q100M_TARGET_W, Q100M_TARGET_H, WHITENESS);
    SelectObject(q100m_target, q100m_p0);
    SelectObject(q100m_target, q100m_b0);
    SelectObject(q100m_target, q100m_f0);
    SetBkMode(q100m_target, OPAQUE);
    SetTextColor(q100m_target, RGB(0, 0, 0));
    SetBkColor(q100m_target, RGB(255, 255, 255));
    SetTextAlign(q100m_target, TA_LEFT | TA_TOP);
}

static void q100m_target_end(void)
{
    SelectClipRgn(q100m_target, NULL);
    SelectObject(q100m_target, GetStockObject(BLACK_PEN));
    SelectObject(q100m_target, GetStockObject(WHITE_BRUSH));
    SelectObject(q100m_target, GetStockObject(SYSTEM_FONT));
    SelectObject(q100m_target, q100m_target_old);
    DeleteDC(q100m_target);
    DeleteObject(q100m_target_bitmap);
    DeleteObject(q100m_p0);
    DeleteObject(q100m_b0);
    DeleteObject(q100m_f0);
}

/* An object the target holds that the probe did not make: its type and its colour or height. */
static void q100m_target_other(const char *at, const char *kind, HGDIOBJ object)
{
    LOGPEN pen;
    LOGBRUSH brush;
    LOGFONTA font;
    DWORD type;
    long value = 0;

    if (object == NULL || lstrcmpA(q100m_token(object), "other") != 0) {
        return;
    }
    type = GetObjectType(object);
    if (type == OBJ_PEN && GetObjectA(object, sizeof(pen), &pen) != 0) {
        value = (long) pen.lopnColor;
    } else if (type == OBJ_BRUSH && GetObjectA(object, sizeof(brush), &brush) != 0) {
        value = (long) brush.lbColor;
    } else if (type == OBJ_FONT && GetObjectA(object, sizeof(font), &font) != 0) {
        value = font.lfHeight;
    }
    probe_start("tgto");
    probe_str("f", q100m_case);
    probe_str("at", at);
    probe_str("k", kind);
    probe_u32("t", type);
    probe_hex("v", (DWORD) value);
    probe_end();
}

/* What the target holds now: its objects, modes, clip and pixels. */
static void q100m_target_state(const char *at)
{
    HGDIOBJ pen = GetCurrentObject(q100m_target, OBJ_PEN);
    HGDIOBJ brush = GetCurrentObject(q100m_target, OBJ_BRUSH);
    HGDIOBJ font = GetCurrentObject(q100m_target, OBJ_FONT);
    DWORD mode = (DWORD) GetBkMode(q100m_target);
    DWORD text = (DWORD) GetTextColor(q100m_target);
    DWORD back = (DWORD) GetBkColor(q100m_target);
    DWORD align = (DWORD) GetTextAlign(q100m_target);
    DWORD mapping = (DWORD) GetMapMode(q100m_target);
    DWORD crc = 0;
    DWORD ink = 0;
    DWORD clip;
    RECT box;
    long x;
    long y;

    clip = (DWORD) GetClipBox(q100m_target, &box);
    for (y = 0; y < Q100M_TARGET_H; y++) {
        for (x = 0; x < Q100M_TARGET_W; x++) {
            COLORREF colour = GetPixel(q100m_target, (int) x, (int) y);

            crc = probe_crc32(crc, &colour, sizeof(colour));
            ink += colour != RGB(255, 255, 255);
        }
    }
    probe_start("tgt");
    probe_str("f", q100m_case);
    probe_str("at", at);
    probe_str("pen", q100m_token(pen));
    probe_str("br", q100m_token(brush));
    probe_str("fo", q100m_token(font));
    probe_u32("bkm", mode);
    probe_hex("txc", text);
    probe_end();
    probe_start("tgt2");
    probe_str("f", q100m_case);
    probe_str("at", at);
    probe_hex("bkc", back);
    probe_hex("tal", align);
    probe_u32("map", mapping);
    probe_end();
    probe_start("tgtc");
    probe_str("f", q100m_case);
    probe_str("at", at);
    probe_u32("clip", clip);
    probe_rect("box", &box);
    probe_end();
    probe_start("tgtp");
    probe_str("f", q100m_case);
    probe_str("at", at);
    probe_u32("ink", ink);
    probe_hex("crc", crc);
    probe_end();
    q100m_target_other(at, "pen", pen);
    q100m_target_other(at, "brush", brush);
    q100m_target_other(at, "font", font);
}

/*
 * The metafile the play cases play: modes, colours and an alignment, a pen,
 * a brush and a font of its own, a pattern and a letter drawn, a mapping
 * that changes nothing and a clip; every call one this project's kernel
 * records.
 */
static HMETAFILE q100m_play_source(void)
{
    HDC dc = q100m_new();
    RECT rect;

    if (dc == NULL) {
        return NULL;
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(0, 0, 255));
    SetBkColor(dc, RGB(255, 255, 0));
    SetTextAlign(dc, TA_RIGHT | TA_BOTTOM);
    SelectObject(dc, q100m_pen(PS_SOLID, 1, RGB(0, 0, 255), "mfpen"));
    SelectObject(dc, q100m_brush(RGB(255, 0, 255), "mfbrush"));
    SelectObject(dc, q100m_font(-10, FW_NORMAL, FALSE, FALSE, ANSI_CHARSET,
                                VARIABLE_PITCH | FF_SWISS, "Arial", "mffont"));
    PatBlt(dc, 1, 1, 6, 6, PATCOPY);
    q100m_set_rect(&rect, 12, 1, 23, 10);
    ExtTextOutA(dc, 22, 9, ETO_OPAQUE, &rect, "x", 1, NULL);
    SetMapMode(dc, MM_ANISOTROPIC);
    SetWindowExtEx(dc, Q100M_TARGET_W, Q100M_TARGET_H, NULL);
    SetViewportExtEx(dc, Q100M_TARGET_W, Q100M_TARGET_H, NULL);
    IntersectClipRect(dc, 0, 0, 12, 8);
    return q100m_close(dc);
}

static void q100m_play_play(void)
{
    HMETAFILE mf = q100m_play_source();
    DWORD answer;

    if (mf == NULL) {
        return;
    }
    if (!q100m_target_make()) {
        DeleteMetaFile(mf);
        return;
    }
    q100m_target_dress();
    q100m_target_state("before");
    q100m_arm();
    answer = (DWORD) PlayMetaFile(q100m_target, mf);
    q100m_ret("play1", answer, GetLastError());
    q100m_target_state("play1");
    q100m_target_dress();
    q100m_arm();
    answer = (DWORD) PlayMetaFile(q100m_target, mf);
    q100m_ret("play2", answer, GetLastError());
    q100m_target_state("play2");
    q100m_target_end();
    DeleteMetaFile(mf);
}

/* A metafile's SaveDC and RestoreDC against the target's own saved state. */
static void q100m_play_save(void)
{
    HDC dc;
    HMETAFILE saving;
    HMETAFILE restoring;
    DWORD answer;

    dc = q100m_new();
    if (dc == NULL) {
        return;
    }
    SaveDC(dc);
    SetBkMode(dc, TRANSPARENT);
    saving = q100m_close(dc);
    dc = q100m_new();
    if (dc == NULL) {
        return;
    }
    RestoreDC(dc, -1);
    restoring = q100m_close(dc);
    if (saving == NULL || restoring == NULL || !q100m_target_make()) {
        return;
    }
    q100m_target_dress();
    q100m_arm();
    answer = (DWORD) PlayMetaFile(q100m_target, saving);
    q100m_ret("playsave", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) GetBkMode(q100m_target);
    q100m_ret("bkm", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) RestoreDC(q100m_target, -1);
    q100m_ret("restore", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) GetBkMode(q100m_target);
    q100m_ret("bkm2", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) RestoreDC(q100m_target, -1);
    q100m_ret("restore2", answer, GetLastError());
    q100m_target_dress();
    SaveDC(q100m_target);
    SetBkMode(q100m_target, TRANSPARENT);
    q100m_arm();
    answer = (DWORD) PlayMetaFile(q100m_target, restoring);
    q100m_ret("playrest", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) GetBkMode(q100m_target);
    q100m_ret("bkm3", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) RestoreDC(q100m_target, -1);
    q100m_ret("restore3", answer, GetLastError());
    q100m_target_end();
    DeleteMetaFile(saving);
    DeleteMetaFile(restoring);
}

/* ---- Q100MPLY: EnumMetaFile ------------------------------------------------------------- */

/* A handle the callback saw as a name: 0, the probe's own pen, or m<k> by first appearance. */
static void q100m_slot_name(HGDIOBJ object, char *text, DWORD *length)
{
    DWORD index;

    if (object == NULL) {
        text[(*length)++] = '0';
        return;
    }
    if (object == q100m_enum_own) {
        text[(*length)++] = 'o';
        return;
    }
    for (index = 0; index < q100m_made_count && q100m_made[index] != object; index++) {
    }
    if (index == q100m_made_count && q100m_made_count < Q100M_MADE_MAX) {
        q100m_made[q100m_made_count++] = object;
    }
    if (index < Q100M_MADE_MAX) {
        text[(*length)++] = 'm';
        text[(*length)++] = (char) ('0' + index);
    } else {
        text[(*length)++] = 'x';
    }
}

/* Up to six slots, each a name of at most two letters, joined by commas. */
static void q100m_slots_text(const HGDIOBJ *slots, long objects, char *text)
{
    DWORD length = 0;
    DWORD index;
    DWORD shown = objects > 0 ? (DWORD) objects : 0;

    if (shown > Q100M_SLOTS_SHOWN) {
        shown = Q100M_SLOTS_SHOWN;
    }
    for (index = 0; index < shown; index++) {
        if (index != 0) {
            text[length++] = ',';
        }
        q100m_slot_name(slots[index], text, &length);
    }
    if (shown == 0) {
        text[length++] = '-';
    }
    text[length] = '\0';
}

static int CALLBACK q100m_enum_proc(HDC dc, HANDLETABLE *table, METARECORD *record, int objects,
                                    LPARAM data)
{
    Q100MSeen *seen = q100m_seen_count < Q100M_SEEN_MAX ? &q100m_seen[q100m_seen_count] : NULL;
    HGDIOBJ *slots = (HGDIOBJ *) table;
    DWORD shown = objects > 0 ? (DWORD) objects : 0;
    DWORD played = 0xFFFFFFFFUL;
    DWORD index;
    int answer = 1;

    if (shown > Q100M_SLOTS_SHOWN) {
        shown = Q100M_SLOTS_SHOWN;
    }
    if (seen != NULL) {
        seen->function = record->rdFunction;
        seen->words = record->rdSize;
        seen->same_dc = (DWORD) (dc == q100m_enum_dc);
        seen->same_table = (DWORD) (q100m_calls == 0 || table == q100m_enum_table);
        seen->objects = objects;
        seen->data_ok = (DWORD) (data == Q100M_DATA);
        seen->step = q100m_calls == 0 ? -1 : (long) ((const BYTE *) record - q100m_enum_last);
        for (index = 0; index < Q100M_SLOTS_SHOWN; index++) {
            seen->before[index] = index < shown ? slots[index] : NULL;
        }
    }
    if (q100m_calls == 0) {
        q100m_enum_table = table;
    }
    q100m_enum_last = (const BYTE *) record;
    if (q100m_enum_mode == Q100M_ENUM_OWN && q100m_calls == 0 && objects > 0) {
        slots[objects - 1] = q100m_enum_own;
    }
    if (q100m_enum_mode == Q100M_ENUM_WRITE && record->rdFunction == META_SETBKMODE &&
        !IsBadWritePtr(record, 8)) {
        record->rdParm[0] = OPAQUE;
        q100m_enum_written = 1;
    }
    if (q100m_enum_mode == Q100M_ENUM_PLAY || q100m_enum_mode == Q100M_ENUM_OWN ||
        q100m_enum_mode == Q100M_ENUM_STOP) {
        played = (DWORD) PlayMetaFileRecord(dc, table, record, (UINT) objects);
    }
    if ((q100m_enum_mode == Q100M_ENUM_DELETE_STOP || q100m_enum_mode == Q100M_ENUM_DELETE_GO) &&
        q100m_calls == 0) {
        q100m_enum_deleted = (DWORD) DeleteMetaFile(q100m_enum_mf);
        answer = q100m_enum_mode == Q100M_ENUM_DELETE_GO;
    }
    if (q100m_enum_mode == Q100M_ENUM_STOP && q100m_calls == 1) {
        answer = 0;
    }
    if (seen != NULL) {
        seen->played = played;
        for (index = 0; index < Q100M_SLOTS_SHOWN; index++) {
            seen->after[index] = index < shown ? slots[index] : NULL;
        }
        q100m_seen_count++;
    }
    q100m_calls++;
    return answer;
}

static void q100m_seen_lines(void)
{
    char before[2 * Q100M_ROW + 1];
    char after[2 * Q100M_ROW + 1];
    DWORD index;

    for (index = 0; index < q100m_seen_count; index++) {
        const Q100MSeen *seen = &q100m_seen[index];

        q100m_slots_text(seen->before, seen->objects, before);
        q100m_slots_text(seen->after, seen->objects, after);
        probe_start("cb");
        probe_str("f", q100m_case);
        probe_u32("i", index);
        probe_hex("fn", seen->function);
        probe_u32("w", seen->words);
        probe_u32("dc", seen->same_dc);
        probe_u32("tb", seen->same_table);
        probe_s32("no", seen->objects);
        probe_u32("lp", seen->data_ok);
        probe_s32("st", seen->step);
        probe_end();
        probe_start("cbt");
        probe_str("f", q100m_case);
        probe_u32("i", index);
        probe_str("b", before);
        probe_hex("p", seen->played);
        probe_str("a", after);
        probe_end();
    }
}

/* EnumMetaFile over @p mf onto the target with the callback doing @p mode; its lines after. */
static DWORD q100m_enum_run(HMETAFILE mf, DWORD mode)
{
    DWORD answer;
    DWORD error;
    DWORD index;

    q100m_enum_mode = mode;
    q100m_enum_dc = q100m_target;
    q100m_enum_mf = mf;
    q100m_enum_table = NULL;
    q100m_enum_last = NULL;
    q100m_enum_written = 0;
    q100m_enum_deleted = 0xFFFFFFFFUL;
    q100m_seen_count = 0;
    q100m_calls = 0;
    q100m_made_count = 0;
    q100m_arm();
    answer = (DWORD) EnumMetaFile(q100m_target, mf, (MFENUMPROC) q100m_enum_proc, Q100M_DATA);
    error = GetLastError();
    q100m_seen_lines();
    probe_start("enum");
    probe_str("f", q100m_case);
    probe_hex("r", answer);
    probe_hex("e", error);
    probe_u32("n", q100m_calls);
    probe_u32("wr", q100m_enum_written);
    probe_end();
    for (index = 0; index < q100m_made_count; index++) {
        probe_start("made");
        probe_str("f", q100m_case);
        probe_u32("k", index);
        probe_u32("t", GetObjectType(q100m_made[index]));
        probe_end();
    }
    return answer;
}

/* Records that make a pen, a brush and a second pen, a pattern and a letter: three slots. */
static HMETAFILE q100m_enum_source(void)
{
    HDC dc = q100m_new();

    if (dc == NULL) {
        return NULL;
    }
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, q100m_pen(PS_SOLID, 1, RGB(1, 0, 0), "epen1"));
    SelectObject(dc, q100m_brush(RGB(0, 1, 0), "ebrush"));
    PatBlt(dc, 0, 0, 4, 4, PATCOPY);
    SelectObject(dc, q100m_pen(PS_SOLID, 2, RGB(0, 0, 1), "epen2"));
    TextOutA(dc, 1, 1, "e", 1);
    return q100m_close(dc);
}

/* The target as a metafile left it: its pen back to a stock one before anything is freed. */
static void q100m_enum_after(void)
{
    probe_start("tgtcur");
    probe_str("f", q100m_case);
    probe_str("pen", q100m_token(GetCurrentObject(q100m_target, OBJ_PEN)));
    probe_str("br", q100m_token(GetCurrentObject(q100m_target, OBJ_BRUSH)));
    probe_end();
}

static void q100m_enum_case(DWORD mode)
{
    HMETAFILE mf = q100m_enum_source();

    if (mf == NULL) {
        return;
    }
    if (!q100m_target_make()) {
        DeleteMetaFile(mf);
        return;
    }
    q100m_target_dress();
    q100m_enum_run(mf, mode);
    q100m_enum_after();
    q100m_target_end();
    DeleteMetaFile(mf);
}

static void q100m_play_enum(void)
{
    q100m_enum_case(Q100M_ENUM_PLAY);
}

static void q100m_play_enumstop(void)
{
    q100m_enum_case(Q100M_ENUM_STOP);
}

static void q100m_play_enumnop(void)
{
    q100m_enum_case(Q100M_ENUM_NOTHING);
}

/*
 * The callback leaves a pen of the probe's own in the last slot before any
 * record makes an object: where the next object goes, and whether the pen is
 * deleted with the table at the end.
 */
static void q100m_play_enumown(void)
{
    HMETAFILE mf = q100m_enum_source();
    HPEN own;

    if (mf == NULL) {
        return;
    }
    if (!q100m_target_make()) {
        DeleteMetaFile(mf);
        return;
    }
    q100m_target_dress();
    own = CreatePen(PS_SOLID, 3, RGB(9, 9, 9));
    q100m_mine_add(own, "own");
    q100m_enum_own = own;
    q100m_enum_run(mf, Q100M_ENUM_OWN);
    q100m_enum_after();
    probe_start("own");
    probe_str("f", q100m_case);
    probe_u32("t", GetObjectType(own));
    probe_end();
    q100m_target_end();
    if (GetObjectType(own) == OBJ_PEN) {
        DeleteObject(own);
    }
    q100m_enum_own = NULL;
    DeleteMetaFile(mf);
}

/* The callback writes OPAQUE over a SETBKMODE record's TRANSPARENT: are those its own bytes? */
static void q100m_play_enumwrt(void)
{
    HDC dc = q100m_new();
    HMETAFILE mf;

    if (dc == NULL) {
        return;
    }
    SetBkMode(dc, TRANSPARENT);
    mf = q100m_close(dc);
    if (mf == NULL || !q100m_target_make()) {
        return;
    }
    q100m_target_dress();
    q100m_enum_run(mf, Q100M_ENUM_WRITE);
    q100m_dump(mf, Q100M_ROWS);
    q100m_target_end();
    DeleteMetaFile(mf);
}

/* PlayMetaFileRecord over a metafile's own bytes with the program's own table of four slots. */
static void q100m_play_recown(void)
{
    static HGDIOBJ table[4];
    HMETAFILE mf = q100m_enum_source();
    char slots[2 * Q100M_ROW + 1];
    DWORD size = 0;
    DWORD offset;
    DWORD index = 0;
    DWORD answer;

    if (mf == NULL) {
        return;
    }
    q100m_dump_to(mf, Q100M_BRIEF, &size);
    if (size < Q100M_HEADER || !q100m_target_make()) {
        DeleteMetaFile(mf);
        return;
    }
    q100m_target_dress();
    q100m_made_count = 0;
    q100m_enum_own = NULL;
    for (index = 0; index < 4; index++) {
        table[index] = NULL;
    }
    index = 0;
    for (offset = Q100M_HEADER; offset + Q100M_HEAD <= size;) {
        DWORD words = q100m_u32(q100m_small + offset);
        DWORD function = q100m_u16(q100m_small + offset + 4);

        if (words < 3 || function == 0 || words > (size - offset) / 2) {
            break;
        }
        q100m_arm();
        answer = (DWORD) PlayMetaFileRecord(q100m_target, (HANDLETABLE *) table,
                                            (METARECORD *) (q100m_small + offset), 4);
        q100m_slots_text(table, 4, slots);
        probe_start("rec");
        probe_str("f", q100m_case);
        probe_u32("i", index);
        probe_hex("fn", function);
        probe_hex("p", answer);
        probe_hex("e", GetLastError());
        probe_str("a", slots);
        probe_end();
        offset += words * 2;
        index++;
    }
    q100m_enum_after();
    q100m_target_end();
    for (index = 0; index < 4; index++) {
        if (table[index] != NULL) {
            DeleteObject(table[index]);
        }
    }
    DeleteMetaFile(mf);
}

/* ---- Q100MPLY: queries this project's kernel does not answer on a metafile DC yet -------- */

static void q100m_face_line(const char *call, DWORD answer, DWORD error, const char *face)
{
    probe_start("ret");
    probe_str("f", q100m_case);
    probe_str("c", call);
    probe_hex("r", answer);
    probe_hex("e", error);
    probe_str("t", face[0] == 'Z' ? "-" : face);
    probe_end();
}

static void q100m_play_face(void)
{
    static char face[40];
    HDC dc = q100m_new();
    HMETAFILE mf;
    DWORD answer;
    DWORD index;

    if (dc == NULL) {
        return;
    }
    for (index = 0; index < sizeof(face) - 1; index++) {
        face[index] = 'Z';
    }
    face[sizeof(face) - 1] = '\0';
    q100m_arm();
    answer = (DWORD) GetTextFaceA(dc, 32, face);
    q100m_face_line("face", answer, GetLastError(), face);
    q100m_arm();
    answer = (DWORD) GetTextFaceA(dc, 0, NULL);
    q100m_ret("face0", answer, GetLastError());
    SelectObject(dc, q100m_font(-13, FW_NORMAL, FALSE, FALSE, ANSI_CHARSET,
                                VARIABLE_PITCH | FF_SWISS, "Arial", "ffont"));
    for (index = 0; index < sizeof(face) - 1; index++) {
        face[index] = 'Z';
    }
    q100m_arm();
    answer = (DWORD) GetTextFaceA(dc, 32, face);
    q100m_face_line("face2", answer, GetLastError(), face);
    mf = q100m_close(dc);
    if (mf != NULL) {
        DeleteMetaFile(mf);
    }
}

static void q100m_get_line(const char *call, DWORD before, DWORD before_error, DWORD after,
                           DWORD after_error)
{
    probe_start("get");
    probe_str("f", q100m_case);
    probe_str("c", call);
    probe_hex("r0", before);
    probe_hex("e0", before_error);
    probe_hex("r1", after);
    probe_hex("e1", after_error);
    probe_end();
}

/* Each mode and colour asked, set, and asked again. */
static void q100m_play_modes(void)
{
    Q100MDcInt extra = (Q100MDcInt) q100m_gdi("GetTextCharacterExtra");
    HDC dc = q100m_new();
    HMETAFILE mf;
    DWORD before;
    DWORD before_error;
    DWORD after;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    before = (DWORD) GetBkMode(dc);
    before_error = GetLastError();
    SetBkMode(dc, TRANSPARENT);
    q100m_arm();
    after = (DWORD) GetBkMode(dc);
    q100m_get_line("bkm", before, before_error, after, GetLastError());
    q100m_arm();
    before = (DWORD) GetBkColor(dc);
    before_error = GetLastError();
    SetBkColor(dc, RGB(1, 2, 3));
    q100m_arm();
    after = (DWORD) GetBkColor(dc);
    q100m_get_line("bkc", before, before_error, after, GetLastError());
    q100m_arm();
    before = (DWORD) GetTextColor(dc);
    before_error = GetLastError();
    SetTextColor(dc, RGB(4, 5, 6));
    q100m_arm();
    after = (DWORD) GetTextColor(dc);
    q100m_get_line("txc", before, before_error, after, GetLastError());
    q100m_arm();
    before = (DWORD) GetTextAlign(dc);
    before_error = GetLastError();
    SetTextAlign(dc, TA_RIGHT);
    q100m_arm();
    after = (DWORD) GetTextAlign(dc);
    q100m_get_line("tal", before, before_error, after, GetLastError());
    q100m_arm();
    before = (DWORD) GetMapMode(dc);
    before_error = GetLastError();
    SetMapMode(dc, MM_ANISOTROPIC);
    q100m_arm();
    after = (DWORD) GetMapMode(dc);
    q100m_get_line("map", before, before_error, after, GetLastError());
    q100m_arm();
    before = (DWORD) GetROP2(dc);
    before_error = GetLastError();
    SetROP2(dc, R2_XORPEN);
    q100m_arm();
    after = (DWORD) GetROP2(dc);
    q100m_get_line("rop", before, before_error, after, GetLastError());
    q100m_arm();
    before = (DWORD) GetPolyFillMode(dc);
    before_error = GetLastError();
    SetPolyFillMode(dc, WINDING);
    q100m_arm();
    after = (DWORD) GetPolyFillMode(dc);
    q100m_get_line("pfm", before, before_error, after, GetLastError());
    q100m_arm();
    before = (DWORD) GetStretchBltMode(dc);
    before_error = GetLastError();
    SetStretchBltMode(dc, COLORONCOLOR);
    q100m_arm();
    after = (DWORD) GetStretchBltMode(dc);
    q100m_get_line("sbm", before, before_error, after, GetLastError());
    if (extra != NULL) {
        q100m_arm();
        before = (DWORD) extra(dc);
        before_error = GetLastError();
        SetTextCharacterExtra(dc, 3);
        q100m_arm();
        after = (DWORD) extra(dc);
        q100m_get_line("tce", before, before_error, after, GetLastError());
    } else {
        q100m_absent("GetTextCharacterExtra");
    }
    mf = q100m_close(dc);
    if (mf != NULL) {
        DeleteMetaFile(mf);
    }
}

static void q100m_getp_line(const char *call, DWORD before, const POINT *first, DWORD after,
                            const POINT *second)
{
    probe_start("getp");
    probe_str("f", q100m_case);
    probe_str("c", call);
    probe_u32("r0", before);
    probe_point("o0", first->x, first->y);
    probe_u32("r1", after);
    probe_point("o1", second->x, second->y);
    probe_end();
}

/* The origins, extents and positions, asked, set and asked again; SIZEs read as POINTs. */
static void q100m_play_coords(void)
{
    HDC dc = q100m_new();
    HMETAFILE mf;
    POINT first;
    POINT second;
    DWORD before;
    DWORD after;

    if (dc == NULL) {
        return;
    }
    q100m_fill_point(&first);
    before = (DWORD) GetWindowOrgEx(dc, &first);
    SetWindowOrgEx(dc, 10, 20, NULL);
    q100m_fill_point(&second);
    after = (DWORD) GetWindowOrgEx(dc, &second);
    q100m_getp_line("worg", before, &first, after, &second);
    q100m_fill_point(&first);
    before = (DWORD) GetWindowExtEx(dc, (SIZE *) &first);
    SetWindowExtEx(dc, 100, 200, NULL);
    q100m_fill_point(&second);
    after = (DWORD) GetWindowExtEx(dc, (SIZE *) &second);
    q100m_getp_line("wext", before, &first, after, &second);
    q100m_fill_point(&first);
    before = (DWORD) GetViewportOrgEx(dc, &first);
    SetViewportOrgEx(dc, 7, 8, NULL);
    q100m_fill_point(&second);
    after = (DWORD) GetViewportOrgEx(dc, &second);
    q100m_getp_line("vorg", before, &first, after, &second);
    q100m_fill_point(&first);
    before = (DWORD) GetViewportExtEx(dc, (SIZE *) &first);
    SetViewportExtEx(dc, 300, 400, NULL);
    q100m_fill_point(&second);
    after = (DWORD) GetViewportExtEx(dc, (SIZE *) &second);
    q100m_getp_line("vext", before, &first, after, &second);
    q100m_fill_point(&first);
    before = (DWORD) GetCurrentPositionEx(dc, &first);
    MoveToEx(dc, 5, 6, NULL);
    q100m_fill_point(&second);
    after = (DWORD) GetCurrentPositionEx(dc, &second);
    q100m_getp_line("pos", before, &first, after, &second);
    q100m_fill_point(&first);
    before = (DWORD) GetBrushOrgEx(dc, &first);
    q100m_fill_point(&second);
    after = (DWORD) GetDCOrgEx(dc, &second);
    q100m_getp_line("brdc", before, &first, after, &second);
    mf = q100m_close(dc);
    if (mf != NULL) {
        DeleteMetaFile(mf);
    }
}

static void q100m_play_clip(void)
{
    HDC dc = q100m_new();
    HRGN region;
    RECT rect;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_fill_rect(&rect);
    q100m_arm();
    answer = (DWORD) GetClipBox(dc, &rect);
    q100m_ret_rect("box0", answer, GetLastError(), &rect);
    region = CreateRectRgn(0, 0, 1, 1);
    q100m_mine_add(region, "crgn");
    q100m_arm();
    answer = (DWORD) GetClipRgn(dc, region);
    q100m_ret("cliprgn", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) PtVisible(dc, 1, 1);
    q100m_ret("ptvis", answer, GetLastError());
    q100m_set_rect(&rect, 0, 0, 5, 5);
    q100m_arm();
    answer = (DWORD) RectVisible(dc, &rect);
    q100m_ret("rectvis", answer, GetLastError());
    IntersectClipRect(dc, 1, 2, 30, 40);
    q100m_fill_rect(&rect);
    q100m_arm();
    answer = (DWORD) GetClipBox(dc, &rect);
    q100m_ret_rect("box1", answer, GetLastError(), &rect);
    q100m_arm();
    answer = (DWORD) SelectClipRgn(dc, NULL);
    q100m_ret("selnull", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

static void q100m_current_line(HDC dc, const char *at)
{
    HGDIOBJ pen = GetCurrentObject(dc, OBJ_PEN);
    HGDIOBJ brush = GetCurrentObject(dc, OBJ_BRUSH);
    HGDIOBJ font = GetCurrentObject(dc, OBJ_FONT);
    HGDIOBJ bitmap = GetCurrentObject(dc, OBJ_BITMAP);
    HGDIOBJ palette = GetCurrentObject(dc, OBJ_PAL);

    probe_start("cur");
    probe_str("f", q100m_case);
    probe_str("at", at);
    probe_str("pen", q100m_token(pen));
    probe_str("br", q100m_token(brush));
    probe_str("fo", q100m_token(font));
    probe_str("bm", q100m_token(bitmap));
    probe_str("pal", q100m_token(palette));
    probe_end();
}

static void q100m_play_curobj(void)
{
    HDC dc = q100m_new();
    HMETAFILE mf;

    if (dc == NULL) {
        return;
    }
    q100m_current_line(dc, "before");
    SelectObject(dc, q100m_pen(PS_SOLID, 1, RGB(3, 3, 3), "cpen"));
    SelectObject(dc, q100m_brush(RGB(4, 4, 4), "cbrush"));
    SelectObject(dc, q100m_font(-13, FW_NORMAL, FALSE, FALSE, ANSI_CHARSET,
                                VARIABLE_PITCH | FF_SWISS, "Arial", "cfont"));
    q100m_current_line(dc, "after");
    mf = q100m_close(dc);
    if (mf != NULL) {
        DeleteMetaFile(mf);
    }
}

static void q100m_play_misc(void)
{
    Q100MDcInt charset = (Q100MDcInt) q100m_gdi("GetTextCharset");
    Q100MBounds bounds = (Q100MBounds) q100m_gdi("GetBoundsRect");
    Q100MKerning kerning = (Q100MKerning) q100m_gdi("GetKerningPairsA");
    Q100MWindowFromDc window_of =
        (Q100MWindowFromDc) GetProcAddress(GetModuleHandleA("USER32.DLL"), "WindowFromDC");
    HDC dc = q100m_new();
    HMETAFILE mf;
    PALETTEENTRY entry;
    ABC abc;
    POINT point;
    RECT rect;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) GetNearestColor(dc, RGB(1, 2, 3));
    q100m_ret("nearest", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) GetPixel(dc, 0, 0);
    q100m_ret("pixel", answer, GetLastError());
    if (charset != NULL) {
        q100m_arm();
        answer = (DWORD) charset(dc);
        q100m_ret("charset", answer, GetLastError());
    } else {
        q100m_absent("GetTextCharset");
    }
    abc.abcA = Q100M_FILL;
    abc.abcB = (UINT) Q100M_FILL;
    abc.abcC = Q100M_FILL;
    q100m_arm();
    answer = (DWORD) GetCharABCWidthsA(dc, 'A', 'A', &abc);
    q100m_ret_xy("abc", answer, GetLastError(), abc.abcA, (LONG) abc.abcB);
    q100m_arm();
    answer = (DWORD) GetOutlineTextMetricsA(dc, 0, NULL);
    q100m_ret("otm", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) GetSystemPaletteEntries(dc, 0, 1, &entry);
    q100m_ret("syspal", answer, GetLastError());
    point.x = 3;
    point.y = 4;
    q100m_arm();
    answer = (DWORD) LPtoDP(dc, &point, 1);
    q100m_ret_xy("lptodp", answer, GetLastError(), point.x, point.y);
    point.x = 3;
    point.y = 4;
    q100m_arm();
    answer = (DWORD) DPtoLP(dc, &point, 1);
    q100m_ret_xy("dptolp", answer, GetLastError(), point.x, point.y);
    if (window_of != NULL) {
        q100m_arm();
        answer = (DWORD) window_of(dc);
        q100m_ret_obj("window", (HGDIOBJ) answer, GetLastError());
    } else {
        q100m_absent("WindowFromDC");
    }
    if (bounds != NULL) {
        q100m_fill_rect(&rect);
        q100m_arm();
        answer = bounds(dc, &rect, 0);
        q100m_ret_rect("bounds", answer, GetLastError(), &rect);
    } else {
        q100m_absent("GetBoundsRect");
    }
    if (kerning != NULL) {
        q100m_arm();
        answer = kerning(dc, 0, NULL);
        q100m_ret("kerning", answer, GetLastError());
    } else {
        q100m_absent("GetKerningPairsA");
    }
    mf = q100m_close(dc);
    if (mf != NULL) {
        DeleteMetaFile(mf);
    }
}

/* PlayMetaFile with a metafile DC as its target: what the second metafile records. */
static void q100m_play_playmf(void)
{
    HMETAFILE mf = q100m_play_source();
    HDC dc;
    DWORD answer;

    if (mf == NULL) {
        return;
    }
    dc = q100m_new();
    if (dc != NULL) {
        q100m_arm();
        answer = (DWORD) PlayMetaFile(dc, mf);
        q100m_ret("playmf", answer, GetLastError());
        q100m_close_dump(dc, Q100M_ROWS);
    }
    DeleteMetaFile(mf);
}

/* StretchDIBits and SetDIBitsToDevice of a 5 by 4 24-bit DIB. */
static void q100m_play_dibs(void)
{
    static BITMAPINFO info;
    static BYTE bits[4 * 16];
    HDC dc = q100m_new();
    DWORD answer;
    DWORD index;

    if (dc == NULL) {
        return;
    }
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = 40;
    info.bmiHeader.biWidth = 5;
    info.bmiHeader.biHeight = 4;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    for (index = 0; index < sizeof(bits); index++) {
        bits[index] = (BYTE) (index * 11);
    }
    q100m_arm();
    answer = (DWORD) StretchDIBits(dc, 0, 0, 10, 8, 0, 0, 5, 4, bits, &info, DIB_RGB_COLORS,
                                   SRCCOPY);
    q100m_ret("stretch", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetDIBitsToDevice(dc, 1, 2, 5, 4, 0, 0, 0, 4, bits, &info, DIB_RGB_COLORS);
    q100m_ret("todev", answer, GetLastError());
    q100m_close_dump(dc, Q100M_ROWS);
}

/* ---- Q100MGON: metafiles and their DCs ended the wrong way, used after their end -------- */

static HDC q100m_gone_target(void)
{
    return q100m_target_make() ? q100m_target : NULL;
}

static void q100m_gone_mfdel(void)
{
    HMETAFILE mf = q100m_short();
    DWORD answer;

    if (mf == NULL || q100m_gone_target() == NULL) {
        return;
    }
    q100m_arm();
    answer = (DWORD) DeleteObject(mf);
    q100m_ret("delobj", answer, GetLastError());
    q100m_arm();
    answer = GetMetaFileBitsEx(mf, 0, NULL);
    q100m_ret("size", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) PlayMetaFile(q100m_target, mf);
    q100m_ret("play", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) DeleteMetaFile(mf);
    q100m_ret("delmf", answer, GetLastError());
    q100m_target_end();
}

static void q100m_gone_dcdel(void)
{
    HDC dc = q100m_new();
    HMETAFILE mf;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    SetBkMode(dc, TRANSPARENT);
    q100m_arm();
    answer = (DWORD) DeleteObject(dc);
    q100m_ret("delobj", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetBkMode(dc, OPAQUE);
    q100m_ret("bkm", answer, GetLastError());
    q100m_arm();
    mf = CloseMetaFile(dc);
    q100m_ret("close", mf != NULL, GetLastError());
    if (mf != NULL) {
        q100m_dump(mf, Q100M_ROWS);
        DeleteMetaFile(mf);
    }
    q100m_case = "dcdel2";
    dc = q100m_new();
    if (dc == NULL) {
        return;
    }
    SetBkMode(dc, TRANSPARENT);
    q100m_arm();
    answer = (DWORD) DeleteDC(dc);
    q100m_ret("deletedc", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetBkMode(dc, OPAQUE);
    q100m_ret("bkm", answer, GetLastError());
    q100m_arm();
    mf = CloseMetaFile(dc);
    q100m_ret("close", mf != NULL, GetLastError());
    if (mf != NULL) {
        q100m_dump(mf, Q100M_ROWS);
        DeleteMetaFile(mf);
    }
}

/* The DC after CloseMetaFile: what each call answers, and whether its metafile changes. */
static void q100m_gone_dcafter(void)
{
    HDC dc = q100m_new();
    HMETAFILE mf;
    HMETAFILE again;
    HGDIOBJ object;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    SetBkMode(dc, TRANSPARENT);
    mf = q100m_close(dc);
    if (mf == NULL) {
        return;
    }
    q100m_arm();
    answer = GetObjectType(dc);
    q100m_ret("type", answer, GetLastError());
    q100m_arm();
    answer = (DWORD) SetBkMode(dc, OPAQUE);
    q100m_ret("bkm", answer, GetLastError());
    q100m_arm();
    object = SelectObject(dc, q100m_pen(PS_SOLID, 1, RGB(5, 5, 5), "apen"));
    q100m_ret_obj("select", object, GetLastError());
    q100m_arm();
    answer = (DWORD) GetDeviceCaps(dc, TECHNOLOGY);
    q100m_ret("caps", answer, GetLastError());
    q100m_arm();
    again = CloseMetaFile(dc);
    q100m_ret("close2", again != NULL, GetLastError());
    q100m_arm();
    answer = (DWORD) DeleteDC(dc);
    q100m_ret("deletedc", answer, GetLastError());
    q100m_dump(mf, Q100M_ROWS);
    DeleteMetaFile(mf);
    if (again != NULL) {
        q100m_case = "dcafter2";
        q100m_dump(again, Q100M_ROWS);
        DeleteMetaFile(again);
    }
}

static void q100m_gone_enum(DWORD mode)
{
    HMETAFILE mf = q100m_enum_source();
    DWORD answer;

    if (mf == NULL || q100m_gone_target() == NULL) {
        return;
    }
    q100m_target_dress();
    q100m_enum_run(mf, mode);
    probe_start("del");
    probe_str("f", q100m_case);
    probe_hex("r", q100m_enum_deleted);
    probe_end();
    q100m_arm();
    answer = GetMetaFileBitsEx(mf, 0, NULL);
    q100m_ret("size", answer, GetLastError());
    q100m_target_end();
}

static void q100m_gone_enumdel0(void)
{
    q100m_gone_enum(Q100M_ENUM_DELETE_STOP);
}

static void q100m_gone_enumdel1(void)
{
    q100m_gone_enum(Q100M_ENUM_DELETE_GO);
}

/* ---- the entries -------------------------------------------------------------------------- */

/* The cases this project's kernel answers first, those it does not yet after them. */
static const Q100MCase q100m_meta_cases[] = {
    {"empty", q100m_rec_empty},       {"bkmode", q100m_rec_bkmode},
    {"txcolor", q100m_rec_txcolor},   {"bkcolor", q100m_rec_bkcolor},
    {"txalign", q100m_rec_txalign},   {"mapmode", q100m_rec_mapmode},
    {"savedc", q100m_rec_savedc},     {"cliprect", q100m_rec_cliprect},
    {"winorg", q100m_rec_winorg},     {"winext", q100m_rec_winext},
    {"vporg", q100m_rec_vporg},       {"vpext", q100m_rec_vpext},
    {"scalewin", q100m_rec_scalewin}, {"patblt", q100m_rec_patblt},
    {"selfont", q100m_rec_selfont},   {"selpen", q100m_rec_selpen},
    {"selbrush", q100m_rec_selbrush}, {"selstock", q100m_rec_selstock},
    {"selpat", q100m_rec_selpat},     {"selpat24", q100m_rec_selpat24},
    {"seldib", q100m_rec_seldib},     {"selbmp", q100m_rec_selbmp},
    {"selrgn", q100m_rec_selrgn},     {"selagain", q100m_rec_selagain},
    {"selmany", q100m_rec_selmany},   {"text", q100m_rec_text},
    {"ext", q100m_rec_ext},           {"ext600", q100m_rec_ext600},
    {"text600", q100m_rec_text600},   {"text2048", q100m_rec_text2048},
    {"x_lines", q100m_rec_lines},     {"x_shapes", q100m_rec_shapes},
    {"x_modes", q100m_rec_modes},     {"x_offset", q100m_rec_offsets},
    {"x_pal", q100m_rec_palette},     {"x_rgn", q100m_rec_regions},
};

static const Q100MCase q100m_play_cases[] = {
    {"caps", q100m_play_caps},         {"measure", q100m_play_measure},
    {"types", q100m_play_types},       {"bitsize", q100m_play_bitsize},
    {"setbits", q100m_play_setbits},   {"bb_cmp", q100m_play_bbcmp},
    {"bb_mono", q100m_play_bbmono},    {"bb_dib8", q100m_play_bbdib8},
    {"sb_cmp", q100m_play_sbcmp},      {"bb_nosrc", q100m_play_bbnosrc},
    {"bb_win", q100m_play_bbwin},      {"play", q100m_play_play},
    {"playsave", q100m_play_save},     {"enum", q100m_play_enum},
    {"enumstop", q100m_play_enumstop}, {"enumnop", q100m_play_enumnop},
    {"enumwrt", q100m_play_enumwrt},
    {"recown", q100m_play_recown},     {"x_face", q100m_play_face},
    {"x_modes", q100m_play_modes},     {"x_coords", q100m_play_coords},
    {"x_clip", q100m_play_clip},       {"x_curobj", q100m_play_curobj},
    {"x_misc", q100m_play_misc},       {"x_playmf", q100m_play_playmf},
    {"x_dibs", q100m_play_dibs},
};

/* The worst last: deleting the metafile inside EnumMetaFile and going on over it. */
static const Q100MCase q100m_gone_cases[] = {
    {"enumown", q100m_play_enumown},   {"mfdel", q100m_gone_mfdel},
    {"dcdel", q100m_gone_dcdel},
    {"dcafter", q100m_gone_dcafter},   {"enumdel0", q100m_gone_enumdel0},
    {"enumdel1", q100m_gone_enumdel1},
};

static const Q100MEntry q100m_entries[] = {
    {Q100M_META_ID, Q100M_META_WORD, q100m_meta_cases,
     sizeof(q100m_meta_cases) / sizeof(q100m_meta_cases[0]), 0},
    {Q100M_PLAY_ID, Q100M_PLAY_WORD, q100m_play_cases,
     sizeof(q100m_play_cases) / sizeof(q100m_play_cases[0]), 0},
    {Q100M_GONE_ID, Q100M_GONE_WORD, q100m_gone_cases,
     sizeof(q100m_gone_cases) / sizeof(q100m_gone_cases[0]), 1},
};

/* ---- the children ------------------------------------------------------------------------- */

static void q100m_map_open(void)
{
    HANDLE map = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096,
                                    Q100M_MAP_NAME);

    q100m_slots = map != NULL ? (DWORD *) MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0) : NULL;
}

/* Every child ends itself, whatever call it is stuck in. */
static DWORD WINAPI q100m_guard(LPVOID parameter)
{
    (void) parameter;
    Sleep(q100m_life);
    ExitProcess(Q100M_GUARD_CODE);
    return 0;
}

/* What every case shares: the screen, the stock objects' handles, a long text and its advances. */
static void q100m_setup(void)
{
    static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    DWORD index;

    q100m_screen = GetDC(NULL);
    for (index = 0; index < Q100M_STOCKS; index++) {
        q100m_stock[index] = GetStockObject((int) index);
    }
    for (index = 0; index < Q100M_TEXT_MAX; index++) {
        q100m_text[index] = letters[index % 36];
        q100m_dx[index] = (INT) (6 + index % 3);
    }
    q100m_text[Q100M_TEXT_MAX] = '\0';
}

/* A child runs its cases from the one it is given (only that one, for Q100MGON) and ends. */
static void q100m_child(const Q100MEntry *entry)
{
    DWORD start = probe_argument_hex(Q100M_KID_WORD);
    HANDLE guard;
    DWORD id;
    DWORD index;

    q100m_life = entry->single ? Q100M_ONE_LIFE_MS : Q100M_LIST_LIFE_MS;
    guard = CreateThread(NULL, 0, q100m_guard, NULL, 0, &id);
    if (guard != NULL) {
        CloseHandle(guard);
    }
    q100m_map_open();
    q100m_setup();
    for (index = start; index < entry->count; index++) {
        if (q100m_slots != NULL) {
            q100m_slots[0] = index + 1;
        }
        q100m_case = entry->cases[index].name;
        q100m_mine_count = 0;
        entry->cases[index].run();
        if (entry->single) {
            break;
        }
    }
    if (q100m_slots != NULL) {
        q100m_slots[1] = Q100M_DONE;
    }
    ExitProcess(Q100M_KID_CODE);
}

/* This program again with "<word> /q100mkid <start>"; its exit code, and whether it was ended. */
static DWORD q100m_spawn(const Q100MEntry *entry, DWORD start, int *spawned, int *stopped)
{
    char arguments[48];
    PROCESS_INFORMATION process;
    DWORD length = 0;
    DWORD code = 0;
    DWORD index;
    DWORD wait = (entry->single ? Q100M_ONE_LIFE_MS : Q100M_LIST_LIFE_MS) + Q100M_SLACK_MS;

    *stopped = 0;
    for (index = 0; entry->word[index] != '\0'; index++) {
        arguments[length++] = entry->word[index];
    }
    arguments[length++] = ' ';
    for (index = 0; Q100M_KID_WORD[index] != '\0'; index++) {
        arguments[length++] = Q100M_KID_WORD[index];
    }
    arguments[length++] = ' ';
    probe_format_hex(arguments, length, start);
    *spawned = probe_spawn_self(arguments, &process) != 0;
    if (!*spawned) {
        return 0;
    }
    if (WaitForSingleObject(process.hProcess, wait) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, Q100M_STOPPED);
        WaitForSingleObject(process.hProcess, 3000);
        *stopped = 1;
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}

/*
 * The cases in children: one child for the whole list, another after any
 * case that ended its child; or, for Q100MGON, one child for each case.
 */
static void q100m_parent(const Q100MEntry *entry)
{
    DWORD start = 0;
    DWORD all = 0;

    q100m_map_open();
    probe_start("kmap");
    probe_set("v", q100m_slots);
    probe_end();
    while (start < entry->count) {
        DWORD code;
        DWORD at;
        int spawned;
        int stopped;

        if (q100m_too_late(entry->cases[start].name)) {
            break;
        }
        if (q100m_slots != NULL) {
            q100m_slots[0] = 0;
            q100m_slots[1] = 0;
        }
        code = q100m_spawn(entry, start, &spawned, &stopped);
        if (!spawned) {
            probe_start("spawn");
            probe_str("f", entry->cases[start].name);
            probe_u32("ok", 0);
            probe_end();
            break;
        }
        at = q100m_slots != NULL ? q100m_slots[0] : 0;
        if (entry->single) {
            probe_start("ended");
            probe_str("f", entry->cases[start].name);
            probe_hex("code", code);
            probe_u32("stopped", (DWORD) stopped);
            probe_u32("done", (DWORD) (q100m_slots != NULL && q100m_slots[1] == Q100M_DONE));
            probe_end();
            start++;
            continue;
        }
        if (q100m_slots != NULL && q100m_slots[1] == Q100M_DONE) {
            all = 1;
            break;
        }
        probe_start("kidend");
        probe_str("f", at > start && at <= entry->count ? entry->cases[at - 1].name : "-");
        probe_hex("code", code);
        probe_u32("stopped", (DWORD) stopped);
        probe_end();
        start = at > start ? at : start + 1;
    }
    probe_start("kids");
    probe_u32("n", entry->count);
    probe_u32("all", all);
    probe_end();
}

static const Q100MEntry *q100m_entry_of_command(void)
{
    if (probe_has_argument(Q100M_PLAY_WORD)) {
        return &q100m_entries[1];
    }
    if (probe_has_argument(Q100M_GONE_WORD)) {
        return &q100m_entries[2];
    }
    return &q100m_entries[0];
}

void w95t_entry(void)
{
    const Q100MEntry *entry;

    probe_no_fault_box();
    q100m_started = GetTickCount();
    entry = q100m_entry_of_command();
    probe_begin(entry->id);
    if (probe_has_argument(Q100M_KID_WORD)) {
        q100m_child(entry);
    }
    probe_in_init(entry->id);
    probe_env("start");
    q100m_parent(entry);
    probe_env("end");
    probe_finish();
}
