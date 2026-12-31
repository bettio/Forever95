/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The Win16 personality's state, and the entries of the system modules
 * (ADR-275, ADR-278). An entry's index is its module in the high bits and its
 * ordinal in the low ones; the module's block of stubs covers every ordinal
 * its table describes. A built entry has a registry line: its kind, the bytes
 * a Pascal callee drops, its handler. Any other, called, ends the task with
 * DLL_STUB: MODULE!NAME, as Windows 3.x's "Call to Undefined Dynalink" did,
 * since a callee that pops its own arguments cannot answer without knowing
 * them. Pure: the Win32 side is the W16Os table.
 */
#ifndef _W16HOST_W16_HOST_H_
#define _W16HOST_W16_HOST_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "dos.h"
#include "w16_global.h"
#include "w16_handles.h"
#include "w16_library.h"
#include "w16_load.h"
#include "w16_modules.h"
#include "w16_msg.h"
#include "w16_proc.h"
#include "w16_task.h"

#ifdef __cplusplus
extern "C" {
#endif

#define W16_ENTRY_MODULE_SHIFT 12U
#define W16_ENTRY_ORDINAL_MASK 0x0FFFU
#define W16_ENTRY_INDEX(module, ordinal)                                                           \
    ((uint16_t) (((module) << W16_ENTRY_MODULE_SHIFT) | (ordinal)))

/* W16HOST.EXE's own ends, past any task's code: an entry not built is 104h. */
#define W16_EXIT_NO_PROGRAM 0x100U
#define W16_EXIT_NO_BACKEND 0x101U
#define W16_EXIT_NOT_LOADED 0x102U
#define W16_EXIT_NOT_RUN 0x103U
#define W16_EXIT_UNBUILT 0x104U
/* Calls from 32-bit code into 16-bit code nested past the CPU interface's levels. */
#define W16_EXIT_NESTED 0x105U
/* FatalAppExit's end (PROVISIONAL: B8 measures Windows 95's). */
#define W16_EXIT_FATAL 0xFFU

typedef enum
{
    /* The callee drops its arguments: the dispatcher's far return drops arg_bytes. */
    W16Pascal,
    /* The caller drops them: a plain far return. */
    W16Cdecl,
    /* The handler sets every register it answers in, and its own return. */
    W16Register
} w16_kind_t;

typedef struct W16Host W16Host;
typedef struct W16IconMemory W16IconMemory;
typedef struct W16EditText W16EditText;

/* A call into 16-bit code that is going on, the calls around it, and where it found the stack. */
typedef struct W16Level
{
    const struct W16Level *outer;
    uint16_t ss;
    uint16_t sp;
} W16Level;

/* CATCHBUF's nine words and what Throw gives back; ON while calls lie between it and its Catch,
 * which ran in LEVEL, NULL outside them all. */
#define W16_CATCH_WORDS 9U

typedef struct
{
    bool on;
    const W16Level *level;
    uint16_t words[W16_CATCH_WORDS];
    uint16_t value;
} W16Throw;

/* What kind of control a window is, by its class, for the numbers of its messages. */
typedef enum
{
    W16ControlNone,
    W16ControlButton,
    W16ControlEdit,
    W16ControlListBox,
    /* A list or combo box whose items are data: owner-drawn, with no HASSTRINGS style. */
    W16ControlListBoxData,
    W16ControlComboBox,
    W16ControlComboBoxData,
    W16ControlStatic,
    W16ControlKinds
} w16_control_t;

/* The procedure instances MakeProcInstance makes, eight bytes each, in one code block. */
#define W16_THUNKS 256U

/* The programs WinExec started, as the instance it answered stands for each. */
#define W16_CHILDREN 8U

/* The icons and cursors a task loads from resources (PROVISIONAL: past them each load makes
 * another). */
#define W16_ICONS 32U

/*
 * A message on its way from 16-bit code, as it was sent and as USER32 has it.
 * A 16-bit procedure that gets it gets it as it was sent, the pointers too.
 */
struct W16Sending
{
    W16Sending *outer;
    W16Message message16;
    W16Message message32;
    /* One did, and filled what the message points to itself. */
    bool taken;
};

/*
 * A text or a buffer that 16-bit code gave for a 32-bit call under way: a
 * 16-bit procedure that is shown it gets the far pointer that was given.
 */
typedef struct W16Given
{
    const struct W16Given *outer;
    uint32_t flat;
    uint32_t far;
} W16Given;

/* A class that 16-bit code registered, and what USER32 does not keep of it (class16.c). */
typedef struct W16Class
{
    struct W16Class *next;
    /* Its module, as USER32 is told it, and whether it serves every other one too. */
    uint32_t module;
    bool global;
    uint16_t atom;
    /* lpszMenuName as 16-bit code gave it, kept as Win16 keeps it, and the instance whose it is. */
    uint32_t menu;
    uint16_t instance;
    char name[];
} W16Class;

/* An icon or cursor made from a resource: where the resource lies, and the icon's handle. */
typedef struct
{
    const void *module;
    uint32_t entry;
    uint32_t handle;
} W16LoadedIcon;

typedef enum
{
    W16ChildWin16,
    W16ChildWin32,
    W16ChildDos
} w16_child_t;

typedef struct
{
    /* 0 for a free slot. */
    uint16_t instance;
    uint8_t kind;
    uint32_t process;
    char path[W16_LIBRARY_PATH_SIZE];
} W16Child;

typedef cpu_next_t (*W16Handler)(W16Host *host, GuestRegs *regs);

typedef struct
{
    uint16_t ordinal;
    w16_kind_t kind;
    uint16_t arg_bytes;
    W16Handler handler;
    /* Its name, for the facts' check (host.w16_modules): the module's, upper case. */
    const char *name;
} W16Built;

typedef struct
{
    const W16Built *built;
    uint32_t count;
} W16Registry;

/* What the personality asks of the system it runs on. */
typedef struct
{
    /* DLL_STUB: @p name, once a process. */
    void (*stub)(void *context, const char *name);
    /* The bytes of memory the system has free, as a task could take them. */
    uint32_t (*free_memory)(void *context);
    /* A path made full, its length; 0 when it cannot be. */
    uint32_t (*full_path)(void *context, const char *path, char *full_out, uint32_t size);
    /* KERNEL's kind of a drive (0 for A:): 0 none, 2 removable, 3 fixed, 4 remote. */
    uint16_t (*drive_type)(void *context, uint8_t drive);
    uint32_t (*windows_directory)(void *context, char *out, uint32_t size);
    uint32_t (*system_directory)(void *context, char *out, uint32_t size);
    /* Profiles: WIN.INI's for @p file NULL; a NULL section or key as Win32 takes it. */
    uint32_t (*profile_string)(void *context, const char *section, const char *key,
                               const char *fallback, char *out, uint32_t size, const char *file);
    uint32_t (*profile_int)(void *context, const char *section, const char *key, int32_t fallback,
                            const char *file);
    bool (*profile_write)(void *context, const char *section, const char *key, const char *value,
                          const char *file);
    /* A debug string, where KERNEL32's go; and the processor given up a moment. */
    void (*debug_string)(void *context, const char *text);
    void (*yield)(void *context);
    /* The program lets others run and goes on: one that started it, and waits, goes on too. */
    void (*lets_run)(void *context);
    /* A file's bytes, read whole into memory of the host's, and given back. */
    bool (*read_file)(void *context, const char *path, const uint8_t **bytes_out,
                      uint32_t *size_out);
    void (*free_file)(void *context, const uint8_t *bytes);
    /* Memory of the host's own: @p size bytes, zeroed past those of @p old, which may be NULL. */
    void *(*memory)(void *context, void *old, uint32_t size);
    /* A library is gone: the classes that USER32 keeps for @p module go too. */
    void (*library_gone)(void *context, uint32_t module);
    /* A program started with @p command, its process and its kind (w16_child_t), or DOS's error. */
    bool (*start_program)(void *context, const char *path, char *command, uint16_t show,
                          uint32_t *process_out, uint8_t *kind_out, uint16_t *error_out);
    bool (*process_alive)(void *context, uint32_t process);
    /* @p count bytes converted in place, OEM to ANSI or (@p to_ansi false) back. */
    void (*convert)(void *context, uint8_t *bytes, uint32_t count, bool to_ansi);
    /* USER's text and system: capitals or small letters in place, metrics,
     * the tick count, registered messages, and a message to HWND_BROADCAST. */
    void (*change_case)(void *context, uint8_t *bytes, uint32_t count, bool upper);
    int32_t (*system_metric)(void *context, int32_t index);
    uint32_t (*tick_count)(void *context);
    uint16_t (*register_message)(void *context, const char *name);
    /* MessageBoxA's box, with no owner; its answer. */
    int32_t (*message_box)(void *context, uint32_t owner, const char *text, const char *caption,
                           uint16_t type);
    /* ShellAboutA's box, owned by @p hwnd and showing @p icon (either 0 for none); its answer. */
    int32_t (*shell_about)(void *context, uint32_t hwnd, const char *app, const char *other,
                           uint32_t icon);
    /* The white box, system-modal (ADR-294): its buttons by their SEB_ codes, 0 for none; the
     * slot of the one chosen. */
    int (*white_box)(void *context, const char *title, const char *text, const uint16_t *codes);
    /* What a fault in the task's code comes to when nothing of the program's takes it. */
    cpu_next_t (*fault_answer)(void *context, uint32_t vector, GuestRegs *regs);
    /* The process ended with @p code, or by the exception a fault of @p vector raises; neither
     * returns but in the host's tests. */
    void (*exit)(void *context, uint32_t code);
    void (*fault)(void *context, uint32_t vector);
    /* Whether a window lives; and the window of any process whose low word is @p low. */
    bool (*is_window)(void *context, uint32_t hwnd);
    bool (*find_window)(void *context, uint16_t low, uint32_t *hwnd_out);
    /* The control a window is; W16ControlNone for any other. */
    w16_control_t (*control_of)(void *context, uint32_t hwnd);
    /* The control whose procedure @p proc32 is, @p hwnd the window it is called for. */
    w16_control_t (*control_with)(void *context, uint32_t proc32, uint32_t hwnd);
    /* Whether @p asker is part of a combo box in @p hwnd, which hands on what its parts ask. */
    bool (*combo_hands_on)(void *context, uint32_t hwnd, uint32_t asker);
    /* The 32-bit thunk of 16-bit procedure @p slot; and the slot a 32-bit address is a thunk of. */
    uint32_t (*proc32)(void *context, uint32_t slot);
    bool (*proc32_slot)(void *context, uint32_t address, uint32_t *slot_out);
    /* A 32-bit procedure called, as CallWindowProcA calls it; and DefWindowProcA's answer. */
    uint32_t (*call_proc)(void *context, uint32_t proc, uint32_t hwnd, uint32_t message,
                          uint32_t wparam, uint32_t lparam);
    uint32_t (*default_proc)(void *context, uint32_t hwnd, uint32_t message, uint32_t wparam,
                             uint32_t lparam);
    /* A message sent to a window, with nothing in it that points. */
    uint32_t (*send)(void *context, uint32_t hwnd, uint32_t message, uint32_t wparam,
                     uint32_t lparam);
    /* 32-bit memory by its flat address, read and written; and a host buffer's flat address. */
    bool (*flat_read)(void *context, uint32_t address, void *out, uint32_t size);
    bool (*flat_write)(void *context, uint32_t address, const void *bytes, uint32_t size);
    uint32_t (*flat_address)(void *context, const void *pointer);
} W16Os;

/*
 * The DOS layer's state comes first: the CPU interface's callouts find their
 * state through one pointer, and DOS's (services.c) and the personality's
 * are then the same.
 */
struct W16Host
{
    Dos dos;
    Vm *vm;
    W16Global *global;
    W16Task task;
    const W16Os *os;
    void *os_context;
    /* Each system module's built entries, by ordinal; the tests give their own. */
    const W16Registry *registries[W16ModuleCount];
    /* Each system module's block of entry stubs. */
    CpuEntries entries[W16ModuleCount];
    /* The task's program: its file as read, its module's database, and its path. */
    const W16Ne *ne;
    uint16_t module;
    const char *path;
    bool ended;
    uint16_t exit_code;
    /* Set once the task's end has begun, so a stop inside a WEP ends it without more WEPs. */
    bool finishing;
    /* SetErrorMode's mode. */
    uint16_t error_mode;
    /* The program's segments, the imports every module is loaded with, and its libraries, each in
     * memory of its own: one that is gone leaves its place to the next. */
    const W16Loaded *loaded;
    const W16Imports *imports;
    W16Library **libraries;
    uint32_t library_count;
    /* The libraries the program imports from, in its list's order; and the first that was not
     * found, by its file's name. */
    W16Library **needs;
    uint32_t need_count;
    char missing_library[W16_LIBRARY_PATH_SIZE];
    uint32_t library_walk;
    uint32_t library_ending;
    /* The system modules' own handles and instances, 0 until a program asks (sysmod16.c), and
     * the path w16_system_path wrote last. */
    uint16_t system_handles[W16ModuleCount];
    uint16_t system_instances[W16ModuleCount];
    char system_path[W16_LIBRARY_PATH_SIZE];
    uint32_t library_order;
    uint32_t loading_depth;
    W16Child children[W16_CHILDREN];
    /* The selectors KERNEL's selector calls made, a bit each, which only they free. */
    uint32_t own_selectors[CPU_SELECTORS / 32U];
    /* MakeProcInstance's code block, 0 until its first instance, and its thunks in use. */
    uint16_t thunk_block;
    uint32_t thunks_used[W16_THUNKS / 32U];
    /* The windows, DCs, menus and icons 16-bit code holds, by their low words. */
    W16Handles handles;
    /* Procedures across widths: the 16-bit ones USER32 calls through thunks, the 32-bit ones
     * 16-bit code calls through the THUNK block's entries, and the entries in progress. */
    W16Proc32 procs32[W16_PROCS32];
    uint32_t procs16[W16_PROCS16];
    CpuEntries thunk_entries;
    uint32_t live_entries;
    /* Makes the calls that another thread has asked for (late16.c), NULL while none waits. */
    void (*volatile late_calls)(W16Host *host, const GuestRegs *stack);
    /* The 16-bit instance a CreateWindow in progress names, for its CREATESTRUCT; 0 for none. */
    uint16_t creating_instance;
    /* The newest call into 16-bit code, and a Throw on its way out of some (catch16.c). */
    const W16Level *level;
    W16Throw thrown;
    /* The messages that 16-bit code is sending, the newest first. */
    W16Sending *sending;
    /* What it gave for the calls under way, the newest first. */
    const W16Given *given;
    /*
     * While the task has a WH_CALLWNDPROC hook (hook16.c): shows it the 16-bit
     * message @p told, which it may change, before the thunk @p proc32 of @p
     * hwnd's procedure goes on. The answer is the procedure that is to have the
     * message, for the hook may have put another there; 0 when the window is gone.
     */
    uint32_t (*show_sent)(W16Host *host, GuestRegs *stack, uint32_t hwnd, uint32_t proc32,
                          W16Message *told);
    /* The message that a loop has taken from the queue and is about to dispatch: a hook is shown
     * only what is sent. */
    W16Message loop_message;
    bool dispatching;
    /* How often a window of the task's was told that a menu opened, and not yet that it closed. */
    uint32_t menus_open;
    /* The 32-bit procedure a message is being converted for; 0 for one that is sent. */
    uint32_t called_proc;
    /* The control whose WM_CTLCOLOR 16-bit code is sending; 0 when it sends none. */
    uint32_t color_passed;
    /* The icons and cursors loaded from the modules' resources, one a resource, as Win16 shares
     * them. */
    W16LoadedIcon icons[W16_ICONS];
    W16Class *classes;
    /* The number USER32 knows the program by, its own module's. */
    uint32_t module32;
    /* A fault's box is up: the task's stack is under the fault, so no 16-bit code runs (ADR-295). */
    bool boxing;
    /* The routine TOOLHELP tells of the task's faults, 0 for none (told16.c). */
    uint32_t fault_routine;
    /* The next paragraph GlobalDOSAlloc hands out, 0 before the first (ADR-297). */
    uint16_t dos_paragraph;
    /* WIN87EM (ADR-890): whether a module wants it, its routines' code block (0 until the first
     * one starts it for the task), the control word as the program gave it, and where errors are
     * to be told; the errors it remembers, and those that wait to be told. */
    bool float_wanted;
    uint16_t float_block;
    uint16_t float_control;
    uint32_t float_handler;
    uint16_t float_errors;
    uint16_t float_waiting;
    /*
     * What a registered message's lParam is to 16-bit code: the program's own
     * structure where a common dialog shows its owner COMDLG32's (comm16.c),
     * anything else as it is; NULL until a box is opened.
     */
    uint32_t (*shown_structure)(W16Host *host, uint32_t flat);
    /* The icons that were locked as memory, and what finds or makes an icon's block, 0 for a
     * handle that is none (iconmem16.c). */
    W16IconMemory *icon_memory;
    uint16_t (*icon_block)(W16Host *host, uint16_t icon);
    /* The edit boxes whose text a program asked for as a block of its heap (edit16.c). */
    W16EditText *edit_texts;
};

/* The registries W16HOST.EXE answers with. */
extern const W16Registry w16_registries[W16ModuleCount];

/** @brief The CPU interface's entry callout: the entry @p index's handler, or the task's end. */
cpu_next_t w16_entry(Vm *vm, uint32_t index, GuestRegs *regs);

/** @brief The built entry for @p ordinal of @p module in @p host's registries, or NULL. */
const W16Built *w16_built(const W16Host *host, w16_module_t module, uint16_t ordinal);

/** @brief End the task with @p code: the run stops at the callout that says so. */
cpu_next_t w16_end(W16Host *host, uint16_t code);

/**
 * @brief Calls 16-bit code far from 32-bit code, as cpu_call_far() does. A
 * stop inside the call (an unbuilt entry, DOS's 4Ch, a fatal fault), and a
 * call the levels have no room for, end the task there and then:
 * w16_finish() on the caller's stack.
 */
cpu_run_t w16_call_far(W16Host *host, GuestRegs *regs, uint16_t cs, uint16_t ip,
                       const uint16_t *words, uint32_t count);

/**
 * @brief The task's end, from whatever depth it is reached: the libraries'
 * WEPs on @p stack, unless a fault ended the task or no level is left for
 * them, then the process's end with the task's code or the fault's
 * exception. Returns only in the host's tests.
 */
void w16_finish(W16Host *host, const GuestRegs *stack);

/**
 * @brief The far address of @p module's entry @p ordinal: its stub in the
 * module's block, whatever it is; a constant entry's value instead.
 */
bool w16_system_target(const W16Host *host, w16_module_t module, uint16_t ordinal,
                       uint16_t *selector_out, uint16_t *offset_out);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_W16_HOST_H_ */
