/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * DOSHOST.EXE, the DOS host (ADR-269, ADR-273). The kernel starts it for a
 * DOS program, whose whole file it finds read-only in its own arena (0xF029).
 * It lays out the program's low megabyte as Windows 95's DOS box laid it out,
 * runs the program in virtual-8086 mode, and serves DOS's calls through the
 * Win32 calls any console program makes. It ends with the program's code.
 * Some of DOS's calls are DOSHOST's alone, answered before the DOS layer it
 * shares with the Win16 host: memory's arena chain (dos_memory.c).
 *
 * Its console is any console program's (ADR-272), and it keeps Windows 95's
 * rules for a DOS program's window (W1 §8, PROVISIONAL until run 13): in its
 * starter's console it leaves the title alone and ends; in a window of its
 * own, titled with the program's name as the command spells it, it stays
 * "Finished - NAME" once the program has ended, until the window is closed.
 * A program Windows 95 knows by its file's name starts in such a window with
 * the settings APPS.INF keeps for it: its title, the directory it runs in
 * and the tail of a start that gives none (D2, W6; settings.c). The window
 * stays only for what the program left on its screen: a blank screen closes
 * it at once, and so does a setting that asks for it (D2, W4).
 * With no console at all it makes one, as Windows 95 gave DETACHED_PROCESS a
 * window all the same. Given standard handles that are not a console, an MZ
 * program writes into them, its window titled with its path, and ends at
 * once; a .COM writes to its console regardless (W2 §5, Q102RED).
 */

#include "win32.h"
#include "adlib.h"
#include "bios.h"
#include "bios_clock.h"
#include "bios_fonts.h"

#include "command.h"
#include "cpu.h"
#include "dos.h"
#include "dos_memory.h"
#include "dos_os.h"
#include "dos_process.h"
#include "dosfault.h"
#include "dpmi.h"
#include "chario.h"
#include "cmos.h"
#include "console_host.h"
#include "keyboard.h"
#include "long_os.h"
#include "longnames.h"
#include "machine.h"
#include "mouse.h"
#include "mouse_pointer.h"
#include "packet.h"
#include "packet_card.h"
#include "multiplex.h"
#include "screen.h"
#include "settings.h"
#include "sound_out.h"
#include "vesa.h"
#include "video.h"
#include "video_window.h"
#include "viewer.h"
#include "v86.h"
#include "xms.h"

#define SYSCALL_FOREIGN_PROGRAM 0xF029UL
#define SYSCALL_CONSOLE_ORIGIN 0xF02CUL
#define SYSCALL_CONSOLE_MIRROR 0xF030UL
#define SYSCALL_CONSOLE_RAW 0xF02EUL
#define SYSCALL_CONSOLE_RAW_READ 0xF031UL
#define VK_CANCEL 0x03U
#define VK_PAUSE 0x13U
/* How often the console's raw keys are asked for while the program computes, in milliseconds. */
#define RAW_POLL 10U
/* The scheduler's tick, in milliseconds and in the timer's counts. */
#define TICK 10U
#define TICK_COUNTS 11932U
/* The rest after a picture made of planes: so many times as long as it took, at least this. */
#define PICTURE_REST 4U
#define PICTURE_REST_MIN 25U
/* The records the console held before the program started, kept to type them in. */
#define TYPED_AHEAD 128U
#define TYPED_AHEAD_LATEST 1000U
#define TYPED_AHEAD_INTERVAL 55U
#define STDERR_HANDLE 2U
#define BREAK_VECTOR 0x23U
/* INT 67h's AH that asks for its status, and AX's upper half for a call it does not know. */
#define EMS_STATUS 0x40U
#define EMS_UNKNOWN 0x8400U
/* GetFileSize's answer for a handle with no size. */
#define INVALID_FILE_SIZE 0xFFFFFFFFUL
#define TAB_STOP 8U
/* What DOS's console writes with in a graphics mode, light grey. */
#define DOS_COLOUR 7U
#define ORIGIN_KIND 0xFFUL
#define ORIGIN_NONE 0UL
#define ORIGIN_OWN 2UL
#define ORIGIN_WINDOW 0x100UL
#define PROGRAM_MZ 1UL
#define PROGRAM_COM 2UL
#define PROGRAM_BATCH 4UL
#define PROGRAM_PIF 5UL
/* Room for the PATH a PIF's program is looked for on; a longer one is not walked. */
#define PATH_LIST_SIZE 1024U

/* Its own ends, past every code a DOS program can end with (PROVISIONAL). */
#define EXIT_NO_PROGRAM 0x100U
#define EXIT_NO_MEGABYTE 0x101U
#define EXIT_NOT_LOADED 0x102U
#define EXIT_NOT_RUN 0x103U
/* A batch file with no interpreter where COMSPEC names one (PROVISIONAL). */
#define EXIT_NO_INTERPRETER 0x104U

#define PATH_SIZE 260
#define NAME_SIZE 64
#define FINISHED "Finished - "
#define CLOSING "Closing - "
/* The exit code of a DOS program ended at its window's question (D2: 65413 on Windows 95). */
#define ENDED_AT_CLOSE 0xFF85U
/* And of one an exception ended, once its box is closed (D3: 65411). */
#define ENDED_BY_EXCEPTION 0xFF83U
/* What a DOS program's environment may hold, as DOS limits it. */
#define ENVIRONMENT_SIZE 0x8000

/* What 0xF029 answers: the program's kind, its file's address and its size. */
typedef struct
{
    DWORD kind;
    DWORD address;
    DWORD size;
} ForeignProgram;

/*
 * Where DOS's console text goes, by what its standard handle is. The screen
 * is the console the host is in, whatever the handle: Windows 95 showed
 * D1SCR's line in D1CON's console though D1CON handed it no handles.
 */
typedef enum
{
    /* The console: the screen, and the console's serial mirror. */
    StreamScreen,
    /* The serial device: the screen, and the device. */
    StreamBeside,
    /* A file, a pipe or a device opened by its name, a redirected MZ program's: there only. */
    StreamAway
} stream_kind_t;

/*
 * What DOSHOST's own calls keep. dos_os's entries take their context as a
 * DosHandles, so the handles come first.
 */
typedef struct
{
    DosHandles handles;
    DosMemory memory;
    DosProcesses processes;
    Machine machine;
    Video video;
    Screen screen;
    stream_kind_t output_kind;
    stream_kind_t error_kind;
    DosChars chars;
    DosMultiplex multiplex;
    DosLongNames long_names;
    DosMouse mouse;
    MousePointer pointer;
    DosXms xms;
    DosPacket packet;
    Dpmi dpmi;
    Viewer viewer;
    Cmos cmos;
    Adlib adlib;
    /* The program that asked for the PC's FM chip, which it holds until it ends. */
    uint16_t fm_psp;
    Dma dma;
    SoundBlaster card;
    /* The program that last told the card something. */
    uint16_t card_psp;
} DosHost;

/* Statics, so they start zeroed with no C runtime to zero them, and stay off the stack. */
static Vm vm;
static Dos dos;
static DosHost host;

/*
 * The keys (ADR-309). The console's raw keys are the program's from its
 * start; what the console held before it started is typed in after, a key at
 * a time as the BIOS's buffer has room, as Windows 95 gave D1RDK the records
 * written before its start and none written after. The typing starts when the
 * program first asks the BIOS for a key, so that hooks it sets up first see
 * every byte (PROVISIONAL: D1RDK read two such keys but hooked no INT 9), or
 * a second after its start at the latest: Windows 95's EDIT watches the
 * BIOS's buffer itself and asks for a key only once one is there (D1SPY:
 * 57 calls of 11h in its session), so it would never ask. Keys come as fast
 * as the buffer takes them, but a chord comes as a typist plays it: a tick
 * after a Shift, Ctrl or Alt goes down or up, and a tick before one goes up.
 * Given back to back, EDIT missed Alt+F, while D1CHR's twin reads with 06h
 * and 0Bh, which do not wait, the key after the one it just took
 * (PROVISIONAL: Windows 95's pace is unmeasured).
 */
static HANDLE keyboard_input = INVALID_HANDLE_VALUE;
static BOOL keys_raw;
static BOOL typing;
static DWORD raw_polled;
static INPUT_RECORD typed[TYPED_AHEAD];
static DWORD typed_count;
static DWORD typed_next;
static DWORD typing_by;
static DWORD typed_at;
static BOOL typed_modifier;
/* dos_os's table, with DOSHOST's own calls answered before DOS's. */
static DosOs host_os;
static char tail[COMMAND_TAIL_MAX + 1];
static char path[PATH_SIZE];
static char short_path[PATH_SIZE];
static char name[NAME_SIZE];
/* What a window of the program's own is titled: its name, or the title Windows 95 knows it by. */
static char window_title[NAME_SIZE];
static DosSettings settings;
/* Whether the console is the program's own, whose title it may set (168Eh). */
static BOOL own_console;
/* Whether that console's window was made for this program, the virtual machine's title its own. */
static BOOL own_window;
/* Whether there is such a window on the screen, which is told how its program does. */
static BOOL shown_window;
/* Whether the console the program is in has a window, whoever's it is. */
static BOOL console_window;
/*
 * What its own console's window is titled while the program runs: the title
 * it started with, then 168Eh's two as the window shows them.
 */
