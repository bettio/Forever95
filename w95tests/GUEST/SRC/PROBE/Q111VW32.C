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
 * VWIN32's disk calls: how a Win32 program reaches a disk's sectors on
 * Windows 95, through DeviceIoControl on \\.\VWIN32. A console program with no
 * window, and thirteen entries, so that one that stops loses only itself:
 *
 *   Q111VW32 (no argument), reading only:
 *     - names: CreateFileA on VWIN32 in capitals and in small letters, on
 *       names that are no device, on a drive, a physical disk and NUL, as a
 *       driver's caller opens them ("v") and as Windows NT's disk tools do
 *       ("n"), and what kind of handle each is;
 *     - args: DeviceIoControl with codes VWIN32 lacks, on handles that are no
 *       device's, with register blocks too short and at an address reserved
 *       and never committed;
 *     - handle: the file calls on VWIN32's handle, and closing it twice;
 *     - c: for C:, 440Dh's device parameters (0860h, 4860h), drive map
 *       (086Fh), lock level (0870h) and lock flag (086Ch), an unlock with no
 *       lock held, INT 25h, 7305h on sectors that are there and that are not,
 *       and 7303h. No lock is taken on C:, which this output is written to;
 *     - int13: INT 13h's 08h and a read of the first sector of both the
 *       first two hard disks (80h, 81h);
 *   Q111LETR (/letters): every letter from C: on: its type, volume, drive map
 *     and boot sector;
 *   Q111VW2W (/fat32) and Q111VW16 (/fat16): on the scratch volume of that
 *     kind, its last sector written, read back and put back, through 7305h on
 *     FAT32 and INT 26h on FAT16: at level 0, at levels 1, 2 and 3 one after
 *     the other, and with each permission of level 1; locks asked for out of
 *     order and twice; the other kind's call on it; sectors past its end; the
 *     other category's lock; on the FAT32 disk, INT 13h's read of its first
 *     sector at level 0 and the same bytes written back;
 *   Q111FMT (/format): what a formatter does: level 0 twice, the second time
 *     with the formatting permission, the boot sector zeroed; what the volume
 *     answers then, locked and not; and the boot sector put back;
 *   Q111LOCK (/files): on the FAT32 scratch volume, locks asked for while
 *     this program, then a child, has a file open; then, at level 0 and at
 *     level 1 with each permission, what this program's calls and a child's
 *     answer. A child that waits is let go by the unlock, and said to have
 *     waited ("late");
 *   Q111END (/end): a lock whose VWIN32 handle is closed, and one whose
 *     program ends;
 *   Q111LV0 to Q111LV3 (/level0 to /level3) and Q111LV4 (/level4), level 0's
 *     formatting lock: what a child's calls, each in a thread of its own, and
 *     then this program's answer while the volume is locked so, and which of
 *     the child's wait, a lock of its own among them;
 *   Q111NOLK (/nolock): writes with no lock, which Windows 95 asks about in a
 *     box: press Y at each one;
 *   Q111STOP (/stop), in no list, since the box's No ends it with no verdict:
 *     one such write; press N. Started by hand, its output sent to a file.
 *
 * Only volumes labelled Q111B (FAT32) and Q111A (FAT16) are ever locked or
 * written (HOST/DISK111.SH makes both disks), and what is written is put back.
 * Each call's DeviceIoControl answer, last error, bytes returned, carry flag
 * and EAX are printed. A volume's serial number is printed as set or null.
 */

#include "PROBE.H"

#define Q111_ID "Q111VW32"
#define Q111_LETTERS_ID "Q111LETR"
#define Q111_FAT32_ID "Q111VW2W"
#define Q111_FAT16_ID "Q111VW16"
#define Q111_FILES_ID "Q111LOCK"
#define Q111_FORMAT_ID "Q111FMT"
#define Q111_END_ID "Q111END"
#define Q111_LEVEL0_ID "Q111LV0"
#define Q111_LEVEL1_ID "Q111LV1"
#define Q111_LEVEL2_ID "Q111LV2"
#define Q111_LEVEL3_ID "Q111LV3"
#define Q111_LEVEL4_ID "Q111LV4"
#define Q111_NOLOCK_ID "Q111NOLK"
#define Q111_STOP_ID "Q111STOP"
#define Q111_FAT32_LABEL "Q111B"
#define Q111_FAT16_LABEL "Q111A"
#define Q111_KEEP "?:\\Q111KEEP.TXT"
#define Q111_NEW "?:\\Q111NEW.TXT"
#define Q111_KID_FILE "?:\\Q111KID.TXT"
#define Q111_ALL "?:\\*.*"
/* A child's volume, its number in hexadecimal. */
#define Q111_DRIVE_ARG "/d"
#define Q111_HELD_EVENT "Q111HELD"
#define Q111_FREE_EVENT "Q111FREE"
#define Q111_READY_EVENT "Q111REDY"
#define Q111_LOCKED_EVENT "Q111LOKD"
#define Q111_NOTED_EVENT "Q111NOTD"
#define Q111_SECTOR 512
#define Q111_PAGE 4096
#define Q111_MANY 64
#define Q111_PARAMS 256
#define Q111_UNSET 0xE0E0E0E0UL
#define Q111_CARRY 0x0001UL
#define Q111_SIGNATURE 0xAA55UL
#define Q111_LOW 0xFFFFUL
#define Q111_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q111_RW (GENERIC_READ | GENERIC_WRITE)
/* The most lines a program keeps at once, and the calls a child makes at levels 2 and 3. */
#define Q111_KEPT 40
#define Q111_CALLS 12
/* How long a child may take before the lock it may wait for goes, and after. */
#define Q111_KID_MS 3000UL
#define Q111_KID_LAST_MS 8000UL
/*
 * How long Windows 95 takes at the most to put written files on the disk, how
 * long a call may take before it is said to wait, and a whole child.
 */
#define Q111_FLUSH_MS 4000UL
#define Q111_SETTLE_MS 1500UL
#define Q111_ALL_MS 15000UL
#define Q111_KID_ENDED 0x0111UL

/* VWIN32's control codes, which VC2's 1994 headers lack. */
#define Q111_DOS_IOCTL 1
#define Q111_INT25 2
#define Q111_INT26 3
#define Q111_INT13 4
#define Q111_DRIVEINFO 6
#define Q111_NO_CODE 99

/* 440Dh's categories in CH, any volume's and FAT32's, and its minor codes in CL. */
#define Q111_ANY 0x0800
#define Q111_FAT32 0x4800
#define Q111_GET_PARAMS 0x60
#define Q111_GET_MEDIA_ID 0x66
#define Q111_LOCK_LOGICAL 0x4A
#define Q111_UNLOCK_LOGICAL 0x6A
#define Q111_LOCK_FLAG 0x6C
#define Q111_DRIVE_MAP 0x6F
#define Q111_LOCK_LEVEL 0x70
#define Q111_NO_MINOR 0xFF
/* A lock's permission for formatting, taken by the second lock of level 0. */
#define Q111_FORMATTING 4
/* 7305h's SI: bit 0 a write, bits 13 and 14 what the sectors hold (3: file data). */
#define Q111_7305_WRITE 0x6001UL

/* DIOC_REGISTERS. */
typedef struct
{
    DWORD ebx;
    DWORD edx;
    DWORD ecx;
    DWORD eax;
    DWORD edi;
    DWORD esi;
    DWORD flags;
} Q111Registers;

/* DISKIO, INT 25h's, INT 26h's and 7305h's, packed. */
#pragma pack(1)
typedef struct
{
    DWORD start;
    WORD count;
    DWORD buffer;
} Q111DiskIo;
#pragma pack()

/* A call's answer, kept so that it can be printed after a child's lines. */
typedef struct
{
    BOOL ok;
    DWORD error;
    DWORD returned;
    Q111Registers registers;
} Q111Answer;

static HANDLE q111_vwin32 = INVALID_HANDLE_VALUE;
/* The volume the calls are on: its number (1 for A:) and 440Dh's category for it. */
static DWORD q111_drive;
static DWORD q111_category;
static BYTE q111_sector[Q111_SECTOR];
static BYTE q111_saved[Q111_SECTOR];
static BYTE q111_many[Q111_MANY * Q111_SECTOR];
static BYTE q111_params[Q111_PARAMS];
static char q111_root[4] = "?:\\";
static char q111_keep[] = Q111_KEEP;
static char q111_new[] = Q111_NEW;
static char q111_kid_file[] = Q111_KID_FILE;
static char q111_all[] = Q111_ALL;
/* How many locks q111_let_go gives back, and what each answered. */
static DWORD q111_held;
static Q111Answer q111_let_go_answers[4];

