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
 * Metafiles given what Windows 95's 16-bit GDI may not survive, for copy T2's
 * list only (RUN12X), each case in this program started again ("/q100rkid
 * N", N in hex) with a guard that ends it at 4 s and a parent that ends it at
 * 6 s, the worst last:
 *   - delclose: a pen, a brush and a font selected into a metafile DC,
 *     deleted after CloseMetaFile, then the metafile played;
 *   - delopen: a pen that is no longer the DC's and a brush that still is,
 *     deleted while the DC is open, then a pen and a brush selected after
 *     them: whether a DELETEOBJECT record is written, which slots the new
 *     objects take and the header's mtNoObjects, and what plays;
 *   - norect: ExtTextOutA with ETO_OPAQUE and then ETO_CLIPPED but no
 *     rectangle, as recorded;
 *   - setver, setdisk, sethdr: SetMetaFileBitsEx with mtVersion 0x0100, with
 *     mtType 2 (a disk metafile's header) and 3, and with a header of ten
 *     words: whether a metafile is made, what GetMetaFileBitsEx hands back
 *     (the type kept or made 1) and whether it plays;
 *   - unknown: a record of function 0x0149, which no call makes, between a
 *     SETBKMODE and a PATBLT, then one of 0x0300 (three words), whose low
 *     byte is EOF's: PlayMetaFile's answer, whether the PATBLT after it was
 *     played, what EnumMetaFile hands its callback and PlayMetaFileRecord's
 *     answers;
 *   - setsmall: SetMetaFileBitsEx given 16 bytes, a header whose mtSize is
 *     the header alone with records after it, and an mtSize of 0;
 *   - setbig: an mtSize 64 bytes past the bytes given, then 64 KB past them.
 * Every metafile the bad bytes make is played onto an 8 by 8 white memory
 * DC whose pixel (1,1) says whether the PATBLT (BLACKNESS) inside ran.
 *
 * Each child writes its own lines while this process waits; this process
 * writes how each ended. Nothing outside these processes is changed and
 * nothing is written to disk.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define Q100R_ID "Q100MRSK"
#define Q100R_WORD "/mrisk"
#define Q100R_KID_WORD "/q100rkid"
#define Q100R_MAP_NAME "W95T_Q100MRSK"
#define Q100R_KID_CODE 0x10000000UL
#define Q100R_GUARD_CODE 0x100DEAD0UL
#define Q100R_DONE 0x100D0E00UL
#define Q100R_STOPPED 0xDEADDEADUL
#define Q100R_LIFE_MS 4000UL
#define Q100R_WAIT_MS 6000UL
#define Q100R_LATE_MS 30000UL
#define Q100R_SENTINEL 0x0000A5A5UL

#define Q100R_HEADER 18
#define Q100R_HEAD 6
#define Q100R_ROW 12
#define Q100R_ROWS 7
#define Q100R_RECORDS_MAX 64
#define Q100R_BYTES 512
#define Q100R_SEEN_MAX 16

/* A function no call records, and one whose low byte is META_EOF's. */
#define Q100R_UNKNOWN 0x0149
#define Q100R_LOW_EOF 0x0300

#define Q100R_TARGET 8
#define Q100R_WHITE 0x00FFFFFFUL

typedef void (*Q100RRun)(void);

typedef struct Q100RCase
{
    const char *name;
    Q100RRun run;
} Q100RCase;

static const char *q100r_case = "-";
static DWORD q100r_started;
static DWORD *q100r_slots;
static HDC q100r_screen;
static HGDIOBJ q100r_mine[16];
static const char *q100r_mine_names[16];
static DWORD q100r_mine_count;
static char q100r_token_text[12];
static BYTE q100r_bits[Q100R_BYTES];
static BYTE q100r_bytes[Q100R_BYTES];
static DWORD q100r_size;
static DWORD q100r_largest;
static HDC q100r_target;
static HBITMAP q100r_target_bitmap;
static HGDIOBJ q100r_target_old;
static DWORD q100r_seen[Q100R_SEEN_MAX];
static DWORD q100r_seen_played[Q100R_SEEN_MAX];
static DWORD q100r_seen_count;

/* ---- lines ------------------------------------------------------------------------------ */

static DWORD q100r_u16(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8);
}

static DWORD q100r_u32(const BYTE *at)
{
    return q100r_u16(at) | (q100r_u16(at + 2) << 16);
}

static void q100r_hex(const BYTE *bytes, DWORD count, char *out)
{
    static const char digits[] = "0123456789ABCDEF";
    DWORD index;

    for (index = 0; index < count && index < Q100R_ROW; index++) {
        out[2 * index] = digits[bytes[index] >> 4];
        out[2 * index + 1] = digits[bytes[index] & 15];
    }
    out[2 * index] = '\0';
}

static void q100r_arm(void)
{
    SetLastError(Q100R_SENTINEL);
}

static void q100r_mine_add(HGDIOBJ object, const char *name)
{
    if (object != NULL && q100r_mine_count < 16) {
        q100r_mine[q100r_mine_count] = object;
        q100r_mine_names[q100r_mine_count] = name;
        q100r_mine_count++;
    }
}

/* A small answer as itself, one of the probe's objects by its name, else "other". */
static const char *q100r_token(HGDIOBJ object)
{
    DWORD value = (DWORD) object;
    DWORD index;

    if (value < 10) {
        q100r_token_text[0] = (char) ('0' + value);
        q100r_token_text[1] = '\0';
        return q100r_token_text;
    }
    for (index = q100r_mine_count; index > 0; index--) {
        if (q100r_mine[index - 1] == object) {
            return q100r_mine_names[index - 1];
        }
    }
    return "other";
}

static void q100r_ret(const char *call, DWORD answer, DWORD error)
{
    probe_start("ret");
    probe_str("f", q100r_case);
    probe_str("c", call);
    probe_hex("r", answer);
    probe_hex("e", error);
    probe_end();
}

static void q100r_ret_obj(const char *call, HGDIOBJ answer, DWORD error)
{
    probe_start("ret");
    probe_str("f", q100r_case);
    probe_str("c", call);
    probe_str("r", q100r_token(answer));
    probe_hex("e", error);
    probe_end();
}

/* ---- a metafile's bytes ----------------------------------------------------------------- */

static void q100r_record(DWORD index, const BYTE *record, DWORD bytes, DWORD function)
{
    char hex[2 * Q100R_ROW + 1];
    DWORD parameters = bytes - Q100R_HEAD;
    DWORD at;
    DWORD row = 0;
    DWORD shown;

    q100r_hex(record + Q100R_HEAD, parameters, hex);
    probe_start("r");
    probe_str("f", q100r_case);
    probe_u32("n", index);
    probe_u32("w", bytes / 2);
    probe_hex("fn", function);
    probe_hex("crc", probe_crc32(0, record, bytes));
    probe_str("b", hex);
    probe_end();
    for (at = Q100R_ROW; at < parameters && row < Q100R_ROWS; at += Q100R_ROW) {
        shown = parameters - at < Q100R_ROW ? parameters - at : Q100R_ROW;
        q100r_hex(record + Q100R_HEAD + at, shown, hex);
        probe_start("rb");
        probe_str("f", q100r_case);
        probe_u32("n", index);
        probe_u32("at", at);
        probe_str("b", hex);
        probe_end();
        row++;
    }
}

/* Every record from the header's end, and where the walk stopped when not at EOF and the end. */
static void q100r_records(const BYTE *bits, DWORD got)
{
    DWORD offset = q100r_u16(bits + 2) * 2;
    DWORD index = 0;
    int ended = 0;

    if (offset < Q100R_HEADER || offset > got) {
        offset = Q100R_HEADER;
    }
    while (offset + Q100R_HEAD <= got && index < Q100R_RECORDS_MAX) {
        DWORD words = q100r_u32(bits + offset);
        DWORD function = q100r_u16(bits + offset + 4);

        if (words < 3 || words > (got - offset) / 2) {
            break;
        }
        q100r_record(index, bits + offset, words * 2, function);
        offset += words * 2;
        index++;
        if (function == 0) {
            ended = 1;
            break;
        }
    }
    if (!ended || offset != got) {
        probe_start("rend");
        probe_str("f", q100r_case);
        probe_u32("n", index);
        probe_u32("at", offset);
        probe_u32("eof", (DWORD) ended);
        probe_u32("left", got - offset);
        probe_end();
    }
}

/* A metafile's bytes as GetMetaFileBitsEx hands them out: size, CRC, header and records. */
static void q100r_dump(HMETAFILE mf)
{
    DWORD size;
    DWORD got = 0;
    DWORD error;

    q100r_arm();
    size = GetMetaFileBitsEx(mf, 0, NULL);
    error = GetLastError();
    if (size != 0 && size <= sizeof(q100r_bits)) {
        got = GetMetaFileBitsEx(mf, size, q100r_bits);
    }
    probe_start("mf");
    probe_str("f", q100r_case);
    probe_u32("sz", size);
    probe_u32("got", got);
    probe_hex("e", error);
    probe_hex("crc", probe_crc32(0, q100r_bits, got));
    probe_end();
    if (got < Q100R_HEADER) {
        return;
    }
    probe_start("mfh");
    probe_str("f", q100r_case);
    probe_u32("t", q100r_u16(q100r_bits));
    probe_u32("hs", q100r_u16(q100r_bits + 2));
    probe_hex("v", q100r_u16(q100r_bits + 4));
    probe_u32("w", q100r_u32(q100r_bits + 6));
    probe_u32("no", q100r_u16(q100r_bits + 10));
    probe_u32("mx", q100r_u32(q100r_bits + 12));
    probe_u32("np", q100r_u16(q100r_bits + 16));
    probe_end();
    q100r_records(q100r_bits, got);
}

static HDC q100r_new(void)
{
    HDC dc;

    q100r_arm();
    dc = CreateMetaFileA(NULL);
    if (dc == NULL) {
        q100r_ret("create", 0, GetLastError());
    }
    return dc;
}

static HMETAFILE q100r_close(HDC dc)
{
    HMETAFILE mf;

    q100r_arm();
    mf = CloseMetaFile(dc);
    if (mf == NULL) {
        q100r_ret("close", 0, GetLastError());
    }
    return mf;
}

/* ---- the target every metafile plays onto ----------------------------------------------- */

static int q100r_target_make(void)
{
    q100r_target = CreateCompatibleDC(q100r_screen);
    q100r_target_bitmap = CreateCompatibleBitmap(q100r_screen, Q100R_TARGET, Q100R_TARGET);
    if (q100r_target == NULL || q100r_target_bitmap == NULL) {
        probe_start("absent");
        probe_str("f", q100r_case);
        probe_str("c", "target");
        probe_end();
        return 0;
    }
    q100r_target_old = SelectObject(q100r_target, q100r_target_bitmap);
    return 1;
}

static void q100r_target_end(void)
{
    SelectObject(q100r_target, GetStockObject(BLACK_PEN));
    SelectObject(q100r_target, GetStockObject(WHITE_BRUSH));
    SelectObject(q100r_target, q100r_target_old);
    DeleteDC(q100r_target);
    DeleteObject(q100r_target_bitmap);
}

/* PlayMetaFile onto the white target: its answer, and pixel (1,1), black if the PATBLT ran. */
static void q100r_play(HMETAFILE mf, const char *call)
{
    DWORD answer;
    DWORD error;

    PatBlt(q100r_target, 0, 0, Q100R_TARGET, Q100R_TARGET, WHITENESS);
    q100r_arm();
    answer = (DWORD) PlayMetaFile(q100r_target, mf);
    error = GetLastError();
    probe_start("play");
    probe_str("f", q100r_case);
    probe_str("c", call);
    probe_hex("r", answer);
    probe_hex("e", error);
    probe_hex("px", (DWORD) GetPixel(q100r_target, 1, 1));
    probe_end();
}

/* ---- metafile bytes made by hand -------------------------------------------------------- */

static void q100r_word(DWORD value)
{
    if (q100r_size + 2 <= sizeof(q100r_bytes)) {
        q100r_bytes[q100r_size] = (BYTE) (value & 0xFF);
        q100r_bytes[q100r_size + 1] = (BYTE) ((value >> 8) & 0xFF);
        q100r_size += 2;
    }
}

static void q100r_dword(DWORD value)
{
    q100r_word(value & 0xFFFF);
    q100r_word(value >> 16);
}

static void q100r_put_dword(DWORD at, DWORD value)
{
    q100r_bytes[at] = (BYTE) (value & 0xFF);
    q100r_bytes[at + 1] = (BYTE) ((value >> 8) & 0xFF);
    q100r_bytes[at + 2] = (BYTE) ((value >> 16) & 0xFF);
    q100r_bytes[at + 3] = (BYTE) ((value >> 24) & 0xFF);
}

/* A header of @p words words (9 is a METAHEADER's), its sizes filled in by q100r_finish. */
static void q100r_begin(DWORD type, DWORD words, DWORD version)
{
    DWORD index;

    q100r_size = 0;
    q100r_largest = 0;
    q100r_word(type);
    q100r_word(words);
    q100r_word(version);
    q100r_dword(0);
    q100r_word(0);
    q100r_dword(0);
    q100r_word(0);
    for (index = 9; index < words; index++) {
        q100r_word(0);
    }
}

static void q100r_add(DWORD function, const WORD *parameters, DWORD count)
{
    DWORD index;

    q100r_dword(3 + count);
    q100r_word(function);
    for (index = 0; index < count; index++) {
        q100r_word(parameters[index]);
    }
    if (3 + count > q100r_largest) {
        q100r_largest = 3 + count;
    }
}

/* EOF, then mtSize (in words: all of it, unless @p words says otherwise) and mtMaxRecord. */
static void q100r_finish(DWORD words)
{
    q100r_add(0, NULL, 0);
    q100r_put_dword(6, words != 0 ? words : q100r_size / 2);
    q100r_put_dword(12, q100r_largest);
}

/*
 * SETBKMODE (TRANSPARENT), then @p function when it is not 0, with as many
 * words as its high byte says a record of it has, then a PATBLT.
 */
static void q100r_body(DWORD function)
{
    static const WORD mode[1] = {TRANSPARENT};
    static const WORD odd[4] = {0x1234, 0x5678, 0x1357, 0x2468};
    static const WORD black[6] = {0x0042, 0x0000, 4, 4, 0, 0};
    DWORD count = (function >> 8) & 0xFF;

    q100r_add(META_SETBKMODE, mode, 1);
    if (function != 0) {
        q100r_add(function, odd, count < 4 ? count : 4);
    }
    q100r_add(META_PATBLT, black, 6);
}

/*
 * The bytes made, given to SetMetaFileBitsEx as @p size of them (0: all):
 * whether it answers a metafile, then that metafile's bytes and its play.
 */
static HMETAFILE q100r_set(const char *call, DWORD size)
{
    HMETAFILE mf;

    q100r_arm();
    mf = SetMetaFileBitsEx(size != 0 ? size : q100r_size, q100r_bytes);
    q100r_ret(call, mf != NULL, GetLastError());
    if (mf != NULL) {
        q100r_dump(mf);
        q100r_play(mf, call);
    }
    return mf;
}

static void q100r_set_and_delete(const char *call, DWORD size)
{
    HMETAFILE mf = q100r_set(call, size);
    DWORD answer;

    if (mf != NULL) {
        q100r_arm();
        answer = (DWORD) DeleteMetaFile(mf);
        q100r_ret("delete", answer, GetLastError());
    }
}

/* ---- the cases -------------------------------------------------------------------------- */

static void q100r_delclose(void)
{
    HDC dc = q100r_new();
    HMETAFILE mf;
    HPEN pen;
    HBRUSH brush;
    HFONT font;
    DWORD answer;

    if (dc == NULL || !q100r_target_make()) {
        return;
    }
    pen = CreatePen(PS_SOLID, 1, RGB(1, 2, 3));
    brush = CreateSolidBrush(RGB(4, 5, 6));
    font = CreateFontA(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                       VARIABLE_PITCH | FF_SWISS, "Arial");
    if (pen == NULL || brush == NULL || font == NULL) {
        q100r_ret("objects", 0, GetLastError());
        return;
    }
    SelectObject(dc, pen);
    SelectObject(dc, brush);
    SelectObject(dc, font);
    PatBlt(dc, 0, 0, 4, 4, BLACKNESS);
    mf = q100r_close(dc);
    if (mf == NULL) {
        return;
    }
    q100r_arm();
    answer = (DWORD) DeleteObject(pen);
    q100r_ret("pen", answer, GetLastError());
    q100r_arm();
    answer = (DWORD) DeleteObject(brush);
    q100r_ret("brush", answer, GetLastError());
    q100r_arm();
    answer = (DWORD) DeleteObject(font);
    q100r_ret("font", answer, GetLastError());
    q100r_ret("pentype", GetObjectType(pen), 0);
    q100r_dump(mf);
    q100r_play(mf, "play");
    DeleteMetaFile(mf);
    q100r_target_end();
}

/*
 * Pen A, brush B and pen C selected (slots 0 to 2 if each takes one), A
 * deleted with C the DC's pen and B deleted while still its brush, then pen
 * D and brush E selected: which slots they take, and mtNoObjects.
 */
static void q100r_delopen(void)
{
    HDC dc = q100r_new();
    HMETAFILE mf;
    HPEN first;
    HBRUSH brush;
    HPEN third;
    HPEN fourth;
    HBRUSH fifth;
    HGDIOBJ answer;
    DWORD deleted;

    if (dc == NULL || !q100r_target_make()) {
        return;
    }
    first = CreatePen(PS_SOLID, 1, RGB(10, 0, 0));
    brush = CreateSolidBrush(RGB(0, 10, 0));
    third = CreatePen(PS_SOLID, 1, RGB(0, 0, 10));
    fourth = CreatePen(PS_SOLID, 1, RGB(20, 0, 0));
    fifth = CreateSolidBrush(RGB(0, 20, 0));
    q100r_mine_add(first, "penA");
    q100r_mine_add(brush, "brushB");
    q100r_mine_add(third, "penC");
    q100r_mine_add(fourth, "penD");
    q100r_mine_add(fifth, "brushE");
    if (first == NULL || brush == NULL || third == NULL || fourth == NULL || fifth == NULL) {
        q100r_ret("objects", 0, GetLastError());
        return;
    }
    q100r_arm();
    answer = SelectObject(dc, first);
    q100r_ret_obj("selA", answer, GetLastError());
    q100r_arm();
    answer = SelectObject(dc, brush);
    q100r_ret_obj("selB", answer, GetLastError());
    q100r_arm();
    answer = SelectObject(dc, third);
    q100r_ret_obj("selC", answer, GetLastError());
    q100r_arm();
    deleted = (DWORD) DeleteObject(first);
    q100r_ret("delA", deleted, GetLastError());
    q100r_ret("typeA", GetObjectType(first), 0);
    q100r_arm();
    deleted = (DWORD) DeleteObject(brush);
    q100r_ret("delB", deleted, GetLastError());
    q100r_ret("typeB", GetObjectType(brush), 0);
    q100r_arm();
    answer = SelectObject(dc, fourth);
    q100r_ret_obj("selD", answer, GetLastError());
    q100r_arm();
    answer = SelectObject(dc, fifth);
    q100r_ret_obj("selE", answer, GetLastError());
    PatBlt(dc, 0, 0, 4, 4, BLACKNESS);
    mf = q100r_close(dc);
    if (mf == NULL) {
        return;
    }
    q100r_dump(mf);
    q100r_play(mf, "play");
    DeleteMetaFile(mf);
    q100r_target_end();
}

/* ETO_OPAQUE and ETO_CLIPPED with no rectangle to copy. */
static void q100r_norect(void)
{
    HDC dc = q100r_new();
    HMETAFILE mf;
    DWORD answer;

    if (dc == NULL) {
        return;
    }
    q100r_arm();
    answer = (DWORD) ExtTextOutA(dc, 5, 6, ETO_OPAQUE, NULL, "Ab", 2, NULL);
    q100r_ret("opaque", answer, GetLastError());
    q100r_arm();
    answer = (DWORD) ExtTextOutA(dc, 5, 6, ETO_CLIPPED, NULL, "Cd", 2, NULL);
    q100r_ret("clipped", answer, GetLastError());
    mf = q100r_close(dc);
    if (mf != NULL) {
        q100r_dump(mf);
        DeleteMetaFile(mf);
    }
}

static void q100r_setver(void)
{
    if (!q100r_target_make()) {
        return;
    }
    q100r_begin(1, 9, 0x0100);
    q100r_body(0);
    q100r_finish(0);
    q100r_set_and_delete("v0100", 0);
    q100r_target_end();
}

static void q100r_setdisk(void)
{
    if (!q100r_target_make()) {
        return;
    }
    q100r_begin(2, 9, 0x0300);
    q100r_body(0);
    q100r_finish(0);
    q100r_set_and_delete("type2", 0);
    q100r_begin(3, 9, 0x0300);
    q100r_body(0);
    q100r_finish(0);
    q100r_set_and_delete("type3", 0);
    q100r_target_end();
}

static void q100r_sethdr(void)
{
    if (!q100r_target_make()) {
        return;
    }
    q100r_begin(1, 10, 0x0300);
    q100r_body(0);
    q100r_finish(0);
    q100r_set_and_delete("hdr10", 0);
    q100r_target_end();
}

static int CALLBACK q100r_enum_proc(HDC dc, HANDLETABLE *table, METARECORD *record, int objects,
                                    LPARAM data)
{
    (void) data;
    if (q100r_seen_count < Q100R_SEEN_MAX) {
        q100r_seen[q100r_seen_count] = record->rdFunction;
        q100r_seen_played[q100r_seen_count] =
            (DWORD) PlayMetaFileRecord(dc, table, record, (UINT) objects);
        q100r_seen_count++;
    }
    return 1;
}

/* An unknown record played, enumerated and played on its own. */
static void q100r_unknown_one(DWORD function, const char *call)
{
    HMETAFILE mf;
    DWORD answer;
    DWORD error;
    DWORD index;

    q100r_begin(1, 9, 0x0300);
    q100r_body(function);
    q100r_finish(0);
    mf = q100r_set(call, 0);
    if (mf == NULL) {
        return;
    }
    q100r_seen_count = 0;
    PatBlt(q100r_target, 0, 0, Q100R_TARGET, Q100R_TARGET, WHITENESS);
    q100r_arm();
    answer = (DWORD) EnumMetaFile(q100r_target, mf, (MFENUMPROC) q100r_enum_proc, 0);
    error = GetLastError();
    for (index = 0; index < q100r_seen_count; index++) {
        probe_start("cb");
        probe_str("f", q100r_case);
        probe_str("c", call);
        probe_u32("i", index);
        probe_hex("fn", q100r_seen[index]);
        probe_hex("p", q100r_seen_played[index]);
        probe_end();
    }
    probe_start("enum");
    probe_str("f", q100r_case);
    probe_str("c", call);
    probe_hex("r", answer);
    probe_hex("e", error);
    probe_u32("n", q100r_seen_count);
    probe_hex("px", (DWORD) GetPixel(q100r_target, 1, 1));
    probe_end();
    DeleteMetaFile(mf);
}

static void q100r_unknown(void)
{
    if (!q100r_target_make()) {
        return;
    }
    q100r_unknown_one(Q100R_UNKNOWN, "u0149");
    q100r_unknown_one(Q100R_LOW_EOF, "u0300");
    q100r_target_end();
}

/* Too few bytes for a header, an mtSize of the header alone, and an mtSize of 0. */
static void q100r_setsmall(void)
{
    DWORD answer;

    if (!q100r_target_make()) {
        return;
    }
    q100r_begin(1, 9, 0x0300);
    q100r_body(0);
    q100r_finish(0);
    q100r_arm();
    answer = (DWORD) SetMetaFileBitsEx(16, q100r_bytes);
    q100r_ret("n16", answer != 0, GetLastError());
    if (answer != 0) {
        DeleteMetaFile((HMETAFILE) answer);
    }
    q100r_begin(1, 9, 0x0300);
    q100r_body(0);
    q100r_finish(9);
    q100r_set_and_delete("w9", 0);
    q100r_begin(1, 9, 0x0300);
    q100r_body(0);
    q100r_finish(0);
    q100r_put_dword(6, 0);
    q100r_set_and_delete("w0", 0);
    q100r_target_end();
}

/*
 * An mtSize 64 bytes past the bytes given, which are followed by this
 * program's own zeros, then 64 KB past them, which a call trusting the
 * header over nSize reads beyond this program's buffer.
 */
static void q100r_setbig(void)
{
    if (!q100r_target_make()) {
        return;
    }
    q100r_begin(1, 9, 0x0300);
    q100r_body(0);
    q100r_finish(0);
    q100r_put_dword(6, q100r_size / 2 + 32);
    q100r_set_and_delete("w64", q100r_size);
    q100r_put_dword(6, 0x8000);
    q100r_set_and_delete("w64k", q100r_size);
    q100r_target_end();
}

/* The worst last: bytes past the ones given, read on the header's word. */
static const Q100RCase q100r_cases[] = {
    {"delclose", q100r_delclose}, {"delopen", q100r_delopen},   {"norect", q100r_norect},
    {"setver", q100r_setver},     {"setdisk", q100r_setdisk},   {"sethdr", q100r_sethdr},
    {"unknown", q100r_unknown},   {"setsmall", q100r_setsmall}, {"setbig", q100r_setbig},
};

#define Q100R_CASES (sizeof(q100r_cases) / sizeof(q100r_cases[0]))

/* ---- the children ----------------------------------------------------------------------- */

static void q100r_map_open(void)
{
    HANDLE map = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096,
                                    Q100R_MAP_NAME);

    q100r_slots = map != NULL ? (DWORD *) MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0) : NULL;
}