static char shown_title[PATH_SIZE];
/* A title after its state's words, "Closing - " or "Finished - ". */
static char state_title[sizeof(FINISHED) + PATH_SIZE];
/* Whether the window's title says that a close waits. */
static bool closing_shown;
static char environment[ENVIRONMENT_SIZE];
static uint8_t finished_code;

void mainCRTStartup(void);

/*
 * What only DOSHOST answers, before the DOS both hosts share: memory, the
 * BIOS's services and its clock, which the Win16 host keeps its own ways.
 */
/*
 * What Windows 95's DOS box printed where DOS's own handler met a divide
 * error, before the program ended: a blank line, then two (D1DIV, ANSWERS-D1
 * §12).
 */
static const char divide_words[] = "\r\nYour program caused a divide overflow error.\r\n"
                                   "If the problem persists, contact your program vendor.\r\n";

static void show_text(DosHost *own, const uint8_t *bytes, uint32_t count);

/* Whether an INT 21h call asks for a key, which starts the typing in of the keys typed ahead. */
static bool asks_for_key(uint8_t ah, const GuestRegs *regs, bool con)
{
    switch (ah) {
    case 0x01:
    case 0x07:
    case 0x08:
    case 0x0A:
    case 0x0B:
    case 0x0C:
        return true;
    case 0x06:
        return (regs->edx & 0xFFU) == 0xFFU;
    default:
        return con;
    }
}

/*
 * A start given a file as its input (D2's S01, T24 and SP8, its runner's
 * "in="): the box's keys come from it, a byte a key, each when the program
 * asks for one with none waiting, so a flush before a read loses none (T24:
 * PAUSE took the file's first byte). CR is Enter, and an LF right after it
 * is no key (S01: each line echoed with its CR alone). The file's end, or
 * NUL, gives no key (T22: CHOICE ended by its time-out).
 */
static HANDLE given_input;
static BOOL given_input_cr;

static void feed_given_input(Vm *guest)
{
    uint16_t code;
    uint8_t byte = 0;
    DWORD got = 0;
    BOOL after_cr;

    if (given_input == 0 || keyboard_peek(guest, &code)) {
        return;
    }
    do {
        if (!ReadFile(given_input, &byte, 1, &got, 0) || got == 0) {
            given_input = 0;
            return;
        }
        after_cr = given_input_cr;
        given_input_cr = byte == '\r';
    } while (byte == '\n' && after_cr);
    (void) keyboard_put_char(guest, byte);
}

/* INT 21h's stub, where a call ^C broke is made again, and the stack INT 23h's IRET leaves. */
#define DOS_CALL_STUB (0x21U * 2U)

static uint16_t break_sp;

/* Whether the vector's stub was reached, by a program that chains to it, or an INT made the call. */
static bool came_by_stub(const DosHost *own, const Vm *guest, const GuestRegs *regs)
{
    return regs->cs ==
           (guest->mode == CpuModeReal ? dos.stub_segment : dpmi_stub_selector(&own->dpmi));
}

/*
 * DOS's character calls (ADR-310): answered, or waited for and made again,
 * or, at ^C, INT 23h entered from the call, its return into the ROM, which
 * decides (ADR-331). The call's own frame lies under INT 23h's, as DOS has
 * it, so a handler that asks a question with such a call, and is entered again
 * by a ^C there, can drop INT 23h's frame and return from the call itself, the
 * carry set. A DPMI client's call is made again whatever INT 23h's handler
 * answers, unless DOS's own ends the program.
 */
static bool dos_character_call(DosHost *own, Vm *guest, GuestRegs *regs)
{
    uint8_t ah = (uint8_t) ((regs->eax >> 8) & 0xFFU);
    bool con = ah == 0x3F && dos_handle_is_con(guest, &dos, (uint16_t) regs->ebx);
    bool via_stub = came_by_stub(own, guest, regs);

    if (asks_for_key(ah, regs, con)) {
        typing = TRUE;
        /* 0Ch empties the buffer first: a key goes in once it has. */
        if (ah != 0x0C || own->chars.flushed) {
            feed_given_input(guest);
        }
    }
    switch (chars_call(&own->chars, guest, &dos, regs, con)) {
    case CharsWait:
        machine_wait_key(&own->machine, guest, regs, via_stub);
        return true;
    case CharsBreak:
        if (guest->mode == CpuModeProtected) {
            machine_call_again(guest, regs, via_stub);
            (void) dpmi_deliver(&own->dpmi, guest, regs, BREAK_VECTOR);
            return true;
        }
        if (!via_stub) {
            (void) cpu_interrupt_enter(guest, regs, dos.stub_segment, DOS_CALL_STUB);
        }
        break_sp = (uint16_t) regs->esp;
        (void) machine_break(guest, regs);
        return true;
    case CharsAnswered:
        return true;
    case CharsNotOurs:
    default:
        return false;
    }
}

static void hear_close(void);
static void tell_window(unsigned long word);
static void show_picture(bool at_once);
static unsigned long running_word(void);
static void show_title(void);

/*
 * The virtual machine's title, " - " and the application's, whichever are
 * there: what Windows 95 titled D1TITLE's window once it had set the
 * application's, "D1TITLE - D1 TITLE SET". In a window made for another,
 * which a program given handles runs in, the name stands before the
 * application's title (PROVISIONAL: not measured there). An application's
 * title emptied again leaves the virtual machine's alone, as at the start,
 * when D2's programs read it empty (PROVISIONAL: not measured once set).
 */
static void compose_title(void)
{
    const DosMultiplex *titles = &host.multiplex;
    const char *first = own_window ? titles->vm_title : name;

    if (!own_console) {
        return;
    }
    lstrcpynA(shown_title, first, MULTIPLEX_TITLE_SIZE);
    if (first[0] != '\0' && titles->app_title[0] != '\0') {
        lstrcatA(shown_title, " - ");
    }
    lstrcatA(shown_title, titles->app_title);
    show_title();
}

/* What the user has set for all DOS programs, which counts from the next that starts (ADR-719). */
static void take_options(void)
{
    vm.popf_restores = settings_popf_restores();
}

/*
 * While a program of the box runs another, the application's title is the
 * other's name, so the window reads "PARENT - CHILD", and the parent's comes
 * back at its end (D2's BT1, BT3: "TITLE - D2DRAW", "MS-DOS Prompt -
 * CHOICE"; PROVISIONAL for a Win32 console program, and past one level,
 * neither seen there). A box given handles keeps its title through DOS
 * programs, and takes a Win32 console program's name for good (T05, T09,
 * S06: "D2CON").
 */
#define TITLES_KEPT 8U

static char titles_kept[TITLES_KEPT][MULTIPLEX_TITLE_SIZE];
static uint32_t titles_depth;

static void program_runs(void *context, const char *child, bool windows)
{
    DosMultiplex *titles = &host.multiplex;

    (void) context;
    if (child != NULL) {
        take_options();
    }
    if (!own_window) {
        if (child != NULL && windows && own_console) {
            lstrcpynA(shown_title, child, sizeof(shown_title));
            show_title();
        }
        return;
    }
    if (child != NULL) {
        if (titles_depth < TITLES_KEPT) {
            lstrcpynA(titles_kept[titles_depth], titles->app_title, MULTIPLEX_TITLE_SIZE);
        }
        titles_depth++;
        lstrcpynA(titles->app_title, child, MULTIPLEX_TITLE_SIZE);
    } else {
        if (titles_depth == 0) {
            return;
        }
        titles_depth--;
        if (titles_depth < TITLES_KEPT) {
            lstrcpynA(titles->app_title, titles_kept[titles_depth], MULTIPLEX_TITLE_SIZE);
        }
    }
    compose_title();
}

static uint32_t on_tick_count(void *context)
{
    DosHost *own = context;

    return machine_count(&own->machine, &vm);
}

/* The PC's time set, and the BIOS's count with it. */
static bool on_time_set(void *context, const DosTime *time)
{
    DosHost *own = context;
    bool set = dos_os_time_set(context, time);

    if (set) {
        machine_set_count(&own->machine, bios_ticks_at(time));
    }

    return set;
}

