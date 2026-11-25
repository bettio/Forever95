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
 * Change notifications and waits on many objects, as Windows 95 answers them,
 * for folder windows that must follow their folders. Two entries share this
 * program, each with its own trace and every phase announced on a "phase"
 * line:
 *
 *   Q98WAIT (/notify), in C:\W95T\TMP\Q98W, its sibling C:\W95T\TMP\Q98V and
 *   Q98W on the W95TFLOP volume (D:):
 *     - make: FindFirstChangeNotificationA's handle and last error for the
 *       work folder spelled nine ways, a file, missing folders, an empty
 *       name, a wildcard, a name past MAX_PATH, each filter bit alone, no
 *       bit and every bit, bWatchSubtree 2 and -1, the roots of D: and of the
 *       empty CD-ROM drive; whether a new handle starts signalled; how many
 *       handles one folder takes;
 *     - close: FindCloseChangeNotification, CloseHandle and FindClose on a
 *       change handle, each followed by the others, a wait and
 *       FindNextChangeNotification; both on an event; a DuplicateHandle copy;
 *     - matrix, twice: eight handles on the work folder, one per filter bit,
 *       against eighteen operations: a file made; one opened, written twice
 *       and closed; one opened, its time set and closed; attributes set and
 *       cleared; a rename; a delete; a folder made and removed; a read; and a
 *       file made in a sibling folder, on D: and in a subfolder. Each
 *       operation's line says which handles were signalled before it, which
 *       after it, and at which 10 ms poll each was first seen signalled (0:
 *       by the time the call had returned);
 *     - single: six of those cells again with one handle alone, so that
 *       eight handles on one folder cannot hide an interference;
 *     - subtree: the folder watched without and with its subtree, and its
 *       subfolder watched itself, against changes one and two levels down, a
 *       rename two levels down and a rename of the watched subfolder;
 *     - drive: D:\Q98W and D:\ itself, without and with the subtree, against
 *       the same kinds of change and one on C:;
 *     - kid: a file made by a child process;
 *     - coalesce: five files made at once, then FindNextChangeNotification
 *       until no signal is left; a change made while signalled; FindNext on
 *       a handle never signalled; a change made before the handle; a file
 *       made and deleted at once.
 *   Q98WAIT2 (/waits):
 *     - wfmo: WaitForMultipleObjects any and all over manual and auto-reset
 *       events (and what each wait takes from the auto-reset ones), 0, 64
 *       and 65 handles, bad, NULL, -1, pseudo, closed and duplicated handles,
 *       mutexes free, owned, held by another thread and abandoned, a
 *       semaphore, threads and processes running and ended, a change handle,
 *       and timeouts of 0, 100 and 300 ms, timed twice;
 *     - mwfmo: MsgWaitForMultipleObjects with each QS_ mask against posted,
 *       sent, key, mouse, timer and paint messages arriving before the call
 *       (looked at by PeekMessageA or not) and during it from a second
 *       thread, no handles, fWaitAll with the event, the message or both,
 *       both ready at once, an auto-reset event; whether a message sent
 *       during the wait was dispatched inside it, and GetQueueStatus after
 *       each wait; then, in a child, 63, 64 and 65 handles, a bad and a
 *       duplicated handle.
 *
 * A change path of NULL may end the program, so none is asked for here.
 *
 * MsgWaitForMultipleObjects' counts past 63, the bad and the duplicated handle
 * are asked from a child of their own, which writes its lines while this
 * process waits and is ended if it does not end.
 *
 * Every one of these calls is taken with GetProcAddress, and timeGetTime, for
 * 1 ms readings, from WINMM.DLL, so the program starts where they are missing
 * and says what it missed. The other children (this program with /q98kid)
 * print nothing; every child ends by itself within 5 s. The second thread
 * only records, and the first prints what it recorded. Times are printed as
 * elapsed milliseconds rounded to 10, never as clock readings. The work
 * folders are emptied first and removed in every outcome; nothing else is
 * changed.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

#define Q98_NOTIFY_ID "Q98WAIT"
#define Q98_WAITS_ID "Q98WAIT2"
#define Q98_NOTIFY "/notify"
#define Q98_WAITS "/waits"
#define Q98_KID "/q98kid"
#define Q98_KID_FILE 1
#define Q98_KID_SHORT 2
#define Q98_KID_HOLD 3
#define Q98_KID_COUNTS 4
#define Q98_CODE 0x98000000UL
#define Q98_SENTINEL 0x9898UL
#define Q98_TMP "C:\\W95T\\TMP"
#define Q98_WORK "C:\\W95T\\TMP\\Q98W"
#define Q98_SIBLING "C:\\W95T\\TMP\\Q98V"
#define Q98_WAIT_WORK "C:\\W95T\\TMP\\Q98X"
#define Q98_LABEL "W95TFLOP"
#define Q98_HOLD_NAME "Q98HOLD"
#define Q98_CLASS "W95T_Q98W"

/* Past this a phase is skipped with a "late" line: TSTRUN ends an entry at 60 s. */
#define Q98_LATE_MS 30000UL

/*
 * Ten-millisecond polls, twenty of them, and never past 10 ms a poll of real
 * time: Windows 95's clock steps every 12 to 16 ms here (Q60PROV ticksteps),
 * so a Sleep(10) can last a whole step.
 */
#define Q98_POLLS 20
#define Q98_POLL_MS 10
#define Q98_SETTLE_MS 30
#define Q98_SHORT_POLLS 10

#define Q98_KID_MS 5000UL
#define Q98_HOLD_MS 5000UL
#define Q98_SHORT_MS 300
#define Q98_JOB_MS 1500UL
#define Q98_JOB_DELAY 60
#define Q98_MANY 100
#define Q98_EVENTS 65
#define Q98_DISPATCHED 8
#define Q98_DRAIN_CAP 200

/* The 1994 headers predate these filter bits, which NT 4.0 documents. */
#ifndef FILE_NOTIFY_CHANGE_LAST_ACCESS
#define FILE_NOTIFY_CHANGE_LAST_ACCESS 0x00000020
#endif
#ifndef FILE_NOTIFY_CHANGE_CREATION
#define FILE_NOTIFY_CHANGE_CREATION 0x00000040
#endif

/* Everything the 1994 headers name of the five kinds of change. */
#define Q98_KNOWN_BITS 0x0000017FUL

/* The private messages: posted before, posted during and sent during a wait. */
#define Q98_POSTED (WM_USER + 1)
#define Q98_POSTED_LATE (WM_USER + 2)
#define Q98_SENT (WM_USER + 3)

/* What a matrix operation does. */
#define Q98_OP_CREATE 1
#define Q98_OP_OPEN 2
#define Q98_OP_OPEN_RW 3
#define Q98_OP_WRITE 4
#define Q98_OP_CLOSE 5
#define Q98_OP_SETTIME 6
#define Q98_OP_ATTR 7
#define Q98_OP_ATTR0 8
#define Q98_OP_RENAME 9
#define Q98_OP_DELETE 10
#define Q98_OP_MKDIR 11
#define Q98_OP_RMDIR 12
#define Q98_OP_READ 13
#define Q98_OP_WRITE_CLOSE 14

/* Where an operation's file is: the work folder or another. */
#define Q98_IN_WORK 0
#define Q98_IN_SIBLING 1
#define Q98_IN_DRIVE 2
#define Q98_IN_SUB 3
#define Q98_IN_DRIVE_ROOT 4
#define Q98_IN_DEEP 5

/* Where a make case's path comes from when it is not given. */
#define Q98_AT_GIVEN 0
#define Q98_AT_DRIVE_ROOT 1
#define Q98_AT_CD_ROOT 2
#define Q98_AT_LONG 3

/* What is queued before a MsgWaitForMultipleObjects case. */
#define Q98_PRE_NONE 0
#define Q98_PRE_POST 1
#define Q98_PRE_POST_PEEK 2
#define Q98_PRE_POST_TAKE 3
#define Q98_PRE_KEY 4
#define Q98_PRE_KEY_PEEK 5
#define Q98_PRE_TIMER 6
#define Q98_PRE_PAINT 7
#define Q98_PRE_SEND 8

/* What the second thread does during one. */
#define Q98_JOB_NONE 0
#define Q98_JOB_POST 1
#define Q98_JOB_SEND 2
#define Q98_JOB_KEY 3
#define Q98_JOB_MOVE 4
#define Q98_JOB_CLICK 5
#define Q98_JOB_SET 6

typedef HANDLE(WINAPI *Q98FindFirst)(LPCSTR path, BOOL subtree, DWORD filter);
typedef BOOL(WINAPI *Q98HandleCall)(HANDLE handle);
typedef DWORD(WINAPI *Q98WaitMany)(DWORD count, CONST HANDLE *handles, BOOL all, DWORD ms);
typedef DWORD(WINAPI *Q98MsgWait)(DWORD count, LPHANDLE handles, BOOL all, DWORD ms,
                                  DWORD mask);
typedef HANDLE(WINAPI *Q98MakeMutex)(LPSECURITY_ATTRIBUTES security, BOOL owned, LPCSTR name);
typedef HANDLE(WINAPI *Q98MakeSemaphore)(LPSECURITY_ATTRIBUTES security, LONG initial,
                                         LONG most, LPCSTR name);
typedef BOOL(WINAPI *Q98FreeSemaphore)(HANDLE semaphore, LONG count, LPLONG previous);
typedef BOOL(WINAPI *Q98Duplicate)(HANDLE from_process, HANDLE handle, HANDLE to_process,
                                   LPHANDLE copy, DWORD access, BOOL inherit, DWORD options);
typedef DWORD(WINAPI *Q98QueueStatus)(UINT flags);
typedef DWORD(WINAPI *Q98Clock)(void);

typedef struct Q98Bind
{
    FARPROC *slot;
    const char *dll;
    const char *name;
} Q98Bind;

typedef struct Q98Make
{
    const char *label;
    const char *path;
    DWORD where;
    const char *current;
    BOOL subtree;
    DWORD filter;
} Q98Make;

typedef struct Q98Op
{
    const char *name;
    DWORD kind;
    DWORD in;
    const char *file;
    const char *target;
} Q98Op;

typedef struct Q98Job
{
    DWORD kind;
    DWORD delay;
    HWND window;
    HANDLE event;
    long x;
    long y;
    volatile DWORD front;
    volatile DWORD acted;
} Q98Job;

typedef struct Q98MsgCase
{
    const char *label;
    DWORD before;
    DWORD job;
    DWORD count;
    BOOL all;
    DWORD event_set;
    DWORD ms;
    DWORD mask;
} Q98MsgCase;

/* ---- bindings ------------------------------------------------------------------------ */

static Q98FindFirst q98_find_first;
static Q98HandleCall q98_find_next;
static Q98HandleCall q98_find_close;
static Q98WaitMany q98_wait_many;
static Q98MakeMutex q98_make_mutex;
static Q98HandleCall q98_free_mutex;
static Q98MakeSemaphore q98_make_semaphore;
static Q98FreeSemaphore q98_free_semaphore;
static Q98Duplicate q98_duplicate;
static Q98MsgWait q98_msg_wait;
static Q98QueueStatus q98_queue_status;
static Q98Clock q98_time_get_time;

static const Q98Bind q98_binds[12] = {
    {(FARPROC *) &q98_find_first, "KERNEL32.DLL", "FindFirstChangeNotificationA"},
    {(FARPROC *) &q98_find_next, "KERNEL32.DLL", "FindNextChangeNotification"},
    {(FARPROC *) &q98_find_close, "KERNEL32.DLL", "FindCloseChangeNotification"},
    {(FARPROC *) &q98_wait_many, "KERNEL32.DLL", "WaitForMultipleObjects"},
    {(FARPROC *) &q98_make_mutex, "KERNEL32.DLL", "CreateMutexA"},
    {(FARPROC *) &q98_free_mutex, "KERNEL32.DLL", "ReleaseMutex"},
    {(FARPROC *) &q98_make_semaphore, "KERNEL32.DLL", "CreateSemaphoreA"},
    {(FARPROC *) &q98_free_semaphore, "KERNEL32.DLL", "ReleaseSemaphore"},
    {(FARPROC *) &q98_duplicate, "KERNEL32.DLL", "DuplicateHandle"},
    {(FARPROC *) &q98_msg_wait, "USER32.DLL", "MsgWaitForMultipleObjects"},
    {(FARPROC *) &q98_queue_status, "USER32.DLL", "GetQueueStatus"},
    {(FARPROC *) &q98_time_get_time, "WINMM.DLL", "timeGetTime"},
};

