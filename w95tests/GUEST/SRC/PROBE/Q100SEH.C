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
 * Windows 95's structured exception handling as a program without a C
 * runtime meets it: the frames at FS:[0] are built here in inline assembly,
 * as a compiler's __try builds them, so the dispatch measured is KERNEL32's
 * own and nothing of a runtime stands between. MFC's C++ throws go through
 * the same RaiseException, dispatch and RtlUnwind (Q100CXX holds the
 * compiler's own frames). One entry, Q100SEH, every part of it in a child of
 * its own (/q100ek N), which writes its own lines while this program waits;
 * the three phases first, each child then saying whether the chain at FS:[0]
 * is as it found it (on a rehearsal of run 12's list the whole program ended
 * in a fault in search, when the phases still ran in it):
 *
 *   - rec: the record and the CONTEXT a handler is handed for RaiseException
 *     with known registers and two arguments, and where the call goes on when
 *     the handler continues execution: ExceptionAddress and the CONTEXT's EIP
 *     against the call's return address and RaiseException's own address;
 *   - search: a frame continuing the search, then one continuing execution;
 *   - order: a frame of this program's taking an exception raised under two
 *     newer frames, unwinding them with RtlUnwind as _except_handler3 does,
 *     and going on in its own function: each handler's call, with the code
 *     and the flags it was handed, RtlUnwind's EAX, how RtlUnwind came back
 *     (a return, or a jump to TargetIp), and the record's flags after it;
 *   - kid: each case below, ending:
 *       1 the flags RaiseException keeps (0x12345678, all but
 *         NONCONTINUABLE, UNWINDING alone);
 *       2 a noncontinuable exception continued: what the next frame gets;
 *       3 15, 16 and 20 arguments, and 3 with no array;
 *       4, 5, 6 a handler answering 2 (nested), 3 (collided) and 7;
 *       7 an exception raised inside a handler: which frames hear it, with
 *         which flags, and the unwind that follows;
 *       8 RtlUnwind called directly: the record it makes, the registers it
 *         keeps, its EAX, how it comes back; 9 with no target frame (an exit
 *         unwind) and 10 with the chain's end as the target, on a chain of
 *         one frame of this program's;
 *       11 a frame outside the stack, 12 one off a four-byte boundary:
 *         whether its handler is called at all;
 *       13-17 real faults: a write and a read of a reserved page, a division
 *         by zero, INT 3 and an undefined opcode: the record and the CONTEXT
 *         the handler is handed, relative to the faulting instruction;
 *       18, 19, 20 no frame of this program's, and a top-level filter set
 *         with SetUnhandledExceptionFilter answering 1, -1 and 0: what the
 *         filter is handed and how the process ends;
 *       21 UnhandledExceptionFilter called directly with a filter set:
 *         whether it asks the filter.
 *
 * A fault in a child ends only the child, under SEM_NOGPFAULTERRORBOX; the
 * children before 18 also set a top-level filter that writes a "uq" line
 * and ends the child, so that whatever reaches the top ends quietly. Each
 * child is ended by this program if it has not ended within 5 s. Only the
 * first thread of a process writes lines.
 */

#include "PROBEPX.H"

#define Q100E_ID "Q100SEH"
#define Q100E_KID "/q100ek"
#define Q100E_CODE 0x100E0000UL
#define Q100E_KID_MS 5000UL
#define Q100E_LATE_MS 30000UL

#define Q100E_CONTINUE_EXECUTION 0UL
#define Q100E_CONTINUE_SEARCH 1UL
#define Q100E_NESTED 2UL
#define Q100E_COLLIDED 3UL
/* Not dispositions: what a frame of this program's does instead of answering. */
#define Q100E_TAKE 0x100UL
#define Q100E_RAISE 0x200UL

#define Q100E_NONCONTINUABLE 0x01UL
#define Q100E_UNWINDING 0x02UL
#define Q100E_EXIT_UNWIND 0x04UL
#define Q100E_CHAIN_END 0xFFFFFFFFUL

#define Q100E_CODE_REC 0xE0001001UL
#define Q100E_CODE_SEARCH 0xE0001002UL
#define Q100E_CODE_ORDER 0xE0001003UL
#define Q100E_CODE_FLAGS 0xE0001004UL
#define Q100E_CODE_STUCK 0xE0001005UL
#define Q100E_CODE_ARGS 0xE0001006UL
#define Q100E_CODE_ODD 0xE0001007UL
#define Q100E_CODE_FIRST 0xE0001010UL
#define Q100E_CODE_SECOND 0xE0001020UL
#define Q100E_CODE_PLACE 0xE0001050UL
#define Q100E_CODE_TOP 0xE0001060UL
#define Q100E_CODE_UEF 0xE0001070UL

#define Q100E_KID_FLAGS 1
#define Q100E_KID_STUCK 2
#define Q100E_KID_ARGS 3
#define Q100E_KID_DISP2 4
#define Q100E_KID_DISP3 5
#define Q100E_KID_DISP7 6
#define Q100E_KID_NESTED 7
#define Q100E_KID_DIRECT 8
#define Q100E_KID_EXIT 9
#define Q100E_KID_END 10
#define Q100E_KID_STATIC 11
#define Q100E_KID_ODDFRAME 12
#define Q100E_KID_AVWRITE 13
#define Q100E_KID_AVREAD 14
#define Q100E_KID_DIVIDE 15
#define Q100E_KID_INT3 16
#define Q100E_KID_UD2 17
#define Q100E_KID_TOP1 18
#define Q100E_KID_TOPM1 19
#define Q100E_KID_TOP0 20
#define Q100E_KID_UEF 21
#define Q100E_KID_REC 22
#define Q100E_KID_SEARCH 23
#define Q100E_KID_ORDER 24
#define Q100E_KIDS 24

/* A top-level filter's three answers. */
#define Q100E_FILTER_EXECUTE 1L
#define Q100E_FILTER_CONTINUE (-1L)
#define Q100E_FILTER_SEARCH 0L

/*
 * An exception registration as the chain holds it (next, handler), then what
 * this program keeps with it: where its try goes on (ESP, EBP, EIP) and what
 * its handler does. The assembly below reads the fields at fixed offsets.
 */
typedef struct Q100EFrame
{
    struct Q100EFrame *next;
    void *handler;
    DWORD esp;
    DWORD ebp;
    DWORD resume;
    DWORD code;
    DWORD answer;
    DWORD accept;
    DWORD letter;
} Q100EFrame;

typedef struct Q100EEvent
{
    DWORD letter;
    DWORD code;
    DWORD flags;
    DWORD record;
    DWORD nested;
} Q100EEvent;

typedef void (*Q100EBody)(void);
typedef LPTOP_LEVEL_EXCEPTION_FILTER(WINAPI *Q100ESetFilter)(LPTOP_LEVEL_EXCEPTION_FILTER filter);
typedef LONG(WINAPI *Q100EUnhandled)(EXCEPTION_POINTERS *pointers);

/* Read and written by the assembly, so plain statics. */
static FARPROC q100e_raise;
static FARPROC q100e_rtl_unwind;
static DWORD q100e_args[20];
static DWORD q100e_after_eip;
static DWORD q100e_after_esp;
static DWORD q100e_after_ebx;
static DWORD q100e_after_esi;
static DWORD q100e_after_edi;
static DWORD q100e_after_ebp;
static Q100EFrame *q100e_take_frame;
static EXCEPTION_RECORD *q100e_take_record;
static DWORD q100e_take_flags;
static DWORD q100e_unwind_eax;
static DWORD q100e_unwind_how;
static Q100EFrame *q100e_du_target;
static EXCEPTION_RECORD *q100e_du_record;
static DWORD q100e_du_value;
static DWORD q100e_du_esp;
static DWORD q100e_du_esp_after;
static DWORD q100e_du_ret;
static DWORD q100e_du_eax;
static DWORD q100e_du_how;
static DWORD q100e_du_ebx;
static DWORD q100e_du_esi;
static DWORD q100e_du_edi;
static DWORD q100e_du_ebp;
static DWORD q100e_fault_mark;
static DWORD q100e_fault_esp;
static BYTE *q100e_reserved;

static Q100EEvent q100e_events[24];
static DWORD q100e_event_count;
static EXCEPTION_RECORD *q100e_first_record;

/* What the probing handler was handed, copied word by word. */
static DWORD q100e_seen_record[20];
static DWORD q100e_seen_context[0xCC / 4];
static DWORD q100e_seen_calls;
static DWORD q100e_seen_dispatcher;
static DWORD q100e_seen_frame_ok;
static DWORD q100e_probe_answer;
static Q100EFrame *q100e_probe_frame;

static Q100EFrame q100e_static_frame;
static DWORD q100e_started;
static LONG q100e_filter_answer;
static DWORD q100e_filter_calls;

/* ---- the chain --------------------------------------------------------------------------- */

static Q100EFrame *q100e_head(void)
{
    Q100EFrame *head;

    __asm {
        mov eax, fs:[0]
        mov head, eax
    }
    return head;
}

static void q100e_set_head(Q100EFrame *head)
{
    __asm {
        mov eax, head
        mov fs:[0], eax
    }
}

static void q100e_copy(DWORD *to, const void *from, DWORD words)
{
    const DWORD *source = (const DWORD *) from;
    DWORD index;

    for (index = 0; index < words; index++) {
        to[index] = source[index];
    }
}

/* A handler's call, in order: frame letter, code, flags, and which record it was handed. */
static void q100e_note(DWORD letter, const EXCEPTION_RECORD *record)
{
    Q100EEvent *event;

    if (q100e_event_count >= sizeof(q100e_events) / sizeof(q100e_events[0])) {
        q100e_event_count++;
        return;
    }
    event = &q100e_events[q100e_event_count++];
    if (q100e_first_record == NULL) {
        q100e_first_record = (EXCEPTION_RECORD *) record;
    }
    event->letter = letter;
    event->code = record->ExceptionCode;
    event->flags = record->ExceptionFlags;
    event->record = record == q100e_first_record ? 0 : 1;
    event->nested = record->ExceptionRecord != NULL ? record->ExceptionRecord->ExceptionCode : 0;
}

static void q100e_events_clear(void)
{
    q100e_event_count = 0;
    q100e_first_record = NULL;
}

static void q100e_events_lines(const char *label)
{
    char letter[2];
    DWORD index;

    probe_start("evn");
    probe_str("c", label);
    probe_u32("n", q100e_event_count);
    probe_end();
    for (index = 0; index < q100e_event_count && index < 24; index++) {
        letter[0] = (char) q100e_events[index].letter;
        letter[1] = '\0';
        probe_start("ev");
        probe_str("c", label);
        probe_u32("i", index);
        probe_str("f", letter);
        probe_hex("code", q100e_events[index].code);
        probe_hex("fl", q100e_events[index].flags);
        probe_str("rec", q100e_events[index].record == 0 ? "first" : "other");
        probe_hex("nest", q100e_events[index].nested);
        probe_end();
    }
}

/*
 * Unwinds the frames newer than @p frame with RtlUnwind, as _except_handler3
 * does, then goes on where the frame's try resumes, never returning. The call
 * pushed by "call q100e_take_mark" is RtlUnwind's TargetIp: whether RtlUnwind
 * returns or jumps there, the frame's own ESP and EBP are put back before the
 * jump to its resume point. Everything after the call is read from statics,
 * since RtlUnwind may leave EBP elsewhere.
 */
static void q100e_take(Q100EFrame *frame, EXCEPTION_RECORD *record)
{
    q100e_take_frame = frame;
    q100e_take_record = record;
    q100e_take_flags = 0xFFFFFFFFUL;
    __asm {
        push 5EB05EB0h
        push q100e_take_record
        call q100e_take_mark
        jmp q100e_take_back
q100e_take_mark:
        push q100e_take_frame
        call dword ptr [q100e_rtl_unwind]
        mov q100e_unwind_eax, eax
        mov ecx, 1
        jmp q100e_take_land
q100e_take_back:
        mov q100e_unwind_eax, eax
        mov ecx, 2
q100e_take_land:
        mov q100e_unwind_how, ecx
        mov edx, q100e_take_record
        mov ecx, [edx+4]
        mov q100e_take_flags, ecx
        mov edx, q100e_take_frame
        mov esp, [edx+8]
        mov ebp, [edx+12]
        jmp dword ptr [edx+16]
    }
}

/*
 * The handler of every frame here but the probing ones: it notes each call;
 * an unwind goes on; an exception it was set up for (accept 0: any) it
 * takes, raises a second exception from (once), or answers as told.
 */
static DWORD __cdecl q100e_handler(EXCEPTION_RECORD *record, void *established, CONTEXT *context,
                                   void *dispatcher)
{
    Q100EFrame *frame = (Q100EFrame *) established;

    (void) context;
    (void) dispatcher;
    q100e_note(frame->letter, record);
    if ((record->ExceptionFlags & (Q100E_UNWINDING | Q100E_EXIT_UNWIND)) != 0) {
        return Q100E_CONTINUE_SEARCH;
    }
    if (frame->accept != 0 && frame->accept != record->ExceptionCode) {
        return Q100E_CONTINUE_SEARCH;
    }
    if (frame->answer == Q100E_TAKE) {
        frame->code = record->ExceptionCode;
        q100e_take(frame, record);
    }
    if (frame->answer == Q100E_RAISE) {
        if (record->ExceptionCode == Q100E_CODE_FIRST) {
            RaiseException(Q100E_CODE_SECOND, 0, 0, NULL);
        }
        return Q100E_CONTINUE_SEARCH;
    }
    return frame->answer;
}

/*
 * The probing handler: what it was handed, copied, then the answer it was
 * set; it notes each call as the others do. It never reads the flags, so
 * that an exception raised with odd flags is still continued.
 */
static DWORD __cdecl q100e_probe_handler(EXCEPTION_RECORD *record, void *established,
                                         CONTEXT *context, void *dispatcher)
{
    Q100EFrame *frame = (Q100EFrame *) established;

    q100e_note(frame->letter, record);
    if (q100e_seen_calls == 0) {
        q100e_copy(q100e_seen_record, record, 20);
        q100e_copy(q100e_seen_context, context, 0xCC / 4);
        q100e_seen_dispatcher = (DWORD) dispatcher;
        q100e_seen_frame_ok = frame == q100e_probe_frame;
    }
    q100e_seen_calls++;
    return q100e_probe_answer;
}

static void q100e_push(Q100EFrame *frame, void *handler, DWORD answer, DWORD accept,
                       DWORD letter)
{
    frame->handler = handler;
    frame->answer = answer;
    frame->accept = accept;
    frame->letter = letter;
    frame->code = 0;
    frame->next = q100e_head();
    q100e_set_head(frame);
}

static void q100e_pop(Q100EFrame *frame)
{
    q100e_set_head(frame->next);
}

/*
 * Calls @p body under a frame that takes @p accept (0: any) and answers 0
 * when the body returns, or the code it took. The frame keeps where to go on
 * (ESP after EBX, ESI and EDI are pushed, EBP, and the address of the jump
 * to "taken" the call to q100e_try_mark pushes), so a taken exception lands
 * in this function with its registers back.
 */
static DWORD q100e_try(Q100EBody body, DWORD accept, DWORD letter)
{
    Q100EFrame frame;
    Q100EFrame *at = &frame;
    DWORD taken;

    frame.handler = (void *) q100e_handler;
    frame.answer = Q100E_TAKE;
    frame.accept = accept;
    frame.letter = letter;
    frame.code = 0;
    __asm {
        push ebx
        push esi
        push edi
        mov edx, at
        mov eax, fs:[0]
        mov [edx], eax
        mov [edx+8], esp
        mov [edx+12], ebp
        call q100e_try_mark
        jmp q100e_try_taken
q100e_try_mark:
        pop eax
        mov [edx+16], eax
        mov fs:[0], edx
        mov eax, body
        call eax
        mov edx, at
        mov eax, [edx]
        mov fs:[0], eax
        xor eax, eax
        jmp q100e_try_done
q100e_try_taken:
        mov edx, at
        mov eax, [edx]
        mov fs:[0], eax
        mov eax, [edx+20]
q100e_try_done:
        pop edi
        pop esi
        pop ebx
        mov taken, eax
    }
    return taken;
}

/* What RtlUnwind left after a frame took an exception: its EAX, how it came back, the flags. */
static void q100e_unwind_line(const char *label)
{
    probe_start("unw");
    probe_str("c", label);
    probe_hex("eax", q100e_unwind_eax);
    probe_u32("how", q100e_unwind_how);
    probe_hex("recfl", q100e_take_flags);
    probe_end();
}

/*
 * An address against known places: "ret" for @p ret (when not 0), "f+N" up
 * to 0x400 bytes past @p function, else "0" or "other".
 */
static void q100e_place(const char *key, DWORD address, DWORD ret, DWORD function)
{
    static const char digits[] = "0123456789ABCDEF";
    char text[8];
    DWORD offset;

    if (ret != 0 && address == ret) {
        probe_str(key, "ret");
        return;
    }
    if (address >= function && address - function < 0x400) {
        offset = address - function;
        text[0] = 'f';
        text[1] = '+';
        text[2] = digits[(offset >> 8) & 0xF];
        text[3] = digits[(offset >> 4) & 0xF];
        text[4] = digits[offset & 0xF];
        text[5] = '\0';
        probe_str(key, text);
        return;
    }
    probe_str(key, address == 0 ? "0" : "other");
}

/* ---- rec: RaiseException's record and CONTEXT ------------------------------------------------ */

/*
 * The call in assembly, with known registers, so that where it returns and
 * the ESP it returns with have names: "call q100e_rk_here" right after it is
 * five bytes long, so its own pushed address less five is the return address.
 */
static void q100e_raise_known(void)
{
    __asm {
        push ebx
        push esi
        push edi
        push ebp
        lea eax, q100e_args
        push eax
        push 2
        push 0
        push 0E0001001h
        mov ebx, 11111111h
        mov esi, 22222222h
        mov edi, 33333333h
        mov ebp, 44444444h
        mov eax, 0AAAA0001h
        mov ecx, 0CCCC0002h
        mov edx, 0DDDD0003h
        call dword ptr [q100e_raise]
        call q100e_rk_here
q100e_rk_here:
        pop eax
        sub eax, 5
        mov q100e_after_eip, eax
        mov q100e_after_esp, esp
        mov q100e_after_ebx, ebx
        mov q100e_after_esi, esi
        mov q100e_after_edi, edi
        mov q100e_after_ebp, ebp
        pop ebp
        pop edi
        pop esi
        pop ebx
    }
}

/* The CONTEXT's words by offset: ContextFlags 0, EDI 0x9C .. SS 0xC8. */
#define Q100E_CX_FLAGS (0x00 / 4)
#define Q100E_CX_GS (0x8C / 4)
#define Q100E_CX_FS (0x90 / 4)
#define Q100E_CX_ES (0x94 / 4)
#define Q100E_CX_DS (0x98 / 4)
#define Q100E_CX_EDI (0x9C / 4)
#define Q100E_CX_ESI (0xA0 / 4)
#define Q100E_CX_EBX (0xA4 / 4)
#define Q100E_CX_EDX (0xA8 / 4)
#define Q100E_CX_ECX (0xAC / 4)
#define Q100E_CX_EAX (0xB0 / 4)
#define Q100E_CX_EBP (0xB4 / 4)
#define Q100E_CX_EIP (0xB8 / 4)
#define Q100E_CX_CS (0xBC / 4)
#define Q100E_CX_EFLAGS (0xC0 / 4)
#define Q100E_CX_ESP (0xC4 / 4)
#define Q100E_CX_SS (0xC8 / 4)

/* "k" when a register held the value it was given, else the value. */
static void q100e_reg(const char *key, DWORD value, DWORD known)
{
    if (value == known) {
        probe_str(key, "k");
    } else {
        probe_hex(key, value);
    }
}

static void q100e_rec_phase(void)
{
    Q100EFrame frame;
    WORD segments[6];
    DWORD raise_at = (DWORD) q100e_raise;

    probe_phase("rec");
    __asm {
        mov word ptr [segments], cs
        mov word ptr [segments+2], ss
        mov word ptr [segments+4], ds
        mov word ptr [segments+6], es
        mov word ptr [segments+8], fs
        mov word ptr [segments+10], gs
    }
    q100e_args[0] = 0xA1;
    q100e_args[1] = 0xA2;
    q100e_seen_calls = 0;
    q100e_probe_answer = Q100E_CONTINUE_EXECUTION;
    q100e_probe_frame = &frame;
    q100e_events_clear();
    q100e_push(&frame, (void *) q100e_probe_handler, 0, 0, 'P');
    q100e_raise_known();
    q100e_pop(&frame);
    probe_start("rec");
    probe_u32("calls", q100e_seen_calls);
    probe_hex("code", q100e_seen_record[0]);
    probe_hex("fl", q100e_seen_record[1]);
    probe_set("rec", (void *) q100e_seen_record[2]);
    q100e_place("addr", q100e_seen_record[3], q100e_after_eip, raise_at);
    probe_u32("np", q100e_seen_record[4]);
    probe_hex("i0", q100e_seen_record[5]);
    probe_hex("i1", q100e_seen_record[6]);
    probe_end();
    probe_start("ctx");
    probe_hex("cf", q100e_seen_context[Q100E_CX_FLAGS]);
    q100e_place("eip", q100e_seen_context[Q100E_CX_EIP], q100e_after_eip, raise_at);
    probe_s32("desp", (long) (q100e_seen_context[Q100E_CX_ESP] - q100e_after_esp));
    q100e_reg("ebx", q100e_seen_context[Q100E_CX_EBX], 0x11111111UL);
    q100e_reg("esi", q100e_seen_context[Q100E_CX_ESI], 0x22222222UL);
    q100e_reg("edi", q100e_seen_context[Q100E_CX_EDI], 0x33333333UL);
    q100e_reg("ebp", q100e_seen_context[Q100E_CX_EBP], 0x44444444UL);
    probe_end();
    probe_start("ctx2");
    q100e_reg("eax", q100e_seen_context[Q100E_CX_EAX], 0xAAAA0001UL);
    q100e_reg("ecx", q100e_seen_context[Q100E_CX_ECX], 0xCCCC0002UL);
    q100e_reg("edx", q100e_seen_context[Q100E_CX_EDX], 0xDDDD0003UL);
    probe_hex("efl", q100e_seen_context[Q100E_CX_EFLAGS]);
    probe_end();
    probe_start("ctxs");
    q100e_reg("cs", q100e_seen_context[Q100E_CX_CS], segments[0]);
    q100e_reg("ss", q100e_seen_context[Q100E_CX_SS], segments[1]);
    q100e_reg("ds", q100e_seen_context[Q100E_CX_DS], segments[2]);
    q100e_reg("es", q100e_seen_context[Q100E_CX_ES], segments[3]);
    q100e_reg("fs", q100e_seen_context[Q100E_CX_FS], segments[4]);
    q100e_reg("gs", q100e_seen_context[Q100E_CX_GS], segments[5]);
    probe_end();
    probe_start("ret");
    q100e_reg("ebx", q100e_after_ebx, 0x11111111UL);
    q100e_reg("esi", q100e_after_esi, 0x22222222UL);
    q100e_reg("edi", q100e_after_edi, 0x33333333UL);
    q100e_reg("ebp", q100e_after_ebp, 0x44444444UL);
    probe_set("disp", (void *) q100e_seen_dispatcher);
    probe_u32("frame", q100e_seen_frame_ok);
    probe_end();
    q100e_events_lines("rec");
}

/* ---- search and order: the frames in turn, and an unwind ---------------------------------- */

static void q100e_search_phase(void)
{
    Q100EFrame outer;
    Q100EFrame inner;

    probe_phase("search");
    q100e_events_clear();
    q100e_push(&outer, (void *) q100e_handler, Q100E_CONTINUE_EXECUTION, Q100E_CODE_SEARCH, 'O');
    q100e_push(&inner, (void *) q100e_handler, Q100E_CONTINUE_SEARCH, 0, 'S');
    RaiseException(Q100E_CODE_SEARCH, 0, 0, NULL);
    q100e_pop(&inner);
    q100e_pop(&outer);
    q100e_events_lines("search");
}

static void q100e_raise_under_two(void)
{
    Q100EFrame b;
    Q100EFrame c;

    q100e_push(&b, (void *) q100e_handler, Q100E_CONTINUE_SEARCH, 0, 'B');
    q100e_push(&c, (void *) q100e_handler, Q100E_CONTINUE_SEARCH, 0, 'C');
    RaiseException(Q100E_CODE_ORDER, 0, 0, NULL);
    q100e_pop(&c);
    q100e_pop(&b);
}

static void q100e_order_phase(void)
{
    Q100EFrame *before = q100e_head();
    DWORD taken;

    probe_phase("order");
    q100e_events_clear();
    q100e_unwind_how = 0;
    taken = q100e_try(q100e_raise_under_two, Q100E_CODE_ORDER, 'T');
    probe_start("take");
    probe_str("c", "order");
    probe_hex("code", taken);
    probe_u32("chain", q100e_head() == before);
    probe_end();
    q100e_unwind_line("order");
    q100e_events_lines("order");
}

/* ---- the children ---------------------------------------------------------------------------- */

/* 1: the flags RaiseException keeps, under a handler that never reads them. */
static void q100e_kid_flags(void)
{
    static const DWORD flags[4] = {0x12345678UL, 0xFFFFFFFEUL, 0x00000002UL, 0x00000006UL};
    Q100EFrame frame;
    DWORD index;

    q100e_probe_answer = Q100E_CONTINUE_EXECUTION;
    q100e_probe_frame = &frame;
    q100e_push(&frame, (void *) q100e_probe_handler, 0, 0, 'P');
    for (index = 0; index < 4; index++) {
        q100e_seen_calls = 0;
        probe_start("try");
        probe_hex("fl", flags[index]);
        probe_end();
        RaiseException(Q100E_CODE_FLAGS, flags[index], 0, NULL);
        probe_start("flg");
        probe_hex("given", flags[index]);
        probe_u32("calls", q100e_seen_calls);
        probe_hex("seen", q100e_seen_record[1]);
        probe_end();
    }
    q100e_pop(&frame);
}

static void q100e_raise_stuck(void)
{
    Q100EFrame frame;

    q100e_push(&frame, (void *) q100e_handler, Q100E_CONTINUE_EXECUTION, Q100E_CODE_STUCK, 'N');
    RaiseException(Q100E_CODE_STUCK, EXCEPTION_NONCONTINUABLE, 0, NULL);
    q100e_pop(&frame);
}

static DWORD q100e_odd_answer;

static void q100e_raise_odd(void)
{
    Q100EFrame frame;

    q100e_push(&frame, (void *) q100e_handler, q100e_odd_answer, Q100E_CODE_ODD, 'N');
    RaiseException(Q100E_CODE_ODD, 0, 0, NULL);
    q100e_pop(&frame);
}

static void q100e_raise_nested(void)
{
    Q100EFrame frame;

    q100e_push(&frame, (void *) q100e_handler, Q100E_RAISE, 0, 'I');
    RaiseException(Q100E_CODE_FIRST, 0, 0, NULL);
    q100e_pop(&frame);
}

/* A handler's odd answer, a continued noncontinuable exception or a nested one, under a try. */
static void q100e_kid_answer(const char *label, Q100EBody body, DWORD accept)
{
    DWORD taken;

    q100e_events_clear();
    q100e_unwind_how = 0;
    taken = q100e_try(body, accept, 'T');
    probe_start("take");
    probe_str("c", label);
    probe_hex("code", taken);
    probe_end();
    q100e_unwind_line(label);
    q100e_events_lines(label);
}

/* 3: how many arguments the record keeps. */
static void q100e_kid_args(void)
{
    static const DWORD counts[3] = {15, 16, 20};
    Q100EFrame frame;
    DWORD index;

    for (index = 0; index < 20; index++) {
        q100e_args[index] = 0xB00 + index;
    }
    q100e_probe_answer = Q100E_CONTINUE_EXECUTION;
    q100e_probe_frame = &frame;
    q100e_push(&frame, (void *) q100e_probe_handler, 0, 0, 'P');
    for (index = 0; index < 3; index++) {
        q100e_seen_calls = 0;
        RaiseException(Q100E_CODE_ARGS, 0, counts[index], q100e_args);
        probe_start("arg");
        probe_u32("given", counts[index]);
        probe_u32("calls", q100e_seen_calls);
        probe_u32("np", q100e_seen_record[4]);
        probe_hex("i0", q100e_seen_record[5]);
        probe_hex("i14", q100e_seen_record[19]);
        probe_end();
    }
    q100e_seen_calls = 0;
    probe_start("try");
    probe_str("c", "noarray");
    probe_end();
    RaiseException(Q100E_CODE_ARGS, 0, 3, NULL);
    probe_start("arg");
    probe_str("given", "3null");
    probe_u32("calls", q100e_seen_calls);
    probe_u32("np", q100e_seen_record[4]);
    probe_end();
    q100e_pop(&frame);
}

/*
 * RtlUnwind called directly, with known registers, q100e_du_target as its
 * target and the address of "jmp q100e_du_back" as its TargetIp: how it came
 * back, what it left in EAX, EBX, ESI, EDI and EBP, and ESP against the ESP
 * before the arguments were pushed. "call q100e_du_here" after the call is
 * five bytes long, so its pushed address less five is RtlUnwind's return
 * address.
 */
static void q100e_direct_unwind(void)
{
    __asm {
        push ebx
        push esi
        push edi
        push ebp
        mov q100e_du_esp, esp
        push q100e_du_value
        push q100e_du_record
        call q100e_du_mark
        jmp q100e_du_back
q100e_du_mark:
        push q100e_du_target
        mov ebx, 11111111h
        mov esi, 22222222h
        mov edi, 33333333h
        mov ebp, 44444444h
        call dword ptr [q100e_rtl_unwind]
        call q100e_du_here
q100e_du_here:
        pop ecx
        sub ecx, 5
        mov q100e_du_ret, ecx
        mov ecx, 1
        jmp q100e_du_land
q100e_du_back:
        mov ecx, 2
q100e_du_land:
        mov q100e_du_eax, eax
        mov q100e_du_how, ecx
        mov q100e_du_ebx, ebx
        mov q100e_du_esi, esi
        mov q100e_du_edi, edi
        mov q100e_du_ebp, ebp
        mov q100e_du_esp_after, esp
        mov esp, q100e_du_esp
        pop ebp
        pop edi
        pop esi
        pop ebx
    }
}

static void q100e_direct_lines(const char *label)
{
    DWORD unwind_at = (DWORD) q100e_rtl_unwind;

    probe_start("du");
    probe_str("c", label);
    probe_u32("how", q100e_du_how);
    q100e_reg("eax", q100e_du_eax, q100e_du_value);
    probe_s32("desp", (long) (q100e_du_esp_after - q100e_du_esp));
    probe_end();
    probe_start("dur");
    probe_str("c", label);
    q100e_reg("ebx", q100e_du_ebx, 0x11111111UL);
    q100e_reg("esi", q100e_du_esi, 0x22222222UL);
    q100e_reg("edi", q100e_du_edi, 0x33333333UL);
    q100e_reg("ebp", q100e_du_ebp, 0x44444444UL);
    probe_end();
    probe_start("dus");
    probe_str("c", label);
    probe_u32("calls", q100e_seen_calls);
    if (q100e_seen_calls != 0) {
        probe_hex("code", q100e_seen_record[0]);
        probe_hex("fl", q100e_seen_record[1]);
        q100e_place("addr", q100e_seen_record[3], q100e_du_ret, unwind_at);
        q100e_place("ceip", q100e_seen_context[Q100E_CX_EIP], q100e_du_ret, unwind_at);
        q100e_reg("ceax", q100e_seen_context[Q100E_CX_EAX], q100e_du_value);
    }
    probe_end();
}

/* 8: two frames of one function, the newer the lower; RtlUnwind to the older. */
static void q100e_kid_direct(void)
{
    struct
    {
        Q100EFrame x;
        Q100EFrame y;
    } frames;
    Q100EFrame *before = q100e_head();
    Q100EFrame *after;

    q100e_events_clear();
    q100e_seen_calls = 0;
    q100e_probe_answer = Q100E_CONTINUE_SEARCH;
    q100e_probe_frame = &frames.x;
    q100e_push(&frames.y, (void *) q100e_handler, Q100E_CONTINUE_SEARCH, 0, 'Y');
    q100e_push(&frames.x, (void *) q100e_probe_handler, 0, 0, 'X');
    q100e_du_target = &frames.y;
    q100e_du_record = NULL;
    q100e_du_value = 0x12345678UL;
    q100e_du_ret = 0;
    q100e_direct_unwind();
    after = q100e_head();
    q100e_set_head(before);
    q100e_direct_lines("direct");
    probe_start("duc");
    probe_str("head", after == &frames.y ? "y" : after == &frames.x ? "x" : "other");
    probe_end();
    q100e_events_lines("direct");
}

/*
 * 9 and 10: a chain of one frame of this program's, unwound with no target
 * (an exit unwind) or with the chain's end as the target. Only this frame is
 * on the chain while RtlUnwind runs, so no frame of KERNEL32's own is told.
 */
static void q100e_kid_whole(const char *label, Q100EFrame *target)
{
    Q100EFrame frame;
    Q100EFrame *before = q100e_head();
    Q100EFrame *after;

    q100e_events_clear();
    q100e_seen_calls = 0;
    q100e_probe_answer = Q100E_CONTINUE_SEARCH;
    q100e_probe_frame = &frame;
    frame.handler = (void *) q100e_probe_handler;
    frame.letter = 'Z';
    frame.next = (Q100EFrame *) Q100E_CHAIN_END;
    q100e_du_target = target;
    q100e_du_record = NULL;
    q100e_du_value = 0x0BADF00DUL;
    q100e_du_ret = 0;
    probe_start("try");
    probe_str("c", label);
    probe_end();
    q100e_set_head(&frame);
    q100e_direct_unwind();
    after = q100e_head();
    q100e_set_head(before);
    q100e_direct_lines(label);
    probe_start("duc");
    probe_str("head", after == (Q100EFrame *) Q100E_CHAIN_END ? "end"
                      : after == &frame                     ? "z"
                                                            : "other");
    probe_end();
}

/* 11 and 12: a frame outside the stack, and one off a four-byte boundary. */
static void q100e_kid_placed(int on_stack_odd)
{
    BYTE raw[sizeof(Q100EFrame) + 8];
    Q100EFrame *frame;

    if (on_stack_odd) {
        frame = (Q100EFrame *) (raw + 2 + (4 - ((DWORD) raw & 3)) % 4);
    } else {
        frame = &q100e_static_frame;
    }
    q100e_seen_calls = 0;
    q100e_probe_answer = Q100E_CONTINUE_EXECUTION;
    q100e_probe_frame = frame;
    probe_start("place");
    probe_u32("low2", (DWORD) frame & 3);
    probe_u32("stack", on_stack_odd != 0);
    probe_end();
    q100e_push(frame, (void *) q100e_probe_handler, 0, 0, 'P');
    RaiseException(Q100E_CODE_PLACE, 0, 0, NULL);
    q100e_pop(frame);
    probe_start("placed");
    probe_u32("calls", q100e_seen_calls);
    probe_end();
}

/*
 * The faults' handler: what a real fault hands the chain, relative to the
 * mark each fault sets just before it, then the child's end. It runs on the
 * thread that faulted, the child's only one, and no line is half written.
 */
static DWORD __cdecl q100e_fault_handler(EXCEPTION_RECORD *record, void *established,
                                         CONTEXT *context, void *dispatcher)
{
    DWORD *words = (DWORD *) context;

    (void) established;
    (void) dispatcher;
    probe_start("flt");
    probe_hex("code", record->ExceptionCode);
    probe_hex("fl", record->ExceptionFlags);
    probe_s32("d", (long) ((DWORD) record->ExceptionAddress - q100e_fault_mark));
    probe_s32("ceip", (long) (words[Q100E_CX_EIP] - q100e_fault_mark));
    probe_s32("cesp", (long) (words[Q100E_CX_ESP] - q100e_fault_esp));
    probe_hex("cf", words[Q100E_CX_FLAGS]);
    probe_end();
    probe_start("flp");
    probe_u32("np", record->NumberParameters);
    if (record->NumberParameters >= 1) {
        probe_hex("i0", record->ExceptionInformation[0]);
    }
    if (record->NumberParameters >= 2) {
        probe_s32("i1", (long) (record->ExceptionInformation[1] - (DWORD) q100e_reserved));
    }
    probe_end();
    ExitProcess(Q100E_CODE | 0xF0);
    return Q100E_CONTINUE_SEARCH;
}

/*
 * Each fault: "call mark" then "pop reg" (1 byte), the mark kept (6 bytes),
 * ESP kept (6 bytes), then the faulting instruction, 13 bytes past the mark.
 */
static void q100e_fault(DWORD role)
{
    if (role == Q100E_KID_AVWRITE) {
        __asm {
            mov eax, q100e_reserved
            call q100e_f1
q100e_f1:
            pop ecx
            mov q100e_fault_mark, ecx
            mov q100e_fault_esp, esp
            mov dword ptr [eax], 1
        }
    } else if (role == Q100E_KID_AVREAD) {
        __asm {
            mov eax, q100e_reserved
            call q100e_f2
q100e_f2:
            pop ecx
            mov q100e_fault_mark, ecx
            mov q100e_fault_esp, esp
            mov eax, [eax]
        }
    } else if (role == Q100E_KID_DIVIDE) {
        __asm {
            xor edx, edx
            mov eax, 1
            xor ecx, ecx
            call q100e_f3
q100e_f3:
            pop ebx
            mov q100e_fault_mark, ebx
            mov q100e_fault_esp, esp
            div ecx
        }
    } else if (role == Q100E_KID_INT3) {
        __asm {
            call q100e_f4
q100e_f4:
            pop ecx
            mov q100e_fault_mark, ecx
            mov q100e_fault_esp, esp
            int 3
        }
    } else {
        __asm {
            call q100e_f5
q100e_f5:
            pop ecx
            mov q100e_fault_mark, ecx
            mov q100e_fault_esp, esp
            _emit 0x0F
            _emit 0x0B
        }
    }
}

static void q100e_kid_fault(DWORD role)
{
    Q100EFrame frame;

    q100e_reserved = (BYTE *) VirtualAlloc(NULL, 4096, MEM_RESERVE, PAGE_READWRITE);
    if (q100e_reserved == NULL) {
        ExitProcess(Q100E_CODE | 0xEE);
    }
    q100e_push(&frame, (void *) q100e_fault_handler, 0, 0, 'F');
    q100e_fault(role);
    q100e_pop(&frame);
    probe_start("nofault");
    probe_u32("role", role);
    probe_end();
}

static LONG WINAPI q100e_filter(EXCEPTION_POINTERS *pointers)
{
    DWORD raise_at = (DWORD) q100e_raise;

    q100e_filter_calls++;
    probe_start("tf");
    probe_hex("code", pointers->ExceptionRecord->ExceptionCode);
    probe_hex("fl", pointers->ExceptionRecord->ExceptionFlags);
    q100e_place("addr", (DWORD) pointers->ExceptionRecord->ExceptionAddress, 0, raise_at);
    probe_hex("cf", pointers->ContextRecord->ContextFlags);
    probe_s32("ans", q100e_filter_answer);
    probe_end();
    return q100e_filter_answer;
}

/* 19 to 21: no frame of this program's, a top-level filter answering 1, -1 or 0. */
static void q100e_kid_top(LONG answer)
{
    Q100ESetFilter set_filter =
        (Q100ESetFilter) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"),
                                        "SetUnhandledExceptionFilter");
    LPTOP_LEVEL_EXCEPTION_FILTER previous;

    if (set_filter == NULL) {
        ExitProcess(Q100E_CODE | 0xED);
    }
    q100e_filter_answer = answer;
    previous = set_filter(q100e_filter);
    probe_start("tset");
    probe_s32("ans", answer);
    probe_set("prev", (void *) previous);
    probe_u32("frames", q100e_head() != (Q100EFrame *) Q100E_CHAIN_END);
    probe_end();
    RaiseException(Q100E_CODE_TOP, 0, 0, NULL);
    probe_start("tcont");
    probe_u32("calls", q100e_filter_calls);
    probe_end();
}