static bool on_dos_interrupt(void *context, Vm *guest, uint8_t vector, GuestRegs *regs,
                             cpu_next_t *next_out)
{
    DosHost *own = context;
    uint8_t function;
    bool answered;

    switch (vector) {
    /* DOS's own ^C handler: the program ends (PROVISIONAL: the exit code was not measured). */
    case 0x23:
        *next_out =
            dos_process_end(&own->processes, guest, &dos, &own->memory, regs, 0, DOS_END_BREAK);
        return true;
    /* DOS's own handler met a divide error: the words, then the end with 0 (PROVISIONAL: D1 lost it). */
    case 0x00:
        show_text(own, (const uint8_t *) divide_words, sizeof(divide_words) - 1U);
        *next_out =
            dos_process_end(&own->processes, guest, &dos, &own->memory, regs, 0, DOS_END_NORMAL);
        return true;
    case 0x20:
        *next_out =
            dos_process_end(&own->processes, guest, &dos, &own->memory, regs, 0, DOS_END_NORMAL);
        return true;
    /* DX is the bytes kept from the PSP on, in paragraphs begun. */
    case 0x27:
        *next_out = dos_process_keep(&own->processes, guest, &dos, &own->memory, regs, 0,
                                     (uint16_t) (((regs->edx & 0xFFFFU) + 15U) / 16U));
        return true;
    case 0x21:
        if (dos_process_call(&own->processes, guest, &dos, &own->memory, regs, next_out)) {
            dos_note_failure(&dos, regs);
            return true;
        }
        if (dos_character_call(own, guest, regs)) {
            answered = true;
            break;
        }
        answered = multiplex_dos_call(guest, regs) ||
                   dos_memory_call(guest, &own->memory, dos.psp, regs) ||
                   long_names_call(&own->long_names, guest, &dos, regs);
        if (answered) {
            dos_note_failure(&dos, regs);
        }
        break;
    /* The mouse's driver (ADR-316): a call it does not know is DOS's, which says so. */
    case 0x33:
        answered = mouse_call(&own->mouse, guest, regs, MACHINE_ROM_MOUSE_HANDLER);
        pointer_follow(&own->pointer, &own->mouse, &own->video, guest);
        break;
    case 0x2F:
        if (dpmi_found(guest, regs)) {
            answered = true;
            break;
        }
        switch (multiplex_call(&own->multiplex, guest, regs)) {
        case MultiplexIdle:
            machine_idle(&own->machine);
            answered = true;
            break;
        case MultiplexCloseAware:
            hear_close();
            tell_window(own->multiplex.close_aware ? CONSOLE_HOST_CLOSE_AWARE : running_word());
            answered = true;
            break;
        /*
         * The virtual machine's title, " - " and the application's, whichever
         * are there: what Windows 95 titled D1TITLE's window once it had set
         * the application's, "D1TITLE - D1 TITLE SET". In a window made for
         * another, which a program given handles runs in, the name stands
         * before the application's title (PROVISIONAL: not measured there).
         * An application's title emptied again leaves the virtual machine's
         * alone, as at the start, when D2's programs read it empty
         * (PROVISIONAL: not measured once set).
         */
        case MultiplexTitled:
            compose_title();
            answered = true;
            break;
        case MultiplexAnswered:
            answered = true;
            break;
        case MultiplexNotOurs:
        default:
            answered = false;
            break;
        }
        break;
    case 0x1A:
        function = (uint8_t) (regs->eax >> 8);
        answered = bios_clock_call(&host_os, own, regs);
        /* A day's end that the data area's count passed is told once; a count set forgets it. */
        if (function <= 0x01) {
            uint8_t passed = machine_day_passed(guest);

            regs->eax |= function == 0x00 ? passed : 0U;
        }
        break;
    /*
     * The driver sees a mode set, takes its pointer off the picture before it,
     * and has it on the new one if it was shown (PROVISIONAL: not asked).
     */
    case 0x10:
        if (!video_sets_mode(regs)) {
            answered = video_call(&own->video, guest, regs);
            break;
        }
        pointer_lift(&own->pointer, &own->mouse, &own->video, guest);
        answered = video_call(&own->video, guest, regs);
        mouse_follow_mode(&own->mouse, guest);
        pointer_follow(&own->pointer, &own->mouse, &own->video, guest);
        break;
    /*
     * Expanded memory: there is none, and no driver to be found by its name,
     * but its status is good and any other call unknown, VCPI's DE00h too
     * (D3INFO; PROVISIONAL: those two alone were asked).
     */
    case 0x67:
        regs->eax = (regs->eax & ~0xFF00U) |
                    (((regs->eax >> 8) & 0xFFU) == EMS_STATUS ? 0U : EMS_UNKNOWN);
        answered = true;
        break;
    case 0x16:
        typing = TRUE;
        switch ((regs->eax >> 8) & 0xFFU) {
        case 0x00:
        case 0x01:
        case 0x10:
        case 0x11:
            feed_given_input(guest);
            break;
        default:
            break;
        }
        switch (keyboard_call(guest, regs)) {
        case KeyboardWait:
            machine_wait_key(&own->machine, guest, regs, came_by_stub(own, guest, regs));
            answered = true;
            break;
        case KeyboardAnswered:
            answered = true;
            break;
        case KeyboardNotOurs:
        default:
            answered = false;
            break;
        }
        break;
    /* Ctrl+Break's INT 1Bh: DOS's handler marks it for the next call that checks for ^C. */
    case 0x1B:
        chars_ctrl_break(&own->chars);
        answered = true;
        break;
    /* A device's that nobody has hooked, else a call of the BIOS's. */
    default:
        answered = pc_unclaimed(&own->machine.pc, vector) || bios_call(guest, vector, regs);
        break;
    }
    if (answered) {
        *next_out = CpuGoOn;
    }

    return answered;
}

/* The bytes to the console's serial mirror, without drawing them (0xF030). */
static void mirror(HANDLE output, const uint8_t *bytes, uint32_t count)
{
    DWORD block[3] = {(DWORD) output, (DWORD) bytes, count};
    unsigned long id = SYSCALL_CONSOLE_MIRROR;
    const void *argument = block;

    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(argument) : : "edx", "memory", "cc");
}

static BOOL console_output(HANDLE handle)
{
    CONSOLE_SCREEN_BUFFER_INFO info;

    return GetConsoleScreenBufferInfo(handle, &info);
}

/*
 * The serial device every process starts with: a character device that is no
 * console and answers no size, where a device opened by its name answers one
 * (NUL's 0 on Windows 95). It has no Windows 95 counterpart and stands for
 * the screen, never for a redirection.
 */
static BOOL serial_device(HANDLE handle)
{
    return !console_output(handle) && GetFileType(handle) == FILE_TYPE_CHAR &&
           GetFileSize(handle, 0) == INVALID_FILE_SIZE;
}

static stream_kind_t stream_kind(HANDLE handle)
{
    if (console_output(handle)) {
        return StreamScreen;
    }

    return serial_device(handle) ? StreamBeside : StreamAway;
}

/*
 * Into video memory through the BIOS's teletype, DOS expanding TAB to the
 * next eighth column (D1CHR), unless the program set CON to binary.
 */
static void teletype(DosHost *own, const uint8_t *bytes, uint32_t count, bool binary)
{
    uint8_t page = 0;

    (void) cpu_low_read(&vm, 0x40, 0x62, &page, 1);
    for (uint32_t at = 0; at < count; at++) {
        if (binary || bytes[at] != '\t') {
            (void) video_teletype(&own->video, &vm, bytes[at], page, DOS_COLOUR);
            continue;
        }

        uint8_t column = 0;

        (void) cpu_low_read(&vm, 0x40, (uint16_t) (0x50U + 2U * page), &column, 1);
        do {
            (void) video_teletype(&own->video, &vm, ' ', page, DOS_COLOUR);
        } while (++column % TAB_STOP != 0);
    }
}

/* To the log beside the screen: the device a program started with, or @p output's console's. */
static void log_text(DosHost *own, HANDLE output, const uint8_t *bytes, uint32_t count)
{
    uint32_t written = 0;

    if (own->output_kind == StreamBeside) {
        (void) dos_os_write(own, 1, bytes, count, &written);
    } else {
        mirror(output, bytes, count);
    }
}

/*
 * Text DOS shows itself, through the CON device rather than handle 1: on the
 * screen, and wherever the program's text goes besides, but never into a
 * redirected program's file.
 */
static void show_text(DosHost *own, const uint8_t *bytes, uint32_t count)
{
    if (own->screen.shown) {
        teletype(own, bytes, count, false);
    }
    if (own->output_kind != StreamAway) {
        log_text(own, own->handles.output, bytes, count);
    }
}

/*
 * DOS's console output: on the screen, unless it was redirected to a file
 * or a pipe, and to wherever the stream goes besides, the console's serial
 * mirror for a console, as WriteConsoleA would send it, or the device.
 */