/* ---- tables -------------------------------------------------------------------------- */

static const Q98Make q98_makes[] = {
    {"dir", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"slash", Q98_WORK "\\", Q98_AT_GIVEN, NULL, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"lower", "c:\\w95t\\tmp\\q98w", Q98_AT_GIVEN, NULL, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"fwd", "C:/W95T/TMP/Q98W", Q98_AT_GIVEN, NULL, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"rel", "Q98W", Q98_AT_GIVEN, Q98_TMP, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"dot", ".", Q98_AT_GIVEN, Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"dotdot", "SUB\\..", Q98_AT_GIVEN, Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"long", Q98_WORK "\\Long Folder Name", Q98_AT_GIVEN, NULL, FALSE,
     FILE_NOTIFY_CHANGE_FILE_NAME},
    {"alias", Q98_WORK "\\LONGFO~1", Q98_AT_GIVEN, NULL, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"root", "C:\\", Q98_AT_GIVEN, NULL, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"drv", "C:", Q98_AT_GIVEN, Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"file", Q98_WORK "\\WRITEA.TXT", Q98_AT_GIVEN, NULL, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"miss", Q98_WORK "\\NOSUCH", Q98_AT_GIVEN, NULL, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"missp", Q98_WORK "\\NOSUCH\\DEEPER", Q98_AT_GIVEN, NULL, FALSE,
     FILE_NOTIFY_CHANGE_FILE_NAME},
    {"empty", "", Q98_AT_GIVEN, NULL, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"wild", Q98_WORK "\\*.*", Q98_AT_GIVEN, NULL, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"toolong", NULL, Q98_AT_LONG, NULL, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"f0", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, 0},
    {"f2", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, 0x00000002},
    {"f4", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, 0x00000004},
    {"f8", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, 0x00000008},
    {"f10", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, 0x00000010},
    {"f20", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, 0x00000020},
    {"f40", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, 0x00000040},
    {"f80", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, 0x00000080},
    {"f100", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, 0x00000100},
    {"f200", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, 0x00000200},
    {"fhigh", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, 0x80000000UL},
    {"fknown", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, Q98_KNOWN_BITS},
    {"fall", Q98_WORK, Q98_AT_GIVEN, NULL, FALSE, 0xFFFFFFFFUL},
    {"sub1", Q98_WORK, Q98_AT_GIVEN, NULL, TRUE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"sub2", Q98_WORK, Q98_AT_GIVEN, NULL, 2, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"subm", Q98_WORK, Q98_AT_GIVEN, NULL, -1, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"droot", NULL, Q98_AT_DRIVE_ROOT, NULL, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
    {"cdroot", NULL, Q98_AT_CD_ROOT, NULL, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME},
};

/* One handle per filter bit, in this order on every matrix line. */
static const DWORD q98_bits[8] = {0x001, 0x002, 0x004, 0x008, 0x010, 0x020, 0x040, 0x100};

/* A '?' in a name becomes the round's letter, so the second round has files of its own. */
static const Q98Op q98_ops[18] = {
    {"create", Q98_OP_CREATE, Q98_IN_WORK, "NEW?.TXT", NULL},
    {"open", Q98_OP_OPEN, Q98_IN_WORK, "WRITE?.TXT", NULL},
    {"write", Q98_OP_WRITE, Q98_IN_WORK, NULL, NULL},
    {"write2", Q98_OP_WRITE, Q98_IN_WORK, NULL, NULL},
    {"close", Q98_OP_CLOSE, Q98_IN_WORK, NULL, NULL},
    {"topen", Q98_OP_OPEN_RW, Q98_IN_WORK, "TIME?.TXT", NULL},
    {"settime", Q98_OP_SETTIME, Q98_IN_WORK, NULL, NULL},
    {"tclose", Q98_OP_CLOSE, Q98_IN_WORK, NULL, NULL},
    {"attr", Q98_OP_ATTR, Q98_IN_WORK, "ATTR?.TXT", NULL},
    {"attr0", Q98_OP_ATTR0, Q98_IN_WORK, "ATTR?.TXT", NULL},
    {"rename", Q98_OP_RENAME, Q98_IN_WORK, "REN?.TXT", "RENX?.TXT"},
    {"delete", Q98_OP_DELETE, Q98_IN_WORK, "DEL?.TXT", NULL},
    {"mkdir", Q98_OP_MKDIR, Q98_IN_WORK, "DIR?", NULL},
    {"rmdir", Q98_OP_RMDIR, Q98_IN_WORK, "DIR?", NULL},
    {"read", Q98_OP_READ, Q98_IN_WORK, "TIME?.TXT", NULL},
    {"sibling", Q98_OP_CREATE, Q98_IN_SIBLING, "OTH?.TXT", NULL},
    {"drive", Q98_OP_CREATE, Q98_IN_DRIVE, "OTH?.TXT", NULL},
    {"sub", Q98_OP_CREATE, Q98_IN_SUB, "SUB?.TXT", NULL},
};

/* The single-handle cells: which bit, against which operation. */
static const DWORD q98_single_bits[6] = {0x001, 0x010, 0x004, 0x008, 0x002, 0x002};
static const Q98Op q98_singles[6] = {
    {"name_create", Q98_OP_CREATE, Q98_IN_WORK, "S1.TXT", NULL},
    {"write_close", Q98_OP_WRITE_CLOSE, Q98_IN_WORK, "S2.TXT", NULL},
    {"attr_set", Q98_OP_ATTR, Q98_IN_WORK, "S3.TXT", NULL},
    {"size_close", Q98_OP_WRITE_CLOSE, Q98_IN_WORK, "S4.TXT", NULL},
    {"dir_file", Q98_OP_CREATE, Q98_IN_WORK, "S5.TXT", NULL},
    {"dir_mkdir", Q98_OP_MKDIR, Q98_IN_WORK, "SD6", NULL},
};

static const Q98Op q98_subtree_ops[8] = {
    {"here", Q98_OP_CREATE, Q98_IN_WORK, "T1.TXT", NULL},
    {"down1", Q98_OP_CREATE, Q98_IN_SUB, "T2.TXT", NULL},
    {"mkdown2", Q98_OP_MKDIR, Q98_IN_SUB, "DEEP", NULL},
    {"down2", Q98_OP_CREATE, Q98_IN_DEEP, "T3.TXT", NULL},
    {"rendown", Q98_OP_RENAME, Q98_IN_SUB, "DEEP", "DEEPX"},
    {"renwatched", Q98_OP_RENAME, Q98_IN_WORK, "SUB", "SUBX"},
    {"inrenamed", Q98_OP_CREATE, Q98_IN_WORK, "SUBX\\T4.TXT", NULL},
    {"back", Q98_OP_RENAME, Q98_IN_WORK, "SUBX", "SUB"},
};

static const Q98Op q98_drive_ops[8] = {
    {"create", Q98_OP_CREATE, Q98_IN_DRIVE, "N.TXT", NULL},
    {"write", Q98_OP_WRITE_CLOSE, Q98_IN_DRIVE, "N.TXT", NULL},
    {"delete", Q98_OP_DELETE, Q98_IN_DRIVE, "N.TXT", NULL},
    {"mkdir", Q98_OP_MKDIR, Q98_IN_DRIVE, "DD", NULL},
    {"rmdir", Q98_OP_RMDIR, Q98_IN_DRIVE, "DD", NULL},
    {"root", Q98_OP_CREATE, Q98_IN_DRIVE_ROOT, "Q98ROOT.TXT", NULL},
    {"rootdel", Q98_OP_DELETE, Q98_IN_DRIVE_ROOT, "Q98ROOT.TXT", NULL},
    {"cdrive", Q98_OP_CREATE, Q98_IN_SIBLING, "DC.TXT", NULL},
};

/*
 * The second thread's jobs start 60 ms into the wait; what is queued before
 * the call is queued after the queue was drained by PeekMessageA.
 */
static const Q98MsgCase q98_msg_cases[] = {
    {"none", Q98_PRE_NONE, Q98_JOB_NONE, 1, FALSE, 0, 100, QS_ALLINPUT},
    {"event", Q98_PRE_NONE, Q98_JOB_NONE, 1, FALSE, 1, 100, QS_ALLINPUT},
    {"post", Q98_PRE_POST, Q98_JOB_NONE, 1, FALSE, 0, 150, QS_POSTMESSAGE},
    {"post_peek", Q98_PRE_POST_PEEK, Q98_JOB_NONE, 1, FALSE, 0, 150, QS_POSTMESSAGE},
    {"post_take", Q98_PRE_POST_TAKE, Q98_JOB_NONE, 1, FALSE, 0, 150, QS_POSTMESSAGE},
    {"post_key", Q98_PRE_POST, Q98_JOB_NONE, 1, FALSE, 0, 150, QS_KEY},
    {"post_send", Q98_PRE_POST, Q98_JOB_NONE, 1, FALSE, 0, 150, QS_SENDMESSAGE},
    {"dpost_a", Q98_PRE_NONE, Q98_JOB_POST, 1, FALSE, 0, 500, QS_POSTMESSAGE},
    {"dpost_b", Q98_PRE_NONE, Q98_JOB_POST, 1, FALSE, 0, 500, QS_POSTMESSAGE},
    {"dpost_k", Q98_PRE_NONE, Q98_JOB_POST, 1, FALSE, 0, 200, QS_KEY | QS_MOUSE},
    {"dsend", Q98_PRE_NONE, Q98_JOB_SEND, 1, FALSE, 0, 500, QS_SENDMESSAGE},
    {"dsend_p", Q98_PRE_NONE, Q98_JOB_SEND, 1, FALSE, 0, 200, QS_POSTMESSAGE},
    {"dsend_0", Q98_PRE_NONE, Q98_JOB_SEND, 1, FALSE, 0, 200, 0},
    {"dsend_all", Q98_PRE_NONE, Q98_JOB_SEND, 1, FALSE, 0, 500, QS_ALLINPUT},
    {"send_pend", Q98_PRE_SEND, Q98_JOB_NONE, 1, FALSE, 0, 200, QS_SENDMESSAGE},
    {"send_pend_p", Q98_PRE_SEND, Q98_JOB_NONE, 1, FALSE, 0, 200, QS_POSTMESSAGE},
    {"key", Q98_PRE_KEY, Q98_JOB_NONE, 1, FALSE, 0, 300, QS_KEY},
    {"key_peek", Q98_PRE_KEY_PEEK, Q98_JOB_NONE, 1, FALSE, 0, 200, QS_KEY},
    {"dkey_a", Q98_PRE_NONE, Q98_JOB_KEY, 1, FALSE, 0, 500, QS_KEY},
    {"dkey_b", Q98_PRE_NONE, Q98_JOB_KEY, 1, FALSE, 0, 500, QS_KEY},
    {"dkey_p", Q98_PRE_NONE, Q98_JOB_KEY, 1, FALSE, 0, 200, QS_POSTMESSAGE},
    {"dmove", Q98_PRE_NONE, Q98_JOB_MOVE, 1, FALSE, 0, 500, QS_MOUSEMOVE},
    {"dmove_b", Q98_PRE_NONE, Q98_JOB_MOVE, 1, FALSE, 0, 200, QS_MOUSEBUTTON},
    {"dclick", Q98_PRE_NONE, Q98_JOB_CLICK, 1, FALSE, 0, 500, QS_MOUSEBUTTON},
    {"timer_a", Q98_PRE_TIMER, Q98_JOB_NONE, 1, FALSE, 0, 500, QS_TIMER},
    {"timer_b", Q98_PRE_TIMER, Q98_JOB_NONE, 1, FALSE, 0, 500, QS_TIMER},
    {"paint", Q98_PRE_PAINT, Q98_JOB_NONE, 1, FALSE, 0, 150, QS_PAINT},
    {"paint_p", Q98_PRE_PAINT, Q98_JOB_NONE, 1, FALSE, 0, 150, QS_POSTMESSAGE},
    {"dset", Q98_PRE_NONE, Q98_JOB_SET, 1, FALSE, 0, 500, QS_ALLINPUT},
    {"n0", Q98_PRE_NONE, Q98_JOB_NONE, 0, FALSE, 0, 100, QS_ALLINPUT},
    {"n0_post", Q98_PRE_POST, Q98_JOB_NONE, 0, FALSE, 0, 100, QS_ALLINPUT},
    {"n0_dpost", Q98_PRE_NONE, Q98_JOB_POST, 0, FALSE, 0, 500, QS_ALLINPUT},
    {"all_ev", Q98_PRE_NONE, Q98_JOB_NONE, 1, TRUE, 1, 150, QS_ALLINPUT},
    {"all_msg", Q98_PRE_POST, Q98_JOB_NONE, 1, TRUE, 0, 150, QS_ALLINPUT},
    {"all_both", Q98_PRE_POST, Q98_JOB_NONE, 1, TRUE, 1, 150, QS_ALLINPUT},
    {"all_dset", Q98_PRE_POST, Q98_JOB_SET, 1, TRUE, 0, 500, QS_ALLINPUT},
    {"both", Q98_PRE_POST, Q98_JOB_NONE, 1, FALSE, 1, 150, QS_ALLINPUT},
    {"mask0", Q98_PRE_POST, Q98_JOB_NONE, 1, FALSE, 0, 100, 0},
};

/* ---- state ------------------------------------------------------------------------------ */

static const char *q98_id = Q98_NOTIFY_ID;
static HINSTANCE q98_instance;
static DWORD q98_started;
static const char *q98_phase_name;
static DWORD q98_phase_start;
static char q98_start_folder[MAX_PATH];
static char q98_drive;
static char q98_cd;
static char q98_drive_work[16];
static char q98_drive_root[4];
static char q98_cd_root[4];
static char q98_path[MAX_PATH];
static char q98_path2[MAX_PATH];
static char q98_long_path[320];
static char q98_text[32];
static BYTE q98_bytes[512];
static HANDLE q98_held;
static FILETIME q98_stamp;
static HANDLE q98_many[Q98_MANY];
static DWORD q98_window_ms;
static DWORD q98_window_polls;

static char q98_tree_path[4][MAX_PATH];
static char q98_tree_item[4][MAX_PATH];
static WIN32_FIND_DATAA q98_tree_find[4];

static HANDLE q98_events[Q98_EVENTS];
static HWND q98_window;
static volatile LONG q98_in_wait;
static volatile DWORD q98_dispatched;
static UINT q98_dispatched_first;
static Q98Job q98_job;
static HANDLE q98_job_go;
static HANDLE q98_job_done;
static HANDLE q98_job_thread;
static volatile LONG q98_job_quit;
static HANDLE q98_owner_mutex;
static HANDLE q98_owner_ready;
static HANDLE q98_owner_go;
static volatile DWORD q98_owner_took;

/* ---- helpers ------------------------------------------------------------------------------ */

static void q98_arm(void)
{
    SetLastError(Q98_SENTINEL);
}

static void q98_err(const char *key, DWORD error)
{
    if (error == Q98_SENTINEL) {
        probe_str(key, "k");
    } else {
        probe_u32(key, error);
    }
}

static DWORD q98_now(void)
{
    return q98_time_get_time != NULL ? q98_time_get_time() : GetTickCount();
}

/* Milliseconds rounded to 10, so that a reading is never a clock's own step. */
static DWORD q98_ms(DWORD elapsed)
{
    return (elapsed + 5) / 10 * 10;
}

static void q98_absent(const char *name)
{
    probe_start("absent");
    probe_str("f", name);
    probe_end();
}

static void q98_phase_end(void)
{
    if (q98_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", q98_phase_name);
    probe_u32("el", (GetTickCount() - q98_phase_start + 250) / 500);
    probe_end();
    q98_phase_name = NULL;
}

static void q98_phase(const char *name)
{
    q98_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    q98_phase_name = name;
    q98_phase_start = GetTickCount();
}

static int q98_too_late(const char *phase)
{
    if (GetTickCount() - q98_started < Q98_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static DWORD q98_length(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

/* @p from into @p to, which holds @p cap bytes, always terminated. */
static void q98_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static void q98_join(char *to, const char *folder, const char *name)
{
    DWORD length;

    q98_copy(to, folder, MAX_PATH);
    length = q98_length(to);
    if (length > 0 && to[length - 1] != '\\' && length + 1 < MAX_PATH) {
        to[length] = '\\';
        to[length + 1] = '\0';
        length++;
    }
    q98_copy(to + length, name, MAX_PATH - length);
}

static int q98_dots(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

/* A file of @p size bytes of 'q', made or emptied first; answers 1 when all were written. */
static int q98_make_file(const char *path, DWORD size)
{
    HANDLE file;
    DWORD written = 0;
    DWORD index;

    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    for (index = 0; index < sizeof(q98_bytes); index++) {
        q98_bytes[index] = 'q';
    }
    if (size != 0) {
        WriteFile(file, q98_bytes, size, &written, NULL);
    }
    CloseHandle(file);
    return written == size;
}

static void q98_unfile(const char *path)
{
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(path);
}

/* Empties and removes @p dir; answers how many entries could not be removed. */
static DWORD q98_remove_tree(const char *dir, DWORD depth)
{
    HANDLE search;
    DWORD left = 0;

    if (depth >= 4) {
        return 1;
    }
    q98_join(q98_tree_path[depth], dir, "*.*");
    search = FindFirstFileA(q98_tree_path[depth], &q98_tree_find[depth]);
    if (search == INVALID_HANDLE_VALUE) {
        return RemoveDirectoryA(dir) || GetFileAttributesA(dir) == 0xFFFFFFFFUL ? 0 : 1;
    }
    do {
        if (q98_dots(q98_tree_find[depth].cFileName)) {
            continue;
        }
        q98_join(q98_tree_item[depth], dir, q98_tree_find[depth].cFileName);
        if (q98_tree_find[depth].dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            left += q98_remove_tree(q98_tree_item[depth], depth + 1);
        } else {
            q98_unfile(q98_tree_item[depth]);
            if (GetFileAttributesA(q98_tree_item[depth]) != 0xFFFFFFFFUL) {
                left++;
            }
        }
    } while (FindNextFileA(search, &q98_tree_find[depth]));
    FindClose(search);
    SetFileAttributesA(dir, FILE_ATTRIBUTE_NORMAL);
    if (!RemoveDirectoryA(dir)) {
        left++;
    }
    return left;
}

/* The W95TFLOP volume, C: to Z:, and the first CD-ROM drive, as Q77DRV finds them. */
static void q98_seek_drives(void)
{
    char root[4];
    char label[32];
    UINT type;
    char letter;

    q98_copy(root, "C:\\", sizeof(root));
    for (letter = 'C'; letter <= 'Z'; letter++) {
        root[0] = letter;
        type = GetDriveTypeA(root);
        if (type == DRIVE_CDROM && q98_cd == 0) {
            q98_cd = letter;
        }
        if (q98_drive != 0 || (type != DRIVE_REMOVABLE && type != DRIVE_FIXED)) {
            continue;
        }
        probe_zero(label, sizeof(label));
        if (!GetVolumeInformationA(root, label, sizeof(label), NULL, NULL, NULL, NULL, 0)) {
            continue;
        }
        if (lstrcmpiA(label, Q98_LABEL) == 0) {
            q98_drive = letter;
        }
    }
    if (q98_drive != 0) {
        q98_copy(q98_drive_root, "D:\\", sizeof(q98_drive_root));
        q98_drive_root[0] = q98_drive;
        q98_join(q98_drive_work, q98_drive_root, "Q98W");
    }
    if (q98_cd != 0) {
        q98_copy(q98_cd_root, "E:\\", sizeof(q98_cd_root));
        q98_cd_root[0] = q98_cd;
    }
    q98_text[0] = q98_drive != 0 ? q98_drive : '-';
    q98_text[1] = '\0';
    q98_text[2] = q98_cd != 0 ? q98_cd : '-';
    q98_text[3] = '\0';
    probe_start("drive");
    probe_str("at", q98_text);
    probe_str("cd", q98_text + 2);
    probe_end();
}

static void q98_bind(int quiet)
{
    DWORD found = 0;
    DWORD missing = 0;
    const char *first = "-";
    DWORD index;

    for (index = 0; index < sizeof(q98_binds) / sizeof(q98_binds[0]); index++) {
        const Q98Bind *bind = &q98_binds[index];
        HMODULE module = GetModuleHandleA(bind->dll);

        if (module == NULL) {
            module = LoadLibraryA(bind->dll);
        }
        *bind->slot = module != NULL ? GetProcAddress(module, bind->name) : NULL;
        if (*bind->slot != NULL) {
            found++;
        } else {
            if (missing == 0) {
                first = bind->name;
            }
            missing++;
        }
    }
    if (quiet) {
        return;
    }
    probe_start("bind");
    probe_u32("found", found);
    probe_u32("miss", missing);
    probe_str("first", first);
    probe_end();
    probe_start("clk");
    probe_str("src", q98_time_get_time != NULL ? "mm" : "tick");
    probe_end();
}

static BOOL q98_spawn(DWORD role, PROCESS_INFORMATION *process)
{
    char arguments[16];
    DWORD length;

    q98_copy(arguments, Q98_KID " 0", sizeof(arguments));
    length = q98_length(arguments);
    arguments[length - 1] = (char) ('0' + role);
    return probe_spawn_self(arguments, process);
}

/* Waits up to @p limit ms for the child, then ends it; answers its exit code. */
static DWORD q98_kid_finish(PROCESS_INFORMATION *process, DWORD limit, int *killed)
{
    DWORD code = 0;

    *killed = 0;
    if (WaitForSingleObject(process->hProcess, limit) != WAIT_OBJECT_0) {
        TerminateProcess(process->hProcess, 0xDEAD);
        WaitForSingleObject(process->hProcess, 3000);
        *killed = 1;
    }
    GetExitCodeProcess(process->hProcess, &code);
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);
    return code;
}

/* ---- change handles ------------------------------------------------------------------------ */

static HANDLE q98_watch(const char *path, BOOL subtree, DWORD filter)
{
    HANDLE handle = q98_find_first(path, subtree, filter);

    return handle == INVALID_HANDLE_VALUE ? NULL : handle;
}

static DWORD q98_signalled(const HANDLE *handles, DWORD count)
{
    DWORD mask = 0;
    DWORD index;

    for (index = 0; index < count; index++) {
        if (handles[index] != NULL && WaitForSingleObject(handles[index], 0) == WAIT_OBJECT_0) {
            mask |= 1UL << index;
        }
    }
    return mask;
}

/* FindNextChangeNotification on each signalled handle. */
static void q98_rearm(const HANDLE *handles, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        if (handles[index] != NULL && WaitForSingleObject(handles[index], 0) == WAIT_OBJECT_0) {
            q98_find_next(handles[index]);
        }
    }
}

/*
 * Re-armed, and what was signalled again 30 ms later: a change an earlier
 * step left behind. Those are re-armed once more, so the next operation's
 * polls start from nothing signalled.
 */
static DWORD q98_settle(const HANDLE *handles, DWORD count)
{
    DWORD before;

    q98_rearm(handles, count);
    Sleep(Q98_SETTLE_MS);
    before = q98_signalled(handles, count);
    if (before != 0) {
        q98_rearm(handles, count);
    }
    return before;
}

/*
 * Which handles are signalled, polled every 10 ms: @p firsts gets the poll
 * each was first seen at, -1 for never. Poll 0 is taken as soon as the
 * operation has returned. It stops early once every handle was seen, and
 * after @p polls polls or 10 ms of real time per poll, whichever comes first.
 */
static DWORD q98_poll(const HANDLE *handles, DWORD count, long *firsts, DWORD polls)
{
    DWORD poll;
    DWORD index;
    DWORD hit = 0;
    DWORD live = 0;
    DWORD start = q98_now();
    DWORD spent;

    for (index = 0; index < count; index++) {
        firsts[index] = -1;
        if (handles[index] != NULL) {
            live |= 1UL << index;
        }
    }
    for (poll = 0; poll < polls && hit != live; poll++) {
        if (poll != 0) {
            if (q98_now() - start >= polls * Q98_POLL_MS) {
                break;
            }
            Sleep(Q98_POLL_MS);
        }
        for (index = 0; index < count; index++) {
            if ((live & (1UL << index)) != 0 && firsts[index] < 0 &&
                WaitForSingleObject(handles[index], 0) == WAIT_OBJECT_0) {
                firsts[index] = (long) poll;
                hit |= 1UL << index;
            }
        }
    }
    spent = q98_now() - start;
    if (hit != live && spent > q98_window_ms) {
        q98_window_ms = spent;
        q98_window_polls = poll;
    }
    return hit;
}

/* "0,-,x,..": each handle's first poll, "-" for never seen, "x" for no handle. */
static void q98_firsts_text(char *text, const HANDLE *handles, const long *firsts, DWORD count)
{
    DWORD length = 0;
    DWORD index;

    for (index = 0; index < count; index++) {
        if (index != 0) {
            text[length++] = ',';
        }
        if (handles[index] == NULL) {
            text[length++] = 'x';
        } else if (firsts[index] < 0) {
            text[length++] = '-';
        } else {
            if (firsts[index] >= 10) {
                text[length++] = (char) ('0' + firsts[index] / 10);
            }
            text[length++] = (char) ('0' + firsts[index] % 10);
        }
    }
    text[length] = '\0';
}

static void q98_handles_close(HANDLE *handles, DWORD count, const char *tag, const char *c)
{
    DWORD index;
    DWORD closed = 0;
    DWORD had = 0;

    for (index = 0; index < count; index++) {
        if (handles[index] != NULL) {
            had++;
            if (q98_find_close(handles[index])) {
                closed++;
            }
            handles[index] = NULL;
        }
    }
    probe_start(tag);
    probe_str("c", c);
    probe_u32("had", had);
    probe_u32("closed", closed);
    probe_end();
}

/* The folder an operation works in. */
static const char *q98_op_folder(DWORD in)
{
    static char folder[MAX_PATH];

    switch (in) {
    case Q98_IN_SIBLING:
        return Q98_SIBLING;
    case Q98_IN_DRIVE:
        return q98_drive_work;
    case Q98_IN_DRIVE_ROOT:
        return q98_drive_root;
    case Q98_IN_SUB:
        q98_join(folder, Q98_WORK, "SUB");
        return folder;
    case Q98_IN_DEEP:
        q98_join(folder, Q98_WORK, "SUB\\DEEP");
        return folder;
    default:
        return Q98_WORK;
    }
}

/* A table's name with its '?' made the round's letter. */
static void q98_round_name(char *to, const char *name, char round)
{
    DWORD index;

    for (index = 0; name[index] != '\0' && index + 1 < 24; index++) {
        to[index] = name[index] == '?' ? round : name[index];
    }
    to[index] = '\0';
}

/* One operation; answers 1 when it did what it says. */
static int q98_do_op(const Q98Op *op, char round)
{
    char name[24];
    char target[24];
    const char *folder = q98_op_folder(op->in);
    HANDLE file;
    DWORD done = 0;
    int ok = 0;

    if ((op->in == Q98_IN_DRIVE || op->in == Q98_IN_DRIVE_ROOT) && q98_drive == 0) {
        SetLastError(ERROR_INVALID_DRIVE);
        return 0;
    }
    if (op->file != NULL) {
        q98_round_name(name, op->file, round);
        q98_join(q98_path, folder, name);
    }
    if (op->target != NULL) {
        q98_round_name(target, op->target, round);
        q98_join(q98_path2, folder, target);
    }
    switch (op->kind) {
    case Q98_OP_CREATE:
        file = CreateFileA(q98_path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL,
                           NULL);
        ok = file != INVALID_HANDLE_VALUE;
        if (ok) {
            CloseHandle(file);
        }
        break;
    case Q98_OP_OPEN:
    case Q98_OP_OPEN_RW:
        q98_held = CreateFileA(q98_path,
                               op->kind == Q98_OP_OPEN ? GENERIC_WRITE
                                                       : GENERIC_READ | GENERIC_WRITE,
                               0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        ok = q98_held != INVALID_HANDLE_VALUE;
        if (!ok) {
            q98_held = NULL;
        }
        break;
    case Q98_OP_WRITE:
        ok = q98_held != NULL && WriteFile(q98_held, q98_bytes, 100, &done, NULL) && done == 100;
        break;
    case Q98_OP_CLOSE:
        ok = q98_held != NULL && CloseHandle(q98_held);
        q98_held = NULL;
        break;
    case Q98_OP_SETTIME:
        ok = q98_held != NULL && SetFileTime(q98_held, NULL, NULL, &q98_stamp);
        break;
    case Q98_OP_ATTR:
        ok = SetFileAttributesA(q98_path, FILE_ATTRIBUTE_READONLY);
        break;
    case Q98_OP_ATTR0:
        ok = SetFileAttributesA(q98_path, FILE_ATTRIBUTE_NORMAL);
        break;
    case Q98_OP_RENAME:
        ok = MoveFileA(q98_path, q98_path2);
        break;
    case Q98_OP_DELETE:
        ok = DeleteFileA(q98_path);
        break;
    case Q98_OP_MKDIR:
        ok = CreateDirectoryA(q98_path, NULL);
        break;
    case Q98_OP_RMDIR:
        ok = RemoveDirectoryA(q98_path);
        break;
    case Q98_OP_READ:
        file = CreateFileA(q98_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            ok = ReadFile(file, q98_bytes + 256, 10, &done, NULL) && done == 10;
            CloseHandle(file);
        }
        break;
    case Q98_OP_WRITE_CLOSE:
        file = CreateFileA(q98_path, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                           NULL);
        if (file != INVALID_HANDLE_VALUE) {
            ok = WriteFile(file, q98_bytes, 100, &done, NULL) && done == 100;
            ok = CloseHandle(file) && ok;
        }
        break;
    default:
        break;
    }
    return ok;
}

/*
 * One operation against @p count handles: what was left signalled from
 * before, the operation, and the polls after it, on one line.
 */
static void q98_op_line(const char *tag, const char *round, const Q98Op *op, char letter,
                        const HANDLE *handles, DWORD count)
{
    char firsts_text[32];
    long firsts[8];
    DWORD before;
    DWORD error;
    DWORD hit;
    int ok;

    before = q98_settle(handles, count);
    q98_arm();
    ok = q98_do_op(op, letter);
    error = GetLastError();
    hit = q98_poll(handles, count, firsts, Q98_POLLS);
    q98_firsts_text(firsts_text, handles, firsts, count);
    probe_start(tag);
    if (round != NULL) {
        probe_str("r", round);
    }
    probe_str("op", op->name);
    probe_u32("ok", (DWORD) ok);
    if (!ok) {
        q98_err("e", error);
    }
    probe_hex("pre", before);
    probe_hex("hit", hit);
    probe_str("t", firsts_text);
    probe_end();
}

/* ---- Q98WAIT: the work folders ----------------------------------------------------------- */

static const char *const q98_fixture[] = {
    "WRITEA.TXT", "WRITEB.TXT", "TIMEA.TXT", "TIMEB.TXT", "ATTRA.TXT", "ATTRB.TXT", "RENA.TXT",
    "RENB.TXT",   "DELA.TXT",   "DELB.TXT",  "S2.TXT",    "S3.TXT",    "S4.TXT",
};

static void q98_notify_setup(void)
{
    SYSTEMTIME when;
    DWORD made = 0;
    DWORD index;

    probe_zero(&when, sizeof(when));
    when.wYear = 1996;
    when.wMonth = 1;
    when.wDay = 2;
    when.wHour = 3;
    when.wMinute = 4;
    when.wSecond = 6;
    SystemTimeToFileTime(&when, &q98_stamp);
    SetCurrentDirectoryA(q98_start_folder);
    q98_remove_tree(Q98_WORK, 0);
    q98_remove_tree(Q98_SIBLING, 0);
    CreateDirectoryA(Q98_TMP, NULL);
    CreateDirectoryA(Q98_WORK, NULL);
    CreateDirectoryA(Q98_SIBLING, NULL);
    q98_join(q98_path, Q98_WORK, "SUB");
    CreateDirectoryA(q98_path, NULL);
    q98_join(q98_path, Q98_WORK, "Long Folder Name");
    CreateDirectoryA(q98_path, NULL);
    for (index = 0; index < sizeof(q98_fixture) / sizeof(q98_fixture[0]); index++) {
        q98_join(q98_path, Q98_WORK, q98_fixture[index]);
        made += (DWORD) q98_make_file(q98_path, index < 2 || index >= 10 ? 0 : 10);
    }
    if (q98_drive != 0) {
        q98_remove_tree(q98_drive_work, 0);
        q98_join(q98_path, q98_drive_root, "Q98ROOT.TXT");
        q98_unfile(q98_path);
        CreateDirectoryA(q98_drive_work, NULL);
    }
    q98_copy(q98_long_path, Q98_WORK "\\", sizeof(q98_long_path));
    for (index = q98_length(q98_long_path); index < 300; index++) {
        q98_long_path[index] = 'A';
    }
    q98_long_path[300] = '\0';
    probe_start("setup");
    probe_u32("files", made);
    probe_u32("of", sizeof(q98_fixture) / sizeof(q98_fixture[0]));
    probe_end();
}

static void q98_notify_cleanup(void)
{
    DWORD left;

    if (q98_held != NULL) {
        CloseHandle(q98_held);
        q98_held = NULL;
    }
    SetCurrentDirectoryA(q98_start_folder);
    left = q98_remove_tree(Q98_WORK, 0);
    left += q98_remove_tree(Q98_SIBLING, 0);
    if (q98_drive != 0) {
        left += q98_remove_tree(q98_drive_work, 0);
        q98_join(q98_path, q98_drive_root, "Q98ROOT.TXT");
        q98_unfile(q98_path);
    }
    probe_start("clean");
    probe_u32("left", left);
    probe_u32("restored", (DWORD) (left == 0));
    probe_end();
}

/* ---- Q98WAIT: make and close ------------------------------------------------------------- */

static void q98_make_case(const Q98Make *item)
{
    const char *path = item->path;
    HANDLE handle;
    DWORD error;
    DWORD waited = 0;

    if (item->where == Q98_AT_DRIVE_ROOT) {
        path = q98_drive != 0 ? q98_drive_root : NULL;
    } else if (item->where == Q98_AT_CD_ROOT) {
        path = q98_cd != 0 ? q98_cd_root : NULL;
    } else if (item->where == Q98_AT_LONG) {
        path = q98_long_path;
    }
    if (path == NULL) {
        probe_start("mk");
        probe_str("c", item->label);
        probe_str("skip", "nodrive");
        probe_end();
        return;
    }
    if (item->current != NULL) {
        SetCurrentDirectoryA(item->current);
    }
    q98_arm();
    handle = q98_find_first(path, item->subtree, item->filter);
    error = GetLastError();
    if (handle != INVALID_HANDLE_VALUE && handle != NULL) {
        waited = WaitForSingleObject(handle, 0);
        q98_find_close(handle);
    }
    SetCurrentDirectoryA(q98_start_folder);
    probe_start("mk");
    probe_str("c", item->label);
    probe_str("h", handle == INVALID_HANDLE_VALUE ? "inv" : handle == NULL ? "0" : "s");
    q98_err("e", error);
    if (handle != INVALID_HANDLE_VALUE && handle != NULL) {
        probe_s32("w0", (long) waited);
    }
    probe_end();
}

/* How many handles one folder takes, up to 100, and the error that stopped them. */
static void q98_make_many(void)
{
    DWORD count;
    DWORD error = Q98_SENTINEL;
    DWORD closed = 0;
    DWORD index;

    for (count = 0; count < Q98_MANY; count++) {
        q98_arm();
        q98_many[count] = q98_find_first(Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
        if (q98_many[count] == INVALID_HANDLE_VALUE || q98_many[count] == NULL) {
            error = GetLastError();
            break;
        }
    }
    for (index = 0; index < count; index++) {
        if (q98_find_close(q98_many[index])) {
            closed++;
        }
    }
    probe_start("many");
    probe_u32("n", count);
    if (count < Q98_MANY) {
        q98_err("e", error);
    }
    probe_u32("closed", closed);
    probe_end();
}

static void q98_make_phase(void)
{
    DWORD index;

    q98_phase("make");
    for (index = 0; index < sizeof(q98_makes) / sizeof(q98_makes[0]); index++) {
        q98_make_case(&q98_makes[index]);
    }
    q98_make_many();
}

/* After a close, the handle asked again: a second close, a wait and FindNext. */
static void q98_close_after(HANDLE handle, BOOL (WINAPI *second)(HANDLE))
{
    BOOL again;
    DWORD again_error;
    DWORD waited;
    DWORD waited_error;
    BOOL next;
    DWORD next_error;

    q98_arm();
    again = second(handle);
    again_error = GetLastError();
    q98_arm();
    waited = WaitForSingleObject(handle, 0);
    waited_error = GetLastError();
    q98_arm();
    next = q98_find_next(handle);
    next_error = GetLastError();
    probe_u32("r2", (DWORD) again);
    q98_err("e2", again_error);
    probe_s32("w", (long) waited);
    q98_err("ew", waited_error);
    probe_u32("n", (DWORD) next);
    q98_err("en", next_error);
}

static void q98_close_phase(void)
{
    HANDLE handle;
    HANDLE copy = NULL;
    HANDLE event;
    BOOL closed;
    DWORD error;
    long firsts[2];
    HANDLE both[2];
    char firsts_text[16];

    q98_phase("close");

    handle = q98_watch(Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    q98_arm();
    closed = handle != NULL ? q98_find_close(handle) : FALSE;
    error = GetLastError();
    probe_start("cl");
    probe_str("c", "fcn");
    probe_u32("r1", (DWORD) closed);
    q98_err("e1", error);
    q98_close_after(handle, q98_find_close);
    probe_end();

    handle = q98_watch(Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    q98_arm();
    closed = handle != NULL ? CloseHandle(handle) : FALSE;
    error = GetLastError();
    probe_start("cl");
    probe_str("c", "ch");
    probe_u32("r1", (DWORD) closed);
    q98_err("e1", error);
    q98_close_after(handle, q98_find_close);
    probe_end();

    /* FindClose names a search, not a change: what it does with one, then the right close. */
    handle = q98_watch(Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    q98_arm();
    closed = handle != NULL ? FindClose(handle) : FALSE;
    error = GetLastError();
    probe_start("cl");
    probe_str("c", "fc");
    probe_u32("r1", (DWORD) closed);
    q98_err("e1", error);
    q98_close_after(handle, q98_find_close);
    probe_end();

    event = CreateEventA(NULL, TRUE, FALSE, NULL);
    q98_arm();
    closed = q98_find_next(event);
    error = GetLastError();
    probe_start("cl");
    probe_str("c", "nextev");
    probe_u32("r1", (DWORD) closed);
    q98_err("e1", error);
    probe_end();
    q98_arm();
    closed = q98_find_close(event);
    error = GetLastError();
    probe_start("cl");
    probe_str("c", "fcnev");
    probe_u32("r1", (DWORD) closed);
    q98_err("e1", error);
    q98_close_after(event, CloseHandle);
    probe_end();

    q98_arm();
    closed = q98_find_close(INVALID_HANDLE_VALUE);
    error = GetLastError();
    probe_start("cl");
    probe_str("c", "inv");
    probe_u32("r1", (DWORD) closed);
    q98_err("e1", error);
    q98_arm();
    closed = q98_find_close(NULL);
    error = GetLastError();
    probe_u32("r2", (DWORD) closed);
    q98_err("e2", error);
    q98_arm();
    closed = q98_find_next(INVALID_HANDLE_VALUE);
    error = GetLastError();
    probe_u32("n", (DWORD) closed);
    q98_err("en", error);
    probe_end();

    if (q98_duplicate == NULL) {
        q98_absent("DuplicateHandle");
        return;
    }
    handle = q98_watch(Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    q98_arm();
    closed = handle != NULL && q98_duplicate(GetCurrentProcess(), handle, GetCurrentProcess(),
                                             &copy, 0, FALSE, DUPLICATE_SAME_ACCESS);
    error = GetLastError();
    probe_start("cl");
    probe_str("c", "dup");
    probe_u32("r1", (DWORD) closed);
    q98_err("e1", error);
    if (closed) {
        both[0] = handle;
        both[1] = copy;
        q98_join(q98_path, Q98_WORK, "DUP.TXT");
        q98_make_file(q98_path, 0);
        q98_poll(both, 2, firsts, Q98_SHORT_POLLS);
        q98_firsts_text(firsts_text, both, firsts, 2);
        probe_str("t", firsts_text);
        probe_u32("cc", (DWORD) CloseHandle(copy));
    }
    probe_u32("ch", (DWORD) (handle != NULL && q98_find_close(handle)));
    probe_end();
}

/* ---- Q98WAIT: the matrix, the single cells, the subtree and D: --------------------------- */

static void q98_matrix(char letter)
{
    HANDLE handles[8];
    char round[2];
    DWORD made = 0;
    DWORD error = Q98_SENTINEL;
    DWORD index;

    round[0] = (char) (letter - 'A' + 'a');
    round[1] = '\0';
    for (index = 0; index < 8; index++) {
        q98_arm();
        handles[index] = q98_watch(Q98_WORK, FALSE, q98_bits[index]);
        if (handles[index] != NULL) {
            made |= 1UL << index;
        } else if (error == Q98_SENTINEL) {
            error = GetLastError();
        }
    }
    probe_start("mxh");
    probe_str("r", round);
    probe_hex("made", made);
    q98_err("e", error);
    probe_end();
    q98_window_ms = 0;
    q98_window_polls = 0;
    for (index = 0; index < sizeof(q98_ops) / sizeof(q98_ops[0]); index++) {
        q98_op_line("mx", round, &q98_ops[index], letter, handles, 8);
    }
    probe_start("mxw");
    probe_str("r", round);
    probe_u32("ms", q98_ms(q98_window_ms));
    probe_u32("polls", q98_window_polls);
    probe_end();
    q98_handles_close(handles, 8, "mxc", round);
}

static void q98_single_phase(void)
{
    HANDLE handle[1];
    DWORD index;

    q98_phase("single");
    for (index = 0; index < 6; index++) {
        handle[0] = q98_watch(Q98_WORK, FALSE, q98_single_bits[index]);
        q98_op_line("sg", NULL, &q98_singles[index], 'A', handle, 1);
        if (handle[0] != NULL) {
            q98_find_close(handle[0]);
        }
    }
}

static void q98_subtree_phase(void)
{
    HANDLE handles[3];
    DWORD index;

    q98_phase("subtree");
    handles[0] = q98_watch(Q98_WORK, FALSE, Q98_KNOWN_BITS & 0x1F);
    handles[1] = q98_watch(Q98_WORK, TRUE, Q98_KNOWN_BITS & 0x1F);
    q98_join(q98_path, Q98_WORK, "SUB");
    handles[2] = q98_watch(q98_path, FALSE, Q98_KNOWN_BITS & 0x1F);
    probe_start("sth");
    probe_hex("made", (handles[0] != NULL ? 1UL : 0) | (handles[1] != NULL ? 2UL : 0) |
                          (handles[2] != NULL ? 4UL : 0));
    probe_end();
    for (index = 0; index < sizeof(q98_subtree_ops) / sizeof(q98_subtree_ops[0]); index++) {
        q98_op_line("st", NULL, &q98_subtree_ops[index], 'A', handles, 3);
    }
    q98_handles_close(handles, 3, "stc", "all");
}

static void q98_drive_phase(void)
{
    HANDLE handles[4];
    DWORD index;

    q98_phase("drive");
    if (q98_drive == 0) {
        probe_start("dv");
        probe_str("skip", "nodrive");
        probe_end();
        return;
    }
    handles[0] = q98_watch(q98_drive_work, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    handles[1] = q98_watch(q98_drive_work, FALSE,
                           FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE);
    handles[2] = q98_watch(q98_drive_root, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    handles[3] = q98_watch(q98_drive_root, TRUE, Q98_KNOWN_BITS & 0x1F);
    probe_start("dvh");
    probe_hex("made", (handles[0] != NULL ? 1UL : 0) | (handles[1] != NULL ? 2UL : 0) |
                          (handles[2] != NULL ? 4UL : 0) | (handles[3] != NULL ? 8UL : 0));
    probe_end();
    for (index = 0; index < sizeof(q98_drive_ops) / sizeof(q98_drive_ops[0]); index++) {
        q98_op_line("dv", NULL, &q98_drive_ops[index], 'A', handles, 4);
    }
    q98_handles_close(handles, 4, "dvc", "all");
}

/* ---- Q98WAIT: a child's change and coalescing ------------------------------------------- */

static void q98_kid_phase(void)
{
    PROCESS_INFORMATION process;
    HANDLE handles[3];
    long firsts[3];
    char firsts_text[16];
    DWORD before = 0;
    DWORD hit = 0;
    DWORD code = 0;
    DWORD start;
    BOOL spawned;
    int killed = 0;

    q98_phase("kid");
    handles[0] = q98_watch(Q98_WORK, FALSE, Q98_KNOWN_BITS & 0x1F);
    handles[1] = q98_watch(Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    handles[2] = q98_watch(Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_LAST_WRITE);
    q98_settle(handles, 3);
    spawned = q98_spawn(Q98_KID_FILE, &process);
    if (spawned) {
        start = GetTickCount();
        while (WaitForSingleObject(process.hProcess, 10) != WAIT_OBJECT_0) {
            before |= q98_signalled(handles, 3);
            if (GetTickCount() - start >= Q98_KID_MS) {
                break;
            }
        }
        code = q98_kid_finish(&process, 100, &killed);
        hit = q98_poll(handles, 3, firsts, Q98_POLLS);
    } else {
        firsts[0] = firsts[1] = firsts[2] = -1;
    }
    q98_firsts_text(firsts_text, handles, firsts, 3);
    probe_start("kd");
    probe_u32("spawned", (DWORD) spawned);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_hex("during", before);
    probe_hex("hit", hit);
    probe_str("t", firsts_text);
    probe_end();
    q98_handles_close(handles, 3, "kdc", "all");
}

/* Makes a file of the work folder by name, as a change. */
static void q98_touch(const char *name)
{
    q98_join(q98_path, Q98_WORK, name);
    q98_make_file(q98_path, 0);
}

static void q98_coalesce_phase(void)
{
    HANDLE handle[1];
    long firsts[1];
    long first;
    DWORD signals = 0;
    DWORD next_ok = 1;
    DWORD cycle;
    BOOL next;
    DWORD error;

    q98_phase("coalesce");

    handle[0] = q98_watch(Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    q98_settle(handle, 1);
    q98_touch("C1.TXT");
    q98_touch("C2.TXT");
    q98_touch("C3.TXT");
    q98_touch("C4.TXT");
    q98_touch("C5.TXT");
    for (cycle = 0; cycle < 8 && handle[0] != NULL; cycle++) {
        if (q98_poll(handle, 1, firsts, Q98_SHORT_POLLS) == 0) {
            break;
        }
        signals++;
        if (!q98_find_next(handle[0])) {
            next_ok = 0;
        }
    }
    probe_start("co");
    probe_str("c", "five");
    probe_u32("n", signals);
    probe_u32("fn", next_ok);
    probe_end();
    if (handle[0] != NULL) {
        q98_find_close(handle[0]);
    }

    /* A change made while the handle is still signalled, then FindNext. */
    handle[0] = q98_watch(Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    q98_settle(handle, 1);
    q98_touch("D1.TXT");
    q98_poll(handle, 1, firsts, Q98_POLLS);
    first = firsts[0];
    q98_touch("D2.TXT");
    next = handle[0] != NULL && q98_find_next(handle[0]);
    q98_poll(handle, 1, firsts, Q98_SHORT_POLLS);
    probe_start("co");
    probe_str("c", "during");
    probe_s32("t1", first);
    probe_u32("fn", (DWORD) next);
    probe_s32("t2", firsts[0]);
    probe_end();
    if (handle[0] != NULL) {
        q98_find_close(handle[0]);
    }

    /* FindNext on a handle never signalled, then a change. */
    handle[0] = q98_watch(Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    Sleep(Q98_SETTLE_MS);
    q98_arm();
    next = handle[0] != NULL && q98_find_next(handle[0]);
    error = GetLastError();
    q98_poll(handle, 1, firsts, 5);
    first = firsts[0];
    q98_touch("E1.TXT");
    q98_poll(handle, 1, firsts, Q98_POLLS);
    probe_start("co");
    probe_str("c", "early");
    probe_u32("fn", (DWORD) next);
    q98_err("e", error);
    probe_s32("t0", first);
    probe_s32("t1", firsts[0]);
    probe_end();
    if (handle[0] != NULL) {
        q98_find_close(handle[0]);
    }

    /* A change made just before the handle. */
    q98_touch("B1.TXT");
    handle[0] = q98_watch(Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    q98_poll(handle, 1, firsts, Q98_SHORT_POLLS);
    probe_start("co");
    probe_str("c", "before");
    probe_s32("t", firsts[0]);
    probe_end();
    if (handle[0] != NULL) {
        q98_find_close(handle[0]);
    }

    /* A file made and deleted at once: no name is left changed. */
    handle[0] = q98_watch(Q98_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    q98_settle(handle, 1);
    q98_touch("P1.TXT");
    q98_unfile(q98_path);
    q98_poll(handle, 1, firsts, Q98_POLLS);
    probe_start("co");
    probe_str("c", "pair");
    probe_s32("t", firsts[0]);
    probe_end();
    if (handle[0] != NULL) {
        q98_find_close(handle[0]);
    }
}

static void q98_notify(void)
{
    if (q98_find_first == NULL || q98_find_next == NULL || q98_find_close == NULL) {
        q98_absent("FindFirstChangeNotificationA");
        return;
    }
    q98_seek_drives();
    q98_notify_setup();
    q98_make_phase();
    if (!q98_too_late("close")) {
        q98_close_phase();
    }
    if (!q98_too_late("matrix")) {
        q98_phase("matrix");
        q98_matrix('A');
    }
    if (!q98_too_late("matrix2")) {
        q98_phase("matrix2");
        q98_matrix('B');
    }
    if (!q98_too_late("single")) {
        q98_single_phase();
    }
    if (!q98_too_late("subtree")) {
        q98_subtree_phase();
    }
    if (!q98_too_late("drive")) {
        q98_drive_phase();
    }
    if (!q98_too_late("kid")) {
        q98_kid_phase();
    }
    if (!q98_too_late("coalesce")) {
        q98_coalesce_phase();
    }
    q98_phase("clean");
    q98_notify_cleanup();
}

/* ---- Q98WAIT2: WaitForMultipleObjects ------------------------------------------------------ */

static void q98_wm_case(const char *c, DWORD count, const HANDLE *handles, BOOL all, DWORD ms)
{
    DWORD start;
    DWORD answer;
    DWORD spent;
    DWORD error;

    q98_arm();
    start = q98_now();
    answer = q98_wait_many(count, handles, all, ms);
    spent = q98_now() - start;
    error = GetLastError();
    probe_start("wm");
    probe_str("c", c);
    probe_s32("r", (long) answer);
    q98_err("e", error);
    probe_u32("el", q98_ms(spent));
    probe_end();
}

/* Which of @p handles are signalled now: a wait of 0 each, which takes an auto-reset one. */
static void q98_states(const char *c, const HANDLE *handles, DWORD count)
{
    char text[8];
    DWORD index;

    for (index = 0; index < count && index + 1 < sizeof(text); index++) {
        text[index] = WaitForSingleObject(handles[index], 0) == WAIT_OBJECT_0 ? '1' : '0';
    }
    text[index] = '\0';
    probe_start("wms");
    probe_str("c", c);
    probe_str("s", text);
    probe_end();
}

static void q98_events_reset(DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        ResetEvent(q98_events[index]);
    }
}

static DWORD WINAPI q98_sleeper(LPVOID parameter)
{
    Sleep((DWORD) parameter);
    return 0x98;
}

/* Waits for the hold event, at most 3 s, so that the thread ends by itself. */
static DWORD WINAPI q98_holder(LPVOID parameter)
{
    WaitForSingleObject((HANDLE) parameter, 3000);
    return 0x99;
}

/*
 * Takes the mutex and leaves it abandoned: at once, or once told to go
 * (parameter nonzero). It never releases it.
 */
static DWORD WINAPI q98_mutex_owner(LPVOID parameter)
{
    q98_owner_took = WaitForSingleObject(q98_owner_mutex, 1000);
    SetEvent(q98_owner_ready);
    if (parameter != NULL) {
        WaitForSingleObject(q98_owner_go, 3000);
    }
    return 0;
}

/* A thread takes @p mutex and ends holding it; @p hold keeps it until q98_owner_go. */
static HANDLE q98_mutex_thread(HANDLE mutex, int hold)
{
    HANDLE thread;
    DWORD id;

    q98_owner_mutex = mutex;
    q98_owner_took = 0xFFFFFFFFUL;
    ResetEvent(q98_owner_ready);
    ResetEvent(q98_owner_go);
    thread = CreateThread(NULL, 0, q98_mutex_owner, hold ? (LPVOID) 1 : NULL, 0, &id);
    WaitForSingleObject(q98_owner_ready, 2000);
    return thread;
}

/* ReleaseMutex @p times; "took" is what the other thread's wait answered, if one took it. */
static void q98_release_lines(const char *c, HANDLE mutex, DWORD times, int threaded)
{
    char key[4];
    DWORD index;
    BOOL released;
    DWORD error;

    probe_start("mr");
    probe_str("c", c);
    if (threaded) {
        probe_s32("took", (long) q98_owner_took);
    }
    for (index = 0; index < times; index++) {
        q98_arm();
        released = q98_free_mutex(mutex);
        error = GetLastError();
        key[0] = 'r';
        key[1] = (char) ('1' + index);
        key[2] = '\0';
        probe_u32(key, (DWORD) released);
        if (!released) {
            key[0] = 'e';
            q98_err(key, error);
        }
    }
    probe_end();
}

static void q98_mutex_cases(void)
{
    HANDLE list[2];
    HANDLE mutex;
    HANDLE thread;

    if (q98_make_mutex == NULL || q98_free_mutex == NULL) {
        q98_absent("CreateMutexA");
        return;
    }
    q98_owner_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    q98_owner_go = CreateEventA(NULL, TRUE, FALSE, NULL);
    ResetEvent(q98_events[0]);

    mutex = q98_make_mutex(NULL, FALSE, NULL);
    q98_wm_case("mtx_free", 1, &mutex, FALSE, 100);
    q98_release_lines("free", mutex, 2, 0);
    CloseHandle(mutex);

    mutex = q98_make_mutex(NULL, TRUE, NULL);
    q98_wm_case("mtx_own", 1, &mutex, FALSE, 100);
    q98_release_lines("own", mutex, 3, 0);
    CloseHandle(mutex);

    /* Held by another thread, then abandoned by it. */
    mutex = q98_make_mutex(NULL, FALSE, NULL);
    thread = q98_mutex_thread(mutex, 1);
    list[0] = q98_events[0];
    list[1] = mutex;
    q98_wm_case("mtx_held", 2, list, FALSE, 100);
    SetEvent(q98_owner_go);
    WaitForSingleObject(thread, 2000);
    CloseHandle(thread);
    q98_wm_case("mtx_aband", 2, list, FALSE, 100);
    q98_wm_case("mtx_again", 1, &mutex, FALSE, 100);
    q98_release_lines("aband", mutex, 3, 1);
    CloseHandle(mutex);

    /* Abandoned at index 0, and abandoned under a wait for all. */
    mutex = q98_make_mutex(NULL, FALSE, NULL);
    thread = q98_mutex_thread(mutex, 0);
    WaitForSingleObject(thread, 2000);
    CloseHandle(thread);
    list[0] = mutex;
    list[1] = q98_events[0];
    q98_wm_case("mtx_ab0", 2, list, FALSE, 100);
    q98_release_lines("ab0", mutex, 2, 1);
    CloseHandle(mutex);

    mutex = q98_make_mutex(NULL, FALSE, NULL);
    thread = q98_mutex_thread(mutex, 0);
    WaitForSingleObject(thread, 2000);
    CloseHandle(thread);
    SetEvent(q98_events[0]);
    list[0] = q98_events[0];
    list[1] = mutex;
    q98_wm_case("mtx_aball", 2, list, TRUE, 100);
    q98_release_lines("aball", mutex, 2, 1);
    CloseHandle(mutex);
    ResetEvent(q98_events[0]);

    CloseHandle(q98_owner_ready);
    CloseHandle(q98_owner_go);
}

static void q98_semaphore_cases(void)
{
    HANDLE semaphore;
    HANDLE list[2];
    LONG previous;
    BOOL released;
    DWORD error;
    DWORD left = 0;

    if (q98_make_semaphore == NULL || q98_free_semaphore == NULL) {
        q98_absent("CreateSemaphoreA");
        return;
    }
    semaphore = q98_make_semaphore(NULL, 0, 2, NULL);
    q98_wm_case("sem0", 1, &semaphore, FALSE, 100);
    previous = -7;
    q98_arm();
    released = q98_free_semaphore(semaphore, 1, &previous);
    error = GetLastError();
    probe_start("sr");
    probe_str("c", "rel1");
    probe_u32("r", (DWORD) released);
    q98_err("e", error);
    probe_s32("prev", previous);
    probe_end();
    q98_wm_case("sem1", 1, &semaphore, FALSE, 100);
    q98_wm_case("sem1b", 1, &semaphore, FALSE, 100);
    previous = -7;
    released = q98_free_semaphore(semaphore, 2, &previous);
    probe_start("sr");
    probe_str("c", "rel2");
    probe_u32("r", (DWORD) released);
    probe_s32("prev", previous);
    previous = -7;
    q98_arm();
    released = q98_free_semaphore(semaphore, 1, &previous);
    error = GetLastError();
    probe_u32("r3", (DWORD) released);
    q98_err("e3", error);
    probe_s32("prev3", previous);
    probe_end();
    SetEvent(q98_events[0]);
    list[0] = semaphore;
    list[1] = q98_events[0];
    q98_wm_case("sem_all", 2, list, TRUE, 100);
    while (left < 4 && WaitForSingleObject(semaphore, 0) == WAIT_OBJECT_0) {
        left++;
    }
    probe_start("sr");
    probe_str("c", "left");
    probe_u32("n", left);
    probe_end();
    ResetEvent(q98_events[0]);
    CloseHandle(semaphore);
}

static void q98_thread_cases(void)
{
    HANDLE thread;
    HANDLE hold = CreateEventA(NULL, TRUE, FALSE, NULL);
    DWORD id;
    DWORD code = 0;

    thread = CreateThread(NULL, 0, q98_sleeper, (LPVOID) 200, 0, &id);
    q98_wm_case("thr_end", 1, &thread, FALSE, 2000);
    GetExitCodeThread(thread, &code);
    probe_start("tc");
    probe_hex("code", code);
    probe_end();
    CloseHandle(thread);

    thread = CreateThread(NULL, 0, q98_holder, (LPVOID) hold, 0, &id);
    q98_wm_case("thr_run", 1, &thread, FALSE, 100);
    SetEvent(hold);
    q98_wm_case("thr_go", 1, &thread, FALSE, 2000);
    CloseHandle(thread);
    CloseHandle(hold);
}

static void q98_process_cases(void)
{
    PROCESS_INFORMATION process;
    HANDLE list[3];
    HANDLE hold;
    HANDLE thread;
    DWORD code;
    DWORD id;
    int killed;

    ResetEvent(q98_events[0]);
    if (q98_spawn(Q98_KID_SHORT, &process)) {
        list[0] = process.hProcess;
        list[1] = q98_events[0];
        q98_wm_case("proc_end", 2, list, FALSE, 3000);
        q98_wm_case("proc_thr", 1, &process.hThread, FALSE, 1000);
        code = q98_kid_finish(&process, 1000, &killed);
        probe_start("pc");
        probe_hex("code", code);
        probe_u32("killed", (DWORD) killed);
        probe_end();
    } else {
        q98_absent("spawn");
    }

    hold = CreateEventA(NULL, TRUE, FALSE, Q98_HOLD_NAME);
    thread = CreateThread(NULL, 0, q98_holder, (LPVOID) hold, 0, &id);
    if (q98_spawn(Q98_KID_HOLD, &process)) {
        SetEvent(q98_events[0]);
        list[0] = process.hProcess;
        list[1] = thread;
        list[2] = q98_events[0];
        q98_wm_case("mixed", 3, list, FALSE, 100);
        q98_wm_case("mixed_run", 2, list, FALSE, 100);
        SetEvent(hold);
        q98_wm_case("mixed_all", 2, list, TRUE, 3000);
        code = q98_kid_finish(&process, 1000, &killed);
        probe_start("pc");
        probe_hex("code", code);
        probe_u32("killed", (DWORD) killed);
        probe_end();
    } else {
        SetEvent(hold);
    }
    WaitForSingleObject(thread, 3000);
    CloseHandle(thread);
    CloseHandle(hold);
    ResetEvent(q98_events[0]);
}

static void q98_change_case(void)
{
    HANDLE list[2];
    DWORD left;

    if (q98_find_first == NULL) {
        q98_absent("FindFirstChangeNotificationA");
        return;
    }
    q98_remove_tree(Q98_WAIT_WORK, 0);
    CreateDirectoryA(Q98_TMP, NULL);
    CreateDirectoryA(Q98_WAIT_WORK, NULL);
    list[0] = q98_events[0];
    list[1] = q98_watch(Q98_WAIT_WORK, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
    if (list[1] == NULL) {
        q98_absent("change handle");
        q98_remove_tree(Q98_WAIT_WORK, 0);
        return;
    }
    ResetEvent(q98_events[0]);
    q98_wm_case("chg_none", 2, list, FALSE, 100);
    q98_join(q98_path, Q98_WAIT_WORK, "X.TXT");
    q98_make_file(q98_path, 0);
    q98_wm_case("chg_hit", 2, list, FALSE, 500);
    q98_find_next(list[1]);
    q98_wm_case("chg_next", 2, list, FALSE, 100);
    q98_find_close(list[1]);
    SetCurrentDirectoryA(q98_start_folder);
    left = q98_remove_tree(Q98_WAIT_WORK, 0);
    probe_start("chc");
    probe_u32("left", left);
    probe_u32("restored", (DWORD) (left == 0));
    probe_end();
}

static void q98_wfmo_phase(void)
{
    HANDLE autos[3];
    HANDLE list[2];
    HANDLE closed;
    HANDLE copy = NULL;
    DWORD index;

    q98_phase("wfmo");
    for (index = 0; index < 3; index++) {
        autos[index] = CreateEventA(NULL, FALSE, FALSE, NULL);
    }

    q98_wm_case("any_none", 3, q98_events, FALSE, 100);
    SetEvent(q98_events[1]);
    q98_wm_case("any_1", 3, q98_events, FALSE, 100);
    SetEvent(q98_events[2]);
    q98_wm_case("any_12", 3, q98_events, FALSE, 100);
    SetEvent(q98_events[0]);
    q98_wm_case("any_all", 3, q98_events, FALSE, 100);
    ResetEvent(q98_events[1]);
    q98_wm_case("all_02", 3, q98_events, TRUE, 100);
    SetEvent(q98_events[1]);
    q98_wm_case("all_3", 3, q98_events, TRUE, 100);
    q98_events_reset(3);

    /* What each wait takes from auto-reset events. */
    SetEvent(autos[0]);
    SetEvent(autos[2]);
    q98_wm_case("auto_all2", 3, autos, TRUE, 100);
    q98_states("auto_all2", autos, 3);
    SetEvent(autos[0]);
    SetEvent(autos[1]);
    q98_wm_case("auto_any", 3, autos, FALSE, 100);
    q98_states("auto_any", autos, 3);
    SetEvent(autos[0]);
    SetEvent(autos[1]);
    SetEvent(autos[2]);
    q98_wm_case("auto_all3", 3, autos, TRUE, 100);
    q98_states("auto_all3", autos, 3);

    /* Counts. */
    q98_wm_case("n0_any", 0, q98_events, FALSE, 100);
    q98_wm_case("n0_all", 0, q98_events, TRUE, 100);
    q98_wm_case("n0_null", 0, NULL, FALSE, 100);
    SetEvent(q98_events[63]);
    q98_wm_case("n64_any", 64, q98_events, FALSE, 100);
    for (index = 0; index < 64; index++) {
        SetEvent(q98_events[index]);
    }
    q98_wm_case("n64_all", 64, q98_events, TRUE, 100);
    q98_wm_case("n65", 65, q98_events, FALSE, 100);
    q98_events_reset(Q98_EVENTS);

    /* Handles that name nothing, or something else. */
    list[0] = q98_events[0];
    list[1] = (HANDLE) 0x12345678UL;
    q98_wm_case("bad", 2, list, FALSE, 100);
    list[1] = NULL;
    q98_wm_case("null", 2, list, FALSE, 100);
    list[1] = INVALID_HANDLE_VALUE;
    q98_wm_case("minus1", 2, list, FALSE, 100);
    list[1] = GetCurrentProcess();
    q98_wm_case("self", 2, list, FALSE, 100);
    list[1] = GetCurrentThread();
    q98_wm_case("selfthr", 2, list, FALSE, 100);
    closed = CreateEventA(NULL, TRUE, TRUE, NULL);
    CloseHandle(closed);
    list[1] = closed;
    q98_wm_case("closed", 2, list, FALSE, 100);
    SetEvent(q98_events[0]);
    list[1] = (HANDLE) 0x12345678UL;
    q98_wm_case("set_bad", 2, list, FALSE, 100);
    list[0] = (HANDLE) 0x12345678UL;
    list[1] = q98_events[0];
    q98_wm_case("bad_set", 2, list, FALSE, 100);

    /* One object named twice, by one handle and by two. */
    list[0] = q98_events[0];
    list[1] = q98_events[0];
    q98_wm_case("dup_any", 2, list, FALSE, 100);
    q98_wm_case("dup_all", 2, list, TRUE, 100);
    if (q98_duplicate != NULL &&
        q98_duplicate(GetCurrentProcess(), q98_events[0], GetCurrentProcess(), &copy, 0, FALSE,
                      DUPLICATE_SAME_ACCESS)) {
        list[1] = copy;
        q98_wm_case("dupx_any", 2, list, FALSE, 100);
        q98_wm_case("dupx_all", 2, list, TRUE, 100);
        CloseHandle(copy);
    } else {
        q98_absent("DuplicateHandle");
    }
    ResetEvent(q98_events[0]);

    if (!q98_too_late("mutex")) {
        q98_mutex_cases();
    }
    if (!q98_too_late("semaphore")) {
        q98_semaphore_cases();
    }
    if (!q98_too_late("thread")) {
        q98_thread_cases();
    }
    if (!q98_too_late("process")) {
        q98_process_cases();
    }
    if (!q98_too_late("change")) {
        q98_change_case();
    }

    /* Timeouts, the longer ones twice. */
    q98_wm_case("t0", 1, q98_events, FALSE, 0);
    q98_wm_case("t100a", 1, q98_events, FALSE, 100);
    q98_wm_case("t100b", 1, q98_events, FALSE, 100);
    q98_wm_case("t300a", 1, q98_events, FALSE, 300);
    q98_wm_case("t300b", 1, q98_events, FALSE, 300);

    for (index = 0; index < 3; index++) {
        CloseHandle(autos[index]);
    }
}

/* ---- Q98WAIT2: MsgWaitForMultipleObjects -------------------------------------------------- */

static LRESULT CALLBACK q98_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    PAINTSTRUCT paint;

    if (q98_in_wait) {
        if (q98_dispatched == 0) {
            q98_dispatched_first = message;
        }
        q98_dispatched++;
    }
    if (message == WM_PAINT) {
        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        return 0;
    }
    if (message == Q98_POSTED || message == Q98_POSTED_LATE || message == Q98_SENT) {
        return 0x98;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* The second thread: one job per go, recorded, never printed. */
static DWORD WINAPI q98_job_runner(LPVOID parameter)
{
    (void) parameter;
    while (!q98_job_quit) {
        if (WaitForSingleObject(q98_job_go, 200) != WAIT_OBJECT_0 || q98_job_quit) {
            continue;
        }
        Sleep(q98_job.delay);
        q98_job.front = (DWORD) probe_in_front();
        switch (q98_job.kind) {
        case Q98_JOB_POST:
            q98_job.acted = (DWORD) PostMessageA(q98_job.window, Q98_POSTED_LATE, 0, 0);
            break;
        case Q98_JOB_SEND:
            q98_job.acted = (DWORD) SendMessageA(q98_job.window, Q98_SENT, 0, 0);
            break;
        case Q98_JOB_KEY:
            if (q98_job.front) {
                keybd_event('Q', 0x10, 0, 0);
                keybd_event('Q', 0x10, KEYEVENTF_KEYUP, 0);
                q98_job.acted = 1;
            }
            break;
        case Q98_JOB_MOVE:
            mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE,
                        ((DWORD) q98_job.x * 65536 + 32768) / 640,
                        ((DWORD) q98_job.y * 65536 + 32768) / 480, 0, 0);
            q98_job.acted = 1;
            break;
        case Q98_JOB_CLICK:
            if (q98_job.front) {
                mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
                mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
                q98_job.acted = 1;
            }
            break;
        case Q98_JOB_SET:
            q98_job.acted = (DWORD) SetEvent(q98_job.event);
            break;
        default:
            break;
        }
        SetEvent(q98_job_done);
    }
    return 0;
}

static void q98_job_start(DWORD kind, DWORD delay, long x, long y)
{
    q98_job.kind = kind;
    q98_job.delay = delay;
    q98_job.window = q98_window;
    q98_job.event = q98_events[0];
    q98_job.x = x;
    q98_job.y = y;
    q98_job.front = 0;
    q98_job.acted = 0;
    ResetEvent(q98_job_done);
    SetEvent(q98_job_go);
}

/* Messages dispatched until the job is done, so that a send it made can return. */
static void q98_job_finish(void)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        if (WaitForSingleObject(q98_job_done, 10) == WAIT_OBJECT_0 ||
            GetTickCount() - start >= Q98_JOB_MS) {
            break;
        }
    }
}

static DWORD q98_drain(void)
{
    MSG message;
    DWORD count = 0;

    while (count < Q98_DRAIN_CAP && PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
        count++;
    }
    return count;
}

static void q98_window_center(long *x, long *y)
{
    RECT client;
    POINT point;

    GetClientRect(q98_window, &client);
    point.x = (client.left + client.right) / 2;
    point.y = (client.top + client.bottom) / 2;
    ClientToScreen(q98_window, &point);
    *x = point.x;
    *y = point.y;
}

/* WindowFromPoint sends WM_NCHITTEST, which this thread answers itself here. */
static int q98_under(long x, long y)
{
    POINT point;

    point.x = x;
    point.y = y;
    return WindowFromPoint(point) == q98_window;
}

static void q98_msg_case(const Q98MsgCase *item)
{
    MSG message;
    DWORD start;
    DWORD answer;
    DWORD spent;
    DWORD error;
    DWORD status = 0xFFFFFFFFUL;
    long x = 0;
    long y = 0;
    int job = item->job != Q98_JOB_NONE;

    KillTimer(q98_window, 1);
    q98_drain();
    ResetEvent(q98_events[0]);
    if (item->event_set) {
        SetEvent(q98_events[0]);
    }
    if (item->job == Q98_JOB_KEY || item->job == Q98_JOB_CLICK || item->before == Q98_PRE_KEY ||
        item->before == Q98_PRE_KEY_PEEK) {
        SetForegroundWindow(q98_window);
        q98_drain();
    }
    if (item->job == Q98_JOB_MOVE || item->job == Q98_JOB_CLICK) {
        q98_window_center(&x, &y);
        probe_in_move(x, y);
        Sleep(30);
        q98_drain();
        if (item->job == Q98_JOB_MOVE) {
            x += 3;
            y += 2;
        } else if (!q98_under(x, y)) {
            probe_start("inmiss");
            probe_str("c", item->label);
            probe_end();
            return;
        }
    }
    switch (item->before) {
    case Q98_PRE_POST:
        PostMessageA(q98_window, Q98_POSTED, 0, 0);
        break;
    case Q98_PRE_POST_PEEK:
        PostMessageA(q98_window, Q98_POSTED, 0, 0);
        PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE);
        break;
    case Q98_PRE_POST_TAKE:
        PostMessageA(q98_window, Q98_POSTED, 0, 0);
        PostMessageA(q98_window, Q98_POSTED, 1, 0);
        PeekMessageA(&message, NULL, 0, 0, PM_REMOVE);
        break;
    case Q98_PRE_KEY:
    case Q98_PRE_KEY_PEEK:
        probe_in_key('Q');
        Sleep(50);
        if (item->before == Q98_PRE_KEY_PEEK) {
            PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE);
        }
        break;
    case Q98_PRE_TIMER:
        SetTimer(q98_window, 1, 60, NULL);
        break;
    case Q98_PRE_PAINT:
        InvalidateRect(q98_window, NULL, FALSE);
        break;
    case Q98_PRE_SEND:
        q98_job_start(Q98_JOB_SEND, 0, 0, 0);
        job = 1;
        Sleep(100);
        break;
    default:
        break;
    }
    if (item->job != Q98_JOB_NONE) {
        q98_job_start(item->job, Q98_JOB_DELAY, x, y);
    }
    q98_dispatched = 0;
    q98_dispatched_first = 0;
    q98_arm();
    start = q98_now();
    q98_in_wait = 1;
    answer = q98_msg_wait(item->count, q98_events, item->all, item->ms, item->mask);
    q98_in_wait = 0;
    spent = q98_now() - start;
    error = GetLastError();
    if (q98_queue_status != NULL) {
        status = q98_queue_status(QS_ALLINPUT);
    }
    if (job) {
        q98_job_finish();
    }
    KillTimer(q98_window, 1);
    probe_start("mw");
    probe_str("c", item->label);
    probe_s32("r", (long) answer);
    q98_err("e", error);
    probe_u32("el", q98_ms(spent));
    probe_hex("qs", status);
    probe_u32("d", q98_dispatched);
    if (q98_dispatched != 0) {
        probe_hex("dm", q98_dispatched_first);
    }
    if (job) {
        probe_u32("fg", q98_job.front);
        probe_u32("act", q98_job.acted);
    }
    probe_end();
    q98_drain();
}

/* An auto-reset event: does the wait take it? */
static void q98_msg_auto(void)
{
    HANDLE automatic;
    DWORD answer;
    DWORD error;
    char text[2];

    q98_drain();
    automatic = CreateEventA(NULL, FALSE, TRUE, NULL);
    q98_arm();
    answer = q98_msg_wait(1, &automatic, FALSE, 100, QS_ALLINPUT);
    error = GetLastError();
    text[0] = WaitForSingleObject(automatic, 0) == WAIT_OBJECT_0 ? '1' : '0';
    text[1] = '\0';
    probe_start("mw");
    probe_str("c", "mauto");
    probe_s32("r", (long) answer);
    q98_err("e", error);
    probe_str("left", text);
    probe_end();
    CloseHandle(automatic);
}

static void q98_msg_count_line(const char *c, DWORD count, HANDLE *handles)
{
    DWORD start;
    DWORD answer;
    DWORD error;

    q98_arm();
    start = q98_now();
    answer = q98_msg_wait(count, handles, FALSE, 100, QS_ALLINPUT);
    error = GetLastError();
    probe_start("mw");
    probe_str("c", c);
    probe_s32("r", (long) answer);
    q98_err("e", error);
    probe_u32("el", q98_ms(q98_now() - start));
    probe_end();
}

/*
 * The child that asks for 63, 64 and 65 handles (the 63rd set), a bad one and
 * one named twice; it writes its own lines while the parent waits.
 */
static void q98_counts_kid(void)
{
    HANDLE list[2];
    DWORD index;

    probe_begin(Q98_WAITS_ID);
    q98_bind(1);
    if (q98_msg_wait == NULL) {
        ExitProcess(Q98_CODE | 0xEE);
    }
    for (index = 0; index < Q98_EVENTS; index++) {
        q98_events[index] = CreateEventA(NULL, TRUE, FALSE, NULL);
    }
    SetEvent(q98_events[62]);
    q98_msg_count_line("mn63", 63, q98_events);
    q98_msg_count_line("mn64", 64, q98_events);
    q98_msg_count_line("mn65", 65, q98_events);
    list[0] = (HANDLE) 0x12345678UL;
    q98_msg_count_line("mbad", 1, list);
    SetEvent(q98_events[0]);
    list[0] = q98_events[0];
    list[1] = q98_events[0];
    q98_msg_count_line("mdup", 2, list);
    for (index = 0; index < Q98_EVENTS; index++) {
        CloseHandle(q98_events[index]);
    }
    ExitProcess(Q98_CODE | Q98_KID_COUNTS);
}

static void q98_msg_counts(void)
{
    PROCESS_INFORMATION process;
    DWORD code = 0;
    int killed = 0;
    BOOL spawned;

    spawned = q98_spawn(Q98_KID_COUNTS, &process);
    if (spawned) {
        code = q98_kid_finish(&process, Q98_KID_MS, &killed);
    }
    probe_start("kid");
    probe_str("c", "counts");
    probe_u32("spawned", (DWORD) spawned);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
}

static void q98_msg_phase(void)
{
    WNDCLASSA window_class;
    DWORD id;
    DWORD index;

    q98_phase("mwfmo");
    if (q98_msg_wait == NULL) {
        q98_absent("MsgWaitForMultipleObjects");
        return;
    }
    probe_zero(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = q98_window_proc;
    window_class.hInstance = q98_instance;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszClassName = Q98_CLASS;
    RegisterClassA(&window_class);
    q98_window = CreateWindowExA(WS_EX_TOPMOST, Q98_CLASS, "Q98 wait",
                                 WS_OVERLAPPED | WS_CAPTION | WS_VISIBLE, 40, 40, 200, 120, NULL,
                                 NULL, q98_instance, NULL);
    if (q98_window == NULL) {
        q98_absent("window");
        return;
    }
    probe_name_window(q98_window, "w");
    SetForegroundWindow(q98_window);
    UpdateWindow(q98_window);
    q98_drain();
    q98_job_go = CreateEventA(NULL, FALSE, FALSE, NULL);
    q98_job_done = CreateEventA(NULL, TRUE, FALSE, NULL);
    q98_job_quit = 0;
    q98_job_thread = CreateThread(NULL, 0, q98_job_runner, NULL, 0, &id);
    probe_start("mwh");
    probe_u32("front", (DWORD) probe_in_front());
    probe_u32("helper", (DWORD) (q98_job_thread != NULL));
    probe_str("qs", q98_queue_status != NULL ? "s" : "0");
    probe_end();
    for (index = 0; index < sizeof(q98_msg_cases) / sizeof(q98_msg_cases[0]); index++) {
        if (q98_too_late(q98_msg_cases[index].label)) {
            break;
        }
        q98_msg_case(&q98_msg_cases[index]);
    }
    probe_in_park();
    q98_msg_auto();
    q98_msg_counts();
    q98_job_quit = 1;
    SetEvent(q98_job_go);
    if (q98_job_thread != NULL) {
        WaitForSingleObject(q98_job_thread, 2000);
        CloseHandle(q98_job_thread);
    }
    CloseHandle(q98_job_go);
    CloseHandle(q98_job_done);
    DestroyWindow(q98_window);
    q98_drain();
}

static void q98_waits(void)
{
    DWORD index;

    for (index = 0; index < Q98_EVENTS; index++) {
        q98_events[index] = CreateEventA(NULL, TRUE, FALSE, NULL);
    }
    if (q98_wait_many == NULL) {
        q98_absent("WaitForMultipleObjects");
    } else {
        q98_wfmo_phase();
    }
    if (!q98_too_late("mwfmo")) {
        q98_msg_phase();
    }
    for (index = 0; index < Q98_EVENTS; index++) {
        CloseHandle(q98_events[index]);
    }
}

/* ---- the entry ---------------------------------------------------------------------------- */

/* A child: one change, one short life or the counts; it always ends by itself. */
static void q98_kid(DWORD role)
{
    HANDLE hold;

    if (role == Q98_KID_FILE) {
        q98_join(q98_path, Q98_WORK, "KID.TXT");
        ExitProcess(Q98_CODE | (q98_make_file(q98_path, 10) ? 0x01 : 0x11));
    }
    if (role == Q98_KID_SHORT) {
        Sleep(Q98_SHORT_MS);
        ExitProcess(Q98_CODE | 0x02);
    }
    if (role == Q98_KID_HOLD) {
        hold = CreateEventA(NULL, TRUE, FALSE, Q98_HOLD_NAME);
        if (hold != NULL) {
            WaitForSingleObject(hold, Q98_HOLD_MS);
        }
        ExitProcess(Q98_CODE | 0x03);
    }
    if (role == Q98_KID_COUNTS) {
        q98_counts_kid();
    }
    ExitProcess(Q98_CODE | 0xFF);
}

void w95t_entry(void)
{
    int waits;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q98_started = GetTickCount();
    q98_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(Q98_KID)) {
        q98_kid(probe_argument_hex(Q98_KID));
    }
    q98_start_folder[0] = '\0';
    if (GetCurrentDirectoryA(MAX_PATH, q98_start_folder) == 0) {
        q98_copy(q98_start_folder, "C:\\W95T", MAX_PATH);
    }
    waits = probe_has_argument(Q98_WAITS);
    q98_id = waits ? Q98_WAITS_ID : Q98_NOTIFY_ID;
    probe_begin(q98_id);
    probe_in_init(q98_id);
    probe_env("start");
    q98_bind(0);
    if (waits) {
        q98_waits();
    } else {
        q98_notify();
    }
    q98_phase_end();
    SetCurrentDirectoryA(q98_start_folder);
    probe_env("end");
    probe_finish();
}