static DWORD q111_word(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8);
}

static DWORD q111_dword(const BYTE *at)
{
    return q111_word(at) | (q111_word(at + 2) << 16);
}

static void q111_copy(BYTE *to, const BYTE *from, DWORD size)
{
    DWORD i;

    for (i = 0; i < size; i++) {
        to[i] = from[i];
    }
}

static int q111_same_text(const char *first, const char *second)
{
    while (*first != '\0' && *first == *second) {
        first++;
        second++;
    }

    return *first == *second;
}

/* A stretch of a sector as text: its printable bytes, others as dots. */
static void q111_text(const char *key, const BYTE *at, DWORD length)
{
    char text[16];
    DWORD i;

    for (i = 0; i < length && i + 1 < sizeof(text); i++) {
        text[i] = (char) (at[i] >= 0x20 && at[i] < 0x7F && at[i] != '|' ? at[i] : '.');
    }
    text[i] = '\0';
    probe_str(key, text);
}

/* The calls on one volume from now on, its files' names too. */
static void q111_use(DWORD drive, DWORD category)
{
    char letter = (char) ('A' + drive - 1);

    q111_drive = drive;
    q111_category = category;
    q111_root[0] = letter;
    q111_keep[0] = letter;
    q111_new[0] = letter;
    q111_kid_file[0] = letter;
    q111_all[0] = letter;
}

/* ---- the calls ------------------------------------------------------------------------ */

static void q111_clear(Q111Answer *answer)
{
    probe_zero(answer, sizeof(*answer));
}

/* One DeviceIoControl call; the carry is set going in, as for INT 21h. */
static int q111_ask(Q111Answer *answer, DWORD code)
{
    answer->registers.flags = Q111_CARRY;
    answer->returned = Q111_UNSET;
    SetLastError(0);
    answer->ok = DeviceIoControl(q111_vwin32, code, &answer->registers, sizeof(Q111Registers),
                                 &answer->registers, sizeof(Q111Registers), &answer->returned,
                                 NULL);
    answer->error = GetLastError();

    return answer->ok && (answer->registers.flags & Q111_CARRY) == 0;
}

static void q111_put(const Q111Answer *answer)
{
    probe_u32("ok", answer->ok ? 1 : 0);
    probe_hex("err", answer->error);
    probe_hex("ret", answer->returned);
    probe_u32("cf", (answer->registers.flags & Q111_CARRY) != 0 ? 1 : 0);
    probe_hex("eax", answer->registers.eax);
}

static void q111_say(const char *tag, const Q111Answer *answer)
{
    probe_start(tag);
    q111_put(answer);
    probe_end();
}

/* 440Dh on the volume, with DX as given. */
static int q111_ioctl(Q111Answer *answer, DWORD category, DWORD minor, DWORD level, DWORD dx)
{
    q111_clear(answer);
    answer->registers.eax = 0x440D;
    answer->registers.ebx = q111_drive | (level << 8);
    answer->registers.ecx = category | minor;
    answer->registers.edx = dx;

    return q111_ask(answer, Q111_DOS_IOCTL);
}

/* The lock's level and permissions now (0870h). */
static void q111_level(void)
{
    Q111Answer answer;

    q111_ioctl(&answer, q111_category, Q111_LOCK_LEVEL, 0, 0);
    probe_start("level");
    probe_u32("ok", answer.ok ? 1 : 0);
    probe_u32("cf", (answer.registers.flags & Q111_CARRY) != 0 ? 1 : 0);
    probe_hex("ax", answer.registers.eax & Q111_LOW);
    probe_hex("cx", answer.registers.ecx & Q111_LOW);
    probe_end();
}

/* What has changed on the locked volume (086Ch). */
static void q111_flag(void)
{
    Q111Answer answer;

    q111_ioctl(&answer, q111_category, Q111_LOCK_FLAG, 0, 0);
    q111_say("lockflag", &answer);
}

static int q111_lock(DWORD level, DWORD permissions)
{
    Q111Answer answer;
    int locked = q111_ioctl(&answer, q111_category, Q111_LOCK_LOGICAL, level, permissions);

    probe_start("lock");
    probe_u32("lv", level);
    probe_u32("dx", permissions);
    q111_put(&answer);
    probe_end();
    q111_level();

    return locked;
}

static void q111_unlock(const char *tag)
{
    Q111Answer answer;

    q111_ioctl(&answer, q111_category, Q111_UNLOCK_LOGICAL, 0, 0);
    q111_say(tag, &answer);
    q111_level();
}

/* The locks a child may wait for given back, nothing printed: the child's lines come first. */
static void q111_let_go(void)
{
    DWORD i;

    for (i = 0; i < q111_held; i++) {
        q111_ioctl(&q111_let_go_answers[i], q111_category, Q111_UNLOCK_LOGICAL, 0, 0);
    }
}

/* INT 25h, INT 26h or 7305h on a volume's sectors, through @p buffer. */
static int q111_transfer(Q111Answer *answer, DWORD code, DWORD drive, DWORD first, DWORD count,
                         BYTE *buffer, int write)
{
    Q111DiskIo io;

    q111_clear(answer);
    io.start = first;
    io.count = (WORD) count;
    io.buffer = (DWORD) buffer;
    answer->registers.ebx = (DWORD) &io;
    answer->registers.ecx = 0xFFFF;
    if (code == Q111_DRIVEINFO) {
        /* 7305h counts drives from 1, INT 25h and 26h from 0. */
        answer->registers.eax = 0x7305;
        answer->registers.edx = drive;
        answer->registers.esi = write ? Q111_7305_WRITE : 0;
    } else {
        answer->registers.eax = drive - 1;
    }

    return q111_ask(answer, code);
}

static int q111_sectors(const char *tag, DWORD code, DWORD drive, DWORD first, DWORD count,
                        BYTE *buffer, int write)
{
    Q111Answer answer;
    int done = q111_transfer(&answer, code, drive, first, count, buffer, write);

    q111_say(tag, &answer);

    return done;
}

static DWORD q111_read_code(DWORD code)
{
    return code == Q111_INT26 ? Q111_INT25 : code;
}

static void q111_boot_sector(const char *tag, const BYTE *sector)
{
    probe_start(tag);
    q111_text("oem", sector + 3, 8);
    probe_u32("bps", q111_word(sector + 11));
    probe_u32("spc", sector[13]);
    probe_u32("hidden", q111_dword(sector + 28));
    probe_u32("few", q111_word(sector + 19));
    probe_u32("total", q111_dword(sector + 32));
    q111_text("fat16", sector + 54, 8);
    q111_text("fat32", sector + 82, 8);
    probe_hex("sig", q111_word(sector + 510));
    probe_end();
}

static DWORD q111_total(const BYTE *sector)
{
    DWORD total = q111_word(sector + 19);

    return total != 0 ? total : q111_dword(sector + 32);
}

/* 440Dh's 60h: the drive's parameters, the default ones or the medium's own (bit 0 set). */
static void q111_device_params(const char *tag, DWORD category, BYTE which)
{
    Q111Answer answer;
    int got;

    probe_zero(q111_params, sizeof(q111_params));
    q111_params[0] = which;
    got = q111_ioctl(&answer, category, Q111_GET_PARAMS, 0, (DWORD) q111_params);
    q111_say(tag, &answer);
    if (!got) {
        return;
    }
    probe_start("device");
    probe_u32("special", q111_params[0]);
    probe_u32("type", q111_params[1]);
    probe_hex("attr", q111_word(q111_params + 2));
    probe_u32("cyl", q111_word(q111_params + 4));
    probe_u32("medium", q111_params[6]);
    probe_end();
    probe_start("bpb");
    probe_u32("bps", q111_word(q111_params + 7));
    probe_u32("spc", q111_params[9]);
    probe_u32("rsv", q111_word(q111_params + 10));
    probe_u32("fats", q111_params[12]);
    probe_u32("root", q111_word(q111_params + 13));
    probe_u32("few", q111_word(q111_params + 15));
    probe_hex("media", q111_params[17]);
    probe_u32("spf", q111_word(q111_params + 18));
    probe_end();
    probe_start("shape");
    probe_u32("spt", q111_word(q111_params + 20));
    probe_u32("heads", q111_word(q111_params + 22));
    probe_u32("hidden", q111_dword(q111_params + 24));
    probe_u32("total", q111_dword(q111_params + 28));
    probe_end();
    if (category == Q111_FAT32) {
        probe_start("bpb32");
        probe_u32("spf", q111_dword(q111_params + 32));
        probe_hex("flags", q111_word(q111_params + 36));
        probe_u32("ver", q111_word(q111_params + 38));
        probe_u32("root", q111_dword(q111_params + 40));
        probe_u32("info", q111_word(q111_params + 44));
        probe_u32("backup", q111_word(q111_params + 46));
        probe_end();
    }
}