static bool write_con(DosHost *own, uint16_t handle, const uint8_t *bytes, uint32_t count,
                      uint32_t *written_out, bool binary)
{
    stream_kind_t kind = handle == STDERR_HANDLE ? own->error_kind : own->output_kind;

    if (!own->screen.shown || kind == StreamAway) {
        return dos_os_write(own, handle, bytes, count, written_out);
    }
    teletype(own, bytes, count, binary);
    if (kind == StreamBeside) {
        return dos_os_write(own, handle, bytes, count, written_out);
    }
    mirror(handle == STDERR_HANDLE ? own->handles.error : own->handles.output, bytes, count);
    *written_out = count;

    return true;
}

static bool on_write(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                     uint32_t *written_out)
{
    return write_con(context, handle, bytes, count, written_out, false);
}

static bool on_write_binary(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                            uint32_t *written_out)
{
    return write_con(context, handle, bytes, count, written_out, true);
}

static bool on_port_in(void *context, uint16_t port, uint8_t *value_out)
{
    DosHost *own = context;

    if (machine_port_in(&own->machine, port, value_out) ||
        adlib_port_in(&own->adlib, port, value_out) ||
        soundblaster_port_in(&own->card, port, value_out) ||
        cmos_port_in(&own->cmos, port, value_out)) {
        return true;
    }
    if (!vga_port_in(&own->video.card, port, value_out)) {
        return false;
    }
    /*
     * The program saw the retrace that takes the start it wrote. What it
     * draws next goes where the last picture was, so this one is shown now.
     */
    if (own->video.card.start_taken) {
        own->video.card.start_taken = false;
        show_picture(true);
    }

    return true;
}

static bool on_port_out(void *context, uint16_t port, uint8_t value)
{
    DosHost *own = context;

    if (machine_port_out(&own->machine, port, value) || adlib_port_out(&own->adlib, port, value) ||
        cmos_port_out(&own->cmos, port, value)) {
        return true;
    }
    if (soundblaster_port_out(&own->card, port, value)) {
        own->card_psp = dos.psp;
        return true;
    }
    if (!vga_port_out(&own->video.card, port, value)) {
        return false;
    }
    video_port_written(&own->video, port);

    return true;
}

/* The timer's own counts, 1193182 a second, for the card's retrace. */
static uint32_t clock_counts(void *context)
{
    DWORD count[2] = {0, 0};

    (void) context;
    (void) QueryPerformanceCounter(count);

    return count[0];
}

/* The card's memory, which another program shows (ADR-360). */
static uint8_t *card_memory(void *context, uint32_t size)
{
    DosHost *own = context;

    return viewer_memory(&own->viewer, size);
}

static bool card_window(void *context, uint32_t offset)
{
    DosHost *own = context;

    return viewer_window(&own->viewer, offset);
}

/* What was at B800h when a CGA's picture was last made. */
static uint8_t cga[PICTURE_CGA_SIZE];

/* What is there now; whether it is something else. */
static bool take_cga(void)
{
    static uint32_t now[PICTURE_CGA_SIZE / sizeof(uint32_t)];
    bool changed = false;

    if (!cpu_low_read(&vm, VIDEO_SEGMENT, 0, now, sizeof(now))) {
        return false;
    }
    for (DWORD at = 0; at < sizeof(now) / sizeof(now[0]); at++) {
        volatile uint32_t *was = (volatile uint32_t *) &cga[at * sizeof(now[0])];

        if (*was != now[at]) {
            *was = now[at];
            changed = true;
        }
    }

    return changed;
}

/*
 * A picture of planes is made anew where something may have changed it, a
 * plane open at A000h being drawn in unseen. Making one takes a share of the
 * program's own time, so there is a rest after it, longer where it took longer.
 */
static bool make_picture(const Picture *picture, bool at_once)
{
    static DWORD made_at;
    static DWORD rest;
    DWORD now = GetTickCount();

    if (!host.video.drawn && host.video.window == VIDEO_WINDOW_CLOSED) {
        return true;
    }
    if (!at_once && now - made_at < rest) {
        return false;
    }
    if (picture->kind == PictureOfCga) {
        if (take_cga() || host.video.drawn) {
            picture_from_cga(&host.video.card, cga, host.video.memory, picture);
        }
    } else {
        picture_from_planes(&host.video.card, host.video.memory, picture);
    }
    host.video.drawn = false;
    made_at = GetTickCount();
    rest = (made_at - now) * PICTURE_REST;
    if (rest < PICTURE_REST_MIN) {
        rest = PICTURE_REST_MIN;
    }

    return true;
}

/* The picture the card shows by now, or that it shows none, to the program that shows it. */
static void show_picture(bool at_once)
{
    Picture picture;
    bool shown = picture_shape(&host.video.card, &picture);

    if (shown && picture.kind != PictureThere && !make_picture(&picture, at_once)) {
        return;
    }
    viewer_show(&host.viewer, shown ? &picture : NULL, &host.video.card, console_window);
}

static void card_moved(void *context)
{
    (void) context;
    show_picture(true);
}

/*
 * A wait to the count. A sleep ends with a tick of the scheduler's, no later
 * than asked while there is a tick's time left; then the others have what is
 * left, whoever shows the picture first of all.
 */
static void card_wait(void *context, uint32_t counts)
{
    uint32_t from = clock_counts(context);
    uint32_t gone = 0;

    while (gone < counts) {
        Sleep(counts - gone >= TICK_COUNTS ? TICK : 0);
        gone = clock_counts(context) - from;
    }
}

static const VideoHost video_host = {clock_counts, card_memory, card_window, card_moved, card_wait};

static uint32_t fm_open(void *context)
{
    DosHost *own = context;

    own->fm_psp = dos.psp;

    return sound_fm_open();
}

static bool fm_write(void *context, uint16_t number, uint8_t value)
{
    (void) context;

    return sound_fm_write(number, value);
}

static void fm_close(void *context)
{
    (void) context;
    sound_fm_close();
}

static const AdlibHost adlib_host = {fm_open, fm_write, fm_close, clock_counts};

static uint32_t clock_now(void *context)
{
    (void) context;

    return GetTickCount();
}

/* The guest idles with its interrupts on: the host sleeps until its next tick. */
/* The program a packet driver's handle belongs to. */
static uint16_t program_now(void *context)
{
    (void) context;

    return dos.psp;
}

static void clock_wait(void *context, uint32_t until)
{
    DWORD now = GetTickCount();

    (void) context;
    if ((LONG) (until - now) > 0) {
        packet_card_wait(until - now);
    }
}

/*
 * The screen, and the title where the close command's state changed under
 * it: the close box only marks its close, on a thread of its own, and the
 * program takes it back between two flushes.
 */
static void clock_flush(void *context)
{
    (void) context;
    screen_flush(&host.screen, &vm, &host.video);
    show_picture(false);
    if (own_console && closing_shown != host.multiplex.close_asked) {
        show_title();
    }
}

/* A Windows program's command line, at most. */
#define DOS_WINDOWS_LINE 260U

static void keys_take(BOOL take);

/* A DOS handle's host file as a Windows program's handle: an inheritable copy, NUL opened. */
static HANDLE windows_handle(uint32_t file, HANDLE own, BOOL *made_out)
{
    SECURITY_ATTRIBUTES inherited = {sizeof(SECURITY_ATTRIBUTES), 0, TRUE};
    HANDLE copy = INVALID_HANDLE_VALUE;

    *made_out = FALSE;
    if (file == DOS_HOST_CON) {
        return own;
    }
    if (file == DOS_HOST_NUL) {
        copy = CreateFileA("NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           &inherited, OPEN_EXISTING, 0, 0);
    } else if (!DuplicateHandle(GetCurrentProcess(), (HANDLE) file, GetCurrentProcess(), &copy, 0,
                                TRUE, DUPLICATE_SAME_ACCESS)) {
        copy = INVALID_HANDLE_VALUE;
    }
    *made_out = copy != INVALID_HANDLE_VALUE;

    return *made_out ? copy : own;
}

/*
 * A Windows program a DOS program starts (ADR-324). A console program runs
 * in the box's console and is waited for, as Windows 95's box ran T17's: the
 * screen is flushed and the keys given back first, and after it the
 * console's cells and cursor are the screen's again. Any other runs beside
 * the box, and its code is 0. DOS's error for a start that failed.
 */
static uint16_t start_windows(void *context, const DosWindowsStart *start, uint32_t *code_out)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    HANDLE given[3];
    BOOL made[3];
    HANDLE own[3] = {GetStdHandle(STD_INPUT_HANDLE), host.handles.output, host.handles.error};
    static char line[DOS_WINDOWS_LINE];
    BOOL raw = keys_raw;
    DWORD code = 0;
    BOOL started;

    (void) context;
    *code_out = 0;
    lstrcpynA(line, start->command_line, sizeof(line));
    for (int handle = 0; handle < 3; handle++) {
        given[handle] = windows_handle(start->handles[handle], own[handle], &made[handle]);
    }
    for (DWORD at = 0; at < sizeof(startup); at++) {
        ((char *) &startup)[at] = 0;
    }
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = given[0];
    startup.hStdOutput = given[1];
    startup.hStdError = given[2];
    if (start->console) {
        screen_flush(&host.screen, &vm, &host.video);
        keys_take(FALSE);
    }
    started = CreateProcessA(start->path, line, 0, 0, TRUE, 0, (void *) start->environment, 0,
                             &startup, &process);

    DWORD error = started ? 0 : GetLastError();

    if (started) {
        if (start->console) {
            (void) WaitForSingleObject(process.hProcess, INFINITE);
            (void) GetExitCodeProcess(process.hProcess, &code);
            *code_out = code;
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    if (start->console) {
        screen_take_back(&host.screen, &vm, &host.video);
        if (raw) {
            keys_take(TRUE);
        }
    }
    for (int handle = 0; handle < 3; handle++) {
        if (made[handle]) {
            CloseHandle(given[handle]);
        }
    }

    if (started) {
        return 0;
    }

    return (uint16_t) (error != 0 && error < 0x100U ? error : DOS_ERROR_FILE_NOT_FOUND);
}

static unsigned long raw_call(unsigned long id, unsigned long ecx, unsigned long edx)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(ecx), "+d"(edx) : : "memory", "cc");

    return id;
}