/* 22: UnhandledExceptionFilter called with a filter set, outside any exception. */
static void q100e_kid_uef(void)
{
    Q100ESetFilter set_filter =
        (Q100ESetFilter) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"),
                                        "SetUnhandledExceptionFilter");
    Q100EUnhandled unhandled =
        (Q100EUnhandled) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"),
                                        "UnhandledExceptionFilter");
    static EXCEPTION_RECORD record;
    static CONTEXT context;
    EXCEPTION_POINTERS pointers;
    LONG answer;

    if (set_filter == NULL || unhandled == NULL) {
        ExitProcess(Q100E_CODE | 0xED);
    }
    q100e_filter_answer = Q100E_FILTER_EXECUTE;
    set_filter(q100e_filter);
    probe_zero(&record, sizeof(record));
    probe_zero(&context, sizeof(context));
    record.ExceptionCode = Q100E_CODE_UEF;
    context.ContextFlags = CONTEXT_FULL;
    pointers.ExceptionRecord = &record;
    pointers.ContextRecord = &context;
    answer = unhandled(&pointers);
    probe_start("uef");
    probe_s32("r", answer);
    probe_u32("calls", q100e_filter_calls);
    probe_end();
}

/*
 * What reaches the top in a child that sets no filter of its own: a line,
 * then the child's end, so that nothing is left to a box.
 */