/* 086Fh: which BIOS disk the letter is on, and where its partition starts. */
static void q111_drive_map(DWORD category)
{
    Q111Answer answer;
    int got;

    probe_zero(q111_params, sizeof(q111_params));
    q111_params[0] = 16;
    got = q111_ioctl(&answer, category, Q111_DRIVE_MAP, 0, (DWORD) q111_params);
    q111_say(category == Q111_FAT32 ? "map48" : "map08", &answer);
    if (got) {
        probe_start("mapped");
        probe_u32("used", q111_params[1]);
        probe_hex("flags", q111_params[2]);
        probe_hex("unit", q111_params[3]);
        probe_hex("letters", q111_dword(q111_params + 4));
        probe_u32("start", q111_dword(q111_params + 8));
        probe_u32("start_high", q111_dword(q111_params + 12));
        probe_end();
    }
}

static HANDLE q111_open_device(const char *name, int as_nt)
{
    SetLastError(0);

    return as_nt ? CreateFileA(name, Q111_RW, Q111_SHARE_ALL, NULL, OPEN_EXISTING, 0, NULL)
                 : CreateFileA(name, 0, 0, NULL, 0, FILE_FLAG_DELETE_ON_CLOSE, NULL);
}

static int q111_open(void)
{
    q111_vwin32 = q111_open_device("\\\\.\\VWIN32", 0);
    probe_start("open");
    probe_u32("valid", q111_vwin32 != INVALID_HANDLE_VALUE ? 1 : 0);
    probe_hex("err", GetLastError());
    probe_end();

    return q111_vwin32 != INVALID_HANDLE_VALUE;
}

/* The volume with a label, its number from 1 for A:; 0 for none. A: and B: are not looked at. */
static DWORD q111_find(const char *wanted)
{
    DWORD drives = GetLogicalDrives();
    DWORD letter;

    for (letter = 2; letter < 26; letter++) {
        char label[32];

        if ((drives & (1UL << letter)) == 0) {
            continue;
        }
        q111_root[0] = (char) ('A' + letter);
        label[0] = '\0';
        if (GetDriveTypeA(q111_root) == DRIVE_FIXED &&
            GetVolumeInformationA(q111_root, label, sizeof(label), NULL, NULL, NULL, NULL, 0) &&
            q111_same_text(label, wanted)) {
            return letter + 1;
        }
    }

    return 0;
}

/* The scratch volume with a label, used from now on; FALSE, said once, where it is not there. */
static int q111_scratch(const char *label, DWORD category)
{
    DWORD drive = q111_find(label);

    probe_start("scratch");
    probe_str("label", label);
    probe_u32("there", drive != 0 ? 1 : 0);
    if (drive != 0) {
        q111_use(drive, category);
        probe_str("root", q111_root);
    }
    probe_end();

    return drive != 0;
}

/*
 * This program again with a child's argument and the volume's number, which
 * the child is told because asking for the volume may be what waits.
 */
static BOOL q111_spawn(const char *argument, PROCESS_INFORMATION *kid)
{
    static const char digits[] = "0123456789ABCDEF";
    char arguments[32];
    DWORD length = 0;
    const char *at;

    for (at = argument; *at != '\0'; at++) {
        arguments[length++] = *at;
    }
    for (at = " " Q111_DRIVE_ARG " "; *at != '\0'; at++) {
        arguments[length++] = *at;
    }
    arguments[length++] = digits[(q111_drive >> 4) & 0xF];
    arguments[length++] = digits[q111_drive & 0xF];
    arguments[length] = '\0';

    return probe_spawn_self(arguments, kid);
}

/*
 * A child for what may stop a program or wait. One still running after a
 * while has the locks let go, and is said to have been late.
 */
static void q111_run_kid(const char *argument, DWORD held)
{
    PROCESS_INFORMATION kid;
    DWORD code = Q111_UNSET;
    DWORD i;
    int late;

    q111_held = held;
    if (!q111_spawn(argument, &kid)) {
        probe_start("kid");
        probe_u32("started", 0);
        probe_hex("err", GetLastError());
        probe_end();
        return;
    }
    late = WaitForSingleObject(kid.hProcess, Q111_KID_MS) == WAIT_TIMEOUT;
    if (late) {
        q111_let_go();
        if (WaitForSingleObject(kid.hProcess, Q111_KID_LAST_MS) == WAIT_TIMEOUT) {
            TerminateProcess(kid.hProcess, Q111_KID_ENDED);
            WaitForSingleObject(kid.hProcess, Q111_KID_MS);
        }
    }
    GetExitCodeProcess(kid.hProcess, &code);
    CloseHandle(kid.hThread);
    CloseHandle(kid.hProcess);
    probe_start("kid");
    probe_u32("late", late ? 1 : 0);
    probe_hex("code", code);
    probe_end();
    if (held != 0 && !late) {
        /* What the child changed, asked twice to see whether asking forgets it. */
        q111_flag();
        q111_flag();
    }
    for (i = 0; i < held; i++) {
        if (late) {
            q111_say("let_go", &q111_let_go_answers[i]);
        } else {
            q111_unlock("unlock");
        }
    }
}

/* ---- names, args and handle ------------------------------------------------------------ */

static void q111_names(void)
{
    static const char *const names[] = {
        "\\\\.\\VWIN32", "\\\\.\\vwin32", "\\\\.\\VWIN33",         "\\\\.\\VWIN32.VXD", "\\\\.\\C:",
        "\\\\.\\c:",     "\\\\.\\Z:",     "\\\\.\\PHYSICALDRIVE0", "\\\\.\\NUL",        "\\\\.\\",
    };
    DWORD i;
    int as_nt;

    probe_phase("names");
    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        for (as_nt = 0; as_nt < 2; as_nt++) {
            HANDLE device = q111_open_device(names[i], as_nt);
            DWORD error = GetLastError();

            probe_start("name");
            probe_str("n", names[i]);
            probe_str("as", as_nt ? "n" : "v");
            probe_u32("valid", device != INVALID_HANDLE_VALUE ? 1 : 0);
            probe_hex("err", error);
            if (device != INVALID_HANDLE_VALUE) {
                probe_hex("type", GetFileType(device));
                CloseHandle(device);
            }
            probe_end();
        }
    }
}

/* DeviceIoControl on @p device as given: 7303h's register block, of these sizes. */
static void q111_argument(const char *tag, HANDLE device, DWORD code, void *in, DWORD in_size,
                          void *out, DWORD out_size, DWORD *returned)
{
    Q111Registers *registers = (Q111Registers *) q111_params;
    DWORD error;
    BOOL ok;

    probe_zero(q111_params, sizeof(q111_params));
    registers->eax = 0x7303;
    registers->edi = (DWORD) q111_sector;
    registers->ecx = 44;
    registers->edx = (DWORD) "C:\\";
    registers->flags = Q111_CARRY;
    q111_sector[0] = 44;
    q111_sector[1] = 0;
    SetLastError(0);
    ok = DeviceIoControl(device, code, in, in_size, out, out_size, returned, NULL);
    error = GetLastError();
    probe_start(tag);
    probe_u32("ok", ok ? 1 : 0);
    probe_hex("err", error);
    probe_hex("flags", registers->flags);
    probe_hex("eax", registers->eax);
    probe_end();
}