/* The console's keys raw, or given back; the console's own records taken as keys typed ahead. */
static void keys_take(BOOL take)
{
    DWORD waiting = 0;

    if (keyboard_input == INVALID_HANDLE_VALUE) {
        return;
    }
    if (!take) {
        if (keys_raw) {
            (void) raw_call(SYSCALL_CONSOLE_RAW, (unsigned long) keyboard_input, 0);
            keys_raw = FALSE;
        }
        return;
    }
    keys_raw = raw_call(SYSCALL_CONSOLE_RAW, (unsigned long) keyboard_input, 1) != 0;
    typing_by = GetTickCount() + TYPED_AHEAD_LATEST;
    if (GetNumberOfConsoleInputEvents(keyboard_input, &waiting) && waiting != 0 &&
        !ReadConsoleInputA(keyboard_input, typed, waiting < TYPED_AHEAD ? waiting : TYPED_AHEAD,
                           &typed_count)) {
        typed_count = 0;
    }
}

/* Whether a record is a Shift's, a Ctrl's or an Alt's. */
static BOOL is_modifier(const INPUT_RECORD *record)
{
    WORD key = record->Event.KeyEvent.wVirtualKeyCode;

    return record->EventType == KEY_EVENT && (key == VK_SHIFT || key == VK_CONTROL || key == VK_MENU);
}

/* A record's key into the keyboard: a press or release, or Pause and Ctrl+Break whole. */
static void give_key(const INPUT_RECORD *record)
{
    const KEY_EVENT_RECORD *key = &record->Event.KeyEvent;

    if (record->EventType != KEY_EVENT) {
        return;
    }
    if (key->wVirtualKeyCode == VK_PAUSE || key->wVirtualKeyCode == VK_CANCEL) {
        if (key->bKeyDown) {
            (void) (key->wVirtualKeyCode == VK_PAUSE ? machine_key_pause(&host.machine)
                                                     : machine_key_break(&host.machine));
        }
        return;
    }
    (void) machine_key(&host.machine, (uint8_t) key->wVirtualScanCode,
                       (key->dwControlKeyState & ENHANCED_KEY) != 0, key->bKeyDown != FALSE);
}

static uint16_t buttons_of(const MOUSE_EVENT_RECORD *pointer)
{
    return (uint16_t) (((pointer->dwButtonState & FROM_LEFT_1ST_BUTTON_PRESSED) != 0 ? MOUSE_LEFT
                                                                                      : 0U) |
                       ((pointer->dwButtonState & RIGHTMOST_BUTTON_PRESSED) != 0 ? MOUSE_RIGHT
                                                                                  : 0U));
}

/* What the console's window gives: keys, and the cell the pointer is in. */
static void take_console_records(void)
{
    INPUT_RECORD got[8];
    unsigned long block[3] = {(unsigned long) keyboard_input, (unsigned long) got,
                              sizeof(got) / sizeof(got[0])};
    unsigned long count = raw_call(SYSCALL_CONSOLE_RAW_READ, (unsigned long) block, 0);

    for (unsigned long at = 0; at < count; at++) {
        if (got[at].EventType == MOUSE_EVENT) {
            const MOUSE_EVENT_RECORD *pointer = &got[at].Event.MouseEvent;

            mouse_record(&host.mouse, (uint16_t) pointer->dwMousePosition.X,
                         (uint16_t) pointer->dwMousePosition.Y, buttons_of(pointer));
        } else {
            give_key(&got[at]);
        }
    }
}

/* The mouse on the picture: how far it went, or in a window the pixel it is on. */
static void take_pointer(const MOUSE_EVENT_RECORD *pointer)
{
    MousePixel pixel = {(uint16_t) pointer->dwMousePosition.X,
                        (uint16_t) pointer->dwMousePosition.Y, 0, 0};
    Picture picture;

    if ((pointer->dwEventFlags & DOS_VIEW_PLACE) == 0) {
        mouse_moved(&host.mouse, &vm, pointer->dwMousePosition.X, pointer->dwMousePosition.Y,
                    buttons_of(pointer));
        return;
    }
    if (picture_shape(&host.video.card, &picture)) {
        pixel.width = (uint16_t) picture.width;
        pixel.height = (uint16_t) picture.height;
    }
    mouse_placed(&host.mouse, &vm, &pixel, buttons_of(pointer));
}

/* What the picture's window gives: keys, and what the mouse does. */
static void take_viewer_records(void)
{
    INPUT_RECORD record;

    while (!mouse_behind(&host.mouse) && viewer_record(&host.viewer, &record)) {
        if (record.EventType == MOUSE_EVENT) {
            take_pointer(&record.Event.MouseEvent);
            pointer_follow(&host.pointer, &host.mouse, &host.video, &vm);
        } else {
            give_key(&record);
        }
    }
}

static void clock_keys(void *context, uint32_t now)
{
    (void) context;
    if (now - raw_polled >= RAW_POLL) {
        raw_polled = now;
        show_picture(false);
        if (keys_raw) {
            take_console_records();
        }
        take_viewer_records();
        /* The picture's window was all there was to see of the program: gone, it is closed. */
        if (viewer_gone(&host.viewer)) {
            ExitProcess(ENDED_AT_CLOSE);
        }
    }
    if (!typing && typed_next < typed_count && (int32_t) (now - typing_by) >= 0) {
        typing = TRUE;
    }
    if (typing && typed_next < typed_count && machine_keys_ready(&host.machine, &vm)) {
        const INPUT_RECORD *next = &typed[typed_next];
        BOOL modifier = is_modifier(next);

        if ((typed_modifier || (modifier && !next->Event.KeyEvent.bKeyDown)) &&
            now - typed_at < TYPED_AHEAD_INTERVAL) {
            return;
        }
        typed_at = now;
        typed_modifier = modifier;
        typed_next++;
        give_key(next);
    }
}

/*
 * INT 23h's handler has returned, as DOS takes it (ADR-331): with the stack it
 * was given, an IRET, the call is made again; with any other, a far return left
 * the FLAGS, which are dropped, and the handler's carry ends the program, its
 * parent reading type 1, or has the call made again. One stack is kept to
 * compare with: a ^C inside the handler leaves its own there, and the
 * handler's far return is still seen.
 */
static cpu_next_t on_break_returned(void *context, Vm *guest, GuestRegs *regs)
{
    (void) context;
    if ((uint16_t) regs->esp != break_sp) {
        regs->esp = (regs->esp & 0xFFFF0000U) | (uint16_t) (regs->esp + 2U);
        if ((regs->eflags & CPU_FLAG_CARRY) != 0) {
            return dos_process_end(&host.processes, guest, &dos, &host.memory, regs, 0,
                                   DOS_END_BREAK);
        }
    }
    regs->cs = dos.stub_segment;
    regs->eip = DOS_CALL_STUB;

    return CpuGoOn;
}

/* What the guest does to the card's window while that is closed. */
static bool on_card_fault(void *context, Vm *guest, CpuEvent *event, GuestRegs *regs)
{
    (void) context;

    return video_window_fault(&host.video, guest, event, regs);
}

static const MachineClock machine_clock = {clock_now,     clock_wait,  NULL,
                                           clock_flush,   clock_keys,  on_break_returned,
                                           on_card_fault, clock_counts};

/* The data area's ticks for the time of day now. */
static uint32_t ticks_now(void)
{
    SYSTEMTIME now;

    GetLocalTime(&now);

    return bios_ticks_of(((now.wHour * 60UL + now.wMinute) * 60UL + now.wSecond) * 1000UL +
                         now.wMilliseconds);
}

/* GetFileSize's failure. */
#define NO_FILE_SIZE 0xFFFFFFFFUL