static LONG WINAPI q100e_quiet_filter(EXCEPTION_POINTERS *pointers)
{
    probe_start("uq");
    probe_hex("code", pointers->ExceptionRecord->ExceptionCode);
    probe_hex("fl", pointers->ExceptionRecord->ExceptionFlags);
    probe_end();
    ExitProcess(Q100E_CODE | 0xFE);
    return Q100E_FILTER_EXECUTE;
}

/* A child: one case, its own lines, its own end; it never writes a verdict. */
/* One of the three phases, in a child: whether the chain is as it found it afterwards. */
static void q100e_kid_phase(const char *name, void (*phase)(void))
{
    Q100EFrame *head = q100e_head();

    phase();
    probe_start("chain");
    probe_str("c", name);
    probe_u32("kept", (DWORD) (q100e_head() == head));
    probe_end();
}

static void q100e_kid(DWORD role)
{
    Q100ESetFilter set_filter =
        (Q100ESetFilter) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"),
                                        "SetUnhandledExceptionFilter");

    probe_begin(Q100E_ID);
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    if (set_filter != NULL && (role < Q100E_KID_TOP1 || role >= Q100E_KID_REC)) {
        set_filter(q100e_quiet_filter);
    }
    probe_start("kidc");
    probe_u32("role", role);
    probe_end();
    switch (role) {
    case Q100E_KID_FLAGS:
        q100e_kid_flags();
        break;
    case Q100E_KID_STUCK:
        q100e_kid_answer("stuck", q100e_raise_stuck, 0);
        break;
    case Q100E_KID_ARGS:
        q100e_kid_args();
        break;
    case Q100E_KID_DISP2:
    case Q100E_KID_DISP3:
    case Q100E_KID_DISP7:
        q100e_odd_answer = role == Q100E_KID_DISP2   ? Q100E_NESTED
                           : role == Q100E_KID_DISP3 ? Q100E_COLLIDED
                                                     : 7;
        q100e_kid_answer(role == Q100E_KID_DISP2   ? "disp2"
                         : role == Q100E_KID_DISP3 ? "disp3"
                                                   : "disp7",
                         q100e_raise_odd, 0);
        break;
    case Q100E_KID_NESTED:
        q100e_kid_answer("nested", q100e_raise_nested, Q100E_CODE_SECOND);
        break;
    case Q100E_KID_DIRECT:
        q100e_kid_direct();
        break;
    case Q100E_KID_EXIT:
        q100e_kid_whole("exit", NULL);
        break;
    case Q100E_KID_END:
        q100e_kid_whole("end", (Q100EFrame *) Q100E_CHAIN_END);
        break;
    case Q100E_KID_STATIC:
        q100e_kid_placed(0);
        break;
    case Q100E_KID_ODDFRAME:
        q100e_kid_placed(1);
        break;
    case Q100E_KID_AVWRITE:
    case Q100E_KID_AVREAD:
    case Q100E_KID_DIVIDE:
    case Q100E_KID_INT3:
    case Q100E_KID_UD2:
        q100e_kid_fault(role);
        break;
    case Q100E_KID_TOP1:
        q100e_kid_top(Q100E_FILTER_EXECUTE);
        break;
    case Q100E_KID_TOPM1:
        q100e_kid_top(Q100E_FILTER_CONTINUE);
        break;
    case Q100E_KID_TOP0:
        q100e_kid_top(Q100E_FILTER_SEARCH);
        break;
    case Q100E_KID_UEF:
        q100e_kid_uef();
        break;
    case Q100E_KID_REC:
        q100e_kid_phase("rec", q100e_rec_phase);
        break;
    case Q100E_KID_SEARCH:
        q100e_kid_phase("search", q100e_search_phase);
        break;
    case Q100E_KID_ORDER:
        q100e_kid_phase("order", q100e_order_phase);
        break;
    default:
        ExitProcess(Q100E_CODE | 0xEF);
    }
    ExitProcess(Q100E_CODE | role);
}