static void q111_arguments(void)
{
    char path[MAX_PATH];
    DWORD returned = Q111_UNSET;
    HANDLE file;
    BYTE *block = q111_params;
    DWORD size = sizeof(Q111Registers);
    void *bad;

    probe_phase("args");
    q111_argument("good", q111_vwin32, Q111_DRIVEINFO, block, size, block, size, &returned);
    q111_argument("code0", q111_vwin32, 0, block, size, block, size, &returned);
    q111_argument("code99", q111_vwin32, Q111_NO_CODE, block, size, block, size, &returned);
    q111_argument("no_handle", INVALID_HANDLE_VALUE, Q111_DRIVEINFO, block, size, block, size,
                  &returned);
    q111_argument("null_handle", NULL, Q111_DRIVEINFO, block, size, block, size, &returned);
    if (GetModuleFileNameA(NULL, path, sizeof(path)) != 0) {
        file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            q111_argument("file", file, Q111_DRIVEINFO, block, size, block, size, &returned);
            CloseHandle(file);
        }
    }
    q111_argument("process", GetCurrentProcess(), Q111_DRIVEINFO, block, size, block, size,
                  &returned);
    q111_argument("short_in", q111_vwin32, Q111_DRIVEINFO, block, 4, block, size, &returned);
    q111_argument("short_out", q111_vwin32, Q111_DRIVEINFO, block, size, block, 4, &returned);
    /*
     * Never an address in page 0, which Windows 95 lets a program write:
     * VWIN32's answer there goes over the interrupt vectors, and Windows
     * stops some calls later.
     */
    bad = VirtualAlloc(NULL, Q111_PAGE, MEM_RESERVE, PAGE_NOACCESS);
    if (bad != NULL) {
        q111_argument("bad_in", q111_vwin32, Q111_DRIVEINFO, bad, size, block, size, &returned);
        q111_argument("bad_out", q111_vwin32, Q111_DRIVEINFO, block, size, bad, size, &returned);
        q111_argument("bad_ret", q111_vwin32, Q111_DRIVEINFO, block, size, block, size,
                      (DWORD *) bad);
        VirtualFree(bad, 0, MEM_RELEASE);
    }
}

static void q111_handle_line(const char *call, DWORD answer)
{
    DWORD error = GetLastError();

    probe_start("h");
    probe_str("c", call);
    probe_hex("r", answer);
    probe_hex("err", error);
    probe_end();
    SetLastError(0);
}

static void q111_handle(void)
{
    HANDLE copy = INVALID_HANDLE_VALUE;
    DWORD moved = 0;

    probe_phase("handle");
    SetLastError(0);
    q111_handle_line("type", GetFileType(q111_vwin32));
    q111_handle_line("size", GetFileSize(q111_vwin32, NULL));
    q111_handle_line("seek", SetFilePointer(q111_vwin32, 0, NULL, FILE_CURRENT));
    q111_handle_line("read", ReadFile(q111_vwin32, q111_sector, 4, &moved, NULL));
    q111_handle_line("write", WriteFile(q111_vwin32, q111_sector, 4, &moved, NULL));
    q111_handle_line("flush", FlushFileBuffers(q111_vwin32));
    q111_handle_line("wait", WaitForSingleObject(q111_vwin32, 0));
    q111_handle_line("copy", DuplicateHandle(GetCurrentProcess(), q111_vwin32, GetCurrentProcess(),
                                             &copy, 0, FALSE, DUPLICATE_SAME_ACCESS));
    if (copy != INVALID_HANDLE_VALUE && copy != NULL) {
        q111_argument("by_copy", copy, Q111_DRIVEINFO, q111_params, sizeof(Q111Registers),
                      q111_params, sizeof(Q111Registers), &moved);
        SetLastError(0);
        q111_handle_line("close_copy", CloseHandle(copy));
    }
    q111_handle_line("close", CloseHandle(q111_vwin32));
    q111_handle_line("close_again", CloseHandle(q111_vwin32));
    q111_argument("closed", q111_vwin32, Q111_DRIVEINFO, q111_params, sizeof(Q111Registers),
                  q111_params, sizeof(Q111Registers), &moved);
    q111_open();
}

/* ---- C: ------------------------------------------------------------------------------- */

static void q111_drive_c(void)
{
    static BYTE free_space[44];
    Q111Answer answer;
    DWORD total;

    probe_phase("c");
    q111_use(3, Q111_FAT32);
    q111_device_params("params08", Q111_ANY, 1);
    q111_device_params("params48", Q111_FAT32, 1);
    q111_device_params("params48_default", Q111_FAT32, 0);
    q111_drive_map(Q111_ANY);
    q111_drive_map(Q111_FAT32);
    q111_level();
    q111_flag();
    q111_ioctl(&answer, Q111_ANY, Q111_UNLOCK_LOGICAL, 0, 0);
    q111_say("unlock_none08", &answer);
    q111_ioctl(&answer, Q111_FAT32, Q111_UNLOCK_LOGICAL, 0, 0);
    q111_say("unlock_none48", &answer);
    q111_ioctl(&answer, Q111_ANY, Q111_NO_MINOR, 0, 0);
    q111_say("no_minor", &answer);
    q111_ioctl(&answer, 0x0900, Q111_GET_PARAMS, 0, (DWORD) q111_params);
    q111_say("no_category", &answer);
    /* INT 21h's 30h, no device call: whether code 1 serves the rest of INT 21h. */
    q111_clear(&answer);
    answer.registers.eax = 0x3000;
    q111_ask(&answer, Q111_DOS_IOCTL);
    q111_say("dos_version", &answer);

    probe_phase("c_read");
    probe_zero(q111_sector, sizeof(q111_sector));
    q111_sectors("int25", Q111_INT25, 3, 0, 1, q111_sector, 0);
    if (!q111_sectors("x7305", Q111_DRIVEINFO, 3, 0, 1, q111_sector, 0)) {
        return;
    }
    q111_boot_sector("boot", q111_sector);
    total = q111_total(q111_sector);
    probe_zero(q111_many, sizeof(q111_many));
    q111_sectors("many", Q111_DRIVEINFO, 3, 0, Q111_MANY, q111_many, 0);
    probe_start("many_first");
    probe_hex("sig", q111_word(q111_many + 510));
    probe_hex("info", q111_dword(q111_many + Q111_SECTOR));
    probe_end();
    q111_sectors("last", Q111_DRIVEINFO, 3, total - 1, 1, q111_many, 0);
    q111_sectors("past", Q111_DRIVEINFO, 3, total, 1, q111_many, 0);
    q111_sectors("across", Q111_DRIVEINFO, 3, total - 1, 2, q111_many, 0);
    q111_sectors("none", Q111_DRIVEINFO, 3, 0, 0, q111_many, 0);
    q111_sectors("default", Q111_DRIVEINFO, 0, 0, 1, q111_many, 0);
    q111_sectors("no_drive", Q111_DRIVEINFO, 26, 0, 1, q111_many, 0);
    q111_sectors("no_drive25", Q111_INT25, 26, 0, 1, q111_many, 0);
    q111_use(26, Q111_ANY);
    q111_device_params("no_drive_params", Q111_ANY, 1);

    probe_phase("c_space");
    q111_clear(&answer);
    probe_zero(free_space, sizeof(free_space));
    free_space[0] = sizeof(free_space);
    answer.registers.eax = 0x7303;
    answer.registers.edi = (DWORD) free_space;
    answer.registers.ecx = sizeof(free_space);
    answer.registers.edx = (DWORD) "C:\\";
    if (q111_ask(&answer, Q111_DRIVEINFO)) {
        probe_start("space");
        probe_u32("size", q111_word(free_space));
        probe_u32("ver", q111_word(free_space + 2));
        probe_u32("spc", q111_dword(free_space + 4));
        probe_u32("bps", q111_dword(free_space + 8));
        probe_u32("clusters", q111_dword(free_space + 16));
        probe_end();
    }
    q111_say("x7303", &answer);
}

/* ---- INT 13h ------------------------------------------------------------------------- */

static int q111_int13(const char *tag, DWORD unit, DWORD function)
{
    Q111Answer answer;
    int done;

    q111_clear(&answer);
    answer.registers.eax = function;
    answer.registers.ecx = 0x0001;
    answer.registers.edx = unit;
    answer.registers.ebx = (DWORD) q111_sector;
    done = q111_ask(&answer, Q111_INT13);
    probe_start(tag);
    probe_hex("unit", unit);
    q111_put(&answer);
    probe_end();
    if (done) {
        probe_start("regs");
        probe_hex("ebx", answer.registers.ebx);
        probe_hex("ecx", answer.registers.ecx);
        probe_hex("edx", answer.registers.edx);
        probe_end();
    }

    return done;
}