/* A batch file Windows started: COMSPEC's interpreter and the batch file's own short path. */
static char interpreter[PATH_SIZE];
static char batch_short[PATH_SIZE];

/*
 * A program's file read whole, as the kernel gives a program's: an MZ by its
 * first bytes, a .COM image otherwise, whatever its name.
 */
static BOOL read_program(const char *file_path, ForeignProgram *program)
{
    HANDLE file;
    DWORD size;
    DWORD got = 0;
    const uint8_t *bytes = 0;

    file = CreateFileA(file_path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    size = GetFileSize(file, 0);
    if (size != 0 && size != NO_FILE_SIZE) {
        bytes = VirtualAlloc(0, size, MEM_COMMIT, PAGE_READWRITE);
    }
    if (bytes == 0 || !ReadFile(file, (void *) bytes, size, &got, 0) || got != size) {
        CloseHandle(file);
        return FALSE;
    }
    CloseHandle(file);
    program->kind = (bytes[0] == 'M' && bytes[1] == 'Z') || (bytes[0] == 'Z' && bytes[1] == 'M')
                        ? PROGRAM_MZ
                        : PROGRAM_COM;
    program->address = (DWORD) bytes;
    program->size = size;

    return TRUE;
}

/*
 * A batch file Windows starts runs as Windows 95 ran one: COMSPEC's
 * interpreter is the program, its file read whole as the kernel gives a
 * program's, and the batch file goes to it with /C (D2's B01, B02).
 * False where COMSPEC names no file there is.
 */
static BOOL take_interpreter(ForeignProgram *program)
{
    if (GetEnvironmentVariableA("COMSPEC", interpreter, sizeof(interpreter)) == 0 ||
        !read_program(interpreter, program)) {
        return FALSE;
    }
    lstrcpynA(batch_short, short_path, sizeof(batch_short));

    return TRUE;
}

/* Whether @p file_path names a file, a directory not counting. */
static BOOL file_there(const char *file_path)
{
    DWORD attributes = GetFileAttributesA(file_path);

    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

/*
 * The program a PIF names, as a full path into @p found_out: as it is named
 * when that names a file, from the current directory, which is the PIF's
 * own by then (D2's V21: "D2APP.EXE" ran from the directory the file gave),
 * else from the PATH's directories in turn (PROVISIONAL: only V21 measured).
 */
static BOOL find_named(const char *named, char *found_out, DWORD size)
{
    static char list[PATH_LIST_SIZE];
    char tried[PATH_SIZE];
    DWORD named_length = 0;
    char *part;

    if (named[0] == '\0') {
        return FALSE;
    }
    if (file_there(named)) {
        return GetFullPathNameA(named, size, found_out, &part) != 0;
    }
    for (; named[named_length] != '\0'; named_length++) {
        if (named[named_length] == '\\' || named[named_length] == ':') {
            return FALSE;
        }
    }
    if (GetEnvironmentVariableA("PATH", list, sizeof(list)) >= sizeof(list)) {
        return FALSE;
    }
    for (const char *at = list; *at != '\0';) {
        DWORD length = 0;

        while (at[length] != '\0' && at[length] != ';') {
            length++;
        }
        if (length != 0 && length + 1 + named_length < sizeof(tried)) {
            DWORD folder = 0;

            for (; folder < length; folder++) {
                tried[folder] = at[folder];
            }
            /* A drive's root ends in one; with two it would be another computer's. */
            if (tried[folder - 1] != '\\') {
                tried[folder++] = '\\';
            }
            lstrcpyA(tried + folder, named);
            if (file_there(tried)) {
                return GetFullPathNameA(tried, size, found_out, &part) != 0;
            }
        }
        at += length;
        if (*at == ';') {
            at++;
        }
    }

    return FALSE;
}

/* Whether @p file_path ends in .BAT, in any case. */
static BOOL batch_named(const char *file_path)
{
    DWORD length = 0;

    while (file_path[length] != '\0') {
        length++;
    }

    return length >= 4 && file_path[length - 4] == '.' && (file_path[length - 3] | 0x20) == 'b' &&
           (file_path[length - 2] | 0x20) == 'a' && (file_path[length - 1] | 0x20) == 't';
}

/*
 * A program information file Windows starts: the program it names runs with
 * the file's settings, all of them, the directory first (D2's W9: V02 ran in
 * the file's directory, V03 with its 386 section's parameters, V04 titled by
 * the file's own name, V21 found in the directory the file gave). A start's
 * own tail replaces the file's parameters, as take_settings has it. A batch
 * file the PIF names goes through COMSPEC as one Windows starts (PROVISIONAL:
 * D2's ran COMMAND.COM /C itself, V17). False where the file is no PIF or
 * names no file there is (PROVISIONAL: not measured).
 */
static BOOL take_pif(ForeignProgram *program)
{
    PifFile pif;

    if (!pif_read((const uint8_t *) program->address, program->size, &pif)) {
        return FALSE;
    }
    settings_from_pif(&pif, &settings);
    if (settings.directory[0] != '\0') {
        SetCurrentDirectoryA(settings.directory);
    }
    if (!find_named(pif.program, path, sizeof(path))) {
        return FALSE;
    }
    if (GetShortPathNameA(path, short_path, sizeof(short_path)) == 0) {
        lstrcpynA(short_path, path, sizeof(short_path));
    }
    if (batch_named(path)) {
        program->kind = PROGRAM_BATCH;
        return TRUE;
    }

    return read_program(path, program);
}

/*
 * The interpreter's tail: /C and the batch file's short path, which %0
 * reads, before the start's own tail, as many characters as DOS's tail
 * holds (D2's B02: a quoted long path's %0 was its short form).
 */
static void batch_tail(void)
{
    char rest[sizeof(tail)];
    DWORD at = 0;

    lstrcpynA(rest, tail, sizeof(rest));
    for (const char *c = " /C "; *c != '\0' && at + 1 < sizeof(tail); c++) {
        tail[at++] = *c;
    }
    for (const char *c = batch_short; *c != '\0' && at + 1 < sizeof(tail); c++) {
        tail[at++] = *c;
    }
    for (const char *c = rest; *c != '\0' && at + 1 < sizeof(tail); c++) {
        tail[at++] = *c;
    }
    tail[at] = '\0';
}

static BOOL foreign_program(ForeignProgram *program)
{
    DWORD answer = SYSCALL_FOREIGN_PROGRAM;
    ForeignProgram *block = program;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(block) : : "edx", "memory", "cc");

    return answer == 1 && (program->kind == PROGRAM_MZ || program->kind == PROGRAM_COM ||
                           program->kind == PROGRAM_BATCH || program->kind == PROGRAM_PIF);
}

static DWORD console_origin(void)
{
    DWORD answer = SYSCALL_CONSOLE_ORIGIN;

    __asm__ __volatile__("int $0x30" : "+a"(answer) : : "ecx", "edx", "memory", "cc");

    return answer;
}

/*
 * The window's title: what the program's titles make it, and "Closing - "
 * before that while a close the program took waits for its answer. Windows
 * 95 titled D2CLOSE's window "Closing - D2CLOSE" a tenth of a second after
 * its close box, until the program took the close back or ended (PROVISIONAL
 * where the program has set a title of its own: not measured).
 */
static void show_title(void)
{
    closing_shown = host.multiplex.close_asked;
    if (closing_shown) {
        lstrcpyA(state_title, CLOSING);
        lstrcatA(state_title, shown_title);
        viewer_title(&host.viewer, state_title);
    } else {
        viewer_title(&host.viewer, shown_title);
    }
}

/*
 * What the program's own window should know of it (ADR-320): the window is
 * another program's, which asks before it closes a program that takes no
 * close command, and says so when a key is typed at one that has ended.
 */
static void tell_window(unsigned long word)
{
    if (shown_window) {
        (void) raw_call(SYSCALL_CONSOLE_HOST, (unsigned long) keyboard_input, word);
    }
}

/*
 * The word for a program that runs and takes no close command. One whose PIF
 * takes the warning away is closed without a question (D2, V15), as a
 * console's program is: the window is told nothing.
 */
static unsigned long running_word(void)
{
    return settings.warns ? CONSOLE_HOST_RUNNING : CONSOLE_HOST_NONE;
}

/*
 * The close box, on the thread its event runs on. For a program that takes
 * the close command the close waits: the program hears of it at its next
 * question, and a second close while it waits changes nothing (D2CLOSE). Any
 * other program's window asks its user first and sends the close on only at
 * a Yes, so here the program is ended, with the code Windows 95 gives one
 * ended so.
 */
static BOOL WINAPI on_close_box(DWORD event)
{
    if (event != CTRL_CLOSE_EVENT) {
        return FALSE;
    }
    if (host.multiplex.close_aware) {
        host.multiplex.close_asked = true;
    } else if (shown_window) {
        ExitProcess(ENDED_AT_CLOSE);
    }

    return TRUE;
}

/* The close box's event reaches this host from now on. */
static void hear_close(void)
{
    static BOOL heard;

    if (!heard) {
        heard = TRUE;
        SetConsoleCtrlHandler(on_close_box, TRUE);
    }
}

/* A finished program's window goes at its user's word, and Ctrl+C does nothing to it. */
static BOOL WINAPI on_finished(DWORD event)
{
    if (event == CTRL_CLOSE_EVENT) {
        ExitProcess(finished_code);
    }

    return TRUE;
}

/*
 * The window stays, "Finished - TITLE", until it is closed (Q101DCON, Q102RED
 * after_close): the picture's, when that is @p pictures, with nothing in it
 * (D3). That one is another program's, without which there is none to close.
 */
static void linger(uint8_t code, BOOL pictures)
{
    finished_code = code;
    tell_window(CONSOLE_HOST_FINISHED);
    lstrcpyA(state_title, FINISHED);
    lstrcatA(state_title, window_title);
    viewer_title(&host.viewer, state_title);
    SetConsoleCtrlHandler(on_finished, TRUE);
    if (pictures) {
        viewer_finish(&host.viewer);
        viewer_wait(&host.viewer);
        ExitProcess(code);
    }
    for (;;) {
        Sleep(INFINITE);
    }
}

/*
 * Whether its starter gave it standard handles, and the output is a file, a
 * pipe or a device opened by its name: NUL redirects as a file does (D1WIN's
 * HELLOXN: its window titled with the path, the end at once with its 8).
 */
static BOOL redirected(void)
{
    STARTUPINFOA startup;
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);

    GetStartupInfoA(&startup);

    return (startup.dwFlags & STARTF_USESTDHANDLES) != 0 && !console_output(output) &&
           !serial_device(output);
}