/* The phases first, then the cases in their numbers' order. */
static const DWORD q100e_kid_order[Q100E_KIDS] = {
    Q100E_KID_REC,    Q100E_KID_SEARCH,  Q100E_KID_ORDER,    Q100E_KID_FLAGS,  Q100E_KID_STUCK,
    Q100E_KID_ARGS,   Q100E_KID_DISP2,   Q100E_KID_DISP3,    Q100E_KID_DISP7,  Q100E_KID_NESTED,
    Q100E_KID_DIRECT, Q100E_KID_EXIT,    Q100E_KID_END,      Q100E_KID_STATIC, Q100E_KID_ODDFRAME,
    Q100E_KID_AVWRITE, Q100E_KID_AVREAD, Q100E_KID_DIVIDE,   Q100E_KID_INT3,   Q100E_KID_UD2,
    Q100E_KID_TOP1,   Q100E_KID_TOPM1,   Q100E_KID_TOP0,     Q100E_KID_UEF,
};

static void q100e_kids_phase(void)
{
    PROCESS_INFORMATION process;
    DWORD index;
    char arguments[32];
    DWORD role;
    DWORD code;
    int killed;
    BOOL spawned;

    probe_phase("kid");
    for (index = 0; index < Q100E_KIDS; index++) {
        role = q100e_kid_order[index];
        if (GetTickCount() - q100e_started >= Q100E_LATE_MS) {
            probe_start("late");
            probe_u32("role", role);
            probe_end();
            break;
        }
        lstrcpyA(arguments, Q100E_KID " ");
        probe_format_hex(arguments, (DWORD) lstrlenA(arguments), role);
        code = 0;
        killed = 0;
        spawned = probe_spawn_self(arguments, &process);
        if (spawned) {
            if (WaitForSingleObject(process.hProcess, Q100E_KID_MS) != WAIT_OBJECT_0) {
                TerminateProcess(process.hProcess, 0xDEAD);
                WaitForSingleObject(process.hProcess, 3000);
                killed = 1;
            }
            GetExitCodeProcess(process.hProcess, &code);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
        }
        probe_start("kid");
        probe_u32("role", role);
        probe_u32("spawned", (DWORD) spawned);
        probe_hex("code", code);
        probe_u32("killed", (DWORD) killed);
        probe_end();
    }
}