static void q111_bios(void)
{
    DWORD unit;

    probe_phase("int13");
    for (unit = 0x80; unit <= 0x81; unit++) {
        q111_int13("geometry", unit, 0x0800);
        probe_zero(q111_sector, sizeof(q111_sector));
        q111_int13("read", unit, 0x0201);
        probe_start("read_sector");
        probe_hex("sig", q111_word(q111_sector + 510));
        probe_end();
    }
}

/* ---- the letters ---------------------------------------------------------------------- */

static void q111_volume_line(void)
{
    char label[32];
    char system[16];
    DWORD serial = 0;
    DWORD longest = 0;
    DWORD flags = 0;
    DWORD error;
    BOOL known;

    label[0] = '\0';
    system[0] = '\0';
    SetLastError(0);
    known = GetVolumeInformationA(q111_root, label, sizeof(label), &serial, &longest, &flags,
                                  system, sizeof(system));
    error = GetLastError();
    probe_start("volume");
    probe_str("root", q111_root);
    probe_u32("type", GetDriveTypeA(q111_root));
    probe_u32("ok", known ? 1 : 0);
    probe_hex("err", error);
    probe_str("label", label);
    probe_str("fs", system);
    probe_set("serial", (const void *) serial);
    probe_end();
}

static void q111_letters(void)
{
    DWORD drives = GetLogicalDrives();
    DWORD letter;

    probe_phase("letters");
    probe_start("drives");
    probe_hex("mask", drives);
    probe_end();
    for (letter = 2; letter < 26; letter++) {
        if ((drives & (1UL << letter)) == 0) {
            continue;
        }
        probe_phase("letter");
        q111_use(letter + 1, Q111_ANY);
        q111_volume_line();
        if (GetDriveTypeA(q111_root) != DRIVE_FIXED) {
            continue;
        }
        q111_drive_map(Q111_ANY);
        if (q111_sectors("x7305", Q111_DRIVEINFO, letter + 1, 0, 1, q111_sector, 0)) {
            q111_boot_sector("boot", q111_sector);
        }
        q111_sectors("int25", Q111_INT25, letter + 1, 0, 1, q111_sector, 0);
    }
}

/* ---- writes on a scratch volume -------------------------------------------------------- */

/*
 * The sector with its first byte turned over written, read back and, where
 * the write stuck, whatever it answered, put back. Read through 7305h, which
 * reads both kinds of volume.
 */
static void q111_write_case(const char *tag, DWORD code, DWORD sector)
{
    int turned;

    q111_copy(q111_sector, q111_saved, Q111_SECTOR);
    q111_sector[0] ^= 0xFF;
    q111_sectors(tag, code, q111_drive, sector, 1, q111_sector, 1);
    probe_zero(q111_sector, sizeof(q111_sector));
    q111_sectors("read_back", Q111_DRIVEINFO, q111_drive, sector, 1, q111_sector, 0);
    turned = q111_sector[0] == (BYTE) (q111_saved[0] ^ 0xFF);
    probe_start("stuck");
    probe_u32("turned", turned ? 1 : 0);
    probe_end();
    if (turned) {
        q111_copy(q111_sector, q111_saved, Q111_SECTOR);
        q111_sectors("put_back", code, q111_drive, sector, 1, q111_sector, 1);
    }
}

/* The volume's last sector read and kept; 0 where it cannot be. */
static DWORD q111_last_sector(DWORD code)
{
    DWORD sector;

    if (!q111_sectors("boot_read", Q111_DRIVEINFO, q111_drive, 0, 1, q111_sector, 0)) {
        return 0;
    }
    q111_boot_sector("boot", q111_sector);
    sector = q111_total(q111_sector) - 1;
    if (!q111_sectors("last_read", q111_read_code(code), q111_drive, sector, 1, q111_saved, 0)) {
        return 0;
    }

    return sector;
}

static void q111_write_levels(DWORD code, DWORD sector)
{
    DWORD level;
    DWORD permissions;

    probe_phase("level0");
    q111_flag();
    q111_lock(0, 0);
    q111_write_case("write", code, sector);
    q111_flag();
    q111_unlock("unlock");

    probe_phase("levels");
    for (level = 1; level <= 3; level++) {
        q111_lock(level, 0);
        q111_write_case("write", code, sector);
        q111_flag();
    }
    for (level = 3; level >= 1; level--) {
        q111_unlock("unlock");
    }
    q111_unlock("unlock_extra");

    probe_phase("jump");
    q111_lock(2, 0);
    q111_unlock("unlock");
    q111_lock(3, 0);
    q111_unlock("unlock");

    probe_phase("same");
    q111_lock(1, 0);
    q111_lock(1, 0);
    q111_unlock("unlock");
    q111_unlock("unlock");

    probe_phase("mixed");
    q111_lock(0, 0);
    q111_lock(1, 0);
    q111_unlock("unlock");
    q111_unlock("unlock");
    q111_lock(1, 0);
    q111_lock(0, 0);
    q111_unlock("unlock");
    q111_unlock("unlock");

    probe_phase("permissions");
    for (permissions = 1; permissions <= 4; permissions++) {
        q111_lock(1, permissions);
        q111_write_case("write", code, sector);
        q111_unlock("unlock");
    }
    q111_lock(0, Q111_FORMATTING);
    q111_unlock("unlock");
    q111_lock(4, 0);
    q111_unlock("unlock");
}

static void q111_writes(DWORD code)
{
    DWORD other = code == Q111_DRIVEINFO ? Q111_INT26 : Q111_DRIVEINFO;
    DWORD category = q111_category;
    DWORD sector;
    Q111Answer answer;

    probe_phase("shape");
    q111_device_params("params08", Q111_ANY, 1);
    q111_device_params("params48", Q111_FAT32, 1);
    q111_drive_map(category);
    sector = q111_last_sector(code);
    if (sector == 0) {
        return;
    }

    q111_write_levels(code, sector);

    probe_phase("other");
    q111_lock(0, 0);
    q111_write_case("write", other, sector);
    q111_sectors("past", code, q111_drive, sector + 1, 1, q111_saved, 1);
    q111_sectors("none", code, q111_drive, 0, 0, q111_saved, 1);
    q111_unlock("unlock");
    /* The other category's lock, as FAT32's volumes and FAT16's each have their own. */
    q111_ioctl(&answer, category == Q111_FAT32 ? Q111_ANY : Q111_FAT32, Q111_LOCK_LOGICAL, 0, 0);
    q111_say("lock_other", &answer);
    q111_level();
    q111_ioctl(&answer, category == Q111_FAT32 ? Q111_ANY : Q111_FAT32, Q111_UNLOCK_LOGICAL, 0, 0);
    q111_say("unlock_other", &answer);
    q111_level();

    if (code == Q111_DRIVEINFO) {
        probe_phase("bios");
        q111_lock(0, 0);
        probe_zero(q111_sector, sizeof(q111_sector));
        if (q111_int13("read", 0x81, 0x0201) && q111_word(q111_sector + 510) == Q111_SIGNATURE) {
            q111_int13("write", 0x81, 0x0301);
        }
        q111_unlock("unlock");
    }
}

/*
 * Writes with no lock, which Windows 95 asks about in a box of its own (Yes to
 * go on without writing, No to end the program): twice on one volume, then on
 * the other through INT 26h, to see how often it asks.
 */
static void q111_no_lock(void)
{
    DWORD sector = q111_last_sector(Q111_DRIVEINFO);

    probe_phase("no_lock");
    if (sector != 0) {
        q111_write_case("write", Q111_DRIVEINFO, sector);
        q111_write_case("again", Q111_DRIVEINFO, sector);
    }
    if (q111_scratch(Q111_FAT16_LABEL, Q111_ANY)) {
        sector = q111_last_sector(Q111_INT26);
        if (sector != 0) {
            q111_write_case("write16", Q111_INT26, sector);
        }
    }
}

/* The same write, once, for the box's No. */
static void q111_stop(void)
{
    DWORD sector = q111_last_sector(Q111_DRIVEINFO);

    if (sector != 0) {
        q111_write_case("write", Q111_DRIVEINFO, sector);
    }
}

/* ---- files under a lock ----------------------------------------------------------------- */

/* A file call's line, printed or kept. */
typedef struct
{
    const char *who;
    const char *call;
    int ok;
    DWORD error;
} Q111Line;

/*
 * Lines kept while they may not be printed: the output is a file too, and
 * Windows 95 may write no file at all while a volume it holds writes for is
 * locked at level 2 or 3.
 */