/* The program's path as its environment ends with it: DOS's own, its short form. */
static void program_path(void)
{
    if (GetModuleFileNameA(0, path, sizeof(path)) == 0 ||
        GetShortPathNameA(path, short_path, sizeof(short_path)) == 0) {
        lstrcpynA(short_path, path, sizeof(short_path));
    }
}

/*
 * What Windows 95 keeps for a program it knows: the title of its window, the
 * directory it runs in, and the tail of a start that gave none, after the
 * blank DOS's tails begin with (D2APP as MEM.EXE read " /c /p"). A tail of
 * blanks alone counts as none (PROVISIONAL: D2's starts gave none at all).
 */
static void use_settings(void)
{
    DWORD at = 0;

    if (settings.title[0] != '\0') {
        lstrcpynA(window_title, settings.title, sizeof(window_title));
    }
    if (settings.directory[0] != '\0') {
        SetCurrentDirectoryA(settings.directory);
    }
    while (tail[at] == ' ' || tail[at] == '\t') {
        at++;
    }
    if (settings.has_params && tail[at] == '\0') {
        tail[0] = ' ';
        lstrcpynA(tail + 1, settings.params, sizeof(tail) - 1);
    }
}

static DWORD length_of(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

/* Whether @p string begins with @p name, whatever its case, as environment names are compared. */
static BOOL is_named(const char *string, const char *name)
{
    for (DWORD at = 0; name[at] != '\0'; at++) {
        char c = string[at];

        if ((c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c) != name[at]) {
            return FALSE;
        }
    }

    return TRUE;
}

/*
 * The program's environment: its starter's, and for a program in its
 * starter's console, or given its handles, CMDLINE= with the whole command
 * line, as Windows 95 gave D1ENV, which D1RUN started in its console
 * (PROVISIONAL, one sample; given handles, D2APP read redirect.mod's own
 * line there, D2's FR). A program in a window made for it gets none: D2APP,
 * started into windows of its own by its name, by APPS.INF's line and by
 * PIFs, read the seven alone, its parent the virtual machine's first (D2,
 * W10). One the starter already had gives way either way (PROVISIONAL).
 * Where the PC has a sound card, BLASTER= says what one the program finds
 * (ADR-370), as AUTOEXEC.BAT does on a PC, unless the starter has said it.
 * A program whose settings hide Windows from it reads no windir, which DOS
 * alone does not set (PROVISIONAL, ADR-373; winbootdir is IO.SYS's own).
 * Past DOS's limit it is the starter's as it is, which the load then refuses
 * if it is too large itself.
 */
static const char *program_environment(BOOL with_line)
{
    static const char name[] = "CMDLINE=";
    static const char blaster[] = "BLASTER=A220 I5 D1 H5 T6";
    const char *given = GetEnvironmentStrings();
    const char *line = GetCommandLineA();
    BOOL tells_card = sound_wave_present(NULL);
    DWORD at = 0;

    for (const char *string = given; string != NULL && *string != '\0';
         string += length_of(string) + 1) {
        DWORD length = length_of(string) + 1;

        if (is_named(string, name) || (settings.hides_windows && is_named(string, "WINDIR="))) {
            continue;
        }
        if (is_named(string, "BLASTER=")) {
            tells_card = FALSE;
        }
        if (at + length >= sizeof(environment)) {
            return given;
        }
        for (DWORD i = 0; i < length; i++) {
            environment[at++] = string[i];
        }
    }

    if (tells_card && at + sizeof(blaster) < sizeof(environment)) {
        for (DWORD i = 0; i < sizeof(blaster); i++) {
            environment[at++] = blaster[i];
        }
    }
    if (!with_line) {
        environment[at] = '\0';
        return environment;
    }

    DWORD length = length_of(line);

    if (at + sizeof(name) - 1 + length + 2 > sizeof(environment)) {
        return given;
    }
    for (DWORD i = 0; i < sizeof(name) - 1; i++) {
        environment[at++] = name[i];
    }
    for (DWORD i = 0; i < length; i++) {
        environment[at++] = line[i];
    }
    environment[at++] = '\0';
    environment[at] = '\0';

    return environment;
}

/* What ends a program a fault ended, with no handler of its own (PROVISIONAL: B8). */
static DWORD exception_of(uint32_t vector)
{
    switch (vector) {
    case 0:
        return EXCEPTION_INT_DIVIDE_BY_ZERO;
    case 6:
        return EXCEPTION_ILLEGAL_INSTRUCTION;
    default:
        return EXCEPTION_ACCESS_VIOLATION;
    }
}

/*
 * The end of a program that an exception ended, its registers still those of
 * the instruction. Where @p console has a window Windows 95's box tells the
 * user (ADR-357), and the program ends as it is closed, its window with it,
 * whatever is on the screen (PROVISIONAL: D3's programs had drawn nothing).
 * Meanwhile the window closes without its question, as there. The box is
 * nothing a log shows, so a line there says what happened.
 */
static void end_by_exception(const GuestRegs *regs, HANDLE console, BOOL window)
{
    static DosFaultTexts texts;

    if (window) {
        dosfault_texts(dos.fault_vector, regs, pc_in_service(&host.machine.pc), &texts);
        log_text(&host, console, (const uint8_t *) texts.line, (uint32_t) length_of(texts.line));
        tell_window(CONSOLE_HOST_NONE);
        if (dosfault_show(&texts)) {
            ExitProcess(ENDED_BY_EXCEPTION);
        }
    }
    RaiseException(exception_of(dos.fault_vector), EXCEPTION_NONCONTINUABLE, 0, 0);
}

/* The DPMI host's own memory, zeroed, from the process's heap. */
static void *heap_take(void *context, uint32_t size)
{
    (void) context;

    return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size);
}

static void heap_give(void *context, void *memory)
{
    (void) context;
    (void) HeapFree(GetProcessHeap(), 0, memory);
}

/* The card's memory, for a client that has it whole (ADR-361): this process's addresses are its. */
static uint32_t card_block(void *context, uint32_t address)
{
    DosHost *own = context;

    return (uint32_t) vesa_memory(&own->video, address);
}

static const DpmiOs dpmi_os = {heap_take, heap_give, card_block};

static void program_ends(void *context, Vm *guest, uint16_t psp, bool stays)
{
    DosHost *own = context;

    dpmi_program_ends(&own->dpmi, guest, psp);
    if (stays) {
        return;
    }
    if (own->machine.packet != NULL) {
        packet_program_ends(own->machine.packet, psp);
    }
    if (psp == own->fm_psp) {
        adlib_release(&own->adlib);
    }
    if (psp == own->card_psp) {
        soundblaster_release(&own->card);
    }
}

/* The machine's kilobytes above 1 MB: the kernel counts none below as memory. */
static uint32_t extended_kilobytes(void)
{
    MEMORYSTATUS status;

    GlobalMemoryStatus(&status);

    return status.dwTotalPhys / 1024U;
}