static DWORD WINAPI q100r_guard(LPVOID parameter)
{
    (void) parameter;
    Sleep(Q100R_LIFE_MS);
    ExitProcess(Q100R_GUARD_CODE);
    return 0;
}

/* A child runs the one case it is given, notes that it got to the end, and ends. */
static void q100r_child(void)
{
    DWORD which = probe_argument_hex(Q100R_KID_WORD);
    HANDLE guard;
    DWORD id;

    guard = CreateThread(NULL, 0, q100r_guard, NULL, 0, &id);
    if (guard != NULL) {
        CloseHandle(guard);
    }
    q100r_map_open();
    q100r_screen = GetDC(NULL);
    if (which < Q100R_CASES) {
        q100r_case = q100r_cases[which].name;
        q100r_cases[which].run();
    }
    if (q100r_slots != NULL) {
        q100r_slots[1] = Q100R_DONE;
    }
    ExitProcess(Q100R_KID_CODE);
}

static void q100r_parent(void)
{
    char arguments[40];
    PROCESS_INFORMATION process;
    DWORD which;
    DWORD length;
    DWORD index;

    q100r_map_open();
    probe_start("kmap");
    probe_set("v", q100r_slots);
    probe_end();
    for (which = 0; which < Q100R_CASES; which++) {
        DWORD code = 0;
        DWORD stopped = 0;

        if (GetTickCount() - q100r_started >= Q100R_LATE_MS) {
            probe_start("late");
            probe_str("skipped", q100r_cases[which].name);
            probe_end();
            break;
        }
        if (q100r_slots != NULL) {
            q100r_slots[1] = 0;
        }
        length = 0;
        for (index = 0; Q100R_WORD[index] != '\0'; index++) {
            arguments[length++] = Q100R_WORD[index];
        }
        arguments[length++] = ' ';
        for (index = 0; Q100R_KID_WORD[index] != '\0'; index++) {
            arguments[length++] = Q100R_KID_WORD[index];
        }
        arguments[length++] = ' ';
        probe_format_hex(arguments, length, which);
        if (!probe_spawn_self(arguments, &process)) {
            probe_start("spawn");
            probe_str("f", q100r_cases[which].name);
            probe_u32("ok", 0);
            probe_end();
            break;
        }
        if (WaitForSingleObject(process.hProcess, Q100R_WAIT_MS) != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, Q100R_STOPPED);
            WaitForSingleObject(process.hProcess, 3000);
            stopped = 1;
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        probe_start("ended");
        probe_str("f", q100r_cases[which].name);
        probe_hex("code", code);
        probe_u32("stopped", stopped);
        probe_u32("done", (DWORD) (q100r_slots != NULL && q100r_slots[1] == Q100R_DONE));
        probe_end();
    }
}

void w95t_entry(void)
{
    probe_no_fault_box();
    q100r_started = GetTickCount();
    probe_begin(Q100R_ID);
    if (probe_has_argument(Q100R_KID_WORD)) {
        q100r_child();
    }
    probe_in_init(Q100R_ID);
    probe_env("start");
    q100r_parent();
    probe_env("end");
    probe_finish();
}