static Q111Line q111_kept[Q111_KEPT];
static DWORD q111_kept_count;
static int q111_keeping;
/* Whether the file calls map a file too: never before a level 0 lock, which open files refuse. */
static int q111_maps;

static void q111_put_line(const Q111Line *line)
{
    probe_start("f");
    probe_str("who", line->who);
    probe_str("c", line->call);
    probe_u32("ok", line->ok ? 1 : 0);
    probe_hex("err", line->error);
    probe_end();
}

static void q111_file_line(const char *who, const char *call, int ok)
{
    Q111Line now;
    Q111Line *line = &now;

    if (q111_keeping && q111_kept_count < Q111_KEPT) {
        line = &q111_kept[q111_kept_count];
        q111_kept_count++;
    }
    line->error = GetLastError();
    line->who = who;
    line->call = call;
    line->ok = ok;
    if (line == &now) {
        q111_put_line(line);
    }
    SetLastError(0);
}

/* From here on lines are printed again, the kept ones first. */
static void q111_put_kept(void)
{
    DWORD i;

    q111_keeping = 0;
    for (i = 0; i < q111_kept_count; i++) {
        q111_put_line(&q111_kept[i]);
    }
    q111_kept_count = 0;
}

/* A view of the open file made and given back, its bytes not touched. */
static int q111_map(HANDLE file, DWORD protection, DWORD access)
{
    HANDLE mapping = CreateFileMappingA(file, NULL, protection, 0, 0, NULL);
    void *view = mapping != NULL ? MapViewOfFile(mapping, access, 0, 0, 0) : NULL;
    DWORD error = GetLastError();

    if (view != NULL) {
        UnmapViewOfFile(view);
    }
    if (mapping != NULL) {
        CloseHandle(mapping);
    }
    SetLastError(error);

    return view != NULL;
}

static int q111_search(void)
{
    WIN32_FIND_DATAA found;
    HANDLE search = FindFirstFileA(q111_all, &found);

    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    FindClose(search);

    return 1;
}

static int q111_free_space(void)
{
    DWORD clusters;
    DWORD unused;

    return GetDiskFreeSpaceA(q111_root, &unused, &unused, &unused, &clusters);
}

static int q111_volume_known(void)
{
    return GetVolumeInformationA(q111_root, NULL, 0, NULL, NULL, NULL, NULL, 0);
}