void mainCRTStartup(void)
{
    ForeignProgram program;
    CommandSplit split;
    DosProgram given;
    DosLoaded loaded;
    DpmiAmounts dpmi_amounts;

    if (!foreign_program(&program)) {
        ExitProcess(EXIT_NO_PROGRAM);
    }
    if (command_split(GetCommandLineA(), &split)) {
        command_tail(&split, tail);
        command_name(&split, name, sizeof(name));
    }
    program_path();

    BOOL pif = program.kind == PROGRAM_PIF;

    if (pif && !take_pif(&program)) {
        ExitProcess(EXIT_NOT_LOADED);
    }

    BOOL batch = program.kind == PROGRAM_BATCH;

    /* With no interpreter the start ends at once, with no window (PROVISIONAL, until FreeCOM). */
    if (batch && !take_interpreter(&program)) {
        ExitProcess(EXIT_NO_INTERPRETER);
    }

    DWORD origin = console_origin();

    if ((origin & ORIGIN_KIND) == ORIGIN_NONE && AllocConsole()) {
        origin = console_origin();
    }

    BOOL own = (origin & ORIGIN_KIND) == ORIGIN_OWN;

    own_console = own;
    BOOL mz = program.kind == PROGRAM_MZ;
    BOOL given_handles = redirected();

    /* PROVISIONAL for a .COM program, whose output stays its window's (ADR-273): its keys too. */
    if (given_handles && mz) {
        HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
        DWORD mode = 0;

        if (input != 0 && input != INVALID_HANDLE_VALUE && !GetConsoleMode(input, &mode) &&
            !serial_device(input)) {
            given_input = input;
        }
    }
    /*
     * Whether the window was made for this program. Windows 95 keeps a
     * program's settings for such a start, and its window's title is then the
     * virtual machine's; a program in its starter's console, or one given
     * handles, which Windows 95 runs under redirect.mod, is a child in a
     * virtual machine made for another, and its name is the application's
     * title there (D1MPLX; D2APP's run FR). PROVISIONAL for the settings: D2
     * started the programs Windows 95 knows only in windows of their own.
     */
    BOOL primary = own && !(mz && given_handles);

    own_window = primary;
    lstrcpyA(window_title, name);
    /* A PIF's settings are all its program's, whatever the start (PROVISIONAL, handles given). */
    if (pif) {
        use_settings();
    } else if (primary) {
        settings_read(path, &settings);
        use_settings();
    }
    /*
     * A batch file's settings and title are its own (its PIF, APPS.INF's
     * line for it, its name); then the interpreter is the program, whose
     * path a window given handles is titled with (D2's B10).
     */
    if (batch) {
        batch_tail();
        lstrcpynA(path, interpreter, sizeof(path));
        if (GetShortPathNameA(interpreter, short_path, sizeof(short_path)) == 0) {
            lstrcpynA(short_path, interpreter, sizeof(short_path));
        }
    }
    lstrcpynA(shown_title, primary ? window_title : path, sizeof(shown_title));
    host.viewer.console_ends = own;
    if (own) {
        viewer_title(&host.viewer, shown_title);
    }
    given.image = (const uint8_t *) program.address;
    given.image_size = program.size;
    given.mz = mz;
    given.tail = tail;
    given.environment = program_environment(!primary);
    given.path = short_path;
    if (!v86_start(&vm)) {
        ExitProcess(EXIT_NO_MEGABYTE);
    }
    if (dos_load(&vm, &given, &loaded) != DosLoadOk) {
        ExitProcess(EXIT_NOT_LOADED);
    }
    HANDLE console = CreateFileA("CONOUT$", GENERIC_READ | GENERIC_WRITE,
                                 FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);

    if (given_handles && !mz) {
        host.handles.output = console;
        host.handles.error = console;
    } else {
        host.handles.output = GetStdHandle(STD_OUTPUT_HANDLE);
        host.handles.error = GetStdHandle(STD_ERROR_HANDLE);
    }
    host.output_kind = stream_kind(host.handles.output);
    host.error_kind = stream_kind(host.handles.error);
    host_os = dos_os;
    host_os.interrupt = on_dos_interrupt;
    host_os.time_set = on_time_set;
    host_os.tick_count = on_tick_count;
    host_os.port_in = on_port_in;
    host_os.port_out = on_port_out;
    host_os.write = on_write;
    host_os.write_binary = on_write_binary;
    host_os.volume_info = long_os_volume_info;
    host_os.exact_space = long_os_exact_space;
    host_os.start_windows = start_windows;
    host_os.program_runs = program_runs;
    host_os.program_ends = program_ends;
    /* The environment's header, which dos_load lays first, starts the chain. */
    if (!dos_memory_start(&vm, &host.memory, (uint16_t) (DOS_ENVIRONMENT_SEGMENT - 1U)) ||
        !dos_memory_extended(&vm, extended_kilobytes())) {
        ExitProcess(EXIT_NO_MEGABYTE);
    }
    dos_start(&vm, &dos, &host_os, &host, loaded.psp);
    /* Windows 95 fills a first program's FCBs from its tail; AX at entry tells of their drives. */
    loaded.regs.eax = (loaded.regs.eax & 0xFFFF0000UL) | dos_tail_fcbs(&vm, &dos, loaded.psp);
    dos.streams_given = given_handles && mz;
    dos_process_start(&host.processes, loaded.psp);
    chars_start(&host.chars);
    long_names_start(&host.long_names, &long_os, 0);
    if (!bios_start(&vm) || !bios_fonts_lay(&vm) ||
        !multiplex_start(&host.multiplex, &vm, primary ? "" : name, primary ? window_title : "")) {
        ExitProcess(EXIT_NO_MEGABYTE);
    }
    host.multiplex.hides_windows = settings.hides_windows;
    screen_start(&host.screen, &vm, console, (origin & ORIGIN_KIND) != ORIGIN_OWN);
    keyboard_input = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE,
                                 FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);
    keys_take(TRUE);
    /* A window made for the program asks this host before it closes: it is told how to. */
    console_window = (origin & ORIGIN_WINDOW) != 0;
    shown_window = primary && console_window;
    if (shown_window) {
        hear_close();
        tell_window(running_word());
    }
    if (!video_start(&host.video, &vm, &video_host, &host) || !dpmi_lay(&vm) ||
        !machine_start(&host.machine, &vm, &loaded.regs, &machine_clock, ticks_now())) {
        ExitProcess(EXIT_NO_MEGABYTE);
    }
    cmos_start(&host.cmos, &host_os, &host, extended_kilobytes());
    adlib_start(&host.adlib, &adlib_host, &host);
    dma_start(&host.dma);
    soundblaster_start(&host.card, &sound_wave, &host, &host.machine.pc, &host.dma, &vm);
    host.machine.sound = &host.card;
    mouse_start(&host.mouse, &vm);
    host.machine.mouse = &host.mouse;
    xms_start(&host.xms, pif || primary ? settings.xms_kilobytes : XMS_NO_LIMIT);
    host.machine.xms = &host.xms;
    if (packet_card_there() &&
        packet_start(&host.packet, &vm, packet_card_start(program_now, &host))) {
        host.machine.packet = &host.packet;
    }
    dpmi_amounts.machine = extended_kilobytes();
    dpmi_amounts.limit = pif || primary ? settings.dpmi_kilobytes : DPMI_NO_LIMIT;
    dpmi_start(&host.dpmi, &dpmi_os, &host, &dos, &host.memory, &dpmi_amounts);
    take_options();
    host.machine.dpmi = &host.dpmi;

    BOOL ran = cpu_run(&vm, &loaded.regs);

    sound_wave_finish();
    long_names_end(&host.long_names);
    keys_take(FALSE);
    screen_end(&host.screen, &vm, &host.video);
    if (!ran) {
        ExitProcess(EXIT_NOT_RUN);
    }
    if (dos.faulted) {
        viewer_end(&host.viewer, FALSE);
        end_by_exception(&loaded.regs, console, console_window);
    }
    /*
     * The window stays for what is on the screen. Windows 95 closes a finished
     * program's window at once when the screen is blank, as EDIT leaves it and
     * as a program that never wrote does, and when the program's settings ask
     * for the close (D2DRAW's endings; APPS.INF's Enable=cwe). A program that
     * ends while a close it took still waits leaves none either, whether it
     * said it would end or never answered (D1CLOSE, D2CLOSE). Nor does one
     * that ends with its picture on the whole screen; one whose picture is in
     * a window leaves that (D3).
     */
    if (shown_window && !settings.close_on_exit && !host.multiplex.close_asked) {
        if (!vga_shows_graphics(&host.video.card)) {
            if (!screen_blank(&host.screen)) {
                viewer_end(&host.viewer, FALSE);
                linger(dos.exit_code, FALSE);
            }
        } else if (viewer_windowed(&host.viewer)) {
            linger(dos.exit_code, TRUE);
        }
    }
    viewer_end(&host.viewer, own);
    ExitProcess(dos.exit_code);
}