/* ---- the entry ------------------------------------------------------------------------------- */

void w95t_entry(void)
{
    HMODULE kernel = GetModuleHandleA("KERNEL32.DLL");
    Q100EFrame *head;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q100e_raise = GetProcAddress(kernel, "RaiseException");
    q100e_rtl_unwind = GetProcAddress(kernel, "RtlUnwind");
    if (probe_has_argument(Q100E_KID)) {
        if (q100e_raise == NULL || q100e_rtl_unwind == NULL) {
            ExitProcess(Q100E_CODE | 0xEC);
        }
        q100e_kid(probe_argument_hex(Q100E_KID));
    }
    q100e_started = GetTickCount();
    probe_begin(Q100E_ID);
    probe_env("start");
    head = q100e_head();
    probe_start("bind");
    probe_set("raise", (void *) q100e_raise);
    probe_set("unwind", (void *) q100e_rtl_unwind);
    probe_str("head", head == (Q100EFrame *) Q100E_CHAIN_END ? "end" : "frame");
    probe_end();
    probe_check(q100e_raise != NULL && q100e_rtl_unwind != NULL, "RaiseException and RtlUnwind");
    if (q100e_raise != NULL && q100e_rtl_unwind != NULL) {
        q100e_kids_phase();
    }
    probe_env("end");
    probe_finish();
}