static void q111_file_calls(const char *who)
{
    HANDLE file;
    DWORD moved;
    char bytes[4];

    SetLastError(0);
    q111_file_line(who, "fixed", GetDriveTypeA(q111_root) == DRIVE_FIXED);
    q111_file_line(who, "root", GetFileAttributesA(q111_root) != 0xFFFFFFFFUL);
    q111_file_line(who, "attr", GetFileAttributesA(q111_keep) != 0xFFFFFFFFUL);
    q111_file_line(who, "find", q111_search());
    file = CreateFileA(q111_keep, GENERIC_READ, Q111_SHARE_ALL, NULL, OPEN_EXISTING, 0, NULL);
    q111_file_line(who, "open", file != INVALID_HANDLE_VALUE);
    if (file != INVALID_HANDLE_VALUE) {
        q111_file_line(who, "read", ReadFile(file, bytes, 4, &moved, NULL) && moved == 4);
        if (q111_maps) {
            q111_file_line(who, "map", q111_map(file, PAGE_READONLY, FILE_MAP_READ));
        }
        CloseHandle(file);
        SetLastError(0);
    }
    file = CreateFileA(q111_keep, Q111_RW, Q111_SHARE_ALL, NULL, OPEN_EXISTING, 0, NULL);
    q111_file_line(who, "openw", file != INVALID_HANDLE_VALUE);
    if (file != INVALID_HANDLE_VALUE) {
        if (q111_maps) {
            q111_file_line(who, "mapw", q111_map(file, PAGE_READWRITE, FILE_MAP_WRITE));
        }
        q111_file_line(who, "write", WriteFile(file, "ABCD", 4, &moved, NULL) && moved == 4);
        q111_file_line(who, "closew", CloseHandle(file));
    }
    file = CreateFileA(q111_new, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    q111_file_line(who, "make", file != INVALID_HANDLE_VALUE);
    if (file != INVALID_HANDLE_VALUE) {
        q111_file_line(who, "fill", WriteFile(file, "ABCD", 4, &moved, NULL) && moved == 4);
        CloseHandle(file);
        SetLastError(0);
        q111_file_line(who, "del", DeleteFileA(q111_new));
    }
    q111_file_line(who, "vol", q111_volume_known());
    q111_file_line(who, "free", q111_free_space());
}

/* What a child's VWIN32 answers of a volume this program has locked, but for a lock of its own. */
static void q111_kid_calls(void)
{
    Q111Answer answer;

    q111_sectors("kid_read", Q111_DRIVEINFO, q111_drive, 0, 1, q111_sector, 0);
    q111_level();
    q111_flag();
    q111_ioctl(&answer, q111_category, Q111_UNLOCK_LOGICAL, 0, 0);
    q111_say("kid_unlock", &answer);
    q111_level();
}

/* The file the calls are on, made anew. */
static void q111_make_keep(void)
{
    HANDLE file = CreateFileA(q111_keep, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD moved = 0;

    probe_check(file != INVALID_HANDLE_VALUE &&
                    WriteFile(file, "0123456789ABCDEF", 16, &moved, NULL) && moved == 16,
                "keep made");
    CloseHandle(file);
}

static HANDLE q111_hold(void)
{
    return CreateFileA(q111_keep, Q111_RW, Q111_SHARE_ALL, NULL, OPEN_EXISTING, 0, NULL);
}

/* Each kind of lock asked for while a file of the volume is open. */
static void q111_locks_over_a_file(void)
{
    if (q111_lock(0, 0)) {
        q111_unlock("unlock");
    }
    if (q111_lock(1, 0)) {
        if (q111_lock(2, 0)) {
            if (q111_lock(3, 0)) {
                q111_unlock("unlock");
            }
            q111_unlock("unlock");
        }
        q111_unlock("unlock");
    }
}

/* A child that holds a file open until it is told to let it go. */
static void q111_kid_hold(void)
{
    HANDLE held = CreateEventA(NULL, TRUE, FALSE, Q111_HELD_EVENT);
    HANDLE let_go = CreateEventA(NULL, TRUE, FALSE, Q111_FREE_EVENT);
    HANDLE file = q111_hold();

    SetEvent(held);
    WaitForSingleObject(let_go, 20000);
    CloseHandle(file);
    ExitProcess(file != INVALID_HANDLE_VALUE ? 0 : 1);
}

static void q111_files(void)
{
    /* Level 0 first, before anything is mapped. */
    static const DWORD levels[][2] = {{0, 0}, {1, 0}, {1, 1}, {1, 2}, {1, 3}};
    PROCESS_INFORMATION kid;
    HANDLE held = CreateEventA(NULL, TRUE, FALSE, Q111_HELD_EVENT);
    HANDLE let_go = CreateEventA(NULL, TRUE, FALSE, Q111_FREE_EVENT);
    HANDLE file;
    DWORD i;

    q111_make_keep();

    probe_phase("free");
    q111_file_calls("self");
    q111_run_kid("/kfiles", 0);

    probe_phase("held_self");
    Sleep(Q111_FLUSH_MS);
    file = q111_hold();
    q111_locks_over_a_file();
    CloseHandle(file);

    probe_phase("held_kid");
    if (q111_spawn("/khold", &kid)) {
        WaitForSingleObject(held, Q111_KID_MS);
        q111_locks_over_a_file();
        SetEvent(let_go);
        WaitForSingleObject(kid.hProcess, Q111_KID_LAST_MS);
        CloseHandle(kid.hThread);
        CloseHandle(kid.hProcess);
    }

    for (i = 0; i < sizeof(levels) / sizeof(levels[0]); i++) {
        int taken;

        probe_phase("at_level");
        taken = q111_lock(levels[i][0], levels[i][1]);
        q111_maps = i != 0;
        q111_file_calls("self");
        q111_run_kid(i != 0 ? "/kmaps" : "/kfiles", taken ? 1 : 0);
    }

    probe_phase("free_again");
    q111_file_calls("self");
    q111_file_line("self", "clean", DeleteFileA(q111_keep));
}

/* ---- each level again, for the calls that may wait -------------------------------------- */

typedef struct
{
    const char *name;
    int (*make)(void);
} Q111Call;

/* A call that a thread of the child makes while the volume is locked, and what became of it. */
typedef struct
{
    const Q111Call *call;
    HANDLE thread;
    int waits;
    int ok;
    DWORD error;
} Q111Made;

/* The child's files, opened before the volume is locked. */
static HANDLE q111_reader;
static HANDLE q111_writer;

static int q111_opened(const char *name, DWORD access, DWORD disposition)
{
    HANDLE file = CreateFileA(name, access, Q111_SHARE_ALL, NULL, disposition, 0, NULL);

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    CloseHandle(file);

    return 1;
}

static int q111_call_root(void)
{
    return GetFileAttributesA(q111_root) != 0xFFFFFFFFUL;
}

static int q111_call_attr(void)
{
    return GetFileAttributesA(q111_keep) != 0xFFFFFFFFUL;
}

static int q111_call_open(void)
{
    return q111_opened(q111_keep, GENERIC_READ, OPEN_EXISTING);
}

static int q111_call_openw(void)
{
    return q111_opened(q111_keep, Q111_RW, OPEN_EXISTING);
}

static int q111_call_make(void)
{
    return q111_opened(q111_kid_file, GENERIC_WRITE, CREATE_ALWAYS);
}

static int q111_call_read(void)
{
    char bytes[4];
    DWORD moved = 0;

    return ReadFile(q111_reader, bytes, 4, &moved, NULL) && moved == 4;
}

static int q111_call_write(void)
{
    DWORD moved = 0;

    return WriteFile(q111_writer, "EFGH", 4, &moved, NULL) && moved == 4;
}

/* VWIN32's answers, the DOS error given back as the last error. */
static int q111_call_raw(void)
{
    static BYTE sector[Q111_SECTOR];
    Q111Answer answer;
    int done = q111_transfer(&answer, Q111_DRIVEINFO, q111_drive, 0, 1, sector, 0);

    SetLastError(done ? 0 : answer.registers.eax);

    return done;
}

static int q111_call_lock(void)
{
    Q111Answer answer;
    Q111Answer unlock;
    int done = q111_ioctl(&answer, q111_category, Q111_LOCK_LOGICAL, 1, 0);

    if (done) {
        q111_ioctl(&unlock, q111_category, Q111_UNLOCK_LOGICAL, 0, 0);
    }
    SetLastError(done ? 0 : answer.registers.eax);

    return done;
}

static DWORD WINAPI q111_call_thread(void *argument)
{
    Q111Made *made = (Q111Made *) argument;

    SetLastError(0);
    made->ok = made->call->make();
    made->error = GetLastError();

    return 0;
}

/*
 * The child: once the volume is locked, each call in a thread of its own, so
 * that one that waits stops no other. Its lines are printed after the lock is
 * gone. It opens its two files before, but not where the lock is level 0,
 * which open files refuse.
 */
static void q111_kid_waits(int opens)
{
    static const Q111Call calls[Q111_CALLS] = {
        {"root", q111_call_root},   {"attr", q111_call_attr},   {"find", q111_search},
        {"open", q111_call_open},   {"read", q111_call_read},   {"vol", q111_volume_known},
        {"free", q111_free_space},  {"raw", q111_call_raw},     {"lock", q111_call_lock},
        {"openw", q111_call_openw}, {"write", q111_call_write}, {"make", q111_call_make},
    };
    static Q111Made made[Q111_CALLS];
    HANDLE ready = CreateEventA(NULL, FALSE, FALSE, Q111_READY_EVENT);
    HANDLE locked = CreateEventA(NULL, FALSE, FALSE, Q111_LOCKED_EVENT);
    HANDLE noted = CreateEventA(NULL, FALSE, FALSE, Q111_NOTED_EVENT);
    DWORD thread;
    DWORD i;

    q111_reader = INVALID_HANDLE_VALUE;
    q111_writer = INVALID_HANDLE_VALUE;
    if (opens) {
        q111_reader = CreateFileA(q111_keep, GENERIC_READ, Q111_SHARE_ALL, NULL, OPEN_EXISTING, 0,
                                  NULL);
        q111_writer = q111_hold();
    }
    SetEvent(ready);
    WaitForSingleObject(locked, Q111_KID_LAST_MS);
    for (i = 0; i < Q111_CALLS; i++) {
        made[i].call = &calls[i];
        made[i].thread = CreateThread(NULL, 0, q111_call_thread, &made[i], 0, &thread);
    }
    Sleep(Q111_SETTLE_MS);
    for (i = 0; i < Q111_CALLS; i++) {
        made[i].waits = WaitForSingleObject(made[i].thread, 0) == WAIT_TIMEOUT;
    }
    SetEvent(noted);
    for (i = 0; i < Q111_CALLS; i++) {
        int ended = WaitForSingleObject(made[i].thread, Q111_KID_MS) == WAIT_OBJECT_0;

        probe_start("t");
        probe_str("c", calls[i].name);
        probe_u32("waits", made[i].waits ? 1 : 0);
        probe_u32("ended", ended ? 1 : 0);
        probe_u32("ok", made[i].ok ? 1 : 0);
        probe_hex("err", made[i].error);
        probe_end();
    }
    if (opens) {
        CloseHandle(q111_reader);
        CloseHandle(q111_writer);
    }
    DeleteFileA(q111_kid_file);
}

/*
 * The locks of an entry: level 0 alone, level 0 and the formatting lock over
 * it, or level 1 and up to the level asked. The answer is how many were given.
 */
static DWORD q111_take(DWORD level)
{
    Q111Answer answer;
    DWORD taken = 0;
    DWORD i;

    if (level == 0 || level == Q111_FORMATTING) {
        taken += q111_ioctl(&answer, q111_category, Q111_LOCK_LOGICAL, 0, 0) ? 1 : 0;
        if (level == Q111_FORMATTING) {
            taken += q111_ioctl(&answer, q111_category, Q111_LOCK_LOGICAL, 0, level) ? 1 : 0;
        }
        return taken;
    }
    for (i = 1; i <= level; i++) {
        taken += q111_ioctl(&answer, q111_category, Q111_LOCK_LOGICAL, i, 0) ? 1 : 0;
    }

    return taken;
}

/*
 * The volume locked, the child's calls, and then the owner's. The owner writes
 * last and unlocks at once, and nothing is printed under the lock: level 2
 * taken over writes that Windows 95 had not put on the disk yet stopped the
 * whole machine.
 */
static void q111_at_level(DWORD level)
{
    static const char *const arguments[] = {"/kwaits0", "/kwaits1", "/kwaits2", "/kwaits3",
                                            "/kwaits4"};
    HANDLE ready = CreateEventA(NULL, FALSE, FALSE, Q111_READY_EVENT);
    HANDLE locked = CreateEventA(NULL, FALSE, FALSE, Q111_LOCKED_EVENT);
    HANDLE noted = CreateEventA(NULL, FALSE, FALSE, Q111_NOTED_EVENT);
    PROCESS_INFORMATION kid;
    Q111Answer answer;
    DWORD code = Q111_UNSET;
    DWORD taken;
    DWORD i;
    int seen;

    q111_make_keep();
    Sleep(Q111_FLUSH_MS);
    if (!q111_spawn(arguments[level], &kid)) {
        return;
    }
    WaitForSingleObject(ready, Q111_KID_LAST_MS);
    taken = q111_take(level);
    SetEvent(locked);
    seen = WaitForSingleObject(noted, Q111_KID_LAST_MS) == WAIT_OBJECT_0;
    q111_keeping = 1;
    q111_file_calls("self");
    for (i = 0; i < taken; i++) {
        q111_ioctl(&answer, q111_category, Q111_UNLOCK_LOGICAL, 0, 0);
    }
    if (WaitForSingleObject(kid.hProcess, Q111_ALL_MS) == WAIT_TIMEOUT) {
        TerminateProcess(kid.hProcess, Q111_KID_ENDED);
    }
    GetExitCodeProcess(kid.hProcess, &code);
    CloseHandle(kid.hThread);
    CloseHandle(kid.hProcess);
    probe_start("locked");
    probe_u32("lv", level);
    probe_u32("taken", taken);
    probe_u32("seen", seen ? 1 : 0);
    probe_hex("code", code);
    probe_end();
    q111_put_kept();
    q111_level();
    q111_file_line("self", "clean", DeleteFileA(q111_keep));
}

/* ---- a formatter's calls ---------------------------------------------------------------- */

static void q111_volume_calls(void)
{
    q111_volume_line();
    probe_start("mask");
    probe_u32("there", (GetLogicalDrives() >> (q111_drive - 1)) & 1);
    probe_end();
    q111_file_calls("self");
    q111_device_params("params", q111_category, 1);
    q111_device_params("params_default", q111_category, 0);
}

static void q111_media_id(void)
{
    Q111Answer answer;

    probe_zero(q111_params, sizeof(q111_params));
    if (q111_ioctl(&answer, q111_category, Q111_GET_MEDIA_ID, 0, (DWORD) q111_params)) {
        probe_start("medium");
        probe_u32("level", q111_word(q111_params));
        probe_set("serial", (const void *) q111_dword(q111_params + 2));
        q111_text("label", q111_params + 6, 11);
        q111_text("fs", q111_params + 17, 8);
        probe_end();
    }
    q111_say("media_id", &answer);
}

static void q111_format(void)
{
    q111_make_keep();

    probe_phase("before");
    if (!q111_sectors("boot_read", Q111_DRIVEINFO, q111_drive, 0, 1, q111_saved, 0)) {
        return;
    }
    q111_boot_sector("boot", q111_saved);
    q111_media_id();
    q111_volume_calls();

    probe_phase("wipe");
    if (!q111_lock(0, 0)) {
        return;
    }
    q111_lock(0, Q111_FORMATTING);
    probe_zero(q111_sector, sizeof(q111_sector));
    q111_sectors("wipe", Q111_DRIVEINFO, q111_drive, 0, 1, q111_sector, 1);
    q111_sector[510] = 0x55;
    q111_sectors("wiped", Q111_DRIVEINFO, q111_drive, 0, 1, q111_sector, 0);
    probe_start("wiped_sector");
    probe_hex("sig", q111_word(q111_sector + 510));
    probe_end();
    q111_flag();

    probe_phase("locked");
    q111_volume_calls();

    probe_phase("unlocked");
    q111_unlock("unlock");
    q111_unlock("unlock");
    q111_unlock("unlock_extra");
    q111_volume_calls();
    q111_media_id();
    q111_sectors("read", Q111_DRIVEINFO, q111_drive, 0, 1, q111_sector, 0);

    probe_phase("put_back");
    q111_lock(0, 0);
    q111_lock(0, Q111_FORMATTING);
    q111_sectors("write", Q111_DRIVEINFO, q111_drive, 0, 1, q111_saved, 1);
    q111_unlock("unlock");
    q111_unlock("unlock");
    q111_volume_calls();
    q111_file_line("self", "clean", DeleteFileA(q111_keep));
}

/* ---- a lock nobody gives back ------------------------------------------------------------ */

static void q111_after(void)
{
    q111_level();
    if (q111_lock(0, 0)) {
        q111_unlock("unlock");
    }
    q111_file_calls("self");
    q111_unlock("unlock");
}

static void q111_ends(void)
{
    q111_make_keep();

    probe_phase("closed");
    q111_lock(0, 0);
    CloseHandle(q111_vwin32);
    if (!q111_open()) {
        return;
    }
    q111_after();

    probe_phase("ended");
    q111_run_kid("/kend", 0);
    q111_after();
    q111_file_line("self", "clean", DeleteFileA(q111_keep));
}

/* ---- the entry ------------------------------------------------------------------------ */

/* What this program does, by its argument; a child's is one of the last. */
typedef enum
{
    Q111RoleLetters,
    Q111RoleFat32,
    Q111RoleFat16,
    Q111RoleFiles,
    Q111RoleFormat,
    Q111RoleEnd,
    /* Levels 0 to 3, then level 0's formatting lock. */
    Q111RoleLevel0,
    Q111RoleLevel1,
    Q111RoleLevel2,
    Q111RoleLevel3,
    Q111RoleLevel4,
    Q111RoleNoLock,
    Q111RoleStop,
    Q111RoleKidFiles,
    Q111RoleKidMaps,
    Q111RoleKidHold,
    Q111RoleKidEnd,
    Q111RoleKidWaits0,
    Q111RoleKidWaits1,
    Q111RoleKidWaits2,
    Q111RoleKidWaits3,
    Q111RoleKidWaits4,
    /* No argument: what only reads. */
    Q111RoleRead
} Q111RoleName;

typedef struct
{
    const char *argument;
    const char *id;
    /* The scratch volume it needs, NULL for none, and 440Dh's category for that. */
    const char *label;
    DWORD category;
} Q111Role;

static const Q111Role q111_roles[] = {
    {"/letters", Q111_LETTERS_ID, NULL, Q111_ANY},
    {"/fat32", Q111_FAT32_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/fat16", Q111_FAT16_ID, Q111_FAT16_LABEL, Q111_ANY},
    {"/files", Q111_FILES_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/format", Q111_FORMAT_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/end", Q111_END_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/level0", Q111_LEVEL0_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/level1", Q111_LEVEL1_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/level2", Q111_LEVEL2_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/level3", Q111_LEVEL3_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/level4", Q111_LEVEL4_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/nolock", Q111_NOLOCK_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/stop", Q111_STOP_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/kfiles", Q111_FILES_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/kmaps", Q111_FILES_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/khold", Q111_FILES_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/kend", Q111_END_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/kwaits0", Q111_LEVEL0_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/kwaits1", Q111_LEVEL1_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/kwaits2", Q111_LEVEL2_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/kwaits3", Q111_LEVEL3_ID, Q111_FAT32_LABEL, Q111_FAT32},
    {"/kwaits4", Q111_LEVEL4_ID, Q111_FAT32_LABEL, Q111_FAT32},
};

static void q111_run(int role)
{
    switch (role) {
    case Q111RoleLetters:
        q111_letters();
        break;
    case Q111RoleFat32:
        q111_writes(Q111_DRIVEINFO);
        break;
    case Q111RoleFat16:
        q111_writes(Q111_INT26);
        break;
    case Q111RoleFiles:
        q111_files();
        break;
    case Q111RoleFormat:
        q111_format();
        break;
    case Q111RoleEnd:
        q111_ends();
        break;
    case Q111RoleLevel0:
    case Q111RoleLevel1:
    case Q111RoleLevel2:
    case Q111RoleLevel3:
    case Q111RoleLevel4:
        q111_at_level((DWORD) (role - Q111RoleLevel0));
        break;
    case Q111RoleNoLock:
        q111_no_lock();
        break;
    case Q111RoleStop:
        q111_stop();
        break;
    case Q111RoleKidFiles:
    case Q111RoleKidMaps:
        q111_maps = role == Q111RoleKidMaps;
        q111_file_calls("kid");
        q111_kid_calls();
        break;
    case Q111RoleKidWaits0:
    case Q111RoleKidWaits1:
    case Q111RoleKidWaits2:
    case Q111RoleKidWaits3:
    case Q111RoleKidWaits4:
        q111_kid_waits(role != Q111RoleKidWaits0 && role != Q111RoleKidWaits4);
        break;
    case Q111RoleKidHold:
        q111_kid_hold();
        break;
    case Q111RoleKidEnd:
        q111_lock(0, 0);
        break;
    default:
        q111_names();
        q111_arguments();
        q111_handle();
        q111_drive_c();
        q111_bios();
        break;
    }
}

/* A child: its volume told, and nothing printed but what it is for. */
static void q111_kid(int role)
{
    q111_vwin32 = q111_open_device("\\\\.\\VWIN32", 0);
    if (q111_vwin32 == INVALID_HANDLE_VALUE) {
        ExitProcess(2);
    }
    q111_use(probe_argument_hex(Q111_DRIVE_ARG), q111_roles[role].category);
    q111_run(role);
    /* The lock Q111RoleKidEnd took is never given back, nor VWIN32's handle closed. */
    ExitProcess(0);
}

void w95t_entry(void)
{
    int role;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    for (role = 0; role < Q111RoleRead; role++) {
        if (probe_has_argument(q111_roles[role].argument)) {
            break;
        }
    }
    probe_begin(role == Q111RoleRead ? Q111_ID : q111_roles[role].id);
    if (role >= Q111RoleKidFiles && role < Q111RoleRead) {
        q111_kid(role);
    }
    if (q111_open() && (role == Q111RoleRead || q111_roles[role].label == NULL ||
                        q111_scratch(q111_roles[role].label, q111_roles[role].category))) {
        q111_run(role);
    }
    probe_finish();
}
